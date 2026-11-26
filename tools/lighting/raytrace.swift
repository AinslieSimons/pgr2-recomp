// Any-hit ray caster on Metal, driven over pipes by tracer.py. Nothing is written to disk.
//
// stdin commands (little-endian), each starting with a u32:
//   1 GEOMETRY: u32 classes (<= 32); per class u32 triangles, then 9 f32 a triangle. Reply: u32 0.
//   2 RAYS: u32 origins N, u32 directions D, f32 tmin, f32 tmax, u32 class mask,
//           N*3 f32 origins, D*3 f32 directions. Reply: N*D u32, direction-major; bit c = class c blocks.
import Foundation
import Metal

let source = """
#include <metal_stdlib>
#include <metal_raytracing>
using namespace metal;
using namespace raytracing;
struct Params { uint origins; uint dirs; float tmin; float tmax; uint bit; };
kernel void trace(primitive_acceleration_structure accel [[buffer(0)]],
                  const device packed_float3* origins [[buffer(1)]],
                  const device packed_float3* dirs [[buffer(2)]],
                  device uint* out [[buffer(3)]],
                  constant Params& p [[buffer(4)]],
                  uint2 id [[thread_position_in_grid]]) {
    ray r;
    r.origin = float3(origins[id.x]);
    r.direction = float3(dirs[id.y]);
    r.min_distance = p.tmin;
    r.max_distance = p.tmax;
    intersector<triangle_data> i;
    i.assume_geometry_type(geometry_type::triangle);
    i.force_opacity(forced_opacity::opaque);
    i.accept_any_intersection(true);
    if (i.intersect(r, accel).type != intersection_type::none)
        out[id.y * p.origins + id.x] |= p.bit;
}
"""

struct Params { var origins: UInt32; var dirs: UInt32; var tmin: Float; var tmax: Float; var bit: UInt32 }

func fail(_ s: String) -> Never {
    FileHandle.standardError.write(("raytrace: " + s + "\n").data(using: .utf8)!)
    exit(1)
}

guard let device = MTLCreateSystemDefaultDevice() else { fail("no Metal device") }
guard device.supportsRaytracing else { fail("no ray tracing support") }
let queue = device.makeCommandQueue()!
let pipeline: MTLComputePipelineState
do {
    let library = try device.makeLibrary(source: source, options: nil)
    pipeline = try device.makeComputePipelineState(function: library.makeFunction(name: "trace")!)
} catch { fail("\(error)") }

func readExact(_ into: UnsafeMutableRawPointer, _ count: Int) -> Bool {
    var done = 0
    while done < count {
        let n = read(0, into + done, min(count - done, 1 << 24))
        if n <= 0 { return false }
        done += n
    }
    return true
}
func writeExact(_ from: UnsafeRawPointer, _ count: Int) {
    var done = 0
    while done < count {
        let n = write(1, from + done, min(count - done, 1 << 24))
        if n <= 0 { fail("cannot write the reply") }
        done += n
    }
}
func readU32() -> UInt32 {
    var v: UInt32 = 0
    if !readExact(&v, 4) { fail("input ended early") }
    return v
}
func readF32() -> Float { Float(bitPattern: readU32()) }
func readBuffer(_ bytes: Int) -> MTLBuffer {
    guard let b = device.makeBuffer(length: max(bytes, 16), options: .storageModeShared) else { fail("out of memory") }
    if !readExact(b.contents(), bytes) { fail("input ended early") }
    return b
}

func run(_ buffer: MTLCommandBuffer) {
    buffer.commit()
    buffer.waitUntilCompleted()
    if buffer.status != .completed { fail("GPU error: \(String(describing: buffer.error))") }
}

var structures: [MTLAccelerationStructure?] = []

func build(_ vertices: MTLBuffer, _ triangles: Int) -> MTLAccelerationStructure {
    let g = MTLAccelerationStructureTriangleGeometryDescriptor()
    g.vertexBuffer = vertices
    g.vertexStride = 12
    g.vertexFormat = .float3
    g.triangleCount = triangles
    g.opaque = true
    let d = MTLPrimitiveAccelerationStructureDescriptor()
    d.geometryDescriptors = [g]
    let sizes = device.accelerationStructureSizes(descriptor: d)
    let s = device.makeAccelerationStructure(size: sizes.accelerationStructureSize)!
    let scratch = device.makeBuffer(length: max(sizes.buildScratchBufferSize, 16), options: .storageModePrivate)!
    let c = queue.makeCommandBuffer()!
    let e = c.makeAccelerationStructureCommandEncoder()!
    e.build(accelerationStructure: s, descriptor: d, scratchBuffer: scratch, scratchBufferOffset: 0)
    e.endEncoding()
    run(c)
    return s
}

while true {
    var command: UInt32 = 0
    if !readExact(&command, 4) { exit(0) }
    if command == 1 {
        let classes = Int(readU32())
        structures = []
        for _ in 0..<classes {
            let triangles = Int(readU32())
            let b = readBuffer(triangles * 36)
            structures.append(triangles > 0 ? build(b, triangles) : nil)
        }
        var ok: UInt32 = 0
        writeExact(&ok, 4)
    } else if command == 2 {
        let n = Int(readU32()), d = Int(readU32())
        let tmin = readF32(), tmax = readF32()
        let mask = readU32()
        let origins = readBuffer(n * 12)
        let dirs = readBuffer(d * 12)
        if n == 0 || d == 0 { continue }
        // Command buffers stay short so the GPU watchdog and the desktop are left alone.
        let perChunk = max(1, min(d, (1 << 22) / n))
        let rows = n > (1 << 22) ? (1 << 22) : n
        let out = device.makeBuffer(length: n * perChunk * 4, options: .storageModeShared)!
        var first = 0
        while first < d {
            let count = min(perChunk, d - first)
            memset(out.contents(), 0, n * count * 4)
            for (index, s) in structures.enumerated() {
                guard let accel = s, mask & (1 << UInt32(index)) != 0 else { continue }
                var start = 0
                while start < n {
                    let width = min(rows, n - start)
                    let c = queue.makeCommandBuffer()!
                    let e = c.makeComputeCommandEncoder()!
                    e.setComputePipelineState(pipeline)
                    e.setAccelerationStructure(accel, bufferIndex: 0)
                    e.useResource(accel, usage: .read)
                    // The row stride stays N, so a part of a long row is traced by moving the base pointers.
                    e.setBuffer(origins, offset: start * 12, index: 1)
                    e.setBuffer(dirs, offset: first * 12, index: 2)
                    e.setBuffer(out, offset: start * 4, index: 3)
                    var p = Params(origins: UInt32(n), dirs: UInt32(count), tmin: tmin, tmax: tmax,
                                   bit: 1 << UInt32(index))
                    e.setBytes(&p, length: MemoryLayout<Params>.stride, index: 4)
                    e.dispatchThreads(MTLSize(width: width, height: count, depth: 1),
                                      threadsPerThreadgroup: MTLSize(width: 64, height: 1, depth: 1))
                    e.endEncoding()
                    run(c)
                    start += width
                }
            }
            writeExact(out.contents(), n * count * 4)
            first += count
        }
    } else {
        fail("unknown command \(command)")
    }
}

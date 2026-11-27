# City pak readers (prototype)

Python readers for a city's `Game/Areas/<City>.pak_day`, extracted from your own disc image into `.local/` (never
committed). Findings are in PROGRESS.md, 2026-11-27 "city geometry is on the disc".

- `pak.py`: `chunks(path)` lists a pak's chunks and inflates the compressed ones (INDX layout, zlib).
- `wmsh.py`: `records()` finds the WMSH chunk's mesh records (0x083D header: draws, index count, billboards, LODs, vertex
  buffer number; then u16 indices, 8 byte draw entries (material type, flags, first index, count), a u32 per draw: its
  place in the vertex buffer). Vertices are in the GPUD chunk from the VB chunk's offsets; stride 20, 24 or 28 by the
  material type; a draw is a triangle strip.

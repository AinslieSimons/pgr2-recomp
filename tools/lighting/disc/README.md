# City geometry from the disc

`export.py` reads a city's solid geometry straight from your own disc image and writes it as a collected cache for
`tools/aobake` (`tools/aobake/city.sh` does this for you). What it writes holds the game's geometry: `.local` only.

What it reads, from `Game/Areas/<City>.pak_<set>` (found from the game's mesh draws, 0x1196E0 and 0x119CC0):
- the pak's INDX table of chunks, compressed ones zlib;
- WMSH: mesh records with a header of u16 0x083D, draws, u16 index count, billboards, LODs, vertex buffer number; the
  u16 indices; 8 byte draw entries (material type, flags, first index, count); then a u32 a draw, which is **not** part
  of a vertex's place;
- VB: the vertex buffers' offsets into GPUD; a vertex is at its buffer plus index times the stride;
- MAT: 8 bytes a material type: byte 4 its kind, byte 7 (low six bits) the vertex size; the stride is that less 4, or
  less 8 where bytes 2 and 3 are not FF FF. A draw is a triangle strip.

Only kinds 0, 1, 5, 7 and 8 go in: the ones Chicago's drives showed the city programs drawing (all one sided).

Not in the disc export, so still from drives: placed objects (props), and some meshes the pak files do not hold
(354 of Chicago's 13,491 drive-collected ones, 235 of them two sided, as the guard rails are; probably made as the game
runs).

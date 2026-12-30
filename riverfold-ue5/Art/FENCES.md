# Fences beside a track, and loose rocks

`include/rvart/fence.h`. Four pieces: `FIELD_POST`, `FIELD_END`, `FIELD_WIRES`, `FIELD_RAILS`. The rocks are the older `BOULDER`, `ROCKS` and `LEDGE`, which now take a tint.

- `BuildTrackFence(line, seed, clime)`: `line` is one list of `rv::FencesOf`. Two pieces for every 4 m. The south and the mild world have wires, the north rails of split wood, the toy world painted rails.
- `PutRock(rock, out)`: one `rv::Stone`. It sinks a little into the ground and leans with it; a ledge looks down the slope. Grey in the mild world and the north, ochre in the desert, pastel in the toy world. At most 8 pieces.

Look: `rvart_export out.bin -30300`: mild, north, south and toy world beside each other.

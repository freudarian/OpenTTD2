# Walls and steps

`rvart/wall.h` draws what `rv/walls.h` describes: a wall along water or a hill, and broad steps. It uses pieces that exist already. The stones follow the line, so they are a mesh that the game makes, as for platforms (`PlatformBody`).

```cpp
WallArt art;
for (const rv::WallFace &f : rv::FacesOf(land, wall)) art.points.push_back({f.p.x, f.p.y, f.out.x, f.out.y, f.top, f.foot, f.run, f.seen});
art.steps = wall.steps;
art.seed = wall.id;
art.water = [&](double x, double y) { return /* height of the water, or -1e9 where there is none */; };
Shape stones = WallBody(art);      // Worker thread. One mesh, M_Art, heights of the map.
WorksLook things = BuildWall(art); // Railings, lamps, ladders, plants: instances, and marks for the lamps.
```

- Make both again when the land beside the wall changes, as the rules ask for `FacesOf`. The same wall gives the same stones.
- Points with `seen` false get nothing. A wall that turns from water to a hill is cut there by itself.
- A higher `foot` holds back a hill: then the wall looks to the line and gets no railing.
- The land has its slope within one metre on both sides of `p`. The model goes from `WALL_BACK` behind it to `WALL_FRONT` before it, so the slope is hidden. A line of a road or track must keep that room.
- `rail = false` beside a track. `busy`: 0 far from towns (more plants, no lamps), 1 in a town (lamps, benches, tubs).
- Steps are 34 cm deep and 17 cm high, and always lie just above the land that `Terrain::Embank` makes. They stop just under the water.
- A preview can use `WallBody` only.
- Long walls: cut `points` in parts of about 60 m that share one point. An inner end gets a hidden end face.

Samples: `rvart_export out.obj -1600` (wall) and `-1601` (steps).

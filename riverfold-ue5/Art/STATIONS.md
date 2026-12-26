# Stations along curved tracks

The village style is built here, and tested without Unreal. The rules of the game for stations are not. It follows the description of stations in the project file `riverfold-rules/05-stations.md`, and `Docs/borders.md` for who does what.

## In short

What bends is swept along the track, and what stands on it is placed.

- The **body** of a platform (top, side walls, ramps, white line) is one surface that follows the exact line of the track, made on a worker thread in the way that roads are made now.
- **Everything else** is a piece from this folder, placed as an instance at regular distances: edge stones, lamps, benches, canopies, signs, stairs, the building.

The other way, building the whole platform from short straight pieces, was looked at and is not advised. On a bend with a radius of 300 m, pieces of 2 m on a platform of 6 m wide leave wedges of 4 cm (2 x 6 / 300) at the outer side of every joint.

## Sizes

| What | Value | Why |
| --- | --- | --- |
| Smallest radius of the track | 300 m | The European rule for new lines (TSI Infrastructure, 4.2.9.4). Straight is preferred there |
| Height above the rail | 0.76 m | One of the two European heights, 0.55 and 0.76 m (4.2.9.2) |
| Steepest slope along it | Level | The land rises by itself on slopes of up to 3%, says the description |
| Width, one side or two sides | 4 m or 7 m | Own choice, so that people, stairs and canopies fit |
| Edge to the middle of the track | Half the width of the widest wagon + 0.08 m + swing | See below |

Tracks elsewhere may bend up to a radius of 90 m now. The controls should say "too sharp for a platform" and show where, before the player builds.

**Swing.** In a bend the middle of a wagon hangs to the inside and its ends to the outside. For a wagon of length `L` with `B` between its bogies, on a radius `R`:

- inside of the bend: `B² / 8R`
- outside of the bend: `(L² - B²) / 8R`

With 20 m, 14 m and 300 m both are 8 to 9 cm. So trains never touch the platform, and the gap stays small on straight parts.

## Who makes what

| Part | Where | Task |
| --- | --- | --- |
| Rules | `Sim/station.h` | Which part of which track has a platform, on which side, how long and wide, its style. Checks radius, slope and room |
| Surface, pieces and placing | `Art/`, `include/rvart/station.h` | `PlatformBody(site)`: the swept body with paving, walls and ramps. `BuildPlatform(site)`: a list of placements, like `BuildHouse`. `BuildFootbridge(a, b)` between two stairs |
| Drawing | `Game/Source/Riverfold` | Draws the surface and the instances |

`Art` doesn't need to know the rules. `PlatformSite` has the length, the width, the sides with a track, where stairs begin, and a function `along(s)` that gives the middle of the platform at each distance.

`PlatformBody` gives triangles with colours, like a piece. It is different for each platform, so the game makes a mesh of it on a worker thread, as for roads. For 110 m it has about 12,000 triangles. The land has to come up to the platform by itself.

**The building** is one of the bodies, `Body::Station`, 23 m wide and 8 m deep. Its middle stands 6.1 m or more behind the edge of a platform of 4 m, with paving between. Set `site.floor` to the height of the platform minus 0.12, turn its front (x) to the street, and its back door opens to the platform. The front door gets steps by itself.

**Clocks:** the pieces `HAND_HOUR` and `HAND_MINUTE` point up when they are not turned. They show ten past ten now. For the time of the game, turn each one around its x axis.

**Names:** `NAME_BOARD` and `NAME_SIGN` have an empty white face. The game writes the name on it: 2.0 x 0.33 m at 1.8 m high on the board, on both sides, and 2.8 x 0.33 m on the sign.

`SampleStation(body)` gives a station of three tracks in a bend of 300 m, to look at and to measure. `rvart_export station.bin -1` writes it for `preview.py`.

## Pieces for the first style (village)

| Piece | Every | On a bend |
| --- | --- | --- |
| Edge stone, 1 m | 1 m | The joint opens by a few millimetres, on top of the swept body, so no hole shows |
| Canopy bay of 5 m, with separate posts | 5 m | Bays overlap by 0.2 m, with every second one 3 cm lower. Enough for 7 m wide at 300 m (12 cm) |
| Lamp, bench, clock, name board, flower tub, luggage cart, bin | 10 to 40 m, by rules | Stand free, no problem |
| End of a canopy with carved boards | Both ends | No problem |
| Footbridge with stairs | Where the rules say | Straight, across the tracks |
| Station building | Beside the middle | Straight. Its front follows the direction at that place, and the platform fills the space between |

A long platform gets more of each piece, never stretched ones. The rules keep benches away from posts and stairs.

## Later

- Moving parts are pieces of their own with a turning point: the hands of the clock, barriers, doors.
- Lamps, clocks and windows use the surface `Lamp` or `Glass`, for lights at night.
- Waiting people and cargo stand on places that `BuildPlatform` can give as well: free spots along the edge, in order of distance.
- Flags for the first arrival: a piece that is only placed for the celebration.

## What comes next

1. `station.h` with the rules, and the check of the radius in the controls. The largest wagon is 3.0 m wide and 20 m long, with 14 m between the bogies. `EdgeDistance(radius)` gives the place of the edge from that.
2. The game draws the body and places the pieces.
3. Measure a town with a station of four tracks.
4. The other styles (wooden halt, town, glass hall) use the same rules with other pieces.

Sources: [TSI Infrastructure, sections 4.2.9.1 to 4.2.9.4](https://www.legislation.gov.uk/eur/2014/1299/annexes/2020-01-31), and the [same rules at the European railway agency](https://era.europa.eu/system/files/2022-10/Annex%203%20-%20TSI%20INF.pdf).

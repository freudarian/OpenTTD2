# What has no model yet, or looks the same everywhere

Compared with the 20 descriptions of the rules, 2026-12-30. Most visible first. Nothing here was built in Unreal by the one who wrote it.

## Done

| Gap | What there is now | Switch | What to look at in Unreal |
|---|---|---|---|
| Trees were the same all year | blossom, autumn colours, bare in winter (Docs/look.md) | `-RvNoSeasons` | `-RvDay=118`, `285` and `20` |
| Roads between towns were bare | `art::BuildVerge`: country road, avenue and highway, for each world and year. No ditches: they would have to be dug into the land | `-RvNoVerges` | a road between two towns; nothing may stand on asphalt, at a crossing or in front of a gate; its cost (`-RvNoVerges` against without) |
| Rainforest towns had the clay houses of the desert | `art::BuildHut`: painted wood on posts, verandas, roofs of palm leaves, later more tin | `-RvNoHuts` | a town in the green part of the south; no roof may cut into the next house |
| One street lamp for all years | five: oil until 1885, then the old double one, a swan's neck from 1935, slim from 1972, flat from 2008 (`art::LampOf`). A street changes when its square is made again | none | a town in 1870, 1950, 1990 and 2010, also at night |
| Large harbours had rails for cranes and no cranes | cranes work while a cargo ship lies there, and come to rest slowly; ships with own cranes use them at small docks; people get a gangway | `-RvNoCranes` | a dock of size 3 with a cargo ship; a ferry at a dock: the gangway ends at its deck |

## Not done

| Gap | Why it waits |
|---|---|
| Grass and crops of the land itself have no seasons (only woods and trees) | in `M_Land`; first see how the seasons of the trees look |
| Ditches beside country roads | need the shape of the land |
| Signal bridges over several tracks (`BuildGantry`) | the rules put each signal beside its own track. Only where two tracks leave no room for a mast |
| Depots for trains, buses and trams look the same in all years and worlds | next |
| The toy world has no vehicles of its own; it has only its cargo, houses and industries | large; ask first |
| Town halls, schools, churches and halls in the rainforest are those of the mild world | next to the huts they look a little strange |
| Fish that jump, somebody who sits on a bench (`PoseFish`, `PoseSitter`) | small |

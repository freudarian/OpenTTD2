# Icons for buttons

`rvart/icon.h` draws 260 icons in the warm miniature style: for the tools, the windows, the vehicles, orders, views of the map, weather and all 32 cargos. There are no meshes and no assets: code gives the pixels, like the [faces](FACES.md). All designs are our own.

```cpp
IconArt art;
art.icon = Icon::Station;
art.badge = Badge::Plus;              // Optional: a small sign in the lower right corner. This one is "new station".
art.size = 48;                        // Pixels on the screen, square.
art.accent = ...;                     // Optional, linear: the colour of a company, for vehicles, roofs and flags.
std::vector<uint8_t> pixels = DrawIcon(art);   // RGBA, sRGB, alpha not multiplied, from the top row down.
```

- **All in one texture:** `DrawIcons(64, 16, width, height)` gives one picture; icon `i` lies in column `i % 16` and row `i / 16`. All 260 take about half a second at 64 pixels, so do it once on a worker thread while the game loads. Then draw each with `DrawTexture` or `FCanvasTileItem` with `SE_BLEND_Translucent` and the UV of its cell.
- In Unreal: `UTexture2D::CreateTransient(width, height, PF_R8G8B8A8)` with `SRGB` on, keep it in a `UPROPERTY`.
- **Size:** draw at the size on the screen, so at `size * S` of the window. Icons are sharp from 24 pixels; 32 for small buttons, 48 to 64 for the bar. Without mips a texture of 64 looks rough at 24: make a second one of the right size.
- **Not available:** draw the same icon with 35% opacity. Chosen: a lighter button behind it. The colours of the icon never have to change.
- **On light paper:** `edge` is the colour of the rim. The light one is for dark panels. Take `Rgb(0x5A4A42)` on paper, because some icons are white.
- **Always with words nearby:** show `name (key)` in a tooltip after a short wait, and keep the word beside the icon where there is room, for example on the bar in the first year. Amounts, names and dates stay text.
- A new icon goes at the end of its row in `RV_ART_ICONS`. Never save the number of an icon. The cargos must keep the order of `rv::Cargo`: `Icon(int(Icon::People) + int(cargo))`. For cargos of add-ons take `Icon::Goods`.

## Which icon for which button

| In the game | Icon |
|---|---|
| Bar: Look, Raise, Lower, Smooth, Flatten | `Look`, `Raise`, `Lower`, `Smooth`, `Flatten` |
| Bar: Road, Track, Station, Depot, Signal, Train, Remove, Undo | `Street`, `Track`, `Station`, `Depot`, `Signal`, `Train`, `Remove`, `Undo` |
| Kinds of roads (K) | `Street`, `Country`, `Avenue`, `Highway`, `Footpath`, `Cycleway`, `Canal`; `OneWay`, `TramRails` |
| Kinds of tracks | `Track`, `Wires`, `Monorail`, `Maglev` |
| Kinds of stations | `Station`, `BusStop`, `TruckStop`, `Yard`, `Dock`, `Airport`, `Helipad`; `Shipyard` for ships to be bought |
| Signals | `Signal`, `PathSignal`, with `OneWay` |
| Bridges and what lies beside (J, V) | `Bridge`, `OpenBridge`, `Tunnel`, `Design`, `Wall`, `Steps`, `House` |
| Windows: Money, Towns, Industries, Stations, News, Companies, Game | `Money`, `Towns`, `Industries`, `Station`, `News`, `Companies`, `Game` |
| Map (M), names, screenshots | `Map`, `Sign`, `Camera` |
| Speed of the game | `Pause`, `Play`, `Fast`, `Fastest` |
| Borrow, pay back | `Loan` with `Badge::Plus` and `Badge::Minus` |
| Window of a vehicle: run, stop, turn, pass a signal, to the depot, sell, copy, follow, orders | `Start`, `Halt`, `TurnRound`, `PassSignal`, `ToDepot`, `Sell`, `Copy`, `Camera`, `Orders` |
| Orders: skip, remove, wait, full load, unload, transfer, condition, shared | `SkipOrder`, `Bin`, `Wait`, `FullLoad`, `Unload`, `Transfer`, `Condition`, `Shared` |
| Every window: show, back, close, scroll | `Place`, `Back`, `Close`, `Up`, `Down` |
| Music player: no sound, the song before, pause, play, the next song | `Mute`, `PreviousSong`, `Pause`, `Play`, `NextSong` |
| Sound groups: everything, vehicles, stations and towns, weather, news, building | `Sound`, `Train`, `Towns`, `Rain`, `News`, `Remove` |
| Save, load | `Save`, `Load` |
| Company: tracks open to them, stations shared, buy it | `Track` or `Station` with `Badge::Check` or `Badge::Cross`; `Companies` with `Badge::Coin` |
| What is here (`Fact::About`): thing, owner, town, ground, height, water, limit, bridge, trees, station, work, price, rule | `Info`, `Owners`, `Towns`, `Country`, `Cliff`, `Water`, `Speed`, `Bridge`, `Trees`, `Station`, `Industries`, `Money`, `Warning` |
| Views of the map (`MapView`): network, owners, towns, service, traffic, industries, flows | `Track`, `Owners`, `Towns`, `Catchment`, `Traffic`, `Industries`, `Flows` |
| News (`NewsGroup`): arrivals, industries, companies, money, vehicles, accidents, towns, stations, advice | `Finish`, `Industries`, `Companies`, `Money`, `Train`, `Crash`, `Towns`, `Station`, `Info` |
| Opinion of a town | `Happy`, `Fair`, `Sad` |
| Favours of a town: adverts, road works, statue, new buildings, exclusive rights, bribe | `Adverts`, `RoadWorks`, `Statue`, `NewBuildings`, `Exclusive`, `Bribe` |
| Map and views: heights, noise, see-through | `Heights`, `Noise`, `SeeThrough` |
| Windows: keep open, roll up, unroll | `Pinned`, `RollUp`, `Unroll` |
| Settings: full screen, keys, mouse, currency, quality of the picture, disasters, rules | `FullScreen`, `Keyboard`, `Mouse`, `Currency`, `Quality`, `Disaster`, `Rules` |
| News of a first arrival | `Feast` |
| Bars to build with, what was missing | `Aqueduct`, `TramStop`, `DepotRoad`, `DepotTram`, `Hangar`, `WaypointRoad`, `WaypointAir`, `ConvertRoad` |
| Placing: turn, mirror or other side, join a station | `Rotate`, `Mirror`, `Join` |
| Drawing: straight, free curves, keep one slope, metres between signals, length of a platform | `Straight`, `Curve`, `KeepSlope`, `Spacing`, `Ruler` |
| Map view "Beautiful land", and a line with extra payment for its view; map view "Full shops", and the shelves in the window of a town | `Scenic`, `Shops` |
| Great works of a town, by kind; while it looks for a sponsor with `Badge::Plus` | `Park`, `MarketHall`, `Theatre`, `Stadium` |

The rest is for windows that the game does not have yet: new game (`Dice`, `Settings`, `Rivals`), players (`Host`, `Players`, `Chat`, `Locked`), vehicles (`Refit`, `Service`, `Renew`, `Timetable`, `Group`, `Filter`, `Sort`), terrain (`Slope`, `Terrace`, `Cliff`, `Beach`, `Plant`, `Fell`, `BuyLand`) and so on. `NameOf` gives the names.

# Pictures of what a player can choose

For the small windows of the bars: every kind of depot, station, stop, dock, airport, bridge, track, road and signal. `rvart/choice.h` has the list, and `pictures/choices/NAME.png` the pictures: 360 x 270 pixels with a transparent background. There is one set for light and dark paper. They are drawn from the game's own models, so they show what one gets.

    NameOf(Choice::DepotTrain);     // "DepotTrain": the name of the file without ".png".
    ChoiceOf("DepotTrain");         // Back again, or End.

- **Size:** 4 to 3. Good from 120 x 90 units. They still read at 80 x 60. Make them smaller with mipmaps or a good filter, never larger than their pixels.
- **In a window:** on a `Skin::Button` with 4 units around it, the chosen one on `Skin::ButtonOn` or with a rim in the colour of the company, and the name below it. A choice that is not possible yet (its year has not come): the picture in grey at 45%, with the year.
- **In Unreal:** import them as textures without compression artefacts (UserInterface2D, sRGB, with mipmaps), or load them at the start with `FImageUtils::ImportFileAsTexture2D` from a folder that is packaged as loose files. Not tried here.

## Which picture for which choice

| Choice in the rules | Pictures |
|---|---|
| `rv::Rail`: Plain, Electric, Monorail, Maglev | `TrackPlain`, `TrackElectric`, `TrackMonorail`, `TrackMaglev` |
| `RailTool::Depot` on that kind of track | `DepotTrain`, `DepotElectric`, `DepotMonorail`, `DepotMaglev` |
| `StopKind::Rail`, by `StationStyle`: Halt, Village, Town, Glass | `StationHalt`, `StationVillage`, `StationTown`, `StationGlass` |
| The same with `along`: beside a track that is there | `PlatformBeside` |
| The same with `door`: a second entrance | `StationEntrance` |
| `RailTool::Waypoint` | `WaypointRail` |
| `RailTool::Signal`: Path, the same with `one_way`, Block, Entrance, Exit, Combined. `SignalLook::Arms` | `ArmsPath`, `ArmsOneWay`, `ArmsBlock`, `ArmsEntrance`, `ArmsExit`, `ArmsCombined` |
| The same with `SignalLook::Lamps` | `LampsPath`, `LampsOneWay`, `LampsBlock`, `LampsEntrance`, `LampsExit`, `LampsCombined` |
| `RoadKind`, in its order | `RoadStreet`, `RoadCountry`, `RoadAvenue`, `RoadHighway`, `RoadTramway`, `RoadFootpath`, `RoadCyclepath`, `RoadLane` |
| `RoadTool::Yard` and `RoadTool::TramYard` | `DepotRoad`, `DepotTram` |
| `StopKind::Bus` with `bays` 0, 1, 2 or more, and with `cover` | `BusStop`, `BusBay`, `BusYard`, `BusHall` |
| `StopKind::Truck`, the same | `TruckStop`, `TruckBay`, `TruckYard`, `TruckHall` |
| For trams (`rails`), the same without the single bay | `TramStop`, `TramYard`, `TramHall` |
| `RoadTool::Point` | `WaypointRoad` |
| `Kind::Canal`, and what comes by itself on a slope and over a valley | `Canal`, `Lock`, `Aqueduct` |
| `HarbourTool::Shipyard` and `HarbourTool::Buoy` | `Shipyard`, `Buoy` |
| `StopKind::Dock` with `bays` 1, 2, 3 | `DockLanding`, `DockQuay`, `DockHarbour` |
| `StopKind::Air` with `bays` 1 to 6 | `AirportGrass`, `AirportTown`, `AirportCity`, `AirportLarge`, `Heliport`, `HeliportHangar` |
| `roof`: a landing on the headquarters | `RoofLanding` |
| Hangars of an airport | `Hangar` |
| `BridgeKind`: Timber to Tube | `BridgeTimber`, `BridgeStone`, `BridgeIron`, `BridgeSteel`, `BridgeConcrete`, `BridgeSteelArch`, `BridgeHanging`, `BridgeCables`, `BridgeTube` |
| A bridge that opens for ships | `BridgeOpening` |
| `Bed::Tunnel` | `Tunnel` |
| Pages of the help (`Docs/help.md`) that have no fitting one above | `HelpSignals`, `HelpOrders`, `HelpIndustry`, `HelpTown`, `HelpTime`, `HelpTogether`, `HelpKeys` |
| The scenarios of the game: `Tale` and the key of `rv/tales.h` | `TaleRiver`, `TaleIslands`, `TaleWinter`, `TalePass`, `TaleDesert` |

`BridgeKind::Auto`: the picture of what `BestBridge` gives, with `Badge::Star` on it. A point in the air has no model: use the icon `WaypointAir`.

## Changing them

`tools/vehicles.py` draws all vehicles for the shop, with the same two programs: see its first lines.

`tools/choices.cpp` makes the scenes and `tools/choices.py` draws them with Blender as a Python module (`bpy`). After a change of a model:

    tools/choices.sh BUILD/rvart_choices PYTHON            # All, about 15 minutes.
    tools/choices.sh BUILD/rvart_choices PYTHON BusStop    # Only this one.

Add new names at the end of their group; the numbers are never saved. Three things are not as in the game, so that they are clear: aircraft are larger, runways lie closer to the terminal, and signals stand deeper in the ground.

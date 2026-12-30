"""Riverfold: an example of the five bars to build with. build_bars.py rvart_panels picture-of-the-game.png out.png"""
import sys
import bar_sheet as sheet

b = sheet.b
ROWS = [
    [('Train', 3), None, ('Track', 3), ('Curve', 1), ('Remove', 4), None, ('Depot', 2), ('Waypoint', 3), ('Station', 2), ('Entrance', 2), ('Signal', 3), None, ('Bridge', 1), ('OpenBridge', 1), ('Tunnel', 1), None, ('Convert', 1), ('Closed', 3)],
    [('Bus', 1), None, ('Street', 1), ('Curve', 1), ('Remove', 4), None, ('DepotRoad', 2), ('WaypointRoad', 1), ('BusStop', 2), ('TruckStop', 2), ('Yard', 2), ('Hall', 2), None, ('OneWay', 1), ('Roundabout', 1), ('Priority', 1), ('Toll', 1), None, ('Bridge', 1), ('OpenBridge', 1), ('Tunnel', 1), ('ConvertRoad', 1)],
    [('Tram', 9), None, ('TramRails', 9), ('Curve', 9), ('Remove', 4), None, ('DepotTram', 9), ('WaypointRoad', 9), ('TramStop', 9), ('Yard', 9), ('Hall', 9), None, ('Bridge', 9), ('Tunnel', 9), ('ConvertRoad', 9)],
    [('Ship', 5), None, ('Canal', 5), ('Lock', 5), ('Remove', 4), None, ('Shipyard', 5), ('Dock', 5), ('Buoy', 5), ('Aqueduct', 5), ('River', 5)],
    [('Aircraft', 6), None, ('Airport', 6), ('Helipad', 6), ('Remove', 4), ('Hangar', 6), ('WaypointAir', 6), None, ('Rotate', 6), ('Mirror', 6), ('Noise', 6)],
]
for i, row in enumerate(ROWS):
    sheet.bar(row, 120 + i * 190, 1, {1: 3, 4 + i: 1})
b.picture.convert('RGB').save(sys.argv[3])

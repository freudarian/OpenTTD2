#include "kit.h"
#include "rvart/town.h"

namespace rv::art {

/** The same piece again and again, as it would stand in a wall. */
static void MakePanel(Shape &s, int i)
{
	const bool corner = i == piece::GLASS_CORNER_PANEL, pair = i == piece::GLASS_PAIR || i == piece::MODERN_PAIR;
	const Shape one = MakePiece(corner ? piece::GLASS_CORNER : i <= piece::GLASS_PAIR ? piece::GLASS_WALL : piece::MODERN_WALL + 2);
	for (int bay = 0; bay < (corner || pair ? 1 : PANEL_BAYS); bay++) for (int floor = 0; floor < (pair ? 2 : PANEL_FLOORS); floor++) for (Triangle t : one.triangles) {
		for (V3 &p : t.p) p = p + V3{0, bay * CITY_BAY, floor * CITY_FLOOR};
		s.triangles.push_back(t);
	}
}

Shape MakePiece(int i)
{
	Shape s;
	if (i < piece::ROOFS) { for (int b = 0; b < BODIES; b++) for (int f = 0; f < FINISHES; f++) if (Allows(static_cast<Body>(b), static_cast<Finish>(f)) && WallPiece(b, f) == i) MakeWalls(s, static_cast<Body>(b), static_cast<Finish>(f)); }
	else if (i < piece::FEET) MakeRoof(s, static_cast<Body>((i - piece::ROOFS) / COVERS), static_cast<Cover>((i - piece::ROOFS) % COVERS));
	else if (i < piece::WINDOW) MakeFoot(s, static_cast<Body>(i - piece::FEET));
	else if (i == piece::DEPOT_FRONT || i == piece::DEPOT_DOOR) MakeWorksWall(s, i);
	else if (i >= piece::ADOBE_GATE && i <= piece::VAULT_END) MakeAdobe(s, i);
	else if (i >= piece::GLASS_PANEL && i <= piece::GLASS_CORNER_PANEL) MakePanel(s, i);
	else if (i >= piece::TOY_BUTTONS && i <= piece::TOY_METEOR) MakeToyDress(s, i);
	else if (i >= piece::BODY_LONG) MakeLife(s, i);
	else if (i >= piece::STREET_CLOCK) MakeYard(s, i);
	else if (i >= piece::WALL_GRASS) MakeNature(s, i);
	else if (i >= piece::BODY_SUIT_A) MakeLife(s, i);
	else if (i >= piece::STATION_BLOCKS) MakeToyStation(s, i);
	else if (i >= piece::ROAD_LIGHT_POLE_OLD) MakeRoadside(s, i);
	else if (i >= piece::LOAD_BUNKER) MakeStreetWorld(s, i);
	else if (i >= piece::CAR_TALL) MakeRoadCar(s, i);
	else if (i >= piece::LAMP_TOY) MakeStreetWorld(s, i);
	else if (i >= piece::PORT_STORE_LOG) MakePortWorld(s, i);
	else if (i >= piece::HANGAR_WORK) MakeAirport(s, i);
	else if (i >= piece::HARBOUR_SIDE) MakeHarbour(s, i);
	else if (i >= piece::TOY_AXLE) MakeToyVehicle(s, i);
	else if (i >= piece::VIEW_DECK) MakePlace(s, i);
	else if (i >= piece::GREAT_BAY) MakeGreat(s, i);
	else if (i >= piece::BRAMBLE) MakeFence(s, i);
	else if (i >= piece::MURAL_TRAIN) MakeCityWall(s, i);
	else if (i >= piece::ROAD_HALL_WOOD) MakeRoadside(s, i);
	else if (i >= piece::DEPOT_WOOD) MakeWorksWall(s, i);
	else if (i >= piece::HUT_BLANK) MakeAdobe(s, i);
	else if (i >= piece::FIELD_POST) MakeFence(s, i);
	else if (i >= piece::PEBBLES) MakeBank(s, i);
	else if (i >= piece::SITE_GROUND) MakeBuild(s, i);
	else if (i >= piece::CANOPY_TILE) MakeStation(s, i);
	else if (i >= piece::HEAD_CLAD) i == piece::HEAD_CLAD ? MakeWorksPart(s, i) : MakeWorksYard(s, i);
	else if (i >= piece::LOG_BLANK) MakeWorksWall(s, i);
	else if (i >= piece::ROW_BOAT) MakeShore(s, i);
	else if (i >= piece::ADOBE_BLANK) MakeAdobe(s, i);
	else if (i >= piece::GARDEN_SHED) MakeYard(s, i);
	else if (i >= piece::LIGHT_POOL) MakeNight(s, i);
	else if (i >= piece::SIGN_GIVE) MakePlace(s, i);
	else if (i >= piece::AIRSHIP) MakeTrouble(s, i);
	else if (i >= piece::HEAD_BADGE) MakeHead(s, i);
	else if (i == piece::LIGHT_BEAM) MakeLandmark(s, i);
	else if (i >= piece::STATION_HALT) MakeStationLook(s, i);
	else if (i >= piece::BODY_GENT) MakeLife(s, i);
	else if (i >= piece::LIGHT_TOWER) MakeLandmark(s, i);
	else if (i >= piece::LEAF_ROAD) MakeLeaf(s, i);
	else if (i >= piece::GLIDE_SKI) MakeGlideTrain(s, i);
	else if (i >= piece::BEAM_TYRE) MakeBeamTrain(s, i);
	else if (i >= piece::BEAM_FOOT) MakeWay(s, i);
	else if (i >= piece::ROAD_DEPOT_HALL) MakeRoadside(s, i);
	else if (i >= piece::GEAR_TWO_LOW) MakePlane(s, i);
	else if (i >= piece::STRIP_LAMP) MakeAirport(s, i);
	else if (i >= piece::RIG_DECK) MakeRig(s, i);
	else if (i >= piece::DANDELION) MakePlane(s, i);
	else if (i >= piece::DOCK_WOOD) MakeHarbour(s, i);
	else if (i >= piece::OTTER) MakeShip(s, i);
	else if (i >= piece::CANAL_EDGE) MakeCanal(s, i);
	else if (i >= piece::VAN_WAGON) MakeWagon(s, i);
	else if (i >= piece::MOTOR_BOGIE) MakePower(s, i);
	else if (i >= piece::MOLEHILL) MakeSteam(s, i);
	else if (i >= piece::WHEEL_CAR) MakeRoadCar(s, i);
	else if (i >= piece::HAZEL_TRAM) MakeRoadTram(s, i);
	else if (i >= piece::MAGPIE) MakeRoadTruck(s, i);
	else if (i >= piece::WHEEL_SPOKES) MakeRoadPart(s, i);
	else if (i >= piece::STAND) MakeCityPark(s, i);
	else if (i >= piece::MODERN_BASE) MakeCityModern(s, i);
	else if (i >= piece::STONE_PORCH) MakeCityPart(s, i);
	else if (i >= piece::CITY_FOOT) MakeCityWall(s, i);
	else if (i >= piece::BUTTONS) MakeWorksToy(s, i);
	else if (i >= piece::POND) MakeWorksWarm(s, i);
	else if (i >= piece::PORT_LEGS) MakeWorksTrade(s, i);
	else if (i >= piece::SAW_TOOTH) MakeWorksHeavy(s, i);
	else if (i >= piece::TANK) MakeWorksMore(s, i);
	else if (i >= piece::TRUSS) MakeSpan(s, i);
	else if (i >= piece::ARCH_WINDOW) MakeVillage(s, i);
	else if (i >= piece::SIGNAL_POST) MakeLine(s, i);
	else if (i >= piece::KESTREL) MakeTrain(s, i);
	else if (i >= piece::PAVING) MakeWorksYard(s, i);
	else if (i >= piece::STACK_FOOT) MakeWorksPart(s, i);
	else if (i >= piece::BRICK_BLANK) MakeWorksWall(s, i);
	else if (i >= piece::BEECH) MakeFarTree(s, i);
	else if (i >= piece::EDGE) MakeStation(s, i);
	else if (i >= piece::HAZEL) MakeNature(s, i);
	else if (i >= piece::OAK) MakeTree(s, i);
	else if (i >= piece::PICKETS && i < piece::STREET_LAMP) MakeGarden(s, i);
	else MakeFitting(s, i);
	return s;
}

} // namespace rv::art

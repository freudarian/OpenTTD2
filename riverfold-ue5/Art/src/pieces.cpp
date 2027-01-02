#include "rvart/soft.h"
#include "kit.h"
#include "rvart/local.h"

namespace rv::art {

/** The same piece again and again, as it would stand in a wall. */
static void MakePanel(Shape &s, const PanelKind &kind)
{
	const Shape one = MakePiece(kind.one);
	for (int a = 0; a < kind.na; a++) for (int b = 0; b < kind.nb; b++) for (Triangle t : one.triangles) {
		for (V3 &p : t.p) p = p + kind.a * a + kind.b * b;
		s.triangles.push_back(t);
	}
}

/** Many pieces in one, with their colours. */
static void MakeWhole(Shape &s, const std::vector<Placement> &parts)
{
	for (const Placement &p : parts) {
		const V3 by = p.stretch * p.scale;
		for (Triangle t : MakePiece(p.piece).triangles) {
			for (V3 &v : t.p) v = p.frame.At({v.x * by.x, v.y * by.y, v.z * by.z});
			for (V3 &n : t.n) n = Norm(p.frame.Way({n.x / by.x, n.y / by.y, n.z / by.z}));
			if (t.paint.tinted) { t.paint.tinted = p.tint.x < 0; const V3 c = t.paint.tinted ? -p.tint : p.tint; t.paint.rgb = {t.paint.rgb.x * c.x, t.paint.rgb.y * c.y, t.paint.rgb.z * c.z}; }
			s.triangles.push_back(t);
		}
	}
}

Shape MakePiece(int i)
{
	if (i == piece::TALL_FOOT) i = piece::CITY_FOOT;
	Shape s;
	for (const PanelKind &kind : PanelKinds()) if (kind.piece == i) { MakePanel(s, kind); return s; }
	if (i >= piece::CAB_BRASS && i < piece::DRIVER_HOOD + piece::DRIVER_HOODS) return MakeCab(i);
	if (i >= piece::LOCAL_HANGAR && i <= piece::LOCAL_LAST) { MakeWhole(s, PartsOfLocal(i)); return s; }
	if (i < piece::ROOFS) { for (int b = 0; b < BODIES; b++) for (int f = 0; f < FINISHES; f++) if (Allows(static_cast<Body>(b), static_cast<Finish>(f)) && WallPiece(b, f) == i) MakeWalls(s, static_cast<Body>(b), static_cast<Finish>(f)); }
	else if (i < piece::FEET) MakeRoof(s, static_cast<Body>((i - piece::ROOFS) / COVERS), static_cast<Cover>((i - piece::ROOFS) % COVERS));
	else if (i < piece::WINDOW) MakeFoot(s, static_cast<Body>(i - piece::FEET));
	else if (i == piece::DEPOT_FRONT || i == piece::DEPOT_DOOR) MakeWorksWall(s, i);
	else if (i == piece::STATION_WAVE || i == piece::STATION_WAVE_PART) MakeStationLook(s, i);
	else if ((i >= piece::NORTH_GABLE && i <= piece::NORTH_PANE) || i == piece::LANE_CLOTH || i == piece::LANE_ARCH) MakeLocal(s, i);
	else if (i >= piece::STAIRS_COLD && i <= piece::FOOTBRIDGE_TOY) MakeStation(s, i);
	else if (i >= piece::STATUE_COLD && i <= piece::STATUE_TOY) MakeLocal(s, i);
	else if (i >= piece::OWNER_STATUE_COLD && i <= piece::OWNER_STATUE_TOY) MakeBuild(s, i);
	else if (i >= piece::PRIMROSE && i <= piece::QUICK_STABLE) MakeTrainNew(s, i);
	else if (i >= piece::PORPOISE && i <= piece::ROTOR_SAIL) MakeShip(s, i);
	else if (IsSoft(i)) { const SoftBody b = MakeSoft(i); for (size_t k = 0; k < b.corners.size(); k++) { const auto &c = b.corners[k]; s.triangles.push_back({{c[0].p, c[1].p, c[2].p}, {c[0].n, c[1].n, c[2].n}, b.paint[k]}); } }
	else if (i >= piece::SITTER_HAT && i <= piece::WINDOW_FOLK_CAP) MakeBoard(s, i);
	else if (i >= piece::COACH_HOUSE && i <= piece::COACH_WAY) MakeCoach(s, i);
	else if (i >= piece::GLASS_MAIN && i <= piece::GARDEN_LAWN) MakeLarge(s, i);
	else if (i >= piece::STAG_BEETLE && i <= piece::GINKGO_TRAM) MakeRoadNew(s, i);
	else if (i >= piece::TERMINAL_FOLD && i <= piece::TERMINAL_WAVE_END) MakeAirport(s, i);
	else if (i >= piece::SPARROW && i <= piece::GEAR_SIX) MakePlane(s, i);
	else if (i >= piece::HORSE && i <= piece::CART_TOY) MakeCart(s, i);
	else if (i == piece::TRACK_POLE || i == piece::TRACK_SPAN) MakeFence(s, i);
	else if (i >= piece::ADOBE_GATE && i <= piece::VAULT_END) MakeAdobe(s, i);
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

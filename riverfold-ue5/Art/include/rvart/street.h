// Riverfold: houses put together from pieces by rules. The engine makes a mesh of each piece once, and the game only places them.
#pragma once
#include "rvart/safe.h"
#include "shape.h"
#include <bit>
#include <string>

namespace rv::art {

/* ---- Pieces. ---- */

/** Bodies of houses, chosen for what small towns are made of. */
enum class Body : uint8_t {
	Gable,   ///< Narrow house with its gable to the street. The upper floor sticks out.
	Cottage, ///< Low and wide, with rooms under the roof.
	Merchant, ///< Tall and narrow, with a stepped gable.
	Shop,    ///< Shop with a home above it.
	Corner,  ///< House with a wing to the street, and its door in the corner.
	Station, ///< Railway station between two low wings, with a door on both sides. See station.h.
	Farm,    ///< Low house against a barn with large doors.
	Row,     ///< One house of a row. Walls between the houses rise above the roof, so any number can touch.
	Inn,     ///< Long house with an arch for coaches below a gable.
	Chapel,  ///< Small hall with a bell in a tower on its roof.
	Church,  ///< Long hall with side arms and a tower with a spire.
	School,  ///< Long house with large windows, a gable in the middle and a bell.
	Villa,   ///< Large house with a gable and a tower on the corner.
	Twin,    ///< Two houses under one wide roof.
	Workshop, ///< Forge or joinery: a hall with a large door against a low house.
	Cabin,   ///< North: low house of logs, wide, with a deep roof and a gable over the door.
	Loft,    ///< North: a small ground floor below a wider upper floor.
	Lodge,   ///< North: high house with a very steep roof and a wing to the street.
	ToyCake, ///< Toy world: a small house with a roof like icing.
	ToyBlocks, ///< Toy world: a small box on a wide one.
	ToyTower, ///< Toy world: high and narrow, with a pointed roof.
	End
};
enum class Finish : uint8_t { Plaster, Brick, Timber, Boards, Stone, Log, Block, Cake, End };
/** The order of rv::Climate. Hot is the south. */
enum class Clime : uint8_t { Mild, Cold, Hot, Toy };
/** The part of the cabins of the north with grass on their roof, 0 to 1. All others have dark wood or slate. */
constexpr double GRASS_ROOFS = 0;
/** For the north Pantile stands for grass and Slate for wooden shingles; in the toy world they are scales and icing. */
enum class Cover : uint8_t { Pantile, Slate, End };

constexpr int BODIES = static_cast<int>(Body::End), FINISHES = static_cast<int>(Finish::End), COVERS = static_cast<int>(Cover::End);
constexpr int HOUSES = 5; ///< The bodies before the station.
/** Finishes that each body can have, as bits. Only these walls are made. */
constexpr uint8_t FINISHES_OF[BODIES] = {0b01111, 0b11111, 0b01111, 0b01111, 0b11111, 0b01111, 0b11111, 0b11011, 0b10111, 0b11011, 0b10011, 0b10011, 0b10011, 0b01011, 0b01110, 0b0100000, 0b0101000, 0b0101000, 0b10000000, 0b11000000, 0b11000000};
constexpr bool Allows(Body body, Finish finish) { return (FINISHES_OF[static_cast<int>(body)] >> static_cast<int>(finish) & 1) != 0; }
/** Number of the piece for the walls of a body. */
constexpr int WallPiece(int body, int finish)
{
	int n = std::popcount(static_cast<unsigned>(FINISHES_OF[body] & ((1 << finish) - 1)));
	for (int i = 0; i < body; i++) n += std::popcount(FINISHES_OF[i]);
	return n;
}
constexpr int WINDOWS = 4, DOORS = 4, CHIMNEYS = 3, SIGNS = 4;

/** Numbers of the pieces. Walls, roofs and feet come first, for each body. */
namespace piece {
	constexpr int WALLS = 0, ROOFS = WallPiece(BODIES - 1, FINISHES), FEET = ROOFS + BODIES * COVERS;
	enum : int {
		WINDOW = FEET + BODIES,
		ATTIC = WINDOW + WINDOWS, ///< Small window in a gable.
		SHOP_WINDOW, BLIND,       ///< Blind: a niche in place of a window, where a neighbour stands close.
		DOOR,
		SHUTTERS = DOOR + DOORS, FLOWER_BOX,
		DORMER, ORIEL, HOOD, PORCH, WALL_LAMP, AWNING,
		SIGN,
		CHIMNEY = SIGN + SIGNS,
		VANE = CHIMNEY + CHIMNEYS, STEP, IVY,
		PICKETS, GATE, HEDGE, BUSH, FLOWERS, BENCH, BARREL, POTS, LOGS, CRATES, BICYCLE, LAUNDRY, STREET_LAMP,
		OAK, BIRCH, SPRUCE, PINE, POPLAR, WILLOW, APPLE,
		HAZEL, GORSE, FERN, REEDS, GRASS, MEADOW,          ///< Wild plants.
		BOULDER, ROCKS, LEDGE, STUMP,
		EDGE,                                              ///< 1 m of the edge of a platform. See station.h for all below.
		CANOPY, CANOPY_END, CANOPY_POSTS, CANOPY_SLIM, CANOPY_SLIM_END, CANOPY_SLIM_POSTS, ///< Bays of 5 m, a gable for each end, and posts between them.
		PLATFORM_LAMP, CLOCK, HAND_HOUR, HAND_MINUTE, WALL_CLOCK, NAME_BOARD, NAME_SIGN, TIMETABLE,
		PLATFORM_BENCH, TUB, LUGGAGE, BIN,
		STAIRS, FOOTBRIDGE,
		BEECH, PALM, ACACIA, CACTUS, JUNGLE, LOLLY, CONE,  ///< Trees for the other climates.
		SPRUCE_SNOW, PINE_SNOW, BIRCH_SNOW, WILLOW_SNOW, HAZEL_SNOW,
		BARE, BARE_SPRUCE,                                 ///< Trees in their last years.
		BRICK_BLANK, BRICK_WINDOW, BRICK_DOOR, BRICK_TALL, BRICK_GATE, BRICK_CORNER, BRICK_GABLE_SMALL, BRICK_GABLE_LARGE, ///< Industry. See industry.h for all below.
		WOOD_BLANK, WOOD_WINDOW, WOOD_DOOR, WOOD_GATE, WOOD_CORNER, WOOD_GABLE_SMALL, WOOD_GABLE_LARGE,
		WORKS_ROOF,                                        ///< Small with tiles, small with slates, and the same for large.
		CORNICE = WORKS_ROOF + 4, MONITOR, MONITOR_END, WORKS_FOOT,
		STACK_FOOT, STACK, STACK_TOP, COOLER, HEADFRAME, WINDING_WHEEL,
		CONVEYOR, TRESTLE, CONVEYOR_HEAD, BELT_GOODS, HEAP, SILO, SILO_TOP, HOIST, WIND_PUMP, WIND_WHEEL,
		PAVING, RAILS, TUB_COAL, SACKS, SACK, HAY, TROUGH, FENCE, CART,
		COW, COW_HEAD, COW_TAIL, COW_LYING, HEN,
		CROP_GREEN, CROP_RIPE, STUBBLE, FURROWS, STOOK, SCARECROW,
		KESTREL, KESTREL_AXLE, KESTREL_AXLE_SMALL, KESTREL_COUPLING, KESTREL_ROD, KESTREL_PISTON, KESTREL_COAL, ///< Trains. See train.h.
		COACH, COAL_WAGON, GRAIN_WAGON, BOGIE, BOGIE_AXLE, LOAD_LUMPS, LOAD_GRAIN,
		SIGNAL_POST, SIGNAL_POST_LOW, SIGNAL_LAMP, SIGNAL_ARM_PATH, SIGNAL_ARM_BLOCK, SIGNAL_ARM_ENTRANCE, SIGNAL_ARM_EXIT, SIGNAL_MAST, SIGNAL_MAST_LOW, SIGNAL_HEAD, SIGNAL_LENS, SIGNAL_PLATE, SIGNAL_ARROW, GANTRY, GANTRY_LEG, ///< Along the track. See line.h.
		DEPOT_FRONT, DEPOT_DOOR, DEPOT_SIGN, WATER_TOWER, WATER_CRANE,
		GATE_POST, GATE_ARM, CROSS_SIGN, CROSS_PLANKS,
		ARCH, ARCH_VAULT, PIER, PIER_CAP, PARAPET, PARAPET_POST, PARAPET_LAMP, GIRDER, BRIDGE_FLOOR, RAILING, RAILING_POST,
		ARCH_WINDOW, TALL_WINDOW, ROSE, GREAT_DOOR, BARN_DOOR, COACH_GATE, LOUVRE, HAY_DOOR, WIDE_WINDOW, ///< Village. Openings first, in the order of Slot::Kind.
		BUTTRESS, CROSS, STEPS_WIDE, RAMP, INN_SIGN, TABLE, NOTICE, SWING, HOPSCOTCH,
		TRUSS, TRUSS_TOP, PORTAL, RIB, HANGER, BRACE, CABLE, TOWER_LEG, TOWER_BEAM, TOWER_TOP, ///< Larger bridges, tunnels and wires. See line.h.
		CONCRETE_DECK, CONCRETE_PIER, CONCRETE_HEAD, RAIL_PLAIN, BENT, TIMBER_DECK, RAIL_TIMBER, TUBE_TRACK, TUBE_ROAD,
		MOUTH_TRACK, MOUTH_ROAD, LINING_TRACK, LINING_ROAD, MAST, MAST_ARM, MAST_DROP, WIRE,
		MOUTH_DOUBLE, LINING_DOUBLE,
		TANK, TANK_SMALL, PUMPJACK, PUMPJACK_BEAM, PUMPJACK_CRANK, CRANE_FOOT, CRANE_MAST, CRANE_TOP, DERRICK, DERRICK_TOP, ///< More industries. See industry.h.
		LOG_STACK, PLANKS, ROLLERS, LOG, SAW_BENCH, ROCK_FACE, STONES, WORN, TIMBER_CART,
		SAW_TOOTH, FURNACE, SKIP, COLUMN_FOOT, COLUMN_RING, COLUMN_TOP, PIPES, FLARE_TOP, GIANT_CAN, BOAT, NET_RACK, FISH_BOXES, STEEL_STACK,
		PORT_LEGS, BOLLARD, CARGO, TOWER_JIB, HOUSE_FRAME, MIXER, BANK_FRONT, PAPER_ROLLS, ROOF_VENT,
		POND, WHEEL_STAND, WATER_WHEEL, WATCHTOWER, TOWN_TANK, CITRUS, CITRUS_GREEN, FRUIT_BOXES, RUBBER_TREE, RUBBER_SHEETS,
		BUTTONS, YARN_BALL, TOY_MILL, TOY_SAILS, BREEZE_BODY, PINWHEEL, PAINT_POND, MOONBERRY, TOY_TOWER, KITE, BEAR, BEAR_HEAD, JAM_JAR, YARN_PLANT,
		CITY_FOOT, BASE_BLANK, BASE_WINDOW, BASE_DOOR, BASE_SHOP, BASE_GATE, ///< Larger town buildings, in bays. See town.h for all below.
		CITY_WALL,                                         ///< Blank, window, tall and balcony, for plaster, brick and stone.
		CITY_CORNER = CITY_WALL + 12,                      ///< The same three, and the ground floor.
		CITY_CORNICE = CITY_CORNER + 4, CITY_CORNICE_CORNER, MANSARD, MANSARD_DORMER, MANSARD_LOW, MANSARD_HIGH, BALUSTRADE, BALUSTRADE_POST, FLAT_ROOF, COPING, TURRET_FOOT, TURRET, TURRET_TOP, TOWER_ROOF,
		STONE_PORCH, PORTICO, GRAND_STEPS, CLOCK_GABLE, TOWN_SPIRE, FLAG_POLE, FLAG, DOME, HORN_SIGN, CARE_SIGN, POST_BOX, ROOF_HUT, ROOF_TANK, MARKET_SIDE, MARKET_FRONT, MARKET_ROOF, STALL,
		MODERN_BASE,                                       ///< Blank, window, door, shop and garage. Then blank, window, wide window and balcony.
		MODERN_WALL = MODERN_BASE + 5,
		MODERN_CORNER = MODERN_WALL + 4, MODERN_EDGE, MODERN_EDGE_CORNER, GLASS_BASE, GLASS_DOOR, GLASS_WALL, GLASS_CORNER_BASE, GLASS_CORNER, GLASS_EDGE_CORNER, GLASS_FOOT, LIFT_RAIL, LIFT_CAR,
		PLANTER, PARASOL, SUN_PANELS, MARKET_SIGN, TROLLEYS, PARK_LINE,
		STAND, STAND_CORNER, LIGHT_MAST, GOAL, LAWN, CIRCLE, SCORE_BOARD, FOUNTAIN, STATUE, BANDSTAND, KIOSK, AD_COLUMN, ROUND_BENCH, SLIDE, SANDPIT, ROSE_ARCH, SPOUT, ///< Stadium, squares and parks.
		WHEEL_SPOKES, WHEEL_DISC, WHEEL_TRUCK, BUS_DOOR, CRICKET, LADYBIRD, DRAGONFLY, SWALLOWTAIL, SWALLOWTAIL_BACK, BUS_JOINT, FIREFLY, ///< Buses. See road.h.
		MAGPIE, WAGTAIL, SWIFT, DONKEY, OX, BISON, MAMMOTH, TRAILER, ///< Mail vans and trucks.
		BED_FLOOR, BED_TIP, BED_TIP_END, BED_STAKE, BED_STAKE_END, BED_LOW, BED_LOW_END, BED_HEAD, BED_PEN, BED_PEN_END, BED_TANK, BED_TANK_END, BED_BOX, BED_BOX_END, BED_SAFE, BED_SAFE_END, ///< Bodies of trucks.
		HEAP_LOAD, LOG_LOAD, STACK_LOAD, SACK_LOAD, CRATE_LOAD, ROLL_LOAD,
		HAZEL_TRAM, LINDEN_TRAM, MAPLE_TRAM, MAPLE_TRAM_BACK, BIRCH_TRAM, OAK_TRAM, TRAM_JOINT, TRAM_BOGIE, PANTOGRAPH, TROLLEY_POLE, ///< Trams.
		WHEEL_CAR, CAR_TOURER, CAR_SALOON, CAR_ROUND, CAR_WAGON, CAR_FINS, CAR_VAN, CAR_BOXY, CAR_MODERN, ///< Private cars.
		MOLEHILL, MOLEHILL_AXLE, MOLEHILL_COUPLING, MOLEHILL_ROD, BADGER, BADGER_FRONT, BADGER_BACK, BADGER_AXLE, BADGER_COUPLING, BADGER_ROD, SHORT_PISTON, MARIGOLD, MARIGOLD_TENDER, MARIGOLD_AXLE, MARIGOLD_COUPLING, MARIGOLD_ROD, MARIGOLD_PISTON, ///< More steam locomotives.
		MOTOR_BOGIE, MOTOR_BOGIE_SIX, MODERN_BOGIE, DISC_AXLE, LANTERN, JUNIPER, GRANITE, COMET, TUNDRA, BREEZE, BLUEBELL, BLUEBELL_NOSE, THISTLE, LARKSPUR, ///< Diesel and electric locomotives, and wheels for many others.
		VAN_WAGON, FLAT_WAGON, TANK_WAGON, CATTLE_WAGON, STEEL_HOPPER, GRAIN_HOPPER, SLIDING_VAN, LONG_FLAT, LONG_TANK, STRAW_CAR, CONTAINER, PANORAMA, SWIFT_COACH, ///< More wagons and coaches.
		CANAL_EDGE, CANAL_EDGE_OLD, CANAL_STEPS, CANAL_POST, MILESTONE, LILIES, DUCK, LOCK_WALL, LOCK_COPING, LOCK_QUOIN, LOCK_LADDER, LOCK_FLOOR, LOCK_GATE, LOCK_GATE_TOP, LOCK_GATE_TOP_RIGHT, LOCK_LAMP, LOCK_STAIR, LOCK_HOUSE, AQUEDUCT_STONE, AQUEDUCT_IRON, AQUEDUCT_STEEL, AQUEDUCT_CONCRETE, AQUEDUCT_FLOOR, AQUEDUCT_ARCH, AQUEDUCT_PIER, AQUEDUCT_PIER_CAP, AQUEDUCT_RIB, AQUEDUCT_COLUMNS, AQUEDUCT_COLUMNS_HEAD, AQUEDUCT_SHAFT, AQUEDUCT_SHAFT_HEAD, AQUEDUCT_END, ///< Canals. See canal.h.
		OTTER, BEAVER, DUCKLING, PUFFIN, GANNET, ALBATROSS, SKIMMER, WALRUS, NARWHAL, BLUE_WHALE, HERRING, STURGEON, PADDLE_WHEEL, AIR_SCREW, RADAR, SHIP_CRANE, HATCH_COVER, ///< Ships, in the order of Boat, and their parts. See ship.h.
		DOCK_WOOD, DOCK_STONE, QUAY_WOOD, QUAY_STONE, QUAY_RAIL, RING_POST, HARBOUR_LIGHT, HARBOUR_HOUSE, HARBOUR_SHED, HARBOUR_STORE, DOCK_SHELTER, CRANE_RAIL, QUAY_CRANE_FOOT, QUAY_CRANE_TOP, CRANE_ROPE, CRANE_HOOK, ROPE_COIL, GULL, GANGWAY, SHIP_HALL, SHIP_SHOP, SLIPWAY, BOAT_RIBS, BUOY, ///< Docks, shipyards and buoys. See harbour.h.
		DANDELION, LAPWING, CURLEW, STORK, GOLDFINCH, SWAN, ARROWTAIL, WREN, ORIOLE, MASTODON, BUMBLEBEE, HOVERFLY, PROP_TWO, PROP_THREE, PROP_FOUR, ROTOR_TWO, ROTOR_FOUR, GEAR_TWO, GEAR_FOUR, STORK_RAMP, MASTODON_NOSE, ///< Aircraft. See plane.h.
		RIG_DECK, RIG_EDGE, RIG_LEG, RIG_LEG_WET, RIG_TUBE, RIG_LAMP, RIG_STAIR, RIG_PIER, RIG_ARM, RIG_HOUSE, RIG_DERRICK, RIG_BLOCK, RIG_TANK, RIG_CRANE, RIG_CRANE_TOP, RIG_FLARE, RIG_PIPES, RIG_PAD_LEGS, HELIPAD, WINDSOCK_POLE, WINDSOCK, ///< Oil rigs, and things for helicopters. See harbour.h.
		STRIP_LAMP, STRIP_LAMP_END, STRIP_BOARD, TAXI_LAMP, TAXI_SIGN, APPROACH_LAMPS, GLIDE_LAMP, GLIDE_AERIAL, RAMP_MAST, RADAR_MAST, RADAR_DISH, AIR_HUT, HELI_HUT, HELIPAD_GROUND, EXTINGUISHER, TERMINAL_TOWN, TERMINAL_TOWN_END, TERMINAL_CITY, TERMINAL_CITY_END, TERMINAL_LARGE, TERMINAL_LARGE_END, TERMINAL_FOLK, TERMINAL_PARASOL, TERMINAL_GABLE, TERMINAL_PORCH, TERMINAL_SIGN, TOWER_SMALL, TOWER_MIDDLE, TOWER_FOOT, TOWER_SHAFT, TOWER_CAB, HANGAR_SMALL, HANGAR_MIDDLE, HANGAR_LARGE, HANGAR_DOOR, BRIDGE_ROOM, BRIDGE_TUNNEL, BRIDGE_TUNNEL_IN, BRIDGE_CAB, BRIDGE_LEG, STAIR_TRUCK, STAIR_RISE, DOOR_STEP, FUEL_TRUCK, LUGGAGE_TUG, LUGGAGE_CART, PUSH_TRUCK, AIR_CONE, MARSHAL, ///< Airports. See airport.h.
		GEAR_TWO_LOW, GEAR_FOUR_LOW, ///< Wheels of aircraft below a low wing.
		ROAD_DEPOT_HALL, ROAD_DEPOT_FRONT, TRAM_DEPOT_FRONT, ROAD_DEPOT_LEAF, ROAD_DEPOT_GROUND, TRAM_DEPOT_GROUND, FUEL_PUMP, TYRE_STACK, DISC_BUS, DISC_TRUCK, DISC_TRAM, STOP_POLE, STOP_SHELTER, STOP_SHELTER_GLASS, STOP_BIN, WAITER_A, WAITER_B, WAITER_C, WAITER_D, LOAD_SHED, LOAD_SCALE, HAND_TRUCK, BAY_ISLAND, BAY_ROOF, BAY_BENCH, YARD_HOUSE, YARD_STORE, GUARD_POST, ROAD_LIGHT_POLE, ROAD_LIGHT_ARM, ROAD_LIGHT_HEAD, ROAD_LENS, TRAM_POST, TRAM_SPAN, TRAM_HOLD, TRAM_LINE, ///< Depots, stops and yards beside roads. See roadside.h.
		BEAM_FOOT, BEAM_SADDLE, BEAM_JOINT, BEAM_END, SWITCH_BEAM, LIFT_BEAM, BEAM_SLOT, GLIDE_COILS, GLIDE_SADDLE, GLIDE_END, GLIDE_STUD, GLIDE_EDGE, WAY_FLOOR, POWER_HUT, ///< Beams and guideways. See way.h.
		BEAM_TYRE, BEAM_BOGIE, HERON, BUFFALO, DAMSELFLY, PEREGRINE, BEAM_COACH, BEAM_HOPPER, BEAM_SILO, BEAM_VAN, BEAM_FLAT, BEAM_TANK, BEAM_STABLE, ///< Monorail trains.
		GLIDE_SKI, MOONBEAM, WHISPER, GLACIER, METEOR, GLIDE_COACH, GLIDE_HOPPER, GLIDE_SILO, GLIDE_VAN, GLIDE_FLAT, GLIDE_TANK, GLIDE_STABLE, ///< Maglev trains.
		LEAF_ROAD, LEAF_WALK, LEAF_LINE, LEAF_TRAM, LEAF_RAILS, LEAF_GLIDE, LEAF_GIRDER, LEAF_CROSS, LEAF_TAIL, LEAF_WEIGHT, LEAF_TIP, LEAF_JOINT, LEAF_WALL, LEAF_COPING, LEAF_PIT, LEAF_FENDER, LEAF_LIGHT, LEAF_WARN, LEAF_SILL, LEAF_HOUSE, LEAF_HOUSE_WOOD, ///< Bridges that open. See leaf.h.
		LIGHT_TOWER, LIGHT_TOWER_BANDS, LIGHT_TOWER_BRICK, LIGHT_TOWER_STONE, LIGHT_ROOM, LIGHT_LENS, LIGHT_HOME, LIGHT_FENCE, LIGHT_GATE, LIGHT_PATH, LIGHT_GARDEN, LIGHT_BOAT, MAST_FOOT, MAST_PART, MAST_TOP, MAST_FLOOR, MAST_DISH, MAST_LAMP, MAST_HUT, MAST_CABLE, MAST_FENCE, MAST_GATE, ///< Lighthouses and transmitters. See landmark.h.
		BODY_GENT, BODY_LADY, BODY_ELDER, BODY_GRANNY, BODY_WORKER, BODY_CASUAL, BODY_PACK, BODY_COAT, BODY_BOY, BODY_GIRL, PERSON_THIGH, PERSON_SHIN, PERSON_ARM_A, PERSON_ARM_B, PERSON_ARM_C, HAND_BAG, HAND_BASKET, HAND_CASE, CANE, UMBRELLA, BALLOON, BALL, PRAM, DOG_LEAD, NEWSPAPER, CYCLE, CYCLE_WHEEL, CYCLE_CRANK, DOG, DOG_HEAD, DOG_TAIL, PAW_LEG, CAT, CAT_HEAD, CAT_TAIL, CAT_SITS, FOX, RABBIT, DEER, DEER_HEAD, STAG_HEAD, CAMEL, CAMEL_HEAD, HOOF_LEG, PIGEON, BIRD, BIRD_WING_L, BIRD_WING_R, SEAGULL, SEAGULL_WING_L, SEAGULL_WING_R, GOOSE, LAKE_DUCK, LAKE_DUCK_BROWN, DUCK_CHICK, LAKE_SWAN, BUTTERFLY, ///< People and animals that move. See life.h.
		STATION_HALT, STATION_GLASS, ///< Buildings of stations. See station.h.
		LIGHT_BEAM, ///< One beam of a lighthouse.
		HEAD_BADGE, HEAD_BOARD, HEAD_BANNER, HEAD_FRAME, ///< Headquarters. See head.h.
		AIRSHIP, AIRSHIP_WRECK, LOAD_BAND, LOAD_CHEESE, LOAD_PIG, LOAD_PIANO, VISITOR, VISITOR_RING, VISITOR_LEGS, VISITOR_STUDY, RAIDER, CLOD, WARNING_FENCE, SUBMARINE, PERISCOPE, ///< Rare events. See trouble.h.
		SIGN_GIVE, SIGN_FIRST, SIGN_RING, SIGN_ONE_WAY, SIGN_NO_ENTRY, SIGN_TOLL, SIGN_RING_LEFT, SIGN_BEND, SIGN_BEND_LEFT, WORD_SIGN, TRACK_CLOSED, LAND_POST, TOLL_HOUSE, RING_WHEEL, DOOR_SHAFT, DOOR_TOP, HALL_COLUMN, HALL_BEAM, HALL_VAULT, HALL_END, GLOW_WHITE, GLOW_RED, GLOW_GREEN, ///< Signs, entrances and halls. See place.h and puff.h.
		LIGHT_POOL, LIGHT_AHEAD, HEAD_BEAM, ///< Light at night, not Nanite. See night.h.
		GARDEN_SHED, GLASS_HOUSE, VEGETABLES, BEANS, PLANK_FENCE, GARDEN_WALL, STONE_PATH, PATIO, WALL_FRUIT, WALL_ROSES, COMPOST, BIRD_TABLE, TREE_GRATE, LITTER, BIKE_STAND, AWNING_PLAIN, AWNING_ROUND, AWNING_BOARD, ///< Gardens and pavements. See yard.h.
		HEDGE_LONG, PICKETS_LONG, PLANK_LONG, WALL_LONG, BORDER, SHUTTERS_BOX, SHOP_FLOWERS, SHOP_HATS, SHOP_BOOKS, SHOP_TOYS, FLOWER_STAND, BOOK_CART, CAFE_SET, MENU_BOARD, GRILL, TRAMPOLINE, PADDLING_POOL, SLED, CLAY_JARS, SHADE_SEAT, MUD_WALL, MOSAIC, WATER_PUMP, FLOWER_RING, ADOBE_BLANK, ADOBE_WINDOW, ADOBE_SCREEN, ADOBE_DOOR, ADOBE_SHOP, ADOBE_CORNER, ADOBE_FOOT, ADOBE_TOP, ADOBE_ROOF, ADOBE_DOME, ADOBE_POST, SHADE_CLOTH, ///< Long parts, more shops, gardens of other climates and houses of the south.
		ROW_BOAT, OAR, ROWER, DINGHY, SAIL_LEFT, SAIL_RIGHT, FISHING_BOAT, CANOE, SWAN_BOAT, ANGLER, JETTY, JETTY_HEAD, BOAT_HUT, BEACH_HUT, DECK_CHAIR, FLOAT_MARK, CRAB_POTS, GREY_HERON, DRIFTWOOD, FISH, ///< Small boats and banks. See shore.h.
		LOG_BLANK, LOG_WINDOW, LOG_DOOR, LOG_GATE, LOG_CORNER, LOG_GABLE_SMALL, LOG_GABLE_LARGE, ///< Industry of the north, in the order of WOOD_BLANK.
		SHINGLE_SMALL, SHINGLE_LARGE, THATCH_SMALL, THATCH_LARGE, ADOBE_GATE, VAULT, VAULT_END, HEAD_CLAD, SHEEP, SHEEP_HEAD, PIG, ///< Roofs of the north and the jungle, parts for the dry south, and more for industries.
		CANOPY_TILE, CANOPY_GLASS, CANOPY_SHINGLE, CANOPY_THATCH, CANOPY_CLOTH, CANOPY_SLIM_TILE, CANOPY_SLIM_GLASS, CANOPY_SLIM_SHINGLE, CANOPY_SLIM_THATCH, CANOPY_SLIM_CLOTH, ///< Other roofs over platforms, in the order of CanopyLook.
		SITE_GROUND, SITE_FOOT, SITE_STRING, BRICK_RUN, POST_WOOD, POST_STEEL, JOIST_WOOD, JOIST_STEEL, KNEE_WOOD, SITE_BOARDS, SITE_SLAB, RAFTERS, SCAFFOLD, SCAFFOLD_END, SCAFFOLD_LADDER, SCAFFOLD_NET, HOIST_ARM, HOIST_BUCKET, BRICK_PALLET, SITE_HUT, SITE_FENCE, SITE_BOARD, BARROW, PRIVY, CEMENT_BAGS, DIGGER_TRACKS, DIGGER_BODY, DIGGER_BOOM, DIGGER_STICK, DIGGER_SCOOP, ROLLER_BODY, ROLLER_DRUM, ROAD_CONE, WORKS_SIGN, WORKS_TENT, CLAY_TUBES, EARTH_HEAP, TAR_POT, HAMMER, SHOVEL, BROOM, TRUMPET, DRUM, DRUM_STICK, HAND_FLAG, BUNTING, FEAST_POLE, FLOWER_ARCH, CONFETTO, OWNER_STATUE, STATUE_BED, WAY_BOARD, WAY_HUT, LOAD_BOX, LOAD_PEN, STRONG_BOX, ///< Building sites, road works, feasts, statues, waypoints and goods that wait. See build.h, feast.h and wait.h.
		PEBBLES, BANK_STONES, BANK_BOULDERS, CATTAILS, SEDGE, WATER_IRIS, DUNE_GRASS, SEA_WRACK, ///< Nature along the water. See shore.h.
		FIELD_POST, FIELD_END, FIELD_WIRES, FIELD_RAILS, ///< Fences beside a track through fields. See fence.h.
		FIELD_HEDGE, WILD_VERGE, DRY_WALL, CRASH_RAIL, CRASH_END, ROAD_POST, SNOW_POLE, TALL_LAMP, ///< Beside roads outside towns. See fence.h.
		LAMP_OIL, LAMP_SWAN, LAMP_SLIM, LAMP_FLAT, ///< Street lamps of other times than STREET_LAMP: before 1885, from 1935, from 1972 and from 2008. See LampOf.
		HUT_BLANK, HUT_WINDOW, HUT_DOOR, HUT_SHOP, HUT_POST, HUT_DECK, HUT_DECK_OPEN, HUT_STEPS, HUT_THATCH, HUT_TIN, ///< Houses of the rainforest. See adobe.h.
		DEPOT_WOOD, DEPOT_LOG, DEPOT_CLAY, DEPOT_STEEL, DEPOT_TOY, SHED_WALL, SHED_DOOR, SHED_CORNER, SHED_ROOF, SHED_BACK, SHED_LEAF, ///< Depots of other times and worlds. See DepotLook.
		ROAD_HALL_WOOD, ROAD_HALL_LOG, ROAD_HALL_CLAY, ROAD_HALL_STEEL, ROAD_HALL_TOY, ROAD_ROOF_SHINGLE, ROAD_ROOF_THATCH, ROAD_ROOF_ARCH, ROAD_FRONT_WOOD, ROAD_FRONT_LOG, ROAD_FRONT_CLAY, ROAD_FRONT_STEEL, ROAD_FRONT_TOY,
		MURAL_TRAIN, MURAL_HERON, MURAL_BALLOONS, MURAL_FLOWERS, ///< Paintings of 6 x 8 m on bare side walls. See TownArt::left_high.
		DRESS_BLIND, DRESS_SLATS, DRESS_DRAPES, DRESS_NET, DRESS_PLANTS, DRESS_LAMP, DRESS_OPEN, ///< What hangs or stands behind the windows of large buildings: 1 m wide and high, for any window. See TownArt::dressed.
		BRAMBLE, TOE_WALL, BANK_STEP, ///< On the banks beside tracks and roads. See SlopeArt in fence.h.
		GREAT_BAY, GREAT_ENTRY = GREAT_BAY + 5, GREAT_PILLAR = GREAT_ENTRY + 5, GREAT_FOOT = GREAT_PILLAR + 5, GREAT_ROOF = GREAT_FOOT + 5, GREAT_FACE = GREAT_ROOF + 5, GREAT_TOWER = GREAT_FACE + 5, GREAT_DOME = GREAT_TOWER + 5, GREAT_SEATS = GREAT_DOME + 5, GREAT_SEATS_ROUND = GREAT_SEATS + 5, GREAT_GATE = GREAT_SEATS_ROUND + 5, GREAT_PAVILION = GREAT_GATE + 5, GREAT_GROUND = GREAT_PAVILION + 5, ///< Parts of the great works of towns: each of them five times, for the worlds of WorldOf. See great.h.
		GREAT_LAKE = GREAT_GROUND + 5, GREAT_BRIDGE,
		VIEW_DECK, VIEW_RAIL, VIEW_SCOPE, VIEW_BOARD, EASEL, PICNIC, ///< Lookouts beside lines with a beautiful view. See place.h.
		TOY_AXLE, TOY_BOGIE, TOY_WHEEL, TOY_KEY, TEAPOT, TICK_TOCK, NUTCRACKER, ZIPPER, BISCUIT_COACH, BUTTON_TUB, TOY_CHEST, PEG_TRAY, PAINT_POTS, CREAM_COACH, BIG_BUTTON_TUB, TREASURE_CHEST, LONG_TRAY, PAINT_BARRELS, BOOT_BUS, DUCK_BUS, SKATE_BUS, ENVELOPE_VAN, PARCEL_VAN, BLOCK_TRUCK, CRAYON_TRUCK, CRAYON_TRAILER, CENTIPEDE, REEL_TRAM, DRUM_TRUCK, DOMINO_TRUCK, PAPER_BOAT, TEACUP_FERRY, BATHTUB, TOY_CRATE, BOTTLE_TANKER, PAPER_DART, RUBBER_PLANE, PENCIL_JET, PIGGY_BANK, WHIRLIGIG, ///< Vehicles of the toy world: parts, trains, road vehicles, ships and aircraft, each in the order of the rules.
		HARBOUR_SIDE, HARBOUR_SIDE_HIGH, HANGAR_WORK, WALL_GEAR, TERMINAL_CLOCK, ///< Seen from close by: free sides of stores in harbours, and airports.
		PORT_STORE_LOG, PORT_STORE_CLAY, PORT_STORE_HUT, PORT_STORE_TOY, PORT_OFFICE_LOG, PORT_OFFICE_CLAY, PORT_OFFICE_HUT, PORT_OFFICE_TOY, AIR_LODGE_LOG, AIR_LODGE_CLAY, AIR_LODGE_HUT, AIR_LODGE_TOY, FIELD_BAY_LOG, FIELD_BAY_CLAY, FIELD_BAY_HUT, FIELD_BAY_TOY, FIELD_END_LOG, FIELD_END_CLAY, FIELD_END_HUT, FIELD_END_TOY, FIELD_GABLE_LOG, FIELD_GABLE_CLAY, FIELD_GABLE_HUT, FIELD_GABLE_TOY, ///< Harbours and small airports of the other worlds, each in the order of PortLook().
		LAMP_TOY, SHELTER_LOG, SHELTER_CLAY, SHELTER_HUT, SHELTER_TOY, SHELTER_SLIM, GATE_WING, GATE_CANE, ///< Along the streets of the other worlds and of our time. The shelters begin in the order of PortLook().
		CAR_TALL, CAR_PARCEL, CAR_CITY, CAR_POD, CAR_TIN, CAR_BRICKS, CAR_BUBBLE, ///< More private cars: since 2000, and those of the toy world.
		LOAD_BUNKER, LOAD_RACK, LOAD_TANK, LOAD_CORRAL, LOAD_VAULT, ///< Truck stops for heaps, long goods, liquids, animals and valuables. LOAD_SHED is for all others.
		ROAD_LIGHT_POLE_OLD, ROAD_LIGHT_ARM_OLD, ROAD_LIGHT_HEAD_OLD, ROAD_LIGHT_POLE_SLIM, ROAD_LIGHT_ARM_SLIM, ROAD_LIGHT_HEAD_SLIM, ROAD_LIGHT_POLE_TOY, ROAD_LIGHT_ARM_TOY, ROAD_LIGHT_HEAD_TOY, ///< Traffic lights before 1960, since 2005 and in the toy world.
		STATION_BLOCKS, STATION_GLOBES, ///< Stations of the toy world.
		BODY_SUIT_A, BODY_SUIT_B, BODY_SMART, BODY_STRAW, ///< More people, as BODY_GENT: two in suits, one in a jacket with a narrow skirt, and one in a straw hat. See Folk in life.h.
		DEER_NECK, DEER_ARM, DEER_THIGH, DEER_SHIN, ///< Of deer, besides its body and heads. PoseDeer of life.cpp puts them together.
		WALL_GRASS, WALL_WEEDS, VINE, ///< Along the foot of a wall that looks along x, 1 m wide, and a vine of 5.4 m that turns red in autumn. See Overgrow in yard.h.
		STREET_CLOCK, BOX_PLANTER, FLOWER_TUB, MILK_CANS, NOTICE_BOARD, ///< Along streets and on squares: the first two between offices, the others in villages. See Folk in life.h.
		FLOWER_BASKETS, ROOF_AERIAL, ROOF_DISH, ///< Two baskets on a lamp post, from the height of their bar; and what people put on their chimneys, looking along x.
		BODY_LONG, BODY_TEE, BODY_SUMMER, BODY_PUFFER, BODY_SCARF, ///< More people, as BODY_GENT: a long dress of before 1920, a T-shirt, a summer dress, a quilted jacket and a winter coat with a scarf.
		PERSON_CALF, PERSON_SHOE, PERSON_UPPER, PERSON_FORE_A, PERSON_FORE_B, PERSON_FORE_C, PERSON_BARE_A, PERSON_BARE_B, PERSON_BARE_C, PHONE, ///< PERSON_SHIN and the arms in two, for people near the camera. BARE: a forearm without a sleeve.
		GLASS_PANEL, GLASS_PAIR, MODERN_PANEL, MODERN_PAIR, GLASS_CORNER_PANEL, ///< GLASS_WALL and the wide MODERN_WALL, 3 bays of 4 floors or 1 bay of 2 floors in one piece, and GLASS_CORNER of 4 floors. For towers, see TownArt::panels.
		TOY_BUTTONS, TOY_BLUEBELL, TOY_THISTLE, TOY_LARKSPUR, TOY_HERON, TOY_BUFFALO, TOY_DAMSELFLY, TOY_PEREGRINE, TOY_MOONBEAM, TOY_WHISPER, TOY_GLACIER, TOY_METEOR, ///< What electric trains, monorails and maglevs wear in the toy world, at the place of their body: see CarArt::toy.
		BLANK_TRIO, BLANK_HIGH, BLANK_TALL, PANE_TRIO, PANE_HIGH, PANE_TALL, BALCONY_TRIO, BALCONY_HIGH, BALCONY_TALL, LOW_BLANK_TRIO, LOW_PANE_TRIO, CORNER_HIGH, CORNER_TALL, FOOT_TRIO, FOOT_PAIR, ROOF_NINE, ROOF_FOUR, BRICK_SIX, BRICK_TRIO, BRICK_TALL_PAIR, ///< Bays of flat houses and works that are alike, in one piece: see PanelKinds in town.h.
		TALL_FOOT, ///< CITY_FOOT where it is high, on a slope or under the end of a bridge: this one never ends from afar, or there would be a gap. See FootOf.
		NORTH_GABLE, NORTH_GABLE_GLASS, NORTH_GALLERY, NORTH_PORCH, NORTH_SPIRE, ARCADE, WIND_TOWER, SUN_GRID, CLAUSTRA, LOUVRES, SUN_FINS, GREEN_EDGE, PLAIN_BLOCK, ///< Buildings that belong to their region: see local.h. The last one is 1 m in each direction.
		NORTH_BOARDS, NORTH_PANE, ///< A bay of the upper floors, without the low wall of stones of WOOD_BLANK. The closed one may be stretched over some floors.
		BOARDS_PANE_TALL, BOARDS_PANE_HIGH, LOUVRES_SIX, LOUVRES_TALL, CLAUSTRA_SIX, CLAUSTRA_TALL, SUN_GRID_SIX, SUN_GRID_TALL, SUN_FINS_SIX, SUN_FINS_TALL, GREEN_PAIR, ADOBE_WINDOW_TALL, HUT_BLANK_TALL, ///< Bays of those buildings that are alike, in one piece: see PanelKinds.
		STATION_WAVE, STATION_WAVE_PART, ///< Hall of our time below a roof like a wave, for a whole station and for a third of it. See station.h.
		LOCAL_HANGAR, LOCAL_BAYS = LOCAL_HANGAR + 9, LOCAL_ENDS = LOCAL_BAYS + 10, LOCAL_LAST = LOCAL_ENDS + 2, ///< Hangars and bays of terminals that belong to their region, each in one piece. See local.h.
		LANE_CLOTH = LOCAL_LAST + 1, LANE_ARCH, ///< Across a narrow lane in the desert: see BuildLane in yard.h. x lies along the lane.
		STAIRS_COLD, STAIRS_DESERT, STAIRS_RAIN, STAIRS_TOY, FOOTBRIDGE_COLD, FOOTBRIDGE_DESERT, FOOTBRIDGE_RAIN, FOOTBRIDGE_TOY, ///< In the order of PortLook(): see OfWorld().
		STATUE_COLD, STATUE_DESERT, STATUE_RAIN, STATUE_TOY, OWNER_STATUE_COLD, OWNER_STATUE_DESERT, OWNER_STATUE_RAIN, OWNER_STATUE_TOY, ///< The last four have their own ring, so they need no STATUE_BED.
		TRACK_POLE, TRACK_SPAN, ///< Telegraph poles beside tracks, 6.9 m high with their arms along x, and 40 m of the wires between two of them along y. See TrackSideArt in fence.h.
		HORSE, HORSE_HEAD, DONKEY_HEAD, OX_BODY, OX_HEAD, HORSE_ARM, HORSE_THIGH, HORSE_SHIN, HARNESS, HARNESS_SMALL, YOKE, TOY_HORSE, CART_SHAFTS, CART_REINS, CART_DRAY, CART_VAN, CART_CARRIAGE, CART_SHADE, CART_HOOP, CART_TOY, ///< On the streets of towns until 1940: see PoseCart in road.h.
		SPARROW, STARLING, PELICAN, CRANE, LARK, MAYFLY, JACKDAW, PLOVER, SANDPIPER, BUSTARD, SISKIN, MARTLET, TOUCAN, CONDOR, HAWKMOTH, MERLIN, TERN, NIGHTINGALE, GOLDCREST, FALCON, DOVE, HUMMINGBIRD, KINGFISHER, SNOWY_OWL, PARTRIDGE, ///< More aircraft, in the order of Plane from the Sparrow. The Marabou is a CONDOR.
		WIDE_WINDOWS, CARGO_DOOR, PELICAN_LEFT, PELICAN_RIGHT, DOVE_NOSE, TILT_ENGINE, JET_ROUND, JET_THIN, JET_TEETH, PROP_SIX, PROP_EIGHT, ROTOR_FIVE, GEAR_SIX, ///< Their parts. The jets have a radius of 1 m and their front at the origin.
		TERMINAL_FOLD, TERMINAL_FOLD_END, TOWER_ON_ROOF, TERMINAL_WAVE, TERMINAL_WAVE_END, ///< Halls of a Commuter field and a Hub, as TERMINAL_TOWN, and the tower of the first.
		STAG_BEETLE, GRASSHOPPER, GLOWWORM, SILKWORM, SILKWORM_BACK, ANT_BUS, BUTTERFLY_BUS, CHIFFCHAFF, REDSTART, ROBIN_VAN, PONY, YAK, MUSK_OX, IBEX, REINDEER, SMOOTH_TRAILER, LARCH_TRAM, ROWAN_TRAM, WILLOW_TRAM, GINKGO_TRAM, ///< Later road vehicles. Each tram is one half. The trailer is behind three trucks.
		PRIMROSE, FOXGLOVE, GENTIAN, EDELWEISS, CLOVER, ASPEN, ARROW_COACH, QUICK_HOPPER, QUICK_SILO, QUICK_VAN, QUICK_FLAT, QUICK_TANK, QUICK_STABLE, ///< Later trains.
		PORPOISE, PILCHARD, SWORDFISH, MANATEE, FIN_WHALE, PETREL, KITTIWAKE, BELUGA, FLYING_FISH, BOWHEAD, MARLIN, STIFF_SAIL, ROTOR_SAIL, ///< Later ships, and what turns on the last two.
		CAB_BRASS, CAB_ROUND, CAB_MODERN, CAB_TRAM, CAB_STEAM, CAB_DESK, CAB_WHEELHOUSE, CAB_BRIDGE, CAB_COCKPIT, CAB_TOY, ///< The inside around a driver, in the order of Cab. See seat.h.
		CAB_NEEDLE, CAB_WHEEL_BRASS, CAB_WHEEL_ROUND, CAB_WHEEL_MODERN, CAB_WHEEL_TOY, CAB_HELM, CAB_CRANK, CAB_REGULATOR, CAB_LEVER, CAB_YOKE, ///< What moves in it.
		DRIVER_HOOD, DRIVER_HOODS = 139, ///< What a driver sees of the own vehicle: its bonnet, boiler, bow or wings, without the walls around the seat. See HoodOf in seat.h.
		GLASS_MAIN = DRIVER_HOOD + DRIVER_HOODS, GLASS_MAIN_TOP = GLASS_MAIN + 5, GLASS_WING = GLASS_MAIN_TOP + 5, GLASS_WING_TOP = GLASS_WING + 5, GLASS_END = GLASS_WING_TOP + 5, GLASS_END_TOP = GLASS_END + 5, GARDEN_THING = GLASS_END_TOP + 5, GARDEN_BASIN = GARDEN_THING + 5, GARDEN_BED = GARDEN_BASIN + 5, GARDEN_ROWS = GARDEN_BED + 5, ///< The three largest great works, each part five times as above, and the larger ones cut in two or four, for their building steps. See LARGE_CUTS in great.h.
		MUSEUM_MAIN = GARDEN_ROWS + 5, MUSEUM_MAIN_TOP = MUSEUM_MAIN + 5, MUSEUM_RIGHT = MUSEUM_MAIN_TOP + 5, MUSEUM_RIGHT_TOP = MUSEUM_RIGHT + 5, MUSEUM_LEFT = MUSEUM_RIGHT_TOP + 5, MUSEUM_LEFT_TOP = MUSEUM_LEFT + 5, MUSEUM_THING = MUSEUM_LEFT_TOP + 5,
		VIEW_TOWER = MUSEUM_THING + 5, VIEW_TOWER_LOW = VIEW_TOWER + 5, VIEW_TOWER_HIGH = VIEW_TOWER_LOW + 5, VIEW_TOWER_TOP = VIEW_TOWER_HIGH + 5, GARDEN_LAWN = VIEW_TOWER_TOP + 5,
		BODY_KINDS = 19,
		BODY_CHEST = GARDEN_LAWN + 1, BODY_HEAD = BODY_CHEST + BODY_KINDS, ///< The same people in two, for near the camera. Plus BodyKind().
		SOFT_KINDS = BODY_KINDS + 15,
		SOFT_GENT = BODY_HEAD + BODY_KINDS, ///< People of one piece that bends: see soft.h. First all BODY_KINDS, then those with bare arms or another head.
		SITTER_HAT = SOFT_GENT + SOFT_KINDS, SITTER_CAP, ///< Somebody who sits, in one piece: on open decks from far away. The origin is on the seat, and x is where they look.
		WINDOW_FOLK, WINDOW_FOLK_CAP, ///< Somebody behind a window: flat, 1 m high, on the glass, which looks to x. See board.h.
		COACH_HOUSE, GARAGE = COACH_HOUSE + 5, COACH_WAY = GARAGE + 5, ///< See CoachArt in yard.h. Each five: the mild world, and then as PortLook().
		COUNT
	};
	/** Foundation for a wall that shows `down` metres above the land. From 1.3 m it is still over two pixels where small things end at Low, 1,750 m away. */
	constexpr int FootOf(double down) { return down > 1.3 ? TALL_FOOT : CITY_FOOT; }
	constexpr int BodyOf(int kind) { return kind < 10 ? BODY_GENT + kind : kind < 14 ? BODY_SUIT_A + kind - 10 : BODY_LONG + kind - 14; }
	constexpr int BodyKind(int body) { return body >= BODY_LONG ? body - BODY_LONG + 14 : body >= BODY_SUIT_A ? body - BODY_SUIT_A + 10 : body - BODY_GENT; }
}

struct Piece {
	std::string name; ///< For the asset, such as "Wall_Gable_Brick".
	bool leaves = false; ///< Many small loose parts: keep their area from far away.
};
Piece PieceAt(int index);
/** People, animals and goods that were just put down: no snow stays on them. */
bool KeepsBare(int piece);
/**
 * How fine the shape is that the soft light sees (Unreal: Distance Field Resolution Scale): 1, or 1.5 where at 1 more than a fifth of the surface would lie
 * on something thinner than a step, so that light leaks through. These shapes are the largest part of all models: see Docs/near.md, "What the models weigh".
 */
double LightScale(const Shape &s);
/** How soon a piece may be left out far away: 0 never (walls, roof, foot), 1 seen in the outline (chimneys, dormers, trees), 2 on the walls, 3 small things in the garden. */
int DetailOf(int index);
/** Of those with DetailOf 1: small ones on something larger, less than about 3 pixels from 3.5 km away. They can go there, and nothing is left hanging in the air. */
bool SmallFromAfar(int index);
/** Its shadow would be hidden: slabs, paths, painted lines and furrows on the ground, paintings on a wall, and what hangs behind a window. */
bool LiesFlat(int index);
/** Kinds of trees on the maps, in the order of rv::TreeKind. */
enum class Wild : uint8_t { Round, Tall, Pine, Bush, Willow, Spruce, Birch, Palm, Acacia, Cactus, Jungle, Lolly, Cone, End };
/** The lamp that a town puts along its streets in a year. x points away from the road. */
int LampOf(int year, Clime clime);
/** The piece for a tree. Give every tree a `pick` of its own, from its place: some kinds have more than one model. */
int TreePiece(Wild kind, bool snow, bool dying, uint32_t pick);
/** The model of a piece. x points out of the wall or to the street, y along it and z up. The same number always gives the same model. */
Shape MakePiece(int index);
/**
 * A tree for far away: one leaf of every `fewer`, each so much larger that together they cover the same, and no thin twigs. The outline, the colours and
 * what one sees through the crown stay as they are.
 */
Shape LightTree(int index, int fewer = 4);
/** A tree for slower computers: its crown is one soft body with the outline and the colours of the full one, and few leaves. About a twelfth of the triangles. What has few leaves is as LightTree makes it. */
Shape CalmTree(int index);
/**
 * Trees and bushes that change with the seasons: 0 for all others (firs, palms, hedges), and otherwise how. 1 brown as an oak, 2 copper as a beech,
 * 3 yellow as a birch, 4 pale as a willow, 5 with blossom in spring and red in autumn, 6 a bush.
 */
int SeasonalOf(int index);
int OfWorld(int piece, Clime clime, bool dry); ///< The stairs, footbridge or statue of this world. All else, and in the mild world, stays as it is.
inline bool IsStairs(int i) { return i == piece::STAIRS || (i >= piece::STAIRS_COLD && i <= piece::STAIRS_TOY); }
constexpr int SEASONAL = 8;
/** Such a tree without its leaves: with fine twigs in their place, and here and there a dry leaf. */
Shape WinterTree(int index);
Shape LightWinterTree(int index); ///< The same with fewer twigs, for slower computers.
/** The colour of a leaf, linear. `autumn` and `bloom` are those of rv::SeasonOfTree. The materials do the same sum in Unreal. */
V3 SeasonLeaf(int seasonal, V3 rgb, double autumn, double bloom);

/* ---- Plans of the bodies. Both the models and the rules read them. ---- */

struct Volume {
	double x0, x1, y0, y1, z0, z1;
	enum class Roof : uint8_t { None, AlongX, AlongY, Hipped } roof = Roof::None;
	double pitch = 1;     ///< Height for each metre inwards.
	bool stepped = false; ///< Its gables rise above the roof in steps.
	double join_low = 0, join_high = 0; ///< Metres of its ends that lie inside a higher part of the house.
	double eaves = .48;   ///< How far the roof sticks out.
	bool coped = false;   ///< Its gables rise a bit above the roof, with stones on top.
	double Rise() const { return (this->roof == Roof::AlongX ? this->y1 - this->y0 : this->x1 - this->x0) / 2 * this->pitch; }
};

/** Place for a piece. */
struct Slot {
	enum class Kind : uint8_t { Window, Attic, ShopWindow, Door, Dormer, Chimney, ArchWindow, TallWindow, Rose, GreatDoor, BarnDoor, CoachGate, Louvre, HayDoor, WideWindow } kind;
	V3 at;          ///< For an opening: the middle of its lower edge, on the outside of the wall.
	double yaw = 0; ///< Way that it looks, from x to y.
	int floor = 0;
	int volume = 0, side = 0; ///< Sides: 0 looks along x (to the street), 1 along y, 2 along -x and 3 along -y.
};
V3 OpeningSize(Slot::Kind kind); ///< y wide and z high.

struct Plan {
	std::vector<Volume> volumes;
	std::vector<Slot> slots;
	V3 Low() const;
	V3 High() const; ///< Of the walls.
};
const Plan &PlanOf(Body body);

/* ---- Putting them together. This runs in the game, and is safe on any thread. ---- */

struct Placement {
	int piece = 0;
	Frame frame;           ///< Its axes always stand square to each other.
	double scale = 1;
	V3 tint{1, 1, 1};      ///< For paint that is tinted.
	V3 stretch{1, 1, 1};   ///< Along each of its own axes, on top of the scale. Only industries use it.
};

struct Site {
	Body body = Body::Gable;
	uint64_t seed = 0;     ///< Take it from the place, so that a house always looks the same.
	Frame frame;           ///< Middle of the house at the height of `ground(0, 0)`, with x to the street.
	bool left = false, right = false; ///< A neighbour stands close, on the side of -y or y.
	double floor = NAN;    ///< Height of the ground floor in `frame`, when it must meet something such as a platform.
	double front = 3;      ///< Depth of the garden before the house, or less than 1 for none.
	SafeFunction<double(double x, double y)> ground; ///< Height of the land, seen from `frame`. Empty when it is flat.
	uint64_t town = 0;     ///< A number for the town, or for its quarter: roofs there look alike.
	bool yard = false;     ///< BuildYard makes the garden behind it, so the washing hangs there.
	bool varied = false;   ///< Roofs in many colours, other awnings and plants on bare walls.
	bool toy = false;      ///< The toy world: every house gets the colours of sweets.
	bool north = false;    ///< The cold world: houses without a shape of their own there get painted boards.
	double grass = 0, vines = 0; ///< 0 to 1, for Overgrow.
	int period = 0;        ///< 1: built between 1920 and 1960, plain brick or plaster. 2: after that, light walls without shutters.
	V3 entry{NAN, 0, 0};   ///< Something else stands in place of the house, with its door here: only its steps and garden are made.
	double drive = NAN;    ///< With `entry`: the middle of its garage along y. A drive runs from there to the street.
};
std::vector<Placement> BuildHouse(const Site &site);

/** A street to look at and to measure: `houses` on each side, over a hill. */
std::vector<Placement> SampleStreet(int houses, uint64_t seed);
/** A village: a church, a chapel, a school, an inn, a farm, a row and some houses. */
std::vector<Placement> SampleVillage(uint64_t seed);
/** Its land. The street runs along y, from x = -3 to 3, with pavements up to 5 m. */
double SampleGround(double x, double y);
/** A bit of wild land with all trees, plants and rocks. */
std::vector<Placement> SampleWoods(uint64_t seed);
/** All trees of the maps in rows, by climate. */
std::vector<Placement> SampleTrees();

} // namespace rv::art

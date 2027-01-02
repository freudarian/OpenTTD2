// Riverfold: the numbers of cargo, industries and money in one place, each with its reason. All chosen for Riverfold.
//
// Everything hangs on one line that a new player can build: 5 km of railway from a coal mine to a power station, with
// three trains at 60 km/h. A year lasts 15 minutes, so each train makes a little more than one round trip in a year.
// The line costs about 6 million and should give back the loan in four to six years. The test "firstline" checks this.
#pragma once
#include <cstdint>

namespace rv::tune {

/* Time. */
constexpr int DAY_TICKS = 50;             ///< 2.5 seconds, so a year takes 15 minutes at normal speed.
constexpr int YEAR_TICKS = 365 * DAY_TICKS;
constexpr int WORK_TICKS = 100;           ///< An industry works in small steps of two days. Often enough to look steady, rare enough for a thousand of them.
constexpr int MONTH_TICKS = 1522;         ///< A month of average length.
constexpr int LEAVE_TICKS = 200;          ///< The time of leaving is kept to 10 seconds, so that loads can be joined without changing what they earn.

/* Payment. Prices for each kind are in cargo.cpp. */
constexpr int LATE_SLOW = 600;            ///< Of the price is lost for each time the fair duration, in thousandths, while less than half of it too late...
constexpr int LATE_FAST = 1200;           ///< ...and after that. So the first delay hurts little, and a long one much.
constexpr int LATE_LEAST = 120;           ///< It never becomes less than this, in thousandths.
constexpr int SHORT_RIDE = 800;           ///< Metres. People in buses and trams pay for twice the metres, up to this, or no line in a town would ever earn its price. 0: they pay only for the metres.

/* Industries. */
constexpr int LAND_FOR_ONE = 4;           ///< Square kilometres for each industry at the normal number. 256 on the largest map, about 2 km apart.
constexpr int STOCK_DAYS = 45;            ///< A store holds the work of this many days: enough to wait for the next train.
constexpr int TAKES_ALL = 1000000;         ///< Without real stocks a works takes whatever comes. This only keeps the numbers small.
constexpr int WASTE = 4;                  ///< A works that can make nothing uses up its supplies at a quarter of its speed, down to three quarters of the store.
constexpr int DRAIN_DAYS = 30;            ///< A factory gives its stock away in about this time.
constexpr int EXTRA_TAKE = 125;           ///< A station takes a little more than its share, in thousandths, so that a full store becomes empty again.
constexpr int SMOOTH_MONTHS = 6;          ///< A producer changes about twice in a year...
constexpr int LIVELY_MONTHS = 4;
constexpr int SMOOTH_LEAST = 50, SMOOTH_MORE = 100; ///< ...by 5 to 15%. A served one doubles in about ten years, one alone loses half in about twelve.
constexpr int BIG_MONTHS = 300;           ///< A big change once in 25 years for each place: one or two in a year on a large map.
constexpr int LIVELY_BIG_MONTHS = 100;
constexpr int BIG_LEAST = 300, BIG_MORE = 300;
constexpr int UP_LEAST = 35, UP_SERVED = 45; ///< Per cent chance that a change is growth: without transport, and what full service adds.
constexpr int GOOD_SHARE = 50;            ///< Per cent carried that counts as good service.
constexpr int SAFE_LEVEL = 400;           ///< With good service production does not fall below this, in thousandths of the start.
constexpr int64_t MOST_CASH = 100000000000000; ///< Cents. Stories and the sandbox do not give (or take) money beyond this.
constexpr int MOST_LEVEL = 4000;
constexpr int WARN_LEVEL = 250, CLOSE_LEVEL = 150; ///< Little left: first a warning, then the end.
constexpr int WARN_MONTHS = 12;           ///< Time between the warning and the end: enough to build a line.
constexpr int UNUSED_MONTHS = 96;         ///< A factory without supplies gets a warning after this time.
constexpr int TOWER_PEOPLE = 200;         ///< A town in the desert with so many people gets a water tower. From 300 it needs one to grow.
constexpr int UNUSED_CLOSE = 48;          ///< After the warning time, one in so many closes each month.
constexpr int OPEN_MONTHS = 4;            ///< When there are too few, a new one comes after about this time...
constexpr int OPEN_MORE = 6;              ///< ...and one more at the same time for each so many that are missing.
constexpr int BUILD_DAYS = 240;           ///< Building a new one.
constexpr int GROW_LEVEL[] = {1250, 1700, 2300}; ///< A producer gets another building when it makes so much and is well served...
constexpr int GROW_USED[] = {150, 350, 600}; ///< ...and others when so much of what they can work with came in a year. Thousandths.
constexpr int GROW_YEARS = 2;             ///< At least between two buildings.
constexpr int GROW_BUILD = 200;           ///< Days until it stands.
constexpr int AWAKE_DAYS = 90;            ///< Without transport an industry falls silent after this time.
constexpr int64_t FOUND_SEARCH = 700000000; ///< 7 million for a search. More than a first line.
constexpr int SEARCH_CHANCE = 55;         ///< Per cent of the searches that find something.

/* Trees around a lumber works. */
constexpr int TREES_EACH = 2;             ///< Trees for one unit of planks.
constexpr double TREES_AROUND = 330;       ///< Metres: about 1,000 trees in a dense wood.
constexpr int TREES_BACK = 40;            ///< One in so many of the missing trees grows back in a year, if some are left.

/* Companies. */
constexpr int64_t PAYMENTS = 133;         ///< Per cent of the prices in the list of cargo: how fast money comes in, for every game. See Docs/balance.md.
constexpr int64_t SHIP_PRICES = 200;      ///< Per cent of the prices in the lists of ships and docks. Those of add-ons stay as they are.
constexpr int64_t FERRY_PRICES = 100;     ///< The same for ferries. They carry far less money than a tanker.
constexpr int64_t LOAN_STEP = 25000000;   ///< 250,000.
constexpr int DEBT_EXTRA = 400;           ///< Extra interest on debt, in hundredths of a per cent.
constexpr int WARN_DEBT[3] = {3, 6, 9};   ///< Months in debt until each warning.
constexpr int SALE_DEBT = 12, CLOSE_DEBT = 15; ///< Months until the company is for sale, and until it ends. A year is enough to turn a line around.
constexpr int HEALTHY_PRICE = 200;        ///< Per cent of its worth for a company that does well...
constexpr int HEALTHY_YEARS = 3;          ///< ...plus its profit of so many years.
constexpr int64_t STATION_MONTH = 30000;  ///< 300 for each part of a station: in a year 9% of what a bus stop cost. With twice as much the stops of a small line cost more than its first bus or truck kept. See Docs/balance.md.
constexpr int64_t TRACK_MONTH = 25, ROAD_MONTH = 12, CANAL_MONTH = 40; ///< For each metre, in cents. 5 km of track: 15,000 in a year.
constexpr int64_t PLOT_METRE = 9000;       ///< Rebuilding a house by hand, in cents for each square metre of each floor.
constexpr int64_t SIGNAL_MONTH = 1500, AIRPORT_MONTH = 2500000;
constexpr int NETWORK_DOUBLE = 200000;    ///< Metres (or 100 signals, or one airport for each 20 km) where each piece costs twice as much.
constexpr int64_t HEAD_COST = 15000000;   ///< The first office: 150,000.
constexpr int HEAD_MOVE = 1;              ///< Per cent of the value of the company.
constexpr int HEAD_PEOPLE[5] = {12, 30, 70, 150, 320}; ///< People in a month at each size. Mail is a quarter.
constexpr int HEAD_RATING[4] = {200, 400, 600, 800};   ///< Performance for the next size.

/* Good and bad times. */
constexpr int COSTS_RISE = 2000, PAYMENT_RISE = 1400;  ///< In a month, in millionths: 2.4% and 1.7% in a year. In 100 years costs become 11 times as high, payments 5 times.
constexpr int RISE_YEARS = 100;
constexpr int RECESSION_MONTHS = 180;     ///< About once in 15 years.
constexpr int RECESSION_LEAST = 6, RECESSION_MORE = 13; ///< 6 to 18 months.
constexpr int RECESSION_WORK = 500;       ///< Thousandths that are still made.

/* Subsidies. */
constexpr int OFFER_MONTHS = 5;           ///< A new offer about twice in a year. The first one comes at once.
constexpr int OFFERS = 6;                 ///< At most so many open at once: a list that can be read.
constexpr int OFFER_DAYS = 365;
constexpr int OFFER_SHOPS = 1500;         ///< People in a town whose shops ask for goods.
constexpr int OFFER_PEOPLE = 500;         ///< People in a town, before many of them want to go somewhere.
constexpr int OFFER_NEAR = 1000, OFFER_FAR = 16000; ///< Metres. Near enough to be built within the time.

/* Shops of towns. */
constexpr int SHOP_TOWN = 200, SHOP_PEOPLE = 200; ///< Of each kind in a year: for the town, and for each 1,000 people. One well served works fills a town of about 4,500.
constexpr int SHOP_FALL = 250;            ///< Thousandths less pay when twice as much comes as they need, and so on...
constexpr int SHOP_LEAST = 500;           ///< ...down to this.

/* Stations. */
constexpr double STATION_SLOPE = 0.03;    ///< The land may rise so much. Joris's wish.
constexpr double END_SLOPE = 0.012;       ///< Of a track from whose end a new station goes on.
constexpr double STATION_CUT = 7;         ///< Metres of earth above or below, at most.
constexpr double PLATFORM_RADIUS = 300;   ///< See Art/STATIONS.md.
constexpr double PLATFORM_LEAST = 20, PLATFORM_MOST = 450; ///< One wagon, up to a train of 22 wagons.
constexpr double STOP_LENGTH = 14, STOP_SLOPE = 0.08; ///< Room for one long bus. Not less: a new road over hills is 7.7% steep nearly everywhere, and must still get its stops and depots.
constexpr double STOP_RAILS = 20;         ///< Metres between a stop and the middle of a track over the road: the tail of the longest tram that stands there is clear of the rails.
constexpr double JOIN_NEAR = 70;          ///< Metres to a station that takes a new part by itself: across a square.
constexpr double STATION_NEAR = 120;     ///< So far from its nearest part the place of a station may lie. Trips are paid from there.
constexpr double STATION_SPREAD = 900;    ///< Largest distance between two parts: two long platforms in a row.
constexpr double REACH_RAIL = 420, REACH_BUS = 170, REACH_TRUCK = 200; ///< Walking distance: five minutes to a train, two to a bus.
constexpr int64_t PLATFORM_PRICE = 22500; ///< For each square metre: 100 m of 4 m wide costs 90,000.
constexpr int64_t STOP_PRICE = 4000000;   ///< 40,000 for one side of a street.

/* Ratings, in thousandths. Together 1,000 without a statue. */
constexpr int RATE_BASE = 200;
constexpr int RATE_OFTEN = 310, OFTEN_BEST = 1500, OFTEN_WORST = 9500; ///< Ticks since the last vehicle: one month, and half a year.
constexpr int RATE_READY = 90;            ///< One stands there and loads.
constexpr int RATE_SPEED = 170;
constexpr int RATE_MODERN = 80, MODERN_YEARS = 12;
constexpr int RATE_FEW = 150;             ///< Little cargo waits: at most what comes in a month. With four months of it the points become a loss.
constexpr int RATE_STATUE = 80;
constexpr int RATE_STEP = 12;             ///< Change in each 100 ticks: from nothing to good in about nine months, so one missed train is no disaster.
constexpr int RATE_START = 550;
constexpr int DOCK_PATIENCE = 8;          ///< People at a dock go home so many times less often: they know when the ferry sails, and that no other one comes.
constexpr int GONE_TICKS = 365 * DAY_TICKS; ///< Without any vehicle for a year, and without a line that brings one, a kind is not collected any more.

/* People. */
constexpr int TRIPS = 150, LETTERS = 40;  ///< Trips and bags of mail in a month for 1,000 people: a town of 1,800 fills a small train each month.
constexpr int FIRST_WAIT = 60;            ///< At most so many already wait at a stop when its first line begins: about one tram full.
constexpr int FIRST_YEAR = 240;           ///< And in one town for one company in a year: the stops of two first lines. A good stop gets seven times as many by itself, so opening stops again and again brings nothing.
constexpr int TRIP_TIME = 6000;           ///< Ticks: a trip of five minutes is half as attractive as one next door.
constexpr int TRIP_WALK = 700;            ///< Metres that people rather walk.
constexpr int TRIP_WISH = 400;            ///< With places of so many people in reach, half of all wishes to travel come true.
constexpr int REFIT_DEPOT = 12, REFIT_PLANE = 10, REFIT_STOP = 120; ///< Changing a vehicle for another cargo costs this part of its price: in a depot, in a hangar, and at a stop on its way.
constexpr int CHANGE_TICKS = 600;         ///< What people think of a change: 30 seconds longer.
constexpr int STAY_TICKS = 400;           ///< Of a vehicle at a stop, before it is known.
constexpr int BOARD_MORE = 1200;          ///< People take a vehicle that comes now, when it is at most 20% slower than the best way.
constexpr int BACK_PART = 12;             ///< One in so many of the visitors goes home in each 100 ticks: most within a month and a half.
constexpr int LINE_FORGET = 2 * 365 * DAY_TICKS;

/* Tracks. */
constexpr double SMOOTH = 0.98;           ///< Cosine of the largest corner at a switch that a train can take, 11 degrees. The network makes bends without any corner.
constexpr double TOUCH = 3.7;             ///< Middles of two tracks closer than this: wagons of 3.0 m would touch, with some air for bends.
constexpr double OVER = 4.5;              ///< Metres of height between two tracks that do not touch.
constexpr double SIGNAL_GAP = 2;          ///< A train stops so far in front of a signal or the end of the track.
constexpr double SIGNAL_SPACE = 250;      ///< Between signals in a row, when nothing else is asked: a bit longer than a long early train.
constexpr int64_t SIGNAL_PRICE = 300000; ///< 3,000: one for each 250 m makes a track 7% more expensive.
constexpr int64_t DEPOT_PRICE = 9000000; ///< 90,000: a sixth of the first train.
constexpr int64_t WAYPOINT_PRICE = 500000;
constexpr double SHED = 25, SHED_HALF = 4.2; ///< Length of a depot building, and half its width for one track. Tracks of depots beside each other lie 6.5 m apart, see Art/TRACKSIDE.md.

/* Trains. A day is 2.5 seconds, so trains get going faster than real ones, but hills are as hard as they are. */
constexpr double INERTIA = 0.35;          ///< Of the real mass when a train gets going: a full coal train reaches 60 km/h in about a minute and a half, not in five.
constexpr double ROLLING = 0.0018;        ///< Resistance of wheels, for each newton of weight.
constexpr double AIR = 3.2;               ///< Newtons at 1 m/s, times the square of the speed.
constexpr double DRIVE = 0.85;            ///< Of the power that reaches the wheels.
constexpr double QUICKEST = 0.6;          ///< m/s2. More would throw passengers over.
constexpr double BRAKING = 0.7;
constexpr double BEND_PULL = 1.6;         ///< m/s2 to the side: 43 km/h in the tightest bend of 90 m, 80 km/h beside a platform of 300 m.
/* How trains ride on each kind of track: rolling resistance, pull to the side, getting going, and braking. A year lasts 15 minutes and lines
 * are short, so a train of 480 km/h must reach its speed within 6 km and stop within 6 km, or nobody would ever see it go fast. */
struct Ride { double rolling, bend, quickest, braking; };
constexpr Ride ON_RAILS{ROLLING, BEND_PULL, QUICKEST, BRAKING};
constexpr Ride ON_BEAM{0.0035, 2.6, 0.9, 1.0};     ///< Monorail. Rubber tyres roll heavier, but they hold the beam and the train leans into the bend: 160 km/h with 760 m.
constexpr Ride ON_MAGNETS{0.0010, 4.2, 1.5, 1.5};  ///< Maglev. Nothing touches, the beam lies on its side in a bend, and magnets brake: 300 km/h with 1,650 m.
constexpr double CREEP = 1.2;             ///< m/s. A train that is too heavy for a hill still gets up at walking speed, so no line is blocked for ever.
constexpr double DEPOT_SPEED = 7;         ///< m/s, 25 km/h, in and out of a depot.
constexpr double SIGHT_SPEED = 4;         ///< m/s, 15 km/h, past a red signal.
constexpr double SIGHT = 60;              ///< Metres that the driver sees ahead then.
constexpr int TURN_TICKS = 60, TURN_CAR = 12, TURN_ENGINE = 3; ///< Turning around: 3 seconds, and for each wagon 0.6 more, or 0.15 with a cab at the back.
constexpr double TURN_COST = 500;         ///< Metres that a train drives rather than turn around.
constexpr double TAKEN_COST = 600;        ///< Metres of detour for a track where another train is now.
constexpr double HEAD_ON_COST = 3000;     ///< The same for a track where another train comes the other way: more than for the pieces of a loop that one is just leaving.
constexpr int64_t CROSSING_WORTH = 40000000; ///< 400,000: what a whole line may cost more when it goes over an own track instead of across it.
constexpr int SEARCH_TICKS = 60;          ///< A waiting train looks for another way each 3 seconds.
constexpr int DEPOT_TICKS = 100;          ///< Time inside for a service.
constexpr double DEPOT_DETOUR = 4000;     ///< Metres to a depot that a train goes to by itself.
constexpr int STATUS_TICKS = 100;         ///< Five seconds without a way, before the window of the train says so.
constexpr int STUCK_TICKS = 1200;         ///< A minute at a red signal, before a train may turn around by itself.
constexpr int HOLD_TICKS = 1200;          ///< A minute behind a train that waits, before the game says that a place to pass would help.
constexpr int JAM_TICKS = 200;            ///< Trains that wait for each other are looked for each 10 seconds.
constexpr int64_t DOOR_PRICE = 1250000;   ///< A second entrance: 12,500, about a fifth of a small platform.
constexpr int64_t DOOR_METRE = 45000;     ///< And 450 for each metre of the bridge or tunnel to it.
constexpr double DOOR_FAR = 90;           ///< The longest way under or over the tracks: twelve tracks with their platforms.
constexpr int64_t ROOF_PRICE = 2500000;   ///< A landing on a roof: 25,000. Less than a small field for helicopters, because there is no ground to level.
constexpr double ROOF_TOP = 11;           ///< Metres from the floor of a headquarters to the landing. Its part in the world is 10 m high.
constexpr double ROOF_HALF = 9;           ///< Half the side of that landing. The house itself is 26 m wide.
constexpr int GUEST_FEE = 60;             ///< Per cent of its running costs that a train pays each day on the track of another company. Clearly cheaper than own track, and worth it for the owner of a quiet line.
constexpr int STOP_GUESS = 15;            ///< Seconds at a platform, for telling when a way will be free.
constexpr int OFFER_RAIL = 2000, OFFER_RAIL_FAR = 5000; ///< Metres. Works at such a distance go first: a railway is worth its price there.
constexpr int OFFER_CHANCE = 50;          ///< Per cent of the new models that a maker offers to one company first.
constexpr int OFFER_STANDS = 60;          ///< Days to answer: two and a half minutes.
constexpr int SHARE_TICKS = 20;           ///< Vehicles that share what comes in take turns of a second.
constexpr double TRAIN_LONGEST = 450;     ///< As long as the longest platform.

/* Reliability, in thousandths. */
constexpr int DAYS_SERVICE = 200;         ///< Between two services: less than one round of a long line, so most trains go once in a year.
constexpr int LONG_DUE = 3;               ///< So many times as long without one, and it goes to any depot, however far.
constexpr int WEAR = 1000;                ///< Lost in a day, in millionths of what the model allows: a fifth after 200 days.
constexpr int WORN = 300;                 ///< But never less than this part of it, in thousandths.
constexpr int BREAK_FEW = 660, BREAK_MANY = 220; ///< Days until a train without any reliability stops once. A serviced one with 80% stops once in three years, a neglected one with 30% twice in a year.
constexpr int BROKEN_TICKS = 160;         ///< 8 seconds.
constexpr int TEETHING_YEARS = 3;         ///< A new model loses up to a quarter of its reliability in its first years.
constexpr int WRECK_TICKS = 1200;         ///< A minute until the track is free again.
constexpr int GRIEF = -120, GRIEF_TICKS = 180 * DAY_TICKS; ///< Rating after an accident, for half a year.

/* Roads. A town of the game has streets of 40 to 80 m between crossings, so everything about traffic is short and quick. */
constexpr double ROAD_PULL = 2.4;         ///< m/s2 to the side: 21 km/h in the tightest bend of 14 m, 56 km/h with 100 m.
constexpr double TURN_PULL = 2.8;         ///< The same at crossings, where people turn the wheel more: 15 km/h around a corner of 6 m.
constexpr double TOUCH_ROAD = 2.75;       ///< Middles of two ways over a crossing closer than this: vehicles of 2.5 m would touch.
constexpr double END_ROOM = 7;            ///< Metres at the end of a road where vehicles turn around.
constexpr double GATE_ROOM = 5;           ///< Metres from the middle of a track to the line where vehicles wait.
constexpr double YARD_WIDE = 18, YARD_DEEP = 16; ///< Ground of a road depot, along the road and away from it.
constexpr double YARD_CLEAR = 13;         ///< Metres of road without a crossing on both sides of its gate, so that a long bus gets in.
constexpr int64_t YARD_PRICE = 7000000;   ///< 70,000: less than a depot for trains, because everything is smaller.
constexpr int64_t POINT_PRICE = 1000000;
constexpr int64_t LIGHTS_PRICE = 2500000; ///< 25,000 for a crossing.
constexpr double RING_SMALLEST = 16, RING_LARGEST = 40; ///< Radius of a roundabout, to the middle of the road. A bus of 18 m needs the smallest one.
constexpr double RING_USUAL = 28;         ///< The size that is tried first. Four roads then leave room for a bus between them. Measured in a busy town with one at each second crossing: 28 m is about as fast as ordinary crossings (4.9 to 5.3 m/s against 5.2), 20 m a fifth slower, 16 m half as fast.
constexpr double RING_ROOM = 1.5;         ///< Metres of the ring that must be left between two roads.
constexpr double RING_SLOPE = 0.05;
constexpr int64_t RING_PRICE = 60000;     ///< 600 for each metre: about 60,000 for the smallest one, three times as much as traffic lights.

/* Traffic. */
constexpr double ROAD_BRAKE = 3.0;        ///< m/s2 that everybody can brake with. The distances between vehicles count on it.
constexpr double ROAD_EASE = 2.0;         ///< And what drivers use for a place where they know that they must stop.
constexpr double REACTION = 0.6;          ///< Seconds. With it a queue leaves a light at about one car in two seconds.
constexpr double ROAD_GAP = 2.0;          ///< Metres between two vehicles that stand.
constexpr double STOP_LINE = 0.8;         ///< Metres before the crossing where the first one stands.
constexpr double SIDEWAYS = 1.3;          ///< Metres a second to the side while changing lanes: two and a half seconds.
constexpr double PASS_CLEAR = 2.3;        ///< Metres to the side where two vehicles no longer touch.
constexpr double PASS_MOST = 320;         ///< Metres of the other lane that somebody borrows to overtake.
constexpr double PASS_FASTER = 2.5;       ///< m/s. With less difference nobody overtakes.
constexpr double ROAD_QUICKEST = 1.6;     ///< m/s2 for getting going, with people standing in the bus.
constexpr double ROAD_CREEP = 2.0;        ///< m/s. A full truck gets up every hill at walking speed.
constexpr double ROAD_ROLLING = 0.010, ROAD_AIR = 2.6; ///< Rubber on a road, and wind as for trains.
constexpr double DRIVEWAY = 9;            ///< Metres along the lane for the bend into a depot.
constexpr double BAY_LONG = 19, BAY_WIDE = 5; ///< The longest bus is 17.8 m. Between two of them there is room for people.
constexpr double BAY_BEND = 7;            ///< Radius of the ways in a yard: tight, but they drive slowly there.
constexpr double BAYS_EDGE = 2.5;         ///< From the pavement to the middle of the lane along the front, and the same behind the lane at the back.
constexpr double TRAM_BAY_LONG = 28.5;    ///< The longest tram is 27 m.
constexpr double TRAM_BAY_BEND = 10;      ///< Radius of rails in a yard: tight, as in old depots of trams, but a wider one takes the ground of a whole block.
constexpr double TRAM_BAYS_EDGE = 9;      ///< From the pavement to the rails along the front: so much, that a tram can turn around into the other lane with nearly that radius.
constexpr int64_t TRAM_BAY_RAILS = 1500000; ///< 15,000 more for each bay, for rails and points.
constexpr int BAYS_LEAST = 2, BAYS_MOST = 10;
constexpr double BAYS_FALL = 1.2;         ///< Metres that the road may climb beside it, because the yard itself is level.
constexpr double BAYS_BEND = 0.6;         ///< Metres that the road beside it may bend away from a straight line.
constexpr int64_t BAYS_PRICE = 6000000, BAY_PRICE = 3000000; ///< 60,000 for the ground and the ways, and 30,000 for each bay: with many bays cheaper than stops along streets, but it needs the room.
constexpr double BAYS_HIGH = 5.4;         ///< Of the building over the bays. The highest truck is 4 m.
constexpr int64_t BAYS_HALL = 4000000, BAY_HALL = 1500000; ///< 40,000 for a building over the bays, and 15,000 for each of them.
constexpr double LAY_WIDE = 3.4;          ///< A bay beside the lane: room for a bus of 2.55 m and an open door.
constexpr double LAY_SLIP = 12, LAY_LEAD = 2.5; ///< Metres along the road to get out of the lane, and the straight piece before it. Shorter ones would swing the tail over the pavement.
constexpr int64_t LAY_PRICE = 2200000;    ///< 22,000: more than a stop in the street, because the pavement moves back, and far less than a yard.
constexpr double CROSS_COST = 5;          ///< Seconds that it costs to wait for a gap and cross the road into a yard.
constexpr double DRIVEWAY_SPEED = 3.5;
constexpr int ROAD_PATIENCE = 600;        ///< Ticks at a crossing, after which somebody goes before the larger road.
constexpr int ROAD_LOST = 1500;           ///< Ticks, after which somebody takes any way that is free, so that no jam lasts for ever.
constexpr int ROAD_STUCK = 3000;          ///< Ticks. When all in a circle have waited so long for each other, one is towed to a depot.
constexpr int YARD_NEWS = 3 * MONTH_TICKS; ///< A vehicle that can't get out of its depot for so long is news.
constexpr double WAY_HASTE = 1.2;         ///< How much a search prefers roads towards the goal. With 1 it finds the very best way, but looks at five times as many roads.
constexpr int GATE_SECONDS = 9;           ///< A level crossing closes so long before the train: a slow truck of 16 m needs six.
constexpr int GREEN_TICKS = 200, GREEN_MOST = 600; ///< Of traffic lights: 10 seconds, and up to 30 while more come.
constexpr int BUSY_LIGHTS = 1500, BUSY_CALM = 150; ///< Ticks that vehicles have waited lately, for lights to come and to go.
constexpr int LIGHTS_YEAR = 1920;
constexpr int ROAD_SEARCH = 60;           ///< Ticks until somebody without a way looks again.
constexpr int ROAD_SEARCH_LOST = 300;     ///< The same after it has found none: looking everywhere takes time.
constexpr double QUEUE_COST = 12;         ///< Seconds for each vehicle that is on its way to the same stop.
/* Tolls. A truck earns about 12,000 on a kilometre with a full load, and has to drive back empty. */
constexpr int64_t TOLL[4] = {0, 30, 60, 120}; ///< Cents for each metre, for a vehicle of another company.
constexpr int64_t TOLL_CARS = 10;        ///< People's own cars pay a tenth of that.
constexpr double TOLL_HASTE[4] = {0, 0.015, 0.035, 0.08}; ///< Seconds for each metre: so much longer another way may take. A country road takes 0.045 s for a metre.
constexpr double BACK_COST = 22, GATE_COST = 5, CROSSING_COST = 2; ///< Seconds for turning around, a level crossing, and a crossing.
constexpr double ROAD_DETOUR = 180;       ///< Seconds to a depot that a vehicle goes to by itself.
constexpr int FLIP_TICKS = 80;            ///< A tram driver walks to the other end.
constexpr int CARS_FROM = 1905, CARS_ALL = 1965; ///< The years in which the people get their cars.
constexpr int PEOPLE_FOR_CAR = 30;        ///< In the end one car is on the road for so many people: a town of 3,000 has 100. More would fill the short streets of a small town.
/* Before that they drive with a horse and a cart. */
constexpr int CARTS_GONE = 1940;          ///< From CARS_FROM until then there are fewer every year. Cars come about as quickly, so the streets stay equally full.
constexpr int PEOPLE_FOR_CART = 90;       ///< One cart is on the road for so many people, as many as cars in 1925.
constexpr double CART_LONG = 6.5;         ///< Metres, with the horse. By this length a cart is known, also in a save.
constexpr double CART_LOOKS = 60;         ///< Metres behind it in which its driver sees a bus or a tram coming.
constexpr double CART_WALK = 1.0;          ///< m/s, while somebody quicker passes it.
constexpr int CARS_MOST = 2500;           ///< Cars and carts on the whole map, for the speed of the game.
constexpr int CAR_GIVES_UP = 1600;        ///< Ticks in a jam, after which a car is taken away. At a crossing it takes any way out before that.
constexpr double HOUSE_BEND = 5;          ///< Radius of the way from a lane into the yard of a house.
constexpr double HOUSE_FAR = 30;          ///< Metres from the road to the middle of a house with a yard, at most.
constexpr int HOUSE_LOOKS = 10;           ///< Ticks: so often who wants to go home looks for the next yard.

/* ---------------------------------------------------------------- Ships and water */
constexpr double RAPIDS = 0.003;          ///< A river that falls more than 3 m in a kilometre is too fast. Large rivers with ships fall ten times less.
constexpr double DECK_THICK = 1.4;        ///< Of a bridge, from the road or rails to its lowest beam.
constexpr double LEAF_LEAST = 12, LEAF_MOST = 35; ///< Half the length of the part of a bridge that opens. 70 m in all is as much as the largest real ones, and leaves room for the widest ship.
constexpr double LEAF_PIER = 6;           ///< At each end of it ships keep so far away from the pier.
constexpr double LEAF_SHALLOW = 1.7;      ///< Metres of water where the smallest ship can go. Nowhere else a bridge needs to open.
constexpr double LEAF_BARRIER = 4;        ///< Road vehicles wait behind barriers so far before it.
constexpr double LEAF_STOP = 10;          ///< A ship that waits lies so far before the bridge.
constexpr double LEAF_DOCK = 110;         ///< Metres to a dock or shipyard: the longest ship that passes can lie between them and wait.
constexpr int64_t LEAF_PRICE = 3600000, LEAF_METRE = 120000; ///< 36,000 for the machines, and 1,200 for each metre that opens: about as much as a ramp up to 8 m, but without the room for it.
constexpr int KEEL_ROOM = 5, MAST_ROOM = 5; ///< Decimetres between a ship and the ground, and between it and a bridge.
constexpr int32_t SHALLOWEST = 16;         ///< Decimetres: less is no place for a dock, a shipyard or a buoy. The smallest boat needs that.
constexpr double DOCK_FAR = 110;          ///< Metres that a deck may reach out to deep water. Longer ones exist, but the shore is long enough to find a better place.
constexpr double DOCK_WATER = 40;         ///< Metres of deep water that ships need before a quay.
constexpr double DOCK_HILL = 7;           ///< Metres that the land behind it may rise above the water: as much as a platform may cut.
constexpr double DIG_LAND = 0.15;         ///< So much of the water before a quay may be a bank that is dug away. More would be a basin in the land.
constexpr double DIG_REACH = 500;         ///< Metres: as deep as is asked, the water must go on so far from the quay, or no ship ever comes.
constexpr double DIG_FAR = 200;           ///< So far from a quay the water is made deeper at once, when it is shallow up to there.
constexpr double YARD_TOP = 1.2;          ///< The floor of a shipyard above the water.
constexpr double DOCK_TOP = 1.8;          ///< Its deck above the water: waves stay below it.
constexpr double MOOR_ASIDE = 32;         ///< Metres beside the quay from where a ship moves sideways to it.
constexpr double MOOR_TURN = 20;          ///< Long ships turn before they come closer: this much more than half their length from the quay, so that they don't touch their neighbours.
constexpr int64_t SHIPYARD_PRICE = 16000000; ///< 160,000: more than a depot for trains, and it needs no track.
constexpr int64_t BUOY_PRICE = 500000;    ///< 5,000.
constexpr double SHIP_EASE = 0.3, SHIP_PULL = 0.22; ///< Metres in a second, for each second: braking and speeding up. Real ships need longer, but a year lasts only 15 minutes.
constexpr double SHIP_TURN = 0.08;        ///< Radians in a second on the spot: half a turn in a harbour takes 40 seconds.
constexpr double SIDE_SPEED = 2.4;        ///< Metres in a second, sideways to the quay with tugs.
constexpr double SHIP_LEAN = 0.3;         ///< Of its speed, to the side of its way.
constexpr double SHIP_RESERVE = 380;      ///< Metres before a dock where it asks for a place: enough to stop.
constexpr double SHIP_OUTSIDE = 1200, SHIP_APART = 100; ///< Metres before a dock where it anchors when many wait there already, and so much further back for each one that stays outside too.
constexpr int SHIP_CROWD = 2;             ///< Ships that wait near a dock, besides one for each 80 m of quay.
constexpr double SHIP_CLOSER = 500;       ///< Metres: from further away it comes closer when its turn is near.
constexpr double SHIP_NEXT = 130;         ///< Metres from a dock: so far away the next ship may set off for a place that another one is just leaving.
constexpr double SHIP_BESIDE = 40;        ///< Metres between two pieces of a quay, so that ships come and go there at the same time.
constexpr double SHIP_GAP = 4, SHIP_PASS = 12; ///< Metres between ships at rest, and between ships that sail.
constexpr int SHIP_LOOK = 10;             ///< Ticks between two looks around.
constexpr double SHIP_AHEAD = 48;         ///< Seconds that it looks ahead: the time to stop from full speed.
constexpr double SHIP_DANGER = 9;         ///< Seconds before two ships would touch: both brake as hard as they can.
constexpr int SHIP_AROUND = 100;          ///< Ticks until it looks for a way around ships that lie still.
constexpr int SHIP_PATIENCE = 1200;       ///< Ticks: after a minute it goes on slowly past the others, so that nobody blocks another for ever.
constexpr int SHIP_SEARCH = 40, SHIP_SEARCH_LOST = 600; ///< Ticks until it looks for a way again, and after it found none.
constexpr double SHIP_DETOUR = 4000;      ///< Metres to a shipyard that it goes to by itself.
constexpr double ANCHOR_NEAR = 170, ANCHOR_FAR = 900; ///< Metres from a dock where ships wait.

/* Ships in canals */
constexpr int32_t CANAL_BEAM = 60, CANAL_HEIGHT = 75; ///< Decimetres: two boats of 6 m pass in 20 m of water, and bridges leave 8 m.
constexpr double CANAL_LANE = 5.5;        ///< Metres to the right of the middle: 5 m between two that pass, and 1.5 m to the bank.
constexpr double CANAL_IN = 150, CANAL_OUT = 110; ///< Metres before and after a canal where a ship already keeps to its lane, so that its mouth stays free.
constexpr double CANAL_SHIFT = 80;        ///< Metres in which it comes to its lane.
constexpr double CANAL_GAP = 7;           ///< Metres between two that follow each other.
constexpr double LOCK_LINE = 76;          ///< Metres from the middle of a lock to the bow of a ship that waits. Two locks may stand so close that ships from both sides wait beside each other between them.
constexpr double LOCK_SPEED = 4;          ///< Metres in a second, in and out of a lock.
constexpr double LOCK_COST = 500;         ///< Metres of way that a lock is worth: about 50 seconds.
constexpr double MEET_LINE = 52, MEET_ROOM = 42; ///< The same for the place where canals meet, and how far that reaches.
constexpr double DOOR_NEAR = 40, DOOR_OUT = 60; ///< Metres from the end of a canal to open water on the chart, and the straight stretch before it.
constexpr double DOOR_ASK = 450;          ///< Metres before a canal where a ship asks whether there is a place in it. If not, it goes to anchor.
constexpr int VOYAGE_ROUNDS = 8;          ///< So often the best way is checked. After that the last one is good enough.
constexpr int CANAL_SIGHT = 400;          ///< Metres ahead where others matter: more than enough to stop.

/* Oil rigs */
constexpr int32_t RIG_FROM = 1950, RIG_UNTIL = 2035; ///< Years in which new ones are built: from the first ones far from the coast, until oil goes out of use. Those that stand go on until they are dry.
constexpr double RIG_SHALLOWEST = 7, RIG_DEEPEST = 120; ///< Metres of water: enough for the largest tanker, and as far as legs reach.
constexpr double RIG_ROOM = 140;          ///< Metres of deep water around it: a tanker of 124 m turns beside it.
constexpr double RIG_COAST = 500;         ///< Metres to the coast, so that no dock on land reaches its oil.
constexpr double RIG_APART = 900;         ///< Metres between two of them.
constexpr double RIG_DECK = 14;           ///< Metres of its deck above the water: above the highest waves.
constexpr double RIG_LANDING = 160;       ///< Metres of berth, on piles on both sides of it: each for the largest tanker, or for two small ships.
constexpr int PUBLIC_STAY = 2400;         ///< Ticks: two minutes at a landing for everybody. Then it leaves when a ship of another company waits, full or not.
constexpr int32_t RIG_CREW = 90;          ///< People who live there. They fill a small ferry each month.
constexpr int SEA_ROOM = 4;               ///< Points of the chart, so 64 m: further from the shore is not safer.

/* ---------------------------------------------------------------- Aircraft and airports */
constexpr double AIR_REACH = 500;         ///< Metres around a stand: people take a taxi to an aircraft, but not across the whole land. Large airports reach further.
constexpr double BROOK_DEEP = 2.5, BROOK_PART = 0.06; ///< Metres of water, and the part of the ground, that may go through a pipe below an airport. Without that a brook would stop almost every one.
constexpr double AIR_EDGE = 15;           ///< Metres of grass around everything.
constexpr double CLEAR_AIR = 10;          ///< Metres between the wings of two that use a runway and the lane beside it.
constexpr double WING_AIR = 5;            ///< The same between lanes.
constexpr double WALL_AIR = 12;           ///< From a nose to the terminal.
constexpr double TERMINAL_DEEP = 20;
constexpr double FREE_FAR = 1100;         ///< Metres before and behind a runway that must stay free,
constexpr double FREE_RISE = 0.05;        ///< and how fast that rises: half as steep as aircraft come down.
constexpr double FREE_WIDE = 40;          ///< Metres to both sides of the middle.
constexpr double FREE_LOW = 4;            ///< Metres that things may be higher than the runway right at its end.
constexpr double NOISE_FAR = 300;         ///< Metres at which half of the noise is left. With 800 the villages of a small map left no place at all for a large airport.
constexpr int32_t NOISE_BASE = 18, NOISE_PEOPLE = 90; ///< A village bears the smallest airfield, and for so many people it bears one more: a town of 5,000 a town airport beside it.
constexpr double NOISE_TOWN = 5000;       ///< Metres. Towns further away don't care, and a fixed number counts airports as near.
constexpr int64_t RUNWAY_PRICE = 9000;    ///< Cents for one square metre with everything below it: ten times a platform would be real, but nobody could pay it.
constexpr double TOUCH_DOWN = 30;         ///< Metres behind the start of the runway.

/* Aircraft that move. Metres, seconds. */
constexpr int32_t AIR_REAL = 150;         ///< Km/h up to which aircraft go as fast as on paper. A jet of 900 km/h does 400 in the world: twice a fast train, and not six times.
constexpr double ROLL_FAST = 24, ROLL_ROW = 15, ROLL_BEND = 10, ROLL_PUSH = 5; ///< On the lanes, along the stands, in bends, and when a tractor pushes it back.
constexpr double ROLL_START = 2.5, ROLL_BRAKE = 3; ///< Speeding up and slowing down on the lanes, faster than real, because a day here is short too.
constexpr double ROLL_LONG = 32;          ///< On a runway, when the way out is far.
constexpr double LAND_BRAKE = 3.2;        ///< After landing.
constexpr double ROLL_LOOK = 12;          ///< It takes the next piece of the lane so many metres earlier than needed, so that it rolls on evenly.
constexpr int RING_FREE = 2;              ///< So many pieces of the circle past the stands always stay free. With none left nobody could move.
constexpr double AIR_FASTER = 2.5, AIR_SLOWER = 2; ///< In the air.
constexpr double AIR_LEAN = 0.62;         ///< Pull to the side in a bend, in g: 32 degrees, as an airliner that is in a hurry.
constexpr double AIR_BEND = 130;          ///< Radius of the smallest circle.
constexpr double AIR_STEP = 80;           ///< From one circle to the next above it: more than the largest one is high, so that it looks calm.
constexpr double AIR_GAP = 34;            ///< Two that are near each other keep at least so much height between them. Below half a step, because traffic on its way flies between the circles.
constexpr double AIR_NEAR = 200;          ///< What near means,
constexpr double AIR_SOON = 14;           ///< also in so many seconds.
constexpr double PILE_LOW = 240, PILE_ASIDE = 380; ///< The lowest circle above the airport, and metres between the runway and the circles.
constexpr double PILE_ROOM = 900;         ///< Radius of the ground that the circles are above, for the height of hills.
constexpr double HIGH_LOW = 200, HIGH_MOST = 700, HIGH_PART = 0.09; ///< Height on the way: a part of the distance, because a short hop never gets high.
constexpr double OVER_HILLS = 140;        ///< At least so much above the highest hill on the way.
constexpr double STEEP_UP = 0.16, STEEP_DOWN = 0.14, STEEP_LAST = 0.3; ///< Climbing, coming down, and at most in the approach.
constexpr double GLIDE = 0.1;             ///< The way down to the runway: 6 degrees, steeper than real so that the approach stays on small maps.
constexpr double FLARE = 150;             ///< Metres over which it becomes level above the runway.
constexpr double FINAL = 1000, FINAL_MOST = 5500; ///< Length of the straight line before the runway for the heaviest, see FinalOf. Longer when it has to come down from high.
constexpr double FAR_OUT = 1900;          ///< So far before a landing it still gives way to others.
constexpr double POINT_APART = 100;      ///< Metres between two points of a company for orders.
constexpr int POINTS_MOST = 500;          ///< So many for a company.
constexpr double ASK_FAR = 4000;          ///< It asks for a landing so far from the circles.
constexpr double LIFT_PART = 0.55;        ///< Part of the runway that it needs after which it leaves the ground.
/* An aircraft at a stand: stairs and trucks come, stay for a moment, and go before it leaves. Loading goes on until they go. */
constexpr int SERVE_LEAST = 80, SERVE_MOST = 180; ///< Ticks in which they come, and again to go: 4 seconds for the smallest, 9 for the largest. Real ones take half an hour, but a day lasts 2.5 seconds here and stands are what a busy airport lacks.
constexpr int SERVE_LENGTH = 500;         ///< Decimetres: from this length on it takes the most.
constexpr int SERVE_STAY = 40;            ///< And two seconds between, when there is nothing to load.
constexpr double START_WAIT = 25;         ///< When somebody waits so long to start, the landings leave a gap.
constexpr double LAND_GAP = 17;            ///< Seconds between who rolls off the runway and the next one that lands.
constexpr double LAND_LATE = 10;           ///< Seconds after the runway is ready. Who would land later than that looks for a better moment on its circle.
constexpr double BEHIND_START = 60;        ///< Metres between the tail of who rolls away and who goes on to the runway behind it.
constexpr int START_ROW = 4;               ///< So many, and one more for each runway, may be on their way to it. The others wait at their stands.
constexpr double HOVER = 40;              ///< Height above the ground where a helicopter stops flying and goes straight down,
constexpr double RIG_PAD_OUT = 43.5;      ///< Metres from the middle of the deck to the landing for helicopters.
constexpr double RIG_PAD = 6;             ///< The landing for helicopters above the deck of an oil rig, away from the waves and the flame.
constexpr double SINK_SPEED = 4;          ///< so fast.
constexpr int LIMP_TICKS = 1200;          ///< A defect: it flies slowly for a minute, or until it is in a hangar.
constexpr double LIMP = 0.6;              ///< So fast.
constexpr int32_t SHORT_RARE = 120000, SHORT_REAL = 400000; ///< Chance of a crash at a landing on a strip that is half as long as needed, in millionths. A bit too short is a bit of risk.
constexpr int32_t LUCK_REAL = 60;         ///< The same on a good runway, only with real accidents, for an aircraft that is worn out.
constexpr double GRIEF_FAR = 6000;        ///< Metres from a crash in which stations of the company lose their good name.
constexpr double AIR_DETOUR = 9000;       ///< Metres that it flies for a service without an order.

/* Rivers */
constexpr int64_t RIVER_PRICE = 80000;    ///< Cents for each metre of river that is dredged...
constexpr double RIVER_EARTH = 8;         ///< ...and so many times the price of earth on land for what is dug out. Under water everything is slow.

/* Lighthouses and transmitters */
constexpr double LIGHT_APART = 2500;      ///< Metres. One can be seen from the next one in clear weather, but never two in one view of the shore.
constexpr double LIGHT_HIGHEST = 45;      ///< Of the land that it stands on: higher up fog and clouds would hide its light.
constexpr double LIGHT_HEIGHT = 24;       ///< A tower of seven floors with the lamp.
constexpr double MAST_REACH = 1000;       ///< It stands on the highest land within this distance...
constexpr double MAST_ABOVE = 18;         ///< ...and so many metres above the average there.
constexpr double MAST_APART = 3500;       ///< So that each one marks a region.
constexpr double MAST_HEIGHT = 95;        ///< High enough to find the way by, over any wood or town.
constexpr double BEAM_LEAST = 9;          ///< Seconds for one turn of the light. The slowest takes six more.
constexpr double BEAM_HALF = 0.09;        ///< Half the width of a beam, in radians: a flash of about a third of a second.
constexpr double MAST_BLINK = 3;          ///< Seconds. The red lamps are on for half of it.

/* Light and weather. Only the picture and the sound use them. */
constexpr double LIGHT_DAY = 24;          ///< Minutes of play from sunrise to sunrise: a day that one can feel, in which a year and a half goes by on the calendar.
constexpr double LIGHT_SHARE = 0.72;      ///< Part of it with the sun above the horizon. Nights are short, because most building is done by day.
constexpr double CLOUD_SPEED = 14;        ///< Metres in a second. A shower takes some minutes to pass.
constexpr double DRY_SECONDS = 330;       ///< After a shower the streets shine so long.
constexpr double SNOW_EVERY = 150, SNOW_CHANCE = 0.75, SNOW_LASTS = 75; ///< In the cold months a snowfall over the whole region can come once in so many seconds, and takes so long.
constexpr double MELT_SECONDS = 260;      ///< Fresh snow, when it is freezing. Less in warm weather.

/* Sound */
constexpr double EAR_NEAR = 250, EAR_HIGH = 1300; ///< Metres above the land: single sounds below, only the soft background of the region above.
constexpr int SAME_SOUND = 3;             ///< So many of one kind at once. More of them become a hum.
constexpr double TIGHT = 260;             ///< Metres of radius below which wheels squeal.

} // namespace rv::tune

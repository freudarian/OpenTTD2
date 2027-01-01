// Riverfold: platforms that follow curved tracks, and what stands on them. Only how it looks: the rules say where they are.
#pragma once
#include "rvart/safe.h"
#include "town.h"

namespace rv::art {

constexpr double PLATFORM_HEIGHT = .76; ///< Above the top of the rails.

/** What covers the roofs over platforms. */
enum class CanopyLook : uint8_t { Slate, Tile, Glass, Shingle, Thatch, Cloth, End };
constexpr int CANOPY_LOOKS = static_cast<int>(CanopyLook::End);

struct PlatformSite {
	double length = 100, width = 4;
	/** Middle of the platform at a distance along it, at the height of its top: y along the track, x to the right and z up. */
	SafeFunction<Frame(double s)> along;
	bool left = false, right = true;  ///< Sides with a track: -x and x.
	uint64_t seed = 0;
	double canopy = .4;               ///< Part of the length that has a roof, 0 to 1.
	std::vector<double> stairs;       ///< Where stairs to a footbridge begin. They go up along y and need STAIRS_LENGTH.
	std::vector<double> stairs_back;  ///< The same for stairs that go up the other way: they begin here and end STAIRS_LENGTH before it.
	V3 accent = Rgb(0x2F6B5E);        ///< Colour of ironwork and signs. Give all platforms of a station the same.
	bool varied = false;              ///< Every station gets its own roofs, seats and plants, that fit the climate.
	uint64_t station = 0;             ///< A number for the station: all its platforms get the same roofs.
	Clime clime = Clime::Mild;
	bool dry = true;                  ///< In Clime::Hot: whether it is a desert, and not a jungle.
	SafeFunction<double(V3 place)> land; ///< Height of the land. With it both ends have a wall and steps down to the grass. Empty: they stay open, as until version 35.
};
constexpr double STAIRS_LENGTH = 12.2, BRIDGE_HEIGHT = 5.61;

/** From the middle of a track to the edge of a platform, for wagons of 3 m wide, 20 m long and 14 m between their bogies. */
double EdgeDistance(double radius);

/** How the building of a station looks, in the order of rv::StationStyle. */
enum class StationLook : uint8_t { Halt, Village, Town, Glass, End };
struct StationArt {
	StationLook look = StationLook::Village;
	uint64_t seed = 0;
	Frame frame;                ///< Middle of the building, with x to the street and -x to the platform. All looks fit in 23 x 8 m.
	double floor = 0;           ///< Height of the platform in `frame`, minus 0.12.
	V3 accent = Rgb(0x2F6B5E);  ///< Of signs. Give the platforms the same.
	SafeFunction<double(double x, double y)> ground; ///< Height of the land, seen from `frame`. Empty when it is flat.
	bool varied = false;        ///< More shapes and colours, and buildings that fit the climate.
	Clime clime = Clime::Mild;
	bool dry = true;            ///< In Clime::Hot: whether it is a desert, and not a jungle.
	int year = 0;               ///< In which it was built. Since 1950, and again since 1985, halts, village and town stations look like their time. 0: as before. Not in the toy world, and needs `varied`.
	bool local = false;         ///< As TownArt::local.
	int renewed = 0;            ///< In which it was last modernised, or 0. See KeepsOldStation. Not in the toy world, and needs `varied`.
};
/** Whether a station that is modernised keeps its old building and gets a part of glass or concrete, and does not become all new. */
inline bool KeepsOldStation(uint64_t station) { return Random(station ^ 0x0D1D).Chance(.5); }
/** A colour for ironwork and signs that fits a station. Give it to its building and all its platforms. */
V3 StationAccent(uint64_t station, Clime clime);
/** The building with its clocks, signs, lamps and flags. The hands of the clocks point up. Safe on any thread. */
TownLook BuildStation(const StationArt &art);

/** Pieces on a platform. Like BuildHouse, it always gives the same for the same site. */
std::vector<Placement> BuildPlatform(const PlatformSite &site);
/** Footbridge between the tops of two stairs that begin at a and b. */
std::vector<Placement> BuildFootbridge(const Frame &a, const Frame &b, V3 accent, Clime clime = Clime::Mild, bool dry = true);
/** The part that bends: paving, walls and ramps. Not a piece, so make it for each platform. */
Shape PlatformBody(const PlatformSite &site);
/** What grows against the walls of a platform, on sides without a track. `free` says where there is room. Needs `land`. */
std::vector<Placement> PlantPlatform(const PlatformSite &site, const SafeFunction<bool(V3 place)> &free);

/** The square before the building of a station, with trees, seats and lamps. */
struct CourtArt {
	Frame frame;                ///< As in StationArt.
	double x0 = 4.4, x1 = 12.6, half = 10.5; ///< From the building to the street, and half its width.
	uint64_t seed = 0;
	V3 accent = Rgb(0x2F6B5E);
	Clime clime = Clime::Mild;
	bool dry = true;
	int size = 0;               ///< 0: the small one above. 1 to 3: 8 x 21, 16 x 32 and 26 x 46 m, which CourtFit() sets.
	int year = 0;               ///< Of its paving, lamps and plants: as before 1950, before 1985, or after.
	double Up() const { return this->size > 0 ? .11 : .07; } ///< Its paving above the land. A large one lies over more bends of the land.
	std::vector<V3> path;       ///< The middle of the path from its edge to the road, seen from `frame`. May be empty.
	SafeFunction<double(double x, double y)> ground; ///< Height of the land, seen from `frame`.
};
void CourtFit(CourtArt &court); ///< Sets x0, x1 and half for its size.
Shape PaveCourt(const CourtArt &court);
TownLook BuildCourt(const CourtArt &court);

/** A station of three tracks in a bend with a radius of 300 m, to look at and to measure. `body` gets everything that is not a piece. */
std::vector<Placement> SampleStation(Shape &body, StationLook look = StationLook::Village, bool varied = false, uint64_t seed = 3, Clime clime = Clime::Mild, bool dry = true);

} // namespace rv::art

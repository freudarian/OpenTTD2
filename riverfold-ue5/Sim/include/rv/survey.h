// Riverfold: "What is here?" and what the map window draws over the land. Both only look, and change nothing. See Docs/survey.md.
#pragma once
#include "rv/world.h"

namespace rv {

/** One line of "What is here?". The kind is for its icon. */
struct Fact {
	enum class About : uint8_t { Thing, Owner, Town, Ground, Height, Water, Limit, Bridge, Trees, Station, Work, Price, Rule, COUNT } about = About::Thing;
	std::string text;
};
/** Explains a place: the thing itself first, then who owns it, the ground, the town in charge, what a stop there would reach, and what demolishing costs. On the thread of the game. */
std::vector<Fact> WhatIsHere(const World &world, Vec2 p, uint8_t company);
int64_t RemovalPrice(const World &world, Vec2 p, uint8_t company, std::string &problem); ///< Cents that Remove would cost here. With a problem: why not.

/** What the map window shows over the land, which comes from MapPlan::Picture. */
enum class MapView : uint8_t { Network, Owners, Towns, Service, Traffic, Industries, Flows, Speed, Shops, Profit, COUNT };
struct MapKey { const char *name; uint32_t rgb; };
const std::vector<MapKey> &KeysOf(MapView view);       ///< For the legend. Owners has none: ask the companies.
/** One pixel after the other, from the north-east corner (small x, large y), so turn it over for the screen, as 0xAARRGGBB. 0: nothing here. @param companies Colours for MapView::Owners, by number. On the thread of the game: see Docs/survey.md for the time that it takes. */
struct MapHide {
	uint32_t companies = 0;                ///< One bit for each. They look like nobody's in Owners.
	std::vector<Works> works;              ///< In order. These industries are quiet in Industries.
	std::vector<Cargo> cargo;              ///< In order. These flows are not drawn, and these goods don't count in Shops.
	bool operator==(const MapHide &) const = default;
};
std::vector<uint32_t> DrawMap(const World &world, MapView view, Vec2 low, Vec2 high, int width, int height, uint8_t company, const std::map<uint8_t, uint32_t> &companies = {}, const MapHide &hide = {});

/** Where a ship of this size can go, for the same rectangle: as wide as the water is on the map. Show it while the player chooses a ship, a dock or a canal. @param from Only water that can be reached from here counts as open: a dock or a shipyard. Null: all of it. */
std::vector<uint32_t> DrawWater(const World &world, const ShipSize &size, Vec2 low, Vec2 high, int width, int height, const Vec2 *from = nullptr);
const std::vector<MapKey> &KeysOfWater();              ///< Open, cut off, and too shallow, narrow or low.

/** One vehicle on the map. */
struct Dot {
	enum class Kind : uint8_t { Train, Bus, Truck, Tram, Ship, Aircraft, COUNT } kind = Kind::Train;
	enum class Mood : uint8_t { Drives, Stands, Trouble, COUNT } mood = Mood::Drives; ///< Stands: at a station, or stopped by the player. Trouble: broken, crashed, or it finds no way.
	uint32_t id = 0;                  ///< Of its own fleet, for a click.
	uint8_t company = 0;
	Vec3 p;                           ///< Its front.
};
/** All vehicles in this rectangle that are not in a depot. Draw them over DrawMap(), in every picture if you like. On the thread of the game. */
std::vector<Dot> DotsOn(const World &world, Vec2 low, Vec2 high);

} // namespace rv

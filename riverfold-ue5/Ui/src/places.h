// Riverfold: what the windows of places share.
#pragma once
#include "rvui/places.h"

namespace rvui {

Sheet MakeTowns(const rv::World &w, const Ask &ask);
Sheet MakeTown(const rv::World &w, const Ask &ask);
Sheet MakeBuilding(const rv::World &w, const Ask &ask);
Sheet MakeDistricts(const rv::World &w, const Ask &ask);
Sheet MakeDistrict(const rv::World &w, const Ask &ask);
Sheet MakeIndustries(const rv::World &w, const Ask &ask);
Sheet MakeIndustry(const rv::World &w, const Ask &ask);
Sheet MakeNewIndustry(const rv::World &w, const Ask &ask);
Sheet MakeChain(const rv::World &w, const Ask &ask);
Sheet MakeNews(const rv::World &w, const Ask &ask);
Sheet MakeStations(const rv::World &w, const Ask &ask);
Sheet MakeWaypoint(const rv::World &w, const Ask &ask);
/** The own vehicles whose next stop is this station, the first one on top. */
Part BoardOf(const rv::World &w, const Ask &ask, const rv::Station &station);
Sheet MakeStation(const rv::World &w, const Ask &ask);
/** Adds a sentence for each open subsidy that this place asks for, or that begins here. A click opens the list. */
void AddWishes(Part &part, const rv::World &w, const Ask &ask, const rv::Party &party);

/** Another window for the same player. */
inline Ask OpenAt(const Ask &ask, Window window, uint32_t about = 0) { Ask a; a.window = window; a.company = ask.company; a.player = ask.player; a.count = ask.count; a.eye = ask.eye; a.host = ask.host; a.taste = ask.taste; a.about = about; return a; }
inline Act Show(Vec2 p, double far = 500) { Act a; a.look = Look{p, far}; return a; }
inline int32_t Millimetres(double metres) { return int32_t(std::llround(metres * 1000)); }
inline bool Creative(const rv::World &w) { return w.Creative(); }
/** Why the council does not listen. Empty: it does, or nobody asks it. */
std::string CouncilNo(const rv::World &w, const rv::TownData &town, uint8_t company, int32_t least);
/** Why it cannot be paid. */
std::optional<Button> DeepenFor(const rv::World &w, const Ask &ask, rv::Deepen what); ///< In place.cpp: "Deepen to 3.5 m" for a dock or shipyard that stands, with its price. Nothing when it is deep enough for every ship on sale.
std::string FoundingNo(const rv::World &w, rv::Works kind); ///< In industries.cpp: why no company can choose a place for this one in this game. Empty: it can.
std::string MoneyNo(const rv::World &w, uint8_t company, int64_t cents);
std::string Capital(std::string text);

} // namespace rvui

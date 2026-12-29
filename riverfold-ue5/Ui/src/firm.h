// Riverfold: what the windows for companies share. Not for the game.
#pragma once
#include "rvui/company.h"

namespace rvui {

constexpr Window TOWN = Window::Town, INDUSTRY = Window::Industry, STATION = Window::Station; ///< Of the maps thread: see its header.

/** The world as the economy asks it: what a company owns and earns. */
inline const rv::Outside &OutsideOf(const rv::World &w) { return w.AsOutside(); }
const rv::Company *Firm(const rv::World &w, uint8_t id);          ///< Null: gone.
const rv::Company *FirmOf(const rv::World &w, const Ask &ask);    ///< Ask::about, or the own one.
Ask Open(const Ask &from, Window window, uint32_t about = 0);     ///< Another window, for the same player.
Face PortraitOf(const rv::Company &c);
Cell Named(const rv::Company &c);                                 ///< With its colour.
const char *PaintName(int number);                                ///< Of the palette of COLOURS: "Red"
Tone Gain(int64_t cents);
std::string CargoName(rv::Cargo kind);                             ///< "Coal"
void LoanButtons(const rv::World &w, const Ask &ask, int32_t id, Part &part); ///< Borrow and pay back. Four numbers from id.
/** Where a place of the economy is on the map. */
std::optional<Vec2> PlaceOf(const rv::World &w, const rv::Party &party);

} // namespace rvui

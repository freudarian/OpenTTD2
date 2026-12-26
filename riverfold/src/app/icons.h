/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */


/** @file icons.h Pictures for the buttons. */

#ifndef RIVERFOLD_APP_ICONS_H
#define RIVERFOLD_APP_ICONS_H

#include <cstdint>
#include <vector>

namespace rf {

enum class Icon : uint8_t {
	Select, Track, Station, Depot, Raise, Lower, Smooth, Flatten, Slope, Demolish, Signal, Road, BusStop, TruckStop, RoadDepot,
	Undo, Redo, TestTrain, Pause, Play, Save, Load, Ledger, News, NewGame, Help,
	Go, Stop, Follow, Skip, ToDepot, Sell, Remove, Compare, Clear, Build, Auto, Embankment, Viaduct, Tunnel, Towns, Turn, Copy, Orders,
	Settings, Vehicles, Land, Trees, BuyLand, Sign, Headquarters, Industry, House, Players,
	Count,
};

/**
 * Draw an icon at any size, so that it is sharp on every screen. The subjects follow the toolbars of
 * OpenTTD, but the drawings are new.
 * @return Colours of size x size pixels: red, green, blue and alpha.
 */
std::vector<uint8_t> DrawIcon(Icon icon, int size);

} // namespace rf

#endif /* RIVERFOLD_APP_ICONS_H */

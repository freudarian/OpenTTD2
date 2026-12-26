/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file save.h Saving and loading. */

#ifndef RIVERFOLD_SIM_SAVE_H
#define RIVERFOLD_SIM_SAVE_H

#include "world.h"

#include <filesystem>
#include <memory>

namespace rf {

/** Oldest and newest save version that can be loaded. Add a version for each change of the format. */
constexpr uint32_t OLDEST_SAVE_VERSION = 1;
constexpr uint32_t SAVE_VERSION = 32; ///< 2: companies, stations, orders, cargo and news. 3: levelled stretches of track. 4: map size, and only the changes to the land. 5: kinds of cargo and station ratings. 6: switches and signals. 7: roads and towns. 8: changing industries, news with links, loans and settings. 9: 7 and 8 together, and towns on new maps. 10: vehicle models and the life of vehicles, 15 companies, and the rates of industries. 11: 6 and 10 together. 12: orders in full, timetables and groups. 13: disasters, land of companies, and signs. 14: food for towns. 16: buses and trucks. 18: water for towns. 19: stations with several platforms, and orders to pass a station. 20: one-way roads, houses that stay, planted trees, and trucks for all climates. 21: more settings. 24: fields that change. 23 and 25: road works, and stops that belong to a railway station. 26: colours for each kind of vehicle, faces, and service times of companies. 27: tram tracks. 29: waypoints, places to stop, semaphores, and services by reliability. 30: ships, docks and canals. 32: overhead wires, vehicles that change their cargo, and train crashes.

/** Pack the world in the save format. */
std::vector<uint8_t> PackWorld(const World &world);

/**
 * Unpack a world.
 * @param data Contents of a save.
 * @param[out] error Reason when it fails.
 * @return The world, or nullptr when the data is damaged or not a Riverfold save.
 */
std::unique_ptr<World> UnpackWorld(const std::vector<uint8_t> &data, std::string &error);

/**
 * Write a save. The new file is complete on disk before it takes the place of the old one,
 * and the old one is kept with ".bak" added to its name.
 * @return Reason when it fails, empty when it succeeds.
 */
std::string SaveWorld(const World &world, const std::filesystem::path &path);

/** Read a save, or its backup when the save itself is damaged. In that case error holds a warning. */
std::unique_ptr<World> LoadWorld(const std::filesystem::path &path, std::string &error);

} // namespace rf

#endif /* RIVERFOLD_SIM_SAVE_H */

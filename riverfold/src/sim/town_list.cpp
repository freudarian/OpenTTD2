/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file town_list.cpp Reading lists of towns. After ParseTownData() in src/genworld.cpp. */

#include "town_list.h"

#include "height_picture.h"
#include "map_settings.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>

namespace rf {

std::optional<std::vector<TownEntry>> ReadTownList(std::string_view file, std::string &error)
{
	static constexpr const char *NOT_A_LIST = "This file is not a list of towns.";
	if (file.starts_with("\xEF\xBB\xBF")) file.remove_prefix(3);
	/* A file with very many brackets inside each other would take too much memory. A list has two levels. */
	const auto too_deep = [](int depth, nlohmann::json::parse_event_t, nlohmann::json &) { return depth <= 3; };
	const nlohmann::json data = nlohmann::json::parse(file, too_deep, false);
	if (!data.is_array() || data.empty()) {
		error = NOT_A_LIST;
		return std::nullopt;
	}
	if (data.size() > MapSettings::MOST_LISTED_TOWNS) {
		error = "This list has more than " + std::to_string(MapSettings::MOST_LISTED_TOWNS) + " towns.";
		return std::nullopt;
	}
	std::vector<TownEntry> towns;
	for (const nlohmann::json &item : data) {
		const auto name = item.is_object() ? item.find("name") : item.end();
		if (!item.is_object() || name == item.end() || !name->is_string()) {
			error = NOT_A_LIST;
			return std::nullopt;
		}
		TownEntry &town = towns.emplace_back();
		town.name = name->get<std::string>();
		if (town.name.empty() || town.name.size() > MAX_TOWN_NAME) {
			error = "The name of town " + std::to_string(towns.size()) + " must have 1 to " + std::to_string(MAX_TOWN_NAME) + " characters.";
			return std::nullopt;
		}
		const auto people = item.find("population"), city = item.find("city"), x = item.find("x"), y = item.find("y");
		if (people == item.end() || !people->is_number() || city == item.end() || !city->is_boolean() || x == item.end() || !x->is_number() || y == item.end() || !y->is_number()) {
			error = town.name + " needs a population, city, x and y.";
			return std::nullopt;
		}
		town.people = static_cast<uint32_t>(std::clamp(people->get<double>(), 1.0, 1e7));
		town.city = city->get<bool>();
		town.down = x->get<double>();
		town.right = y->get<double>();
		if (!(town.down > 0 && town.down < 1 && town.right > 0 && town.right < 1)) {
			error = "The place of " + town.name + " must be between 0 and 1.";
			return std::nullopt;
		}
	}
	return towns;
}

void UseTownList(MapSettings &settings, MapSize size, const std::vector<TownEntry> &towns, const HeightPicture *picture, int turns)
{
	const double width = size.width * 1024.0, depth = size.height * 1024.0;
	turns = (turns % 4 + 4) % 4;
	const bool aside = turns % 2 != 0;
	/* Metres of the whole picture on the map. Without one, it has the shape of the map. */
	double wide = aside ? depth : width, high = aside ? width : depth;
	if (picture != nullptr) {
		const double pixel = std::min(width / (aside ? picture->height : picture->width), depth / (aside ? picture->width : picture->height));
		wide = picture->width * pixel;
		high = picture->height * pixel;
	}
	settings.town_list.clear();
	for (const TownEntry &town : towns) {
		/* From the middle of the picture. The turns are the reverse of those in UsePicture(). */
		const double right = (town.right - 0.5) * wide, down = (town.down - 0.5) * high;
		double east = right, south = down;
		if (turns == 1) {
			east = -down;
			south = right;
		} else if (turns == 2) {
			east = -right;
			south = -down;
		} else if (turns == 3) {
			east = down;
			south = -right;
		}
		settings.town_list.push_back({town.name, width * 0.5 + east, depth * 0.5 - south, town.people, town.city});
	}
}

} // namespace rf

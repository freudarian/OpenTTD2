/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file mesh_tools.h Small parts that the models are made of. */

#ifndef RIVERFOLD_APP_MESH_TOOLS_H
#define RIVERFOLD_APP_MESH_TOOLS_H

#include "meshes.h"

namespace rf {

Vec3 Cross(Vec3 a, Vec3 b);
Vec3 Normalise(Vec3 v);
/** Repeatable number from 0 to 1. */
double Hash01(uint32_t a, uint32_t b = 0);

/** Point of a cross-section: distance to the right, height above the rails, and colour. */
struct ProfilePoint {
	double x, y;
	Colour colour;
};
/** Pull a cross-section along a line. Each side of it is flat. */
void Extrude(MeshData &mesh, const Alignment &a, double from, double to, double step, const std::vector<ProfilePoint> &profile);

/** Add a window with a frame that sticks out a little from the wall. */
void AddWindow(BuildingModel &m, Vec3 centre, Vec3 out, double width, double height);
/** Add walls and a pitched roof with the ridge along z. */
void AddGabled(BuildingModel &m, double hx, double hz, double eaves, double ridge, Colour wall, Colour roof);
/** Add an uneven ball of leaves. */
void AddLeaves(MeshData &mesh, Vec3 centre, Vec3 size, Colour colour, uint32_t seed, int detail);
/** Add a part of an industry, or another building that only new maps have. */
void AddIndustryBuilding(BuildingModel &m, const Building &building, uint32_t variant);

/**
 * Add a stone base from the floor down into the ground, like the foundations of OpenTTD. Nothing is added where the ground is even.
 * @param place Where the building stands in the world. Its origin is on the floor.
 * @param frame The same place in the mesh.
 */
void AddFoundation(MeshData &mesh, const Terrain &ground, const Frame &place, const Frame &frame, double hx, double hz, Colour top);
/** Lowest ground beside a track, from its rails. */
double LowestBeside(const Terrain &ground, const Alignment &a, double from, double to, double offset);

inline constexpr Colour DARK_STEEL{0.045f, 0.06f, 0.062f};
inline constexpr Colour STONE{0.36f, 0.33f, 0.28f};
inline constexpr Colour STONE_DARK{0.22f, 0.20f, 0.17f};

} // namespace rf

#endif /* RIVERFOLD_APP_MESH_TOOLS_H */

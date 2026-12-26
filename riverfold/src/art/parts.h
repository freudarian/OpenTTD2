/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file parts.h Parts to build models with: walls with window openings, roofs, chimneys, plants. Uses no engine. */

#ifndef RIVERFOLD_ART_PARTS_H
#define RIVERFOLD_ART_PARTS_H

#include "sim/dice.h"
#include "sim/vec.h"

#include <array>
#include <functional>
#include <initializer_list>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace rf::art {

/** Materials of all models. Each repeats, except Window and Leaves. art/textures.py draws them. */
enum class Material : uint8_t { BrickRed, BrickBuff, Stone, Plaster, Boards, Slate, Clay, Concrete, Paint, Window, Foliage, Leaves, Paving, Bark, Lawn, Glow, End }; // Glow is the glass of lamps, which can light up at night, like Window.
constexpr size_t MATERIALS = static_cast<size_t>(Material::End);
const char *MaterialName(Material material); ///< Start of the names of its texture files.
double TextureSize(Material material);       ///< Metres that one repeat of the texture covers.

/** Colour in sRGB, from 0 to 1. The finished model holds linear light. */
struct Tint {
	double r = 1, g = 1, b = 1;

	constexpr Tint operator*(double f) const { return {r * f, g * f, b * f}; }
};
constexpr Tint PLAIN{};

/** Material with its colour. */
struct Finish {
	Material material = Material::Plaster;
	Tint tint;
};

/**
 * Finished triangles of one material. Axes are those of houses in the game: x to the street, y up and
 * z along the street, in metres, with the origin in the middle of the plot at the height of the floor.
 */
struct Part {
	struct Vertex {
		float pos[3];
		float normal[3];
		float uv[2];
		float colour[3]; ///< Linear light. It multiplies the colour of the texture.
	};
	std::vector<Vertex> vertices;
	std::vector<uint32_t> indices; ///< Clockwise seen from outside, in the left-handed axes of the game.
};

/** Place in a model where the game can add light or smoke later, in the axes of `Part`. */
struct Anchor {
	enum class Kind : uint8_t { Lamp, Smoke } kind;
	Vec3 pos;
};

/** Part of a machine that can move. It rests as drawn at time 0, and the game decides when it runs. */
struct Piece {
	enum class Motion : uint8_t {
		Turn,  ///< Round and round.
		Swing, ///< Back and forth around the axis.
		Slide, ///< Back and forth along the axis.
	} motion;
	Vec3 pivot;        ///< In the axes of `Part`.
	Vec3 axis;         ///< Of length 1, in the axes of `Part`.
	double reach = 0;  ///< Of Swing in radians, and of Slide in metres, to each side.
	double period = 1; ///< Seconds until it is back at the start.
	std::array<Part, MATERIALS> parts; ///< Seen from the pivot.

	Vec3 Turned(Vec3 v, double time) const; ///< Direction, or place seen from the pivot, after this many seconds.
	Vec3 At(Vec3 v, double time) const;     ///< Place in the model of a corner of `parts`.
};

struct Model {
	std::array<Part, MATERIALS> parts;
	std::vector<Anchor> anchors; ///< The same in each detail.
	std::vector<Piece> pieces;

	size_t Triangles() const; ///< With those of the pieces.
	void Freeze(double time); ///< Make the pieces a fixed part of the model, as they are at this time.
	const Part &Of(Material m) const { return this->parts[static_cast<size_t>(m)]; }
};

/** How much of a model to make. */
enum class Detail : uint8_t { Near, Middle, Far };

/** Place or direction in the axes that the builders use: x to the right and y away, seen from the street, and z up. */
struct P3 {
	double x = 0, y = 0, z = 0;

	constexpr P3 operator+(P3 o) const { return {x + o.x, y + o.y, z + o.z}; }
	constexpr P3 operator-(P3 o) const { return {x - o.x, y - o.y, z - o.z}; }
	constexpr P3 operator*(double f) const { return {x * f, y * f, z * f}; }
	constexpr P3 operator-() const { return {-x, -y, -z}; }
};
constexpr double Dot(P3 a, P3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
constexpr P3 Cross(P3 a, P3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline double Length(P3 a) { return std::sqrt(Dot(a, a)); }
inline P3 Unit(P3 a) { const double l = Length(a); return l > 1e-12 ? a * (1 / l) : P3{0, 0, 1}; }
constexpr P3 RIGHT{1, 0, 0}, AWAY{0, 1, 0}, UP{0, 0, 1};

/** What is around a building. */
struct Place {
	std::function<double(double x, double y)> ground; ///< Height of the ground above the floor. Empty for flat ground.
	bool left = false, right = false; ///< A neighbour stands close by, so there are no windows.
	double half_x = 6, half_y = 5;    ///< Half the size of the plot.
	double front = 2;                 ///< Metres from the plot to the pavement.
	bool snow = false;

	double Ground(double x, double y) const { return this->ground ? this->ground(x, y) : 0.0; }
};

/** Colours that belong together: the warm look of a miniature world. */
namespace look {
	constexpr Tint WHITE{.97, .95, .89}, DARK{.20, .23, .27}, STONE{.95, .88, .76}, LEAD{.62, .66, .70}, POT{.85, .45, .30};
	constexpr Tint DOORS[] = {{.16, .42, .50}, {.80, .26, .20}, {.95, .70, .25}, {.28, .46, .30}};
	constexpr Tint PLASTERS[] = {{.99, .90, .74}, {.98, .78, .66}, {.77, .87, .86}, {.97, .95, .89}};
	constexpr Tint PAINTS[] = {{.33, .60, .62}, {.88, .45, .36}, {.96, .77, .42}, {.50, .64, .45}, {.40, .50, .70}, {.97, .95, .89}};
	constexpr Tint TIMBERS[] = {{.50, .35, .25}, {.40, .29, .23}, {.62, .45, .32}};
	constexpr Tint BLOSSOMS[] = {{.98, .45, .50}, {1.0, .78, .32}, {.97, .95, .90}, {.72, .52, .88}, {.95, .33, .25}};
	constexpr double FRAME = .11, BAR = .07, EAVES = .55, ROOF = .24, TRIM = 1.5;
}

/** Window or door in a wall. */
struct Opening {
	double x = 0, z = 0, width = 1, height = 1; ///< Low left corner, from the start of the wall.
	bool door = false;
	Tint frame = look::WHITE, trim = look::WHITE, leaf = look::DOORS[0]; ///< `leaf` is the colour of the door.
	int columns = 2, rows = 2; ///< Panes.
	double arch = 0;           ///< Height of a round head, as a share of the width.
	double deep = .13, light = .38; ///< `light` is the height of the window above a door.
	bool sill = true, head = true, surround = false, dress = true, dark = false;

	double Right() const { return this->x + this->width; }
	double Top() const { return this->z + this->height; }
	double Middle() const { return this->x + this->width / 2; }
};
using Openings = std::vector<Opening>;

/** Collects polygons. All `P3` are in the axes of the builders. */
class Builder {
public:
	Builder(Detail detail, uint64_t seed) : detail(detail), dice(seed * 0x9E3779B97F4A7C15ull | 1) {}

	Detail detail;
	Dice dice; ///< For small things only, so that the shape is the same in each detail.
	double flowers = 0;            ///< Chance of a box with flowers at each window.
	std::optional<Tint> shutters;
	bool snow = false;             ///< Snow lies on everything that points up.
	std::function<P3(P3)> bend;    ///< Moves each corner, for things that follow a track or road.
	Model model;

	/** All that is added until Stop() belongs to a piece that moves. */
	void Start(Piece::Motion motion, P3 pivot, P3 axis, double period, double reach = 0);
	void Stop() { this->moving = false; }
	void Mark(Anchor::Kind kind, P3 at);
	bool Near() const { return this->detail == Detail::Near; }
	bool Far() const { return this->detail == Detail::Far; }
	double Bell(double size);
	template <typename T, size_t N> const T &Any(const T (&list)[N]) { return list[this->dice.Pick(N)]; }

	/** Flat polygon, counterclockwise seen from outside. */
	void Polygon(std::span<const P3> points, Finish f, const Vec2 *uv = nullptr, const P3 *normals = nullptr);
	void Polygon(std::initializer_list<P3> points, Finish f) { this->Polygon(std::span<const P3>(points.begin(), points.size()), f); }
	/** Box between two corners. `skip` holds sides to leave out: f is at the street, and b l r t d. */
	void Block(P3 low, P3 high, Finish f, const char *skip = "");
	/** Box on a wall: x along `u`, y out of the wall. */
	void Box(P3 low, P3 high, Finish f, const char *skip, P3 origin, P3 u);
	void Beam(P3 a, P3 b, double width, double height, Finish f);
	void Cylinder(P3 a, P3 b, double r0, double r1, int sides, Finish f, bool cap = true);
	/** Round shape around a vertical axis. Points hold radius and height, from low to high. */
	void Turned(P3 foot, std::initializer_list<Vec2> outline, int sides, Finish f, double squeeze = 1);
	void Ball(P3 middle, P3 radius, int sides, Finish f);

	/** Wall from `origin` along `u`, from left to right seen from outside. Heights count from z = 0. */
	void Wall(P3 origin, P3 u, double width, double z0, double z1, Finish f, const Openings &openings = {});
	/** Four walls. The openings of each start at its left end, seen from outside. */
	void Body(P3 low, P3 high, Finish f, const Openings &front = {}, const Openings &right = {}, const Openings &back = {}, const Openings &left = {});
	void Pane(P3 a, P3 b, P3 c, P3 d, bool dark = false);
	void Attic(P3 origin, P3 u, double x, double z, double width, double height, Tint frame, bool round); ///< Small window without a hole in the wall.

	void Slab(std::span<const P3> points, double thick, Material roof, Tint edge, Tint tint = {});
	void Ridge(P3 a, P3 b, Finish roof, double radius = .13);
	void Gutter(P3 a, P3 b, P3 out, double pipe = -1);

	struct Gable {
		double x0, x1, y0, y1; ///< Walls below.
		double eaves, pitch;   ///< Pitch in degrees.
		Finish wall, roof;
		Tint verge = look::WHITE;
		bool along_x = true;
		bool start = true, end = true; ///< Which ends have a wall.
		double over = -1;      ///< Width of the eaves, or less than 0 for the usual ones.
	};
	double AddGable(const Gable &g); ///< Returns the height of the ridge, without the tiles.
	double Hip(double x0, double x1, double y0, double y1, double eaves, double pitch, Finish roof, Tint edge = look::WHITE);
	/** Roof of a tower that ends in a point. */
	void Spire(double x, double y, double half, double z0, double z1, Finish roof, int sides = 4);
	void Chimney(double x, double y, double z0, double z1, Material wall, double width = .62, double depth = .95, int pots = 2);
	/** Foot of the walls, down to the lowest ground below. */
	void Foot(const Place &place, double x0, double x1, double y0, double y1, Finish f = {Material::Stone, {}});
	double Steps(const Place &place, double x, double y, double width, double landing = .8); ///< Returns y at the end of the steps.
	void Path(const Place &place, double x0, double x1, double y0, double y1); ///< Pavement that follows the ground.
	void Dormer(P3 origin, P3 u, double width, double height, double deep, Tint tint = look::WHITE);

	void Leaf(P3 at, P3 towards, double half, Tint tint = {.95, 1, .9}, double lean = .35);
	void Flower(P3 at, P3 towards, double radius, Tint colour);
	void Bush(P3 at, double size, bool blossom = true);
	void Tree(P3 foot, double size, bool slim = false);
	void FlowerBox(P3 at, P3 u, double width);
	void Climber(const Place &place, P3 origin, P3 u, double width, double height, const Openings &openings);
	void Awning(P3 origin, P3 u, double x0, double x1, double low, double high, double out, Tint colour);
	void Rail(P3 a, P3 b, double height, Tint colour); ///< Railing between two places.
	void Lamp(P3 at, P3 out);

private:
	bool moving = false;
	P3 pivot;

	void AddOpening(P3 origin, P3 u, const Opening &w, Finish wall);
	void Dress(P3 origin, P3 u, const Opening &w);
};

/** Openings in a row over a width, each in the middle of its bay. */
Openings Row(int count, double width, double z, double w, double h, Opening like = {}, double start = 0);
Openings operator+(Openings a, const Openings &b);

} // namespace rf::art

#endif /* RIVERFOLD_ART_PARTS_H */

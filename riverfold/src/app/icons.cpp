/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */


/** @file icons.cpp Pictures for the buttons, made of simple shapes on a field of 32 by 32. */

#include "icons.h"

#include <algorithm>
#include <cmath>

namespace rf {

namespace {

struct Point { double x, y; };
struct Ink { double r, g, b; };

constexpr Ink OUTLINE{12, 17, 19}, WHITE{240, 238, 230}, GREY{166, 176, 180}, DARK{70, 80, 86}, STEEL{205, 212, 216}, WOOD{132, 88, 54}, BRICK{190, 92, 66}, COPPER{104, 190, 158}, GRASS{116, 176, 72}, SOIL{158, 108, 66}, GOLD{246, 192, 66}, RED{222, 74, 58}, GREEN{92, 200, 96}, BLUE{98, 170, 226}, PAPER{236, 226, 200};

/** Paints shapes with smooth edges. */
class Canvas {
public:
	explicit Canvas(int size) : size(size), scale(size / 32.0), pixels(static_cast<size_t>(size) * size * 4) {}

	void Polygon(const std::vector<Point> &p, Ink ink)
	{
		Point low{99, 99}, high{-99, -99};
		for (const Point &q : p) {
			low = {std::min(low.x, q.x), std::min(low.y, q.y)};
			high = {std::max(high.x, q.x), std::max(high.y, q.y)};
		}
		this->Paint(low, high, ink, [&p](Point q) {
			bool inside = false;
			for (size_t i = 0, j = p.size() - 1; i < p.size(); j = i++) {
				if ((p[i].y > q.y) != (p[j].y > q.y) && q.x < (p[j].x - p[i].x) * (q.y - p[i].y) / (p[j].y - p[i].y) + p[i].x) inside = !inside;
			}
			return inside;
		});
	}

	/** Line with round ends. */
	void Line(const std::vector<Point> &p, double width, Ink ink)
	{
		for (size_t i = 1; i < p.size(); i++) {
			const Point a = p[i - 1], b = p[i];
			const double r = width / 2;
			this->Paint({std::min(a.x, b.x) - r, std::min(a.y, b.y) - r}, {std::max(a.x, b.x) + r, std::max(a.y, b.y) + r}, ink, [a, b, r](Point q) {
				const double dx = b.x - a.x, dy = b.y - a.y, length = dx * dx + dy * dy;
				const double t = length == 0 ? 0 : std::clamp(((q.x - a.x) * dx + (q.y - a.y) * dy) / length, 0.0, 1.0);
				return std::hypot(q.x - a.x - dx * t, q.y - a.y - dy * t) <= r;
			});
		}
	}

	void Circle(Point c, double r, Ink ink)
	{
		this->Paint({c.x - r, c.y - r}, {c.x + r, c.y + r}, ink, [c, r](Point q) { return std::hypot(q.x - c.x, q.y - c.y) <= r; });
	}

	/** Shape with a dark edge, so that it stands out on every button. */
	void Shape(std::vector<Point> p, Ink ink, double edge = 2)
	{
		std::vector<Point> closed = p;
		closed.push_back(p.front());
		this->Line(closed, edge, OUTLINE);
		this->Polygon(p, ink);
	}

	void Box(double x0, double y0, double x1, double y1, Ink ink, double edge = 2) { this->Shape({{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}}, ink, edge); }
	void Fill(double x0, double y0, double x1, double y1, Ink ink) { this->Polygon({{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}}, ink); }

	void Stroke(const std::vector<Point> &p, double width, Ink ink)
	{
		this->Line(p, width + 2, OUTLINE);
		this->Line(p, width, ink);
	}

	/** Arrow head at the end of a line, and the line itself. */
	void Arrow(Point from, Point to, Ink ink, double width = 3.4, double head = 5.2)
	{
		const double length = std::hypot(to.x - from.x, to.y - from.y);
		const Point d{(to.x - from.x) / length, (to.y - from.y) / length};
		const Point neck{to.x - d.x * head, to.y - d.y * head};
		const std::vector<Point> tip{to, {neck.x - d.y * head * 0.85, neck.y + d.x * head * 0.85}, {neck.x + d.y * head * 0.85, neck.y - d.x * head * 0.85}};
		this->Line({from, neck}, width + 2, OUTLINE);
		this->Shape(tip, ink);
		this->Line({from, neck}, width, ink);
	}

	std::vector<uint8_t> Finish() const
	{
		std::vector<uint8_t> out(this->pixels.size());
		for (size_t i = 0; i < out.size(); i += 4) {
			const double a = this->pixels[i + 3];
			for (size_t c = 0; c < 3; c++) out[i + c] = static_cast<uint8_t>(std::lround(a > 0 ? this->pixels[i + c] / a : 0));
			out[i + 3] = static_cast<uint8_t>(std::lround(a * 255));
		}
		return out;
	}

private:
	int size;
	double scale;
	std::vector<double> pixels; ///< Colours are multiplied by alpha.

	template <typename Tinside>
	void Paint(Point low, Point high, Ink ink, Tinside inside)
	{
		constexpr int STEPS = 5;
		const int x0 = std::max(0, static_cast<int>(low.x * this->scale)), x1 = std::min(this->size - 1, static_cast<int>(high.x * this->scale));
		const int y0 = std::max(0, static_cast<int>(low.y * this->scale)), y1 = std::min(this->size - 1, static_cast<int>(high.y * this->scale));
		for (int y = y0; y <= y1; y++) {
			for (int x = x0; x <= x1; x++) {
				int hits = 0;
				for (int s = 0; s < STEPS * STEPS; s++) hits += inside(Point{(x + (s % STEPS + 0.5) / STEPS) / this->scale, (y + (s / STEPS + 0.5) / STEPS) / this->scale});
				if (hits == 0) continue;
				const double a = static_cast<double>(hits) / (STEPS * STEPS);
				double *p = &this->pixels[(static_cast<size_t>(y) * this->size + x) * 4];
				const double colour[] = {ink.r * a, ink.g * a, ink.b * a, a};
				for (int c = 0; c < 4; c++) p[c] = p[c] * (1 - a) + colour[c];
			}
		}
	}
};

/** Track that winds into the distance. */
void DrawTrack(Canvas &c)
{
	auto at = [](double t, double side) {
		const double width = 8.5 - 5.6 * t;
		return Point{12 + 11 * t + 5 * std::sin(t * 5.2) + side * width, 30 - 27 * t};
	};
	for (double t : {0.04, 0.19, 0.34, 0.48, 0.61, 0.73, 0.84, 0.94}) c.Stroke({at(t, -1.25), at(t, 1.25)}, 3.0 - 1.7 * t, WOOD);
	for (double side : {-0.75, 0.75}) {
		std::vector<Point> rail;
		for (int i = 0; i <= 16; i++) rail.push_back(at(i / 16.0, side));
		c.Line(rail, 3.4, OUTLINE);
		c.Line(rail, 1.9, STEEL);
	}
}

void DrawDepot(Canvas &c)
{
	c.Box(5, 13, 27, 28, BRICK);
	c.Shape({{2.5, 14}, {16, 4}, {29.5, 14}}, COPPER);
	c.Box(10.5, 17, 21.5, 28, {38, 46, 52}, 1.4);
	c.Line({{13.5, 28}, {14.8, 21}}, 1.3, STEEL);
	c.Line({{18.5, 28}, {17.2, 21}}, 1.3, STEEL);
}

/** Ground with a chosen surface. */
void DrawGround(Canvas &c, std::vector<Point> top)
{
	std::vector<Point> soil = top;
	soil.push_back({30, 29});
	soil.push_back({2, 29});
	c.Shape(soil, SOIL);
	for (Point &p : top) p.y += 1;
	c.Line(top, 3.6, GRASS);
}

void DrawTrain(Canvas &c)
{
	c.Box(3, 9, 13, 23, GREEN);
	c.Box(13, 13, 28, 23, GREEN);
	c.Fill(5.5, 11.5, 10.5, 16.5, {190, 226, 238});
	c.Fill(3, 19, 28, 20.6, GOLD);
	c.Box(22, 8, 25, 13, DARK);
	for (double x : {8.0, 16.5, 24.0}) {
		c.Circle({x, 24.5}, 4, OUTLINE);
		c.Circle({x, 24.5}, 2.8, GREY);
		c.Circle({x, 24.5}, 1, DARK);
	}
}

void DrawTurn(Canvas &c, bool left)
{
	auto x = [left](double v) { return left ? v : 32 - v; };
	std::vector<Point> arc;
	for (int i = 0; i <= 18; i++) {
		const double a = -2.0 + i * 3.45 / 18;
		arc.push_back({x(17 + 8.5 * std::cos(a)), 18.5 + 8.5 * std::sin(a)});
	}
	c.Stroke(arc, 3.4, GOLD);
	c.Shape({{x(3.5), 11.5}, {x(14.5), 4.5}, {x(15.5), 17}}, GOLD);
	c.Line({arc[0], arc[2]}, 3.4, GOLD);
}

void DrawFlag(Canvas &c, Ink ink)
{
	c.Stroke({{8, 29}, {8, 4}}, 2.2, STEEL);
	c.Shape({{9.5, 5}, {17, 7}, {27, 4.5}, {24, 11}, {27, 18}, {17, 20}, {9.5, 17.5}}, ink);
}

void DrawCoin(Canvas &c, Point p, double r)
{
	c.Circle(p, r + 1.2, OUTLINE);
	c.Circle(p, r, GOLD);
	c.Circle(p, r - 1.6, {214, 150, 38});
	const double s = r / 9;
	/* A pound sign. */
	std::vector<Point> hook;
	for (int i = 0; i <= 10; i++) {
		const double a = -0.35 - i * 2.8 / 10;
		hook.push_back({p.x + (0.8 + 2.9 * std::cos(a)) * s, p.y + (-2.2 + 2.9 * std::sin(a)) * s});
	}
	hook.push_back({p.x - 1.7 * s, p.y + 4.6 * s});
	c.Line(hook, 1.9 * s, WHITE);
	c.Line({{p.x - 3.4 * s, p.y + 4.8 * s}, {p.x + 3.8 * s, p.y + 4.8 * s}}, 1.9 * s, WHITE);
	c.Line({{p.x - 3.4 * s, p.y + 0.6 * s}, {p.x + 1.8 * s, p.y + 0.6 * s}}, 1.7 * s, WHITE);
}

} // namespace

std::vector<uint8_t> DrawIcon(Icon icon, int size)
{
	Canvas c(size);
	switch (icon) {
		case Icon::Select:
			c.Shape({{8, 3.5}, {25.5, 18}, {17.8, 19}, {22, 27}, {17.8, 29}, {13.8, 20.8}, {8, 26}}, WHITE);
			break;
		case Icon::Track:
			DrawTrack(c);
			break;
		case Icon::Station:
			c.Box(3, 23, 29, 28, GREY);
			c.Fill(3, 23, 29, 24.4, WHITE);
			c.Box(18, 13, 26, 23, BRICK);
			c.Fill(20.3, 16.5, 23.7, 23, {38, 46, 52});
			c.Stroke({{7.5, 12}, {7.5, 22.4}}, 1.4, STEEL);
			c.Stroke({{13.5, 12}, {13.5, 22.4}}, 1.4, STEEL);
			c.Shape({{2, 12.5}, {5.5, 6}, {26.5, 6}, {30, 12.5}}, COPPER);
			break;
		case Icon::Signal:
			c.Stroke({{16, 29}, {16, 16}}, 2.4, STEEL);
			c.Box(11, 27, 21, 30, GREY, 1.4);
			c.Shape({{11, 3}, {21, 3}, {23, 6}, {23, 17}, {21, 20}, {11, 20}, {9, 17}, {9, 6}}, DARK);
			c.Circle({16, 7.8}, 3.2, {120, 40, 34});
			c.Circle({16, 15.2}, 3.6, GREEN);
			break;
		case Icon::BusStop:
			c.Stroke({{27, 29}, {27, 5}}, 2, STEEL);
			c.Box(21.5, 3, 31, 11, GOLD, 1.5);
			c.Box(2, 11, 20, 25, BRICK, 2);
			for (double x : {4.0, 9.3, 14.6}) c.Fill(x, 13.5, x + 3.8, 18, {190, 226, 238});
			c.Fill(2.5, 20, 19.5, 21.4, WHITE);
			for (double x : {6.0, 15.5}) {
				c.Circle({x, 25.5}, 3.4, DARK);
				c.Circle({x, 25.5}, 1.4, GREY);
			}
			break;
		case Icon::TruckStop:
			c.Box(1.5, 8, 18, 22.5, COPPER, 1);
			c.Shape({{19, 12.5}, {25.5, 12.5}, {30, 17.5}, {30, 23.5}, {19, 23.5}}, GREEN);
			c.Fill(21, 14, 24.8, 18, {190, 226, 238});
			for (double x : {6.5, 13.0, 25.0}) {
				c.Circle({x, 25}, 3.5, DARK);
				c.Circle({x, 25}, 1.4, GREY);
			}
			break;
		case Icon::RoadDepot:
			c.Shape({{2, 13}, {16, 4}, {30, 13}, {30, 28}, {2, 28}}, BRICK);
			c.Box(7, 14, 25, 28, DARK);
			c.Box(10, 17, 22, 26, GOLD, 2);
			c.Fill(11.5, 18.5, 20.5, 22, {190, 226, 238});
			for (double x : {12.0, 20.0}) c.Circle({x, 26.4}, 2, GREY);
			break;
		case Icon::Settings:
			for (int k = 0; k < 8; k++) c.Stroke({{16, 16}, {16 + 11.5 * std::cos(k * 0.7854), 16 + 11.5 * std::sin(k * 0.7854)}}, 4.6, STEEL);
			c.Circle({16, 16}, 9.4, OUTLINE);
			c.Circle({16, 16}, 8.6, STEEL);
			c.Circle({16, 16}, 4.4, OUTLINE);
			c.Circle({16, 16}, 3.4, DARK);
			break;
		case Icon::Vehicles:
			c.Box(3, 5, 22, 13, GREEN);
			c.Fill(5, 6.5, 9, 9.5, {190, 226, 238});
			c.Fill(3, 10.4, 22, 11.6, GOLD);
			c.Box(10, 17, 29, 25, BRICK);
			for (double x : {12.0, 17.0, 22.0}) c.Fill(x, 18.6, x + 3.6, 21.8, {190, 226, 238});
			for (Point p : {Point{8, 14}, Point{17, 14}, Point{15, 26}, Point{24, 26}}) {
				c.Circle(p, 2.9, OUTLINE);
				c.Circle(p, 1.7, GREY);
			}
			break;
		case Icon::Land:
			DrawGround(c, {{2, 22}, {9, 19}, {17, 21}, {23, 18}, {30, 20}});
			c.Stroke({{8, 19}, {8, 14}}, 1.6, WOOD);
			c.Circle({8, 10}, 6, OUTLINE);
			c.Circle({8, 10}, 5, GRASS);
			c.Box(18, 11, 28, 20, PAPER, 1.6);
			c.Shape({{16.5, 11.5}, {23, 5}, {29.5, 11.5}}, RED, 1.6);
			c.Fill(21.6, 14.5, 24.4, 20, DARK);
			break;
		case Icon::Trees:
			for (Point p : {Point{22, 13}, Point{10, 15}}) {
				c.Stroke({{p.x, 28}, {p.x, p.y}}, 2.4, WOOD);
				c.Circle(p, p.x > 16 ? 8 : 7, OUTLINE);
				c.Circle(p, p.x > 16 ? 7 : 6, p.x > 16 ? Ink{84, 146, 56} : GRASS);
				c.Circle({p.x - 2, p.y - 2}, 2.2, {150, 204, 98});
			}
			break;
		case Icon::BuyLand:
			c.Shape({{3, 20}, {16, 13}, {29, 20}, {16, 28}}, GRASS);
			for (Point p : {Point{3, 20}, Point{16, 13}, Point{29, 20}, Point{16, 28}}) c.Stroke({p, {p.x, p.y - 6}}, 1.6, PAPER);
			DrawCoin(c, {22, 9}, 6.5);
			break;
		case Icon::Sign:
			c.Stroke({{16, 29}, {16, 6}}, 2.8, WOOD);
			c.Shape({{5, 5}, {24, 5}, {29, 10.5}, {24, 16}, {5, 16}}, PAPER);
			c.Line({{8.5, 8.8}, {21.5, 8.8}}, 1.5, DARK);
			c.Line({{8.5, 12.4}, {18, 12.4}}, 1.5, DARK);
			break;
		case Icon::Headquarters:
			c.Box(8, 6, 24, 29, STEEL);
			for (double y : {9.0, 13.0, 17.0, 21.0}) for (double x : {10.6, 14.9, 19.2}) c.Fill(x, y, x + 2.6, y + 2.4, BLUE);
			c.Fill(13.6, 25, 18.4, 29, OUTLINE);
			c.Stroke({{16, 6}, {16, 1.5}}, 1.2, STEEL);
			c.Shape({{16.6, 1.6}, {23, 3}, {16.6, 5}}, RED, 1);
			break;
		case Icon::Industry:
			c.Box(21, 4, 26, 18, BRICK);
			c.Circle({20, 4}, 2.6, GREY);
			c.Circle({15.5, 3.4}, 2, GREY);
			c.Shape({{3, 28}, {3, 14}, {10, 18.5}, {10, 14}, {17, 18.5}, {17, 14}, {29, 18.5}, {29, 28}}, GREY);
			for (double x : {6.0, 13.0, 20.0}) c.Fill(x, 21.5, x + 4, 25, GOLD);
			break;
		case Icon::Players:
			for (Point p : {Point{22, 10}, Point{10.5, 12}}) {
				const Ink shirt = p.x > 16 ? BLUE : RED;
				c.Shape({{p.x - 7.5, 28}, {p.x - 6, 19}, {p.x, 16.4}, {p.x + 6, 19}, {p.x + 7.5, 28}}, shirt);
				c.Circle(p, 5, OUTLINE);
				c.Circle(p, 4, {236, 190, 150});
			}
			break;
		case Icon::House:
			c.Box(6, 15, 26, 28, PAPER);
			c.Box(21, 5, 24.6, 13, BRICK, 1.4);
			c.Shape({{3, 16}, {16, 5}, {29, 16}}, RED);
			c.Fill(9, 18.5, 13.6, 23, BLUE);
			c.Fill(17.6, 19, 22.4, 28, WOOD);
			break;
		case Icon::Turn:
			DrawTurn(c, true);
			break;
		case Icon::Copy:
			c.Box(3, 4, 20, 22, GREY, 1.5);
			c.Box(11, 11, 29, 29, WHITE, 1.5);
			for (double y : {16.0, 20.0, 24.0}) c.Fill(14, y - 0.8, 26, y + 0.8, STEEL);
			break;
		case Icon::Orders:
			for (double y : {7.0, 16.0, 25.0}) {
				c.Circle({6, y}, 2.6, GOLD);
				c.Stroke({{12, y}, {28, y}}, 2.4, WHITE);
			}
			break;
		case Icon::Depot:
			DrawDepot(c);
			break;
		case Icon::Raise:
			DrawGround(c, {{2, 25}, {7, 24.5}, {12, 20}, {16, 18}, {20, 20}, {25, 24.5}, {30, 25}});
			c.Arrow({16, 15.5}, {16, 2.5}, GOLD);
			break;
		case Icon::Lower:
			DrawGround(c, {{2, 16.5}, {8, 17}, {12, 22}, {16, 24}, {20, 22}, {24, 17}, {30, 16.5}});
			c.Arrow({16, 3}, {16, 19.5}, GOLD);
			break;
		case Icon::Smooth:
			DrawGround(c, {{2, 22}, {6, 19}, {11, 17.5}, {16, 19}, {21, 21.5}, {26, 21.5}, {30, 19.5}});
			c.Stroke({{3, 12.5}, {7.5, 5}, {12, 11}, {17, 4.5}, {21, 12.5}, {25, 7}, {29, 12}}, 1.8, GREY);
			break;
		case Icon::Flatten:
			DrawGround(c, {{2, 20}, {30, 20}});
			c.Arrow({16, 11}, {3, 11}, GOLD, 3.2, 5);
			c.Arrow({16, 11}, {29, 11}, GOLD, 3.2, 5);
			c.Line({{12, 11}, {20, 11}}, 3.2, GOLD);
			break;
		case Icon::Slope:
			DrawGround(c, {{2, 26}, {30, 14}});
			c.Arrow({5, 17.5}, {23, 6.5}, GOLD);
			break;
		case Icon::Demolish:
			for (double x : {6.0, 13.0, 20.0}) {
				c.Box(x, 13, x + 6, 29, RED);
				c.Fill(x + 1, 13, x + 2.4, 29, {244, 134, 112});
			}
			c.Box(5, 18.5, 27, 22.5, DARK, 1.4);
			c.Stroke({{16, 13}, {17, 9}, {21, 7.5}, {24, 6}}, 1.4, PAPER);
			for (int i = 0; i < 8; i++) c.Line({{25, 5.5}, {25 + 4.4 * std::cos(i * 0.785), 5.5 + 4.4 * std::sin(i * 0.785)}}, 1.3, GOLD);
			c.Circle({25, 5.5}, 1.9, WHITE);
			break;
		case Icon::Road:
			c.Shape({{2, 30}, {11, 3}, {21, 3}, {30, 30}}, DARK);
			c.Polygon({{2.6, 29.4}, {5.6, 20.4}, {6.8, 20.4}, {4.4, 29.4}}, GREY);
			c.Polygon({{29.4, 29.4}, {26.4, 20.4}, {25.2, 20.4}, {27.6, 29.4}}, GREY);
			c.Polygon({{14.6, 29}, {17.4, 29}, {17, 22.5}, {15, 22.5}}, WHITE);
			c.Polygon({{15.1, 19}, {16.9, 19}, {16.7, 14}, {15.3, 14}}, WHITE);
			c.Polygon({{15.4, 11}, {16.6, 11}, {16.5, 7}, {15.5, 7}}, WHITE);
			break;
		case Icon::Towns:
			c.Box(3, 12, 13, 28, GREY);
			c.Box(19, 6, 29, 28, STEEL);
			for (double y : {9.0, 13.5, 18.0}) for (double x : {21.0, 25.0}) c.Fill(x, y, x + 2.2, y + 2.6, BLUE);
			c.Box(9, 18, 22, 28, BRICK);
			c.Shape({{7, 19}, {15.5, 11}, {24, 19}}, RED);
			c.Fill(13.8, 22, 17.2, 28, OUTLINE);
			break;
		case Icon::Undo:
			DrawTurn(c, true);
			break;
		case Icon::Redo:
			DrawTurn(c, false);
			break;
		case Icon::TestTrain:
			DrawTrain(c);
			break;
		case Icon::Pause:
			c.Box(7.5, 5, 13.5, 27, WHITE);
			c.Box(18.5, 5, 24.5, 27, WHITE);
			break;
		case Icon::Play:
			c.Shape({{8.5, 4.5}, {27, 16}, {8.5, 27.5}}, GREEN);
			break;
		case Icon::Save:
			c.Shape({{4, 4}, {24, 4}, {28, 8}, {28, 28}, {4, 28}}, BLUE);
			c.Fill(9, 4, 21, 12, STEEL);
			c.Fill(16.5, 5.5, 19, 10.5, DARK);
			c.Fill(8, 17, 24, 28, WHITE);
			c.Line({{11, 20.5}, {21, 20.5}}, 1.4, GREY);
			c.Line({{11, 24}, {21, 24}}, 1.4, GREY);
			break;
		case Icon::Load:
			c.Shape({{3, 8}, {12, 8}, {14.5, 11}, {27, 11}, {27, 27}, {3, 27}}, {206, 150, 48});
			c.Shape({{7.5, 16}, {31, 16}, {27, 27}, {3, 27}}, GOLD);
			c.Arrow({19, 1.5}, {19, 14.5}, WHITE, 3, 5);
			break;
		case Icon::Ledger:
			DrawCoin(c, {16, 16}, 12);
			break;
		case Icon::News:
			c.Box(4, 5, 28, 27, PAPER);
			c.Fill(7, 8, 25, 11.6, DARK);
			c.Fill(7, 14.5, 15, 22, BLUE);
			c.Polygon({{7, 22}, {10, 17.5}, {12.4, 20}, {13.6, 19}, {15, 22}}, GRASS);
			for (double y : {15.3, 18.3, 21.3}) c.Line({{18, y}, {24.4, y}}, 1.4, DARK);
			c.Line({{7.6, 24.6}, {24.4, 24.6}}, 1.4, DARK);
			break;
		case Icon::NewGame:
			c.Shape({{2.5, 8}, {11, 5}, {21, 8}, {29.5, 5}, {29.5, 24}, {21, 27}, {11, 24}, {2.5, 27}}, GRASS);
			c.Polygon({{11, 5}, {21, 8}, {21, 27}, {11, 24}}, {94, 152, 58});
			c.Line({{3.6, 21}, {9, 18}, {14, 19}, {19, 13}, {25, 13.5}, {28.4, 10}}, 3, BLUE);
			c.Circle({24.5, 23.5}, 7.4, OUTLINE);
			c.Circle({24.5, 23.5}, 6.2, GOLD);
			c.Line({{24.5, 20}, {24.5, 27}}, 2, OUTLINE);
			c.Line({{21, 23.5}, {28, 23.5}}, 2, OUTLINE);
			break;
		case Icon::Help: {
			c.Circle({16, 16}, 13.2, OUTLINE);
			c.Circle({16, 16}, 12, BLUE);
			std::vector<Point> hook;
			for (int i = 0; i <= 12; i++) {
				const double a = -3.0 + i * 3.9 / 12;
				hook.push_back({16 + 4.2 * std::cos(a), 12.6 + 4.2 * std::sin(a)});
			}
			hook.push_back({16, 19});
			c.Line(hook, 2.8, WHITE);
			c.Circle({16, 23.4}, 1.8, WHITE);
			break;
		}
		case Icon::Go:
			DrawFlag(c, GREEN);
			break;
		case Icon::Stop:
			DrawFlag(c, RED);
			break;
		case Icon::Follow:
			c.Box(3, 10, 21, 25, DARK);
			c.Shape({{21, 15}, {29, 10.5}, {29, 24.5}, {21, 20}}, GREY);
			c.Circle({12, 17.5}, 5.4, OUTLINE);
			c.Circle({12, 17.5}, 4.2, BLUE);
			c.Circle({10.6, 16}, 1.3, WHITE);
			c.Box(6, 6, 12, 10, DARK);
			break;
		case Icon::Skip:
			c.Shape({{3.5, 7}, {13.5, 16}, {3.5, 25}}, WHITE);
			c.Shape({{13.5, 7}, {23.5, 16}, {13.5, 25}}, WHITE);
			c.Box(24.5, 7, 28, 25, WHITE);
			break;
		case Icon::ToDepot:
			DrawDepot(c);
			c.Arrow({16, 31}, {16, 15.5}, GOLD, 3.2, 5.6);
			break;
		case Icon::Sell:
			c.Shape({{3, 12}, {12, 3}, {29, 20}, {20, 29}}, PAPER);
			c.Circle({9.4, 9.4}, 2, OUTLINE);
			DrawCoin(c, {19, 19}, 7);
			break;
		case Icon::Remove:
		case Icon::Clear:
			c.Line({{8, 8}, {24, 24}}, 6.4, OUTLINE);
			c.Line({{24, 8}, {8, 24}}, 6.4, OUTLINE);
			c.Line({{8, 8}, {24, 24}}, 4.2, RED);
			c.Line({{24, 8}, {8, 24}}, 4.2, RED);
			break;
		case Icon::Compare:
			c.Stroke({{4, 16}, {8, 16}, {12, 9}, {22, 9}, {26, 16}, {28, 16}}, 3, GOLD);
			c.Stroke({{4, 16}, {8, 16}, {12, 23}, {22, 23}, {26, 16}, {28, 16}}, 3, BLUE);
			for (double x : {4.5, 27.5}) {
				c.Circle({x, 16}, 3.6, OUTLINE);
				c.Circle({x, 16}, 2.5, WHITE);
			}
			break;
		case Icon::Build:
			c.Line({{6, 17}, {13, 24}, {26, 8}}, 6.8, OUTLINE);
			c.Line({{6, 17}, {13, 24}, {26, 8}}, 4.6, GREEN);
			break;
		case Icon::Auto:
			c.Stroke({{5, 27}, {19, 13}}, 3.2, DARK);
			c.Line({{17, 15}, {20, 12}}, 3.2, WHITE);
			for (const Point p : {Point{24, 8}, Point{11, 8}, Point{26, 20}}) {
				const double r = p.x == 24 ? 5.5 : 3.4;
				c.Shape({{p.x, p.y - r}, {p.x + r * 0.27, p.y - r * 0.27}, {p.x + r, p.y}, {p.x + r * 0.27, p.y + r * 0.27}, {p.x, p.y + r}, {p.x - r * 0.27, p.y + r * 0.27}, {p.x - r, p.y}, {p.x - r * 0.27, p.y - r * 0.27}}, GOLD, 1.6);
			}
			break;
		case Icon::Embankment:
			c.Shape({{2, 27}, {10, 14}, {22, 14}, {30, 27}}, SOIL);
			c.Line({{3.4, 25.6}, {10.4, 14.6}}, 2, GRASS);
			c.Line({{28.6, 25.6}, {21.6, 14.6}}, 2, GRASS);
			c.Box(8, 11, 24, 14, WOOD, 1.6);
			c.Box(11, 7, 13, 11, STEEL, 1.4);
			c.Box(19, 7, 21, 11, STEEL, 1.4);
			break;
		case Icon::Viaduct:
			c.Box(2, 9, 30, 14, GREY);
			c.Line({{2.5, 8.4}, {29.5, 8.4}}, 1.6, STEEL);
			for (double x : {4.0, 13.7, 23.4}) c.Box(x, 14, x + 4.6, 28, GREY);
			c.Fill(3, 12, 29, 14.4, GREY);
			for (double x : {11.15, 20.85}) c.Line({{x - 2.2, 16.6}, {x, 15.4}, {x + 2.2, 16.6}}, 1.8, OUTLINE);
			break;
		case Icon::Tunnel:
			c.Shape({{2, 28}, {5, 16}, {11, 7}, {19, 5}, {26, 13}, {30, 28}}, GRASS);
			c.Circle({16, 19}, 8, OUTLINE);
			c.Circle({16, 19}, 7, GREY);
			c.Fill(9, 19, 23, 28, GREY);
			c.Circle({16, 19.5}, 4.8, {24, 30, 34});
			c.Fill(11.2, 19.5, 20.8, 28, {24, 30, 34});
			c.Line({{13, 28}, {14.6, 21}}, 1.3, STEEL);
			c.Line({{19, 28}, {17.4, 21}}, 1.3, STEEL);
			break;
		default:
			break;
	}
	return c.Finish();
}

} // namespace rf

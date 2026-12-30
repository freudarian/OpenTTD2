// Riverfold: fences beside a track through fields, and loose rocks.
#include "rvart/fence.h"
#include "rvart/shape.h"
#include <algorithm>

namespace rv::art {

namespace {

constexpr V3 PLAIN{1, 1, 1};
constexpr uint32_t CANDIES[] = {0xF28FB0, 0x7FCBE0, 0xF6D35A, 0x9ADB8C, 0xF5A562, 0xB79BE0};
constexpr double PART = 4; ///< Length of the wires and rails as pieces.

void Add(std::vector<Placement> &out, int piece, const Frame &f, V3 tint = PLAIN, V3 stretch = PLAIN, double scale = 1)
{
	Placement p; p.piece = piece; p.frame = f; p.tint = tint; p.stretch = stretch; p.scale = scale;
	out.push_back(p);
}
V3 Grey(Random &r, double least, double most) { const double k = r.In(least, most); return {k, k * r.In(.98, 1.02), k * r.In(.95, 1.03)}; }

} // namespace

std::vector<Placement> BuildTrackFence(const std::vector<V3> &line, uint64_t seed, Clime clime)
{
	std::vector<Placement> out;
	if (line.size() < 2) return out;
	Random r(seed * 31 + 9);
	const bool toy = clime == Clime::Toy, rails = toy || clime == Clime::Cold;
	const V3 paint = toy ? Rgb(CANDIES[r.Below(6)]) * 2.4 : PLAIN;
	for (size_t i = 0; i < line.size(); i++) {
		const V3 on = line[std::min(i + 1, line.size() - 1)] - line[i > 0 ? i - 1 : 0];
		Frame f; f.o = line[i]; f.y = Norm(V3{on.x, on.y, 0}); f.x = {f.y.y, -f.y.x, 0};
		/* No post stands quite straight. */
		const bool end = i == 0 || i + 1 == line.size();
		Add(out, end ? piece::FIELD_END : piece::FIELD_POST, f.Rolled(r.Around(.035)).Tipped(r.Around(.04)).Turned(r.Around(.12)), toy ? paint : Grey(r, .82, 1.12), {1, 1, r.In(.96, 1.05)});
		if (i + 1 == line.size()) break;
		const V3 a = line[i], b = line[i + 1], d = b - a;
		const double long_ = Len(d);
		if (long_ < .3) continue;
		Frame g; g.o = (a + b) * .5; g.y = d * (1 / long_); g.x = Norm(V3{g.y.y, -g.y.x, 0}); g.z = Cross(g.x, g.y);
		Add(out, rails ? piece::FIELD_RAILS : piece::FIELD_WIRES, g, toy ? paint : rails ? Grey(r, .85, 1.1) : PLAIN, {1, long_ / PART, 1});
	}
	return out;
}

void PutRock(const RockArt &rock, std::vector<Placement> &out)
{
	Random r(rock.seed * 13 + 5);
	const auto ground = [&](double x, double y) { return rock.ground ? rock.ground(x, y) : rock.at.z; };
	const double q = std::max(.5, rock.size / 2), px = rock.at.x, py = rock.at.y;
	const V3 up = Norm(V3{ground(px - q, py) - ground(px + q, py), ground(px, py - q) - ground(px, py + q), 2 * q});
	const bool toy = rock.clime == Clime::Toy, sand = rock.clime == Clime::Hot && rock.dry;
	const V3 tint = toy ? Mix(Rgb(CANDIES[r.Below(6)]), {1, 1, 1}, .15) * 2.2 : sand ? V3{1.22, .92, .66} * r.In(.85, 1.05) : Grey(r, .78, 1.12);
	/* y along `turn`. A ledge comes out of the slope, so its x looks down. */
	Frame f; f.o = {px, py, ground(px, py)}; f.y = {std::cos(rock.turn), std::sin(rock.turn), 0}; f.x = {f.y.y, -f.y.x, 0};
	if (rock.kind == RockArt::Kind::Ledge) { if (Dot(f.x, up) < 0) { f.x = -f.x; f.y = -f.y; } }
	else {
		/* It leans with half of the slope: it lies there, and does not grow there. */
		const V3 z = Norm(up + V3{0, 0, 1});
		f.z = z; f.x = Norm(Cross(f.y, z)); f.y = Cross(z, f.x);
	}
	const double wide = rock.kind == RockArt::Kind::Boulder ? 2.4 : rock.kind == RockArt::Kind::Group ? 2.2 : 3.6, scale = rock.size / wide;
	f.o.z -= (rock.kind == RockArt::Kind::Ledge ? .02 : .10) * rock.size;
	Add(out, rock.kind == RockArt::Kind::Boulder ? piece::BOULDER : rock.kind == RockArt::Kind::Group ? piece::ROCKS : piece::LEDGE, f, tint, rock.kind == RockArt::Kind::Ledge ? PLAIN : V3{r.In(.85, 1.2), r.In(.85, 1.15), r.In(.75, 1.1)}, scale);
	/* Smaller ones that came off, mostly below it. */
	const int bits = rock.size > 1.3 ? 1 + r.Below(3) : r.Below(2);
	for (int i = 0; i < bits; i++) {
		const double a = r.In(0, 2 * Pi), far = q * r.In(1.0, 1.7) + .2;
		const V3 at{px + far * std::cos(a) + up.x * q, py + far * std::sin(a) + up.y * q, 0};
		Frame g; g.o = {at.x, at.y, ground(at.x, at.y) - .03};
		Add(out, r.Chance(.5) ? piece::BOULDER : piece::PEBBLES, g.Turned(r.In(0, 2 * Pi)), tint, PLAIN, 1);
		Placement &p = out.back();
		p.scale = p.piece == piece::BOULDER ? r.In(.10, .22) * std::min(2.0, rock.size) : r.In(.5, .9);
		if (p.piece == piece::BOULDER) p.frame.o.z -= .06 * p.scale;
	}
	/* Nobody mows there. */
	if (!toy && !sand) for (int i = 0, n = r.Below(4); i < n; i++) {
		const double a = r.In(0, 2 * Pi), far = q * r.In(.85, 1.15) + .1;
		Frame g; g.o = {px + far * std::cos(a), py + far * std::sin(a), 0}; g.o.z = ground(g.o.x, g.o.y) - .02;
		Add(out, r.Chance(.25) ? piece::FERN : piece::GRASS, g.Turned(r.In(0, 2 * Pi)), PLAIN, PLAIN, r.In(.6, 1.1));
	}
}

std::vector<Placement> SampleFences(Shape &body)
{
	std::vector<Placement> out;
	const auto ground = [](double x, double y) { return .9 * std::sin(x * .11) + .5 * std::sin(y * .13) + .05 * y; };
	Paint grass; grass.rgb = Rgb(0x86AE55); grass.rough = .95;
	for (int j = -14; j < 14; j++) for (int i = -12; i < 12; i++) { auto at = [&](int a, int b) { return V3{a * 2.0, b * 2.0, ground(a * 2.0, b * 2.0)}; }; body.Quad(at(i, j), at(i + 1, j), at(i + 1, j + 1), at(i, j + 1), grass); }
	for (int c = 0; c < 4; c++) {
		std::vector<V3> line;
		for (int i = 0; i <= 12; i++) { const double y = -24 + i * 4.0, x = -16 + c * 9 + 1.5 * std::sin(y * .08); line.push_back({x, y, ground(x, y)}); }
		const std::vector<Placement> all = BuildTrackFence(line, 5 + c, static_cast<Clime>(c));
		out.insert(out.end(), all.begin(), all.end());
		for (int k = 0; k < 6; k++) {
			RockArt a; a.kind = static_cast<RockArt::Kind>(k % 3); a.size = .7 + k * .5; a.turn = k; a.seed = c * 10 + k; a.clime = static_cast<Clime>(c); a.ground = ground;
			a.at = {-11.5 + c * 9 + (k % 2) * 1.5, -20.0 + k * 7, 0};
			PutRock(a, out);
		}
	}
	return out;
}

} // namespace rv::art

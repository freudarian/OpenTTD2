// Riverfold: fences beside a track through fields, and loose rocks.
#include "rvart/fence.h"
#include "rvart/shape.h"
#include "rvart/shore.h"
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
		/* On a slope they stay between their posts, which stand upright. */
		const double flat = std::max(.3, std::hypot(g.y.x, g.y.y));
		g.o = g.o + g.y * (.72 * g.y.z);
		Add(out, rails ? piece::FIELD_RAILS : piece::FIELD_WIRES, g, toy ? paint : rails ? Grey(r, .85, 1.1) : PLAIN, {1, long_ / PART, flat});
	}
	return out;
}

namespace {

/** Trees for a row beside a road: all of one kind, as somebody planted them together. */
int RowTree(Clime clime, bool dry, bool city, int pick)
{
	switch (clime) {
		case Clime::Cold: return pick % 3 ? piece::BIRCH : piece::SPRUCE;
		case Clime::Hot: return dry ? (pick % 2 ? piece::ACACIA : piece::PALM) : piece::PALM;
		case Clime::Toy: return pick % 2 ? piece::LOLLY : piece::CONE;
		default: { constexpr int out[] = {piece::POPLAR, piece::OAK, piece::BIRCH, piece::APPLE}, in[] = {piece::OAK, piece::BEECH, piece::OAK, piece::BEECH}; return (city ? in : out)[pick % 4]; }
	}
}

} // namespace

/** A long part from one place to the next, leaning with the land. */
static void Run(std::vector<Placement> &out, int piece, V3 a, V3 b, V3 tint = PLAIN, V3 size = PLAIN)
{
	const V3 way = b - a;
	const double long_ = Len(way);
	if (long_ < .5) return;
	Frame f; f.o = (a + b) * .5; f.y = way * (1 / long_); f.x = Norm(V3{f.y.y, -f.y.x, 0});
	f.z = Cross(f.x, f.y);
	f.o.z -= .03;
	Add(out, piece, f, tint, {size.x, long_ / PART * size.y, size.z}, 1);
}

uint64_t PaintedField(double x, double y)
{
	/* The sum of M_Land in RvMakeAssets, "Fields: turned blocks of land": change both together. */
	const double bx = std::floor((x + (LandNoise(x / 430 + 81, y / 430 + 81) - .5) * 420) / 1500), by = std::floor((y + (LandNoise(x / 430 + 27, y / 430 + 27) - .5) * 420) / 1500);
	const double turn = LandHash(bx, by) * 1.4, c = std::cos(turn), s = std::sin(turn), bend = (LandNoise(x / 160, y / 160) - .5) * 16;
	const double fx = x * c - y * s + bend, fy = x * s + y * c + bend, iy = std::floor(fy / 135), along = fx + LandHash(iy, 7) * 210, ix = std::floor(along / 210);
	const bool half = LandHash(ix + bx * 31 + 5, iy + by * 31 + 5) <= .4 && along - ix * 210 >= 105;
	uint64_t key = 0;
	for (const double n : {bx, by, ix * 2 + half, iy}) key = (key ^ static_cast<uint64_t>(static_cast<int64_t>(n) + 40000)) * 0x9E3779B97F4A7C15ull;
	return key;
}

std::vector<Placement> BuildFieldEdges(const FieldEdgeArt &art)
{
	std::vector<Placement> out;
	constexpr double STEP = 8;
	const int many = static_cast<int>(std::lround(art.size / STEP));
	if (many <= 0 || !art.ground || !art.free) return out;
	std::vector<uint64_t> keys;
	for (int j = 0; j <= many; j++) for (int i = 0; i <= many; i++) keys.push_back(PaintedField(art.x + i * STEP, art.y + j * STEP));
	const bool toy = art.clime == Clime::Toy, cold = art.clime == Clime::Cold, hot = art.clime == Clime::Hot, sand = hot && art.dry;
	const double hedges = sand ? 0 : cold ? .25 : hot ? .35 : .55, walls = hedges + (toy ? 0 : sand ? .5 : cold ? .3 : .13);
	struct Cross2 { V3 at; uint64_t border; };
	for (int j = 0; j < many; j++) for (int i = 0; i < many; i++) {
		const int around[5][2] = {{i, j}, {i + 1, j}, {i + 1, j + 1}, {i, j + 1}, {i, j}};
		std::vector<Cross2> found;
		V3 middle{};
		for (int k = 0; k < 4; k++) {
			const uint64_t a = keys[around[k][1] * (many + 1) + around[k][0]], b = keys[around[k + 1][1] * (many + 1) + around[k + 1][0]];
			if (a == b) continue;
			V3 p{art.x + around[k][0] * STEP, art.y + around[k][1] * STEP, 0}, q{art.x + around[k + 1][0] * STEP, art.y + around[k + 1][1] * STEP, 0};
			for (int n = 0; n < 6; n++) { const V3 m = (p + q) * .5; (PaintedField(m.x, m.y) == a ? p : q) = m; }
			found.push_back({(p + q) * .5, a + b}); // The same from both sides.
			middle = middle + found.back().at;
		}
		if (found.size() < 2) continue;
		middle = middle * (1. / found.size());
		/* One line through this step, or a corner where some meet. */
		const bool line = found.size() == 2 && found[0].border == found[1].border;
		for (size_t n = 0; n < (line ? 1 : found.size()); n++) {
			const V3 from = found[n].at, to = line ? found[1].at : middle, way = to - from;
			const double long_ = Len(way);
			Random kind(found[n].border), r(static_cast<uint64_t>(std::llround(from.x * 8)) * 73856093 + static_cast<uint64_t>(std::llround(from.y * 8)) * 19349663);
			const double pick = kind.Unit();
			const V3 grey = sand ? V3{1.2, .98, .74} * kind.In(.85, 1.05) : Grey(kind, .8, 1.05);
			if (long_ < .6 || (line && r.Chance(.04))) continue; // A gate, or a place where the cows went through.
			const V3 past = way * (.15 / long_); // No gaps at the bends.
			const int parts = std::max(1, static_cast<int>(std::lround(long_ / PART)));
			for (int part = 0; part < parts; part++) {
				V3 a = from + way * (double(part) / parts) - past, b = from + way * (double(part + 1) / parts) + past;
				const V3 mid = (a + b) * .5;
				if (!art.free(mid.x, mid.y) || !art.free(a.x, a.y) || !art.free(b.x, b.y)) continue;
				a.z = art.ground(a.x, a.y); b.z = art.ground(b.x, b.y);
				if (pick < hedges) Run(out, piece::FIELD_HEDGE, a, b, PLAIN, {r.In(.9, 1.2), 1, r.In(.85, 1.15)});
				else if (pick < walls) Run(out, piece::DRY_WALL, a, b, grey, {1, 1, r.In(.95, 1.05)});
				else if (!sand && !toy && r.Chance(.7)) Run(out, piece::WILD_VERGE, a, b, PLAIN, {1, 1, r.In(.8, 1.1)});
				if (!toy && !sand && pick < hedges && r.Chance(.05)) Add(out, r.Chance(.6) ? piece::HAZEL : cold ? piece::BIRCH : piece::OAK, Frame{{mid.x, mid.y, art.ground(mid.x, mid.y) - .05}}.Turned(r.In(0, 2 * Pi)), PLAIN, PLAIN, r.In(.5, .8));
			}
		}
	}
	return out;
}

std::vector<Placement> BuildVerge(const VergeArt &art)
{
	std::vector<Placement> out;
	if (!art.along || art.length < 12) return out;
	using Kind = VergeArt::Kind;
	Random r(art.seed * 2 + art.side * 7919 + 41), both(art.seed * 131 + 7); // `both` gives the same on the other side.
	const bool toy = art.clime == Clime::Toy, cold = art.clime == Clime::Cold, hot = art.clime == Clime::Hot, sand = hot && art.dry;
	/** A place d metres beyond the strip, on the land. x away from the road. */
	const auto at = [&](double s, double d) { Frame f = art.along(std::clamp(s, 0.0, art.length)).Moved({d, 0, 0}); if (art.ground) f.o.z = d < 0 ? std::max(f.o.z - .02, art.ground(f.o.x, f.o.y)) : art.ground(f.o.x, f.o.y); return f; };
	const auto free = [&](const Frame &f, double room) { return !art.taken || !art.taken(f.o.x, f.o.y, room); };
	const auto put = [&](int piece, Frame f, double scale = 1, V3 tint = PLAIN, V3 stretch = PLAIN) { f.o.z -= .03; Add(out, piece, f, tint, stretch, scale); };
	const auto run = [&](int piece, double from, double to, double d, V3 tint, V3 size = PLAIN) { Run(out, piece, at(from, d).o, at(to, d).o, tint, size); };
	const int parts = std::max(1, static_cast<int>(std::lround(art.length / PART)));
	const double step = art.length / parts;

	if (art.kind == Kind::Highway) {
		/* Wooden rails first, bands of steel since the fifties. */
		const bool steel = art.year >= 1955;
		const double d = -art.strip + 1.15;
		bool before = false;
		for (int i = 0; i <= parts; i++) {
			const bool now = i < parts && free(at((i + .5) * step, d), .4);
			if (steel && now != before) {
				Frame f = at(i * step, d); f.o.z += .03;
				put(piece::CRASH_END, now ? f.Turned(Pi) : f); // Its y leads out of the row.
			}
			before = now;
			if (!now) continue;
			if (steel) run(piece::CRASH_RAIL, i * step, (i + 1) * step, d, PLAIN);
			else { run(piece::FIELD_RAILS, i * step, (i + 1) * step, d, {1.5, 1.5, 1.5}); put(piece::FIELD_POST, at(i * step, d), 1, {1.5, 1.5, 1.5}); }
			if (i % 12 == 5) put(piece::ROAD_POST, at((i + .5) * step, d + .45));
			if (art.lit && art.side == 0 && i % 10 == 4 && art.year >= 1950 && free(at((i + .5) * step, d + .7), .8)) put(piece::TALL_LAMP, at((i + .5) * step, d + .7));
			/* Bushes on the bank beyond it. */
			if (!sand && r.Chance(.16)) { const Frame f = at((i + r.Unit()) * step, r.In(2.2, 4.5)); if (free(f, 1.6)) put(toy ? piece::CONE : r.Chance(.4) ? piece::GORSE : piece::HAZEL, f.Turned(r.In(0, 2 * Pi)), toy ? .35 : r.In(.4, .8)); }
		}
		return out;
	}

	if (art.kind == Kind::Avenue) {
		const int tree = RowTree(art.clime, art.dry, true, static_cast<int>(both.Below(12)));
		constexpr double BETWEEN = 12;
		const int count = static_cast<int>(art.length / BETWEEN);
		const double first = (art.length - (count - 1) * BETWEEN) / 2;
		for (int i = 0; i < count; i++) {
			const double s = first + i * BETWEEN;
			const Frame f = at(s, 1.0);
			if (free(f, 1.6)) put(tree, f.Turned(r.In(0, 2 * Pi)), r.In(.72, .88));
			if (i % 3 == 1) { const Frame l = at(s + BETWEEN / 2, -art.strip + .45); if (free(l, .5)) put(art.year < 1935 || toy ? LampOf(art.year, art.clime) : piece::TALL_LAMP, l); }
			if (i % 6 == 3) { const Frame b = at(s + BETWEEN / 2, -.35); if (free(b, .8)) put(piece::BENCH, b.Turned(Pi)); }
			if (!sand && !toy && free(at(s + BETWEEN / 2, 1.0), 1)) put(piece::WILD_VERGE, at(s + BETWEEN / 2, 1.0));
		}
		return out;
	}

	/* A country road. What stands beside it changes every 60 to 200 m, as the land belongs to somebody else. */
	enum class Look { Hedge, Row, Fence, Wall, Poles, Wild };
	const double odd = both.Unit();
	/* Both sides change at the same places, and a row of trees stands on both. The other side goes the other way. */
	struct Section { double kind; int tree; };
	std::vector<Section> plan;
	std::vector<int> of;
	while (static_cast<int>(of.size()) < parts) {
		plan.push_back({both.Unit(), RowTree(art.clime, art.dry, false, static_cast<int>(both.Below(12)))});
		const int long_ = 15 + static_cast<int>(both.Below(34));
		for (int i = 0; i < long_ && static_cast<int>(of.size()) < parts; i++) of.push_back(static_cast<int>(plan.size()) - 1);
	}
	if (art.side == 1) std::reverse(of.begin(), of.end());
	int tree = 0, now = -1;
	Look look = Look::Wild;
	V3 grey = PLAIN;
	std::vector<V3> fence;
	const auto close = [&] { if (fence.size() > 2) { const std::vector<Placement> all = BuildTrackFence(fence, r.Below(1 << 20), art.clime); out.insert(out.end(), all.begin(), all.end()); } fence.clear(); };
	double last = -1e9; // Where the last tree stands.
	for (int i = 0; i < parts; i++) {
		if (of[i] != now) {
			now = of[i];
			close();
			const double kind = plan[now].kind, other = r.Unit();
			tree = plan[now].tree;
			grey = sand ? V3{1.2, .98, .74} * r.In(.85, 1.05) : Grey(r, .8, 1.05);
			if (kind < .24) look = Look::Row;
			else if (toy) look = other < .6 ? Look::Fence : Look::Wild;
			else if (cold) look = other < .35 ? Look::Fence : other < .75 ? Look::Poles : Look::Wild;
			else if (hot) look = other < (art.dry ? .55 : .15) ? Look::Wall : Look::Wild;
			else look = other < .52 ? Look::Hedge : other < .70 ? Look::Fence : other < .82 ? Look::Wall : Look::Wild;
		}
		const double s = (i + .5) * step;
		const Frame mid = at(s, 1.0);
		const bool open = free(mid, 1.5) && free(at(i * step, 1.0), 1.2) && free(at((i + 1) * step, 1.0), 1.2);
		/* Posts at the edge of the asphalt, and a milestone here and there. */
		if (art.year >= 1935 && !cold && i % 12 == 6 && free(at(s, -.45), .5)) put(piece::ROAD_POST, at(s, -.45));
		if (art.side == 0 && !toy && i % 125 == 40 + static_cast<int>(odd * 60) && free(at(s, -.1), .8)) put(piece::MILESTONE, at(s, -.1).Turned(Pi));
		if (!open) { close(); continue; }
		const auto wild = [&](double d, double chance) {
			if (!r.Chance(chance)) return;
			const Frame f = at(s + r.Around(1), d);
			if (toy) put(piece::FLOWERS, f.Turned(r.In(0, 2 * Pi)), r.In(.7, 1.1));
			else if (sand) { const bool grass = r.Chance(.85); put(grass ? piece::DUNE_GRASS : piece::CACTUS, f.Turned(r.In(0, 2 * Pi)), grass ? r.In(.6, 1.0) : r.In(.2, .4)); }
			else if (cold && r.Chance(.35)) put(piece::BOULDER, f.Turned(r.In(0, 2 * Pi)), r.In(.12, .3), Grey(r, .8, 1.1));
			else if (hot && r.Chance(.5)) put(piece::FERN, f.Turned(r.In(0, 2 * Pi)), r.In(.8, 1.4));
			else run(piece::WILD_VERGE, i * step, (i + 1) * step, d, PLAIN, {1, 1, r.In(.8, 1.1)});
		};
		const auto plant = [&](int kind, double d, double scale, double room) { const Frame f = at(s + r.Around(.6), d); if (!free(f, room)) return false; put(kind, f.Turned(r.In(0, 2 * Pi)), scale); last = s; return true; };
		switch (look) {
			case Look::Hedge:
				run(piece::FIELD_HEDGE, i * step, (i + 1) * step, 1.25, PLAIN, {r.In(.9, 1.15), 1.01, r.In(.85, 1.15)});
				wild(.35, .6);
				/* Trees that were left to grow in it. */
				if (s - last > 22 && r.Chance(.16)) plant(r.Chance(.6) ? piece::OAK : r.Chance(.5) ? piece::HAZEL : piece::BIRCH, 1.5, r.In(.55, .85), 3);
				break;
			case Look::Row: if (i % 4 == 1) plant(tree, 1.9, r.In(.75, .95), 2.2); wild(.8, .75); break;
			case Look::Fence: if (fence.empty()) fence.push_back(at(i * step, 1.3).o); fence.push_back(at((i + 1) * step, 1.3).o); wild(.5, .7); if (!toy && s - last > 14 && r.Chance(.12)) plant(piece::HAZEL, 2.4, r.In(.5, .8), 1.5); break;
			case Look::Wall: run(piece::DRY_WALL, i * step, (i + 1) * step, 1.2, grey, {1, 1, r.In(.95, 1.05)}); wild(.45, .45); if (s - last > 20 && r.Chance(.12)) plant(hot ? (art.dry ? piece::CACTUS : piece::PALM) : piece::OAK, 2.8, r.In(.6, .85), 2.6); break;
			case Look::Poles: if (i % 6 == 2) put(piece::SNOW_POLE, at(s, .1).Rolled(r.Around(.03)).Tipped(r.Around(.03))); wild(.9, .5); if (s - last > 18 && r.Chance(.14)) plant(r.Chance(.5) ? piece::BIRCH : piece::SPRUCE, 3, r.In(.5, .8), 2.2); break;
			case Look::Wild:
				wild(.7, .8);
				if (s - last > 12 && r.Chance(.16)) plant(toy ? piece::LOLLY : sand ? (r.Chance(.5) ? piece::CACTUS : piece::ACACIA) : hot ? (r.Chance(.5) ? piece::JUNGLE : piece::PALM) : r.Chance(.5) ? piece::HAZEL : r.Chance(.5) ? piece::GORSE : piece::BIRCH, r.In(2, 3), r.In(.45, .8), 2);
		}
	}
	close();
	return out;
}

std::vector<Placement> BuildTrackSide(const TrackSideArt &art)
{
	std::vector<Placement> out;
	if (!art.along || !art.ground || art.length < 12) return out;
	const bool toy = art.clime == Clime::Toy, cold = art.clime == Clime::Cold, hot = art.clime == Clime::Hot, sand = hot && art.dry;
	const auto at = [&](double s, double off) { Frame f = art.along(std::clamp(s, 0.0, art.length)).Moved({off, 0, 0}); f.o.z = art.ground(f.o.x, f.o.y); return f; };
	const auto free = [&](const Frame &f, double room) { return !art.taken || !art.taken(f.o.x, f.o.y, room); };
	const auto put = [&](int piece, Frame f, double scale = 1, V3 tint = PLAIN) { f.o.z -= .03; Add(out, piece, f, tint, PLAIN, scale); };

	/* Wires and rails keep cows and people off. Nobody puts them up in the jungle. */
	if (!hot) {
		Random r(art.seed * 2 + 5);
		const int parts = std::max(1, static_cast<int>(std::lround(art.length / PART)));
		std::vector<V3> line;
		const auto close = [&] { if (line.size() > 3) { const std::vector<Placement> all = BuildTrackFence(line, r.Below(1 << 20), art.clime); out.insert(out.end(), all.begin(), all.end()); } line.clear(); };
		bool on = r.Chance(.75);
		double until = r.In(50, 160);
		for (int i = 0; i <= parts; i++) {
			const double s = art.length * i / parts;
			if (s > until) { on = !on; until = s + (on ? r.In(70, 200) : r.In(12, 50)); }
			const Frame f = at(s, 6.6);
			if (on && !(art.fenced && art.fenced(f.o.x, f.o.y)) && free(f, .5)) line.push_back(f.o); else close();
		}
		close();
	}

	/* Shrubs beyond the fence, in groups. The same noise makes the grass before them higher. */
	const auto thick = [&](double s) { const V3 o = at(s, 6).o; return LandNoise(o.x / 23, o.y / 23); };
	Random shrubs(art.seed * 2 + 9);
	for (double s = shrubs.In(0, 2); s < art.length; s += .7) {
		const double pick = shrubs.Unit(), sort = shrubs.Unit(), size = shrubs.In(.45, .95), turn = shrubs.In(0, 2 * Pi);
		const Frame f = at(s, shrubs.In(7.6, 11));
		if (pick > (toy ? .03 : sand ? .07 : .26) || thick(s) < .18 || !free(f, 1.6)) continue;
		if (toy) put(sort < .5 ? piece::LOLLY : piece::CONE, f.Turned(turn), size * .5);
		else if (sand) put(sort < .5 ? piece::CACTUS : piece::GORSE, f.Turned(turn), size);
		else if (hot) put(sort < .7 ? piece::FERN : piece::JUNGLE, f.Turned(turn), size * .6);
		else if (cold) put(sort < .35 ? piece::SPRUCE : sort < .67 ? piece::BIRCH : piece::BRAMBLE, f.Turned(turn), sort < .67 ? size * .6 : size);
		else put(sort < .45 ? piece::HAZEL : sort < .72 ? piece::BRAMBLE : piece::GORSE, f.Turned(turn), size);
	}
	if (art.near) {
		Random r(art.seed * 2 + 13);
		for (double s = r.In(0, 2); s < art.length; s += .7) {
			const double pick = r.Unit(), sort = r.Unit(), size = r.In(.55, 1), turn = r.In(0, 2 * Pi);
			const Frame f = at(s, r.In(3.3, 6.4));
			if (pick > (toy ? .2 : .35 + thick(s)) || !free(f, .2)) continue;
			put(toy ? piece::FLOWERS : sand ? piece::DUNE_GRASS : sort < .62 ? piece::MEADOW : sort < .9 ? piece::SEDGE : piece::FERN, f.Turned(turn), size);
		}
	}

	/* Poles between the ditch and the fence. Two parts of a track that meet put the same one where they meet. */
	if (!art.poles) return out;
	const V3 paint = toy ? V3{1.7, 1.25, 1.5} : cold ? V3{.88, .85, .88} : PLAIN;
	const int spans = std::max(1, static_cast<int>(std::lround(art.length / 42)));
	bool before = false;
	V3 last{};
	for (int i = 0; i <= spans; i++) {
		const double middle = art.length * i / spans;
		Frame f;
		bool found = false;
		for (const double aside : {0.0, 5.0, -5.0, 10.0, -10.0}) { // Beside a road that crosses, not on it.
			const double s = middle + aside;
			if (s < 0 || s > art.length || !art.poles(s)) continue;
			f = at(s, 5.75);
			if (free(f, .4)) { found = true; break; }
		}
		if (found) {
			put(piece::TRACK_POLE, f, 1, paint);
			if (before) {
				const V3 way = f.o - last;
				const double long_ = Len(way);
				Frame g; g.y = way * (1 / long_); g.x = Norm(V3{g.y.y, -g.y.x, 0}); g.z = Cross(g.x, g.y);
				/* As in BuildTrackFence: on a slope the ends stay above the poles. */
				g.o = (last + f.o) * .5 + g.y * (6.1 * g.y.z); g.o.z -= .03;
				Add(out, piece::TRACK_SPAN, g, PLAIN, {1, long_ / 40, std::max(.3, std::hypot(g.y.x, g.y.y))});
			}
			last = f.o;
		}
		before = found;
	}
	return out;
}

std::vector<Placement> SampleVerges(Shape &body, Clime clime, int year)
{
	std::vector<Placement> out;
	const auto ground = [](double x, double y) { return .5 * std::sin(x * .07) + .4 * std::sin(y * .05); };
	const Paint grass = Made(Surface::Plain, clime == Clime::Hot ? 0xD2A867 : clime == Clime::Cold ? 0x7F9C63 : clime == Clime::Toy ? 0x9BD6A0 : 0x86AE55, .95), road = Made(Surface::Plain, 0x8F8B86, .9), line = Made(Surface::Plain, 0xF2EFE6, .8);
	for (int j = -20; j < 50; j++) for (int i = -20; i < 24; i++) { const auto p = [&](int a, int b) { return V3{a * 3.0, b * 3.0, ground(a * 3.0, b * 3.0)}; }; body.Quad(p(i, j), p(i + 1, j), p(i + 1, j + 1), p(i, j + 1), grass); }
	struct Way { double x, half, strip; VergeArt::Kind kind; bool pair; };
	for (const Way &w : {Way{-22, 3.6, 1.2, VergeArt::Kind::Country, false}, Way{6, 7, 3, VergeArt::Kind::Avenue, false}, Way{34, 4.75, 1.5, VergeArt::Kind::Highway, true}, Way{46, 4.75, 1.5, VergeArt::Kind::Highway, true}}) {
		const auto x = [w](double y) { return w.x + 3 * std::sin(y * .03); };
		const auto z = [&](double y) { return ground(x(y), y) + .10; };
		for (int j = -20; j < 48; j++) {
			const double a = j * 3.0, b = a + 3;
			const auto strip = [&](double l, double r_, double up, const Paint &p) { body.Quad({x(a) + l, a, z(a) + up}, {x(a) + r_, a, z(a) + up}, {x(b) + r_, b, z(b) + up}, {x(b) + l, b, z(b) + up}, p); };
			strip(-w.half, w.half, .02, road); if (j % 3 == 0) strip(-.07, .07, .03, line);
		}
		for (int side = 0; side < 2; side++) {
			VergeArt a;
			a.kind = w.kind; a.length = 180; a.strip = w.strip; a.seed = 11 + static_cast<int>(clime) * 3; a.side = side; a.year = year; a.clime = clime; a.lit = true; a.ground = ground;
			a.along = [=](double s) { Frame f; const double y = side ? 126 - s : -54 + s, k = side ? 1 : -1; f.o = {x(y) + k * (w.half + w.strip), y, z(y)}; f.x = {k, 0, 0}; f.y = {0, k, 0}; return f; };
			const std::vector<Placement> all = BuildVerge(a);
			out.insert(out.end(), all.begin(), all.end());
		}
	}
	return out;
}

Ditch BuildDitch(const DitchArt &art)
{
	Ditch out;
	const bool sand = art.clime == Clime::Hot && art.dry;
	constexpr double LEAST = 18, TAPER = 5;
	if (!art.along || !art.ground || sand || art.length < LEAST) return out;
	Random r(art.seed * 53 + 29);
	const int steps = static_cast<int>(std::ceil(art.length / 3));
	const double step = art.length / steps;
	/* Where there is room, and the land is about flat from side to side. */
	std::vector<uint8_t> free(steps + 1, 0);
	double gap = r.Chance(.3) ? r.In(10, 60) : 0, whole = r.In(70, 260);
	for (int i = 0; i <= steps; i++) {
		/* Now and then there is none: the land belonged to somebody else. */
		if (gap > 0) { gap -= step; continue; }
		if ((whole -= step) < 0) { whole = r.In(70, 260); gap = r.In(8, 50); continue; }
		const Frame f = art.along(i * step);
		const auto high = [&](double d) { const V3 q = f.At({d, 0, 0}); return art.ground(q.x, q.y); };
		const double in = high(-art.half), mid = high(0), away = high(art.half);
		free[i] = std::abs(in - away) < .30 * art.half && std::abs(mid - (in + away) / 2) < .10 && !(art.taken && art.taken(f.o.x, f.o.y, art.half));
	}
	/* Across: the edge under the land, the top of the bank, its foot, and the middle. The light sees slopes twice as steep as they are. */
	constexpr int WIDE = 7;
	constexpr double SIDE[WIDE] = {-1, -.66, -.30, 0, .30, .66, 1}, HIGH[WIDE] = {-.05, .17, .035, .03, .035, .20, -.05}, LEAN[WIDE] = {-.12, .10, .75, 0, -.75, -.10, .12};
	for (int a = 0; a <= steps; a++) {
		if (!free[a]) continue;
		int b = a;
		while (b < steps && free[b + 1]) b++;
		const double from = a * step, to = b * step;
		if (to - from >= LEAST) {
			out.parts.push_back({from, to});
			const uint32_t first = static_cast<uint32_t>(out.points.size());
			std::vector<float> wet;
			for (int i = a; i <= b; i++) {
				const Frame f = art.along(i * step), before = art.along(std::max(0.0, i * step - 6)), after = art.along(std::min(art.length, i * step + 6));
				/* Water stands only where the line is nearly level, and not everywhere. */
				const double falls = std::abs(art.ground(after.o.x, after.o.y) - art.ground(before.o.x, before.o.y)) / std::max(1.0, Len(V3{after.o.x - before.o.x, after.o.y - before.o.y, 0}));
				const double some = .5 + .5 * std::sin(i * step / 23.0 + static_cast<double>(art.seed % 97));
				const double end = std::clamp(std::min(i * step - from, to - i * step) / TAPER, 0.0, 1.0), size = end * end * (3 - 2 * end);
				wet.push_back(static_cast<float>(size * std::clamp(1.4 - falls / .012, 0.0, 1.0) * std::clamp(some * 1.7 - .25, 0.0, 1.0)));
				for (int k = 0; k < WIDE; k++) {
					DitchPoint p;
					const V3 q = f.At({SIDE[k] * art.half * (.35 + .65 * size), 0, 0});
					p.at = {q.x, q.y, art.ground(q.x, q.y) + (k == 0 || k == WIDE - 1 ? 0 : art.lift) + HIGH[k] * (k == 0 || k == WIDE - 1 ? 1 : size) - .02 * (1 - size)};
					p.up = Norm(f.x * (LEAN[k] * size) + V3{0, 0, 1});
					p.across = static_cast<float>(SIDE[k]); p.along = static_cast<float>(i * step); p.wet = wet.back(); p.there = static_cast<float>(size);
					out.points.push_back(p);
				}
			}
			/* Which way around: the ditch can be at the left or at the right of its line. */
			const Frame f = art.along(from), next = art.along(from + step);
			const bool left = Cross(f.x, next.o - f.o).z > 0;
			for (int i = 0; i < b - a; i++) for (int k = 0; k + 1 < WIDE; k++) {
				const uint32_t p = first + i * WIDE + k, q = p + WIDE;
				if (left) out.triangles.insert(out.triangles.end(), {p, p + 1, q + 1, p, q + 1, q});
				else out.triangles.insert(out.triangles.end(), {p, q + 1, p + 1, p, q, q + 1});
			}
			if (art.clime != Clime::Toy) for (double s = from + TAPER + r.In(0, 6); s < to - TAPER; s += r.In(3, 12)) {
				const double water = wet[std::min(wet.size() - 1, static_cast<size_t>((s - from) / step))];
				const double side = r.Chance(.5) ? 1 : -1;
				const int what = water > .45 ? (r.Chance(.35) ? piece::CATTAILS : r.Chance(.3) ? piece::WATER_IRIS : piece::SEDGE) : r.Chance(.45) ? piece::WILD_VERGE : piece::SEDGE;
				Frame g = art.along(s).Moved({side * art.half * (water > .45 ? .34 : .62), 0, 0});
				g.o.z = art.ground(g.o.x, g.o.y) + art.lift + (water > .45 ? .02 : .10);
				const double turn = what == piece::WILD_VERGE ? 0 : r.In(0, 2 * Pi), size = r.In(.45, .75) * std::min(1.0, art.half);
				Add(out.plants, what, g.Turned(turn), PLAIN, PLAIN, size);
			}
		}
		a = b;
	}
	return out;
}

std::vector<Placement> BuildSlope(const SlopeArt &art)
{
	std::vector<Placement> out;
	constexpr double STEP = 2, REACH = 13, FINE = .75, LEAST = .28, RISE = .17; ///< Rise: of one step for workers.
	if (!art.along || !art.ground || art.length < 4 * STEP) return out;
	const bool toy = art.clime == Clime::Toy, cold = art.clime == Clime::Cold, sand = art.clime == Clime::Hot && art.dry, wet = art.clime == Clime::Hot && !art.dry;
	Random r(art.seed * 59 + 41);
	/* Where the bank begins and ends, seen from the line. */
	struct Cut { Frame f; double in = 0, out = 0, rise = 0, first = 0; bool free = false; };
	std::vector<Cut> cuts(static_cast<size_t>(art.length / STEP) + 1);
	const auto high = [&](const Frame &f, double d) { const V3 q = f.At({d, 0, 0}); return art.ground(q.x, q.y); };
	const auto taken = [&](const V3 &q, double room) { return art.taken && art.taken(q.x, q.y, room); };
	for (size_t i = 0; i < cuts.size(); i++) {
		Cut &c = cuts[i];
		c.f = art.along(i * STEP);
		double before = high(c.f, 0), low = 0;
		bool on = false;
		for (double d = FINE; d < REACH; d += FINE) {
			const double now = high(c.f, d), lean = (now - before) / FINE;
			if (on ? lean * c.rise < 0 || std::abs(lean) < LEAST : false) break;
			if (!on && std::abs(lean) >= LEAST) { on = true; c.in = d - FINE; low = before; }
			if (on) { c.out = d; c.rise = now - low; }
			before = now;
		}
		c.free = c.out - c.in >= 1.5 && std::abs(c.rise) > .6;
		if (c.free) c.first = (high(c.f, c.in + 1.2) - high(c.f, c.in)) / 1.2;
	}
	const auto at = [&](double s) -> const Cut & { return cuts[std::min(cuts.size() - 1, static_cast<size_t>(std::max(0.0, s / STEP + .5)))]; };
	/* On the ground, and never where something else is. */
	const auto put = [&](int what, double s, double d, double scale, double room) {
		Frame f = art.along(std::clamp(s, 0.0, art.length)).Moved({d, 0, 0});
		if (taken(f.o, room)) return false;
		f.o.z = art.ground(f.o.x, f.o.y) - .05 * scale;
		f = f.Turned(r.In(0, 2 * Pi));
		if (what == piece::FLOWERS) { // Its round bed lies on the bank: upright, half of it would hang in the air.
			const double x = f.o.x, y = f.o.y;
			f.z = Norm(V3{art.ground(x - .3, y) - art.ground(x + .3, y), art.ground(x, y - .3) - art.ground(x, y + .3), .6}); f.x = Norm(Cross(f.y, f.z)); f.y = Cross(f.z, f.x);
		}
		Add(out, what, f, PLAIN, PLAIN, scale);
		return true;
	};
	std::vector<uint8_t> walled(cuts.size(), 0), stepped(cuts.size(), 0);
	/* Steps for workers, with a rail at one side. */
	if (art.track && !toy) for (double s = r.In(12, 90); s < art.length - 6; s += r.In(110, 240)) {
		const Cut &c = at(s);
		if (!c.free || std::abs(c.rise) < 1.3 || taken(c.f.At({c.in, 0, 0}), .7) || taken(c.f.At({(c.in + c.out) / 2, 0, 0}), .9) || taken(c.f.At({c.out, 0, 0}), .7)) continue;
		const bool up = c.rise > 0;
		const double from = up ? c.in : c.out, to = up ? c.out : c.in, level = high(c.f, from);
		int n = 0;
		for (double k = 0; k <= 1; k += .01) {
			const double d = from + (to - from) * k, z = high(c.f, d);
			if (z < level + n * RISE) continue;
			Frame f = c.f.Moved({d, 0, 0});
			f.o.z = z; f.z = {0, 0, 1};
			if (!up) { f.x = -f.x; f.y = -f.y; }
			Add(out, piece::BANK_STEP, f);
			n++;
		}
		std::vector<V3> rail;
		const int posts = std::max(1, static_cast<int>(std::lround((c.out - c.in) / 2.2)));
		for (int k = 0; k <= posts; k++) { V3 q = c.f.At({from + (to - from) * k / posts, .62, 0}); q.z = art.ground(q.x, q.y); rail.push_back(q); }
		for (const Placement &p : BuildTrackFence(rail, art.seed * 7 + out.size(), Clime::Cold)) out.push_back(p);
		for (int k = -1; k <= 1; k++) stepped[std::min(cuts.size() - 1, static_cast<size_t>(std::max(0.0, s / STEP + .5 + k)))] = 1;
	}
	/* A low wall where the foot of a cutting is steep. */
	if (!sand) for (size_t a = 0; a + 2 < cuts.size(); a++) {
		const auto steep = [&](size_t i) { const Cut &c = cuts[i]; return c.free && c.rise > 1.4 && c.first > .42 && stepped[i] == 0 && std::abs(c.in - cuts[a].in) < 1.6 && !taken(c.f.At({c.in + .5, 0, 0}), .8); };
		if (!steep(a)) continue;
		size_t b = a;
		while (b + 1 < cuts.size() && steep(b + 1) && b - a < 40) b++;
		const size_t parts = (b - a) / 2;
		if (parts < 3 || r.Chance(.45)) { a = b; continue; }
		const V3 tint = toy ? Rgb(CANDIES[r.Below(6)]) * 1.5 : Grey(r, .82, 1.06);
		/* The same distance from the line all the way: the least one, so that it never stands within the bank. */
		double in = REACH;
		for (size_t i = a; i <= a + parts * 2; i++) in = std::min(in, cuts[i].in);
		in += .25;
		for (size_t i = a; i < a + parts * 2; i += 2) {
			V3 p = cuts[i].f.At({in, 0, 0}), q = cuts[i + 2].f.At({in, 0, 0});
			p.z = art.ground(p.x, p.y); q.z = art.ground(q.x, q.y);
			const V3 way = q - p, side = cuts[i + 1].f.x;
			Frame f; f.o = (p + q) * .5; f.y = Norm(way); f.x = Norm(V3{f.y.y, -f.y.x, 0});
			if (Dot(f.x, side) < 0) { f.x = -f.x; f.y = -f.y; }
			f.z = Cross(f.x, f.y);
			Add(out, piece::TOE_WALL, f, tint, {1, Len(way) / 4 * 1.004, 1});
			walled[i] = walled[i + 1] = walled[i + 2] = 1;
		}
		a = b;
	}
	/* Patches, as wild plants grow: each has mostly one kind, and between them only grass. */
	enum class Patch { Bare, Flowers, Brambles, Bushes, Stones };
	for (double s = 0; s < art.length;) {
		const double end = std::min(art.length, s + r.In(6, 20)), dice = r.Unit();
		const Patch patch = dice < .20 ? Patch::Bare : dice < .50 ? (sand ? Patch::Stones : Patch::Flowers) : dice < .66 ? (sand || toy ? Patch::Bushes : Patch::Brambles) : dice < .84 ? Patch::Bushes : Patch::Stones;
		if (patch == Patch::Flowers && !toy) {
			/* Strips of 4 m that lie on the bank, one above the other. */
			for (double q = s + 2; q + 2 <= end; q += 4) {
				const Cut &c = at(q);
				if (!c.free || stepped[&c - cuts.data()]) continue;
				for (double d = c.in + (walled[&c - cuts.data()] ? 1.9 : .5); d < c.out; d += r.In(.6, 1.1)) {
					/* None lies quite along the line, and tufts between them: no rows. */
					if (r.Chance(.45)) { put(piece::MEADOW, q + r.Around(2), d, r.In(.8, 1.7), .6); continue; }
					const double mid = std::clamp(q + r.Around(1.6), 1.5, art.length - 1.5), askew = r.Around(.7);
					V3 a = art.along(mid - 1.5).At({d - askew, 0, 0}), b = art.along(mid + 1.5).At({d + askew, 0, 0});
					if (taken((a + b) * .5, 1)) continue;
					a.z = art.ground(a.x, a.y); b.z = art.ground(b.x, b.y);
					Frame f; f.o = (a + b) * .5; f.o.z = std::min(f.o.z, art.ground(f.o.x, f.o.y)) - .02; f.y = Norm(b - a);
					const V3 over = f.o + c.f.x * .4;
					f.x = Norm(V3{c.f.x.x * .4, c.f.x.y * .4, (art.ground(over.x, over.y) - f.o.z) * .6}); // They grow up, more than away from the bank.
					f.z = Norm(Cross(f.x, f.y)); if (f.z.z < 0) { f.z = -f.z; f.y = -f.y; } f.x = Cross(f.y, f.z);
					Add(out, piece::WILD_VERGE, f, PLAIN, {r.In(.9, 1.5), r.In(.5, .9), r.In(.7, 1.1)});
				}
			}
		} else if (patch != Patch::Bare) {
			const double apart = patch == Patch::Bushes ? 2.2 : 1;
			for (double q = s; q < end; q += apart * r.In(.6, 1.4) / std::max(1.0, (at(q).out - at(q).in) / 3)) { // Higher banks have more.
				const Cut &c = at(q);
				const size_t i = &c - cuts.data();
				if (!c.free || stepped[i]) continue;
				const double from = c.in + (walled[i] ? 1.9 : patch == Patch::Bushes ? 1.2 : .4), d = r.In(from, c.out + .3);
				if (from > c.out) continue;
				if (patch == Patch::Brambles) put(r.Chance(.7) ? piece::BRAMBLE : piece::FERN, q, d, r.In(.8, 1.35), .8);
				else if (patch == Patch::Bushes) {
					const int what = toy ? (r.Chance(.5) ? piece::BUSH : piece::FLOWERS) : sand ? piece::GORSE : wet ? (r.Chance(.4) ? piece::HAZEL : piece::FERN) : cold ? (r.Chance(.6) ? piece::HAZEL : piece::FERN) : r.Chance(.45) ? piece::HAZEL : piece::GORSE;
					put(what, q, d, what == piece::HAZEL ? r.In(.45, .8) : r.In(.7, 1.15), 1.2);
				}
				else if (toy) put(r.Chance(.5) ? piece::FLOWERS : piece::MEADOW, q, d, r.In(.8, 1.4), .6);
				else {
					const int what = r.Chance(.45) ? piece::ROCKS : sand ? piece::DUNE_GRASS : cold ? (r.Chance(.5) ? piece::SEDGE : piece::FERN) : r.Chance(.5) ? piece::FERN : piece::GRASS;
					put(what, q, d, what == piece::ROCKS ? r.In(.3, .7) : r.In(.7, 1.3), .6);
				}
			}
		}
		s = end;
	}
	return out;
}

V3 DitchAt(const DitchPoint &p, double white)
{
	const double side = std::abs(p.across), low = std::clamp((.52 - side) / .3, 0.0, 1.0), water = std::clamp((.12 + .24 * p.wet - side) / .06, 0.0, 1.0) * std::clamp(p.wet * 3 - .3, 0.0, 1.0);
	V3 c = Mix(V3{.085, .128, .034}, V3{.052, .050, .026}, low);
	c = Mix(c, V3{.018, .024, .022}, water);
	return Mix(c, V3{.72, .76, .82} * (1 - .18 * water), white);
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

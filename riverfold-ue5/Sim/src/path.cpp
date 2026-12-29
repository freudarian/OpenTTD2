// Riverfold: lines made of arcs, and heights along them.
#include "rv/path.h"

namespace rv {

Vec2 Arc::At(double s) const
{
	double turn = this->curve * s;
	if (std::abs(turn) < 1e-9) return this->start + this->dir * s;
	double half = Sin(turn / 2);
	return this->start + this->dir * (Sin(turn) / this->curve) + this->dir.Left() * (2 * half * half / this->curve);
}

Vec2 Arc::Direction(double s) const
{
	double turn = this->curve * s;
	if (std::abs(turn) < 1e-12) return this->dir;
	return this->dir * Cos(turn) + this->dir.Left() * Sin(turn);
}

void Path::Add(const Arc &arc)
{
	if (arc.length <= 1e-6) return;
	this->arcs.push_back(arc);
	this->length += arc.length;
}

size_t Path::Find(double &s) const
{
	size_t i = 0;
	while (i + 1 < this->arcs.size() && s > this->arcs[i].length) { s -= this->arcs[i].length; i++; }
	return i;
}

Vec2 Path::At(double s) const { size_t i = this->Find(s); return this->arcs[i].At(s); }
Vec2 Path::Direction(double s) const { size_t i = this->Find(s); return this->arcs[i].Direction(s); }
double Path::Curve(double s) const { size_t i = this->Find(s); return this->arcs[i].curve; }

double Path::SmallestRadius() const
{
	double curve = 1e-9;
	for (const Arc &a : this->arcs) curve = std::max(curve, std::abs(a.curve));
	return 1 / curve;
}

double Path::Turn() const
{
	double turn = 0;
	for (const Arc &a : this->arcs) turn += std::abs(a.curve * a.length);
	return turn;
}

Path Path::Part(double from, double to) const
{
	Path out;
	double at = 0;
	for (const Arc &a : this->arcs) {
		double lo = std::max(from - at, 0.0), hi = std::min(to - at, a.length);
		if (hi - lo > 1e-6) out.Add({a.At(lo), a.Direction(lo), a.curve, hi - lo});
		at += a.length;
	}
	return out;
}

Path Path::Reversed() const
{
	Path out;
	for (size_t i = this->arcs.size(); i-- > 0;) {
		const Arc &a = this->arcs[i];
		out.Add({a.At(a.length), a.Direction(a.length) * -1, -a.curve, a.length});
	}
	return out;
}

Path Path::Beside(double left) const
{
	Path out;
	for (const Arc &a : this->arcs) {
		const double share = 1 - a.curve * left;
		if (share < 0.05) return {};
		out.Add({a.start + a.dir.Left() * left, a.dir, a.curve / share, a.length * share});
	}
	return out;
}

std::vector<Vec2> Path::Points(int count) const
{
	std::vector<Vec2> out;
	for (int i = 0; i < count; i++) out.push_back(this->At(this->length * i / (count - 1)));
	return out;
}

Path Path::Straight(Vec2 a, Vec2 b)
{
	Path out;
	out.Add({a, (b - a).Unit(), 0, (b - a).Length()});
	return out;
}

Path Path::Bend(Vec2 a, Vec2 dir, Vec2 b)
{
	Vec2 way = b - a;
	double ahead = way.Dot(dir), side = dir.Cross(way), square = way.Dot(way);
	/* No arc ends straight behind its start. */
	if (std::abs(side) < 1e-6) return ahead > 0 ? Straight(a, b) : Path{};
	double curve = 2 * side / std::max(square, 1e-9), turn = 2 * Atan2(side, ahead);
	Path out;
	out.Add({a, dir, curve, turn / curve});
	return out;
}

Path Path::Join(Vec2 a, Vec2 dir_a, Vec2 b, Vec2 dir_b)
{
	/* Both arcs have tangents of the same length d. They meet halfway between the ends of those tangents. */
	Vec2 way = b - a, both = dir_a + dir_b;
	double square = way.Dot(way), p = way.Dot(both), q = 2 * (1 - dir_a.Dot(dir_b)), d;
	if (q > 1e-9) d = (std::sqrt(p * p + q * square) - p) / q;
	else if (way.Dot(dir_b) > 1e-9) d = square / (4 * way.Dot(dir_b));
	else d = std::sqrt(square);
	Vec2 middle = (a + dir_a * d + b - dir_b * d) * 0.5;
	Path first = Bend(a, dir_a, middle), last = Bend(b, dir_b * -1, middle).Reversed(), out;
	if (first.arcs.empty() || last.arcs.empty()) return out;
	for (const Arc &arc : first.arcs) out.Add(arc);
	for (const Arc &arc : last.arcs) out.Add(arc);
	return out;
}

Path Path::Round(Vec2 a, Vec2 dir_a, Vec2 b, Vec2 dir_b, double radius)
{
	/* The angle from one direction to another when turning to one side only. */
	auto angle = [](Vec2 from, Vec2 to, int side) {
		const double turn = Atan2(from.Cross(to), from.Dot(to)) * side;
		return turn > -1e-9 ? std::max(turn, 0.0) : turn + 2 * PI;
	};
	Path best;
	for (int first : {1, -1}) for (int last : {1, -1}) {
		const Vec2 from = a + dir_a.Left() * (first * radius), to = b + dir_b.Left() * (last * radius), way = to - from;
		/* The straight part touches both circles. */
		const double square = way.Dot(way), across = (last - first) * radius;
		if (square < 1e-6 || square < across * across) continue;
		const double length = std::sqrt(square - across * across);
		const Vec2 on = (way * length - way.Left() * across) * (1 / square);
		const double turn = angle(dir_a, on, first);
		Path now;
		now.Add({a, dir_a, first / radius, turn * radius});
		now.Add({from - on.Left() * (first * radius), on, 0, length});
		now.Add({to - on.Left() * (last * radius), on, last / radius, angle(on, dir_b, last) * radius});
		if (!now.arcs.empty() && (best.arcs.empty() || now.length < best.length)) best = now;
	}
	return best;
}

/** Follows the ground between two fixed values without getting steeper than a limit. */
static void Follow(const std::vector<double> &ground, std::vector<double> &z, int from, int to, double za, double zb, double step, double limit)
{
	int n = to - from;
	double needed = std::abs(zb - za) / (n * step);
	if (needed >= limit) { for (int i = 0; i <= n; i++) z[from + i] = Lerp(za, zb, double(i) / n); return; }
	double rise = std::max(limit * 0.85, std::min(limit, needed * 1.02)) * step;
	std::vector<double> high(ground.begin() + from, ground.begin() + to + 1), low = high;
	for (int i = 1; i <= n; i++) { high[i] = std::max(high[i], high[i - 1] - rise); low[i] = std::min(low[i], low[i - 1] + rise); }
	for (int i = n - 1; i >= 0; i--) { high[i] = std::max(high[i], high[i + 1] - rise); low[i] = std::min(low[i], low[i + 1] + rise); }
	for (int i = 0; i <= n; i++) {
		double top = std::min(za + rise * i, zb + rise * (n - i)), bottom = std::max(za - rise * i, zb - rise * (n - i));
		z[from + i] = std::clamp((high[i] + low[i]) / 2, std::min(bottom, top), std::max(bottom, top));
	}
}

std::vector<double> Profile(const ProfileWish &wish)
{
	int last = int(wish.ground.size()) - 1;
	double step = wish.spacing;
	std::map<int, double> fixed = wish.fixed;
	/* A line that goes on from another one first keeps its slope. */
	int hold = std::min(int(wish.soft / 2 / step) + 1, last / 3);
	auto free = [&](int from, int to) { for (auto &[i, z] : wish.fixed) if (i != 0 && i != last && i >= from && i <= to) return false; return true; };
	if (hold > 0 && wish.has_start && free(1, hold)) for (int i = 1; i <= hold; i++) fixed[i] = fixed[0] + wish.start * step * i;
	if (hold > 0 && wish.has_end && free(last - hold, last - 1)) for (int i = 1; i <= hold; i++) fixed[last - i] = fixed[last] - wish.end * step * i;

	std::vector<double> z(last + 1);
	for (auto a = fixed.begin(), b = std::next(a); b != fixed.end(); a = b++) Follow(wish.ground, z, a->first, b->first, a->second, b->second, step, wish.limit);

	/* Make the slope change softly, and then put the fixed values back in place. */
	int reach = std::max(1, int(wish.soft / 2 / step));
	for (int pass = 0; pass < 2; pass++) {
		auto at = [&](int i) {
			if (i < 0) return wish.has_start ? z[0] + wish.start * step * i : 2 * z[0] - z[std::min(-i, last)];
			if (i > last) return wish.has_end ? z[last] + wish.end * step * (i - last) : 2 * z[last] - z[std::max(0, 2 * last - i)];
			return z[i];
		};
		std::vector<double> next(last + 1);
		for (int i = 0; i <= last; i++) {
			double sum = 0;
			for (int k = -reach; k <= reach; k++) sum += at(i + k);
			next[i] = sum / (2 * reach + 1);
		}
		z = next;
		for (auto a = fixed.begin(), b = std::next(a); b != fixed.end(); a = b++) {
			double da = a->second - next[a->first], db = b->second - next[b->first];
			for (int i = a->first; i <= b->first; i++) z[i] = next[i] + Lerp(da, db, double(i - a->first) / (b->first - a->first));
		}
	}
	for (auto &[i, value] : fixed) z[i] = value;
	return z;
}

} // namespace rv

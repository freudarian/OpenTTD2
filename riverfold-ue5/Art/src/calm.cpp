// Riverfold: trees for slower computers. The crown of the full tree becomes one soft body with a few leaves on it, so a wood keeps its shapes and colours.
#include "kit.h"
#include <array>
#include <map>

namespace rv::art {

/** `coarse`: how much larger the pieces of the crown are than usual. */
static Shape Calm(int index, double coarse)
{
	const Shape full = MakePiece(index);
	struct Tuft { V3 at, rgb; double area; };
	std::vector<Tuft> leaves;
	auto same = [](V3 a, V3 b) { return a.x == b.x && a.y == b.y && a.z == b.z; };
	const auto &all = full.triangles;
	V3 low{1e9, 1e9, 1e9}, high{-1e9, -1e9, -1e9};
	for (const Triangle &t : all) if (t.paint.surface == Surface::Leaf) {
		const V3 at = (t.p[0] + t.p[1] + t.p[2]) * (1. / 3);
		leaves.push_back({at, t.paint.rgb, Len(Cross(t.p[1] - t.p[0], t.p[2] - t.p[0])) / 2});
		low = {std::min(low.x, at.x), std::min(low.y, at.y), std::min(low.z, at.z)}; high = {std::max(high.x, at.x), std::max(high.y, at.y), std::max(high.z, at.z)};
	}
	if (leaves.size() < 5000) return LightTree(index);

	/* How much green there is around each point of a grid. */
	const double cell = std::clamp((high.z - low.z) / 19, .11, .42) * coarse;
	constexpr int EDGE = 3;
	const int nx = int((high.x - low.x) / cell) + 2 * EDGE + 1, ny = int((high.y - low.y) / cell) + 2 * EDGE + 1, nz = int((high.z - low.z) / cell) + 2 * EDGE + 1;
	struct Green { double much = 0; V3 rgb{}; };
	std::vector<Green> grid(static_cast<size_t>(nx) * ny * nz);
	auto at = [&](int x, int y, int z) -> Green & { return grid[(static_cast<size_t>(z) * ny + y) * nx + x]; };
	auto place = [&](V3 p) { return V3{(p.x - low.x) / cell + EDGE, (p.y - low.y) / cell + EDGE, (p.z - low.z) / cell + EDGE}; };
	for (const Tuft &l : leaves) {
		const V3 p = place(l.at); const int x0 = int(p.x), y0 = int(p.y), z0 = int(p.z);
		for (int z = z0 - 1; z <= z0 + 2; z++) for (int y = y0 - 1; y <= y0 + 2; y++) for (int x = x0 - 1; x <= x0 + 2; x++) {
			const double d = Len(V3{x - p.x, y - p.y, z - p.z}), w = std::max(0., 1 - d / 1.7) * l.area;
			Green &g = at(x, y, z); g.much += w; g.rgb = g.rgb + l.rgb * w;
		}
	}
	auto much = [&](V3 q) {
		const V3 p = place(q); const int x = int(std::floor(p.x)), y = int(std::floor(p.y)), z = int(std::floor(p.z));
		if (x < 0 || y < 0 || z < 0 || x + 1 >= nx || y + 1 >= ny || z + 1 >= nz) return 0.;
		double sum = 0; for (int k = 0; k < 8; k++) sum += at(x + (k & 1), y + (k >> 1 & 1), z + (k >> 2)).much * (k & 1 ? p.x - x : x + 1 - p.x) * (k >> 1 & 1 ? p.y - y : y + 1 - p.y) * (k >> 2 ? p.z - z : z + 1 - p.z);
		return sum;
	};
	std::vector<double> usual; for (const Tuft &l : leaves) usual.push_back(much(l.at));
	std::nth_element(usual.begin(), usual.begin() + usual.size() / 2, usual.end());
	const double skin = usual[usual.size() / 2] * .5;

	/* The surface: one point in each cell that it goes through, and a square across each edge. */
	Shape s;
	Random r(1733 + index);
	std::map<int, int> point; std::vector<V3> p, n;
	for (int z = 0; z + 1 < nz; z++) for (int y = 0; y + 1 < ny; y++) for (int x = 0; x + 1 < nx; x++) {
		V3 sum{}; int cuts = 0;
		for (int a = 0; a < 8; a++) for (int bit : {1, 2, 4}) if (!(a & bit)) {
			const int b = a | bit; const double u = at(x + (a & 1), y + (a >> 1 & 1), z + (a >> 2)).much - skin, v = at(x + (b & 1), y + (b >> 1 & 1), z + (b >> 2)).much - skin;
			if ((u > 0) == (v > 0)) continue;
			const V3 from{double(a & 1), double(a >> 1 & 1), double(a >> 2)}, to{double(b & 1), double(b >> 1 & 1), double(b >> 2)};
			sum = sum + Mix(from, to, u / (u - v)); cuts++;
		}
		if (!cuts) continue;
		sum = sum * (1. / cuts);
		point[(z * ny + y) * nx + x] = int(p.size());
		p.push_back({low.x + (x + sum.x - EDGE) * cell, low.y + (y + sum.y - EDGE) * cell, low.z + (z + sum.z - EDGE) * cell});
	}
	std::vector<std::array<int, 3>> sides;
	auto across = [&](int a, int b, int c, int d, bool out) { if (!out) std::swap(b, d); sides.push_back({a, b, c}); sides.push_back({a, c, d}); };
	auto id = [&](int x, int y, int z) { return point[(z * ny + y) * nx + x]; };
	for (int z = 1; z + 1 < nz; z++) for (int y = 1; y + 1 < ny; y++) for (int x = 1; x + 1 < nx; x++) {
		const bool in = at(x, y, z).much > skin;
		if (in != (at(x + 1, y, z).much > skin)) across(id(x, y - 1, z - 1), id(x, y, z - 1), id(x, y, z), id(x, y - 1, z), in);
		if (in != (at(x, y + 1, z).much > skin)) across(id(x - 1, y, z - 1), id(x - 1, y, z), id(x, y, z), id(x, y, z - 1), in);
		if (in != (at(x, y, z + 1).much > skin)) across(id(x - 1, y - 1, z), id(x, y - 1, z), id(x, y, z), id(x - 1, y, z), in);
	}
	if (sides.size() > 3800 && coarse < 4) return Calm(index, coarse * 1.2);
	n.assign(p.size(), {});
	for (const auto &t : sides) { const V3 m = Cross(p[t[1]] - p[t[0]], p[t[2]] - p[t[0]]); for (int k : t) n[k] = n[k] + m; }
	for (V3 &m : n) m = Len(m) > 1e-12 ? Norm(m) : V3{0, 0, 1};
	/* Dents and bumps, as of tufts of leaves; what hangs has them from top to bottom. */
	const bool hangs = index == TreePiece(Wild::Willow, false, false, 1) || index == TreePiece(Wild::Willow, true, false, 1) || index == TreePiece(Wild::Birch, false, false, 1) || index == TreePiece(Wild::Birch, true, false, 1);
	double strand[46]; for (double &one : strand) one = r.Around(1);
	std::vector<double> bump;
	for (size_t i = 0; i < p.size(); i++) {
		bump.push_back(hangs ? strand[int((std::atan2(p[i].y, p[i].x) / (2 * Pi) + .5) * 45.99)] * .75 + r.Around(.25) : r.Around(1));
		p[i] = p[i] + n[i] * (bump[i] * .42 * cell);
	}
	auto colour = [&](V3 q) { const V3 g = place(q); const Green &is = at(std::clamp(int(g.x + .5), 0, nx - 1), std::clamp(int(g.y + .5), 0, ny - 1), std::clamp(int(g.z + .5), 0, nz - 1)); return is.much > 0 ? is.rgb * (1 / is.much) : leaves[0].rgb; };
	for (const auto &t : sides) {
		Triangle one; for (int k = 0; k < 3; k++) { one.p[k] = p[t[k]]; one.n[k] = n[t[k]]; }
		const V3 middle = (one.p[0] + one.p[1] + one.p[2]) * (1. / 3);
		/* Darker below and in the dents, where a real crown shades itself. */
		one.paint = Made(Surface::Leaf, 0xFFFFFF, .8); one.paint.rgb = colour(middle) * ((.66 + .16 * Norm(one.n[0] + one.n[1] + one.n[2]).z) * (1 + .3 * (bump[t[0]] + bump[t[1]] + bump[t[2]]) / 1.7));
		s.triangles.push_back(one);
	}
	/* The wood that the crown doesn't hide. */
	for (const Triangle &t : all) {
		if (t.paint.surface == Surface::Leaf || much((t.p[0] + t.p[1] + t.p[2]) * (1. / 3)) > skin * 1.1) continue;
		const double longest = std::max({Len(t.p[1] - t.p[0]), Len(t.p[2] - t.p[1]), Len(t.p[0] - t.p[2])});
		if (Len(Cross(t.p[1] - t.p[0], t.p[2] - t.p[0])) > .045 * longest) s.triangles.push_back(t); // Thin twigs go.
	}
	/* The outermost leaves, larger, so that the outline stays that of leaves. */
	std::vector<std::pair<double, size_t>> outer;
	for (size_t i = 0; i + 1 < all.size(); i++) if (all[i].paint.surface == Surface::Leaf && all[i + 1].paint.surface == Surface::Leaf && same(all[i].p[0], all[i + 1].p[0])) { outer.push_back({much(Mix(all[i].p[0], all[i].p[2], .5)), i}); i++; }
	std::sort(outer.begin(), outer.end());
	outer.resize(outer.size() * 2 / 5);
	for (int k = 0; k < 420 && !outer.empty(); k++) {
		const size_t i = outer[r.Below(int(outer.size()))].second;
		const V3 middle = Mix(all[i].p[0], all[i].p[2], .5);
		for (int j = 0; j < 2; j++) { s.triangles.push_back(all[i + j]); for (V3 &q : s.triangles.back().p) q = middle + (q - middle) * 2.4; }
	}
	return s;
}

Shape CalmTree(int index)
{
	const Shape light = LightTree(index);
	if (index == piece::CROP_GREEN || index == piece::CROP_RIPE || index == piece::ROSE_ARCH) return light; // Rows and arches must stay open.
	const Shape calm = Calm(index, 1);
	return calm.triangles.size() < light.triangles.size() ? calm : light;
}

} // namespace rv::art

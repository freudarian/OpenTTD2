/* Weighs the models without Unreal: triangles, and the blocks of 8 x 8 x 8 bytes that the light needs for each (its distance field).
 * weigh [HARD LEAVES]: as the assets are made, or with these scales instead: 1.5 and .6 are those before version 40. One line for each piece, with the simpler models of plants.
 * An estimate: the engine keeps .2 steps for each centimetre, times the scale, at most 128 (scale up to 1) or 256 along a side, and only blocks less than 4 steps from a surface. */
#include "rvart/street.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <thread>
#include <vector>

using namespace rv::art;

/** Whether a triangle comes into a box, by the 13 directions that can part them. */
static bool Meets(const V3 (&p)[3], V3 mid, double half)
{
	const V3 a = p[0] - mid, b = p[1] - mid, c = p[2] - mid, e[3] = {b - a, c - b, a - c}, axes[3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
	auto parted = [&](V3 n) {
		const double x = Dot(a, n), y = Dot(b, n), z = Dot(c, n), r = half * (std::abs(n.x) + std::abs(n.y) + std::abs(n.z));
		return std::min({x, y, z}) > r || std::max({x, y, z}) < -r;
	};
	for (const V3 n : axes) { if (parted(n)) return false; for (const V3 k : e) if (parted(Cross(n, k))) return false; }
	return !parted(Cross(e[0], e[1]));
}

struct Weight { long triangles = 0, blocks[3] = {}; double side = 0, step = 0; };

static Weight Weigh(const Shape &s, double scale)
{
	Weight w;
	if (s.triangles.empty()) return w;
	V3 lo = s.triangles[0].p[0], hi = lo;
	for (const Triangle &t : s.triangles) for (const V3 p : t.p) { lo = {std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z)}; hi = {std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z)}; }
	for (const Triangle &t : s.triangles) w.triangles += t.paint.surface == Surface::Leaf ? 2 : 1; // Both sides of a leaf.
	const V3 size = hi - lo;
	w.side = std::max({size.x, size.y, size.z});
	const int most = int(std::lround((scale <= 1 ? 128 : 256) / 7.0));
	for (int mip = 0; mip < 3; mip++)
	{
		/* The same step along all sides, as wide as the longest side asks for. */
		const double wish = .2 * 100 * scale / (1 << mip), step = std::max(1 / wish, w.side / (std::max(1, most >> mip) * 7.0)), block = step * 7;
		if (!mip) w.step = step;
		const int n[3] = {std::max(1, int(std::ceil(size.x / block))), std::max(1, int(std::ceil(size.y / block))), std::max(1, int(std::ceil(size.z / block)))};
		std::vector<bool> has(size_t(n[0]) * n[1] * n[2]);
		const double reach = block / 2 + step * 4;
		for (const Triangle &t : s.triangles)
		{
			int from[3], to[3];
			const double low[3] = {lo.x, lo.y, lo.z};
			for (int k = 0; k < 3; k++)
			{
				auto at = [k](V3 v) { return k == 0 ? v.x : k == 1 ? v.y : v.z; };
				from[k] = std::clamp(int((std::min({at(t.p[0]), at(t.p[1]), at(t.p[2])}) - step * 4 - low[k]) / block), 0, n[k] - 1);
				to[k] = std::clamp(int((std::max({at(t.p[0]), at(t.p[1]), at(t.p[2])}) + step * 4 - low[k]) / block), 0, n[k] - 1);
			}
			for (int z = from[2]; z <= to[2]; z++) for (int y = from[1]; y <= to[1]; y++) for (int x = from[0]; x <= to[0]; x++)
			{
				const size_t i = (size_t(z) * n[1] + y) * n[0] + x;
				if (!has[i] && Meets(t.p, lo + V3{(x + .5) * block, (y + .5) * block, (z + .5) * block}, reach)) has[i] = true;
			}
		}
		w.blocks[mip] = std::count(has.begin(), has.end(), true);
	}
	return w;
}

int main(int argc, char **argv)
{
	const double hard = argc > 1 ? atof(argv[1]) : 0, leaves = argc > 2 ? atof(argv[2]) : .6;
	std::vector<std::string> lines(piece::COUNT);
	std::vector<std::thread> threads;
	for (int k = 0; k < 4; k++) threads.emplace_back([&, k] {
		for (int i = k; i < piece::COUNT; i += 4)
		{
			const Piece piece = PieceAt(i);
			auto add = [&](const char *kind, const Shape &s) {
				const Weight w = Weigh(s, piece.leaves ? leaves : hard ? hard : LightScale(s));
				char text[300];
				snprintf(text, sizeof text, "%s%s %d %ld %ld %ld %ld %.2f %.1f\n", piece.name.c_str(), kind, int(piece.leaves), w.triangles, w.blocks[0], w.blocks[1], w.blocks[2], w.side, w.step * 100);
				lines[i] += text;
			};
			add("", MakePiece(i));
			if (piece.leaves) add("#Calm", CalmTree(i));
			if (SeasonalOf(i) > 0) { add("#Winter", WinterTree(i)); add("#WinterLight", LightWinterTree(i)); }
		}
	});
	for (std::thread &t : threads) t.join();
	printf("piece leaves triangles blocks half quarter side_m step_cm\n");
	for (const std::string &l : lines) fputs(l.c_str(), stdout);
}

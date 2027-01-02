// Whether the materials of the ground still give the same colours after a change, and how much work is left. Made and run by same.sh.
#include "shade.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <random>
#define OLD(t, n) extern t Old_##n
OLD(float, WeatherPicture)[128][128][4]; OLD(float, ShaderTime); OLD(float, WhichWorld); OLD(float, Autumn); OLD(float, Bare); OLD(float, GrassNow); OLD(long, Hashes); OLD(float, AllLand);
Shaded Old_Shade(Look look, const Point p[3], const float cam[3]);
extern float Autumn, Bare, GrassNow; extern long Hashes;
int main()
{
	std::mt19937 r(7); std::uniform_real_distribution<float> u(0, 1);
	const struct { Look look; const char *name; } looks[] = {{LAND, "land"}, {WATER, "water"}, {VERGE, "verge"}};
	/* How far away: for the land from the low flight, most of the picture is 300 m to 3 km away. */
	const struct { const char *name; float from, to; } far[] = {{"0 to 70 m", 2, 70}, {"70 to 300 m", 70, 300}, {"300 to 900 m", 300, 900}, {"900 m to 3 km", 900, 3000}, {"3 to 12 km", 3000, 12000}};
	int bad = 0;
	for (const auto &l : looks) for (const auto &f : far) {
		double worst = 0; long before = 0, after = 0, all = 0; const int n = 40000;
		for (int i = 0; i < n; i++) {
			WhichWorld = Old_WhichWorld = float(i % 4); Autumn = Old_Autumn = i % 3 == 1 ? u(r) : 0; Bare = Old_Bare = i % 3 == 2 ? u(r) : 0; GrassNow = Old_GrassNow = i % 3 ? -std::max(Autumn * .55f, Bare) : i % 2 ? u(r) : 0;
			const float white = i % 5 == 4 ? u(r) : 0;
			for (int y = 0; y < 2; y++) for (int x = 0; x < 2; x++) (void)0;
			if (i % 500 == 0 || i % 5 >= 3) for (auto &row : WeatherPicture) { for (auto &c : row) { for (float &v : c) v = white; c[2] = 1; } /* Blue 1: no snow line, or everything is white and equal. */ if (i % 500) break; }
			std::memcpy(Old_WeatherPicture, WeatherPicture, i % 500 ? sizeof WeatherPicture[0] : sizeof WeatherPicture);
			const float d = f.from + (f.to - f.from) * u(r), turn = 6.283f * u(r), lean = .05f + .9f * u(r), high = d * lean, flat = d * std::sqrt(1 - lean * lean);
			const float x = (u(r) - .5f) * 30000, y = (u(r) - .5f) * 30000, z = u(r) < .5f ? u(r) * 120 : u(r) * 500 - 5;
			const float cam[3] = {(x + std::cos(turn) * flat) * 100, (y + std::sin(turn) * flat) * 100, (z + high) * 100};
			Point p[3]{}; Point &q = p[0]; q.at[0] = x * 100; q.at[1] = y * 100; q.at[2] = z * 100;
			const float s = u(r) < .7f ? .1f * u(r) : u(r); q.n[0] = s; q.n[1] = 0; q.n[2] = std::sqrt(1 - s * s);
			/* Most land is one or two things at once, and the rest zero. */
			auto some = [&](float often) { return u(r) < often ? u(r) : 0.f; };
			q.colour[0] = some(.35f); q.colour[1] = some(.35f); q.colour[2] = some(.1f); q.colour[3] = some(.1f); q.uv0[0] = some(.1f); q.uv0[1] = some(.1f); q.uv1[0] = some(.1f); q.uv1[1] = some(.1f); q.uv2[0] = some(.1f); q.uv2[1] = some(.1f);
			p[1] = p[2] = q; const float pixel = d * .0008f * 100; p[1].at[0] += pixel; p[2].at[1] += pixel / std::max(.1f, lean);
			long at = Hashes, old = Old_Hashes; AllLand = 0;
			const Shaded a = Shade(l.look, p, cam), b = Old_Shade(l.look, p, cam); after += Hashes - at; before += Old_Hashes - old;
			at = Hashes; AllLand = 1; const Shaded c = Shade(l.look, p, cam); all += Hashes - at;
			for (const Shaded *w : {&a, &c}) for (int k = 0; k < int(sizeof(Shaded) / sizeof(float)); k++) { const double e = std::fabs(reinterpret_cast<const float *>(w)[k] - reinterpret_cast<const float *>(&b)[k]); if (!(e <= worst)) worst = e; }
		}
		if (!(worst < 1e-3)) bad++;
		std::printf("%-6s %-14s largest difference %.6f; random numbers in a pixel: before %5.0f, now %5.0f, with everything %5.0f\n", l.name, f.name, worst, before / 3. / n, after / 3. / n, all / 3. / n);
	}
	std::printf(bad ? "NOT THE SAME\n" : "The colours are the same.\n");
	return bad > 0;
}

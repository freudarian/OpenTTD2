// Riverfold: writes the pieces and the sample street to a file, to look at them without the engine.
#include "rvart/street.h"
#include <cstdio>
#include <cstdlib>
#include <set>

using namespace rv::art;

static void Put(FILE *f, std::initializer_list<double> all) { for (double v : all) { const float x = static_cast<float>(v); std::fwrite(&x, 4, 1, f); } }
static void Number(FILE *f, int v) { std::fwrite(&v, 4, 1, f); }

int main(int argc, char **argv)
{
	const char *path = argc > 1 ? argv[1] : "street.bin";
	const int houses = argc > 2 ? std::atoi(argv[2]) : 5;
	const uint64_t seed = argc > 3 ? std::strtoull(argv[3], nullptr, 10) : 7;
	/* Without houses, a bit of wild land. */
	const std::vector<Placement> street = houses > 0 ? SampleStreet(houses, seed) : SampleWoods(seed);
	std::set<int> used;
	for (const Placement &p : street) used.insert(p.piece);
	FILE *f = std::fopen(path, "wb");
	if (f == nullptr) return 1;
	Number(f, static_cast<int>(used.size()));
	for (int i : used) {
		const Shape s = MakePiece(i);
		Number(f, i);
		Number(f, static_cast<int>(s.triangles.size()));
		for (const Triangle &t : s.triangles) {
			for (int k = 0; k < 3; k++) Put(f, {t.p[k].x, t.p[k].y, t.p[k].z, t.n[k].x, t.n[k].y, t.n[k].z});
			Put(f, {t.paint.rgb.x, t.paint.rgb.y, t.paint.rgb.z, t.paint.rough, static_cast<double>(t.paint.surface), t.paint.tinted ? 1.0 : 0.0});
		}
	}
	Number(f, static_cast<int>(street.size()));
	for (const Placement &p : street) {
		Number(f, p.piece);
		for (V3 v : {p.frame.o, p.frame.x * p.scale, p.frame.y * p.scale, p.frame.z * p.scale, p.tint}) Put(f, {v.x, v.y, v.z});
	}
	for (int i = 0; i <= 160; i++) for (int k = 0; k <= 160; k++) Put(f, {SampleGround(-60 + i * .75, -30 + k * .75)});
	std::fclose(f);
	return 0;
}

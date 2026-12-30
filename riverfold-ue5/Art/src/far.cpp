// Riverfold: joins the pieces of a town into one simple shape for far away. The simple shapes come from tools/bake_far.cpp.
#include "rvart/far.h"
#include <algorithm>

namespace rv::art {

extern const int16_t FAR_DATA[];
extern const int FAR_SIZE;

namespace {

/** One flat side. Colours are in linear light: `tinted` is multiplied by the colour of the instance, and `plain` is added. */
struct Face { V3 plain, tinted, centre; double rough; Surface surface; bool round; std::vector<V3> corners; };

struct Simple { std::vector<Face> faces; bool town = true; };

const std::vector<Simple> &Faces()
{
	static const std::vector<Simple> all = [] {
		std::vector<Simple> out(piece::COUNT);
		const int16_t *at = FAR_DATA, *end = FAR_DATA + FAR_SIZE;
		auto next = [&] { return static_cast<int>(*at++); };
		auto three = [&](double unit) { V3 v; v.x = next() * unit; v.y = next() * unit; v.z = next() * unit; return v; };
		if (at == end || next() != piece::COUNT % 32768) return out; // The numbers of the pieces have changed since: everything stays as it is near by.
		while (at < end) {
			const int number = next(), index = number % 8192, faces = next();
			if (index >= 0 && index < piece::COUNT) out[index].town = number < 8192;
			for (int i = 0; i < faces; i++) {
				Face f;
				f.surface = static_cast<Surface>(next());
				f.rough = next() * .01;
				f.round = next() != 0;
				f.plain = three(1e-4);
				f.tinted = three(1e-4);
				if (f.round) f.centre = three(.01);
				const int corners = next();
				for (int k = 0; k < corners; k++) f.corners.push_back(three(.01));
				if (index >= 0 && index < piece::COUNT) out[index].faces.push_back(std::move(f));
			}
		}
		return out;
	}();
	return all;
}

} // namespace

bool HasFar(int piece) { return piece >= 0 && piece < piece::COUNT && !Faces()[piece].faces.empty(); }
bool InTown(int piece) { return piece >= 0 && piece < piece::COUNT && Faces()[piece].town; }

FarTown JoinFar(std::span<const Placement> all, const FarArt &art)
{
	FarTown out;
	const auto &faces = Faces();
	for (const Placement &p : all) {
		if (p.piece < 0 || p.piece >= piece::COUNT) continue;
		const int detail = DetailOf(p.piece);
		const std::vector<Face> &own = faces[p.piece].faces;
		if (own.empty()) { if (detail <= 1) out.rest.push_back(p); continue; }
		if (detail > 1 && !art.openings) continue;
		const V3 size = p.stretch * p.scale;
		if (art.smallest > 0) {
			V3 low{1e9, 1e9, 1e9}, high = -low;
			for (const Face &f : own) for (V3 c : f.corners) { low = {std::min(low.x, c.x), std::min(low.y, c.y), std::min(low.z, c.z)}; high = {std::max(high.x, c.x), std::max(high.y, c.y), std::max(high.z, c.z)}; }
			if (std::max({(high.x - low.x) * size.x, (high.y - low.y) * size.y, (high.z - low.z) * size.z}) < art.smallest) continue;
		}
		auto place = [&](V3 v) { return p.frame.At({v.x * size.x, v.y * size.y, v.z * size.z}) - art.origin; };
		for (const Face &f : own) {
			Paint paint;
			paint.surface = f.surface;
			paint.rough = f.rough;
			paint.rgb = f.plain + V3{f.tinted.x * p.tint.x, f.tinted.y * p.tint.y, f.tinted.z * p.tint.z};
			const V3 a = place(f.corners[0]), middle = place(f.centre);
			for (size_t i = 1; i + 1 < f.corners.size(); i++) {
				const V3 b = place(f.corners[i]), c = place(f.corners[i + 1]);
				if (Len(Cross(b - a, c - a)) < 1e-4) continue;
				if (f.round) out.shape.Tri(a, b, c, Norm(a - middle), Norm(b - middle), Norm(c - middle), paint); else out.shape.Tri(a, b, c, paint);
			}
		}
	}
	return out;
}

} // namespace rv::art

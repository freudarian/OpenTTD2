// Riverfold: pictures of vehicles in windows.
#include "rvui/ride.h"
#include "rvui/shelf.h"
#include "rv/traffic.h"
#include "rv/train.h"
#include <algorithm>
#include <cmath>

namespace rvui {

using namespace rv;

std::string RideFile(const Catalog &goods, const Ride &ride)
{
	const int32_t n = DrawnAs(goods, ride.kind, ride.model);
	const char *kind = ride.kind == Good::Train ? "Train" : ride.kind == Good::Road ? "Road" : ride.kind == Good::Ship ? "Ship" : "Plane";
	/* Trains that are the same in all worlds are dressed there. */
	const bool dressed = ride.toy && ride.kind == Good::Train && ride.model >= 0 && size_t(ride.model) < TrainModels().size() && SpecOf(TrainModels()[size_t(ride.model)].needs).like >= Rail::Electric;
	return kind + std::to_string(n) + (dressed ? "Toy" : "");
}

static float Light(uint8_t v) { static const std::array<float, 256> all = [] { std::array<float, 256> a{}; for (int i = 0; i < 256; i++) { const double c = i / 255.0; a[size_t(i)] = float(c < .04045 ? c / 12.92 : std::pow((c + .055) / 1.055, 2.4)); } return a; }(); return all[v]; }
static uint8_t Shown(float v)
{
	v = std::clamp(v, 0.f, 1.f);
	return uint8_t(std::lround((v < .0031308f ? v * 12.92f : 1.055f * std::pow(v, 1 / 2.4f) - .055f) * 255));
}

std::vector<uint8_t> DyeRide(std::span<const uint8_t> layers, const std::array<std::array<float, 3>, 2> &paint)
{
	constexpr size_t ONE = size_t(RIDE_WIDE) * RIDE_HIGH * 4;
	if (layers.size() != ONE * 3) return {};
	std::vector<uint8_t> out(layers.begin(), layers.begin() + ONE);
	for (size_t i = 0; i < ONE; i += 4) for (size_t k = 0; k < 3; k++) {
		float add = 0;
		for (size_t m = 0; m < 2; m++) if (const uint8_t v = layers[ONE * (m + 1) + i + k]) add += Light(v) * paint[m][k];
		if (add > 0) out[i + k] = Shown(Light(out[i + k]) + add);
	}
	return out;
}

int ShrinkRide(std::vector<uint8_t> &picture, int wide)
{
	int w = RIDE_WIDE, h = RIDE_HIGH;
	if (picture.size() != size_t(w) * size_t(h) * 4) return 0;
	for (; wide > 0 && w >= 2 * wide && h % 2 == 0; w /= 2, h /= 2) for (int y = 0; y < h / 2; y++) for (int x = 0; x < w / 2; x++) {
		int sum[3] = {}, solid = 0;
		for (int k = 0; k < 4; k++) {
			const uint8_t *from = &picture[size_t((y * 2 + k / 2) * w + x * 2 + k % 2) * 4];
			for (int c = 0; c < 3; c++) sum[c] += from[c] * from[3]; // What nobody sees gives no colour.
			solid += from[3];
		}
		uint8_t *to = &picture[size_t(y * (w / 2) + x) * 4];
		for (int c = 0; c < 3; c++) to[c] = uint8_t(sum[c] / std::max(solid, 1));
		to[3] = uint8_t(solid / 4);
	}
	picture.resize(size_t(w) * size_t(h) * 4);
	return w;
}

std::vector<uint8_t> DrawRide(const OwnModel &model, std::span<const Skinned> pictures, bool flies)
{
	constexpr int FINE = 3, W = RIDE_WIDE * FINE, H = RIDE_HIGH * FINE;
	struct V { double x, y, z; };
	const auto dot = [](V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; };
	/* Here y is the right side. */
	const double turn = (flies ? 40 : 62) * .017453292519943, tilt = (flies ? 28 : 17) * .017453292519943;
	const V back{std::cos(turn) * std::cos(tilt), -std::sin(turn) * std::cos(tilt), std::sin(tilt)}, right{-std::sin(turn), -std::cos(turn), 0};
	const V up{-std::cos(turn) * std::sin(tilt), std::sin(turn) * std::sin(tilt), std::cos(tilt)};
	V sun{std::cos(turn) * .45 - right.x * .62, -std::sin(turn) * .45 - right.y * .62, .95};
	{ const double l = std::sqrt(dot(sun, sun)); sun = {sun.x / l, sun.y / l, sun.z / l}; }

	struct Copy { const std::vector<OwnPart> *parts; V at; };
	std::vector<Copy> all{{&model.parts, {}}};
	for (const OwnModel::Wheel &w : model.wheels) if (w.shape >= 0 && size_t(w.shape) < model.turning.size()) all.push_back({&model.turning[size_t(w.shape)], {w.at[0], w.at[1], w.at[2]}});
	double low[2] = {1e9, 1e9}, high[2] = {-1e9, -1e9};
	for (const Copy &c : all) for (const OwnPart &p : *c.parts) for (const OwnPart::Point &q : p.points) {
		const V v{q.p[0] + c.at.x, q.p[1] + c.at.y, q.p[2] + c.at.z};
		const double at[2] = {dot(v, right), dot(v, up)};
		for (int k = 0; k < 2; k++) { low[k] = std::min(low[k], at[k]); high[k] = std::max(high[k], at[k]); }
	}
	if (!(high[0] > low[0]) || !(high[1] > low[1])) return {};
	const double scale = std::min(W / (high[0] - low[0]), H / (high[1] - low[1])) / 1.04;

	struct Dot { float far = -1e30f, base[3] = {}, more[2][3] = {}; };
	std::vector<Dot> seen(size_t(W) * H);
	for (const Copy &c : all) for (const OwnPart &p : *c.parts) {
		const Skinned *skin = p.picture >= 0 && size_t(p.picture) < pictures.size() && pictures[size_t(p.picture)].bgra ? &pictures[size_t(p.picture)] : nullptr;
		for (size_t i = 0; i + 2 < p.corners.size(); i += 3) {
			const OwnPart::Point *q[3];
			double x[3], y[3], z[3];
			for (size_t k = 0; k < 3; k++) {
				q[k] = &p.points[p.corners[i + k]];
				const V v{q[k]->p[0] + c.at.x, q[k]->p[1] + c.at.y, q[k]->p[2] + c.at.z};
				x[k] = W / 2.0 + (dot(v, right) - (low[0] + high[0]) / 2) * scale; y[k] = H / 2.0 - (dot(v, up) - (low[1] + high[1]) / 2) * scale; z[k] = dot(v, back);
			}
			const double area = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]);
			if (!(area > 1e-9)) continue; // The game does not show a back either.
			const int x0 = std::max(0, int(std::min({x[0], x[1], x[2]}))), x1 = std::min(W - 1, int(std::max({x[0], x[1], x[2]}))), y0 = std::max(0, int(std::min({y[0], y[1], y[2]}))), y1 = std::min(H - 1, int(std::max({y[0], y[1], y[2]})));
			for (int py = y0; py <= y1; py++) for (int px = x0; px <= x1; px++) {
				double b[3];
				b[1] = ((px + .5 - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (py + .5 - y[0])) / area;
				b[2] = ((x[1] - x[0]) * (py + .5 - y[0]) - (px + .5 - x[0]) * (y[1] - y[0])) / area;
				b[0] = 1 - b[1] - b[2];
				if (b[0] < 0 || b[1] < 0 || b[2] < 0) continue;
				Dot &d = seen[size_t(py) * W + size_t(px)];
				const float far = float(b[0] * z[0] + b[1] * z[1] + b[2] * z[2]);
				if (far <= d.far) continue;
				d.far = far;
				const auto mix = [&](auto &&of) { return b[0] * of(*q[0]) + b[1] * of(*q[1]) + b[2] * of(*q[2]); };
				V n{mix([](const auto &o) { return double(o.n[0]); }), mix([](const auto &o) { return double(o.n[1]); }), mix([](const auto &o) { return double(o.n[2]); })};
				const double l = std::max(1e-6, std::sqrt(dot(n, n)));
				const double kind = mix([](const auto &o) { return double(o.kind); });
				/* shortcut: no shadows and no reflections but a little sky on glass. Use the models of Unreal if somebody misses them. */
				const double sunny = std::max(0.0, dot(n, sun) / l) * 1.12, sky = .62 + .24 * n.z / l, gloss = kind < -1.5 ? .05 + .10 * std::max(0.0, n.z / l + .3) : 0;
				constexpr double SUN[3] = {1, .96, .90}, SKY[3] = {.66, .78, .95};
				float skinned[3] = {1, 1, 1};
				if (skin) {
					const double u = mix([](const auto &o) { return double(o.uv[0]); }), v = mix([](const auto &o) { return double(o.uv[1]); });
					const int tx = std::clamp(int((u - std::floor(u)) * skin->wide), 0, skin->wide - 1), ty = std::clamp(int((v - std::floor(v)) * skin->high), 0, skin->high - 1);
					const uint8_t *t = skin->bgra + (size_t(ty) * size_t(skin->wide) + size_t(tx)) * 4;
					for (int k = 0; k < 3; k++) skinned[k] = Light(t[2 - k]);
				}
				for (int k = 0; k < 3; k++) {
					const float rgb = float(mix([&](const auto &o) { return double(o.rgb[k]); })) * skinned[k];
					const float lit = rgb * float(kind < -.5 && kind > -1.5 ? 1.2 : SUN[k] * sunny + SKY[k] * sky);
					d.base[k] = kind > .5 ? 0 : lit + float(gloss * SKY[k]); d.more[0][k] = kind > .5 && kind < 1.5 ? lit : 0; d.more[1][k] = kind >= 1.5 ? lit : 0;
				}
			}
		}
	}
	constexpr size_t ONE = size_t(RIDE_WIDE) * RIDE_HIGH * 4;
	std::vector<uint8_t> out(ONE * 3, 0);
	for (int y = 0; y < RIDE_HIGH; y++) for (int x = 0; x < RIDE_WIDE; x++) {
		float base[3] = {}, more[2][3] = {};
		int there = 0;
		for (int k = 0; k < FINE * FINE; k++) {
			const Dot &d = seen[size_t(y * FINE + k / FINE) * W + size_t(x * FINE + k % FINE)];
			if (d.far < -1e29f) continue;
			there++;
			for (int i = 0; i < 3; i++) { base[i] += d.base[i]; for (int m = 0; m < 2; m++) more[m][i] += d.more[m][i]; }
		}
		if (!there) continue;
		uint8_t *to = &out[(size_t(y) * RIDE_WIDE + size_t(x)) * 4];
		for (int i = 0; i < 3; i++) { to[i] = Shown(base[i] / float(there)); for (size_t m = 0; m < 2; m++) to[ONE * (m + 1) + size_t(i)] = Shown(more[m][i] / float(there)); }
		to[3] = uint8_t(255 * there / (FINE * FINE)); to[ONE + 3] = to[ONE * 2 + 3] = 255;
	}
	return out;
}

} // namespace rvui

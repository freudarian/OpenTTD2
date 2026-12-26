// Riverfold: rules that put the pieces of trains on the track.
#include "rvart/train.h"
#include <algorithm>

namespace rv::art {

namespace {

/* The locomotive. Its models use the same numbers. */
constexpr double WHEEL = .80, SMALL = .48, CRANK = .32, ROD = 2.5, STEP = 1.9;
constexpr double BOGIE_WHEEL = .46, BOGIE_HALF = 1.1;

struct Load { int piece = -1; double low = 0, high = 0; }; ///< Heights of an almost empty and of a full wagon.
Load LoadOf(Car car)
{
	switch (car) {
		case Car::Coal: return {piece::LOAD_LUMPS, 1.62, 2.72};
		case Car::Grain: return {piece::LOAD_GRAIN, 1.62, 2.92};
		default: return {};
	}
}

Frame Around(const Frame &f) { Frame g = f; g.x = -f.x; g.y = -f.y; return g; }

} // namespace

CarSize SizeOf(Car car)
{
	switch (car) {
		case Car::Kestrel: return {12.3, 3.9};
		case Car::Coach: return {18.7, 6.1};
		case Car::Coal: return {10.4, 2.9};
		default: return {11.6, 3.5};
	}
}

Frame BodyOf(const CarArt &car, const Frame &front, const Frame &back)
{
	Frame f;
	f.o = (front.o + back.o) * .5;
	f.x = Norm(front.o - back.o);
	const V3 up = front.z + back.z;
	f.z = Norm(up - f.x * Dot(up, f.x));
	f.y = Cross(f.z, f.x);
	return car.turned ? Around(f) : f;
}

void PoseCar(const CarArt &car, const Frame &front, const Frame &back, double travelled, std::vector<Placement> &out)
{
	const Frame body = BodyOf(car, front, back);
	const Frame ends[] = {car.turned ? Around(back) : front, car.turned ? Around(front) : back};
	const double gone = car.turned ? -travelled : travelled;
	auto add = [&](int piece, const Frame &f, V3 tint) { out.push_back({piece, f, 1, tint, {1, 1, 1}}); };
	if (car.car == Car::Kestrel) {
		add(piece::KESTREL, body, car.company);
		add(piece::KESTREL_COAL, body, Rgb(0x2A2B2E));
		for (const Frame &end : ends) add(piece::KESTREL_AXLE_SMALL, end.Moved({0, 0, SMALL}).Tipped(std::fmod(gone / SMALL, 2 * Pi)), car.company);
		const double turn = std::fmod(gone / WHEEL, 2 * Pi);
		for (int i = -1; i <= 1; i++) add(piece::KESTREL_AXLE, body.Moved({i * STEP, 0, WHEEL}).Tipped(turn), car.company);
		for (int side = 0; side < 2; side++) {
			/* The cranks on the two sides stand a quarter apart, so that the engine can always start. */
			const double a = turn + (side == 0 ? 0 : Pi / 2), px = CRANK * std::sin(a), pz = CRANK * std::cos(a), cross = px + std::sqrt(ROD * ROD - pz * pz);
			const Frame f = side == 0 ? body : Around(body);
			const double k = side == 0 ? 1 : -1; // The pieces for the right side are the same ones, turned around.
			add(piece::KESTREL_COUPLING, f.Moved({k * px, 0, WHEEL + pz}), car.company);
			/* These two have a front and a back, so they are mirrored in their models: they fit on both sides. */
			add(piece::KESTREL_ROD, body.Moved({px, k * 1.08, WHEEL + pz}).Tipped(std::asin(pz / ROD)), car.company);
			add(piece::KESTREL_PISTON, body.Moved({cross, k * 1.20, WHEEL}), car.company);
		}
		return;
	}
	add(car.car == Car::Coach ? piece::COACH : car.car == Car::Coal ? piece::COAL_WAGON : piece::GRAIN_WAGON, body, car.company);
	for (const Frame &end : ends) {
		add(piece::BOGIE, end, car.company);
		for (double x : {BOGIE_HALF, -BOGIE_HALF}) add(piece::BOGIE_AXLE, end.Moved({x, 0, BOGIE_WHEEL}).Tipped(std::fmod(gone / BOGIE_WHEEL, 2 * Pi)), car.company);
	}
	const Load load = LoadOf(car.car);
	if (load.piece < 0) return;
	const double fill = std::clamp(car.fill, 0.0, 1.0);
	add(fill > .01 ? load.piece : -1, body.Moved({0, 0, load.low + (load.high - load.low) * fill}), car.goods);
	/* A heap grows on top as the wagon fills. */
	out.back().stretch.z = .35 + .65 * fill;
}

std::vector<CarMark> MarksOf(Car car)
{
	using Kind = CarMark::Kind;
	const double end = SizeOf(car).length / 2;
	std::vector<CarMark> out;
	auto lamps = [&](double y, double z) { for (double k : {1.0, -1.0}) for (Kind kind : {Kind::Front, Kind::Rear}) out.push_back({kind, {k * (end - .42), y, z}, {k, 0, 0}, .1}); };
	switch (car) {
		case Car::Kestrel:
			out.push_back({Kind::Smoke, {4.70, 0, 4.12}, {0, 0, 1}, .2});
			for (double y : {-1.2, 1.2}) out.push_back({Kind::Steam, {4.45, y, .55}, {.5, y, -.2}, .08});
			for (double y : {-.95, .95}) lamps(y, 1.62);
			out.push_back({Kind::Inside, {-3.0, 0, 2.9}, {0, 0, -1}, 1.2});
			break;
		case Car::Coach:
			for (double y : {-1.05, 1.05}) lamps(y, 1.75);
			for (double x : {-6.0, -2.0, 2.0, 6.0}) out.push_back({Kind::Inside, {x, 0, 2.9}, {0, 0, -1}, 2.5});
			break;
		default: for (double y : {-1.1, 1.1}) lamps(y, 1.36); break;
	}
	return out;
}

std::vector<Placement> SampleTrains(Shape &body)
{
	constexpr double RADIUS = 300;
	const Paint ballast = Made(Surface::Stone, 0x9C9182, .95), sleeper = Made(Surface::Wood, 0x6B5240, .9), steel = Made(Surface::Metal, 0x9A9590, .35);
	std::vector<Placement> out;
	for (int line = 0; line < 2; line++) {
		const double x0 = line * 5.5, r = RADIUS - x0;
		/* x along the track. */
		auto track = [=](double s) { const double a = s / r; Frame f; f.o = {x0 + r - r * std::cos(a), r * std::sin(a), .42}; f.x = {std::sin(a), std::cos(a), 0}; f.y = {-std::cos(a), std::sin(a), 0}; return f; };
		Random rnd(5);
		for (double s = -45; s < 110; s += 1) {
			const Frame a = track(s), b = track(s + 1);
			const double y[] = {-2.2, -1.45, 1.45, 2.2}, z[] = {-.45, -.17, -.17, -.45};
			for (int i = 0; i < 3; i++) body.Quad(a.At({0, y[i], z[i]}), b.At({0, y[i], z[i]}), b.At({0, y[i + 1], z[i + 1]}), a.At({0, y[i + 1], z[i + 1]}), ballast);
			for (double k : {-.75, .75}) { body.Beam(a.At({0, k, -.07}), b.At({.005, k, -.07}), a.y, .07, .14, steel, .012); body.Beam(a.At({0, k, -.13}), b.At({.005, k, -.13}), a.y, .14, .02, steel.Times(.6), .004); }
			for (int i = 0; i < 40; i++) { const double p = rnd.Unit(), q = rnd.Around(1.7), t = rnd.In(.03, .06); body.Box(a.At({p, q, -.19}) - V3{t, t, t}, a.At({p, q, -.17}) + V3{t, t, t * .8}, ballast.Times(rnd.In(.8, 1.15)), .02); }
		}
		for (double s = -45; s < 110; s += .62) { const Frame f = track(s); body.Beam(f.At({0, -1.25, -.17}), f.At({0, 1.25, -.17}), f.x, .25, .10, sleeper.Times(rnd.In(.85, 1.15)), .015); }
		std::vector<CarArt> train;
		const V3 green = Rgb(0x2F6B5E), red = Rgb(0xA8342E), corn = Rgb(0xE3B04B), coal = Rgb(0x2A2B2E);
		if (line == 0) { train.push_back({Car::Kestrel, green, coal, 0, false}); for (int i = 0; i < 3; i++) train.push_back({Car::Coach, green, coal, 0, i == 2}); }
		else {
			train.push_back({Car::Kestrel, red, coal, 0, false});
			for (double fill : {1.0, .5, 0.0}) train.push_back({Car::Coal, red, coal, fill, false});
			for (double fill : {1.0, .45, 0.0}) train.push_back({Car::Grain, red, corn, fill, false});
		}
		double head = line == 0 ? 52 : 48;
		const double travelled = line == 0 ? .9 : 2.1;
		for (const CarArt &c : train) {
			const CarSize size = SizeOf(c.car);
			const double mid = head - size.length / 2;
			PoseCar(c, track(mid + size.pivot), track(mid - size.pivot), travelled, out);
			head -= size.length;
		}
	}
	std::erase_if(out, [](const Placement &p) { return p.piece < 0; });
	return out;
}

} // namespace rv::art

// Riverfold: tests of the cameras: they never jerk, never stand in a hill or a house, and show something.
#include "look.h"
#include "rvui/camera.h"
#include "rvui/vehicles.h"

namespace rvui {

static double Angle(const Shot &a, const Shot &b)
{
	auto dir = [](const Shot &s) { const double x = s.at.x - s.eye.x, y = s.at.y - s.eye.y, z = s.at.z - s.eye.z, l = std::max(1e-9, std::sqrt(x * x + y * y + z * z)); return Vec3{x / l, y / l, z / l}; };
	const Vec3 p = dir(a), q = dir(b);
	return std::acos(std::clamp(p.x * q.x + p.y * q.y + p.z * q.z, -1.0, 1.0)) * 57.29578;
}
static double Far(Vec3 a, Vec3 b) { return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z)); }
static bool Real(const Shot &s) { return std::isfinite(s.eye.x + s.eye.y + s.eye.z + s.at.x + s.at.y + s.at.z + s.lens + s.dark); }
static double Land(const World &w, Vec3 p) { return std::max(w.land.Height(p.x, p.y), w.land.Water(p.x, p.y)); }

/** What a viewer would notice. */
struct Watch {
	std::optional<Shot> last;
	double step = 0, turn = 0, jerk = 0, low = 1e9, went = -1;
	int inside = 0, frames = 0;
	void See(const World &w, const Shot &s, double seconds)
	{
		frames++;
		low = std::min(low, s.eye.z - Land(w, s.eye));
		if (const BuildingPtr b = w.Here().buildings->At(s.eye.XY()); b && s.dark < 0.98 && s.eye.z < b->p.z + b->floors * 3.0) inside++;
		if (last && std::max(last->dark, s.dark) < 0.98) {
			const double now = Far(last->eye, s.eye) / seconds, t = Angle(*last, s) / seconds;
			step = std::max(step, now); turn = std::max(turn, t);
			if (went >= 0) { const double j = std::abs(now - went) / seconds; if (j > 150 && std::getenv("RV_WHY")) std::printf("     frame %d: %.1f after %.1f m/s, eye %.1f %.1f %.1f from %.1f %.1f %.1f, dark %.2f\n", frames, now, went, s.eye.x, s.eye.y, s.eye.z, last->eye.x, last->eye.y, last->eye.z, s.dark); jerk = std::max(jerk, j); }
			went = now;
		} else went = -1;
		last = s;
	}
	void Say(const char *what) const { std::printf("     %s: %d frames, at most %.0f m/s, %.0f degrees/s, change %.0f m/s2, lowest %.1f m, inside a house %d\n", what, frames, step, turn, jerk, low, inside); }
};
static constexpr double FRAME = 1 / 60.0;

static void TestTour()
{
	auto w = Busy(3);
	const uint8_t me = w->Money()->companies.begin()->first;
	const Parallel threads = Threads;
	for (uint8_t company : {uint8_t(0), me}) {
		Tour tour(7, company, !company); // Behind the menu it is calm.
		Watch watch;
		int scenes = 0, flights = 0, own = 0, vehicles = 0;
		double slowest = 0, all = 0;
		std::set<std::string> names;
		bool good = true, flying = false;
		for (int i = 0; i < 60 * 60 * 12; i++) {
			if (i % 3 == 0) { w->Step(&threads); w->changed.clear(); }
			const auto start = std::chrono::steady_clock::now();
			const Tour::Now now = tour.Step(FRAME, *w, (i % 3) / 3.0);
			const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
			slowest = std::max(slowest, ms); all += ms;
			good &= Real(now.shot);
			if (now.begins) { scenes++; names.insert(now.name); }
			(void)flights; (void)own; (void)vehicles; (void)flying;
			watch.See(*w, now.shot, FRAME);
		}
		watch.Say(company ? "own tour" : "tour");
		std::printf("     %d scenes with %d names, %.3f ms in a picture, at most %.2f\n", scenes, int(names.size()), all / watch.frames, slowest);
		Check(good, "every shot is real");
		Check(scenes >= 15 && names.size() >= 6, "there is always something else to see");
		Check(watch.low > 1.5, "never in the ground");
		Check(watch.inside == 0, "never inside a house");
		Check(watch.turn < 95, "never turns too fast");
		Check(watch.jerk < 160, "never jerks");
	}
	Tour skip(3);
	int begins = 0;
	for (int i = 0; i < 600; i++) { if (i == 300) skip.Skip(); begins += skip.Step(FRAME, *w).begins; }
	Check(begins == 2, "skip to the next scene");
	Tour from(3);
	Shot here;
	here.eye = {0, 0, 300}; here.at = {300, 0, 0};
	from.From(here);
	const Shot first = from.Step(FRAME, *w).shot;
	Check(Far(first.eye, here.eye) < 5 && first.dark < 0.1, "it begins where the player is");
}

static void TestChase()
{
	auto w = Busy(3);
	const Parallel threads = Threads;
	std::vector<Subject> all;
	auto add = [&](Kind kind, const auto &list) { int n = 0; for (auto &[id, u] : list) if (u.speed > 1 && n++ < 3) all.push_back({uint8_t(kind), id, {}, 80}); };
	add(Kind::Train, w->Rail()->trains); add(Kind::Road, w->Roads()->vehicles); add(Kind::Ship, w->Fleet()->ships); add(Kind::Plane, w->Air()->planes);
	std::vector<std::array<Chaser, size_t(Way::COUNT)>> cameras(all.size());
	std::vector<std::array<Watch, size_t(Way::COUNT)>> each(all.size());
	double away = 0;
	for (int i = 0; i < 60 * 90; i++) {
		if (i % 3 == 0) { w->Step(&threads); w->changed.clear(); }
		for (size_t k = 0; k < all.size(); k++) for (size_t v = 0; v < size_t(Way::COUNT); v++) {
			const Shot s = cameras[k][v].Step(FRAME, *w, all[k], Way(v), (i % 3) / 3.0);
			each[k][v].See(*w, s, FRAME);
			if (const auto m = MovingOf(*w, all[k].kind, all[k].id); m && !m->inside && Way(v) == Way::Beside) away = std::max(away, Far(m->p, s.at));
		}
	}
	for (size_t v = 0; v < size_t(Way::COUNT); v++) {
		Watch most;
		for (auto &e : each) { most.frames += e[v].frames; most.step = std::max(most.step, e[v].step); most.turn = std::max(most.turn, e[v].turn); most.jerk = std::max(most.jerk, e[v].jerk); most.low = std::min(most.low, e[v].low); most.inside += e[v].inside; }
		static const char *const NAMES[] = {"round", "still", "beside", "behind", "above", "ride"};
		most.Say(NAMES[v]);
		Check(most.turn < (Way(v) == Way::Ride ? 140 : 90), std::string(NAMES[v]) + ": turns quietly");
		if (Way(v) != Way::Ride) Check(most.low > 1.5 && most.inside == 0, std::string(NAMES[v]) + ": in the open");
	}
	std::printf("     %d vehicles, at most %.0f m from the middle of the picture\n", int(all.size()), away);
	Check(all.size() >= 6 && away < 110, "the vehicle stays in the picture");
	Chaser gone;
	gone.Step(FRAME, *w, all[0], Way::Round);
	Subject no = all[0];
	no.id = 999999;
	gone.Step(FRAME, *w, no, Way::Round);
	Check(gone.Lost() && !MovingOf(*w, all[0].kind, 999999), "a vehicle that is gone");
}

static void TestGlass()
{
	Taste t;
	Fader f;
	Glass g = f.Step(FRAME, t, 0, false, {}, 500);
	Check(g.shown[0] == 1 && g.radius == 0 && g.Catches(Thing::Trees, {0, 0}), "nothing fades");
	t.see[size_t(Thing::Trees)] = See::Hidden; t.see[size_t(Thing::Houses)] = See::Glass;
	double before = 1;
	bool down = true;
	for (int i = 0; i < 60; i++) { g = f.Step(FRAME, t, 0, false, {}, 500); down &= g.shown[0] <= before && before - g.shown[0] < 0.35; before = g.shown[0]; }
	Check(down && g.shown[0] == 0 && g.shown[1] == 0.25 && g.shown[2] == 1, "trees go softly, houses are glass");
	Check(!g.Catches(Thing::Houses, {0, 0}) && g.Catches(Thing::Bridges, {0, 0}), "a click goes through glass");
	for (int i = 0; i < 60; i++) g = f.Step(FRAME, t, BitOf(Thing::Wires), true, {100, 100, 5}, 500);
	Check(g.shown[size_t(Thing::Wires)] == 0.25 && g.radius == 35 && std::abs(g.inside - 0.15) < 0.01, "a key that is held, and near the mouse");
	Check(!g.Catches(Thing::Industries, {110, 100}) && g.Catches(Thing::Industries, {200, 100}), "the industry behind the mouse is no obstacle");
	for (int i = 0; i < 120; i++) g = f.Step(FRAME, t, 0, false, {100, 100, 5}, 500);
	Check(g.shown[size_t(Thing::Wires)] == 1 && g.radius == 0 && g.inside == 1, "and back");
}

static void TestPhoto()
{
	Ask a;
	Check(PhotoOf(a).hour < 0 && PhotoOf(a).Degrees() == 60 && PhotoOf(a).Shape() == 0 && PhotoOf(a).times == 2, "as usual");
	const Photo p = PhotoOf(a.With(0, 13).With(2, 18).With(5, 3).With(1, int(Photo::Sky::Snow)));
	Check(p.hour == 6 && std::abs(p.Degrees() - 90) < 0.01 && p.Shape() == 1, "six in the morning, wide and square");
	rv::Weather now;
	now.wind = {3, 0};
	const rv::Weather w = WeatherFor(p, now);
	Check(w.snow > 0 && w.white > 0.5 && w.wind.x == 3 && w.degrees < 0, "it snows");
	const std::vector<Tile> all = TilesOf({1000, 500}, 0.5, 1500);
	int64_t points = 0;
	double land = 0;
	for (const Tile &t : all) { points += int64_t(t.wide) * t.tall; land += (t.high.x - t.low.x) * (t.high.y - t.low.y); Check(std::abs((t.high.x - t.low.x) / t.wide - 0.5) < 1e-9, "every point is as large"); }
	Check(all.size() == 6 && points == 4000 * 2000 && std::abs(land - 2000 * 1000) < 1e-3 && all[0].high.y == 500 && all[0].low.x == -1000, "the tiles cover the whole land once");
	const std::string name = PictureName("A/B: \"Zwölf\" *", rv::DayOf(1962, 3, 4), 2);
	Check(name == "Riverfold AB Zwölf 1962-03-04 2.png", "a name for a file: " + name);
}

static void TestDriver()
{
	const auto dot = [](Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; };
	const auto seat = [](double at, double way) { Driver::Seat s; s.eye = {at, 0, 2}; s.x = {std::cos(way), std::sin(way), 0}; s.y = {-std::sin(way), std::cos(way), 0}; return s; };
	Driver d;
	Check(!d.Inside(), "nobody sits there yet");
	d.Step(FRAME, seat(0, 0));
	Check(d.Inside() && d.Dark() == 1, "the eyes are closed while one sits down");
	for (int i = 0; i < 60; i++) d.Step(FRAME, seat(i * .5, 0));
	Driver::Seat s = d.From(seat(30, 0));
	Check(d.Dark() == 0 && s.eye.x == 30 && std::abs(s.x.z + std::sin(.08)) < 1e-9 && s.x.y == 0, "it looks ahead, a little down");
	d.Turn(1, .2);
	for (int i = 0; i < 60; i++) d.Step(FRAME, seat(30, 0));
	s = d.From(seat(30, 0));
	Check(std::abs(std::atan2(s.x.y, s.x.x) - 1) < 1e-4 && std::abs(s.x.z - std::sin(.12)) < 1e-4 && std::abs(dot(s.x, s.y)) + std::abs(dot(s.y, s.z)) + std::abs(dot(s.z, s.x)) < 1e-9 && std::abs(dot(s.z, s.z) - 1) < 1e-9 && s.z.z > .9 && d.Aside(), "the mouse turns the head");
	d.Turn(20, 20);
	for (int i = 0; i < 90; i++) d.Step(FRAME, seat(30, 0));
	s = d.From(seat(30, 0));
	Check(s.x.y > 0 && s.z.z > .7, "up and to the side");
	/* No corner of the picture passes the place where the vehicle has no walls, on any screen, near or far, and whatever the head does. */
	const auto corner = [&](const Driver &e, double shape) {
		const Driver::Seat v = e.From({});
		const double w = std::tan(e.Lens(shape) / 2 / 57.29577951), h = w / shape;
		double most = 0;
		for (double a : {-w, w}) for (double b : {-h, h}) most = std::max(most, std::abs(std::atan2(v.x.y + v.y.y * a + v.z.y * b, v.x.x + v.y.x * a + v.z.x * b)));
		return most;
	};
	for (double shape : {4.0 / 3, 16.0 / 9, 43.0 / 18, 32.0 / 9}) for (double side : {1.885, 2.0944}) {
		Driver e;
		Driver::Seat at = seat(0, 0);
		at.side = side;
		const auto go = [&](double turn, double rise, double zoom, int frames) { double most = 0; e.Turn(turn, rise); e.Zoom(zoom); for (int i = 0; i < frames; i++) { e.Step(FRAME, at, shape); most = std::max(most, corner(e, shape)); } return most; };
		go(0, 0, 1, 60);
		double most = 0, last = 0;
		for (double turn : {9.0, -18.0, 18.0}) { most = std::max(most, go(turn, 0, 1, 90)); last = corner(e, shape); Check(last > side - .02, "it goes as far as it may", last); }
		for (double rise : {-2.0, 1.0, .5, 2.0}) most = std::max(most, go(.5, rise, 1, 40));
		most = std::max({most, go(1, -2, .1, 60), go(-9, 0, 9, 60), go(0, 1, .1, 60)});
		Check(most < side + 1e-6, "no corner sees further", most * 57.3);
	}
	{
		/* The same pull moves the head less and less at the end, and back again at once. */
		Driver e;
		const auto now = [&] { for (int i = 0; i < 90; i++) e.Step(FRAME, seat(0, 0)); const Driver::Seat v = e.From({}); return std::atan2(v.x.y, v.x.x); };
		now();
		e.Turn(1.25, 0);
		const double a = now(); e.Turn(.1, 0);
		const double b = now(); e.Turn(.1, 0);
		const double c = now(); e.Turn(-.1, 0);
		const double f = now();
		Check(b - a < .09 && c - b < b - a && c > b && std::abs(c - f - .1) < 1e-3, "a soft stop", c - b);
	}
	d.LookAhead();
	const double wide = d.Lens(16.0 / 9);
	Check(std::abs(wide - 79.3) < .5 && d.Lens(21.5 / 9) > wide, "as wide as the screen", wide);
	d.Zoom(100);
	for (int i = 0; i < 60; i++) d.Step(FRAME, seat(30, 0));
	Check(d.Lens(16.0 / 9) < 40 && !d.Aside(), "nearer");
	d.Step(FRAME, seat(30, 3.1));
	Check(d.Dark() == 1 && d.From(seat(30, 3.1)).x.x < -.9, "a train turns round: dark for a moment");
	for (int i = 0; i < 40; i++) d.Step(FRAME, seat(30, 3.1));
	Check(d.Dark() == 0, "and open again");
	d.Step(FRAME, {});
	Check(d.Inside() && d.Dark() > 0 && d.From({}).eye.x == 30, "into a depot");
	for (int i = 0; i < 90; i++) d.Step(FRAME, {});
	Check(!d.Inside() && d.Dark() == 0, "then one looks from outside");
	d.Step(FRAME, seat(50, 0));
	Check(d.Inside() && d.Dark() == 1, "until it comes out");

	auto w = Busy(3);
	const auto dash = [&](Kind kind, const auto &list) { for (const auto &[id, u] : list) { const Dash x = DashOf(*w, uint8_t(kind), id); if (x.name.empty() || x.status.empty() || x.most < 2 || x.full < 0 || x.full > 1 || u.speed > x.most * 1.2) { Check(false, u.name + ": its dials", x.most); return; } } Check(!list.empty(), "dials", double(list.size())); };
	dash(Kind::Train, w->Rail()->trains); dash(Kind::Road, w->Roads()->vehicles); dash(Kind::Ship, w->Fleet()->ships); dash(Kind::Plane, w->Air()->planes);
	Check(DashOf(*w, uint8_t(Kind::Train), 999999).name.empty(), "a train that is gone has none");
	Ask me;
	me.company = me.player = w->Money()->companies.begin()->first; me.window = Window::Vehicle; me.kind = uint8_t(Kind::Train); me.about = w->Rail()->trains.begin()->first;
	int seats = 0;
	for (const Part &p : Make(*w, me).parts) for (const Button &b : p.buttons) if (b.act.look && b.act.look->drive) seats += b.act.look->follow == me.about;
	Check(seats == 1, "a button in its window", seats);
}

static void TestWindows()
{
	auto w = Busy(3);
	Ask me;
	me.company = me.player = w->Money()->companies.begin()->first;
	auto taste = std::make_shared<Taste>();
	taste->see[1] = See::Glass;
	me.taste = taste;
	auto look = [&](const Ask &ask, const std::string &name) { const Sheet s = Make(*w, ask); Show(s); Keep(s, name); const std::string bad = Wrong(s, ask); Check(!s.gone && bad.empty(), name + " " + bad); Check(Stamp(*w, ask) == s.stamp, name + " gives the same stamp again"); return s; };
	auto of = [&](Window v) { Ask a = me; a.window = v; return a; };
	look(ViewAt(me, w->Here().towns.front().centre), "view-town");
	const uint32_t train = w->Rail()->trains.begin()->first;
	const Sheet s = look(ViewOf(me, uint8_t(Kind::Train), train), "view-train");
	Check(s.parts[0].kind == Part::Kind::View && s.parts[0].subject.id == train && s.parts[0].way == Way::Beside, "it looks at the train");
	const Sheet ride = look(*s.parts[1].buttons[5].act.go, "view-ride");
	Check(ride.parts[0].way == Way::Ride, "ride along");
	Check(Make(*w, ViewOf(me, uint8_t(Kind::Train), 999999)).gone, "a train that is gone");
	const Sheet photo = look(of(Window::Photo), "photo");
	Check(photo.parts[2].buttons[1].act.shoot && photo.parts[2].buttons[1].act.shoot->times == 2 && photo.parts[2].buttons[3].act.shoot->what == Shoot::What::Map, "take it");
	Given g;
	g.number = 36;
	const Ask evening = *photo.parts[0].buttons[0].Do(g).go;
	Check(PhotoOf(evening).hour == 18, "six in the evening");
	Ask soft = evening;
	soft.eye = {0, 0}; g.number = 0; g.place = {30, 40};
	const Sheet later = Make(*w, soft);
	soft = *later.parts[1].buttons[2].Do(g).go;
	Check(PhotoOf(soft).focus == 50, "sharp at fifty metres");
	look(soft, "photo-evening");
	const Sheet see = look(of(Window::SeeThrough), "see-through");
	Check(see.parts[0].rows[0].buttons[2].act.taste->see[0] == See::Hidden && !see.parts.back().buttons[0].act.taste->tags[0], "hide the trees, and the names of towns");
	Ask none = of(Window::SeeThrough);
	none.taste = nullptr;
	Check(Make(*w, none).gone, "it needs the taste of a player");
}

} // namespace rvui

int main(int count, char **args)
{
	const std::string part = count > 1 ? args[1] : "";
	if (part.empty() || part == "tour") rvui::TestTour();
	if (part.empty() || part == "chase") rvui::TestChase();
	if (part.empty() || part == "driver") rvui::TestDriver();
	if (part.empty() || part == "glass") rvui::TestGlass();
	if (part.empty() || part == "photo") rvui::TestPhoto();
	if (part.empty() || part == "windows") rvui::TestWindows();
	std::printf("%d failed\n", failures);
	return failures != 0;
}

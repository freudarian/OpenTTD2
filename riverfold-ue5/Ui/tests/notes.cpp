// Riverfold: what the game tells by itself: how full vehicles are, advice, the books at New Year, who refuses, and the land as a picture.
#include "look.h"
#include "rvui/heights.h"
#include "rvui/notes.h"
#include "rvui/vehicles.h"
#include <cmath>

namespace rvui {

using namespace rv;

static uint8_t Largest(const World &w)
{
	std::map<uint8_t, int> many;
	for (auto &[id, t] : w.Rail()->trains) many[t.company]++;
	for (auto &[id, t] : w.Roads()->vehicles) many[t.company]++;
	uint8_t best = 1;
	for (auto &[id, n] : many) if (n > many[best]) best = id;
	return best;
}

static void TestFull(World &w, uint8_t me)
{
	const Parallel threads = Threads;
	int seen = 0, odd = 0;
	std::map<uint64_t, int> last;
	double worst = 0;
	bool rises = false;
	for (int i = 0; i < 3000; i++) {
		w.Step(&threads); w.changed.clear();
		if (i % 6) continue;
		const double t = Now();
		const auto all = Filling(w, me, {-1e6, -1e6}, {1e6, 1e6});
		worst = std::max(worst, Now() - t);
		for (const Full &f : all) {
			seen++;
			odd += f.percent < 0 || f.percent > 100 || f.text != std::to_string(f.percent) + "%" || !std::isfinite(f.p.x + f.p.y + f.p.z) || std::abs(f.p.z - w.land.Height(f.p.x, f.p.y)) > 60;
			int &before = last[KeyOf(Kind(f.kind), f.vehicle)];
			rises |= !f.unloads && f.percent > before;
			before = f.percent;
		}
	}
	Check(seen > 0 && !odd, "vehicles at a stop say how full they are", seen);
	Check(rises, "and that rises");
	Check(worst < 5, "quickly, ms", worst);
	Check(Filling(w, me, {1e6, 1e6}, {2e6, 2e6}).empty(), "nothing outside the rectangle");
}

static void TestAdvice(World &w, uint8_t me)
{
	const Parallel threads = Threads;
	Ask ask; ask.company = me; ask.player = 0;
	NewsDesk desk(me, "Testing", 1);
	Adviser quiet;
	quiet.Look(w, me, desk);
	Check(!desk.NextAdvice(1000), "a loaded game begins quietly");
	/* Another one that saw the game a tick before anything was wrong. */
	auto &cars = const_cast<Traffic *>(w.Roads())->vehicles;
	std::vector<uint32_t> own;
	for (auto &[id, v] : cars) if (v.company == me && v.state != TrainState::InDepot) own.push_back(id);
	Check(own.size() > 3, "there are vehicles to worry about", double(own.size()));
	if (own.size() < 4) return;
	auto heal = [&] { for (uint32_t id : own) { auto &v = cars.at(id); v.trouble = Unit::Trouble::None; v.told = false; v.whole_year = v.losing = false; } };
	heal();
	NewsDesk fresh(me, "Testing", 1);
	Adviser adviser;
	adviser.Look(w, me, fresh);
	auto &a = cars.at(own[0]), &b = cars.at(own[1]), &c = cars.at(own[2]);
	a.trouble = b.trouble = Unit::Trouble::NoWay; a.told = b.told = true;
	c.whole_year = c.losing = true; c.earned_before = 100; c.cost_before = 90000;
	adviser.Look(w, me, fresh); adviser.Look(w, me, fresh);
	auto got = fresh.NextAdvice(1000);
	Check(got && got->kind == AdviceKind::Lost && got->vehicles.size() <= 2, "lost vehicles come first: " + (got ? got->text : std::string()));
	if (!got) return;
	Check(!fresh.NextAdvice(1001), "then there is time to do something");
	const Ask wants = AdviceAsk(*got, ask);
	Sheet s = Make(w, wants);
	Show(s);
	Check(!s.gone && Wrong(s, wants).empty(), "the window is right: " + Wrong(s, wants));
	Check(s.parts.size() == 3 && s.parts[1].buttons.size() == got->vehicles.size(), "each vehicle has a button");
	const Act &first = s.parts[1].buttons[0].act;
	Check(first.go && first.go->window == Window::Vehicle && !Make(w, *first.go).gone, "that opens its window");
	for (const Button &x : s.parts[2].buttons) if (x.act.go) Check(!Make(w, *x.act.go).gone, x.text + " opens something");
	/* The real cause, when there is one: here its goal is gone. */
	const uint32_t lost = got->vehicles[0];
	auto &lists = const_cast<Traffic *>(w.Roads())->lists;
	auto list = lists.find(cars.at(lost).list);
	Check(list != lists.end() && !list->second.orders.empty(), "it has orders");
	if (list != lists.end()) {
		cars.at(lost).to_depot = false; // Its rival may have sent it there.
		const auto kept = list->second.orders;
		for (Order &o : list->second.orders) { o.kind = OrderKind::Station; o.target = 99999; }
		auto says = [&](const Sheet &sheet) { for (const Part &p : sheet.parts) for (const Row &r : p.rows) for (const Cell &c : r.cells) if (c.text.find("is not there any more") != std::string::npos) return true; return false; };
		Check(says(Make(w, wants)), "the advice names the cause");
		Ask one = ask;
		one.window = Window::Vehicle; one.kind = uint8_t(Kind::Road); one.about = lost;
		Check(says(Make(w, one)), "and so does the window of the vehicle");
		list->second.orders = kept;
	}
	a.trouble = b.trouble = Unit::Trouble::None;
	Check(Make(w, wants).gone, "it closes when all is well");
	/* What was solved before anybody read it never comes. */
	c.whole_year = c.losing = false;
	adviser.Look(w, me, fresh);
	auto next = fresh.NextAdvice(5000);
	while (next && next->kind != AdviceKind::Loss) next = fresh.NextAdvice(6000 + double(int(next->kind)) * 1000);
	Check(!next, "nothing about what is solved");
	/* One that never comes past a depot. */
	const int32_t serviced = c.serviced, today = w.Money()->clock.day;
	NewsDesk third(me, "Testing", 1);
	Adviser other;
	c.serviced = today;
	other.Look(w, me, third);
	c.serviced = today - 5000;
	other.Look(w, me, third);
	next = third.NextAdvice(1000);
	Check(next && next->kind == AdviceKind::FarDepot && !Make(w, AdviceAsk(*next, ask)).gone, "one that finds no depot is told: " + (next ? next->text : std::string()));
	c.serviced = today;
	Check(!next || Make(w, AdviceAsk(*next, ask)).gone, "until it has been in one");
	c.serviced = serviced;
	/* Every kind for every fleet has its words, and strange windows close. */
	int odd = 0;
	for (int k = 0; k < 300; k++) {
		Ask x = ask;
		x.window = Window::Advice; x.kind = uint8_t(k % 6); x.about = uint32_t(k / 6 % 10); x.filter = {k % 2};
		for (uint32_t i = 0; i < 4; i++) x.picked.push_back(KeyOf(Kind(k % 6), own[i]));
		x.picked.push_back(~0ull);
		const Sheet y = Make(w, x);
		if (!y.gone) odd += !Wrong(y, x).empty();
	}
	Check(!odd, "strange questions do no harm", odd);
	fresh.choice[size_t(NewsGroup::Advice)].mine = rv::Show::Small;
	a.trouble = Unit::Trouble::NoOrders; a.told = true;
	adviser.Look(w, me, fresh);
	Check(!fresh.NextAdvice(90000), "no window for who wants only a line");
	heal();
}

static void TestBooks(World &w, uint8_t me)
{
	const Closed is = BooksOf(w, me);
	Check(is.year > 0 && is.year + 1 == w.Money()->companies.at(me).years.back().year, "the last whole year", is.year);
	Check(BooksOf(w, 200).year == 0, "nobody has no books");
}

static void TestRefused(World &w, uint8_t me)
{
	const auto &all = w.Money()->companies;
	const Company &other = all.begin()->first == me ? std::next(all.begin())->second : all.begin()->second;
	Check(RefusedBy(w, me, "This belongs to " + other.name + ".", {}) == other.id, "by its name");
	Check(RefusedBy(w, me, "You cannot pay for this.", Vec2{0, 0}) == 0 && RefusedBy(w, me, "This track belongs to another company.", {}) == 0, "money refuses without a face");
	int right = 0, many = 0;
	for (const auto &e : w.Net()->edges) if (e && e->owner && e->owner != me && all.contains(e->owner) && many < 60) {
		many++;
		const Vec3 p = e->At(e->Length() / 2);
		right += RefusedBy(w, me, "This track belongs to another company.", Vec2{p.x, p.y}) == e->owner;
	}
	Check(many > 0 && right > many * .9, "by the place", many ? double(right) / many : 0);
	Check(FaceOf(w, other.id).has_value() && !FaceOf(w, 250), "and it has a face");
}

static void TestLand(World &w)
{
	const Parallel threads = Threads;
	const double t = Now();
	const std::string png = LandPicture(w, threads);
	std::printf("     %.0f ms, %.2f MB\n", Now() - t, double(png.size()) / 1e6);
	if (const char *folder = std::getenv("RV_PNG")) { std::ofstream out(std::string(folder) + "/land.png", std::ios::binary); out.write(png.data(), std::streamsize(png.size())); }
	HeightPicture p;
	p.highest = 7;
	const std::string no = ReadHeights(png, p);
	Check(no.empty() && std::max(p.width, p.height) == PICTURE_KEEPS, "New game can read it " + no, p.width);
	if (!no.empty()) return;
	const Vec2 half = w.land.Reach();
	double most = 0;
	int wet = 0, both = 0;
	for (int row = 0; row < p.height; row += 9) for (int col = 0; col < p.width; col += 9) {
		const double z = w.land.Height(half.x - (col + .5) * 2 * half.x / p.width, half.y - (row + .5) * 2 * half.y / p.height), grey = p.grey[size_t(row) * size_t(p.width) + size_t(col)];
		if (z < 0) { wet++; both += grey < std::max<double>(1, p.sea_level); continue; }
		most = std::max(most, std::abs(z - (p.sea_level ? (grey - p.sea_level) / (65535. - p.sea_level) * p.highest : grey / 65535 * p.highest)));
	}
	Check(p.highest > 20, "it knows how high it is, m", p.highest);
	Check(p.sea_level ? most < 1 : most < p.highest * .05, "the same hills, m", most);
	Check(both == wet, "the sea is sea", wet);
	/* Damaged ones, too. */
	uint32_t seed = 7;
	int survived = 0;
	for (int i = 0; i < 300; i++) {
		std::string bad = LandPicture(w, threads, 32);
		for (int k = 0; k < 3; k++) { seed = seed * 1664525 + 1013904223; bad[seed % bad.size()] ^= char(1 << (seed >> 16 & 7)); }
		HeightPicture q;
		survived += ReadHeights(bad, q).empty();
	}
	Check(survived < 30, "damage is seen", survived);
	Check(FileNameOf("..\\../a:b") == "ab" && FileNameOf("") == "Land" && FileNameOf(" con") == "Land con" && FileNameOf("Com1.x") == "Land Com1.x" && FileNameOf("Zee. ") == "Zee", "names for files: " + FileNameOf("..\\../a:b"));
}

static void TestPress(World &w, uint8_t me)
{
	int odd = 0, faces = 0, wares = 0, lands = 0;
	NewsDesk desk(me, "Testing", 1);
	desk.Read(*w.Money());
	for (int kind = 0; kind < 4; kind++) for (int n = -5; n < 4200; n++) {
		rv::Page p;
		p.look = PageLook(kind); p.number = n; p.company = uint8_t(n & 255); p.has_place = n & 1;
		const PressPicture is = PressOf(w, p);
		odd += !IconNames().contains(is.icon) && !IconNames().empty();
		faces += is.face.has_value(); wares += p.look == PageLook::Vehicle && !is.name.empty(); lands += is.land;
		if (n > 60 && n < 900 && kind != int(PageLook::Vehicle)) n += 40;
	}
	Check(!odd && faces > 0 && wares > 60 && lands > 0, "each page has a picture", wares);
}

/** A train that waits, and holds up one to another place. */
static void TestHolds(World &w)
{
	auto &trains = const_cast<Railway *>(w.Rail())->trains;
	RealTrain *front = nullptr, *behind = nullptr;
	if (trains.size() > 1) { front = &trains.begin()->second; behind = &std::next(trains.begin())->second; }
	Check(behind, "there are two trains");
	if (behind) {
		const RealTrain was[2] = {*front, *behind};
		behind->company = front->company;
		NewsDesk fourth(front->company, "Testing", 1);
		Adviser waits;
		waits.Look(w, front->company, fourth);
		for (RealTrain *t : {front, behind}) { t->state = TrainState::Driving; t->stopped = false; t->speed = 0; t->waiting_since = w.Money()->clock.tick - 2 * tune::HOLD_TICKS; t->trouble = Unit::Trouble::None; }
		front->blocker = 0; behind->blocker = front->id;
		front->to_depot = true; behind->to_depot = false;
		Ask his;
		his.company = front->company;
		waits.Look(w, front->company, fourth);
		auto next = fourth.NextAdvice(1000);
		for (double at = 2000; next && next->kind != AdviceKind::HoldsUp && at < 20000; at += 1000) next = fourth.NextAdvice(at);
		auto says = [&](const Sheet &sheet) { for (const Part &p : sheet.parts) for (const Row &r : p.rows) for (const Cell &c : r.cells) if (c.text.find("it holds up trains to other places: " + behind->name) != std::string::npos) return true; return false; };
		Check(next && next->vehicles.size() == 1 && says(Make(w, AdviceAsk(*next, his))), "a train that holds up another one is told: " + (next ? next->text : std::string()));
		his.window = Window::Vehicle; his.kind = uint8_t(Kind::Train); his.about = front->id;
		Check(says(Make(w, his)), "also in its window");
		his.about = behind->id;
		Check(!says(Make(w, his)), "not in the window of the one behind it");
		*front = was[0]; *behind = was[1];
	}
}

static int All()
{
	auto w = Busy(3);
	const uint8_t me = Largest(*w);
	TestBooks(*w, me);
	TestRefused(*w, me);
	TestLand(*w);
	TestPress(*w, me);
	TestFull(*w, me);
	TestAdvice(*w, me);
	TestHolds(*Rails(3));
	std::printf("%d failed\n", failures);
	return failures != 0;
}

} // namespace rvui

int main() { return rvui::All(); }

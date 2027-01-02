// Whole lines, built only with the clicks of a player: rvui/trial.h, without a picture. What the game does with the mouse, this does with the same acts.
#include "look.h"
#include "rvui/together.h"
#include "rvui/first.h"
#include "rvui/follow.h"
#include "rvui/lessons.h"
#include "rvui/trial.h"
#include "rvui/vehicles.h"
#include "../src/garage.h"

namespace rvui {

static double Now2() { return Now(); } // Screen has a Now of its own.

/** The screen of a player: the bars, a tool of a window, and the open windows. As ARvPlayer in the game. */
struct Screen {
	World &w;
	Ask me;
	Bench bench;
	std::optional<Hand> hand;              ///< Of a window, such as "Add stops".
	std::vector<Ask> open;
	std::string said;
	std::function<Together::Answer(const Command &)> order; ///< Of a guest: it only asks the host.
	/** A click that is being carried out. As a guest it waits after each command, as ARvPlayer::GoOnUi does. */
	struct Work { Act act; std::vector<Command> list; size_t next = 0; bool more = false, ok = true; uint32_t made = 0; int from = -1; };
	std::map<uint32_t, Work> waits;
	int answers = 0;
	bool beside = false;                   ///< Look with another thread while the world goes on. With -fsanitize=thread this finds what is not safe.
	double longest = 0;                    ///< Of that, in milliseconds.
	std::vector<std::pair<double, std::string>> slow; ///< What the thread of the game waits for with a click: the tool, and each command.
	void Note(double start, const std::string &what) { this->slow.emplace_back(Now2() - start, what); }

	const Hand *Now() const { return this->hand ? &*this->hand : this->bench.hand ? &*this->bench.hand : nullptr; }
	Trial::View View() const
	{
		Trial::View v{this->w, this->me, this->Now(), this->open};
		if (this->bench.bar.window != Window::None) v.open.push_back(this->bench.bar);
		return v;
	}
	void Show(const Ask &a, int from = -1)
	{
		if (IsTool(a.window)) { this->hand = Take(this->w, a); return; }
		for (Ask &o : this->open) if (o.window == a.window) { o = a; return; }
		std::vector<Opened> all;
		for (const Ask &o : this->open) all.push_back({o.window});
		if (const int heir = Heir(all, a.window, from); heir >= 0) this->open.erase(this->open.begin() + heir); // In the game it is the same window, and comes to the front.
		this->open.push_back(a);
	}
	bool Carry(const Act &act, int from = -1)
	{
		Work k;
		k.act = act; k.list = act.commands; k.from = from;
		return this->GoOn(std::move(k));
	}
	void Hear(Work &k, const Result &r)
	{
		if (r.ok) { if (!k.more) k.made = r.id; return; }
		this->said = r.message; k.ok = false; k.next = k.list.size();
	}
	bool GoOn(Work k)
	{
		const Parallel threads = Threads;
		for (;;) {
			while (k.next < k.list.size()) {
				const Command c = k.list[k.next++];
				const double began = Now2();
				const Together::Answer a = this->order ? this->order(c) : Together::Answer{false, 0, this->w.Do(c, threads)};
				this->Note(began, "command " + std::to_string(c.what.index()) + (a.result.ok ? "" : ", refused"));
				if (a.sent) { this->waits.emplace(a.number, std::move(k)); return true; }
				this->Hear(k, a.result);
			}
			if (k.more || !k.ok || !k.act.with_new) break;
			k.more = true; k.list = k.act.with_new(k.made); k.next = 0;
		}
		if (!k.ok) return false;
		if (k.act.put_away != Window::None) { if (this->hand && this->hand->ask.window == k.act.put_away) this->hand.reset(); this->bench.PutAway(k.act.put_away); }
		if (!k.act.close && k.act.go) { Ask to = *k.act.go; if (k.act.about_new) to.about = k.made; this->Show(to, k.from); }
		return true;
	}
	/** The host has answered. */
	void Answered(uint32_t number, const Result &r)
	{
		const auto found = this->waits.find(number);
		if (found == this->waits.end()) return;
		Work k = std::move(found->second);
		this->waits.erase(found);
		this->answers++;
		this->Hear(k, r);
		this->GoOn(std::move(k));
	}
	/** Every act that a click in a window can have, on what is not grey. */
	static std::vector<Act> All(const Sheet &s)
	{
		std::vector<Act> out;
		auto button = [&](const Button &b) {
			if (b.enabled && b.input.need == Need::Nothing) out.push_back(b.act);
			if (b.enabled && b.input.need == Need::Pick) for (const Option &o : b.input.options) if (o.enabled) { Given g; g.number = o.value; out.push_back(b.Do(g)); }
		};
		for (const Part &p : s.parts) {
			for (const Button &b : p.buttons) button(b);
			for (const Row &r : p.rows) { for (const Button &b : r.buttons) button(b); for (const Cell &c : r.cells) if (c.act) out.push_back(*c.act); if (r.act) out.push_back(*r.act); }
		}
		return out;
	}
	bool Press(const std::function<bool(const Act &)> &is)
	{
		if (this->bench.bar.window != Window::None) for (const Act &a : All(Make(this->w, this->bench.bar))) if (is(a)) return this->bench.Click(this->w, a, true) || this->Carry(a);
		if (this->bench.hand) for (const Act &a : All(Make(this->w, this->bench.hand->ask))) if (is(a)) return this->bench.Click(this->w, a, false) || this->Carry(a);
		for (size_t i = this->open.size(); i-- > 0;) for (const Act &a : All(Make(this->w, this->open[i]))) if (is(a)) return this->Carry(a, int(i));
		return false;
	}
	/** The button of the mouse goes down and up. */
	void Click(Vec2 p)
	{
		/* The game works out what a click would do beside the next steps of the world: RvWorld.cpp, Ponder. */
		if (this->beside) if (Hand *h = this->hand ? &*this->hand : this->bench.hand ? &*this->bench.hand : nullptr) {
			Hand over = *h;
			over.at = p; over.over = true; over.far = 400;
			if (const Thought t = Think(this->w, over)) {
				Preview seen;
				const double start = Now2();
				std::thread other([&] { seen = t.work(this->w.land); this->longest = std::max(this->longest, Now2() - start); });
				const Parallel threads = Threads;
				for (int i = 0; i < 3; i++) this->w.Step(&threads);
				other.join();
				this->w.changed.clear();
			}
		}
		for (bool down : {true, false}) if (Hand *h = this->hand ? &*this->hand : this->bench.hand ? &*this->bench.hand : nullptr) {
			const bool of_bar = !this->hand;
			const double began = Now2();
			Reply r = Use(this->w, *h, {p, true, down, 400, 0.05});
			this->Note(began, "tool " + std::to_string(int(h->ask.window)) + (down ? " down" : " up"));
			*h = r.hand;
			if (!r.say.empty()) this->said = r.say;
			if (r.ask) { this->said = "asks: " + r.ask->input.question; return; }
			if (r.act.Nothing()) continue;
			const bool ok = this->Carry(r.act);
			if (of_bar && !r.act.commands.empty()) this->bench.Built(this->w, ok);
		}
	}
	void Escape()
	{
		if (this->hand) { if (!Cancel(*this->hand)) this->hand.reset(); return; }
		if (this->bench.Cancel()) return;
		if (!this->open.empty()) this->open.pop_back();
	}
};

static void Each(const World &w, uint32_t id, const std::function<void(const Unit &)> &visit)
{
	auto in = [&](const auto &all) { for (auto &[number, u] : all) if (number == id) visit(u); };
	in(w.Rail()->trains); in(w.Roads()->vehicles); in(w.Fleet()->ships); in(w.Air()->planes);
}
/** The sentence for a new player must ask for what the script does next. Gives what is wrong, or nothing. */
static std::string Misleads(const Screen &screen, const NextStep &step, const Trial::Move &m, Trial::Line line, bool lesson)
{
	using At = NextStep::At;
	/* It leads to a bus line, and only follows somebody who begins with something else. Signals and the length of a station are not for the first line. */
	if (line != Trial::Line::Bus && step.step == At::Begin && !lesson) return "";
	if (lesson && step.step == At::Begin && m.what == Trial::What::Press && screen.Now() && screen.Now()->ask.about == uint32_t(BarItem::Station)) return ""; // The length of the station.
	if (line == Trial::Line::Train && (step.step == At::Shed || step.step == At::Second) && !(screen.Now() && screen.Now()->ask.about == uint32_t(BarItem::Depot))) return "";
	auto any = [&](const std::function<bool(const Act &)> &is) {
		if (screen.bench.bar.window != Window::None) for (const Act &a : Screen::All(Make(screen.w, screen.bench.bar))) if (is(a)) return true;
		for (const Ask &o : screen.open) for (const Act &a : Screen::All(Make(screen.w, o))) if (is(a)) return true;
		return false;
	};
	const bool shop = step.step == At::Buy && std::any_of(screen.open.begin(), screen.open.end(), [](const Ask &a) { return a.window == Window::Shop; });
	if (shop) return ""; // It says what to choose, and the player chooses. Buy can be grey until then.
	if (step.press && !any(step.press)) return "there is no such button";
	switch (m.what) {
		case Trial::What::Bar: return step.bar == m.open.window ? "" : "another bar";
		case Trial::What::Press: return !step.press ? "no button" : any([&](const Act &a) { return m.press(a) && step.press(a); }) ? "" : "another button";
		case Trial::What::Land: return step.press || step.bar != Window::None || !screen.Now() ? "not a click on the land" : "";
		case Trial::What::Open: return step.at && (line == Trial::Line::Aircraft || (*step.at - m.at).Length() < 40) ? "" : "another place"; // Each airport has a hangar: any of them is right.
		case Trial::What::Escape: return step.step == At::Free || step.step == At::Start || screen.bench.bar.window != Window::None ? "" : "not Escape";
		default: return "";
	}
}

/** @param wait Lets so many steps pass in the world. 0: only a moment. @param lesson The help that led to the first line. It must go on with a railway. */
static void Play(Screen &screen, Trial::Line line, const std::function<void(int steps)> &wait, FirstLine *lesson = nullptr)
{
	World &w = screen.w;
	screen.me.taste = std::make_shared<Taste>();
	Trial trial(line);
	int days = 0;
	double slowest = 0;
	std::string slow;
	/* The help for a new player: only for somebody who has nothing yet. */
	bool alone = true;
	if (!lesson) for (const auto &[id, owner] : w.Stops()->Plan()->owners) alone &= owner != screen.me.company;
	double asks = 0;
	std::string told;
	FirstLine own, &first = lesson ? *lesson : own;
	NextStep::At reached = NextStep::At::Nothing;
	bool well = true;
	for (int n = 0; n < 5000; n++) {
		const double start = Now();
		const Trial::Move m = trial.Next(screen.View());
		if (Now() - start > slowest) { slowest = Now() - start; slow = m.name; }
		if (alone) {
			const Trial::View v = screen.View();
			const double began = Now2();
			const NextStep step = first.Look(w, screen.me, v.hand, v.open);
			asks = std::max(asks, Now2() - began);
			if (m.what != Trial::What::Wait && m.what != Trial::What::Done && m.what != Trial::What::Failed) if (const std::string bad = Misleads(screen, step, m, line, lesson); !bad.empty()) { std::printf("     %s, but the help says: %s (%s)\n", m.name.c_str(), step.text.c_str(), bad.c_str()); well = false; }
			if (step.step < reached && step.bar != Window::RailBar && reached != NextStep::At::Lost && step.step != NextStep::At::Free && reached != NextStep::At::Free) { std::printf("     the help goes back: %s\n", step.text.c_str()); well = false; }
#ifdef PAGES
			static Atlas atlas;
			if (!step.text.empty()) if (const std::string bad = Crooked(StripPage(step, {}, atlas), nullptr); !bad.empty()) { std::printf("     the strip: %s\n", bad.c_str()); well = false; }
#endif
			if (StepOf(w, screen.me, nullptr, {}).text.empty()) { std::printf("     no help when all windows are closed, before %s\n", m.name.c_str()); well = false; }
			if (std::getenv("TELL") && step.text != told) std::printf("     help: %s\n", (told = step.text).c_str());
			if (step.step != NextStep::At::Free) reached = step.step;
			if (m.what == Trial::What::Done) { Check(well, std::string("the help for a new player asks for each step: ") + Trial::NameOf(line)); bool earns = false; Each(w, trial.Vehicle(), [&](const Unit &u) { earns |= u.earned + u.earned_before > 0; }); Check((step.done || (line != Trial::Line::Train && step.bar == Window::RailBar)) == earns, "and it ends when the line earns, or goes on with a railway, not before"); Check(asks < 50, "it is quick", asks); }
		}
		if (m.what == Trial::What::Done || m.what == Trial::What::Failed) {
			std::printf("%s     said last: %s. Slowest: %.0f ms, before \"%s\". %d days\n", trial.report.c_str(), screen.said.c_str(), slowest, slow.c_str(), days);
			if (m.what == Trial::What::Failed && trial.Vehicle()) for (int k = 1; k < 5; k++) { Ask a = screen.me; a.window = Window::Vehicle; a.kind = uint8_t(k); a.about = trial.Vehicle(); const Sheet s = Make(w, a); if (!s.gone) Show(s); }
			if (m.what == Trial::What::Failed && std::getenv("WHY")) {
				for (const EdgePtr &e : w.Net()->edges) if (e && e->tram) std::printf("     rails %u: %u to %u, %.0f m, kind %d\n", e->id, e->a, e->b, e->Length(), int(e->road));
				for (auto &[id, v] : w.Roads()->vehicles) for (const Strip &x : v.way) std::printf("     way of %u, head %.1f, timer %d: type %d, edge %u %s, %.1f to %.1f\n", id, v.head, int(v.timer), int(x.type), x.lane.edge, x.lane.forward ? "on" : "back", x.from, x.end);
				for (auto &[id, b] : w.Stops()->Plan()->berths) if (w.Stops()->Plan()->owners.at(b.station) == 1) std::printf("     stop %u of %u: edge %u, %.0f to %.0f, side %d\n", id, b.station, b.edge, b.from, b.to, int(b.side));
				if (line == Trial::Line::Ship) for (auto &[id, ship] : w.Fleet()->ships) if (const SeaPtr sea = w.Fleet()->SeaFor(ship.Model().size)) {
					const ShipSize &z = ship.Model().size;
					std::printf("     ship %u needs %d deep, %d wide, %d high (decimetres)\n", id, z.draught, z.beam, z.height);
					std::vector<std::pair<std::string, Vec2>> ends;
					for (auto &[no, b] : w.Stops()->Plan()->berths) if (b.kind == StopKind::Dock && w.Stops()->Plan()->owners.at(b.station) == 1) ends.push_back({"dock " + std::to_string(b.station), b.line.at(b.line.size() / 2)});
					for (auto &[no, y] : w.Fleet()->Harbour()->yards) if (y.company == 1) ends.push_back({"shipyard", y.Gate()});
					for (auto &[name, p] : ends) { const int near = sea->Nearest(p, 200); std::printf("     %s at %.0f %.0f: water number %d\n", name.c_str(), p.x, p.y, near < 0 ? -1 : sea->part[size_t(near)]); }
					for (size_t i = 0; i + 1 < ends.size(); i++) for (size_t j = i + 1; j < ends.size(); j++) {
						const Vec2 p = ends[i].second, q = ends[j].second;
						for (double t = 0; t < (q - p).Length(); t += 12) { const Vec2 m = p + (q - p) * (t / (q - p).Length()); const int at = sea->chart->IndexOf(m); if (at >= 0 && !sea->room[size_t(at)]) std::printf("     %s to %s, closed after %.0f m: %.1f m deep, %.1f m high\n", ends[i].first.c_str(), ends[j].first.c_str(), t, sea->chart->depth[size_t(at)] / 10.0, sea->chart->head[size_t(at)] / 2.0); }
					}
				}
				for (auto &[id, y] : w.Roads()->Plan()->yards) if (y.company == 1) std::printf("     depot %u: edge %u at %.0f, side %d\n", id, y.edge, y.s, int(y.side));
			}
			if (m.what == Trial::What::Failed) for (auto &[id, owner] : w.Stops()->Plan()->owners) if (owner == screen.me.company) { Ask b = screen.me; b.window = Window::Station; b.about = id; Show(Make(w, b)); }
			Check(m.what == Trial::What::Done, std::string("a whole line, only with clicks: ") + Trial::NameOf(line));
			return;
		}
		switch (m.what) {
			case Trial::What::Show: screen.Show(m.open); break;
			case Trial::What::Bar: screen.bench.Open(w, screen.me, m.open.window); break;
			case Trial::What::Press: if (!screen.Press(m.press)) std::printf("     no such button: %s\n", m.name.c_str()); break;
			case Trial::What::Land: screen.Click(m.at); break;
			case Trial::What::Turn: if (screen.bench.hand) Wheel(*screen.bench.hand, m.steps); break;
			case Trial::What::Escape: screen.Escape(); break;
			case Trial::What::Open: screen.Show(m.open); break;
			default: wait(m.days * World::MONTH / 30); days += m.days; break;
		}
	}
	Check(false, std::string("it never ends: ") + Trial::NameOf(line));
}

/** A player who does only what the strip says: presses the button with the light, clicks on the light on the land, and chooses a model in the shop. */
static void Follow(Lesson lesson)
{
	const Course &course = CourseOf(lesson);
	const Parallel threads = Threads;
	const NewWorld made = WorldFor(lesson);
	World w(made.make(threads), threads);
	const std::string wrong = made.then ? made.then(w, threads) : "";
	Check(wrong.empty(), std::string(course.name) + ": its world is made " + wrong);
	w.Do({1, Settle{}}, threads);
	w.changed.clear();
	Screen screen{w, {}, {}, {}, {}, {}, {}, {}, {}};
	screen.me.company = 1; screen.me.player = 1; screen.me.taste = std::make_shared<Taste>();
	if (lesson == Lesson::Signals) {
		for (int i = 0; i < World::MONTH * 6; i++) { w.Step(&threads); w.changed.clear(); }
		size_t drive = 0, wait = 0;
		for (const auto &[id, t] : w.Rail()->trains) (t.Moves() ? drive : wait) += !t.stopped;
		Check(drive == 1 && wait == 1, "without signals one train drives, and the other waits in the depot for half a year");
	}
	FirstLine first;
	first.lesson = lesson;
	std::string last;
	int clicks = 0, still = 0, lit = 0;
	const uint64_t began = w.tick;
	for (;;) {
		const Trial::View v = screen.View();
		const NextStep s = first.Look(w, screen.me, v.hand, v.open);
		if (s.text != last) {
			std::printf("     %s\n", s.text.c_str()); last = s.text; still = 0;
#ifdef PAGES
			static Atlas atlas;
			static int number = 0;
			atlas.Set(2, rv::art::Mood::Day);
			const Page strip = StripPage(s, {}, atlas);
			if (const std::string bad = Crooked(strip, nullptr); !bad.empty()) Check(false, "the strip: " + bad);
			if (const char *folder = std::getenv("RV_PNG")) { Canvas canvas(int(strip.wide * 2), int(strip.high * 2), 0x7E9A5Au); Draw(canvas, atlas, strip, nullptr, {}, 0, 0); canvas.Write(std::string(folder) + "/strip-" + std::to_string(++number) + ".png"); }
#endif
		}
		if (s.done) break;
		/* Time passes while somebody reads and clicks. */
		const bool waits = s.step == NextStep::At::Rides;
		for (int i = 0; i < (waits ? 200 : 20); i++) { w.Step(&threads); w.changed.clear(); }
		if (s.text.empty() || ++still > (waits ? 400 : 12)) { Check(false, std::string(course.name) + ": it goes on after \"" + s.text + "\" " + screen.said); return; }
		if (waits) continue;
		clicks++;
		const auto shop = std::find_if(screen.open.begin(), screen.open.end(), [](const Ask &a) { return a.window == Window::Shop; });
		if (s.bar != Window::None) screen.bench.Open(w, screen.me, s.bar);
		else if (s.step == NextStep::At::Buy && shop != screen.open.end() && s.text.find("choose ") == std::string::npos) {
			/* What to buy is the choice of the player: the first one that fits. */
			const Kind kind = Kind(shop->kind);
			const size_t has = shop->filter.size() > BASKET ? shop->filter.size() - BASKET : 0;
			const Cargo load = lesson == Lesson::Freight || lesson == Lesson::Railway ? Cargo::Grain : Cargo::People;
			const auto sheds = ShedsOf(w, kind, 1);
			int model = -1;
			for (size_t n = 0; n < ModelsOf(kind) && model < 0; n++) if (const Model m = ModelOf(kind, uint16_t(n)); NotHere(w, 1, sheds.back(), uint16_t(n)).empty() && (kind == Kind::Train && !has ? m.leads && m.partner < 0 : m.load == load)) model = int(n);
			if (shop->Filter(SHOWN) != model + 1) screen.Press([&](const Act &a) { return a.commands.empty() && a.go && a.go->window == Window::Shop && a.go->Filter(SHOWN) == model + 1 && a.go->filter.size() >= BASKET; });
			else if (kind == Kind::Train && has < 5) screen.Press([&](const Act &a) { return a.commands.empty() && a.go && a.go->window == Window::Shop && a.go->filter.size() == BASKET + has + 1; });
			else screen.Press(s.press);
		}
		else if (s.press) { if (!screen.Press(s.press)) { Check(false, std::string(course.name) + ": there is no such button: " + s.text); return; } }
		else if (s.at && screen.Now()) { lit++; screen.Click(*s.at); }
		else if (s.at) {
			for (const Kind k : {Kind::Road, Kind::Train, Kind::Ship, Kind::Plane}) for (const Shed &d : ShedsOf(w, k, 1)) if ((d.p - *s.at).Length() < 30) { Ask a = screen.me; a.window = Window::Shed; a.kind = uint8_t(k); a.about = d.id; screen.Show(a); }
		}
		else if (s.step == NextStep::At::Free) screen.Escape();
		else { Check(false, std::string(course.name) + ": it shows where to click: " + s.text); return; }
	}
	Check(true, std::string(course.name) + ": done by following the light");
	std::printf("     %d clicks, %d of them on the land, %.1f minutes\n", clicks, lit, double(w.tick - began) * World::STEP / 60);
	first.over = true;
	Check(first.Look(w, screen.me, nullptr, {}).text.empty(), "after it there is no more help");
}

/** The same clicks by somebody who joined the game of another player, over a real line inside this computer: every command goes to the host first. */
static void PlayAsGuest(std::unique_ptr<World> world, Trial::Line line)
{
	Together host("trial 1", Threads), guest("trial 1", Threads);
	auto frame = [&](double seconds) { host.Update(seconds); guest.Update(seconds); for (Together *t : {&host, &guest}) if (World *w = t->Now()) w->changed.clear(); std::this_thread::sleep_for(std::chrono::milliseconds(1)); };
	auto until = [&](const std::function<bool()> &good, double seconds) { for (const double end = Now() + 40000; Now() < end;) { if (good()) return true; frame(seconds); } return good(); };
	auto press = [&](Together &t, Window window, const std::string &what, const Given &g) {
		Ask a; a.window = window; a.company = t.Company(); a.player = t.Player();
		const Sheet s = t.Make(a);
		for (const Part &p : s.parts) for (const Button &b : p.buttons) if (b.text == what || b.tip == what) { const Act act = b.Do(g); if (act.run) act.run(); for (const Command &c : act.commands) t.Do(c); return true; }
		return false;
	};
	host.save_every = guest.save_every = 0;
	host.Begin(std::move(world), 1);
	Given port;
	port.number = 28490 + int(line);
	press(host, Window::Play, "Only to change when another program uses this number", port);
	const std::string no = host.Open();
	Check(no.empty(), "the host is open " + no);
	guest.Join("127.0.0.1:" + std::to_string(port.number));
	Check(until([&] { return guest.Is() == Together::Role::Guest && guest.Now() && guest.Status().empty(); }, 0.004), "the guest is in " + guest.Status());
	if (guest.Is() != Together::Role::Guest) return;
	press(guest, Window::Players, "New company", {});
	Check(until([&] { return guest.Company() > 1; }, 0.004), "with a company of its own", guest.Company());
	Screen screen{*guest.Now(), {}, {}, {}, {}, {}, {}, {}, {}};
	screen.me.company = guest.Company(); screen.me.player = guest.Player();
	screen.order = [&](const Command &c) { return guest.Do(c); };
	guest.answered = [&](uint32_t number, const Result &r) { screen.Answered(number, r); };
	Play(screen, line, [&](int steps) {
		const uint64_t to = guest.Now()->tick + std::max(steps, 2);
		if (steps > 20) host.Speed(1000);
		until([&] { return guest.Now()->tick >= to; }, World::STEP);
		if (steps > 20) host.Speed(100);
	});
	Check(screen.waits.empty() && screen.answers > 5, "the host answered every click", screen.answers);
	host.Pause(true);
	Check(until([&] { return guest.Paused() && guest.Now()->tick == host.Now()->tick; }, 0.004), "both stand still at the same moment", double(host.Now()->tick) - double(guest.Now()->tick));
	Check(guest.Now()->Digest() == host.Now()->Digest(), "both have the same world");
	guest.answered = nullptr;
}

} // namespace rvui

int main(int argc, char **argv)
{
	using namespace rvui;
	/* All: one after the other in one world, as the game does it with -RvLines. "guest_": by a guest, each in a world of its own. */
	std::string part = argc > 1 ? argv[1] : "all";
	const bool beside = part.starts_with("beside_");
	if (beside) part = part.substr(7);
	const bool guest = part.starts_with("guest_");
	if (guest) part = part.substr(6);
	const Parallel threads = Threads;
	std::unique_ptr<World> w;
	auto wait = [&](int steps) { for (int n = 0; n < steps; n++) { w->Step(&threads); w->changed.clear(); } };
	for (int i = 0; i < int(Trial::Line::COUNT); i++) if (part == "all" || part == Trial::NameOf(Trial::Line(i))) {
		/* A world as a new game has it: towns, industries, and nobody at work yet. */
		if (!w) {
			MapChoices c;
			c.seed = argc > 2 ? uint32_t(std::atoi(argv[2])) : std::string(argv[1]).ends_with("train") ? 7 : 5; // In 6 the nearest two industries lie in hills, with no level land for a station. c.width = c.depth = 8;
			NewGame g;
			g.map = MapPlan::Make(c, Threads);
			g.settings[Setting::FirstYear] = 1960; g.settings[Setting::Rivals] = 0; g.settings[Setting::Unlimited] = 1;
			w = std::make_unique<World>(g, Threads);
			wait(World::MONTH);
		}
		if (guest) { PlayAsGuest(std::move(w), Trial::Line(i)); w.reset(); continue; }
		Screen screen{*w, {}, {}, {}, {}, {}, {}, {}, {}};
		screen.me.company = 1; screen.me.player = 1; screen.beside = beside;
		Play(screen, Trial::Line(i), wait);
		if (beside) std::printf("     the longest look beside the world: %.0f ms\n", screen.longest);
		if (beside) { std::sort(screen.slow.rbegin(), screen.slow.rend()); for (size_t n = 0; n < screen.slow.size() && n < 4; n++) std::printf("     %.1f ms: %s\n", screen.slow[n].first, screen.slow[n].second.c_str()); }
	}
	static const char *const LESSONS[] = {"", "learn_bus", "learn_freight", "learn_railway", "learn_signals", "learn_ship", "learn_aircraft"};
	static_assert(std::size(LESSONS) == size_t(Lesson::COUNT));
	for (int i = 1; i < int(Lesson::COUNT); i++) if (part == LESSONS[i]) Follow(Lesson(i));
	/* The first map: a bus line, and then the lesson of the railway. */
	if (part == "lesson") {
		w = std::make_unique<World>(TheFirstGame(Threads), Threads);
		wait(World::MONTH);
		FirstLine help;
		Screen screen{*w, {}, {}, {}, {}, {}, {}, {}, {}};
		screen.me.company = 1; screen.me.player = 1;
		Play(screen, Trial::Line::Bus, wait, &help);
		screen.open.clear();
		const std::string next = help.Look(*w, screen.me, nullptr, {}).text;
		Check(next.find("bring grain from the farm to the mill") != std::string::npos, "the lesson is about the farm and the mill: " + next);
		Play(screen, Trial::Line::Train, wait, &help);
		Check(FirstLine().Look(*w, screen.me, nullptr, {}).text.empty(), "whoever has a railway gets no lesson");
		/* In the toy world most works need two things. With real stocks they stop after a year with only one of them. */
		NewGame toys;
		MapChoices c; c.seed = 3; c.width = c.depth = 8; c.climate = Climate::Toy; c.first_year = 1950;
		toys.map = MapPlan::Make(c, Threads); toys.settings[Setting::Rivals] = 0; toys.settings[Setting::RealStocks] = 1;
		w = std::make_unique<World>(toys, Threads);
		FirstLine other;
		Screen there{*w, {}, {}, {}, {}, {}, {}, {}, {}};
		there.me.company = 1; there.me.player = 1;
		Play(there, Trial::Line::Bus, wait, &other);
		there.open.clear();
		const std::string toy = other.Look(*w, there.me, nullptr, {}).text;
		Check(toy.find("moonberries from the moonberry grove to the jam kitchen") != std::string::npos, "a works that needs nothing else: " + toy);
	}
	std::printf("%d failed\n", failures);
	return failures != 0;
}

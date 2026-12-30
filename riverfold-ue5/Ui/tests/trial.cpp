// Whole lines, built only with the clicks of a player: rvui/trial.h, without a picture. What the game does with the mouse, this does with the same acts.
#include "look.h"
#include "rvui/trial.h"
#include "rvui/vehicles.h"

namespace rvui {

/** The screen of a player: the bars, a tool of a window, and the open windows. As ARvPlayer in the game. */
struct Screen {
	World &w;
	Ask me;
	Bench bench;
	std::optional<Hand> hand;              ///< Of a window, such as "Add stops".
	std::vector<Ask> open;
	std::string said;

	const Hand *Now() const { return this->hand ? &*this->hand : this->bench.hand ? &*this->bench.hand : nullptr; }
	Trial::View View() const
	{
		Trial::View v{this->w, this->me, this->Now(), this->open};
		if (this->bench.bar.window != Window::None) v.open.push_back(this->bench.bar);
		return v;
	}
	void Show(const Ask &a)
	{
		if (IsTool(a.window)) { this->hand = Take(this->w, a); return; }
		for (Ask &o : this->open) if (o.window == a.window) { o = a; return; }
		this->open.push_back(a);
	}
	bool Carry(const Act &act)
	{
		uint32_t made = 0;
		const Parallel threads = Threads;
		for (const Command &c : act.commands) { const Result r = this->w.Do(c, threads); if (!r.ok) { this->said = r.message; return false; } made = r.id; }
		if (act.with_new) for (const Command &c : act.with_new(made)) if (const Result r = this->w.Do(c, threads); !r.ok) { this->said = r.message; return false; }
		if (act.close) return true;
		if (act.go) { Ask to = *act.go; if (act.about_new) to.about = made; this->Show(to); }
		return true;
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
		for (size_t i = this->open.size(); i-- > 0;) for (const Act &a : All(Make(this->w, this->open[i]))) if (is(a)) return this->Carry(a);
		return false;
	}
	/** The button of the mouse goes down and up. */
	void Click(Vec2 p)
	{
		for (bool down : {true, false}) if (Hand *h = this->hand ? &*this->hand : this->bench.hand ? &*this->bench.hand : nullptr) {
			const bool of_bar = !this->hand;
			Reply r = Use(this->w, *h, {p, true, down, 400, 0.05});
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

static void Play(World &w, Trial::Line line)
{
	Screen screen{w, {}, {}, {}, {}, {}};
	const auto taste = std::make_shared<Taste>();
	screen.me.company = 1; screen.me.player = 1; screen.me.taste = taste;
	const Parallel threads = Threads;
	Trial trial(line);
	int days = 0;
	double slowest = 0;
	std::string slow;
	for (int n = 0; n < 5000; n++) {
		const double start = Now();
		const Trial::Move m = trial.Next(screen.View());
		if (Now() - start > slowest) { slowest = Now() - start; slow = m.name; }
		if (m.what == Trial::What::Done || m.what == Trial::What::Failed) {
			std::printf("%s     said last: %s. Slowest: %.0f ms, before \"%s\". %d days\n", trial.report.c_str(), screen.said.c_str(), slowest, slow.c_str(), days);
			if (m.what == Trial::What::Failed && trial.Vehicle()) for (int k = 1; k < 5; k++) { Ask a = screen.me; a.window = Window::Vehicle; a.kind = uint8_t(k); a.about = trial.Vehicle(); const Sheet s = Make(w, a); if (!s.gone) Show(s); }
			if (m.what == Trial::What::Failed && std::getenv("WHY")) {
				for (const EdgePtr &e : w.Net()->edges) if (e && e->tram) std::printf("     rails %u: %u to %u, %.0f m, kind %d\n", e->id, e->a, e->b, e->Length(), int(e->road));
				for (auto &[id, v] : w.Roads()->vehicles) for (const Strip &x : v.way) std::printf("     way of %u, head %.1f, timer %d: type %d, edge %u %s, %.1f to %.1f\n", id, v.head, int(v.timer), int(x.type), x.lane.edge, x.lane.forward ? "on" : "back", x.from, x.end);
				for (auto &[id, b] : w.Stops()->Plan()->berths) if (w.Stops()->Plan()->owners.at(b.station) == 1) std::printf("     stop %u of %u: edge %u, %.0f to %.0f, side %d\n", id, b.station, b.edge, b.from, b.to, int(b.side));
				for (auto &[id, y] : w.Roads()->Plan()->yards) if (y.company == 1) std::printf("     depot %u: edge %u at %.0f, side %d\n", id, y.edge, y.s, int(y.side));
			}
			if (m.what == Trial::What::Failed) for (auto &[id, owner] : w.Stops()->Plan()->owners) if (owner == 1) { Ask b = screen.me; b.window = Window::Station; b.about = id; Show(Make(w, b)); }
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
			default: for (int i = 0; i < m.days * World::MONTH / 30; i++) { w.Step(&threads); w.changed.clear(); } days += m.days; break;
		}
	}
	Check(false, std::string("it never ends: ") + Trial::NameOf(line));
}

} // namespace rvui

int main(int argc, char **argv)
{
	using namespace rvui;
	/* All: one after the other in one world, as the game does it with -RvLines. */
	const std::string part = argc > 1 ? argv[1] : "all";
	std::optional<World> w;
	for (int i = 0; i < int(Trial::Line::COUNT); i++) if (part == "all" || part == Trial::NameOf(Trial::Line(i))) {
		/* A world as a new game has it: towns, industries, and nobody at work yet. */
		if (!w) {
			MapChoices c;
			c.seed = argc > 2 ? uint32_t(std::atoi(argv[2])) : 5; c.width = c.depth = 8;
			NewGame g;
			g.map = MapPlan::Make(c, Threads);
			g.settings[Setting::FirstYear] = 1960; g.settings[Setting::Rivals] = 0; g.settings[Setting::Unlimited] = 1;
			w.emplace(g, Threads);
			const Parallel threads = Threads;
			for (int n = 0; n < World::MONTH; n++) { w->Step(&threads); w->changed.clear(); }
		}
		Play(*w, Trial::Line(i));
	}
	std::printf("%d failed\n", failures);
	return failures != 0;
}

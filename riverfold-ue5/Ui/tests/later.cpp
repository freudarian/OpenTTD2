// Clicks of a guest that wait for the host: found again in the window of then, and never made from the list of before.
#include "look.h"
#include "rvui/black_box.h"
#include "rvui/later.h"
#include "rvui/vehicles.h"

namespace rvui {

static std::string All(const Act &a) { std::string s; for (const Command &c : a.commands) s += LineOf(c) + "\n"; return s + (a.go ? std::to_string(int(a.go->window)) + "/" + std::to_string(a.go->about) + "/" + std::to_string(a.go->other) : ""); }

/** Every place of a window is found again in the same window. */
static void TestFound(const World &w)
{
	int places = 0, windows = 0, bad = 0;
	auto look = [&](Ask a) {
		a.taste = std::make_shared<Taste>();
		const Sheet s = Make(w, a), now = Make(w, a);
		if (s.gone) return;
		windows++;
		auto button = [&](const Button &b) {
			const Clicked on = WhereIs(s, &b, nullptr);
			const auto act = Again(now, on);
			places++;
			if (!on || act.has_value() != b.enabled || (act && All(*act) != All(b.Do({})))) { if (bad++ < 5) std::printf("     window %d button %d %s\n", int(a.window), b.id, b.text.c_str()); }
		};
		auto click = [&](const Act &x) { const Clicked on = WhereIs(s, nullptr, &x); const auto act = Again(now, on); places++; if (!on || !act || All(*act) != All(x)) { if (bad++ < 5) std::printf("     window %d a click: part %d row %llu cell %llu\n%s\n%s\n", int(a.window), on.part, (unsigned long long)on.row, (unsigned long long)on.cell, All(x).c_str(), act ? All(*act).c_str() : "none"); } };
		for (const Part &p : s.parts) {
			for (const Button &b : p.buttons) if (b.input.need != Need::File) button(b);
			for (const Row &r : p.rows) { for (const Button &b : r.buttons) button(b); if (r.act) click(*r.act); for (const Cell &c : r.cells) if (c.act) click(*c.act); }
		}
	};
	auto of = [&](Window window, uint8_t company, Kind kind = Kind::All, uint32_t about = 0) { Ask a; a.window = window; a.company = company; a.kind = uint8_t(kind); a.about = about; look(a); };
	for (auto &[id, c] : w.Money()->companies) for (const Window window : {Window::Fleet, Window::Company, Window::Books, Window::Settings, Window::Towns, Window::Stations, Window::Groups}) of(window, id);
	int n = 0;
	for (auto &[id, v] : w.Roads()->vehicles) if (n++ % 9 == 0) for (const Window window : {Window::Vehicle, Window::Orders, Window::Times}) of(window, v.company, Kind::Road, id);
	for (auto &[id, v] : w.Rail()->trains) for (const Window window : {Window::Vehicle, Window::Orders, Window::Times}) of(window, v.company, Kind::Train, id);
	for (auto &[id, d] : w.Rail()->Plan()->depots) of(Window::Shed, d.company, Kind::Train, id);
	Check(!bad && places > 1000, "every place of a window is found again", places);
	Check(!Again(Sheet(), Clicked()) && !WhereIs(Sheet(), nullptr, nullptr), "nothing is found in nothing");
}

/** Two quick clicks that each take an order away. */
static void TestTwice(World &w)
{
	uint32_t id = 0;
	uint8_t company = 0;
	std::vector<Order> orders;
	for (auto &[i, v] : w.Roads()->vehicles) if (const auto &o = rv::ItemOf(w.Roads()->lists, v.list).orders; o.size() >= 2) { id = i; company = v.company; orders = o; break; }
	if (!id) { Check(false, "a vehicle with orders"); return; }
	auto now = [&] { return rv::ItemOf(w.Roads()->lists, w.Roads()->vehicles.at(id).list).orders; };
	Ask ask;
	ask.window = Window::Orders; ask.kind = uint8_t(Kind::Road); ask.about = id; ask.company = company;
	auto four = [&] { std::vector<Order> all; for (int i = 0; i < 4; i++) { all.push_back(orders[size_t(i) % 2]); } all[1].load = Loading::FullAny; all[3].load = Loading::Nothing; w.Do(By(ask, TrafficCommand{SetOrders{id, all}}), Threads); return all; };
	const std::vector<Order> all = four();
	Check(now().size() == 4, "a list of four");
	/* The button that takes the first order away, in the list or in the window. */
	const Sheet old = Make(w, ask);
	const Button *drop = nullptr;
	auto drops = [&](const Button &b) {
		if (!b.enabled || b.input.need != Need::Nothing || b.act.commands.size() != 1) return false;
		const auto *t = std::get_if<TrafficCommand>(&b.act.commands[0].what);
		const auto *s = t ? std::get_if<SetOrders>(t) : nullptr;
		return s && s->orders.size() == 3 && s->orders[0] == all[1];
	};
	for (const Part &p : old.parts) { for (const Button &b : p.buttons) if (!drop && drops(b)) drop = &b; for (const Row &r : p.rows) for (const Button &b : r.buttons) if (!drop && drops(b)) drop = &b; }
	if (!drop) { Ask chosen = ask; chosen.other = 1; static Sheet with; with = Make(w, chosen); for (const Part &p : with.parts) for (const Button &b : p.buttons) if (!drop && drops(b)) drop = &b; if (drop) { ask = chosen; const Clicked on = WhereIs(with, drop, nullptr); const Act stale = drop->act;
		/* As it was: both clicks are made from the same old list. */
		w.Do(stale.commands[0], Threads);
		const Result late = w.Do(stale.commands[0], Threads);
		Check(now().size() == 3 && !late.ok && late.message.starts_with("Somebody else changed"), "without waiting the second click is refused, with the reason: " + late.message, double(now().size()));
		four();
		w.Do(stale.commands[0], Threads);
		const auto second = Again(Make(w, ask), on);
		Check(second && second->commands.size() == 1, "the button is there again");
		if (second) w.Do(second->commands[0], Threads);
		Check(now().size() == 2 && now()[0] == all[2] && now()[1] == all[3], "with waiting both orders are gone", double(now().size()));
		return;
	} }
	Check(drop != nullptr, "a button that takes an order away");
	if (!drop) return;
	const Clicked on = WhereIs(old, drop, nullptr);
	w.Do(drop->act.commands[0], Threads);
	const Result late = w.Do(drop->act.commands[0], Threads);
	Check(now().size() == 3 && !late.ok && late.message.starts_with("Somebody else changed"), "without waiting the second click is refused, with the reason: " + late.message, double(now().size()));
	/* While times are measured the list changes by itself: that is nobody's change. */
	w.Do(By(ask, TrafficCommand{FillTimes{id, true}}), Threads);
	Check(w.Do(drop->act.commands[0], Threads).ok, "not while times are measured");
	w.Do(By(ask, TrafficCommand{FillTimes{id, false}}), Threads);
	four();
	w.Do(drop->act.commands[0], Threads);
	if (const auto second = Again(Make(w, ask), on)) w.Do(second->commands[0], Threads);
	Check(now().size() == 2 && now()[0] == all[2] && now()[1] == all[3], "with waiting both orders are gone", double(now().size()));
}

} // namespace rvui

int main()
{
	std::setvbuf(stdout, nullptr, _IONBF, 0); // Not _IOLBF: with size 0 Windows ends the program.
	const auto w = rvui::Busy(3);
	rvui::TestFound(*w); rvui::TestTwice(*w);
	std::printf("%d failed\n", failures);
	return failures != 0;
}

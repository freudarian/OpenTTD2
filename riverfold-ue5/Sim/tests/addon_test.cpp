// Riverfold: checks of add-ons. addon_test PART runs one part.
#include "common.h"
#include "rv/language.h"
#include "rv/addon.h"
#include "rv/addon_files.h"
#include "rv/save.h"
#include <fstream>
#include <sstream>

static std::string Example()
{
	std::ifstream in(std::string(RV_SOURCE) + "/../AddOns/alpine-valley/addon.txt", std::ios::binary);
	std::stringstream all;
	all << in.rdbuf();
	return all.str();
}
static std::string Show(const std::vector<AddOnProblem> &all) { std::string s; for (const AddOnProblem &p : all) s += p.addon + ":" + std::to_string(p.line) + " " + p.text + " | "; return s; }
static std::string Head(const std::string &key) { return "addon " + key + "\nname A\nmaker B\nlicense CC0\n"; }

/** Mistakes give a sentence and the right line, and never a crash. */
static void TestWrong()
{
	struct Case { const char *text; int line; } cases[] = {
		{"train x\n\tlike badger\n\tspeed fast\n", 7}, {"train x\n\tlike badger\n\tspeed 9000\n", 7}, {"train x\n\tlike unicorn\n", 6}, {"train x\n\tspeed 50\n", 5},
		{"train x\n\tlike badger\n\twings 2\n", 7}, {"train X y\n\tlike badger\n", 5}, {"change train unicorn\n\tspeed 50\n", 5}, {"cargo cheese\n\tprice 5\n", 5}, {"cargo parcels\n\tlike mail\n", 5},
		{"\tspeed 50\n", 5}, {"dragon x\n", 5}, {"file sound horn ../../secret.ogg\n", 5}, {"file sound horn C:/x.ogg\n", 5}, {"needs other\n", 0}, {"train x\n\tlike badger\n\tprice 100 x cheap\n", 7},
		{"industry x\n\tlike mill\n\trecipe 90 : 1 dragons > 1 food\n", 7}, {"industry x\n\tlike mill\n\ttype producer\n", 5}, {"industry x\n\tlike mill\n\tplace offshore\n", 5}, {"industry x\n\tlike oil-rig\n\tsite 90 44\n", 5},
		{"ship x\n\tlike otter\n\tbeam 20\n", 5}, {"ship x\n\tlike otter\n\tlength 90\n", 5}, {"ship x\n\tlike otter\n\tdraught 9\n", 7}, {"aircraft x\n\tlike swan\n\twings 70\n", 7}, {"aircraft x\n\tlike hoverfly\n\trunway 300\n", 7},
		{"station x\n\tlike halt\n\ttracks 4 2\n", 5}, {"station x\n\tlike halt\n\tfor nothing\n", 5},
		{"names x\n\tfirst A, B\n", 5}, {"house x\n\tlike cottage\n\tfloors 5 2\n", 5}, {"train x\n\tlike badger\n\tprice 1e9\n", 7}, {"train x\n\tlike badger\n\tpicture /etc/passwd\n", 7}, {"train x\n\tlike badger\ntrain x\n\tlike badger\n", 7},
		{"track x\n\tlike plain\n\tspeed 5\n", 5}, {"bridge x\n\tlike the-usual-kind\n", 6}, {"change track monorail\n\tspeed 5\n", 5}, {"train x\n\tlike badger\n\ttrack air\n", 7},
		{"setting a 5 10 20 1 Wrong\n", 5}, {"train x\n\tlike badger\n\tonly nothing 1\n", 7}, {"train x\n\tlike badger\n\tpower 0\n", 5}, {"road x\n\tlike swallowtail\n\tlength 8\n", 5},
	};
	int bad = 0;
	for (const Case &c : cases) {
		std::vector<AddOnProblem> wrong;
		const auto made = MakeCatalog({{Head("a") + c.text, {}}}, wrong);
		if (made || wrong.empty() || wrong[0].line != c.line) { bad++; std::printf("  %s -> %s\n", c.text, Show(wrong).c_str()); }
	}
	Check(bad == 0, "mistakes give the right line", bad);
	/* Broken pieces of a good one. */
	const std::string good = Example();
	Random r{5};
	int fine = 0;
	for (int i = 0; i < 3000; i++) {
		std::string t = good;
		const int times = 1 + int(r.Below(4));
		for (int k = 0; k < times; k++) {
			const size_t at = r.Below(uint32_t(t.size()));
			const uint32_t what = r.Below(4);
			const uint32_t long_ = r.Below(30);
			const char sign = char(r.Below(256));
			if (what == 0) t[at] = sign; else if (what == 1) t.erase(at, long_); else if (what == 2) t.insert(at, t.substr(at, long_)); else t[at] = char('0' + long_ % 10);
		}
		std::vector<AddOnProblem> wrong;
		const auto made = MakeCatalog({{t, {}}}, wrong);
		if (bool(made) == !wrong.empty()) { Check(false, "neither good nor wrong"); return; }
		fine += made != nullptr;
	}
	Check(fine > 50 && fine < 2900, "3,000 damaged ones: some still work, others are refused", fine);
}

/** What Describe writes can be read again, for everything that is built in. */
static void TestLanguage()
{
	std::ifstream in(std::string(RV_SOURCE) + "/../AddOns/alpine-valley/texts/nl.txt", std::ios::binary);
	std::stringstream text;
	text << in.rdbuf();
	Language nl;
	std::vector<Language::Problem> wrong;
	Check(nl.Read(text.str(), wrong) && nl.key == "nl" && nl.Size() > 8, "the example can be read" + (wrong.empty() ? "" : ": " + wrong[0].text), double(nl.Size()));
	auto says = [&](const char *en, const char *to) { const std::string s = nl.Say(en); Check(s == to, s); };
	says("This station no longer exists.", "Dit station bestaat niet meer.");
	says("Elmwater West belongs to another company.", "Elmwater West is van een ander bedrijf.");
	says("Edelwald now takes mountain cheese.", "Edelwald neemt nu bergkaas aan.");
	says("There are 12 trains in this depot.", "In dit depot staan 12 treinen.");
	says("There are 1 trains in this depot.", "In dit depot staat 1 trein.");
	says("Nobody translated this {1}.", "Nobody translated this {1}.");
	Check(nl.Knows("Covered bridge") && !nl.Knows("Stone bridge"), "what is not known can be collected");
	Language more;
	const bool read = more.Read("en {1} of {2}\nto {2}: {1}\nen The {1} of {2} is gone.\nto {2} heeft geen {1} meer.\nen {2} for {1}\nto {1}{2}\n", wrong);
	Check(read && more.Say("The mayor of Elm of West is gone.") == "West: Elm heeft geen mayor meer.", "the longest sentence fits first: " + more.Say("The mayor of Elm of West is gone."));
	Check(more.Say("a for b") == "ba", "gaps may change their order, and touch in the translation");
	{
		Language de, pt, br;
		wrong.clear();
		const bool good = de.Read("language de\nen coal\nto Kohle\nkind f\nform of der Kohle\nen steel\nto Stahl\nkind m\nform of des Stahls\nen {1} is full.\nto {1} ist voll.\nwhen 1 f Die {1} ist voll.\nwhen 1 m Der {1} ist voll.\n"
			"en the price of {1}\nto der Preis {1.of}\nen Open\nto Offen\nin button \xC3\x96"
			"ffnen\nen {1}, {2}\nto {1}, {2}\nen ice\nto \xC3\xA9is\n", wrong)
			&& pt.Read("language pt-PT\nen Train\nto Comboio\nen Bus\nto Autocarro\nen Ship\nto Navio\n", wrong) && br.Read("language pt-BR\nones 0 1\nen Train\nto Trem\nen {1} trains\nto {1} trens\none {1} trem\n", wrong);
		Check(good, "kinds, forms and places can be read" + (wrong.empty() ? "" : ": " + wrong[0].text));
		auto is = [&](const std::string &s, const char *want) { Check(s == want, s); };
		is(de.Say("Coal is full."), "Die Kohle ist voll."); is(de.Say("Steel is full."), "Der Stahl ist voll."); is(de.Say("Elm is full."), "Elm ist voll.");
		is(de.Say("the price of coal"), "der Preis der Kohle"); is(de.Say("the price of milk"), "der Preis milk");
		is(de.Say("Open"), "Offen"); is(de.Say("Open", "button"), "\xC3\x96" "ffnen"); is(de.Say("Ice"), "\xC3\x89is");
		is(de.Say("Coal, steel, coal, steel, coal, steel, coal, coal, steel, coal"), "Kohle, Stahl, Kohle, Stahl, Kohle, Stahl, Kohle, Kohle, Stahl, Kohle");
		std::vector<Language> all{pt, br, de};
		FillBases(all);
		is(all[1].Say("Train") + all[1].Say("Bus") + all[0].Say("Train") + all[0].Say("5 trains"), "TremAutocarroComboio5 trens");
		is(br.Say("0 trains") + br.Say("1 trains") + br.Say("2 trains"), "0 trem1 trem2 trens");
		Check(Suits(all, "pt_BR.UTF-8") == 1 && Suits(all, "pt") == 0 && Suits(all, "de-AT") == 2 && Suits(all, "en_US") == -1 && Suits(all, "") == -1, "the language of the computer");
		Check(Pretend("Open").size() > 8 && Pretend("").empty(), Pretend("Open the depot of this company"));
		wrong.clear();
	}
	{
		Language l;
		const bool good = l.Read("language nl\nen {1} and {2}\nto {1} en {2}\nen Coal and steel for {1}\nto Kolen en staal voor {1}\nen coal\nto kolen\nen iron mine\nto ijzermijn\nen The {1} stops.\nto De {1} stopt.\nen {1} is full.\nto {1} is vol.\nen {1}th of {2}\nto {1}e van {2}\nen Growth of {1}\nto Groei van {1}\nen towns\nto steden\n", wrong);
		auto says = [&](const char *from, const char *to) { const std::string now = l.Say(from); if (now != to) std::printf("     \"%s\": \"%s\"\n", from, now.c_str()); return now == to; };
		Check(good && says("Coal and steel for Ashby and coal", "Kolen en staal voor Ashby en kolen") && says("The coal stops. The iron mine stops.\nCoal", "De kolen stopt. De ijzermijn stopt.\nKolen"), "the sentence that leaves the least English wins, sentence by sentence and line by line");
		Check(says("Iron mine is full.", "IJzermijn is vol.") && says("Iron mine is full. Coal.", "IJzermijn is vol. Kolen.") && says("Growth of towns", "Groei van steden"), "a capital, no full stop, and no word that is cut in two");
		l.last = [](const std::string &s) { return s + "!"; };
		Check(says("coal", "kolen!"), "and what still happens to it");
	}
	for (const char *bad : {"en {0} x\n", "en {1}{2} x\n", "en {1}\n", "to first\n", "en a {1} a {1}\n", "en a\nto {1}\n", "what is this\n", "en \xff\xfe\n", "en }\n", "en\n"}) { Language l; const size_t n = wrong.size(); Check(!l.Read(bad, wrong) && wrong.size() > n, std::string("refused: ") + (wrong.empty() ? "" : wrong.back().text)); }
	/* Nonsense must not hang or crash. */
	Random r{5};
	for (int i = 0; i < 3000; i++) {
		std::string t;
		for (int k = int(r.Below(120)); k > 0; k--) { static const char *const part[] = {"en ", "to ", "one ", "{1}", "{2}", "{", "}", " ", "a", "ab", "\n", "7", "when 1 f ", "form of ", "{1.of}", "kind f\n"}; t += part[r.Below(16)]; }
		Language l;
		l.Read(t, wrong);
		wrong.clear();
		for (const char *s : {"a", "ab ab ab", "a7a a7a", "", " a a a a a a a a a a a"}) if (l.Say(s).size() > 100000) Check(false, "too long");
	}
	Check(true, "nonsense does no harm");
}

static void TestRound()
{
	int all = 0, bad = 0;
	for (int kind = 0; kind < int(Good::COUNT); kind++) if (Good(kind) != Good::Names) for (size_t i = 0; i < Goods().from[size_t(kind)].size(); i++) {
		std::string text = Goods().Describe(Good(kind), int(i));
		if (text.empty()) continue;
		all++;
		if (Good(kind) == Good::Industry && Works(i) == Works::OilRig) continue;
		if (Good(kind) == Good::Cargo && SpecOf(Cargo(i)).group == CargoGroup::People) continue; // Nothing new can be like them.
		if (Good(kind) == Good::Track && !SpecOf(Rail(i)).from) continue; // Not made yet.
		std::vector<AddOnProblem> wrong;
		const auto made = MakeCatalog({{Head("copy") + text, {}}}, wrong);
		const std::string again = made ? made->Describe(Good(kind), int(made->from[size_t(kind)].size()) - 1) : "";
		if (again != text) { bad++; std::printf("%s---\n%s\n%s\n", text.c_str(), again.c_str(), Show(wrong).c_str()); }
	}
	Check(all > 120 && bad == 0, "everything can be written down and read again", all);

	/* A game from before the monorail: its numbers still mean the same, and the new trains stand at the end. */
	{
		std::vector<AddOnProblem> wrong;
		Catalog::Counts own{28, 17, 12, 12}, later{9999, 17, 12, 12};
		const auto old = MakeCatalog({{Example(), {}}}, wrong, &own), now = MakeCatalog({{Example(), {}}}, wrong);
		bool same = old && now && old->trains.size() == now->trains.size() && old->from[0].size() == now->from[0].size() && old->from[0][28].key == "alpine-valley:edelweiss" && old->digest != now->digest;
		if (same) for (size_t i = 0; i < now->trains.size(); i++) {
			const int k = old->Find(Good::Train, now->from[0][i].key);
			same &= k >= 0 && std::string(old->trains[size_t(k)].name) == now->trains[i].name;
			if (!same) break;
			const int32_t p = now->trains[i].partner, q = old->trains[size_t(k)].partner;
			same &= (p < 0) == (q < 0) && (p < 0 || old->from[0][size_t(q)].key == now->from[0][size_t(p)].key) && old->from[0][size_t(old->from[0][size_t(k)].like)].key == now->from[0][size_t(now->from[0][i].like)].key;
		}
		Check(same, "an older game keeps the numbers of its trains");
		Check(!MakeCatalog({{Example(), {}}}, wrong, &later), "a game of a later version is refused: " + Show(wrong));
	}
	std::vector<AddOnProblem> none;
	const auto told = MakeCatalog({{Example(), {{"dairy", 0}}}}, none);
	bool brings = false, leaves = false;
	if (told) for (const std::string &line : told->log) { brings |= line.find("brings train edelweiss, number") != std::string::npos; leaves |= line.find("leaves out") != std::string::npos; }
	Check(brings && leaves, "the log says what came and what stayed away", told ? double(told->log.size()) : 0);

	Preset p{"My evening", {{"alpine-valley", 1, {{"cost", 80}}}, {"other", 3, {}}}}, q;
	Check(ReadPreset(WritePreset(p), q) && WritePreset(q) == WritePreset(p) && q.items.size() == 2, "a preset can be written and read");
	std::vector<std::string> missing;
	std::vector<UsedAddOn> found = Gather(q, {Example()}, missing);
	Check(found.size() == 1 && found[0].chosen.at("cost") == 80 && missing.size() == 1, missing.empty() ? "nothing missing?" : missing[0]);

	std::vector<UsedAddOn> two{{Head("b") + "needs a 2\ntrain x\n\tlike a:y\n", {}}, {Head("a") + "version 2\ntrain y\n\tlike badger\n\tname Yak\n", {}}};
	std::vector<AddOnProblem> wrong;
	Check(!MakeCatalog(two, wrong), "the one that is needed comes first: " + Show(wrong));
	PutInOrder(two); wrong.clear();
	const auto made = MakeCatalog(two, wrong);
	Check(made && made->Find(Good::Train, "b:x") > made->Find(Good::Train, "a:y"), "put in order it works " + Show(wrong));
	two.push_back({Head("c") + "against a\n", {}}); wrong.clear();
	Check(!MakeCatalog(two, wrong), "two that don't fit: " + Show(wrong));
}

static size_t OwnCount() { static const size_t n = [] { std::vector<AddOnProblem> none; return MakeCatalog({}, none)->trains.size(); }(); return n; }

static NewGame Alpine(uint32_t seed)
{
	MapChoices c;
	c.seed = seed; c.width = c.depth = 8;
	c.names = NameStyle(int(NameStyle::COUNT) + 1);
	NewGame g;
	g.map = MapPlan::Make(c, Threads);
	g.settings[Setting::Creative] = 1; g.settings[Setting::FirstYear] = 1930; g.settings[Setting::Rivals] = 0;
	return g;
}

static uint64_t Play(bool check, int days)
{
	std::vector<AddOnProblem> wrong;
	const std::vector<UsedAddOn> mine{{Example(), {{"cost", 50}}}};
	Check(UseAddOns(mine, wrong), "the example works " + Show(wrong));
	if (!wrong.empty()) return 0;
	const Catalog &all = Goods();
	uint64_t digest = 0;
	std::vector<uint8_t> saved;
	{
		World w(Alpine(4), Threads);
		if (check) {
			const int engine = all.Find(Good::Train, "alpine-valley:edelweiss");
			Check(engine >= int(OwnCount()) && all.trains[size_t(engine)].price == 19500000 && all.trains[size_t(engine)].kmh == 55, "an engine at half its price", engine);
			Check(all.trains[size_t(all.Find(Good::Train, "molehill"))].until == 1960, "a built-in one was changed");
			for (int i = 0; i < 4; i++) std::printf("  %s\n", std::next(w.Cities()->list.begin(), i)->second.name.c_str());
			int houses = 0, dairies = 0;
			for (auto &[at, list] : w.Homes()->Cells()) for (const BuildingPtr &b : *list) houses += b && b->kind > BuildingKind::COUNT;
			for (auto &[id, i] : w.Money()->industries) dairies += i.kind > Works::COUNT;
			Check(houses > 20, "chalets in the towns", houses);
			Check(dairies > 0, "dairies on the map", dairies);
			wrong.clear();
			Check(!UseAddOns({}, wrong), "no change while a game runs: " + Show(wrong));
		}
		const Parallel p = Threads;
		for (int i = 0; i < days * 50; i++) { w.Step(&p); w.changed.clear(); }
		if (check) {
			const Cargo cheese = Cargo(all.Find(Good::Cargo, "alpine-valley:cheese"));
			Check(Known(cheese) && cheese > NOTHING && TownTakes(cheese) && LikeOf(cheese) == Cargo::Food, "a new cargo", int(cheese));
			const StationStyle chalet = StationStyle(all.Find(Good::Station, "alpine-valley:mountain-chalet"));
			Check(Known(chalet) && chalet > StationStyle::COUNT && LikeOf(chalet) == StationStyle::Halt && SpecOf(chalet).from == 1890 && !Known(StationStyle::COUNT), "a new kind of station", int(chalet));
			bool built = false;
			for (const EdgePtr &road : w.Net()->edges) {
				if (!road || road->kind != Kind::Road || road->Length() < 40 || built) continue;
				const Vec2 at = road->path.At(road->Length() / 2) + road->path.Direction(road->Length() / 2).Left() * 5;
				BuildStation b;
				b.draft.kind = StopKind::Bus; b.draft.ax = b.draft.bx = int32_t(std::lround(at.x * 1000)); b.draft.ay = b.draft.by = int32_t(std::lround(at.y * 1000));
				b.draft.style = StationStyle::COUNT;
				Check(!w.Do({1, b}, Threads).ok, "a kind that is not there is refused");
				b.draft.style = chalet;
				built = w.Do({1, b}, Threads).ok;
			}
			Check(built && w.Stops()->all.begin()->second.style == chalet, "a stop that looks like it");
			bool van = false;
			for (const TrainModel &m : TrainModels()) van |= !m.engine && m.Takes(cheese);
			Check(van, "wagons that carry it");
			/* A dairy that gets animals makes cheese. */
			Economy &e = const_cast<Economy &>(*w.Money());
			for (auto &[id, i] : e.industries) if (i.kind > Works::COUNT) for (int32_t &n : i.in) n = 100;
			for (int i = 0; i < 50 * 20; i++) { w.Step(&p); w.changed.clear(); }
			Check(e.made[size_t(cheese)] > 0, "the dairy makes cheese", double(e.made[size_t(cheese)]));
		}
		digest = w.Digest();
		saved = Pack(*w.Freeze(), {}, 1, Threads);
	}
	if (!check) return digest;
	wrong.clear();
	Check(UseAddOns({}, wrong) && TrainModels().size() == OwnCount(), "after the game everything is as before");
	std::string why;
	SaveCard card;
	Check(ReadCard(saved, card, why) && card.add_ons.size() == 1 && card.add_ons[0].name == "Alpine valley", "the list of games shows the add-ons");
	{
		std::unique_ptr<World> back = Unpack(saved, Threads, why);
		Check(back && back->Digest() == digest, "a saved game brings its add-ons " + why);
		Check(Goods().used.size() == 1 && Goods().used[0].chosen.at("cost") == 50, "and what was chosen");
	}
	Check(UseAddOns({}, wrong), "and away again");
	World plain(Alpine(4), Threads);
	Check(!Unpack(saved, Threads, why), "not beside another game: " + why);
	return digest;
}

/** Other sizes, a house that stands once in each town, an industry in the sea, and a station with rules. */
static void TestMore()
{
	const std::string text = Head("more") + R"(ship pea
	like otter
	name Pea
	years 1850
	length 14
	beam 4
	draught 0.8
	height 4
aircraft gnat
	like dandelion
	name Gnat
	years 1924
	length 7.5
	wings 10
	runway 260
house observatory
	like museum
	name observatory
	size 16 14
	town hamlet
	years 1800
	once yes
	people 600
industry pearl-bank
	like oil-rig
	name pearl bank
	years 1800
	often 40
	recipe 40: > 1 fish
station long-hall
	like glass
	name Long hall
	for trains
	tracks 2 4
	length 100 200
	price 150
)";
	std::vector<AddOnProblem> wrong;
	Check(UseAddOns({{text, {}}}, wrong), "it can be used " + Show(wrong));
	if (!wrong.empty()) return;
	std::vector<uint8_t> saved;
	uint64_t digest = 0;
	{
		const Catalog &all = Goods();
		std::vector<AddOnProblem> none;
		const std::string again = all.Describe(Good::Station, all.Find(Good::Station, "more:long-hall"));
		Check(again.find("tracks 2 4") != std::string::npos && again.find("for trains\n") != std::string::npos, "it can be written again");
		NewGame g = Alpine(4);
		g.settings[Setting::Creative] = 0; g.settings[Setting::Unlimited] = 1;
		MapChoices c;
		c.seed = 5; c.width = c.depth = 8; c.sea = 45;
		g.map = MapPlan::Make(c, Threads);
		World w(g, Threads);
		const Parallel p = Threads;
		const BuildingKind house = BuildingKind(all.Find(Good::House, "more:observatory"));
		auto count = [&] {
			std::map<uint32_t, int> out;
			for (auto &[at, list] : w.Homes()->Cells()) for (const BuildingPtr &b : *list) if (b && b->kind == house) out[b->town]++;
			return out;
		};
		size_t large = 0;
		for (auto &[id, t] : w.Cities()->list) large += t.people >= 700;
		const std::map<uint32_t, int> first = count();
		bool once = true;
		for (auto [town, n] : first) once &= n == 1 && w.Cities()->list.at(town).people > 400;
		Check(once && first.size() * 3 > large * 2, "one in each larger town", double(first.size()));
		uint32_t bank = 0;
		const Works sea = Works(all.Find(Good::Industry, "more:pearl-bank"));
		for (auto &[id, i] : w.Money()->industries) if (i.kind == sea) bank = id;
		bool berth = false;
		for (auto &[id, s] : w.Stops()->Plan()->slabs) berth |= bank && s.rig == bank;
		Check(bank && berth && w.land.Water(w.Money()->industries.at(bank).site->Middle().x, w.Money()->industries.at(bank).site->Middle().y, -1000) != Terrain::NO_WATER, "a pearl bank in the sea, with places for ships", bank);
		/* Smaller ships and aircraft. */
		const ShipModel &pea = ShipModels()[size_t(all.Find(Good::Ship, "more:pea"))];
		const PlaneModel &gnat = PlaneModels()[size_t(all.Find(Good::Aircraft, "more:gnat"))];
		const SeaPtr narrow = w.Fleet()->SeaFor(pea.size), wide = w.Fleet()->SeaFor(ShipModels()[9].size);
		size_t here = 0, there = 0;
		for (size_t i = 0; i < narrow->room.size(); i++) { here += narrow->room[i] > 0; there += wide->room[i] > 0; }
		Check(FitsCanals(pea.size) && here > there && gnat.span == 100 && gnat.runway == 260, "a boat that comes nearly everywhere", double(here) / double(there));
		/* The station. */
		const StationStyle hall = StationStyle(all.Find(Good::Station, "more:long-hall"));
		Random r{3};
		int built = 0;
		std::string few, tall, bus;
		for (int k = 0; k < 4000 && !built; k++) {
			const double x = r.Below(6000);
			const double y = r.Below(6000);
			BuildStation b;
			StationDraft &d = b.draft;
			d.style = hall; d.tracks = 2; d.join = JOIN_NONE;
			d.ax = Mm(x - 3000); d.ay = Mm(y - 3000); d.bx = d.ax + 150000; d.by = d.ay;
			auto draw = [&](const StationDraft &one) { return PlanStation(w.Here(), w.Stops()->Plan(), 1, one, {-4000, -4000, 4000, 4000}, w.Around().get()); };
			const StationPlan plan = draw(d);
			if (!plan.ok) continue;
			StationDraft other = d;
			other.style = StationStyle::Glass;
			Check(plan.cost > 100000 && std::abs(double(plan.cost) - double(draw(other).cost) * 1.5) < 2, "it costs half as much again", double(plan.cost) / 100);
			other = d; other.tracks = 1; few = draw(other).problem;
			other = d; other.bx = d.ax + 60000; tall = draw(other).problem;
			built = w.Do({1, b}, Threads).ok;
		}
		Check(built && few == "Long hall has 2 to 4 tracks." && tall == "Long hall needs platforms of at least 100 m.", few + " " + tall);
		for (int i = 0; i < 2000; i++) { w.Step(&p); w.changed.clear(); }
		for (auto [town, n] : count()) once &= n == 1;
		Check(once, "and still one");
		digest = w.Digest();
		saved = Pack(*w.Freeze(), {}, 1, Threads);
	}
	Check(UseAddOns({}, wrong), "away");
	std::string why;
	{ const std::unique_ptr<World> back = Unpack(saved, Threads, why); Check(back && back->Digest() == digest, "saved " + why); }
	UseAddOns({}, wrong);
}

static void TestSame()
{
	static constexpr uint64_t EXPECTED = 0x6059e23250529b72;
	const uint64_t now = Play(false, 60);
	std::printf("  0x%016llx\n", (unsigned long long)now);
	Check(now == EXPECTED, "a game with add-ons is the same as on other computers");
}

/** Pictures and sounds that go from one computer to another. What comes may be made by somebody who means harm. */
static void TestFiles()
{
	namespace fs = std::filesystem;
	const fs::path base = fs::temp_directory_path() / ("riverfold-addons-" + secret::TextOf(secret::RandomKey()).substr(0, 12)), host = base / "host", guest = base / "guest";
	auto bytes = [](std::string_view s) { return std::vector<uint8_t>(s.begin(), s.end()); };
	auto put = [&](const fs::path &file, const std::vector<uint8_t> &b) { fs::create_directories(file.parent_path()); std::ofstream out(file, std::ios::binary); out.write(reinterpret_cast<const char *>(b.data()), std::streamsize(b.size())); };
	auto model = [&](std::string words) {
		while (words.size() % 4) words += ' ';
		std::vector<uint8_t> b = bytes("glTF");
		for (uint32_t n : {uint32_t(2), uint32_t(20 + words.size()), uint32_t(words.size()), 0x4E4F534Au}) for (int i = 0; i < 4; i++) b.push_back(uint8_t(n >> (8 * i)));
		b.insert(b.end(), words.begin(), words.end());
		return b;
	};
	const std::vector<uint8_t> good = model("{\"asset\":{\"version\":\"2.0\"}}"), sound = bytes("OggS and more"), words = bytes("language nl\nname Nederlands\n");
	struct Try { const char *path; std::vector<uint8_t> bytes; bool may; } tries[] = {
		{"a/b.glb", good, true}, {"b.glb", model("{\"buffers\":[{\"uri\":\"../../secret\"}]}"), false}, {"b.glb", model("{\"\\u0075ri\":\"x\"}"), false}, {"b.glb", bytes("glTF"), false},
		{"x.ogg", sound, true}, {"x.ogg", good, false}, {"t.txt", words, true}, {"t.txt", {'a', 0, 'b'}, false}, {"t.txt", {}, false}, {"p.png", bytes("\x89PNG\r\n\x1a\n.."), true}, {"p.jpg", bytes("\xff\xd8\xff"), true}, {"w.wav", bytes("RIFF1234WAVE"), true},
		{"run.exe", bytes("MZ"), false}, {"x.dll", sound, false}, {"x", sound, false}, {"../x.ogg", sound, false}, {"a/../x.ogg", sound, false}, {"/x.ogg", sound, false}, {"a//x.ogg", sound, false}, {"a\\x.ogg", sound, false}, {"C:x.ogg", sound, false},
		{"con.ogg", sound, false}, {"a/COM1.x.ogg", sound, false}, {"a./x.ogg", sound, false}, {".hidden/x.ogg", sound, false}, {"x.ogg.", sound, false}, {"addon.txt", words, false}, {"Addon.TXT", words, false},
	};
	for (const Try &t : tries) { const std::string no = WhyNotFile(t.path, t.bytes); Check(no.empty() == t.may, std::string(t.path) + " " + no); }

	const std::string text = Head("horns") + "version 3\nfile sound horn sounds/horn.ogg\nfile sound bad sounds/bad.exe\nfile sound gone sounds/gone.ogg\ntrain loud\n\tlike badger\n\tpicture models/loud.glb\n";
	const std::vector<UsedAddOn> used{{text, {}}};
	put(host / "my horns" / "addon.txt", bytes(text)); put(host / "my horns" / "sounds" / "horn.ogg", sound); put(host / "my horns" / "sounds" / "bad.exe", bytes("MZ")); put(host / "my horns" / "models" / "loud.glb", good);
	std::vector<std::string> left;
	const std::vector<AddOnFile> stock = StockOf(host, used, left);
	Check(stock.size() == 2 && left.size() == 2, "two files can be given, two cannot", double(stock.size()));
	for (const std::string &l : left) std::printf("     %s\n", l.c_str());
	std::vector<LackingAddOn> lacks = Lacking(guest, used);
	Check(lacks.size() == 1 && !lacks[0].here && lacks[0].paths.size() == 4 && lacks[0].version == 3, lacks.empty() ? "nothing" : lacks[0].Text());
	Check(Lacking(guest, {{Head("plain") + "train x\n\tlike badger\n", {}}}).empty(), "without files nothing can be missing");
	/* An older one of the same name stays as it is. */
	put(guest / "horns" / "addon.txt", bytes(Head("horns"))); put(guest / "horns" / "sounds" / "horn.ogg", bytes("OggS old"));
	for (const AddOnFile &f : stock) { const std::string no = PutFile(guest, text, f.note, *f.bytes); Check(no.empty(), "it arrives " + no); }
	lacks = Lacking(guest, used);
	Check(lacks.size() == 1 && lacks[0].here && lacks[0].paths.size() == 2, lacks.empty() ? "nothing" : lacks[0].Text());
	left.clear();
	const std::vector<AddOnFile> again = StockOf(guest, used, left);
	Check(again.size() == 2 && *again[0].bytes == *stock[0].bytes && *again[1].bytes == *stock[1].bytes && AddOnsIn(guest).size() == 2, "the same files, beside the older version");
	Check(fs::file_size(guest / "horns" / "sounds" / "horn.ogg") == 8, "and that one is untouched");

	/* What a false host could send. */
	auto refused = [&](FileNote n, const std::vector<uint8_t> &b, const char *what) { n.size = uint32_t(b.size()); n.print = secret::Sha256(b.data(), b.size()); const std::string no = PutFile(guest, text, n, b); Check(!no.empty(), std::string(what) + ": " + no); };
	refused({"horns", "sounds/other.ogg", 0, {}}, sound, "a file that the add-on does not name");
	refused({"horns", "sounds/bad.exe", 0, {}}, bytes("MZ"), "a program");
	refused({"horns", "../horn.ogg", 0, {}}, sound, "outside the folder");
	refused({"other", "sounds/horn.ogg", 0, {}}, sound, "another add-on");
	refused({"horns", "sounds/gone.ogg", 0, {}}, good, "a model as a sound");
	FileNote wrong = stock[0].note;
	wrong.print[0] ^= 1;
	Check(!PutFile(guest, text, wrong, *stock[0].bytes).empty(), "another fingerprint");
	FileNote horn = stock[1].note;
	const std::vector<uint8_t> other = bytes("OggS something else");
	horn.size = uint32_t(other.size()); horn.print = secret::Sha256(other.data(), other.size());
	Check(PutFile(guest, text, horn, other).empty() && *StockOf(guest, used, left)[1].bytes == *stock[1].bytes, "what is there is never written over");
	/* A folder that is a link to somewhere else. */
	std::error_code error;
	fs::create_directories(base / "away");
	const fs::path mine = AddOnsIn(guest).back().text == text ? AddOnsIn(guest).back().folder : AddOnsIn(guest).front().folder;
	fs::remove_all(mine / "sounds", error);
	fs::create_directory_symlink(base / "away", mine / "sounds", error);
	if (!error) Check(!PutFile(guest, text, stock[1].note, *stock[1].bytes).empty() && fs::is_empty(base / "away"), "not through a link");
	size_t parts = 0;
	for (auto &f : fs::recursive_directory_iterator(guest)) parts += f.path().extension() == ".part";
	Check(parts == 0, "no halves stay behind");
	fs::remove_all(base, error);
}

int main(int count, char **args)
{
	struct Part { const char *name; std::function<void()> run; } parts[] = {{"wrong", TestWrong}, {"round", TestRound}, {"language", TestLanguage}, {"play", [] { Play(true, 60); }}, {"more", TestMore}, {"same", TestSame}, {"files", TestFiles}};
	for (const Part &p : parts) if (count < 2 || !std::strcmp(args[1], p.name)) p.run();
	std::printf("%d failed\n", failures);
	return failures != 0;
}

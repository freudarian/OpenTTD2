// Riverfold: checks of saving and loading. save_test PART runs one part. The parts are in main().
#include "common.h"
#include "rv/save.h"
#include <fstream>

static const Parallel PARALLEL = Threads;

static NewGame SmallGame(uint32_t seed, int size)
{
	MapChoices c;
	c.seed = seed; c.width = c.depth = size;
	NewGame g;
	g.map = MapPlan::Make(c, Threads);
	g.settings[Setting::Unlimited] = 1;
	g.towns.growth = 4;
	return g;
}

static std::vector<uint8_t> SaveNow(const World &w, SaveCard card = {}) { return Pack(*w.Freeze(), std::move(card), 1, Threads); }

/** Something of everything. */
static void Play(World &w, Random &r, int times, int steps)
{
	for (int i = 0; i < times; i++) {
		Command c = Wild(w, r, w.town, 600);
		if (i % 11 == 0) c.what = PlantTrees{Mm(w.town.x), Mm(w.town.y), Mm(50 + r.Below(200)), TreeKind::Mix, 50};
		if (i % 5 == 0) {
			/* A bus stop beside a street. */
			Vec2 p = w.town + Vec2{double(r.Below(600)) - 300, double(r.Below(600)) - 300};
			if (Hit h = w.Net()->Nearest(p, 300, Kind::Road); h.edge) {
				const Edge &e = *w.Net()->GetEdge(h.edge);
				Vec2 at = e.path.At(e.Length() / 2);
				StationDraft d;
				d.kind = StopKind::Bus;
				d.ax = Mm(at.x); d.ay = Mm(at.y);
				c.what = BuildStation{d};
			}
		}
		w.Do(c, Threads);
		for (int n = 0; n < steps; n++) w.Step(&PARALLEL);
	}
}

/** The choices of the map that came with version 18. Without them a loaded game would stand on other land. */
static void TestChoices()
{
	MapChoices c;
	c.seed = 5; c.width = c.depth = 4; c.spread = Spread::Groups; c.town_number = 7; c.site_number = 11;
	NewGame g;
	g.map = MapPlan::Make(c, Threads);
	World a(g, Threads);
	std::string why;
	const std::unique_ptr<World> b = Unpack(SaveNow(a), Threads, why);
	Check(b && b->Digest() == a.Digest() && b->Map()->Digest() == a.Map()->Digest(), "a world with towns in groups comes back " + why);
	if (b) Check(b->Map()->Choices().spread == Spread::Groups && b->Map()->Choices().town_number == 7 && b->Map()->Choices().site_number == 11, "with its choices");
}

static void TestExact()
{
	const NewGame game = SmallGame(12, 4);
	World a(game, Threads);
	Random r{8};
	Play(a, r, 150, 300);
	std::printf("  %zu stations, %zu pieces of land, %zu vehicles\n", a.Stops()->all.size(), a.land.EditedTiles(), a.trains.size());
	SaveCard card;
	card.name = "Aan de Rivier";
	card.saved = 1798300000;
	card.picture = {1, 2, 3};
	card.add_ons = {{"Old wagons", "1.2"}};
	double t = Now();
	auto frozen = a.Freeze();
	double freeze = Now() - t;
	const uint64_t digest = a.Digest();
	a.Do({1, Settle{}}, Threads);
	Random ra = r, rb = r, rc = r;
	Play(a, ra, 40, 300); // Writing later gives the moment of freezing.
	const std::unique_ptr<World> c = Thaw(*frozen, Threads);
	Check(c && c->Digest() == digest, "so does a second world from that moment");
	if (c) { Play(*c, rc, 40, 300); Check(c->Digest() == a.Digest(), "which goes the same way as the first"); }
	const std::vector<uint8_t> bytes = Pack(*frozen, card, 1, Threads);
	std::string why;
	t = Now();
	std::unique_ptr<World> b = Unpack(bytes, Threads, why);
	std::printf("  %.2f MB, freezing %.2f ms, loading %.0f ms\n", double(bytes.size()) / 1e6, freeze, Now() - t);
	Check(b && b->Digest() == digest, "a loaded game is the same " + why);
	if (!b) return;
	Check(SaveNow(*b, card) == bytes, "saving it again gives the same file");
	Play(*b, rb, 40, 300);
	Check(b->Digest() == a.Digest(), "it goes on as it would have without saving");
	Check(!b->Do({9, Undo{}}, Threads).ok, "nothing to undo for others");

	Check(Healthy(*b, why), "roads and tracks are sound " + why);
	SaveCard read;
	Check(ReadCard(bytes, read, why) && read.name == card.name && read.saved == card.saved && read.picture == card.picture && read.add_ons.empty() && read.width == 4 && read.people > 0 && read.ticks == frozen->tick, "the card tells about the game");
	bool same_map = Unpack(bytes, Threads, why, {}, SmallGame(13, 4).map) != nullptr;
	Check(same_map, "another map in memory is not used");
}

static void TestDamage()
{
	World w(SmallGame(5, 2), Threads);
	Random q{3};
	Play(w, q, 20, 100);
	const std::vector<uint8_t> bytes = SaveNow(w);
	const auto map = w.Map();
	std::string why;
	Check(Unpack(bytes, Threads, why, {}, map) != nullptr, "a small game loads " + why);
	Random r{77};
	bool refused = true, told = true;
	for (int i = 0; i < 120; i++) {
		std::vector<uint8_t> bad = bytes;
		if (i % 3 == 0) bad.resize(r.Below(uint32_t(bad.size())));
		else bad[r.Below(uint32_t(i % 3 == 1 ? bad.size() : 400))] ^= uint8_t(1 + r.Below(255));
		refused &= Unpack(bad, Serial, why, {}, map) == nullptr;
		told &= !why.empty();
	}
	Check(refused && told, "damaged saves are refused with a sentence");
	std::vector<uint8_t> newer = bytes;
	newer[8]++;
	Check(!Unpack(newer, Threads, why, {}, map) && why.find("newer") != std::string::npos, "a save of a newer version is refused: " + why);
	/* With right seals but strange numbers nothing may crash. */
	int opened = 0, ill = 0;
	for (int i = 0; i < 400; i++) {
		std::vector<uint8_t> bad = bytes;
		std::vector<size_t> starts;
		auto whole = [&](size_t at) { uint64_t n = 0; for (int k = 7; k >= 0; k--) n = n << 8 | bad[at + size_t(k)]; return size_t(n); };
		for (size_t at = 12; at < bad.size(); at += 20 + whole(at + 4)) starts.push_back(at);
		const size_t at = starts[2 + r.Below(uint32_t(starts.size() - 2))], size = whole(at + 4);
		if (size == 0) continue;
		bad[at + 20 + r.Below(uint32_t(size))] ^= uint8_t(1 << r.Below(8));
		uint64_t seal = SealOf(bad.data() + at + 20, size);
		for (int k = 0; k < 8; k++) bad[at + 12 + size_t(k)] = uint8_t(seal >> (8 * k));
		const auto got = Unpack(bad, Serial, why, {}, map);
		opened += got != nullptr;
		ill += got && !Healthy(*got, why);
	}
	std::printf("  %d of 400 with one strange number opened, %d of them with something wrong in the land or the lines\n", opened, ill);
	/* Lines that do not fit together. */
	auto spoil = [&](const char *what, const std::function<void(Edge &)> &change) {
		Network net = *w.Net();
		for (size_t i = 0; i < net.edges.size(); i++) if (net.edges[i]) { auto now = std::make_shared<Edge>(*net.edges[i]); change(*now); net.edges.Change(i) = now; break; }
		Check(!net.Sound(), std::string("not sound: ") + what);
	};
	Check(w.Net()->Sound(), "the lines are sound");
	spoil("a line that ends beside its point", [](Edge &e) { for (Arc &a : e.path.arcs) a.start.x += 3; });
	spoil("a line above its point", [](Edge &e) { for (double &z : e.z) z += 2; });
	spoil("another length", [](Edge &e) { e.path.length += 1; });
	spoil("a wall in the middle", [](Edge &e) { if (e.z.size() > 2) e.z[1] += 90; else e.z[0] += 90; });
	const uint32_t before = MissedHere(), all = Missed();
	const std::map<int, int> none;
	ItemOf(none, 3);
	std::thread([&none] { ItemOf(none, 3); }).join();
	Check(MissedHere() == before + 1 && Missed() == all + 2, "what is missed counts for its own thread");
	Missed() = all;
}

/** A file made on purpose, with right seals, that asks for much more than it holds. */
static void TestGreedy()
{
	World w(SmallGame(5, 2), Threads);
	const auto map = w.Map();
	LandWork wet;
	const int middle = TILE_COUNT / 2 * TILE_COUNT + TILE_COUNT / 2;
	const LandRect r = TileRect(middle);
	map->Heights(r.x0, r.y0, TILE, wet.height.data());
	wet.keep.fill(0);
	auto level = std::make_shared<LandTile::Levels>();
	level->fill(50);
	wet.water = level;
	const TilePtr tile = std::make_shared<LandTile>(wet);
	auto loads = [&](const std::vector<int> &numbers, int large, int parts = 1) {
		std::vector<std::pair<int, TilePtr>> tiles;
		for (int n : numbers) tiles.push_back({n, tile});
		LandRoom room;
		room.large = large;
		bool good = true;
		for (int p = 0; p < parts; p++) {
			Saver s;
			SaveLand(s, *map, tiles, size_t(p), size_t(parts));
			Loader l(s.bytes);
			std::vector<std::pair<int, TilePtr>> out;
			good &= LoadLand(l, *map, out, room);
		}
		return good;
	};
	Check(loads({middle, middle + 1, middle + 2}, 3), "three wet tiles load");
	Check(!loads({middle, middle + 1, middle + 1}, 9), "the same tile twice is refused");
	Check(!loads({middle, middle + 1, middle, middle + 2}, 9, 2) && !loads({middle, middle}, 9, 2), "also in two parts");
	Check(!loads({middle, middle + 1, middle + 2}, 2), "and more wet tiles than there may be");
	Check(!loads({middle, middle + 60}, 9) && !loads({3}, 9), "and land far outside the map");
	/* The game stops the player long before its own save would be refused. */
	std::vector<LandChange> many;
	std::vector<int> changed;
	Terrain land(map);
	for (int n = 0; n < MOST_HEAVY - 10001; n++) many.push_back({n, tile, nullptr}); // Restore puts back what was before.
	Check(land.Restore(many, changed) && !land.Full(), "so much wet land may still grow");
	Check(land.Restore({{MOST_HEAVY, tile, nullptr}}, changed) && land.Full(), "and here digging stops");
	Check(land.Restore({{MOST_HEAVY, nullptr, tile}}, changed) && !land.Full(), "until some of it is gone");
	/* Lists whose few bytes ask for much memory. */
	const std::vector<uint8_t> zeros(5000, 0);
	Saver s;
	s.Number(uint32_t(zeros.size()));
	s.bytes.insert(s.bytes.end(), zeros.begin(), zeros.end());
	for (int64_t much : {int64_t(5000 * sizeof(std::string)), int64_t(5000 * sizeof(std::string)) - 1}) {
		std::atomic<int64_t> room = much;
		Loader l(s.bytes);
		l.room = &room;
		std::vector<std::string> list;
		l(list);
		Check(l.Good() == (much == int64_t(5000 * sizeof(std::string))) && list.size() == (l.Good() ? 5000 : 0), "a list gets only the memory that is left");
	}
	/* Each part but the card, the map and the land says that it is very large. */
	const std::vector<uint8_t> bytes = SaveNow(w);
	auto whole = [&](const std::vector<uint8_t> &b, size_t at) { uint64_t n = 0; for (int k = 7; k >= 0; k--) n = n << 8 | b[at + size_t(k)]; return size_t(n); };
	bool refused = true;
	int tried = 0;
	const double then = Now();
	std::string why;
	for (size_t at = 12; at < bytes.size(); at += 20 + whole(bytes, at + 4)) {
		const std::string name(bytes.begin() + long(at), bytes.begin() + long(at) + 4);
		const size_t size = whole(bytes, at + 4);
		if (name == "card" || name == "land" || size < 8) continue;
		std::vector<uint8_t> bad = bytes;
		for (int k = 0; k < 8; k++) bad[at + 20 + size_t(k)] = uint8_t((200ull << 20) >> (8 * k));
		const uint64_t seal = SealOf(bad.data() + at + 20, size);
		for (int k = 0; k < 8; k++) bad[at + 12 + size_t(k)] = uint8_t(seal >> (8 * k));
		refused &= !Unpack(bad, Serial, why, {}, map) && !why.empty();
		tried++;
	}
	Check(refused && tried > 10, "parts that say they are very large are refused: " + why, tried);
	Check(Now() - then < 2000, "at once", Now() - then);
}

static void TestFiles()
{
	World w(SmallGame(5, 2), Threads);
	const std::filesystem::path folder = std::filesystem::temp_directory_path() / "riverfold_save_test", file = folder / "game.save";
	std::filesystem::remove_all(folder);
	std::filesystem::create_directories(folder);
	std::string why;
	SaveCard card, read;
	std::vector<uint8_t> bytes;
	card.name = "one"; Check(WriteSave(file, SaveNow(w, card), why), "a first save " + why);
	card.name = "two"; Check(WriteSave(file, SaveNow(w, card), why), "a second one " + why);
	Check(ReadCard(file, read, why) && read.name == "two" && ReadCard(OlderSave(file), read, why) && read.name == "one", "the one before is still there");
	std::vector<uint8_t> wrong = SaveNow(w, card);
	wrong[wrong.size() / 2] ^= 1;
	Check(!WriteSave(file, wrong, why, w.Map(), Threads) && ReadCard(file, read, why) && read.name == "two", "a save that cannot be loaded does not take the place of a good one");
	{ std::ofstream half(file, std::ios::binary | std::ios::trunc); half << "RIVERFLD\1"; }
	Check(!ReadCard(file, read, why) && !why.empty(), "a broken file is seen: " + why);
	card.name = "three"; WriteSave(file, SaveNow(w, card), why);
	Check(ReadCard(file, read, why) && read.name == "three" && ReadCard(OlderSave(file), read, why) && read.name == "one", "a broken file never takes the place of a good one");
	Check(ReadSave(file, bytes, why) && Unpack(bytes, Threads, why, {}, w.Map()) != nullptr, "the file opens");
	/* A file that was cut has a good card, and may even end between two parts. The good older one stays, whatever is cut. */
	Check(WholeSave(bytes) && WholeSave(file) && WholeSave(OlderSave(file)), "whole saves");
	std::vector<size_t> cuts{bytes.size() - 1, bytes.size() / 2, bytes.size() / 3};
	for (size_t at = 12; at < bytes.size();) { cuts.push_back(at); size_t size = 0; for (int k = 7; k >= 0; k--) size = size << 8 | bytes[at + 4 + size_t(k)]; at += 20 + size; }
	int stays = 0;
	for (const size_t cut : cuts) {
		card.name = "good"; WriteSave(file, SaveNow(w, card), why);
		card.name = "cut"; WriteSave(file, SaveNow(w, card), why); // Now the good one is the older one.
		std::filesystem::resize_file(file, cut);
		card.name = "next";
		stays += WriteSave(file, SaveNow(w, card), why) && ReadCard(file, read, why) && read.name == "next" && ReadCard(OlderSave(file), read, why) && read.name == "good" && WholeSave(OlderSave(file));
	}
	Check(stays == int(cuts.size()), "a save that was cut anywhere never pushes away the good older one", stays);
	{ std::fstream f(file, std::ios::binary | std::ios::in | std::ios::out); f.seekp(std::streamoff(bytes.size() / 2)); f.put(char(bytes[bytes.size() / 2] ^ 1)); }
	Check(!WholeSave(file), "one changed byte in the middle is seen");
	std::vector<uint8_t> version = SaveNow(w, card);
	version[8] = 0;
	const bool none = WholeSave(version);
	version[8] = uint8_t(SAVE_VERSION + 1);
	const bool newer = WholeSave(version);
	version[10] = 1;
	Check(!none && newer && !WholeSave(version), "and a version that never was, but one of a newer game is whole");
	/* The older one can't be replaced, here because a folder has its name: then the good newest one stays where it is. */
	std::filesystem::remove(OlderSave(file));
	card.name = "good"; WriteSave(file, SaveNow(w, card), why);
	std::filesystem::create_directories(OlderSave(file) / "in the way");
	card.name = "next";
	Check(!WriteSave(file, SaveNow(w, card), why) && ReadCard(file, read, why) && read.name == "good" && WholeSave(file), "a good save that can't step aside stays: " + why);
	std::filesystem::path beside = file;
	beside += ".new";
	Check(WholeSave(beside) && ReadCard(beside, read, why) && read.name == "next", "and the new one lies beside it");
	std::filesystem::remove_all(OlderSave(file));
	std::vector<uint8_t> half(bytes.begin(), bytes.begin() + long(bytes.size() / 2));
	Check(!WriteSave(file, half, why) && ReadCard(file, read, why) && read.name == "good", "half a game is not written at all");
	Check(!WriteSave(folder / "nowhere" / "game.save", bytes, why) && !why.empty(), "a wrong folder is told: " + why);
	std::filesystem::remove_all(folder);
}

/** How long it takes on a very big map. */
static void TestLarge()
{
	const NewGame game = SmallGame(4, 32);
	World w(game, Threads);
	for (int i = 0; i < 24 * World::MONTH; i++) w.Step(&PARALLEL);
	double t = Now();
	auto frozen = w.Freeze();
	double freeze = Now() - t;
	t = Now();
	const std::vector<uint8_t> bytes = Pack(*frozen, {}, 1, Threads);
	double write = Now() - t;
	std::string why;
	t = Now();
	auto b = Unpack(bytes, Threads, why);
	std::printf("  32 km after two years: %zu pieces of land, %.1f MB, freezing %.1f ms, writing %.0f ms, loading %.0f ms\n", frozen->tiles.size(), double(bytes.size()) / 1e6, freeze, write, Now() - t);
	Check(b && b->Digest() == w.Digest(), "a very big game is the same after loading " + why);
}

/** An older game opens, goes on and can be saved. */
static void Opens(const char *name, bool has_years = false)
{
	std::string why;
	std::ifstream in(std::string(DATA) + name, std::ios::binary);
	auto v = Unpack(std::vector<uint8_t>((std::istreambuf_iterator<char>(in)), {}), Threads, why);
	Check(v != nullptr, std::string(name + 1) + " opens " + why);
	if (!v) return;
	bool dated = true;
	for (auto &[id, s] : v->Stops()->Plan()->slabs) dated &= s.rig || (has_years ? s.year > 1900 && s.year <= v->Money()->Today().year : s.year == v->Money()->Today().year);
	Check(dated, "and its platforms have a year");
	size_t pages = 0, news = 0;
	for (auto &[id, h] : v->Money()->history) pages += h.size();
	for (const News &n : v->Money()->news) news += ForBook(n);
	Check(pages == news, "the history of its companies begins with the last news", double(pages));
	for (int i = 0; i < 3000; i++) v->Step();
	auto copy = Unpack(Pack(*v->Freeze(), {}, 1, Threads), Threads, why, {}, v->Map());
	Check(copy && copy->Digest() == v->Digest(), "goes on, and can be saved again " + why, double(v->Roads()->vehicles.size()));
}

/** With every kind of vehicle, groups, signs, kept drawings and a story. Made by tools/rich_save.cpp. */
static void TestRich()
{
	std::string why;
	std::ifstream in(DATA "/version7_rich.save", std::ios::binary);
	const auto w = Unpack(std::vector<uint8_t>((std::istreambuf_iterator<char>(in)), {}), Threads, why);
	Check(w != nullptr, "the rich game opens " + why);
	if (!w) return;
	Check(!w->Rail()->trains.empty() && w->Roads()->vehicles.size() > 20 && w->Fleet()->ships.size() > 2 && w->Air()->planes.size() > 2, "with trains, road vehicles, ships and aircraft", double(w->Roads()->vehicles.size()));
	Check(Healthy(*w, why), "it is sound " + why);
	Opens("/version7_rich.save");
	Opens("/version8_rich.save"); // Made with the rules of 28.
	Opens("/version9_rich.save"); // The last one with every height as it lay in memory.
	Opens("/version17_rich.save", true); // Of 46 and 47.
	Opens("/version18_rich.save", true); // Of 1.0: players have such games.
}

/** A game that version 1 saved: with a train between two towns and a bus stop, before there were road vehicles. */
static void TestOlder()
{
	std::ifstream file(DATA "/version1.save", std::ios::binary);
	const std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(file)), {});
	Check(!bytes.empty(), "the file is there", double(bytes.size()));
	std::string why;
	auto w = Unpack(bytes, Threads, why);
	Check(w != nullptr, "a game of version 1 opens " + why);
	if (!w) return;
	Check(w->Rail()->trains.size() == 1 && w->Stops()->all.size() == 3 && w->Roads() && w->Roads()->vehicles.empty(), "with its train and stations, and empty roads");
	Check(Healthy(*w, why), "its roads and tracks are sound " + why);
	const double before = w->Rail()->trains.begin()->second.travelled;
	for (int i = 0; i < 3000; i++) w->Step();
	Check(std::abs(w->Rail()->trains.begin()->second.travelled - before) > 100 && !w->Roads()->cars.empty(), "the train goes on, and cars appear", double(w->Roads()->cars.size()));
	auto again = Unpack(Pack(*w->Freeze(), {}, 1, Threads), Threads, why, {}, w->Map());
	Check(again && again->Digest() == w->Digest(), "and it can be saved as a new one " + why);
	Opens("/version3.save");
	Opens("/version4.save");
	Opens("/version5.save");
	Opens("/version6.save");
	Opens("/version7.save");
}

/** Each setting with another value than usual. A new one without its version would be forgotten, and guests would play in another world. */
static void TestSettings()
{
	World w(SmallGame(7, 2), Threads);
	const uint64_t usual = w.Digest();
	Economy &e = const_cast<Economy &>(*w.Money());
	std::string why;
	int kept = 0, seen = 0;
	for (int i = 0; i < SETTINGS; i++) {
		const SettingSpec &spec = SpecOf(Setting(i));
		int32_t &value = e.settings.value[size_t(i)];
		const int32_t before = value;
		value = before == spec.most ? spec.least : spec.most;
		seen += w.Digest() != usual;
		if (w.Digest() == usual) std::printf("  not in the digest: %s\n", spec.name);
		auto copy = Unpack(Pack(*w.Freeze(), {}, 1, Threads), Threads, why, {}, w.Map());
		if (copy && copy->Money()->settings.value[size_t(i)] == value && copy->Digest() == w.Digest()) kept++; else std::printf("  forgotten: %s %s\n", spec.name, why.c_str());
		value = before;
	}
	Check(kept == SETTINGS, "every setting is saved", kept);
	Check(seen == SETTINGS, "and the fingerprint knows it", seen);
}

int main(int count, char **words)
{
	struct Part { const char *name; std::function<void()> run; } parts[] = {{"exact", TestExact}, {"choices", TestChoices}, {"damage", TestDamage}, {"greedy", TestGreedy}, {"files", TestFiles}, {"large", TestLarge}, {"older", TestOlder}, {"rich", TestRich}, {"settings", TestSettings}};
	for (const Part &p : parts) if (count < 2 || !std::strcmp(words[1], p.name)) p.run();
	std::printf("%d failed\n", failures);
	return failures != 0;
}

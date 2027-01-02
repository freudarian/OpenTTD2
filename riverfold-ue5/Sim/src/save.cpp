// Riverfold: saving a whole game, and loading it again. See Docs/saving.md.
#include "squeeze.h"
#include "rv/addon.h"
#include "rv/save.h"
#include "rv/paths.h"
#include "rv/safe.h"
#include <cstdio>
#include <cstring>
#include <fstream>
#include <set>
#ifdef _WIN32
#	include <io.h>
#else
#	include <cerrno>
#	include <unistd.h>
#endif

namespace rv {

/* A save: 8 letters, the version (4 bytes), then sections. A section: 4 letters, its size (8 bytes), its seal (8 bytes), its bytes. The first one is the card. */
static constexpr char LETTERS[] = "RIVERFLD";
static constexpr size_t FIRST = 12, HEAD = 20;
static constexpr int LAND_PARTS = 16;
/* A guest opens what a host sends, so a file made on purpose must not take all memory or minutes of work. A full world of 32 km in 2020 has 17 MB outside the land, and its lists take 43 MB. */
static constexpr uint64_t MOST_PLAIN = 128ull << 20;      ///< Bytes of all parts together, once they are unpacked, without the land and the map.
static constexpr uint64_t MOST_PLAIN_MAP = 64ull << 20;   ///< The map can hold a picture of heights.
static constexpr int64_t MOST_LISTS = 512ll << 20;        ///< Memory for everything that is in lists.
static const char *const DAMAGED = "This saved game is damaged. Try the save before it.";

std::shared_ptr<const Frozen> World::Freeze() const
{
	if (!this->map) return nullptr;
	std::map<uint8_t, uint32_t> train_of;
	for (auto [player, train] : this->train_of) train_of[player] = uint32_t(train);
	return std::make_shared<const Frozen>(Frozen{this->map, this->map_digest, this->tick, this->town, this->land.Edited(), this->net, this->trains, train_of, this->Trees(), this->scars, this->map->Repainted(), *this->economy, *this->towns, *this->stations, *this->railway, this->traffic->Copy(), this->ships->Copy(), this->planes->Copy(), this->spots, this->lands, this->signs, this->next_sign, this->kept, this->locks, this->leaves, this->flood, this->story, this->disasters, this->rivals, this->scripts, &Goods(), uint8_t(this->railway->Waits(this->stations->Plan()) + 2 * this->traffic->Waits(this->stations->Plan()) + 4 * this->ships->Waits(this->stations->Plan()) + 8 * this->planes->Waits(this->stations->Plan()))});
}

World::World(std::shared_ptr<const MapPlan> plan) : land(plan), map(std::move(plan)), map_digest(map->Digest()), economy(std::make_unique<Economy>(0, Settings{}, Area{})), towns(std::make_unique<Towns>()), stations(std::make_unique<Stations>(0)), railway(std::make_unique<Railway>(0)), traffic(std::make_unique<Traffic>(0)), ships(std::make_unique<Ships>(0)), planes(std::make_unique<Planes>(0)), woods(std::make_unique<Woods>(map)), houses(std::make_shared<const std::vector<House>>()) {}

Result World::Run(uint8_t, const Settle &, const Parallel &)
{
	this->past.clear();
	this->again.clear();
	Result r;
	r.ok = true;
	return r;
}

/** Small bumps are not in the digest of a map, so these heights are compared as well. */
static uint64_t HeightsOf(const MapPlan &map)
{
	Hasher h;
	const Vec2 half = map.Half();
	for (int j = 0; j < 24; j++) for (int i = 0; i < 24; i++) h.Number(map.Height(half.x * (i / 12.0 - 0.97), half.y * (j / 12.0 - 0.97)));
	return h.hash;
}

/* ---------------------------------------------------------------- Writing */

static void Section(std::vector<uint8_t> &out, const char *name, const std::vector<uint8_t> &bytes)
{
	Saver s;
	for (int i = 0; i < 4; i++) s.Whole(uint8_t(name[i]), 1);
	s.Whole(bytes.size(), 8);
	s.Whole(SealOf(bytes.data(), bytes.size()), 8);
	out.insert(out.end(), s.bytes.begin(), s.bytes.end());
	out.insert(out.end(), bytes.begin(), bytes.end());
}

std::vector<uint8_t> Pack(const Frozen &game, SaveCard card, uint8_t company, const Parallel &parallel)
{
	const MapChoices &choices = game.map->Choices();
	if (auto c = game.economy.companies.find(company); c != game.economy.companies.end()) { card.company = c->second.name; card.cash = c->second.cash; }
	card.add_ons.clear();
	for (const AddOn &a : game.goods->addons) card.add_ons.push_back({a.name, std::to_string(a.version)});
	card.people = 0;
	for (auto &[id, t] : game.towns.list) card.people += t.people;
	card.towns = int32_t(game.towns.list.size());
	card.day = game.economy.clock.calendar;
	card.width = choices.width; card.depth = choices.depth;
	card.climate = choices.climate;
	card.ticks = game.tick;

	std::vector<std::pair<std::string, SafeFunction<void(Saver &)>>> jobs;
	jobs.push_back({"card", [&](Saver &s) { s(card); }});
	jobs.push_back({"map ", [&](Saver &s) {
		s(choices);
		s.Number(bool(choices.picture));
		if (choices.picture) s(*choices.picture);
		s.Whole(game.map_digest, 8);
		s.Whole(HeightsOf(*game.map), 8);
	}});
	jobs.push_back({"main", [&](Saver &s) { s(game.tick, game.town.x, game.town.y, game.trains, game.train_of, game.spots); }});
	if (!game.goods->used.empty()) jobs.push_back({"adds", [&](Saver &s) { s(game.goods->used); }}), jobs.push_back({"mine", [&](Saver &s) { for (int32_t n : game.goods->own) s(n); }});
	jobs.push_back({"net ", [&](Saver &s) { game.net->Save(s); }});
	jobs.push_back({"wood", [&](Saver &s) { s(*game.woods, game.scars); }});
	if (game.paint) jobs.push_back({"hue ", [&](Saver &s) { game.paint->Save(s); }});
	jobs.push_back({"econ", [&](Saver &s) { s(game.economy); }});
	jobs.push_back({"town", [&](Saver &s) { game.towns.Save(s); }});
	jobs.push_back({"stop", [&](Saver &s) { s(game.stations); }});
	jobs.push_back({"rail", [&](Saver &s) { s(game.railway); }});
	jobs.push_back({"road", [&](Saver &s) { s(*game.traffic); }});
	jobs.push_back({"ship", [&](Saver &s) { s(*game.ships); }});
	jobs.push_back({"fly ", [&](Saver &s) { s(*game.planes); }});
	jobs.push_back({"lock", [&](Saver &s) { s(game.locks, game.flood, game.waits); s.Since(3, game.leaves); }});
	jobs.push_back({"tale", [&](Saver &s) { s(game.story, game.disasters); }});
	jobs.push_back({"comp", [&](Saver &s) { s(game.rivals); }});
	if (!game.scripts.all.empty()) jobs.push_back({"code", [&](Saver &s) { s(game.scripts); }});
	jobs.push_back({"own ", [&](Saver &s) { s(*game.lands, game.signs, game.next_sign); s.Since(6, game.kept); }});
	for (int part = 0; part < LAND_PARTS; part++) jobs.push_back({"land", [&, part](Saver &s) {
		SaveLand(s, *game.map, game.tiles, size_t(part), LAND_PARTS);
	}});

	std::vector<Saver> made(jobs.size());
	parallel(int(jobs.size()), [&](int i) {
		auto &[name, write] = jobs[size_t(i)];
		write(made[size_t(i)]);
		if (name != "card" && name != "land") made[size_t(i)].bytes = SqueezeBytes(made[size_t(i)].bytes); // Lists read only the card, and land has a better way of its own.
	});
	std::vector<uint8_t> out(LETTERS, LETTERS + 8);
	for (int i = 0; i < 4; i++) out.push_back(uint8_t(SAVE_VERSION >> (8 * i)));
	size_t size = out.size();
	for (const Saver &s : made) size += HEAD + s.bytes.size();
	out.reserve(size);
	for (size_t i = 0; i < jobs.size(); i++) Section(out, jobs[i].first.c_str(), made[i].bytes);
	return out;
}

/* ---------------------------------------------------------------- Reading */

static uint64_t WholeAt(const std::vector<uint8_t> &bytes, size_t at, int size)
{
	uint64_t n = 0;
	for (int i = 0; i < size; i++) n |= uint64_t(bytes[at + size_t(i)]) << (8 * i);
	return n;
}

struct Slice { std::string name; std::vector<uint8_t> bytes; };

/** Reads the section at a place, and goes on to the next one. */
static bool NextSlice(const std::vector<uint8_t> &bytes, size_t &at, Slice &out)
{
	if (bytes.size() - at < HEAD) return false;
	out.name.assign(bytes.begin() + long(at), bytes.begin() + long(at) + 4);
	const uint64_t size = WholeAt(bytes, at + 4, 8), seal = WholeAt(bytes, at + 12, 8);
	at += HEAD;
	if (size > bytes.size() - at || SealOf(bytes.data() + at, size_t(size)) != seal) return false;
	out.bytes.assign(bytes.begin() + long(at), bytes.begin() + long(at + size));
	at += size_t(size);
	return true;
}

bool ReadCard(const std::vector<uint8_t> &bytes, SaveCard &out, std::string &problem)
{
	if (bytes.size() < 8 || std::memcmp(bytes.data(), LETTERS, 8)) { problem = "This is not a saved game of Riverfold."; return false; }
	problem = DAMAGED;
	if (bytes.size() < FIRST) return false;
	const uint32_t version = uint32_t(WholeAt(bytes, 8, 4));
	if (version == 0) return false;
	if (version > SAVE_VERSION) { problem = "A newer version of Riverfold made this saved game. Update the game to open it."; return false; }
	size_t at = FIRST;
	Slice first;
	if (!NextSlice(bytes, at, first) || first.name != "card") return false;
	Loader l(first.bytes);
	l.version = version;
	SaveCard card;
	l(card);
	if (!l.Good()) return false;
	card.version = version;
	out = std::move(card);
	problem.clear();
	return true;
}

bool NameSave(std::vector<uint8_t> &bytes, const std::string &name, std::string &problem)
{
	SaveCard card;
	if (!ReadCard(bytes, card, problem)) return false;
	card.name = name;
	Saver s;
	s(card);
	std::vector<uint8_t> out(bytes.begin(), bytes.begin() + long(FIRST));
	Section(out, "card", s.bytes);
	out.insert(out.end(), bytes.begin() + long(FIRST + HEAD + size_t(WholeAt(bytes, FIRST + 4, 8))), bytes.end());
	bytes = std::move(out);
	return true;
}

/** What the parts say about each other. The last step of every world that comes out of a file or out of another world. @return They fit together. */
bool World::Joined(uint8_t waits, const Parallel &parallel)
{
	if (!this->Holds(*this->stations->Plan(), *this->net) || !FitsOn(*this->railway->Plan(), *this->net) || !this->railway->Loaded(this->net) || !this->traffic->Loaded(this->net)) return false;
	if (!this->ships->Loaded(Chart::Make(this->Here(), this->land.Reach(), parallel), this->net.get())) return false;
	if (!this->planes->Loaded(this->stations->Plan())) return false;
	this->charted = this->net;
	this->charted_layout = this->stations->Plan();
	this->ships->Knows(this->stations->Plan(), waits & 4);
	this->planes->Knows(this->stations->Plan(), waits & 8);
	this->railway->Knows(this->stations->Plan(), waits & 1);
	this->traffic->Knows(this->stations->Plan(), waits & 2);
	/* For windows that look before the first step. */
	if (this->economy) for (Dispatch *d : {static_cast<Dispatch *>(this->railway.get()), static_cast<Dispatch *>(this->traffic.get()), static_cast<Dispatch *>(this->ships.get()), static_cast<Dispatch *>(this->planes.get())}) if (d) d->Heed(*this->economy);
	return true;
}

std::unique_ptr<World> Thaw(const Frozen &game, const Parallel &parallel)
{
	std::unique_ptr<World> w(new World(game.map));
	w->tick = game.tick; w->town = game.town; w->trains = game.trains; w->spots = game.spots;
	for (auto [player, train] : game.train_of) w->train_of[player] = train;
	w->net = game.net; w->lands = game.lands;
	*w->woods = *game.woods; w->scars = game.scars;
	*w->economy = game.economy; *w->towns = game.towns; *w->stations = game.stations; *w->railway = game.railway;
	*w->traffic = std::move(const_cast<Traffic &>(*game.traffic->Copy())); // It can't be copied in another way, and this copy is nobody else's.
	*w->ships = *game.ships; *w->planes = *game.planes;
	w->signs = game.signs; w->next_sign = game.next_sign; w->kept = game.kept;
	w->locks = game.locks; w->leaves = game.leaves; w->flood = game.flood;
	w->story = game.story; w->disasters = game.disasters; w->rivals = game.rivals; w->scripts = game.scripts;
	for (const auto &[tile, now] : game.tiles) w->land.Load(tile, now);
	return w->Joined(game.waits, parallel) ? std::move(w) : nullptr;
}

std::unique_ptr<World> Unpack(const std::vector<uint8_t> &bytes, const Parallel &parallel, std::string &problem, const MapProgress &progress, std::shared_ptr<const MapPlan> known)
{
	SaveCard card;
	if (!ReadCard(bytes, card, problem)) return nullptr;
	problem = DAMAGED;
	std::map<std::string, std::vector<uint8_t>> parts;
	std::vector<std::vector<uint8_t>> land;
	for (size_t at = FIRST; at < bytes.size();) {
		Slice s;
		if (!NextSlice(bytes, at, s)) return nullptr;
		if (s.name == "land") land.push_back(std::move(s.bytes)); else parts[s.name] = std::move(s.bytes);
	}
	for (const char *name : {"map ", "main", "net ", "wood", "econ", "town", "stop", "rail", "own "}) if (!parts.contains(name)) return nullptr;
	if (land.size() != LAND_PARTS || (card.version >= 2 && !parts.contains("road"))) return nullptr;
	uint64_t plain_size = 0;
	for (auto &[name, part] : parts) {
		const uint64_t size = card.version < 10 || name == "card" ? part.size() : part.size() < 8 ? 0 : WholeAt(part, 0, 8);
		if (size > (name == "map " ? MOST_PLAIN_MAP : MOST_PLAIN)) return nullptr;
		if (name != "map ") plain_size += size;
	}
	if (plain_size > MOST_PLAIN) return nullptr;
	std::atomic<int64_t> room = MOST_LISTS;
	auto read = [&](const char *name, const SafeFunction<bool(Loader &)> &fill) {
		std::vector<uint8_t> plain;
		if (card.version >= 10 && !UnsqueezeBytes(rv::ItemOf(parts, name), plain)) return false;
		Loader l(card.version >= 10 ? plain : rv::ItemOf(parts, name));
		l.version = card.version;
		l.room = &room;
		return fill(l) && l.Good() && l.AtEnd();
	};

	/* The add-ons come first, because everything else uses their models. */
	std::vector<UsedAddOn> used;
	if (parts.contains("adds") && !read("adds", [&](Loader &l) { l(used); return true; })) return nullptr;
	Catalog::Counts own{28, 17, 12, 12}; // As in the last version that did not write them down.
	if (parts.contains("mine") && !read("mine", [&](Loader &l) { for (int32_t &n : own) l(n); return true; })) return nullptr;
	if (std::vector<AddOnProblem> wrong; !UseAddOns(used, wrong, used.empty() ? nullptr : &own)) {
		if (!wrong.empty()) problem = wrong[0].addon.empty() ? wrong[0].text : "The add-on \"" + wrong[0].addon + "\" does not work with this version of Riverfold. " + wrong[0].text;
		return nullptr;
	}

	/* The map comes from the choices again. */
	MapChoices choices;
	if (card.version < 2) choices.rules = 1;
	uint64_t digest = 0, heights = 0;
	bool ok = read("map ", [&](Loader &l) {
		l(choices);
		bool picture = false;
		l(picture);
		if (picture) { auto p = std::make_shared<HeightPicture>(); l(*p); choices.picture = p; }
		digest = l.Whole(8);
		heights = l.Whole(8);
		return true;
	});
	if (ok && card.version < 18 && int(choices.names) > 7) { // The styles of add-ons came after seven, and now after many more.
		choices.names = NameStyle(int(choices.names) + int(NameStyle::COUNT) - 7);
		ok = Known(choices.names);
	}
	if (!ok || !choices.Problem().empty()) return nullptr;
	std::shared_ptr<const MapPlan> map = known;
	/* The world that runs now keeps its own paint. */
	if (!map || map->Digest() != digest || map->Repainted() || parts.contains("hue ")) map = MapPlan::Make(choices, parallel, [&](const char *step, double done) { return !progress || progress(step, done * 0.3); });
	if (!map) { problem.clear(); return nullptr; }
	if (map->Digest() != digest || HeightsOf(*map) != heights) { problem = "This version of Riverfold makes another land than the one that this game was saved with."; return nullptr; }

	std::unique_ptr<World> w(new World(map));
	if (parts.contains("hue ")) {
		auto paint = std::make_shared<Painted>();
		if (!read("hue ", [&](Loader &l) { return paint->Load(l); })) { problem = DAMAGED; return nullptr; }
		map->Repaint(std::move(paint));
	}
	std::atomic<bool> good = true;
	const uint32_t missed = MissedHere();
	std::vector<std::vector<std::pair<int, TilePtr>>> tiles(land.size());
	uint8_t waits = 0;
	LandRoom land_room;
	std::vector<SafeFunction<bool()>> jobs{
		[&] {
			std::map<uint8_t, uint32_t> train_of;
			if (!read("main", [&](Loader &l) { l(w->tick, w->town.x, w->town.y, w->trains, train_of, w->spots); return true; })) return false;
			for (auto [player, train] : train_of) { if (train >= w->trains.size()) return false; w->train_of[player] = train; }
			return true;
		},
		[&] { auto net = std::make_shared<Network>(); bool fine = read("net ", [&](Loader &l) { return net->Load(l); }); w->net = net; return fine; },
		[&] { return read("wood", [&](Loader &l) { l(*w->woods, w->scars); return true; }); },
		[&] { return read("econ", [&](Loader &l) { l(*w->economy); return l.Good() && w->economy->Loaded(); }); },
		[&] { return read("town", [&](Loader &l) { return w->towns->Load(l); }); },
		[&] { return read("stop", [&](Loader &l) { l(*w->stations); return l.Good() && w->stations->Healthy(); }); },
		[&] { auto lands = std::make_shared<Lands>(); const bool fine = read("own ", [&](Loader &l) { l(*lands, w->signs, w->next_sign); l.Since(6, w->kept); return lands->Healthy(); }); w->lands = lands; return fine; },
		[&] { return !parts.contains("road") || read("road", [&](Loader &l) { l(*w->traffic); return true; }); }, // Before version 2 there were no road vehicles.
		[&] { return !parts.contains("ship") || read("ship", [&](Loader &l) { l(*w->ships); return true; }); },
		[&] { return !parts.contains("fly ") || read("fly ", [&](Loader &l) { l(*w->planes); return true; }); },
		[&] { return !parts.contains("lock") || read("lock", [&](Loader &l) { l(w->locks, w->flood, waits); l.Since(3, w->leaves); return w->leaves.Healthy() && w->locks.Healthy() && w->flood.Healthy(); }); },
		[&] { return !parts.contains("tale") || read("tale", [&](Loader &l) { l(w->story, w->disasters); return w->story.Healthy() && w->disasters.Healthy(); }); },
		[&] { return !parts.contains("comp") || read("comp", [&](Loader &l) { l(w->rivals); return w->rivals.Healthy(); }); },
		[&] { return !parts.contains("code") || read("code", [&](Loader &l) { l(w->scripts); return l.Good() && w->scripts.Loaded(); }); },
		[&] { return read("rail", [&](Loader &l) { l(*w->railway); return true; }); },
	};
	for (size_t part = 0; part < land.size(); part++) jobs.push_back([&, part] {
		Loader l(land[part]);
		l.version = card.version;
		return LoadLand(l, *map, tiles[part], land_room);
	});
	/* A file that asks for something that is not there is no good file, also when the game could go on with an empty value. */
	std::atomic<int> read_now = 0;
	parallel(int(jobs.size()), [&](int i) {
		const uint32_t before = MissedHere();
		if (!jobs[size_t(i)]() || MissedHere() != before) good = false;
		if (const int n = ++read_now; progress) progress("", 0.3 + 0.55 * n / double(jobs.size()));
	});
	if (!good || !w->net->Sound()) return nullptr;
	for (auto &[town, less] : w->stations->pays) for (auto &[kind, pay] : less) if (pay < tune::SHOP_LEAST || pay > 1000) return nullptr; // More than the usual price.
	for (auto &[who, had] : w->stations->early) for (int32_t n : had) if (n < 0 || n > tune::FIRST_YEAR) return nullptr;
	for (auto &list : tiles) for (auto &[tile, now] : list) w->land.Load(tile, std::move(now));

	/* The history of the companies begins with what is still in the news. */
	if (card.version < 18) for (const News &n : w->economy->news) w->economy->Remember(n);
	if (card.version < 16) w->stations->Date(w->economy->Today().year);

	if (!w->Joined(waits, parallel)) return nullptr;
	for (auto &[id, k] : w->kept) if (k.id != id || id >= w->next_sign || k.drafts.empty() || !w->economy->companies.contains(k.company)) return nullptr;
	for (auto &[id, s] : w->signs) if (s.id != id || id >= w->next_sign || !w->economy->companies.contains(s.company)) return nullptr;
	for (auto &[at, owner] : w->lands->owner) if (!w->economy->companies.contains(owner)) return nullptr;
	for (auto &[id, wall] : w->lands->walls) if (wall->company && !w->economy->companies.contains(wall->company)) return nullptr;
	for (auto &[key, l] : w->lands->marks) if (l->company && !w->economy->companies.contains(l->company)) return nullptr;
	for (auto &[i, v] : w->lands->gone) if (i >= map->Landmarks().size() || v != 1) return nullptr;
	for (auto &[id, t] : w->railway->trains) if (!w->economy->companies.contains(t.company)) return nullptr;
	for (auto &[id, v] : w->traffic->vehicles) if (!w->economy->companies.contains(v.company)) return nullptr;
	for (auto &[id, y] : w->traffic->Plan()->yards) if (!w->economy->companies.contains(y.company)) return nullptr;
	for (auto &[id, s] : w->ships->ships) if (!w->economy->companies.contains(s.company)) return nullptr;
	for (auto &[id, s] : w->planes->planes) if (!w->economy->companies.contains(s.company)) return nullptr;
	for (auto &[id, y] : w->ships->Harbour()->yards) if (!w->economy->companies.contains(y.company)) return nullptr;
	for (const Train &t : w->trains) for (const Train::Part &p : t.path) if (!w->net->GetEdge(p.edge)) return nullptr;
	if (MissedHere() != missed) return nullptr;
	problem.clear();
	return w;
}

/* ---------------------------------------------------------------- Files */

std::filesystem::path OlderSave(const std::filesystem::path &file) { std::filesystem::path out = file; out += ".old"; return out; }

static bool ReadFile(const std::filesystem::path &file, size_t most, std::vector<uint8_t> &out)
{
	/* A folder can have the name of a saved game, and on some computers it opens like a file. No game comes near two gigabytes. */
	std::error_code error;
	if (!std::filesystem::is_regular_file(file, error)) return false;
	std::ifstream in(file, std::ios::binary | std::ios::ate);
	const std::streamoff all = in ? std::streamoff(in.tellg()) : -1;
	if (all < 0 || (most == SIZE_MAX && all > (std::streamoff(1) << 31))) return false;
	const size_t size = size_t(std::min(uint64_t(all), uint64_t(most)));
	out.resize(size);
	in.seekg(0);
	in.read(reinterpret_cast<char *>(out.data()), std::streamsize(size));
	return bool(in);
}

bool WholeSave(const std::vector<uint8_t> &bytes)
{
	if (bytes.size() < FIRST || std::memcmp(bytes.data(), LETTERS, 8)) return false;
	std::set<std::string> parts;
	int land = 0;
	for (size_t at = FIRST; at < bytes.size();) {
		if (bytes.size() - at < HEAD) return false;
		const std::string name(bytes.begin() + long(at), bytes.begin() + long(at) + 4);
		const uint64_t size = WholeAt(bytes, at + 4, 8), seal = WholeAt(bytes, at + 12, 8);
		if (parts.empty() && name != "card") return false;
		at += HEAD;
		if (size > bytes.size() - at || SealOf(bytes.data() + at, size_t(size)) != seal) return false;
		at += size_t(size);
		parts.insert(name);
		land += name == "land";
	}
	/* The version has no seal. A file of a newer game counts as whole, so that nobody writes over it. */
	const uint64_t version = WholeAt(bytes, 8, 4);
	SaveCard card;
	std::string problem;
	if (version > 1000 || (version <= SAVE_VERSION && !ReadCard(bytes, card, problem))) return false;
	/* A file that ends between two parts has only good seals. The land comes last. */
	return land == LAND_PARTS && parts.contains("map ") && parts.contains("own ");
}

bool WholeSave(const std::filesystem::path &file)
{
	std::vector<uint8_t> bytes;
	return ReadFile(file, SIZE_MAX, bytes) && WholeSave(bytes);
}

bool WriteWhole(const std::filesystem::path &file, const std::vector<uint8_t> &bytes, std::string &problem)
{
	std::error_code error;
	auto fail = [&](const char *why) { std::filesystem::remove(file, error); problem = why; return false; };
	std::FILE *out = nullptr;
#ifdef _WIN32
	if (_wfopen_s(&out, file.c_str(), L"wb")) out = nullptr;
#else
	out = std::fopen(file.c_str(), "wb");
#endif
	bool good = out && std::fwrite(bytes.data(), 1, bytes.size(), out) == bytes.size() && std::fflush(out) == 0;
	/* Out of the memory of the system and onto the disk. Else a power cut can leave the new name with nothing behind it. */
#ifdef _WIN32
	if (good) good = _commit(_fileno(out)) == 0;
#else
	if (good) good = ::fsync(fileno(out)) == 0 || errno == EINVAL || errno == ENOSYS || errno == ENOTSUP; // Some places can't do it, and the file is compared below.
#endif
	if (out && std::fclose(out) != 0) good = false;
	if (!good) return fail("The game could not be saved. Is the disk full, or may Riverfold not write there?");
	/* What stands there now is what it should be. */
	std::ifstream in(file, std::ios::binary);
	std::vector<char> piece(1 << 20);
	size_t at = 0;
	while (at < bytes.size()) {
		const size_t n = std::min(piece.size(), bytes.size() - at);
		if (!in.read(piece.data(), std::streamsize(n)) || std::memcmp(piece.data(), bytes.data() + at, n)) return fail("The game could not be saved: the disk gives back something else than was written.");
		at += n;
	}
	if (in.peek() != std::ifstream::traits_type::eof()) return fail("The game could not be saved: the disk gives back something else than was written.");
	return true;
}

bool WriteSave(const std::filesystem::path &file, const std::vector<uint8_t> &bytes, std::string &problem, std::shared_ptr<const MapPlan> proof, const Parallel &parallel)
{
	if (proof) {
		const Parallel one = [](int count, const SafeFunction<void(int)> &work) { for (int i = 0; i < count; i++) work(i); };
		if (!Unpack(bytes, parallel ? parallel : one, problem, {}, proof)) { problem = "The game could not be saved, because something in it is wrong. The save before it is still there."; return false; }
	}
	if (!WholeSave(bytes)) { problem = "The game could not be saved, because something in it is wrong. The save before it is still there."; return false; }
	std::filesystem::path fresh = file;
	fresh += ".new";
	if (!WriteWhole(fresh, bytes, problem)) return false;
	/* The save that is there becomes the older one, unless it is damaged: then the older one is worth more. Its card alone says nothing about the rest of it. */
	std::error_code error;
	const bool moved = std::filesystem::exists(file, error) && WholeSave(file);
	const std::string only = "The game was saved, but only as " + NameOfPath(fresh) + ".";
	if (moved) {
		std::filesystem::rename(file, OlderSave(file), error);
		if (error) { problem = only; return false; } // Nothing takes the place of a good save that can't step aside.
	}
	std::filesystem::rename(fresh, file, error);
	if (error) {
		if (moved) std::filesystem::rename(OlderSave(file), file, error);
		problem = only;
		return false;
	}
	problem.clear();
	return true;
}

bool ReadSave(const std::filesystem::path &file, std::vector<uint8_t> &out, std::string &problem)
{
	if (ReadFile(file, SIZE_MAX, out)) return true;
	problem = "This file could not be read.";
	return false;
}

bool ReadCard(const std::filesystem::path &file, SaveCard &out, std::string &problem)
{
	std::vector<uint8_t> bytes;
	if (!ReadFile(file, FIRST + HEAD, bytes)) { problem = "This file could not be read."; return false; }
	if (bytes.size() == FIRST + HEAD) {
		const uint64_t size = WholeAt(bytes, FIRST + 4, 8);
		if (size < 100000000 && !ReadFile(file, FIRST + HEAD + size_t(size), bytes)) { problem = "This file could not be read."; return false; }
	}
	return ReadCard(bytes, out, problem);
}

} // namespace rv

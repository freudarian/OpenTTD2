// Riverfold: reading add-ons, and the catalog of everything that can be bought and built.
#include "own.h"
#include "rv/tuning.h"
#include "rv/safe.h"
#include <atomic>
#include <cstring>
#include <mutex>

namespace rv {

static constexpr size_t LONGEST_TEXT = 400000, MOST_ADDONS = 64, MOST_LINES = 12000, MOST_MODELS = 4000;
static constexpr int MOST_KINDS = 250; ///< Of houses and of industries, because their numbers are one byte.
static constexpr int FOREVER = 9999;

static const char *const GOODS[] = {"train", "road", "ship", "aircraft", "house", "industry", "cargo", "names", "bridge", "track", "station", "object"};
static const char *const YES_NO[] = {"no", "yes"};
static const char *const LOOKS[] = {"people", "bags", "heap", "logs", "stack", "sacks", "animals", "tank", "crates", "containers", "rolls", "safe"};
static const char *const RAILS[] = {"plain", "electric", "monorail", "maglev"}; // The keys of what is built in.
static const char *const STYLES[] = {"halt", "village", "town", "glass"};
static const char *const STOPS[] = {"trains", "buses", "trucks", "ships", "aircraft"};
static const StyleSpec OWN_STYLES[] = {{"Halt", 0}, {"Village station", 0}, {"Town station", 0}, {"Glass hall", 0}};
static const MarkSpec OWN_MARKS[] = {
	{"Lighthouse", 0, FOREVER, 2500000, int32_t(tune::LIGHT_HEIGHT), int32_t(Landmark::ROUND), MarkPlace::Shore},
	{"Transmitter", 0, FOREVER, 4000000, int32_t(tune::MAST_HEIGHT), int32_t(Landmark::ROUND), MarkPlace::Hills},
};
static const char *const PLACES[] = {"anywhere", "shore", "hills", "flat", "woods"};
static const char *const CLIMATES[] = {"mild", "north", "south", "toy"};
static const char *const SIZES[] = {"hamlet", "village", "town", "city"};
static const char *const CLASSES[] = {"producer", "factory", "user"};
static const char *const SITINGS[] = {"hills", "farmland", "woods", "shore", "wells", "near-water", "flat", "away-from-houses", "in-town", "warm", "offshore"};
static const char *const PARTS[] = {"hall", "shed", "office", "barn", "silo", "tank", "chimney", "cooler", "headframe", "pump", "crane", "belt", "windmill", "tower", "yard", "heap", "pond", "pier"};
static_assert(std::size(GOODS) == size_t(Good::COUNT) && std::size(RAILS) == size_t(Rail::COUNT) && std::size(STYLES) == size_t(StationStyle::COUNT) && std::size(OWN_STYLES) == size_t(StationStyle::COUNT) && std::size(OWN_MARKS) == size_t(LandmarkKind::COUNT) && std::size(PLACES) == size_t(MarkPlace::COUNT) && std::size(CLIMATES) == size_t(Climate::COUNT) && std::size(PARTS) == size_t(PartKind::COUNT));
static_assert(std::size(LOOKS) == size_t(CargoLook::Safe) + 1 && std::size(SITINGS) == size_t(Siting::Offshore) + 1 && std::size(CLASSES) == size_t(WorksClass::User) + 1);

const char *WordOf(Good kind) { return GOODS[std::min(size_t(kind), std::size(GOODS) - 1)]; }

/* ---------------------------------------------------------------- Words and numbers */

static bool Blank(char c) { return c == ' ' || c == '\t'; }
static std::string Trim(const std::string &s)
{
	size_t a = 0, b = s.size();
	while (a < b && Blank(s[a])) a++;
	while (b > a && (Blank(s[b - 1]) || s[b - 1] == '\r')) b--;
	return rv::Cut(s, a, b - a);
}
static std::vector<std::string> Split(const std::string &s, char at)
{
	std::vector<std::string> out;
	size_t from = 0;
	for (size_t i = 0; i <= s.size(); i++) if (i == s.size() || s[i] == at) { out.push_back(Trim(rv::Cut(s, from, i - from))); from = i + 1; }
	return out;
}
static std::vector<std::string> WordsOf(const std::string &s)
{
	std::vector<std::string> out;
	for (size_t i = 0; i < s.size();) {
		while (i < s.size() && Blank(s[i])) i++;
		size_t a = i;
		while (i < s.size() && !Blank(s[i])) i++;
		if (i > a) out.push_back(rv::Cut(s, a, i - a));
	}
	return out;
}
/** IsText is for one line. */
static bool AreLines(std::string s) { for (char &c : s) if (c == '\n' || c == '\t' || c == '\r') c = ' '; return IsText(s); }
/** Only the letters of English, so that it is the same in every language. */
static std::string Lower(std::string s) { for (char &c : s) if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a'); return s; }
static std::string KeyOf(const std::string &name)
{
	std::string out;
	for (char c : Lower(name)) if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) out += c; else if (c != '\'' && !out.empty() && out.back() != '-') out += '-';
	return out;
}
static bool GoodKey(const std::string &s)
{
	if (s.empty() || s.size() > 40) return false;
	for (char c : s) if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-')) return false;
	return true;
}
/** Inside the folder of the add-on, and nowhere else. */
static bool GoodPath(const std::string &s)
{
	if (s.empty() || s.size() > 160 || s[0] == '/' || s[0] == '.') return false;
	for (size_t i = 0; i < s.size(); i++) {
		const char c = s[i];
		if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '/')) return false;
		if (i && (c == '.' || c == '/') && (s[i - 1] == '.' || s[i - 1] == '/')) return false;
	}
	return true;
}
static bool GoodText(const std::string &s, size_t longest)
{
	if (s.empty() || s.size() > longest || !IsText(s)) return false;
	for (char c : s) if (uint8_t(c) < 32) return false;
	return true;
}
/** "12.5" with the scale 10 gives 125. No more places than the scale has. */
static bool NumberOf(const std::string &s, int scale, int64_t &out)
{
	size_t i = !s.empty() && s[0] == '-';
	const bool less = i == 1;
	if (i >= s.size() || s.size() > 14) return false;
	int64_t n = 0;
	bool any = false;
	for (; i < s.size() && s[i] >= '0' && s[i] <= '9'; i++, any = true) n = n * 10 + (s[i] - '0');
	n *= scale;
	if (i < s.size() && s[i] == '.') {
		for (i++; i < s.size() && s[i] >= '0' && s[i] <= '9'; i++) { if (scale % 10) return false; scale /= 10; n += int64_t(s[i] - '0') * scale; }
	}
	if (!any || i != s.size()) return false;
	out = less ? -n : n;
	return true;
}
static std::string Show(int64_t v, int scale)
{
	std::string out = (v < 0 ? "-" : "") + std::to_string(std::abs(v) / scale);
	int64_t rest = std::abs(v) % scale;
	if (rest) for (out += '.'; rest; rest %= scale) { scale /= 10; out += char('0' + rest / scale); }
	return out;
}

/* ---------------------------------------------------------------- Reading the lines */

bool ReadAddOn(const std::string &text, AddOn &out, std::vector<AddOnProblem> &problems)
{
	AddOn a;
	const size_t before = problems.size();
	int number = 0;
	auto wrong = [&](const std::string &what) { if (problems.size() < before + 100) problems.push_back({a.key, number, what}); };
	if (text.size() > LONGEST_TEXT) { wrong("This text is too long."); return false; }
	if (!AreLines(text)) { wrong("This is not a text in UTF-8."); return false; }
	bool open = false;
	for (size_t at = text.compare(0, 3, "\xEF\xBB\xBF") ? 0 : 3; at < text.size();) {
		const size_t end = std::min(text.find('\n', at), text.size());
		const std::string raw = rv::Cut(text, at, end - at), line = Trim(raw);
		at = end + 1;
		if (++number > int(MOST_LINES)) { wrong("This text has too many lines."); break; }
		if (line.empty() || line[0] == '#') continue;
		size_t cut = 0;
		while (cut < line.size() && !Blank(line[cut])) cut++;
		const std::string word = Lower(line.substr(0, cut)), rest = Trim(rv::Cut(line, cut));
		if (Blank(raw[0])) {
			if (a.blocks.empty() || !open) { wrong("This line begins with a space, but it belongs to nothing."); continue; }
			a.blocks.back().lines.push_back({number, word, rest});
			continue;
		}
		open = false;
		const std::vector<std::string> words = WordsOf(rest);
		if (a.key.empty() && word != "addon") { wrong("The first line must be: addon, and a short key such as alpine-trains."); return false; }
		if (word == "addon") {
			if (!a.key.empty()) wrong("The key is there already.");
			else if (!GoodKey(rest)) { wrong("A key has only small letters, digits and hyphens."); return false; }
			else a.key = rest;
		} else if (word == "name" || word == "maker" || word == "license" || word == "about") {
			std::string &to = word == "name" ? a.name : word == "maker" ? a.maker : word == "license" ? a.license : a.about;
			if (!GoodText(rest, word == "about" ? 600 : 60)) wrong("This text is empty or too long."); else to = rest;
		} else if (word == "version") {
			int64_t n = 0;
			if (!NumberOf(rest, 1, n) || n < 1 || n > 1000000) wrong("The version is a whole number from 1."); else a.version = int32_t(n);
		} else if (word == "needs" || word == "against") {
			int64_t n = 1;
			if (words.empty() || words.size() > 2 || !GoodKey(words[0]) || (words.size() == 2 && (word != "needs" || !NumberOf(words[1], 1, n) || n < 1 || n > 1000000))) wrong("Here comes the key of another add-on" + std::string(word == "needs" ? ", and the oldest version that is good enough." : "."));
			else if (word == "needs") a.needs.push_back({words[0], int32_t(n)}); else a.against.push_back(words[0]);
		} else if (word == "setting") {
			AddOn::Option o;
			int64_t n[4] = {};
			bool ok = words.size() >= 6 && GoodKey(words[0]);
			for (int i = 0; i < 4 && ok; i++) ok = NumberOf(words[size_t(i) + 1], 1, n[i]) && std::abs(n[i]) <= 1000000;
			if (ok) for (size_t i = 5; i < words.size(); i++) o.name += (i > 5 ? " " : "") + words[i];
			ok = ok && GoodText(o.name, 80) && n[1] <= n[0] && n[0] <= n[2] && n[3] > 0;
			for (const AddOn::Option &x : a.options) ok &= words.empty() || x.key != words[0];
			if (!ok || a.options.size() >= 40) wrong("Write: setting, a new key, the normal value, the lowest, the highest, the step, and its name.");
			else { o.key = words[0]; o.normal = int32_t(n[0]); o.least = int32_t(n[1]); o.most = int32_t(n[2]); o.step = int32_t(n[3]); a.options.push_back(o); }
		} else if (word == "file") {
			if (words.size() != 3 || !GoodKey(words[0]) || !GoodKey(words[1]) || !GoodPath(words[2]) || a.files.size() >= 4000) wrong("Write: file, what it is, its key, and its path inside the folder of the add-on.");
			else a.files.push_back({words[0], words[1], words[2]});
		} else {
			const bool change = word == "change";
			const std::string kind = change && !words.empty() ? Lower(words[0]) : word;
			AddOn::Block b;
			b.line = number; b.change = change;
			int which = -1;
			for (int i = 0; i < int(Good::COUNT); i++) if (kind == GOODS[i]) which = i;
			if (which < 0) { wrong("\"" + word + (change ? " " + kind : "") + "\" is not known here."); continue; }
			b.kind = Good(which);
			b.key = change ? Trim(rv::Cut(rest, std::min(rest.size(), kind.size()))) : rest;
			open = true;
			if (b.kind == Good::Names && change) wrong("Names cannot be changed. Make a new list.");
			else if (change ? !GoodText(b.key, 90) : !GoodKey(b.key)) wrong(change ? "Which one is changed?" : "After \"" + word + "\" comes a key with only small letters, digits and hyphens.");
			a.blocks.push_back(std::move(b));
		}
	}
	number = 0;
	if (a.key.empty()) wrong("This add-on is empty.");
	else if (a.name.empty() || a.maker.empty() || a.license.empty()) wrong("An add-on needs a name, a maker and a license.");
	if (problems.size() > before) return false;
	out = std::move(a);
	return true;
}

/* ---------------------------------------------------------------- The fields of each thing */

namespace {

/** Reads one line into the fields of a thing, or writes all of them. One list of fields for both, so that Describe() always gives what can be read. */
struct Form {
	Catalog &all;
	const AddOn::Line *line = nullptr;                  ///< Null: it writes.
	const std::map<std::string, int32_t> *options = nullptr;
	std::map<std::string, int> seen;                    ///< Words in this block so far, this line too.
	bool known = false;
	std::string mine;                                   ///< The key of the add-on that is read, with a colon.
	std::string problem, out;
	explicit Form(Catalog &all) : all(all) {}

	bool Writes() const { return !this->line; }
	bool Take(const char *word) { const bool mine = this->line && this->line->word == word; this->known |= mine; return mine; }
	void Put(const char *word, const std::string &value) { this->out += "\t" + std::string(word) + " " + value + "\n"; }
	void Wrong(const std::string &what) { if (this->problem.empty()) this->problem = what; }
	const char *Keep(const std::string &s) { this->all.texts.push_back(s); return this->all.texts.back().c_str(); }

	void Text(const char *word, const char *&v, size_t longest)
	{
		if (this->Writes()) this->Put(word, v);
		if (!this->Take(word)) return;
		if (GoodText(this->line->rest, longest)) v = this->Keep(this->line->rest); else this->Wrong("This text is empty, or longer than " + std::to_string(longest) + " letters.");
	}
	/** One or more numbers. The last ones can stay away when `few` says so. */
	std::vector<int64_t> Numbers(const char *word, const std::vector<int64_t> &now, int scale, int64_t least, int64_t most)
	{
		if (this->Writes()) { std::string s; for (int64_t v : now) s += (s.empty() ? "" : " ") + Show(v, scale); this->Put(word, s); }
		if (!this->Take(word)) return now;
		std::vector<std::string> words = WordsOf(this->line->rest);
		/* Older files have four numbers for the parts of a town. The outer edge is then like the fourth. */
		const size_t zones = size_t(Zone::COUNT);
		if (now.size() == zones && (words.size() == zones - 1 || (words.size() == zones + 1 && words[zones - 1] == "x"))) words.insert(words.begin() + long(zones) - 1, words[zones - 2]);
		int64_t part = 100;
		if (words.size() == now.size() + 2 && words[now.size()] == "x") {
			auto o = this->options->find(words.back());
			if (o == this->options->end()) { this->Wrong("There is no setting \"" + words.back() + "\"."); return now; }
			part = o->second;
			words.resize(now.size());
		}
		std::vector<int64_t> out;
		for (const std::string &s : words) {
			int64_t n = 0;
			if (!NumberOf(s, scale, n)) break;
			n = n * part / 100;
			if (n < least || n > most) { this->Wrong("\"" + std::string(word) + "\" can be from " + Show(least, scale) + " to " + Show(most, scale) + "."); return now; }
			out.push_back(n);
		}
		if (out.size() != now.size() || words.size() != now.size()) { this->Wrong("After \"" + std::string(word) + "\" " + (now.size() == 1 ? "comes one number" : "come " + std::to_string(now.size()) + " numbers") + (scale == 1 ? ", without a point." : ".")); return now; }
		return out;
	}
	template <class T> void Number(const char *word, T &v, int scale, int64_t least, int64_t most) { v = T(this->Numbers(word, {int64_t(v)}, scale, least, most)[0]); }
	template <class T, size_t N> void Choice(const char *word, T &v, const char *const (&names)[N])
	{
		if (this->Writes()) this->Put(word, names[size_t(v)]);
		if (!this->Take(word)) return;
		std::string list;
		for (size_t i = 0; i < N; i++) { if (Lower(this->line->rest) == names[i]) { v = T(i); return; } list += (i ? ", " : "") + std::string(names[i]); }
		this->Wrong("After \"" + std::string(word) + "\" comes one of these: " + list + ".");
	}
	/** Some of a list. */
	template <class T, size_t N> void Some(const char *word, T &bits, const char *const (&names)[N])
	{
		if (this->Writes()) { std::string s; for (size_t i = 0; i < N; i++) if (bits >> i & 1) s += (s.empty() ? "" : " ") + std::string(names[i]); this->Put(word, s.empty() ? "nothing" : s); }
		if (!this->Take(word)) return;
		uint32_t now = 0;
		for (const std::string &w : WordsOf(Lower(this->line->rest))) {
			size_t i = 0;
			while (i < N && w != names[i]) i++;
			if (i < N) now |= 1u << i;
			else if (w != "nothing") { std::string list; for (const char *n : names) list += (list.empty() ? "" : ", ") + std::string(n); return this->Wrong("\"" + w + "\" is not one of these: " + list + "."); }
		}
		bits = T(now);
	}
	template <class T> void Years(T &from, T &until)
	{
		if (this->Writes()) this->Put("years", std::to_string(from) + (until >= FOREVER ? "" : " " + std::to_string(until)));
		if (!this->Take("years")) return;
		const std::vector<std::string> words = WordsOf(this->line->rest);
		int64_t a = 0, b = FOREVER;
		if (words.empty() || words.size() > 2 || !NumberOf(words[0], 1, a) || (words.size() == 2 && !NumberOf(words[1], 1, b)) || a < 0 || b < a || b > FOREVER) return this->Wrong("After \"years\" comes the first year, and the last one if there is one.");
		from = T(a); until = T(b);
	}
	int CargoOf(const std::string &name) const { const int own = this->mine.empty() ? -1 : this->all.Find(Good::Cargo, this->mine + Lower(name)); return own >= 0 ? own : this->all.Find(Good::Cargo, name); }
	void Load(const char *word, Cargo &v, bool none)
	{
		if (this->Writes()) this->Put(word, v == NOTHING ? "nothing" : this->all.cargos[size_t(v)].name);
		if (!this->Take(word)) return;
		if (none && Lower(this->line->rest) == "nothing") { v = NOTHING; return; }
		if (const int c = this->CargoOf(this->line->rest); c >= 0) v = Cargo(c); else this->Wrong("There is no cargo \"" + this->line->rest + "\".");
	}

	/* What all vehicles have. */
	template <class M> void Vehicle(M &m)
	{
		this->Text("name", m.name, 40);
		this->Text("about", m.about, 160);
		this->Years(m.from, m.until);
		this->Number("life", m.life, 1, 1, 100);
		this->Number("price", m.price, 100, 0, 100000000000);
		this->Number("running", m.running, 100, 0, 100000000000);
		this->Number("reliability", m.reliability, 10, 100, 1000);
		this->Some("climates", m.climates, CLIMATES);
	}
	template <class M> void Hold(M &m, int64_t most)
	{
		this->Load("cargo", m.load, std::is_same_v<M, TrainModel>);
		this->Number("room", m.room, 1, 0, most);
		this->Number("loading", m.speed, 1, 0, 500);
		this->Some("takes", m.looks, LOOKS);
	}

	void Thing(TrainModel &m)
	{
		this->Vehicle(m);
		this->Choice("engine", m.engine, YES_NO);
		this->Choice("cab", m.cab, YES_NO);
		this->Number("speed", m.kmh, 1, 0, 500);
		this->Number("power", m.power, 1, 0, 20000);
		this->Number("pull", m.pull, 1, 0, 1500);
		this->Number("weight", m.tonnes, 1, 1, 300);
		this->Number("length", m.length, 10, 60, 200);
		this->Number("pivot", m.pivot, 10, 12, 90);
		this->Hold(m, 1000);
		if (this->Writes()) this->Put("track", this->all.from[size_t(Good::Track)][size_t(m.needs)].key);
		if (this->Take("track")) {
			int at = this->all.Find(Good::Track, this->mine + Lower(this->line->rest));
			if (at < 0) at = this->all.Find(Good::Track, this->line->rest);
			if (at < 0) this->Wrong("There is no track \"" + this->line->rest + "\". One of your own must stand before the train."); else m.needs = Rail(at);
		}
	}
	void Thing(RoadModel &m)
	{
		this->Vehicle(m);
		this->Number("speed", m.kmh, 1, 10, 200);
		this->Number("power", m.power, 1, 5, 2000);
		this->Number("weight", m.kilograms, 1000, 500, 60000);
		this->Number("length", m.length, 10, 35, m.tram ? 270 : 200);
		this->Hold(m, 1000);
	}
	/* No size is larger than the largest built-in one, because docks, bridges and airports are made for that. */
	void Thing(ShipModel &m)
	{
		this->Vehicle(m);
		this->Text("type", m.type, 30);
		this->Number("speed", m.kmh, 1, 5, 150);
		this->Number("river", m.river, 1, 10, 100);
		this->Number("length", m.length, 10, 80, 1850);
		this->Number("beam", m.size.beam, 10, 20, 260);
		this->Number("draught", m.size.draught, 10, 3, 85);
		this->Number("height", m.size.height, 10, 20, 350);
		this->Hold(m, 20000);
	}
	void Thing(PlaneModel &m)
	{
		this->Vehicle(m);
		this->Text("type", m.type, 30);
		this->Number("speed", m.kmh, 1, 60, 3000);
		this->Number("range", m.range, 1000, 1000, 100000);
		this->Number("runway", m.runway, 1, m.Rises() ? 0 : 250, m.Rises() ? 0 : 1800);
		this->Number("length", m.length, 10, 60, m.Rises() ? 200 : 660);
		this->Number("wings", m.span, 10, 60, m.Rises() ? 240 : 600);
		this->Number("height", m.height, 10, 20, 220);
		this->Number("mail", m.mail, 1, 0, 1000);
		this->Number("noise", m.noise, 1, 0, 50);
		this->Hold(m, 2000);
	}
	void Thing(BuildingSpec &s)
	{
		this->Text("name", s.name, 40);
		std::vector<int64_t> two = this->Numbers("size", {s.width, s.depth}, 1, 4, 100);
		s.width = uint8_t(two[0]); s.depth = uint8_t(two[1]);
		two = this->Numbers("floors", {s.least_floors, s.most_floors}, 1, 1, 40);
		s.least_floors = uint8_t(two[0]); s.most_floors = uint8_t(two[1]);
		this->Number("homes", s.homes, 1, 0, 60);
		this->Number("jobs", s.jobs, 1, 0, 60);
		this->Years(s.from, s.until);
		const std::vector<int64_t> zones = this->Numbers("often", {std::begin(s.often), std::end(s.often)}, 1, 0, 200);
		for (size_t i = 0; i < zones.size(); i++) s.often[i] = uint8_t(zones[i]);
		this->Choice("town", s.size, SIZES);
		this->Choice("row", s.row, YES_NO);
		this->Choice("once", s.once, YES_NO);
		this->Number("people", s.people, 1, 0, 100000);
	}
	void Thing(BridgeSpec &s)
	{
		this->Text("name", s.name, 40);
		this->Number("from", s.from, 1, 0, FOREVER);
		this->Number("price", s.price, 10, 100, 20000);
		this->Number("longest", s.longest, 1, 20, 10000);
		this->Number("highest", s.highest, 1, 5, 200);
		this->Number("speed", s.speed, 1, 20, 600);
		this->Number("pillars", s.span, 1, 5, 2000);
		this->Number("beside", s.room, 1, 0, 10);
		this->Choice("canals", s.water, YES_NO);
	}
	void Thing(StyleSpec &s)
	{
		this->Text("name", s.name, 40);
		this->Number("from", s.from, 1, 0, FOREVER);
		this->Some("for", s.stops, STOPS);
		std::vector<int64_t> two = this->Numbers("tracks", {s.least_tracks, s.most_tracks}, 1, 1, 12);
		s.least_tracks = uint8_t(two[0]); s.most_tracks = uint8_t(two[1]);
		two = this->Numbers("length", {s.least, s.most}, 1, 0, 1000);
		s.least = int32_t(two[0]); s.most = int32_t(two[1]);
		this->Number("price", s.price, 1, 25, 1000);
	}
	void Thing(RailSpec &s)
	{
		this->Text("name", s.name, 40);
		this->Number("from", s.from, 1, 0, FOREVER);
		this->Number("price", s.extra, 100, -8000, 10000000);
		this->Number("keep", s.keep, 10, 100, 20000);
		this->Number("speed", s.kmh, 1, 0, 600);
		this->Choice("own-trains", s.own, YES_NO);
	}
	void Thing(MarkSpec &s)
	{
		this->Text("name", s.name, 40);
		this->Years(s.from, s.until);
		this->Number("price", s.price, 100, 0, 100000000000);
		this->Number("height", s.height, 1, 1, 200);
		this->Number("room", s.room, 1, 3, Landmark::MOST_ROOM);
		this->Choice("place", s.place, PLACES);
		this->Some("climates", s.climates, CLIMATES);
		this->Number("many", s.many, 1, 0, 100);
		this->Choice("build", s.build, YES_NO);
		this->Choice("remove", s.remove, YES_NO);
	}
	void Thing(CargoSpec &s)
	{
		this->Text("name", s.name, 30);
		if (!*s.unit) s.unit = "-";
		this->Text("unit", s.unit, 30); // "-" for things that are counted themselves: 12 kites.
		if (!std::strcmp(s.unit, "-")) s.unit = "";
		this->Number("weight", s.kilograms, 1, 1, 5000);
		this->Number("price", s.price, 100, 100, 10000000);
		this->Number("patience", s.patience, 1, 10, 10000);
		this->Number("speed", s.speed, 1, 5, 1000);
		this->Number("waits", s.waits, 1, 0, 100);
		this->Choice("look", s.look, LOOKS);
		this->Choice("towns", s.town, YES_NO);
	}
	std::string Flows(const Recipe::Flow (&all_of)[2]) const
	{
		std::string s;
		for (const Recipe::Flow &f : all_of) if (f.amount) s += (s.empty() ? "" : " + ") + std::to_string(f.amount) + " " + this->all.cargos[size_t(f.kind)].name;
		return s;
	}
	bool Flows(const std::string &s, Recipe::Flow (&into)[2]) const
	{
		if (Trim(s).empty()) return true;
		const std::vector<std::string> list = Split(s, '+');
		if (list.size() > 2) return false;
		for (size_t i = 0; i < list.size(); i++) {
			const size_t cut = list[i].find(' ');
			int64_t n = 0;
			if (cut == std::string::npos || !NumberOf(list[i].substr(0, cut), 1, n) || n < 1 || n > 100) return false;
			const int c = this->CargoOf(Trim(rv::Cut(list[i], cut)));
			if (c < 0 || Cargo(c) == Cargo::People || Cargo(c) == Cargo::Mail) return false;
			into[i] = {Cargo(c), int32_t(n)};
		}
		return true;
	}
	void Thing(WorksSpec &s)
	{
		this->Text("name", s.name, 40);
		this->Choice("type", s.type, CLASSES);
		this->Some("climates", s.climates, CLIMATES);
		this->Choice("place", s.siting, SITINGS);
		std::vector<int64_t> two = this->Numbers("site", {s.half_width * 2, s.half_depth * 2}, 1, 20, 240);
		s.half_width = uint8_t(two[0] / 2); s.half_depth = uint8_t(two[1] / 2);
		this->Number("often", s.often, 1, 0, 50);
		this->Number("price", s.price, 100, 0, 1000000000000);
		this->Number("fields", s.fields, 1, 0, 20);
		if (this->Writes()) for (const Recipe &r : s.recipes) if (r.rounds) this->Put("recipe", std::to_string(r.rounds) + ": " + this->Flows(r.in) + " > " + this->Flows(r.out));
		if (this->Take("recipe")) {
			const int nth = this->seen["recipe"];
			if (nth == 1) for (Recipe &r : s.recipes) r = {};
			const std::string &t = this->line->rest;
			const size_t colon = t.find(':'), arrow = t.find('>');
			Recipe r;
			int64_t rounds = 0;
			if (nth > 4 || colon == std::string::npos || arrow == std::string::npos || arrow < colon || !NumberOf(Trim(t.substr(0, colon)), 1, rounds) || rounds < 1 || rounds > 1000 || !this->Flows(rv::Cut(t, colon + 1, arrow - colon - 1), r.in) || !this->Flows(rv::Cut(t, arrow + 1), r.out)) this->Wrong("Write how often in a month, what goes in and what comes out, such as: recipe 90: 1 coal + 2 iron ore > 2 steel. At most four recipes, with two kinds on each side, and no people or mail.");
			else { r.rounds = int32_t(rounds); s.recipes[nth - 1] = r; }
		}
		if (this->Writes()) for (const PartSpec &p : s.parts) if (p.count) this->Put("part", std::string(PARTS[size_t(p.kind)]) + " " + std::to_string(p.count) + " " + std::to_string(p.width) + " " + std::to_string(p.depth) + " " + std::to_string(p.height));
		if (this->Take("part")) {
			const int nth = this->seen["part"];
			if (nth == 1) for (PartSpec &p : s.parts) p = {};
			const std::vector<std::string> w = WordsOf(Lower(this->line->rest));
			int64_t n[4] = {};
			size_t kind = 0;
			bool ok = w.size() == 5 && nth <= 6;
			while (ok && kind < std::size(PARTS) && w[0] != PARTS[kind]) kind++;
			ok = ok && kind < std::size(PARTS);
			for (size_t i = 0; i < 4 && ok; i++) ok = NumberOf(w[i + 1], 1, n[i]) && n[i] >= (i == 3 ? 0 : 1) && n[i] <= (i == 0 ? 6 : 100);
			if (!ok) { std::string list; for (const char *p : PARTS) list += (list.empty() ? "" : ", ") + std::string(p); this->Wrong("Write what it is, how many, and the width, depth and height in metres, such as: part hall 1 26 14 10. At most six lines. There are: " + list + "."); }
			else s.parts[nth - 1] = {PartKind(kind), uint8_t(n[0]), uint8_t(n[1]), uint8_t(n[2]), uint8_t(n[3])};
		}
	}
	void List(const char *word, std::vector<const char *> &v)
	{
		if (this->Writes()) { std::string s; for (const char *p : v) s += (s.empty() ? "" : ", ") + std::string(p); if (!v.empty()) this->Put(word, s); }
		if (!this->Take(word)) return;
		if (this->seen[word] == 1) v.clear();
		for (const std::string &s : Split(this->line->rest, ',')) {
			if (!GoodText(s, 24) || v.size() >= 1000) return this->Wrong("Write parts of names with commas between them, each with at most 24 letters.");
			v.push_back(this->Keep(s));
		}
	}
	void Thing(NameParts &n)
	{
		this->Text("name", n.name, 40);
		this->List("first", n.first); this->List("last", n.last); this->List("river", n.river); this->List("coast", n.coast); this->List("hill", n.hill); this->List("before", n.before);
	}
};

/* What cannot be right. Empty: all is well. */
std::string Odd(const TrainModel &m)
{
	if (m.pivot * 2 + 10 > m.length) return "The pivots must be inside the vehicle: \"pivot\" is from its middle to each of them.";
	if (m.engine && (m.power < 10 || m.pull < 5 || m.kmh < 10)) return "An engine needs power, pull and speed.";
	if (!m.engine && m.room < 1) return "A wagon needs room for cargo.";
	if ((m.load == NOTHING) != (m.room == 0) || (m.room > 0 && m.speed < 1)) return "Room for cargo needs \"cargo\" and \"loading\", and the other way around.";
	return "";
}
template <class M> std::string Odd(const M &m) { return m.load == NOTHING || m.room < 1 || m.speed < 1 ? "It needs \"cargo\", \"room\" and \"loading\"." : ""; }
std::string Odd(const RoadModel &m)
{
	if (m.joint && (m.joint < 25 || m.joint > m.length - 25)) return "The joint would be outside the vehicle, or too near its end. Take one without a joint, or another length.";
	return Odd<RoadModel>(m);
}
std::string Odd(const ShipModel &m)
{
	if (m.size.beam * 5 > m.length * 2) return "It is too wide for its length: at most two fifths of it.";
	if (FitsCanals(m.size) && m.length > 600) return "A boat that fits in canals can be at most 60 m long, because of the locks. Make it wider, higher or shorter.";
	return Odd<ShipModel>(m);
}
std::string Odd(const BuildingSpec &s)
{
	if (s.once && !s.homes && !s.jobs) return "";
	if (s.least_floors > s.most_floors) return "The lowest number of floors comes first.";
	return !s.homes && !s.jobs && std::any_of(std::begin(s.often), std::end(s.often), [](uint8_t n) { return n > 0; }) ? "A house needs homes or jobs." : "";
}
std::string Odd(const CargoSpec &) { return ""; }
std::string Odd(const BridgeSpec &) { return ""; }
std::string Odd(const MarkSpec &s) { return s.climates ? "" : "It needs a climate."; }
std::string Odd(const StyleSpec &s)
{
	if (s.least_tracks > s.most_tracks || (s.most && s.least > s.most)) return "The lowest number comes first.";
	return s.stops ? "" : "It must be made for something, such as: for trains.";
}
std::string Odd(const RailSpec &s)
{
	if (s.from < 1) return "Say from which year it is there, such as: from 1964.";
	return s.kmh && s.kmh < 20 ? "Trains cannot run so slowly. 0 means no limit." : "";
}
std::string Odd(const WorksSpec &s)
{
	bool in = false, out = false;
	for (const Recipe &r : s.recipes) for (int i = 0; i < 2; i++) { in |= r.in[i].amount > 0; out |= r.out[i].amount > 0; }
	if (in != (s.type != WorksClass::Producer) || (!out && s.type != WorksClass::User)) return "A producer only makes things, a user takes them, and a factory does both.";
	for (const Recipe &r : s.recipes) if (r.rounds && s.type == WorksClass::Factory && (!r.in[0].amount || !r.out[0].amount)) return "Each recipe of a factory needs something on both sides.";
	if (s.siting == Siting::Offshore && (s.type != WorksClass::Producer || s.half_width > 30 || s.half_depth > 22 || s.fields)) return "In the sea only a producer can stand, on a site of at most 60 by 44 m without fields.";
	if (!s.parts[0].count) return "Something must stand on the site: write \"part\".";
	for (const PartSpec &p : s.parts) if (p.count && (p.width > s.half_width * 2 - 6 || p.depth > s.half_depth * 2 - 6)) return "A part is larger than the site.";
	return s.climates ? "" : "It needs a climate.";
}
std::string Odd(const NameParts &n) { return n.first.size() < 8 || n.last.size() < 3 ? "A list of names needs at least 8 parts after \"first\" and 3 after \"last\"." : ""; }

} // namespace

/* ---------------------------------------------------------------- The catalog */

static Slots SlotsFor(const WorksSpec &spec)
{
	Slots out;
	for (const Recipe &r : spec.recipes) {
		for (Recipe::Flow f : r.in) if (f.amount && out.In(f.kind) < 0) out.in.push_back(f.kind);
		for (Recipe::Flow f : r.out) if (f.amount && out.Out(f.kind) < 0) out.out.push_back(f.kind);
	}
	return out;
}

static std::unique_ptr<Catalog> BuiltIn()
{
	auto c = std::make_unique<Catalog>();
	c->trains = OwnTrains(); c->roads = OwnRoads(); c->ships = OwnShips(); c->planes = OwnPlanes();
	c->own = {int32_t(c->trains.size()), int32_t(c->roads.size()), int32_t(c->ships.size()), int32_t(c->planes.size())};
	for (int k = 0; k < BUILDINGS; k++) c->houses.push_back(OwnHouse(BuildingKind(k)));
	for (int k = 0; k < WORKS; k++) { c->works.push_back(OwnWorks(Works(k))); c->years.push_back({0, FOREVER}); }
	c->years[size_t(Works::OilRig)] = {tune::RIG_FROM, tune::RIG_UNTIL};
	for (int k = 0; k <= CARGOS; k++) { c->cargos.push_back(OwnCargo(Cargo(k))); c->cargos.back().town = OwnTownTakes(Cargo(k)); }
	for (int k = 0; k < int(BridgeKind::COUNT); k++) c->bridges.push_back(OwnBridge(BridgeKind(k)));
	for (int k = 0; k < int(Rail::COUNT); k++) c->rails.push_back(OwnRail(Rail(k)));
	auto keys = [&](Good kind, const auto &list, size_t count) { for (size_t i = 0; i < count; i++) c->from[size_t(kind)].push_back({KeyOf(list[i].name), int32_t(i), "", -1}); };
	keys(Good::Train, c->trains, c->trains.size()); keys(Good::Road, c->roads, c->roads.size()); keys(Good::Ship, c->ships, c->ships.size()); keys(Good::Aircraft, c->planes, c->planes.size());
	keys(Good::House, c->houses, c->houses.size()); keys(Good::Industry, c->works, c->works.size()); keys(Good::Cargo, c->cargos, size_t(CARGOS)); keys(Good::Bridge, c->bridges, c->bridges.size());
	c->from[size_t(Good::Bridge)][0].key.clear(); // Auto is a choice, not a bridge.
	for (size_t k = 0; k < std::size(RAILS); k++) c->from[size_t(Good::Track)].push_back({RAILS[k], int32_t(k), "", -1});
	for (size_t k = 0; k < std::size(STYLES); k++) { c->styles.push_back(OWN_STYLES[k]); c->from[size_t(Good::Station)].push_back({STYLES[k], int32_t(k), "", -1}); }
	/* The numbers after the last built-in ones mean "none", so nothing real may stand there. */
	c->houses.push_back(c->houses.back());
	c->houses.back().once = true; c->houses.back().homes = c->houses.back().jobs = 0;
	for (uint8_t &n : c->houses.back().often) n = 0;
	c->works.push_back(c->works.back());
	c->works.back().climates = 0; c->works.back().often = 0;
	c->years.push_back({FOREVER, 0});
	c->bridges.push_back(OwnBridge(BridgeKind::Stone));
	c->bridges.back().from = FOREVER + 1;
	c->rails.push_back(OwnRail(Rail::Maglev));
	c->rails.back().from = 0; // From no year at all.
	c->styles.push_back({"", FOREVER + 1}); c->from[size_t(Good::Station)].push_back({});
	for (size_t k = 0; k < std::size(OWN_MARKS); k++) { c->marks.push_back(OWN_MARKS[k]); c->from[size_t(Good::Object)].push_back({KeyOf(OWN_MARKS[k].name), int32_t(k), "", -1}); }
	c->marks.push_back({"", FOREVER + 1}); c->marks.back().climates = 0; c->from[size_t(Good::Object)].push_back({});
	c->from[size_t(Good::Bridge)].push_back({}); c->from[size_t(Good::Track)].push_back({});
	c->from[size_t(Good::Cargo)].push_back({}); // NOTHING.
	c->from[size_t(Good::House)].push_back({}); c->from[size_t(Good::Industry)].push_back({});
	for (const WorksSpec &s : c->works) c->slots.push_back(SlotsFor(s));
	return c;
}

/** Calls something with the list for this kind. */
template <class C, class F> static auto With(C &c, Good kind, F &&f)
{
	switch (kind) {
		case Good::Train: return f(c.trains);
		case Good::Road: return f(c.roads);
		case Good::Ship: return f(c.ships);
		case Good::Aircraft: return f(c.planes);
		case Good::House: return f(c.houses);
		case Good::Industry: return f(c.works);
		case Good::Cargo: return f(c.cargos);
		case Good::Bridge: return f(c.bridges);
		case Good::Track: return f(c.rails);
		case Good::Station: return f(c.styles);
		case Good::Object: return f(c.marks);
		default: return f(c.names);
	}
}

int Catalog::Find(Good kind, const std::string &key) const
{
	const std::vector<Origin> &list = this->from[size_t(kind)];
	const std::string small = Lower(key);
	for (size_t i = list.size(); i-- > 0;) if (!list[i].key.empty() && list[i].key == small) return int(i);
	return With(*this, kind, [&](const auto &things) { for (size_t i = list.size(); i-- > 0;) if (!list[i].key.empty() && Lower(things[i].name) == small) return int(i); return -1; });
}

std::string Catalog::Describe(Good kind, int number) const
{
	const std::vector<Origin> &list = this->from[size_t(kind)];
	if (number < 0 || size_t(number) >= list.size() || list[size_t(number)].key.empty()) return "";
	const Origin &o = list[size_t(number)];
	Form f(const_cast<Catalog &>(*this)); // It only writes.
	With(*this, kind, [&](const auto &things) { auto copy = things[size_t(number)]; f.Thing(copy); });
	std::string key = o.key;
	if (const size_t cut = key.find(':'); cut != std::string::npos) key = rv::Cut(key, cut + 1);
	std::string out = std::string(WordOf(kind)) + " " + key + "\n";
	if (kind != Good::Names) out += "\tlike " + this->from[size_t(kind)][size_t(o.like)].key + "\n";
	if (kind == Good::Industry && this->years[size_t(number)] != std::pair<int32_t, int32_t>{0, FOREVER}) f.out += "\tyears " + std::to_string(this->years[size_t(number)].first) + (this->years[size_t(number)].second >= FOREVER ? "" : " " + std::to_string(this->years[size_t(number)].second)) + "\n";
	return out + f.out + (o.picture.empty() ? "" : "\tpicture " + o.picture + "\n");
}

/** Takes the built-in models from number `first` on away, or puts them behind what is there now. Their numbers change, so what points to them moves along. */
template <class M> static std::pair<std::vector<M>, std::vector<Origin>> CutTail(std::vector<M> &things, std::vector<Origin> &from, size_t first)
{
	std::pair<std::vector<M>, std::vector<Origin>> out{{things.begin() + std::ptrdiff_t(first), things.end()}, {from.begin() + std::ptrdiff_t(first), from.end()}};
	things.resize(first); from.resize(first);
	return out;
}
template <class M> static void PutTail(std::vector<M> &things, std::vector<Origin> &from, std::pair<std::vector<M>, std::vector<Origin>> tail, size_t first)
{
	const int32_t move = int32_t(things.size() - first);
	for (M &m : tail.first) { if constexpr (std::is_same_v<M, TrainModel>) if (m.partner >= int32_t(first)) m.partner += move; things.push_back(m); }
	for (Origin &o : tail.second) { if (o.like >= int32_t(first)) o.like += move; from.push_back(o); }
}

std::unique_ptr<Catalog> MakeCatalog(const std::vector<UsedAddOn> &used, std::vector<AddOnProblem> &problems, const Catalog::Counts *own)
{
	std::unique_ptr<Catalog> c = BuiltIn();
	const size_t before = problems.size();
	if (used.size() > MOST_ADDONS) { problems.push_back({"", 0, "At most " + std::to_string(MOST_ADDONS) + " add-ons can be used together."}); return nullptr; }
	if (used.empty()) return c;
	c->used = used;
	Hasher seal;
	for (const UsedAddOn &u : used) seal(u.text, u.chosen);
	const Catalog::Counts all = c->own;
	if (own) for (size_t i = 0; i < all.size(); i++) if ((*own)[i] < 1 || (*own)[i] > all[i]) { problems.push_back({"", 0, "This game was saved by a later version of Riverfold."}); return nullptr; }
	if (own && *own != all) { c->own = *own; seal(c->own); }
	auto &from = c->from;
	auto trains = CutTail(c->trains, from[size_t(Good::Train)], size_t(c->own[0]));
	auto roads = CutTail(c->roads, from[size_t(Good::Road)], size_t(c->own[1]));
	auto ships = CutTail(c->ships, from[size_t(Good::Ship)], size_t(c->own[2]));
	auto planes = CutTail(c->planes, from[size_t(Good::Aircraft)], size_t(c->own[3]));
	c->digest = seal.hash ? seal.hash : 1;
	for (const UsedAddOn &u : used) {
		AddOn a;
		if (!ReadAddOn(u.text, a, problems)) continue;
		const int32_t mine = int32_t(c->addons.size());
		auto wrong = [&](int line, const std::string &text) { if (problems.size() < before + 100) problems.push_back({a.key, line, text}); };
		for (const AddOn &o : c->addons) {
			if (o.key == a.key) wrong(0, "This add-on is there twice.");
			if (std::find(a.against.begin(), a.against.end(), o.key) != a.against.end() || std::find(o.against.begin(), o.against.end(), a.key) != o.against.end()) wrong(0, "It cannot be used together with \"" + o.name + "\".");
		}
		for (const AddOn::Need &n : a.needs) {
			const AddOn *have = nullptr;
			for (const AddOn &o : c->addons) if (o.key == n.key) have = &o;
			if (!have) wrong(0, "It needs the add-on \"" + n.key + "\" before it.");
			else if (have->version < n.version) wrong(0, "It needs version " + std::to_string(n.version) + " of \"" + have->name + "\", and this is version " + std::to_string(have->version) + ".");
		}
		std::map<std::string, int32_t> options;
		for (const AddOn::Option &o : a.options) {
			auto v = u.chosen.find(o.key);
			options[o.key] = v == u.chosen.end() ? o.normal : std::clamp(v->second, o.least, o.most);
		}
		/* Something of this add-on, or of the game or another one. */
		auto find = [&](Good kind, const std::string &key) { const int own = c->Find(kind, a.key + ":" + Lower(key)); return own >= 0 ? own : c->Find(kind, key); };
		for (const AddOn::Block &b : a.blocks) {
			With(*c, b.kind, [&](auto &things) {
				using Thing = std::remove_reference_t<decltype(things[0])>;
				std::vector<Origin> &list = c->from[size_t(b.kind)];
				Form f(*c);
				f.options = &options; f.mine = a.key + ":";
				Thing now{};
				Origin origin;
				std::pair<int32_t, int32_t> years{0, FOREVER};
				int at = -1, partner = -1;
				size_t first = 0;
				if (b.change) {
					if (at = find(b.kind, b.key); at < 0) return wrong(b.line, "There is no " + std::string(WordOf(b.kind)) + " \"" + b.key + "\" to change.");
					now = things[size_t(at)]; origin = list[size_t(at)];
					if constexpr (std::is_same_v<Thing, WorksSpec>) years = c->years[size_t(at)];
				} else {
					if (c->Find(b.kind, a.key + ":" + b.key) >= 0) return wrong(b.line, "This key is there twice.");
					if (things.size() >= (b.kind == Good::Cargo ? size_t(MOST_CARGOS) : b.kind == Good::House || b.kind >= Good::Industry ? size_t(MOST_KINDS) : MOST_MODELS)) return wrong(b.line, "There are too many of these.");
					if constexpr (!std::is_same_v<Thing, NameParts>) {
						/* Everything is like something else at first. Then the text only says what is different. */
						if (b.lines.empty() || b.lines[0].word != "like") return wrong(b.line, "The first line must be \"like\" and something that exists, such as: like " + (list[0].key.empty() ? list[1] : list[0]).key + ".");
						const int like = find(b.kind, b.lines[0].rest);
						if (like < 0) return wrong(b.lines[0].number, "There is no " + std::string(WordOf(b.kind)) + " \"" + b.lines[0].rest + "\".");
						now = things[size_t(like)];
						origin.like = list[size_t(like)].like; origin.picture = list[size_t(like)].addon == mine ? list[size_t(like)].picture : "";
						first = 1;
						if constexpr (std::is_same_v<Thing, TrainModel>) now.partner = -1;
						if constexpr (std::is_same_v<Thing, BuildingSpec>) now.once = false;
						if constexpr (std::is_same_v<Thing, WorksSpec>) years = c->years[size_t(like)];
					}
					origin.key = a.key + ":" + b.key; origin.addon = mine;
				}
				bool wanted = true, bad = false;
				for (size_t i = first; i < b.lines.size(); i++) {
					const AddOn::Line &line = b.lines[i];
					f.line = &line; f.known = false; f.problem.clear(); f.seen[line.word]++;
					if (line.word == "only") {
						const std::vector<std::string> w = WordsOf(line.rest);
						int64_t n = 0;
						auto o = w.empty() ? options.end() : options.find(w[0]);
						if (w.size() != 2 || o == options.end() || !NumberOf(w[1], 1, n)) f.Wrong("After \"only\" comes the key of a setting and a value."); else wanted &= o->second == n;
						f.known = true;
					} else if (line.word == "picture") {
						f.known = true;
						if (GoodPath(line.rest)) { origin.picture = line.rest; origin.addon = mine; } else f.Wrong("This must be the path of a file inside the folder of the add-on.");
					} else if constexpr (std::is_same_v<Thing, TrainModel>) {
						if (line.word == "partner") {
							f.known = true;
							partner = line.rest == b.key ? int(things.size()) : find(Good::Train, line.rest);
							if (partner < 0 || b.change) f.Wrong("The partner must be this one itself, or one that stands before it."); else now.partner = partner;
						} else f.Thing(now);
					} else if constexpr (std::is_same_v<Thing, WorksSpec>) {
						if (line.word == "years") f.Years(years.first, years.second); else f.Thing(now);
					} else f.Thing(now);
					if (!f.known) f.Wrong("\"" + line.word + "\" is not known for " + (b.kind == Good::Aircraft || b.kind == Good::Industry || b.kind == Good::Object ? "an " : b.kind == Good::Names || b.kind == Good::Cargo ? "" : "a ") + WordOf(b.kind) + ".");
					if (!f.problem.empty()) { wrong(line.number, f.problem); bad = true; }
				}
				auto tell = [&](const std::string &what) { c->log.push_back(a.key + ", line " + std::to_string(b.line) + ": " + what + "."); };
				const std::string thing = std::string(WordOf(b.kind)) + " " + b.key;
				if (bad) return;
				if (!wanted) return tell("leaves out " + thing + ", because of a setting");
				if (const std::string odd = Odd(now); !odd.empty()) return wrong(b.line, odd);
				if constexpr (std::is_same_v<Thing, CargoSpec>) if (!b.change && now.group == CargoGroup::People) return wrong(b.line, "People and their mail know where they want to go. New cargo must be like something else.");
				if constexpr (std::is_same_v<Thing, TrainModel>) if (const RailSpec &on = c->rails[size_t(now.needs)]; on.from == 0) return wrong(b.line, std::string("There is no year yet for this track. Write before it: change track ") + RAILS[size_t(on.like)] + ", and below that: from 1964.");
				if constexpr (std::is_same_v<Thing, NameParts>) {
					if (!*now.name) now.name = f.Keep(b.key);
					for (auto *l : {&now.river, &now.coast, &now.hill}) if (l->empty()) *l = now.last;
				}
				if (at < 0) { at = int(things.size()); things.push_back(now); list.push_back(origin); if constexpr (std::is_same_v<Thing, WorksSpec>) { c->years.push_back(years); c->slots.push_back({}); } }
				else { things[size_t(at)] = now; list[size_t(at)] = origin; }
				tell(b.change ? "changes " + thing : "brings " + thing + ", number " + std::to_string(at) + (origin.like < int32_t(list.size()) && b.kind != Good::Names ? ", like " + list[size_t(origin.like)].key : "") + (origin.picture.empty() ? "" : ", drawn by " + origin.picture));
				if constexpr (std::is_same_v<Thing, WorksSpec>) { c->years[size_t(at)] = years; c->slots[size_t(at)] = SlotsFor(now); }
			});
		}
		c->addons.push_back(std::move(a));
	}
	PutTail(c->trains, from[size_t(Good::Train)], std::move(trains), size_t(c->own[0]));
	PutTail(c->roads, from[size_t(Good::Road)], std::move(roads), size_t(c->own[1]));
	PutTail(c->ships, from[size_t(Good::Ship)], std::move(ships), size_t(c->own[2]));
	PutTail(c->planes, from[size_t(Good::Aircraft)], std::move(planes), size_t(c->own[3]));
	return problems.size() > before ? nullptr : std::move(c);
}

/* ---------------------------------------------------------------- The one of this game */

static std::atomic<const Catalog *> goods{nullptr};
static std::atomic<int> worlds{0};
static std::mutex change;
/** Old ones stay: a picture, or a thread that still writes a saved game, may read them. */
static std::vector<std::unique_ptr<const Catalog>> &Shelf() { static std::vector<std::unique_ptr<const Catalog>> all; return all; }

const Catalog &Goods()
{
	if (const Catalog *now = goods.load(std::memory_order_acquire)) return *now;
	static const std::unique_ptr<const Catalog> first = BuiltIn();
	const Catalog *none = nullptr;
	goods.compare_exchange_strong(none, first.get());
	return *goods.load(std::memory_order_acquire);
}

bool UseAddOns(const std::vector<UsedAddOn> &used, std::vector<AddOnProblem> &problems, const Catalog::Counts *own)
{
	const std::lock_guard<std::mutex> lock(change);
	std::unique_ptr<const Catalog> made = MakeCatalog(used, problems, own);
	if (!made) return false;
	if (made->digest == Goods().digest) return true;
	if (worlds.load() > 0) { problems.push_back({"", 0, "The game that runs now has other add-ons. Close it first."}); return false; }
	for (const auto &old : Shelf()) if (old->digest == made->digest) { goods.store(old.get(), std::memory_order_release); return true; }
	goods.store(made.get(), std::memory_order_release);
	Shelf().push_back(std::move(made));
	return true;
}

WorldHere::WorldHere() { worlds++; }
WorldHere::~WorldHere() { worlds--; }

const std::vector<TrainModel> &TrainModels() { return Goods().trains; }
const std::vector<RoadModel> &RoadModels() { return Goods().roads; }
const std::vector<ShipModel> &ShipModels() { return Goods().ships; }
const std::vector<PlaneModel> &PlaneModels() { return Goods().planes; }
const BridgeSpec &SpecOf(BridgeKind kind) { const auto &all = Goods().bridges; return all[size_t(kind) < all.size() ? size_t(kind) : size_t(BridgeKind::COUNT)]; }
const RailSpec &SpecOf(Rail rail) { const auto &all = Goods().rails; return all[size_t(rail) < all.size() ? size_t(rail) : size_t(Rail::COUNT)]; }
const CargoSpec &SpecOf(Cargo kind) { const auto &all = Goods().cargos; return all[size_t(kind) < all.size() ? size_t(kind) : size_t(CARGOS)]; }
template <> uint64_t Beyond<Cargo>() { const size_t n = Goods().cargos.size(); return n > size_t(CARGOS) + 1 ? n : size_t(CARGOS); }
const WorksSpec &SpecOf(Works kind) { const auto &all = Goods().works; return all[std::min(size_t(kind), all.size() - 1)]; }
const Slots &SlotsOf(Works kind) { const auto &all = Goods().slots; return all[std::min(size_t(kind), all.size() - 1)]; }
bool InTime(Works kind, int32_t year) { const auto &all = Goods().years; const auto y = all[std::min(size_t(kind), all.size() - 1)]; return year >= y.first && year <= y.second; }
const BuildingSpec &SpecOf(BuildingKind kind) { const auto &all = Goods().houses; return all[std::min(size_t(kind), all.size() - 1)]; }
template <> uint64_t Beyond<Works>() { const size_t n = Goods().works.size(); return n > size_t(WORKS) + 1 ? n : size_t(WORKS); }
template <> uint64_t Beyond<BuildingKind>() { const size_t n = Goods().houses.size(); return n > size_t(BUILDINGS) + 1 ? n : size_t(BUILDINGS); }
template <> uint64_t Beyond<BridgeKind>() { const size_t n = Goods().bridges.size(); return n > size_t(BridgeKind::COUNT) + 1 ? n : size_t(BridgeKind::COUNT); }
template <> uint64_t Beyond<StationStyle>() { const size_t n = Goods().styles.size(); return n > size_t(StationStyle::COUNT) + 1 ? n : size_t(StationStyle::COUNT); }
const StyleSpec &SpecOf(StationStyle style) { const auto &all = Goods().styles; return all[size_t(style) < all.size() ? size_t(style) : size_t(StationStyle::COUNT)]; }
template <> uint64_t Beyond<LandmarkKind>() { const size_t n = Goods().marks.size(); return n > size_t(LandmarkKind::COUNT) + 1 ? n : size_t(LandmarkKind::COUNT); }
const MarkSpec &SpecOf(LandmarkKind kind) { const auto &all = Goods().marks; return all[size_t(kind) < all.size() ? size_t(kind) : size_t(LandmarkKind::COUNT)]; }
const char *WhatIs(LandmarkKind kind) { return kind == LandmarkKind::Lighthouse ? "A lighthouse" : kind == LandmarkKind::Transmitter ? "A transmitter" : SpecOf(kind).name; }
template <> uint64_t Beyond<Rail>() { const size_t n = Goods().rails.size(); return n > size_t(Rail::COUNT) + 1 ? n : size_t(Rail::COUNT); }
template <> uint64_t Beyond<NameStyle>() { const size_t n = Goods().names.size(); return size_t(NameStyle::COUNT) + (n ? n + 1 : 0); }

/* ---------------------------------------------------------------- Presets */

std::string WritePreset(const Preset &p)
{
	std::string out = "preset " + p.name + "\n";
	for (const Preset::Item &i : p.items) {
		out += "use " + i.key + " " + std::to_string(i.version) + "\n";
		for (auto &[key, v] : i.chosen) out += "\t" + key + " " + std::to_string(v) + "\n";
	}
	return out;
}

bool ReadPreset(const std::string &text, Preset &out)
{
	Preset p;
	if (text.size() > LONGEST_TEXT || !AreLines(text)) return false;
	for (const std::string &raw : Split(text, '\n')) {
		const std::string line = Trim(raw);
		if (line.empty() || line[0] == '#') continue;
		const std::vector<std::string> w = WordsOf(line);
		int64_t n = 0;
		if (p.name.empty()) {
			if (w[0] != "preset" || !GoodText(Trim(rv::Cut(line, 6)), 60)) return false;
			p.name = Trim(rv::Cut(line, 6));
		} else if (w.size() == 3 && w[0] == "use" && GoodKey(w[1]) && NumberOf(w[2], 1, n) && n > 0 && n <= 1000000) p.items.push_back({w[1], int32_t(n), {}});
		else if (w.size() == 2 && !p.items.empty() && GoodKey(w[0]) && NumberOf(w[1], 1, n) && std::abs(n) <= 1000000) p.items.back().chosen[w[0]] = int32_t(n);
		else return false;
	}
	if (p.name.empty() || p.items.size() > MOST_ADDONS) return false;
	out = std::move(p);
	return true;
}

std::vector<UsedAddOn> Gather(const Preset &preset, const std::vector<std::string> &texts, std::vector<std::string> &missing)
{
	std::vector<std::pair<AddOn, const std::string *>> have;
	std::vector<AddOnProblem> none;
	for (const std::string &t : texts) { AddOn a; if (ReadAddOn(t, a, none)) have.push_back({std::move(a), &t}); }
	std::vector<UsedAddOn> out;
	for (const Preset::Item &i : preset.items) {
		const std::pair<AddOn, const std::string *> *best = nullptr;
		for (const auto &h : have) if (h.first.key == i.key && (!best || h.first.version > best->first.version)) best = &h;
		if (!best) { missing.push_back("The add-on \"" + i.key + "\", version " + std::to_string(i.version) + ", is not on this computer."); continue; }
		if (best->first.version < i.version) missing.push_back("\"" + best->first.name + "\" has version " + std::to_string(best->first.version) + " here, and version " + std::to_string(i.version) + " was used before.");
		out.push_back({*best->second, i.chosen});
	}
	return out;
}

void PutInOrder(std::vector<UsedAddOn> &used)
{
	std::vector<AddOn> read(used.size());
	std::vector<AddOnProblem> none;
	for (size_t i = 0; i < used.size(); i++) ReadAddOn(used[i].text, read[i], none);
	std::vector<bool> done(used.size(), false);
	std::vector<UsedAddOn> out;
	auto waits = [&](size_t i) { for (const AddOn::Need &n : read[i].needs) for (size_t k = 0; k < used.size(); k++) if (k != i && !done[k] && read[k].key == n.key) return true; return false; };
	while (out.size() < used.size()) {
		size_t next = used.size();
		for (size_t i = 0; i < used.size() && next == used.size(); i++) if (!done[i] && !waits(i)) next = i;
		for (size_t i = 0; i < used.size() && next == used.size(); i++) if (!done[i]) next = i; // They need each other. MakeCatalog says so.
		done[next] = true;
		out.push_back(std::move(used[next]));
	}
	used = std::move(out);
}

} // namespace rv

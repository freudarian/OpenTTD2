// Riverfold: the map window, and the buttons and the legend beside it.
#include "rvui/map.h"
#include <algorithm>
#include <chrono>
#include "rvui/vehicles.h"
#include "rvui/wash.h"
#include <cmath>

namespace rvui {

using namespace rv;

static constexpr double CLOSEST = 0.5;     ///< Metres for a pixel.
static constexpr double EDGE = 0.08;       ///< So much of the window may show nothing, beside the region.

struct MapTab { MapView view; const char *name, *tells, *icon; };
static const std::vector<MapTab> &MapTabs()
{
	static const std::vector<MapTab> tabs{
		{MapView::Network, "Network", "All roads, tracks, canals and stations", "Track"},
		{MapView::Owners, "Owners", "Who owns what", "Owners"},
		{MapView::Towns, "Towns", "Where a council decides, and what it thinks of you", "Towns"},
		{MapView::Service, "Coverage", "Which houses can reach a stop", "Catchment"},
		{MapView::Traffic, "Traffic", "Where vehicles lose time", "Traffic"},
		{MapView::Industries, "Industries", "How much of their products is taken away", "Industries"},
		{MapView::Flows, "Transport flows", "What travels from station to station in a month", "Flows"},
		{MapView::Speed, "Speed", "How fast each road and track may be used", "Speed"},
		{MapView::Shops, "Shops", "How full the shops of the towns are. Hide some goods to see one kind alone", "Shops"},
		{MapView::Profit, "Profit", "Which of your lines earn money and which lose it, this year and last", "Money"},
	};
	return tabs;
}

/** How long a picture is good, in seconds. Towns costs the most, and changes the least. */
static double GoodFor(MapView view)
{
	switch (view) {
		case MapView::Traffic: return 1;
		case MapView::Towns: case MapView::Service: case MapView::Flows: return 6;
		default: return 2;
	}
}

/* Ask::filter from 3: hidden companies, industries (two numbers) and cargo (two numbers), one bit for each. */
static constexpr size_t COMPANIES_AT = 3, WORKS_AT = 4, CARGO_AT = 6;
static constexpr int BITS = 31;
static bool Hidden(const Ask &ask, size_t at, int n) { return n >= 0 && n < 2 * BITS && (ask.Filter(at + size_t(n / BITS)) >> (n % BITS) & 1); }
static Ask Flip(const Ask &ask, size_t at, int n) { const size_t i = at + size_t(n / BITS); return ask.With(i, int32_t(uint32_t(ask.Filter(i)) ^ 1u << (n % BITS))); }
static MapHide HideOf(const Ask &ask)
{
	MapHide h;
	h.companies = uint32_t(ask.Filter(COMPANIES_AT));
	for (int k = 0; k < std::min(WorksEnd(), 2 * BITS); k++) if (Hidden(ask, WORKS_AT, k)) h.works.push_back(Works(k));
	for (int k = 0; k < std::min(CargosEnd(), 2 * BITS); k++) if (Hidden(ask, CARGO_AT, k)) h.cargo.push_back(Cargo(k));
	return h;
}
bool MapWindow::Quiet(Works kind) const { return this->view == MapView::Industries && std::binary_search(this->hide.works.begin(), this->hide.works.end(), kind); }

/* ---------------------------------------------------------------- The place */

double MapWindow::Closest() const { return std::min(CLOSEST, this->Furthest()); }
double MapWindow::Furthest() const { return std::max(2 * this->half.x / this->width, 2 * this->half.y / this->height) * (1 + EDGE); }

void MapWindow::Keep()
{
	if (this->metres <= 0 || !this->bounded) this->metres = this->Furthest();
	this->metres = std::clamp(this->metres, this->Closest(), this->Furthest());
	auto keep = [&](double &at, double half, int pixels) {
		const double most = std::max(0.0, half * (1 + EDGE) - pixels * this->metres / 2);
		at = std::clamp(at, -most, most);
	};
	keep(this->middle.x, this->half.x, this->width);
	keep(this->middle.y, this->half.y, this->height);
}

void MapWindow::Resize(int width, int height)
{
	width = std::clamp(width, 16, 4096); height = std::clamp(height, 16, 4096);
	if (width == this->width && height == this->height) return;
	this->width = width; this->height = height;
	this->Moved();
}

void MapWindow::Whole(const World &world)
{
	if (world.Map()) this->half = world.Map()->Half();
	this->bounded = true;
	this->middle = {};
	this->metres = this->Furthest();
	this->Moved();
}

void MapWindow::GoTo(Vec2 place) { this->middle = place; this->Moved(); }
void MapWindow::Drag(double dx, double dy) { if (dx == 0 && dy == 0) return; this->middle = this->middle + Vec2{-dx * this->metres, dy * this->metres}; this->Moved(); }

void MapWindow::Zoom(double steps, double x, double y)
{
	const Vec2 before = this->PlaceOf(x, y);
	this->metres *= std::exp2(-steps / 2);
	this->metres = std::clamp(this->metres, this->Closest(), this->Furthest());
	this->middle = this->middle + (before - this->PlaceOf(x, y));
	this->Moved();
}

Vec2 MapWindow::PlaceOf(double x, double y) const { return {this->middle.x + (x - this->width / 2.0) * this->metres, this->middle.y - (y - this->height / 2.0) * this->metres}; }

void MapWindow::PixelOf(Vec2 place, double &x, double &y) const
{
	const double m = this->metres > 0 ? this->metres : 1;
	x = this->width / 2.0 + (place.x - this->middle.x) / m;
	y = this->height / 2.0 - (place.y - this->middle.y) / m;
}

/* ---------------------------------------------------------------- The pictures */

void MapWindow::Take(const Ask &ask)
{
	const MapView view = MapView(std::clamp(ask.tab, 0, int32_t(MapView::COUNT) - 1));
	this->hidden = ask.Filter(0);
	this->only_mine = ask.Filter(1) != 0;
	this->names = ask.Filter(2) == 0;
	if (ask.about != this->town) { this->town = ask.about; this->go = ask.about != 0; }
	const MapHide hide = HideOf(ask);
	const bool clear = ask.taste && ask.taste->clear, same = hide == this->hide && clear == this->clear;
	this->hide = hide;
	this->clear = clear;
	if (view == this->view && ask.company == this->company && same) return;
	this->view = view;
	this->company = ask.company;
	this->over_old = true;
	this->rest = 1;                        // At once.
	this->Colour();
}

void MapWindow::ShowWater(const ShipSize *size, const Vec2 *from)
{
	if (!size && !this->water) return;
	this->water = size != nullptr;
	if (size) this->ship = *size;
	this->from = from ? *from : Vec2{1e9, 1e9};
	this->over_old = true;
	this->rest = 1;
}

void MapWindow::Begin(MapPicture &p, int &row) const
{
	p.low = this->PlaceOf(0, this->height);
	p.high = this->PlaceOf(this->width, 0);
	p.width = this->width; p.height = this->height;
	p.pixels.assign(size_t(p.width) * size_t(p.height), 0);
	row = 0;
}

void MapWindow::Finish(MapPicture &from, MapPicture &to)
{
	from.number = ++this->number;
	std::swap(from, to);
	from.pixels.clear();
	this->since = 0;
}

/** Below a view about something else the land is pale, so that only the view has strong colours. */
void MapWindow::Colour()
{
	const bool pale = !this->water && this->view != MapView::Network;
	if (this->bright.size() != this->land.pixels.size() || this->bright.empty()) return;
	this->pale = pale;
	for (size_t i = 0; i < this->bright.size(); i++) {
		const uint32_t c = this->bright[i], r = c >> 16 & 255, g = c >> 8 & 255, b = c & 255, grey = (r * 77 + g * 150 + b * 29) >> 8;
		auto soft = [&](uint32_t v) { return ((v + 3 * grey) / 4 * 9 + 226 * 7) / 16; };
		this->land.pixels[i] = !pale || !(c >> 24) ? c : 0xff000000u | soft(r) << 16 | soft(g) << 8 | soft(b);
	}
	this->land.number = ++this->number;
}

uint32_t MapWindow::ColourOf(const World &world, uint8_t company) const
{
	if (!world.Money()) return 0x8a8a8a;
	auto c = world.Money()->companies.find(company);
	return c == world.Money()->companies.end() || !this->paint ? 0x8a8a8a : this->paint(c->second) & 0xffffff;
}

void MapWindow::Update(const World &world, double seconds, const Parallel &parallel)
{
	if (!world.Map()) return;
	if (!this->bounded) this->Whole(world);
	if (this->go) {
		/* A town that the player wants to see, with the land around it. */
		this->go = false;
		if (auto t = world.Cities()->list.find(this->town); t != world.Cities()->list.end()) { this->metres = 5000.0 / this->width; this->GoTo(t->second.Centre()); }
	}
	this->rest += seconds; this->age += seconds; this->since += seconds;
	if (this->age > GoodFor(this->view)) this->over_old = true;
	if (this->pale != (!this->water && this->view != MapView::Network)) this->Colour();

	/* Pictures come in strips, so that no frame has to wait long. A clock only decides how many: nothing of this reaches the rules. */
	const auto begin = std::chrono::steady_clock::now();
	auto time = [&] { return std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count() < 0.004; };
	auto strip = [](const MapPicture &p, int from, int to, Vec2 &low, Vec2 &high) {
		const double metre = (p.high.y - p.low.y) / p.height;
		low = {p.low.x, p.high.y - to * metre}; high = {p.high.x, p.high.y - from * metre};
	};
	/* While the map moves, new ones begin only some times in a second. The old ones move along in the meantime. */
	const bool may = this->rest > 0.1 || this->since > 0.15;

	if (this->over_next.pixels.empty() && this->over_old && may) { this->Begin(this->over_next, this->over_row); this->over_old = false; this->age = 0; }
	if (!this->over_next.pixels.empty()) {
		MapPicture &p = this->over_next;
		std::map<uint8_t, uint32_t> colours;
		if (this->view == MapView::Owners && world.Money()) for (auto &[id, c] : world.Money()->companies) colours[id] = this->ColourOf(world, id);
		/* Only this view costs something for each pixel. The others look at everything once, however small the picture is. */
		const int rows = !this->water && this->view == MapView::Towns ? 64 : p.height;
		do {
			const int to = std::min(p.height, this->over_row + rows);
			Vec2 low, high;
			strip(p, this->over_row, to, low, high);
			std::vector<uint32_t> part = this->water ? DrawWater(world, this->ship, low, high, p.width, to - this->over_row, this->from.x < 1e8 ? &this->from : nullptr) : DrawMap(world, this->view, low, high, p.width, to - this->over_row, this->company, colours, this->hide);
			if (this->clear) for (size_t i = 0; i < part.size(); i++) if (part[i]) part[i] = ClearAt(part[i], int(i % size_t(p.width)), this->over_row + int(i / size_t(p.width)));
			std::copy(part.begin(), part.end(), p.pixels.begin() + ptrdiff_t(this->over_row) * p.width);
			this->over_row = to;
		} while (this->over_row < p.height && time());
		if (this->over_row == p.height) this->Finish(p, this->over);
	}

	if (this->land_next.pixels.empty() && this->land_old && may) { this->Begin(this->land_next, this->land_row); this->land_old = false; }
	if (!this->land_next.pixels.empty()) {
		MapPicture &p = this->land_next;
		while (this->land_row < p.height && time()) {
			const int to = std::min(p.height, this->land_row + 16);
			Vec2 low, high;
			strip(p, this->land_row, to, low, high);
			const std::vector<uint8_t> rgb = world.Map()->Picture(low, high, p.width, to - this->land_row, parallel, false);
			const double metre = (high.x - low.x) / p.width;
			for (int j = this->land_row; j < to; j++) for (int i = 0; i < p.width; i++) {
				const size_t at = (size_t(j - this->land_row) * size_t(p.width) + size_t(i)) * 3;
				/* Beside the region there is nothing. */
				if (std::abs(p.low.x + (i + 0.5) * metre) > this->half.x || std::abs(p.high.y - (j + 0.5) * metre) > this->half.y) continue;
				p.pixels[size_t(j) * size_t(p.width) + size_t(i)] = 0xff000000u | uint32_t(rgb[at]) << 16 | uint32_t(rgb[at + 1]) << 8 | rgb[at + 2];
			}
			this->land_row = to;
		}
		if (this->land_row == p.height) { this->bright = p.pixels; this->Finish(p, this->land); this->Colour(); }
	}
}

/* ---------------------------------------------------------------- What lies on it */

std::vector<MapMark> MapWindow::Marks(const World &world) const
{
	std::vector<MapMark> out;
	std::map<uint8_t, uint32_t> colours;
	for (const Dot &d : DotsOn(world, this->PlaceOf(0, this->height), this->PlaceOf(this->width, 0))) {
		if (d.kind >= Dot::Kind::COUNT || (this->hidden >> int(d.kind) & 1) || (this->only_mine && d.company != this->company) || (d.company < 32 && this->hide.companies >> d.company & 1)) continue;
		auto [c, fresh] = colours.insert({d.company, 0});
		if (fresh) c->second = this->ColourOf(world, d.company);
		MapMark m;
		this->PixelOf(d.p.XY(), m.x, m.y);
		m.kind = d.kind; m.mood = d.mood; m.company = d.company; m.id = d.id; m.colour = c->second;
		out.push_back(m);
	}
	return out;
}

std::vector<MapName> MapWindow::Names(const World &world, double letter) const
{
	std::vector<MapName> out;
	if (!this->names || !world.Money()) return out;
	struct Wish { int64_t weight; MapName name; };
	std::vector<Wish> wishes;
	auto add = [&](int64_t weight, MapName::Kind kind, Vec2 p, const std::string &text, uint32_t id, double down) {
		MapName n;
		this->PixelOf(p, n.x, n.y);
		if (n.x < 0 || n.y < 0 || n.x > this->width || n.y > this->height || text.empty()) return;
		n.y += down;
		n.kind = kind; n.text = text; n.id = id;
		wishes.push_back({weight, std::move(n)});
	};
	/* Towns first, the largest before the others. From near also stations and industries. */
	for (auto &[id, t] : world.Cities()->list) add((int64_t(1) << 40) + t.people, t.people >= 4000 ? MapName::Kind::City : MapName::Kind::Town, t.Centre(), t.name, id, 0);
	if (this->metres < 12) for (auto &[id, s] : world.Stops()->all) if (!s.part_of && (!this->only_mine || s.company == this->company)) add((int64_t(1) << 30) + (s.company == this->company ? 1000000 : 0) - int64_t(id), MapName::Kind::Station, {s.x / 1000.0, s.y / 1000.0}, s.name, id, letter * 1.8);
	if (this->metres < 16) for (auto &[id, i] : world.Money()->industries) if (!i.gone && i.site && !this->Quiet(i.kind)) add(-int64_t(id), MapName::Kind::Industry, i.site->Middle(), i.name, id, letter * 1.8);
	std::sort(wishes.begin(), wishes.end(), [](const Wish &a, const Wish &b) { return a.weight != b.weight ? a.weight > b.weight : a.name.id < b.name.id; });
	const double high = letter * 2.4;
	auto wide = [&](const MapName &n) {
		size_t signs = 0;
		for (char c : n.text) signs += (uint8_t(c) & 0xC0) != 0x80;
		return double(signs) * letter * (n.kind == MapName::Kind::City ? 1.25 : 1) + letter;
	};
	for (Wish &w : wishes) {
		const double half = wide(w.name) / 2;
		w.name.x = half * 2 < this->width ? std::clamp(w.name.x, half, this->width - half) : this->width / 2.0;
		w.name.y = std::clamp(w.name.y, high / 2, this->height - high / 2);
		bool free = true;
		for (const MapName &n : out) free = free && (std::abs(n.x - w.name.x) >= half + wide(n) / 2 || std::abs(n.y - w.name.y) >= high);
		if (free) out.push_back(std::move(w.name));
		if (out.size() >= 80) break;
	}
	return out;
}

std::vector<MapLine> MapWindow::View(const Vec2 (&corners)[4]) const
{
	std::vector<MapLine> out;
	for (int k = 0; k < 4; k++) {
		double ax, ay, bx, by;
		this->PixelOf(corners[k], ax, ay);
		this->PixelOf(corners[(k + 1) % 4], bx, by);
		/* Only the part inside the window. */
		double from = 0, to = 1;
		const double dx = bx - ax, dy = by - ay;
		bool any = std::isfinite(dx) && std::isfinite(dy);
		auto cut = [&](double step, double room) { // step * t <= room
			if (step == 0) { any = any && room >= 0; return; }
			if (step > 0) to = std::min(to, room / step); else from = std::max(from, room / step);
		};
		cut(-dx, ax); cut(dx, this->width - ax); cut(-dy, ay); cut(dy, this->height - ay);
		if (any && from < to) out.push_back({ax + dx * from, ay + dy * from, ax + dx * to, ay + dy * to});
	}
	return out;
}

std::string MapWindow::Ruler(double most, double &pixels, const Taste *taste) const
{
	if (taste && taste->style.units == Style::Units::Imperial) {
		const double foot = 0.3048, mile = 1609.344;
		double long_one = 50 * foot;
		std::string text = "50 ft";
		for (int n : {100, 200, 500, 1000, 2000}) if (n * foot <= most * this->metres) { long_one = n * foot; text = std::to_string(n) + " ft"; }
		for (int n : {1, 2, 5, 10, 20}) if (n * mile <= most * this->metres) { long_one = n * mile; text = std::to_string(n) + " mi"; }
		pixels = this->metres > 0 ? long_one / this->metres : 0;
		return text;
	}
	int best = 10;
	for (int ten = 10; ten <= 10000; ten *= 10) for (int k : {1, 2, 5}) if (ten * k <= most * this->metres) best = ten * k;
	pixels = this->metres > 0 ? best / this->metres : 0;
	return best >= 1000 ? std::to_string(best / 1000) + " km" : std::to_string(best) + " m";
}

/* ---------------------------------------------------------------- Under the mouse */

/** Looks the colour up in the legend, on the point itself or at most two beside it, because roads are narrow. */
std::string MapWindow::MeaningAt(const World &world, Vec2 place) const
{
	const MapPicture &p = this->over;
	if (p.pixels.empty() || p.high.x <= p.low.x) return "";
	const double metre = (p.high.x - p.low.x) / p.width;
	const int x = int(std::floor((place.x - p.low.x) / metre)), y = int(std::floor((p.high.y - place.y) / metre));
	for (int far = 0; far < 3; far++) for (int j = -far; j <= far; j++) for (int i = -far; i <= far; i++) {
		const int a = x + i, b = y + j;
		if (std::max(std::abs(i), std::abs(j)) != far || a < 0 || b < 0 || a >= p.width || b >= p.height) continue;
		const uint32_t c = p.pixels[size_t(b) * size_t(p.width) + size_t(a)];
		if (!(c >> 24)) continue;
		const auto is = [&](uint32_t rgb) { return (((this->clear ? ClearAt(rgb, a, b) : rgb) ^ c) & 0xffffff) == 0; };
		for (const MapKey &k : this->water ? KeysOfWater() : KeysOf(this->view)) if (is(k.rgb)) return k.name;
		if (!this->water && this->view == MapView::Owners && world.Money()) for (auto &[id, company] : world.Money()->companies) if (is(this->ColourOf(world, id))) return company.name;
	}
	return "";
}

MapHit MapWindow::At(const World &world, double x, double y) const
{
	MapHit hit;
	hit.place = this->PlaceOf(x, y);
	if (x < 0 || y < 0 || x > this->width || y > this->height || std::abs(hit.place.x) > this->half.x || std::abs(hit.place.y) > this->half.y || !world.Money()) return hit;
	hit.what = MapHit::What::Land;
	double best = 9;                       // Pixels.
	auto near = [&](Vec2 p, double radius) {
		double px, py;
		this->PixelOf(p, px, py);
		const double d = std::max(0.0, std::sqrt((px - x) * (px - x) + (py - y) * (py - y)) - radius);
		if (d >= best) return false;
		best = d;
		return true;
	};
	static constexpr const char *KINDS[] = {"Train", "Bus", "Truck", "Tram", "Ship", "Aircraft"};
	static constexpr const char *MOODS[] = {"Is on its way", "Stands still", "Has trouble"};
	for (const MapMark &m : this->Marks(world)) {
		const Vec2 p = this->PlaceOf(m.x, m.y);
		if (!near(p, 0)) continue;
		hit.what = MapHit::What::Vehicle; hit.id = m.id; hit.kind = m.kind; hit.place = p;
		hit.name = KINDS[int(m.kind)]; hit.more = MOODS[int(m.mood)];
		if (auto c = world.Money()->companies.find(m.company); c != world.Money()->companies.end()) hit.name += " of " + c->second.name;
	}
	if (hit.what == MapHit::What::Vehicle) return hit;
	for (auto &[id, s] : world.Stops()->all) if (!s.part_of && near({s.x / 1000.0, s.y / 1000.0}, 3)) {
		hit.what = MapHit::What::Station; hit.id = id; hit.place = {s.x / 1000.0, s.y / 1000.0}; hit.name = s.name;
		auto c = world.Money()->companies.find(s.company);
		hit.more = c == world.Money()->companies.end() ? "For everybody" : c->second.name;
	}
	for (auto &[id, i] : world.Money()->industries) if (!i.gone && i.site && !this->Quiet(i.kind) && near(i.site->Middle(), std::max(3.0, SpecOf(i.kind).half_width / this->metres))) {
		hit.what = MapHit::What::Industry; hit.id = id; hit.place = i.site->Middle(); hit.name = i.name; hit.more.clear();
		if (SpecOf(i.kind).type == WorksClass::Producer) hit.more = std::to_string(i.Carried(12) / 10) + "% taken away in the last year";
	}
	if (hit.what != MapHit::What::Land) return hit;
	hit.means = this->MeaningAt(world, hit.place);
	if (const TownData *t = world.Cities()->At(hit.place)) {
		/* Its name belongs to the tip, but only its middle can be clicked. */
		hit.name = t->name;
		hit.more = std::to_string(t->people) + " people";
		if (near(t->Centre(), 4)) { hit.what = MapHit::What::Town; hit.id = t->id; hit.place = t->Centre(); }
	}
	return hit;
}

/* ---------------------------------------------------------------- The buttons and the legend */

/** A click on this row of the legend hides it, or shows it again. */
static void Turn(Row &r, const Ask &ask, size_t at, int n)
{
	const bool off = Hidden(ask, at, n);
	r.picked = !off;
	if (off) for (Cell &c : r.cells) c.tone = Tone::Dim;
	r.cells[0].tip = off ? "Hidden. Click to show it" : "Click to hide it";
	r.act = Go(Flip(ask, at, n));
}
static Sheet MakeMap(const World &w, const Ask &given)
{
	Ask ask = given;
	const MapView view = MapView(std::clamp(ask.tab, 0, int32_t(MapView::COUNT) - 1));
	Sheet s;
	s.title = "Map"; s.icon = "Map"; s.company = ask.company;
	Part tabs;
	tabs.kind = Part::Kind::Buttons;
	for (const MapTab &t : MapTabs()) {
		Ask then = ask;
		then.tab = int32_t(t.view);
		Button b = Press(1 + int32_t(t.view), t.icon, t.name, t.tells, Go(then));
		b.shape = Shape::Tab; b.pressed = t.view == view;
		tabs.buttons.push_back(b);
	}
	s.parts.push_back(tabs);

	Part legend;
	for (const MapTab &t : MapTabs()) if (t.view == view) legend.rows.push_back(Sentence(std::string(t.tells) + ".", Tone::Dim));
	auto key = [&](uint32_t rgb, const std::string &name) { Row r = Sentence(name); r.key = legend.rows.size(); r.cells[0].rgb = int32_t(rgb & 0xffffff); legend.rows.push_back(r); };
	for (const MapKey &k : KeysOf(view)) key(k.rgb, k.name);
	if (view == MapView::Owners) {
		std::vector<const Company *> all;
		for (auto &[id, c] : w.Money()->companies) all.push_back(&c);
		std::stable_sort(all.begin(), all.end(), [&](const Company *a, const Company *b) { return (a->id == ask.company) > (b->id == ask.company); });
		for (const Company *c : all) { Row r = Sentence(c->name); r.key = 1000u + c->id; r.cells[0].company = c->id; r.cells[0].colour = c->colours[0]; if (c->id == ask.company) r.cells[0].tone = Tone::Title; if (c->id < BITS) Turn(r, ask, COMPANIES_AT, c->id); legend.rows.push_back(r); }
		key(0x8a8a8a, "Towns and nobody");
	}
	s.parts.push_back(legend);

	/* What can be switched on and off. */
	if (view == MapView::Industries || view == MapView::Flows || view == MapView::Shops) {
		const bool works = view == MapView::Industries, shops = view == MapView::Shops;
		const size_t at = works ? WORKS_AT : CARGO_AT;
		std::map<int, int> there;          // How many industries, or how much travels in a month.
		if (works) { for (auto &[id, i] : w.Money()->industries) if (!i.gone && i.site) there[int(i.kind)]++; }
		else if (shops) { for (Cargo c : w.Money()->ShopCargo()) { int &sum = there[int(c)]; for (auto &[id, t] : w.Cities()->list) if (auto s = t.shops.find(c); s != t.shops.end()) sum += s->second * 2; } }
		else for (auto &[way, flow] : w.Stops()->flows) if (flow.month > 0) there[int(way.kind)] += flow.month;
		Part list;
		list.kind = Part::Kind::Table; list.title = works ? "Industries" : "Cargo"; list.empty = works ? "There are no industries." : shops ? "Nobody here makes anything for shops." : "Nothing travels yet.";
		list.columns = {Title(ask, 0, works ? "Kind" : "Cargo", "Building materials", false, true), Title(ask, 0, works ? "Number" : shops ? "In a year" : "In a month", "10,000", true)};
		Ask none = ask, every = ask;
		bool any = false, whole = true;
		for (auto &[k, much] : there) {
			if (k >= 2 * BITS) continue;
			const bool off = Hidden(ask, at, k);
			any |= off; whole &= off;
			if (off) every = Flip(every, at, k); else none = Flip(none, at, k);
			Row r;
			r.key = uint64_t(k) + 1;
			Cell name = Say(works ? SpecOf(Works(k)).name : SpecOf(Cargo(k)).name);
			if (!name.text.empty() && name.text[0] >= 'a' && name.text[0] <= 'z') name.text[0] = char(name.text[0] - 'a' + 'A');
			if (!works) name.icon = IconOf(Cargo(k));
			r.cells = {name, Number(much, Measure::Count)};
			Turn(r, ask, at, k);
			list.rows.push_back(std::move(r));
		}
		list.total = int32_t(list.rows.size());
		list.buttons = {Grey(Press(40, "Look", "All", "Show all of them", Go(every)), any ? "" : "All are shown."), Grey(Press(41, "Filter", "None", "Hide all of them, to choose a few", Go(none)), whole ? "All are hidden." : "")};
		s.parts.push_back(std::move(list));
	}

	Part show;
	show.kind = Part::Kind::Buttons;
	show.title = "Vehicles";
	static constexpr const char *ICONS[] = {"Train", "Bus", "Truck", "Tram", "Ship", "Aircraft"}, *NAMES[] = {"trains", "buses", "trucks", "trams", "ships", "aircraft"};
	const int32_t hidden = ask.Filter(0);
	for (int k = 0; k < int(Dot::Kind::COUNT); k++) {
		Button b = Press(20 + k, ICONS[k], "", (hidden >> k & 1 ? std::string("Show ") : std::string("Hide ")) + NAMES[k], Go(ask.With(0, hidden ^ 1 << k)));
		b.pressed = !(hidden >> k & 1);
		show.buttons.push_back(b);
	}
	Button mine = Press(30, "Owners", "Only mine", "Only your own vehicles and stations", Go(ask.With(1, !ask.Filter(1)))), names = Press(31, "Sign", "Names", "Names of towns, stations and industries", Go(ask.With(2, !ask.Filter(2))));
	mine.pressed = ask.Filter(1) != 0; names.pressed = ask.Filter(2) == 0;
	show.buttons.push_back(mine); show.buttons.push_back(names);
	s.parts.push_back(show);
	return s;
}

Ask AboutHit(const Ask &ask, const MapHit &hit)
{
	Ask a;
	a.company = ask.company; a.player = ask.player; a.count = ask.count; a.eye = ask.eye; a.host = ask.host; a.taste = ask.taste; a.about = hit.id;
	switch (hit.what) {
		case MapHit::What::Vehicle:
			a.window = Window::Vehicle;
			a.kind = uint8_t(hit.kind == Dot::Kind::Train ? Kind::Train : hit.kind == Dot::Kind::Ship ? Kind::Ship : hit.kind == Dot::Kind::Aircraft ? Kind::Plane : Kind::Road);
			break;
		case MapHit::What::Station: a.window = Window::Station; break;
		case MapHit::What::Industry: a.window = Window::Industry; break;
		case MapHit::What::Town: a.window = Window::Town; break;
		default: a.about = 0;
	}
	return a;
}

const std::vector<Maker> &MapWindows()
{
	static const std::vector<Maker> list{{Window::Map, "Map", MakeMap}};
	return list;
}

} // namespace rvui

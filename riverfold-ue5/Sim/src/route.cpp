// Riverfold: a way over the land. First a chain of points on a coarse grid, by A*, then as few straight parts as
// possible, and a wide bend in each corner.
#include "rv/route.h"
#include "rv/streets.h"
#include <algorithm>
#include <array>
#include <map>
#include <optional>
#include <queue>
#include <set>

namespace rv {

namespace {

class Finder {
public:
	Finder(const Terrain &land, const Network &net, const Surroundings &around, const RouteWish &wish) : land(land), net(net), around(around), wish(wish), asked(wish), rules(RulesOf(wish.kind, wish.road)) { if (wish.grade > 0) this->rules.grade = std::min(this->rules.grade, wish.grade); }

	/** Again with another manner costs little: it looks at the land once. */
	Route Find(int manner, bool over)
	{
		this->wish = this->asked;
		this->wish.manner = manner; this->wish.over = over;
		return this->Find();
	}
	Route Find()
	{
		Route out;
		const bool track = this->wish.kind == Kind::Track;
		const double far = (this->wish.b - this->wish.a).Length();
		if (far < this->rules.shortest * 2) { out.problem = "These places are too close to each other."; return out; }
		/* The ends keep their direction for some metres. */
		const Vec2 across = (this->wish.b - this->wish.a).Unit();
		/* More of them where the way must turn far. */
		auto lead = [&](Vec2 way) {
			const double cosine = std::clamp(way.Dot(across), -0.5, 1.0), turn = std::sqrt((1 - cosine) / (1 + cosine));
			return std::min(track ? std::max(150.0, this->rules.radius * 1.3 * turn + 20) * this->wish.lead : 40.0, far / 5);
		};
		const bool leaves = this->wish.leave.Length() > 0.5, arrives = this->wish.arrive.Length() > 0.5;
		const Vec2 a = leaves ? this->wish.a + this->wish.leave * lead(this->wish.leave) : this->wish.a;
		const Vec2 b = arrives ? this->wish.b - this->wish.arrive * lead(this->wish.arrive) : this->wish.b;
		if (this->all.empty()) this->all = this->Search(a, b);
		std::vector<Vec2> chain = this->all;
		if (chain.empty()) { out.problem = "There is no way between these places."; return out; }
		/* As few corners as possible first. When a bend then finds no room, a line that follows the search more or less closely may have it. */
		const int manner = track ? this->wish.manner : -1;
		constexpr double LOOSE[] = {1.08, 1.3, 1.02, 1.7};
		for (int k = manner < 0 ? 0 : manner * 2; k < (manner < 0 ? 4 : manner * 2 + 2) && k < 4; k++) {
			const double loose = LOOSE[k];
			chain = this->Pull(this->all, loose);
			if (leaves) chain.insert(chain.begin(), this->wish.a);
			if (arrives) chain.push_back(this->wish.b);
			out = this->Round(chain, leaves ? 2 : 1, arrives ? 2 : 1);
			if (!out.drafts.empty() || !track) break;
		}
		/* Between houses and in hills those corners are often too sharp for a train. */
		if (out.drafts.empty() && track && ((leaves && arrives) || this->wish.patient) && (manner < 0 || manner == 2)) {
			/* A free end arrives in the direction that has room: first straight on, then more and more aside. */
			const size_t few = std::min<size_t>(3, this->all.size() - 1);
			if (!leaves) this->wish.leave = (this->all[few] - this->all[0]).Unit();
			const Vec2 on = arrives ? this->wish.arrive : (this->all.back() - this->all[this->all.size() - 1 - few]).Unit();
			for (int turn : {0, 2, -2, 4, -4}) {
				if (turn && arrives) break;
				if (!arrives) this->wish.arrive = on * Cos(turn * PI / 12) + on.Left() * Sin(turn * PI / 12);
				if (Route round = this->Swing(!leaves); !round.drafts.empty()) { out = round; break; }
			}
		}
		if (out.drafts.empty() && manner >= 0 && manner < 2) out.more = true;
		this->Heights(out);
		return out;
	}

private:
	const Terrain &land;
	const Network &net;
	const Surroundings &around;
	RouteWish wish;
	const RouteWish asked;
	Rules rules;
	std::vector<Vec2> all; ///< What the first search found.
	double cell = 50, x0 = 0, y0 = 0;
	int wide = 0, deep = 0;
	/** The number of the place makes the order complete. */
	struct Open { double cost; int number; };
	struct Later { bool operator()(const Open &a, const Open &b) const { return a.cost != b.cost ? a.cost > b.cost : a.number > b.number; } };
	/** What the grid knows of a place. */
	struct Spot { double z = 0; float extra = -1; bool wet = false; }; ///< Extra: metres that it seems longer, for each metre. Below 0: not looked at. From 1000: in the way.
	std::vector<Spot> spots;

	Vec2 At(int x, int y) const { return {this->x0 + x * this->cell, this->y0 + y * this->cell}; }
	/** @param reach Metres from tracks of others, which can only be crossed on a bridge. */
	Spot Look(Vec2 p, double reach = 22) const
	{
		Spot s;
		s.z = this->land.Height(p.x, p.y);
		const double water = this->land.Water(p.x, p.y, s.z);
		s.wet = water != Terrain::NO_WATER;
		if (s.wet) s.z = water;
		s.extra = 0;
		const bool ends = std::min((p - this->wish.a).Length(), (p - this->wish.b).Length()) < 60;
		const double room = this->rules.flat + 4;
		if (!ends && (this->around.InTheWay({p.x, p.y, s.z + 1}, room) || this->around.OnStation({p.x, p.y, s.z}, room) || this->around.ForeignLand(p, room))) { s.extra = 1000; return s; }
		if (s.wet) s.extra += this->wish.kind == Kind::Track ? 10 : 5;
		/* Beside something that is there already is not enough room, and it looks untidy. To cross it is no problem. */
		const bool track = this->wish.kind == Kind::Track;
		const double most = track ? reach : 22;
		bool others = false, beside = false;
		for (uint32_t id : this->net.Near(p.x - most, p.y - most, p.x + most, p.y + most)) {
			const Edge &e = *this->net.GetEdge(id);
			beside = beside || CloserThan(e, p, 22);
			others = others || (track && e.kind == Kind::Track && e.owner != this->around.company && !this->around.hosts.contains(e.owner) && CloserThan(e, p, reach));
			if (beside && (others || !track)) break;
		}
		if (others) s.extra = 6; // A long climb to a bridge.
		if (beside) s.extra += 2.5f;
		return s;
	}
	const Spot &Get(int x, int y)
	{
		Spot &s = this->spots[size_t(y * this->wide + x)];
		if (s.extra >= 0) return s;
		/* The places beside it are asked next, so it looks at all of them at once. */
		constexpr int SIDE = 12;
		const int left = x / SIDE * SIDE, low = y / SIDE * SIDE;
		const auto look = [&](int part) {
			for (int k = part * 6; k < part * 6 + 6; k++) {
				const int i = left + k % SIDE, j = low + k / SIDE;
				if (i >= this->wide || j >= this->deep) continue;
				if (Spot &one = this->spots[size_t(j * this->wide + i)]; one.extra < 0) one = this->Look(this->At(i, j), std::max(22.0, this->cell * 1.15)); // Its longest step must not jump over a track.
			}
		};
		if (this->around.workers) (*this->around.workers)(SIDE * SIDE / 6, look); else look(((y - low) * SIDE + x - left) / 6);
		return s;
	}
	/** What a slope adds, for each metre. */
	double Climb(double grade) const
	{
		const double part = std::abs(grade) / this->rules.grade;
		/* For a track that is a deep cutting, a tunnel or a bridge, and those cost ten times as much. */
		if (this->wish.kind == Kind::Track) return part <= 1 ? part * 0.8 : std::min(0.8 + (part - 1) * 6, 24.0);
		return part <= 1 ? part * 0.8 : std::min(0.8 + (part - 1) * 3, 9.0);
	}

	std::vector<Vec2> Search(Vec2 a, Vec2 b)
	{
		const double far = (b - a).Length();
		this->cell = std::clamp(far / 55, 25.0, 100.0);
		const double margin = std::max(300.0, far * 0.35);
		const Vec2 most = this->land.Reach() - Vec2{80, 80};
		this->x0 = std::max(-most.x, std::min(a.x, b.x) - margin);
		this->y0 = std::max(-most.y, std::min(a.y, b.y) - margin);
		this->wide = int((std::min(most.x, std::max(a.x, b.x) + margin) - this->x0) / this->cell) + 1;
		this->deep = int((std::min(most.y, std::max(a.y, b.y) + margin) - this->y0) / this->cell) + 1;
		if (this->wide < 3 || this->deep < 3) return {};
		this->spots.assign(size_t(this->wide) * size_t(this->deep), {});
		auto near = [&](Vec2 p, int &x, int &y) { x = std::clamp(int((p.x - this->x0) / this->cell + 0.5), 0, this->wide - 1); y = std::clamp(int((p.y - this->y0) / this->cell + 0.5), 0, this->deep - 1); return y * this->wide + x; };
		int ax, ay, bx, by;
		const int start = near(a, ax, ay), goal = near(b, bx, by);
		if (start == goal) return {a, b};

		/* A little eager for the goal: the way can be a bit longer, but it looks at far fewer places. */
		constexpr double EAGER = 1.3;
		static constexpr int STEPS[16][2] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}, {1, 1}, {-1, 1}, {-1, -1}, {1, -1}, {2, 1}, {1, 2}, {-1, 2}, {-2, 1}, {-2, -1}, {-1, -2}, {1, -2}, {2, -1}};
		std::vector<double> cost(this->spots.size(), 1e18);
		std::vector<int> before(this->spots.size(), -1);
		std::vector<uint8_t> done(this->spots.size(), 0);
		std::priority_queue<Open, std::vector<Open>, Later> open;
		cost[size_t(start)] = 0;
		open.push({0, start});
		while (!open.empty()) {
			const int here = open.top().number;
			open.pop();
			if (done[size_t(here)]) continue;
			done[size_t(here)] = 1;
			if (here == goal) break;
			const int x = here % this->wide, y = here / this->wide;
			const Spot from = this->Get(x, y);
			for (auto &step : STEPS) {
				const int nx = x + step[0], ny = y + step[1];
				if (nx < 0 || ny < 0 || nx >= this->wide || ny >= this->deep) continue;
				const int next = ny * this->wide + nx;
				if (done[size_t(next)]) continue;
				const Spot to = this->Get(nx, ny);
				if (to.extra >= 1000 && next != goal) continue;
				const double length = this->cell * std::sqrt(double(step[0] * step[0] + step[1] * step[1]));
				const double price = length * (1 + this->Climb((to.z - from.z) / length) + 0.5 * (double(from.extra >= 1000 ? 0 : from.extra) + double(to.extra >= 1000 ? 0 : to.extra)));
				if (cost[size_t(here)] + price >= cost[size_t(next)]) continue;
				cost[size_t(next)] = cost[size_t(here)] + price;
				before[size_t(next)] = here;
				open.push({cost[size_t(next)] + (this->At(nx, ny) - this->At(bx, by)).Length() * EAGER, next});
			}
		}
		if (before[size_t(goal)] < 0) return {};
		std::vector<Vec2> out;
		for (int k = goal; k >= 0; k = before[size_t(k)]) out.push_back(this->At(k % this->wide, k / this->wide));
		std::reverse(out.begin(), out.end());
		out.front() = a; out.back() = b;
		return out;
	}

	/**
	 * A search that only knows straight pieces and bends that a train can take, so its way always has room for them. It begins and ends in the wished directions.
	 * It uses the places that the first search has looked at.
	 * @param any It may begin in any direction.
	 */
	Route Swing(bool any)
	{
		constexpr int WAYS = 24;             // Directions, 15 degrees apart.
		constexpr double EAGER = 1.3, TURN = 2 * PI / WAYS;
		constexpr int ROUNDS = 3;
		const size_t MOST = this->wish.patient ? 100000 : 8000;
		Route out;
		out.problem = "There is no room for the bends.";
		if (this->spots.empty()) return out;
		const double straight = std::max(80.0, this->cell * 1.1), radius = std::max(this->rules.radius * 1.15, straight / TURN);
		const double first = Atan2(this->wish.leave.y, this->wish.leave.x), sine = Sin(TURN), cosine = Cos(TURN);
		Vec2 ways[WAYS];
		for (int k = 0; k < WAYS; k++) ways[k] = {Cos(first + k * TURN), Sin(first + k * TURN)};
		const Vec2 b = this->wish.b, arrive = this->wish.arrive.Unit();
		struct Node { Vec2 p; double cost; int before, state; uint8_t way; int8_t turn; };
		auto cell_of = [&](Vec2 p) { const int x = int(std::floor((p.x - this->x0) / this->cell + 0.5)), y = int(std::floor((p.y - this->y0) / this->cell + 0.5)); return x < 0 || y < 0 || x >= this->wide || y >= this->deep ? -1 : y * this->wide + x; };
		/* The price of a piece, looked at in places a cell apart. Below 0: something is in the way. */
		auto price_of = [&](auto &&at, double length) {
			const int parts = std::max(2, int(std::ceil(length / this->cell)));
			double sum = 0, z = 0, extra = 0;
			for (int i = 0; i <= parts; i++) {
				const Vec2 p = at(double(i) / parts);
				const int cell = cell_of(p);
				if (cell < 0) return -1.0;
				const Spot now = this->Get(cell % this->wide, cell / this->wide);
				const bool ends = std::min((p - this->wish.a).Length(), (p - b).Length()) < 60 + this->cell / 2;
				if (now.extra >= 1000 && !ends) return -1.0;
				const double more = now.extra >= 1000 ? 0 : now.extra, step = length / parts;
				if (i) sum += step * (1 + this->Climb((now.z - z) / std::max(step, this->cell)) + 0.5 * (extra + more));
				z = now.z; extra = more;
			}
			return sum;
		};
		for (int round = 0; round < ROUNDS; round++) {
			std::vector<Node> nodes{{this->wish.a, 0, -1, 0, 0, 0}};
			std::vector<double> best(this->spots.size() * WAYS, 1e18);
			std::priority_queue<Open, std::vector<Open>, Later> open;
			const int start = cell_of(this->wish.a);
			if (start < 0) return out;
			nodes[0].state = start * WAYS;
			best[size_t(nodes[0].state)] = 0;
			open.push({0, 0});
			for (int k = 1; any && k < WAYS; k++) { nodes.push_back({this->wish.a, 0, -1, start * WAYS + k, uint8_t(k), 0}); best[size_t(start * WAYS + k)] = 0; open.push({0, k}); }
			/* The last part goes straight on, takes one bend, and arrives in the wished direction. */
			int from = -1;
			Vec2 corner;
			double least = 1e18;
			auto finish = [&](int n) {
				const Vec2 p = nodes[size_t(n)].p, way = ways[nodes[size_t(n)].way], to = b - p;
				const double across = way.Cross(arrive), along = way.Dot(arrive);
				if (along < -0.5) return;
				double on = 0, off = 0;
				if (std::abs(across) < 0.02) {
					if (std::abs(way.Cross(to)) > 1.5 || way.Dot(to) < 60) return; // Nearly the same line.
					on = way.Dot(to) / 2; off = on;
				} else {
					on = to.Cross(arrive) / across; off = way.Cross(to) / across;
					const double need = radius * std::sqrt((1 - along) / (1 + along));
					if (on < need + 1 || off < std::max(need, 30.0) + 1 || on > 1500 || off > 1500) return;
				}
				const Vec2 c = p + way * on;
				const double one = price_of([&](double t) { return p + (c - p) * t; }, on);
				if (one < 0 || nodes[size_t(n)].cost + one >= least) return;
				const double two = price_of([&](double t) { return c + (b - c) * t; }, off);
				if (two < 0 || nodes[size_t(n)].cost + one + two >= least) return;
				least = nodes[size_t(n)].cost + one + two; from = n; corner = c;
			};
			while (!open.empty() && nodes.size() < MOST) {
				const auto [guess, n] = open.top();
				open.pop();
				if (guess >= least) break;
				const Node here = nodes[size_t(n)];
				if (here.cost > best[size_t(here.state)]) continue;
				if ((b - here.p).Length() < 1600) finish(n);
				for (int turn : {0, 1, -1}) {
					const Vec2 way = ways[here.way], side = way.Left() * turn;
					const double length = turn ? radius * TURN : straight;
					const Vec2 to = turn ? here.p + way * (radius * sine) + side * (radius * (1 - cosine)) : here.p + way * straight;
					const int cell = cell_of(to);
					if (cell < 0) continue;
					const int next = (here.way + turn + WAYS) % WAYS, state = cell * WAYS + next;
					if (here.cost + length >= best[size_t(state)]) continue;
					const double price = price_of([&](double t) { return here.p + (to - here.p) * t; }, length);
					if (price < 0) continue;
					const double cost = here.cost + price + (turn ? 25 : 0); // A little for each bend: straight lines look calmer.
					if (cost >= best[size_t(state)]) continue;
					best[size_t(state)] = cost;
					nodes.push_back({to, cost, n, state, uint8_t(next), int8_t(turn)});
					open.push({cost + (to - b).Length() * EAGER, int(nodes.size()) - 1});
				}
			}
			if (from < 0) return out;
			/* Equal pieces after each other become one. */
			std::vector<int> row;
			for (int n = from; n >= 0; n = nodes[size_t(n)].before) row.push_back(n);
			std::reverse(row.begin(), row.end());
			Route found;
			auto line = [&](Vec2 p, Vec2 q, Vec2 way) {
				const double length = (q - p).Length();
				const int parts = std::max(1, int(std::ceil(length / 700)));
				for (int k = 0; k < parts; k++) found.drafts.push_back(this->Part(p + (q - p) * (double(k) / parts), p + (q - p) * (double(k + 1) / parts), way));
				found.length += length;
			};
			Vec2 at = this->wish.a;
			for (size_t i = 1; i < row.size();) {
				const Node &one = nodes[size_t(row[i])];
				const Vec2 way = ways[nodes[size_t(row[i - 1])].way];
				size_t last = i;
				while (last + 1 < row.size() && nodes[size_t(row[last + 1])].turn == one.turn && (!one.turn || last + 1 - i < 4)) last++;
				/* The last straight piece joins the end. */
				if (last + 1 == row.size() && !one.turn) break;
				const Vec2 to = nodes[size_t(row[last])].p;
				if (one.turn) { found.drafts.push_back(this->Part(at, to, way)); found.length += radius * TURN * double(last + 1 - i); } else line(at, to, way);
				at = to;
				i = last + 1;
			}
			const Vec2 way = ways[nodes[size_t(from)].way];
			const double along = std::clamp(way.Dot(arrive), -1.0, 1.0), cross = std::abs(way.Cross(arrive));
			if (cross < 0.02) line(at, b, (b - at).Unit());
			else {
				const double tangent = std::sqrt((1 - along) / (1 + along)), room = std::min((corner - at).Length(), (b - corner).Length());
				/* As wide as there is room, but no very short rest on either side. */
				double cut = std::min(std::max(std::max(radius, 420.0) * tangent, 55.0), room);
				if ((corner - at).Length() - cut < 60) cut = std::max(radius * tangent, (corner - at).Length() - 60);
				if ((b - corner).Length() - cut < 60) cut = std::max(radius * tangent, (b - corner).Length() - 60);
				cut = std::min(cut, room);
				/* What is left on a side is no piece when it is shorter than a piece can be. Then the bend begins or ends there. */
				for (double side : {(corner - at).Length(), (b - corner).Length()}) if (side - cut > 1 && side - cut < this->rules.shortest + 2) cut = side <= room ? side : std::max(radius * tangent, side - this->rules.shortest - 2);
				const Vec2 p = corner - way * cut, q = corner + arrive * cut;
				if ((p - at).Length() > 5) line(at, p, way); 
				found.drafts.push_back(this->Part((p - at).Length() > 5 ? p : at, q, way));
				found.length += 2 * cut;
				if ((b - q).Length() > 5) line(q, b, arrive); else { found.drafts.back().bx = int32_t(std::llround(b.x * 1000)); found.drafts.back().by = int32_t(std::llround(b.y * 1000)); }
			}
			/* A house can stand between the places that it looked at. Then that place is closed, and it looks again. */
			Vec2 hit;
			if (!this->Meets(found, &hit)) return found;
			const int cell = cell_of(hit);
			if (cell < 0) return out;
			this->spots[size_t(cell)].extra = 1000;
		}
		return out;
	}

	/** A wide bend in each corner. Where one has no room, a corner less often helps. The ends keep theirs. */
	Route Round(std::vector<Vec2> chain, size_t first, size_t last) const
	{
		Route out;
		for (int tries = 0; tries < 12; tries++) {
			out = {};
			const size_t tight = this->Lines(chain, out, 1);
			if (!tight) {
				/* A wide bend can meet a house that the corner went round. */
				if (this->Meets(out)) { Route close; if (!this->Lines(chain, close, 0.6) && !this->Meets(close)) out = close; else { out = {}; out.problem = "There is no room for the bends."; } }
				break;
			}
			double least = 1e17;
			size_t away = 0;
			for (size_t i = std::max(first, tight - 1); i <= tight + 1 && i + last < chain.size(); i++) if (const double price = this->Price(chain[i - 1], chain[i + 1], least); price < least) { least = price; away = i; }
			if (!away) break;
			chain.erase(chain.begin() + long(away));
		}
		return out;
	}

	/** The same price as in the search, for a straight line. @param most More than this it needs not know: then the answer is any price above it. */
	double Price(Vec2 a, Vec2 b, double most = 1e18) const
	{
		/* Each way to pull the line straight asks for many of the same ones. */
		const auto [known, first] = this->prices.try_emplace({a.x, a.y, b.x, b.y}, Known{});
		if (first || (!known->second.whole && known->second.price <= most)) known->second = this->PriceOf(a, b, most);
		return known->second.price;
	}
	struct Ask { Vec2 a, b; double most = 1e18; };
	/** Looks at many lines at once, so that Price() knows them. Looking takes nearly all of the time, and a whole line is enough work to wake somebody else for. */
	void Ahead(std::vector<Ask> all) const
	{
		if (!this->around.workers) return;
		std::erase_if(all, [&](const Ask &q) { auto known = this->prices.find({q.a.x, q.a.y, q.b.x, q.b.y}); return known != this->prices.end() && (known->second.whole || known->second.price > q.most); });
		std::vector<Known> found(all.size());
		(*this->around.workers)(int(all.size()), [&](int i) { found[size_t(i)] = this->PriceOf(all[size_t(i)].a, all[size_t(i)].b, all[size_t(i)].most); });
		for (size_t i = 0; i < all.size(); i++) this->prices[{all[i].a.x, all[i].a.y, all[i].b.x, all[i].b.y}] = found[i];
	}
	struct Known { double price = 0; bool whole = false; }; ///< Not whole: at least so much.
	mutable std::map<std::array<double, 4>, Known> prices;
	Known PriceOf(Vec2 a, Vec2 b, double most) const
	{
		const double length = (b - a).Length();
		const int parts = std::max(1, int(std::ceil(length / std::min(this->cell, 40.0))));
		double sum = 0;
		const double step = length / parts, least = step * (1 - 1e-9); // A metre never costs less than one.
		auto look = [&](double at) { return this->Look(a + (b - a) * (at / parts)); };
		Spot last = look(0);
		for (int i = 1; i <= parts; i++) {
			const Spot now = look(i);
			if (now.extra >= 1000 && i < parts) return {1e18, true};
			sum += step * (1 + this->Climb((now.z - last.z) / step) + 0.5 * (double(last.extra >= 1000 ? 0 : last.extra) + double(now.extra >= 1000 ? 0 : now.extra)));
			/* It stops where even a level rest would be too dear. Not whole: the places between these are not looked at yet. */
			if (const double all = sum + least * (parts - i); all > most) return {all, false};
			last = now;
		}
		/* A house can stand between two of these places. */
		if (this->wish.kind == Kind::Track) for (int i = 0; i < parts; i++) if (look(i + 0.5).extra >= 1000) return {1e18, true};
		return {sum, true};
	}

	/** Fewer corners: a straight line where it is hardly worse. @param loose By so much it may be. */
	std::vector<Vec2> Pull(const std::vector<Vec2> &chain, double loose) const
	{
		std::vector<double> sum{0};
		std::vector<Ask> asks;
		for (size_t i = 1; i < chain.size(); i++) asks.push_back({chain[i - 1], chain[i]});
		this->Ahead(asks);
		for (size_t i = 1; i < chain.size(); i++) {
			const double one = this->Price(chain[i - 1], chain[i]);
			sum.push_back(sum.back() + (one < 1e17 ? one : (chain[i] - chain[i - 1]).Length() * 5)); // Something stands between two places of the search. A straight line may go around it.
		}
		std::vector<Vec2> out{chain[0]};
		for (size_t i = 0; i + 1 < chain.size();) {
			size_t next = i + 1;
			/* From far to near, in steps that keep the number of tries small. */
			auto most_of = [&](size_t reach) { return (sum[i + reach] - sum[i]) * loose + 30; };
			int tries = 0;
			for (size_t reach = std::min<size_t>(chain.size() - 1 - i, 40); reach > 1; reach = reach * 4 / 5) {
				if (tries++ % 4 == 0) {
					asks.clear();
					for (size_t r = reach; r > 1 && asks.size() < 4; r = r * 4 / 5) asks.push_back({chain[i], chain[i + r], most_of(r)});
					this->Ahead(asks);
				}
				const double most = most_of(reach);
				if (const double line = this->Price(chain[i], chain[i + reach], most); line < 1e17 && line <= most) { next = i + reach; break; }
			}
			out.push_back(chain[next]);
			i = next;
		}
		return out;
	}

	/** The parts are built one after another, so each joint gets the height that suits the whole way. */
	void Heights(Route &out) const
	{
		if (out.drafts.empty()) return;
		constexpr double SPACING = 10;
		ProfileWish wish{SPACING, {}, {}, false, false, 0, 0, this->rules.grade * 0.75, this->rules.soft * 1.5};
		std::vector<int> joints;
		std::vector<Vec2> places;
		for (const Draft &d : out.drafts) {
			const Vec2 a{d.ax / 1000.0, d.ay / 1000.0}, b{d.bx / 1000.0, d.by / 1000.0};
			const Path path = Path::Bend(a, Vec2{d.dx / 1000.0 - a.x, d.dy / 1000.0 - a.y}.Unit(), b);
			if (path.arcs.empty()) return;
			joints.push_back(int(wish.ground.size()));
			const int parts = std::max(1, int(path.length / SPACING + 0.5));
			for (int i = 0; i < parts; i++) places.push_back(path.At(path.length * i / parts));
			for (int i = int(wish.ground.size()); i < int(places.size()); i++) wish.ground.push_back(this->Bottom(places[size_t(i)]));
		}
		const Draft &last = out.drafts.back();
		places.push_back({last.bx / 1000.0, last.by / 1000.0});
		wish.ground.push_back(this->Bottom(places.back()));
		wish.has_start = wish.has_end = this->wish.level;
		wish.start = this->wish.a_slope; wish.end = this->wish.b_slope;
		wish.fixed[0] = wish.ground.front();
		wish.fixed[int(wish.ground.size()) - 1] = wish.ground.back();
		if (this->wish.level) {
			wish.fixed[0] = this->wish.a_z;
			wish.fixed[int(wish.ground.size()) - 1] = this->wish.b_z;
			out.drafts.front().a_up = int32_t(std::llround((this->wish.a_z - wish.ground.front()) * 1000));
			out.drafts.back().b_up = int32_t(std::llround((this->wish.b_z - wish.ground.back()) * 1000));
		}
		/* Above the trains of others, as MakePlan does it, so that each joint is high enough already. */
		for (size_t i = 1; i + 1 < places.size(); i++) for (uint32_t id : this->net.Near(places[i].x - 6, places[i].y - 6, places[i].x + 6, places[i].y + 6)) {
			const Edge &e = *this->net.GetEdge(id);
			if (e.kind != Kind::Track || !e.owner) continue;
			if (e.owner == this->around.company && (!this->wish.over || std::min((places[i] - places.front()).Length(), (places[i] - places.back()).Length()) < 250)) continue; // It joins them at its ends.
			if (const Hit h = NearestOf(e, places[i], false); h.edge && h.distance < 6) wish.fixed[int(i)] = std::max(wish.ground[i], e.Z(h.s) + RulesOf(e).room + 0.3);
		}
		/* Over two tracks beside each other, or along a steep bank, it stays as high as it must be at the highest of them. */
		const int final_one = int(places.size()) - 1;
		for (const bool on : {true, false}) {
			double high = -1e9;
			for (int k = 1; k < final_one; k++) {
				high -= SPACING * wish.limit;
				if (auto f = wish.fixed.find(on ? k : final_one - k); f != wish.fixed.end()) f->second = high = std::max(high, f->second);
			}
		}
		const std::vector<double> z = Profile(wish);
		for (size_t i = 0; i < z.size(); i++) out.hard += z[i] > wish.ground[i] + 9 || z[i] < wish.ground[i] - TUNNEL_DEPTH - 1 ? SPACING : 0;
		/* A player sees where, so there the piece itself says it. */
		if (this->wish.kind == Kind::Track && !this->wish.patient) for (size_t i = 1; i < z.size(); i++) if (std::abs(z[i] - z[i - 1]) > this->rules.grade * SPACING * 1.05) { out = {}; out.problem = "It is too steep between these places."; return; }
		out.cost = int64_t(out.length) * this->rules.price + int64_t(out.hard) * this->rules.bridge;
		for (size_t i = 1; i < out.drafts.size(); i++) {
			const size_t k = size_t(joints[i]);
			const double up = std::clamp(z[k] - wish.ground[k], -30.0, 40.0);
			out.drafts[i].a_up = out.drafts[i - 1].b_up = int32_t(std::llround(up * 1000));
		}
	}
	/** What a line follows, as in MakePlan: its bed on the ground, or free height above the water. Its heights are counted from there. */
	double Bottom(Vec2 p) const
	{
		const double z = this->land.Height(p.x, p.y), water = this->land.Water(p.x, p.y, z);
		return std::max(z + this->rules.drop, (water == Terrain::NO_WATER ? 0 : water) + this->rules.water);
	}

	Draft Part(Vec2 a, Vec2 b, Vec2 way) const
	{
		auto mm = [](double v) { return int32_t(std::llround(v * 1000)); };
		Draft d;
		d.kind = this->wish.kind; d.road = this->wish.kind == Kind::Road ? this->wish.road : RoadKind::Street; d.rail = this->wish.rail;
		d.ax = mm(a.x); d.ay = mm(a.y); d.bx = mm(b.x); d.by = mm(b.y);
		d.exact = true;
		d.has_dir = true; d.dx = mm(a.x + way.x * 100); d.dy = mm(a.y + way.y * 100);
		return d;
	}

	/** Whether something stands on its line. */
	bool Meets(const Route &out, Vec2 *where = nullptr) const
	{
		for (const Draft &d : out.drafts) {
			const Vec2 a{d.ax / 1000.0, d.ay / 1000.0}, b{d.bx / 1000.0, d.by / 1000.0};
			const Path path = Path::Bend(a, Vec2{d.dx / 1000.0 - a.x, d.dy / 1000.0 - a.y}.Unit(), b);
			for (double s = 10; s < path.length; s += 20) if (this->Look(path.At(s)).extra >= 1000) { if (where) *where = path.At(s); return true; }
		}
		return false;
	}
	/** Gives the corner of the chain that has no room, or 0. It also takes corners out that are hardly there. @param wider Of the usual bends. */
	size_t Lines(std::vector<Vec2> &chain, Route &out, double wider) const
	{
		const bool track = this->wish.kind == Kind::Track;
		const double least = this->rules.radius * 1.15, usual = std::max(this->rules.radius * 1.15, wider * (this->wish.radius > 0 ? this->wish.radius : track ? 420 : 130));
		const double keep = track ? 60 : this->rules.shortest + 6;
		/* Corners that are hardly there, or too close together, only make it restless. */
		for (size_t i = 1; i + 1 < chain.size();) {
			const Vec2 in = chain[i] - chain[i - 1], on = chain[i + 1] - chain[i];
			if (chain.size() > 3 && (in.Length() < 2 * keep || on.Length() < 2 * keep) && i > 1 && i + 2 < chain.size()) chain.erase(chain.begin() + long(i)); else i++;
		}
		Vec2 at = chain[0];
		for (size_t i = 1; i < chain.size(); i++) {
			const Vec2 way = (chain[i] - chain[i - 1]).Unit();
			double cut = 0;
			Vec2 next = way;
			if (i + 1 < chain.size()) {
				next = (chain[i + 1] - chain[i]).Unit();
				const double cosine = std::clamp(way.Dot(next), -1.0, 1.0);
				if (cosine < -0.75) { out.drafts.clear(); out.problem = "This way turns back too far."; return i; }
				/* The tangent of half the angle. */
				const double tangent = std::sqrt((1 - cosine) / (1 + cosine));
				if (tangent > 0.004) {
					const double room = std::min((chain[i] - at).Length() - (i == 1 ? 0 : keep), (chain[i + 1] - chain[i]).Length() * (i + 2 == chain.size() ? 1.0 : 0.5) - keep);
					/* Never very short: slopes need some length to change. */
					cut = std::min(std::max(usual * tangent, track ? 55.0 : 15.0), room);
					if (cut < least * tangent) { out.drafts.clear(); out.problem = "There is no room for the bends."; return i; }
					/* A very short bend is no part of its own: the next line takes the small angle. */
					if (2 * cut < keep) cut = std::min(keep * 0.55, room);
				}
			}
			const Vec2 to = chain[i] - way * cut;
			/* Long lines in pieces, so that none takes long to build. */
			const double length = (to - at).Length();
			if (length > keep * 0.9) {
				const int parts = std::max(1, int(std::ceil(length / 700)));
				Vec2 begin = at;
				for (int k = 1; k <= parts; k++) {
					Vec2 end = at + (to - at) * (double(k) / parts);
					/* A highway goes over the roads on its way, so each of its pieces needs room to climb before the next one. */
					auto clear = [&](Vec2 q) { for (double d = -200; d <= 200; d += 10) if (FindSnap(this->net, Kind::Road, q + way * d).type != Snap::None) return false; return true; };
					if (this->wish.kind == Kind::Road && this->wish.road == RoadKind::Highway && k < parts) for (double off : {0.0, 120.0, -120.0, 240.0, -240.0}) if (clear(end + way * off)) { end = end + way * off; break; }
					out.drafts.push_back(this->Part(begin, end, way));
					begin = end;
				}
				out.length += length;
				at = to;
			}
			if (cut > 0) {
				const Vec2 end = chain[i] + next * cut;
				out.drafts.push_back(this->Part(at, end, way));
				out.length += (end - at).Length() * 1.02;
				at = end;
			}
		}
		return 0;
	}
};

/* ---------------------------------------------------------------- A whole line for a player */

/** One row of drafts after another on a network that grows. Where a piece comes out a little too steep, the height of its end moves. */
struct Layer {
	const Terrain *land;
	const Network *net;
	const std::vector<House> *houses;
	std::vector<Plan> plans;
	std::vector<Surroundings> around; ///< After each of them. One more than the plans.

	void Put(size_t i, const Draft &d)
	{
		this->plans.resize(i); this->around.resize(i + 1);
		Surroundings now = this->around[i];
		Plan p = MakePlan(*this->land, i ? *this->plans[i - 1].after : *this->net, *this->houses, d, &now);
		if (p.ok) {
			if (p.layout) now.layout = p.layout;
			if (p.rails) now.rails = p.rails;
			if (p.streets) now.streets = p.streets;
		}
		this->plans.push_back(std::move(p)); this->around.push_back(std::move(now));
	}
	/** Own tracks that it meets on the same height, not at its ends. */
	int Crosses(size_t from) const
	{
		std::set<uint32_t> met;
		if (from >= this->plans.size() || this->plans[from].line.empty() || this->plans.back().line.empty()) return 0; // A piece that was refused at once has no line.
		for (size_t i = from; i < this->plans.size(); i++) for (const Vec3 &p : this->plans[i].line) {
			if (std::min((p.XY() - this->plans[from].line.front().XY()).Length(), (p.XY() - this->plans.back().line.back().XY()).Length()) < 60) continue;
			for (uint32_t id : this->net->Near(p.x - 5, p.y - 5, p.x + 5, p.y + 5)) if (const Edge *e = this->net->GetEdge(id); e && e->kind == Kind::Track && e->owner == this->around[0].company) if (const Hit h = NearestOf(*e, p.XY(), false); h.edge && h.distance < 4 && std::abs(e->Z(h.s) - p.z) < 1) met.insert(id);
		}
		return int(met.size());
	}
	bool Ok() const { return !this->plans.empty() && this->plans.back().ok; }
	bool Add(const std::vector<Draft> &drafts)
	{
		static constexpr int32_t MOVES[] = {-700, 700, -1500, 1500, -3000, 3000, -5000, 5000, -8000, 8000}; // Millimetres.
		const size_t first = this->plans.size();
		for (size_t n = 0; n < drafts.size(); n++) {
			const size_t i = first + n;
			this->Put(i, drafts[n]);
			if (this->Ok()) continue;
			const Plan bad = this->plans.back();
			auto moved = [&](size_t k, int32_t by) { Draft d = drafts[k]; d.b_up += by; return d; };
			if (n + 1 < drafts.size()) for (int32_t by : MOVES) { this->Put(i, moved(n, by)); if (this->Ok()) break; }
			if (!this->Ok() && n > 0) {
				const Draft was = this->plans[i - 1].draft;
				for (int32_t by : MOVES) {
					this->Put(i - 1, moved(n - 1, by));
					if (!this->Ok()) continue;
					this->Put(i, drafts[n]);
					if (n + 1 < drafts.size()) for (int32_t more : MOVES) { if (this->Ok() || more * by < 0) continue; this->Put(i, moved(n, more)); }
					if (this->Ok()) break;
				}
				if (!this->Ok()) this->Put(i - 1, was);
			}
			if (this->Ok() && this->plans.size() == i + 1) continue;
			this->plans.resize(i); this->plans.push_back(bad); // As it was wished, with its reason.
			return false;
		}
		return true;
	}
	int64_t Cost(size_t from) const { int64_t sum = 0; for (size_t i = from; i < this->plans.size(); i++) sum += this->plans[i].cost; return sum; }
};

} // namespace

Route FindRoute(const Terrain &land, const Network &net, const Surroundings &around, const RouteWish &wish) { return Finder(land, net, around, wish).Find(); }


WholeLine FindLine(const Terrain &land, const Network &net, const std::vector<House> &houses, const Surroundings &around, const LineWish &wish)
{
	WholeLine out;
	const size_t n = wish.points.size();
	const Rules &rules = RulesOf(wish.like.kind, wish.like.road);
	if (n < 2) { out.problem = "Click where it begins, and then where it ends."; return out; }
	auto ground = [&](Vec2 p) { const double z = land.Height(p.x, p.y), water = land.Water(p.x, p.y, z); return std::max(z + rules.drop, (water == Terrain::NO_WATER ? 0 : water) + rules.water); };
	/* Where it joins something, the direction and the height are given. */
	struct End { Vec2 p, way; double z = 0, slope = 0; bool joins = false; };
	auto end_at = [&](Vec2 p, Vec2 to) {
		End e;
		e.p = p; e.z = ground(p);
		const Snap snap = FindSnap(net, wish.like.kind, p);
		if (snap.type == Snap::None) return e;
		e.joins = true; e.p = snap.p.XY(); e.z = snap.p.z;
		double best = -2;
		for (Vec2 way : WaysOn(net, wish.like.kind, snap)) if (const double along = way.Dot((to - e.p).Unit()); along > best) { best = along; e.way = way; }
		if (best > -2) SlopeAt(net, snap, e.way, e.slope);
		return e;
	};
	const End from = end_at(wish.points[0], wish.points[1]), to = end_at(wish.points[n - 1], wish.points[n - 2]);
	Layer done{&land, &net, &houses, {}, {around}};
	Vec2 leave = from.way;
	for (size_t i = 0; i + 1 < n; i++) {
		const bool first = i == 0, last = i + 2 == n;
		RouteWish leg;
		leg.kind = wish.like.kind; leg.road = wish.like.road; leg.rail = wish.like.rail;
		leg.a = first ? from.p : wish.points[i]; leg.b = last ? to.p : wish.points[i + 1];
		leg.leave = leave;
		leg.arrive = last ? to.way * -1 : (wish.points[i + 2] - leg.a).Unit();
		leg.level = (first && from.joins) || (last && to.joins);
		leg.a_z = first ? from.z : ground(leg.a); leg.a_slope = first ? from.slope : 0;
		leg.b_z = last ? to.z : ground(leg.b); leg.b_slope = last ? -to.slope : 0;
		leg.patient = true;
		leave = leg.arrive;
		/* Every manner that can be built, and the cheapest of them. */
		std::optional<Layer> best;
		int64_t least = 0;
		std::string problem;
		Vec3 where{(leg.a.x + leg.b.x) / 2, (leg.a.y + leg.b.y) / 2, 0};
		std::optional<Layer> bad;
		/* Of the cheap way also the flat one: without steep slopes it sometimes finds a better valley, and then "cheap" would cost more than "flat".
		 * When none of them can, once more as if less steep slopes were possible: that way goes around more hills. */
		const std::vector<double> slopes = wish.flat ? std::vector<double>{0.5, 0.35} : std::vector<double>{1, 0.5, 0.7};
		const int last_round = int(slopes.size()) - 1;
		const int manners = leg.kind == Kind::Track ? 3 : 1;
		/* Where it leaves a platform the first bend decides which valley it finds. So it tries that nearer and farther away. */
		static constexpr double LEADS[] = {1, 2.5, 5};
		const int leads = leg.kind == Kind::Track && ((first && from.joins) || (last && to.joins)) ? int(std::size(LEADS)) : 1;
		for (int k = 0; k < leads * (last_round + 1) && (k < leads * last_round || !best); k++) {
			leg.lead = LEADS[k % leads];
			leg.grade = slopes[size_t(k / leads)] * rules.grade;
			const bool flat = wish.flat || k / leads == 1;
			Finder finder(land, net, around, leg);
			for (int manner = 0; manner < manners; manner++) for (bool over : {false, true}) {
				Route route = finder.Find(manner, over);
				if (route.drafts.empty()) { if (problem.empty()) problem = route.problem; break; }
				for (Draft &d : route.drafts) {
					d.bridge = wish.like.bridge; d.wish = wish.like.wish; d.opens = wish.like.opens; d.one_way = wish.like.one_way; d.tram = wish.like.tram;
					if (flat) d.own_grade = int32_t(std::llround(rules.grade * 500));
				}
				Layer now = done;
				bool good = now.Add(route.drafts);
				if (wish.both) for (size_t i = done.plans.size(), n = now.plans.size(); good && i < n; i++) { now.Put(now.plans.size(), OtherHalf(now.plans[i], around.streets && around.streets->left_hand)); good = now.Ok(); }
				/* A crossing costs nothing to build, but one train then waits for the other. So it is worth a bridge. */
				const int crosses = leg.kind == Kind::Track ? now.Crosses(done.plans.size()) : 0;
				const int64_t worth = good ? now.Cost(done.plans.size()) + crosses * tune::CROSSING_WORTH / 1000 * around.rate / 1000 : 0;
				if (good && (!best || worth < least)) { least = worth; best = now; }
				if (!good && !bad) bad = std::move(now);
				if (!crosses) break;
			}
		}
		if (!best) {
			if (bad) { done = std::move(*bad); problem = done.plans.back().problem; where = done.plans.back().where; if (problem.starts_with("Too short")) problem = "A piece of this line would be too short here."; }
			out.problem = problem.empty() ? "There is no way between these places." : problem;
			out.where = where; out.leg = i;
			break;
		}
		done = std::move(*best);
	}
	if (out.problem.empty() && done.plans.size() > LINE_MOST) { out.problem = "This is too long for one time. Choose an end that is nearer, and go on from there."; out.where = done.plans.back().line.back(); }
	for (const Plan &p : done.plans) if (p.draft.beside == Draft::Beside::No) out.length += p.length;
	out.cost = done.Cost(0);
	out.crosses = wish.like.kind == Kind::Track ? done.Crosses(0) : 0;
	out.plans = std::move(done.plans);
	return out;
}

} // namespace rv

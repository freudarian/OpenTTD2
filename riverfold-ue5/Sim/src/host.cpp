// Riverfold: the computer that puts everything in order. See multiplayer.h.
#include "rv/multiplayer.h"
#include "rv/safe.h"
#include <chrono>

namespace rv::online {

/* Seconds, unless something else is said. */
static constexpr double SILENCE = 15, STRANGER = 120, LOADING = 600, PAUSE_FOR_JOINING = 60, SLOW_TOLD = 5, SLOW_ENDS = 60, SLOW_BEHIND = 20;
static constexpr double SETTLING = 60;     ///< Just after loading, the picture of a large world can keep a computer busy for longer than SILENCE.
static constexpr double WORK = 0.015;      ///< For commands of guests, in one frame.
static constexpr size_t MOST_STRANGERS = 32, STRANGERS_EACH = 8, MOST_WAITING = 3000; ///< Waiting: only against running out of memory. How much somebody may send is counted in time (Visitor::messages), because a slow moment of the host is not the fault of who waits.
static constexpr uint32_t PARTS_AHEAD = 24, FILES_AHEAD = 8;
static constexpr double KEPT = 120;        ///< So long back somebody can go on after a broken line without loading the world again.
static constexpr size_t MOST_KEPT = 16 << 20; ///< Bytes for that.
static constexpr int32_t MONTH_DAYS = 30;
static double Clock() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

/** Without spaces around it, and not too long. */
static std::string Trimmed(const std::string &text, size_t most)
{
	const size_t a = text.find_first_not_of(' '), b = text.find_last_not_of(' ');
	if (a == std::string::npos || !IsText(text)) return "";
	std::string t = rv::Cut(text, a, b - a + 1);
	while (t.size() > most) { do t.pop_back(); while (!t.empty() && !IsText(t)); }
	return t;
}

Host::Host(std::unique_ptr<World> world, std::string version, std::string name, Wires wires, Parallel parallel, Aside aside)
	: Party(std::move(version), std::move(parallel), std::move(aside)), world(std::move(world)), wires(std::move(wires))
{
	if (!name.empty()) {
		this->me = 1;
		Account a;
		a.name = Trimmed(name, 32);
		if (a.name.empty()) a.name = "Host";
		if (const Economy *e = this->world->Money(); e && !e->companies.empty()) a.company = e->companies.begin()->first;
		this->book.accounts[1] = a;
	}
	this->SeeCompanies();
	this->Refresh();
}

/* ---------------------------------------------------------------- Small things */

void Host::Send(const Visitor &g, const ToGuest &message) { if (!g.over) this->wires.send(g.line, Packed(message)); }

void Host::Dismiss(Visitor &g, End why, const std::string &text, const std::string &notice)
{
	if (g.over) return;
	this->Send(g, Goodbye{why, text});
	g.over = true;
	if (g.stage != Stage::Stranger) this->pasts[g.player] = {g.handled, std::move(g.refused)};
	if (g.stage == Stage::Playing) this->left_at = this->now;
	this->wires.close(g.line);
	this->table_changed = true;
	if (g.player && !notice.empty()) this->Tell(this->book.accounts[g.player].name + " " + notice);
}

void Host::Sweep() { std::erase_if(this->guests, [](const auto &g) { return g.second.over; }); }

void Host::Tell(const std::string &text, uint8_t company)
{
	Chat c;
	c.to = Chat::To::Notice;
	c.target = company;
	c.text = text;
	this->Deliver(c);
}

void Host::Refuse(Visitor &g, uint32_t number, const std::string &text)
{
	if (number) { g.handled = number; g.refused.push_back({number, text}); if (g.refused.size() > 200) g.refused.pop_front(); }
	this->Send(g, Refused{number, text});
}

void Host::Deliver(Chat chat)
{
	auto hears = [&](uint8_t player) {
		switch (chat.to) {
			case Chat::To::Everybody: return true;
			case Chat::To::Notice: return chat.target == 0 || this->CompanyOf(player) == chat.target;
			case Chat::To::Company: return this->CompanyOf(player) == this->CompanyOf(chat.from);
			default: return player == chat.target || player == chat.from;
		}
	};
	for (auto &[line, g] : this->guests) if (g.stage == Stage::Playing && hears(g.player)) this->Send(g, chat);
	if (this->me ? hears(this->me) : chat.to == Chat::To::Everybody || chat.to == Chat::To::Notice) this->Hear(chat);
}

int Host::TriedToo(const std::string &address)
{
	auto t = this->tries.find(address);
	if (t == this->tries.end()) return 0;
	if (this->now > t->second.until + 600) { this->tries.erase(t); return 0; }
	return t->second.until > this->now ? int(t->second.until - this->now) + 1 : 0;
}

void Host::WrongPassword(const std::string &address)
{
	Tries &t = this->tries[address];
	t.count++;
	/* Two mistakes are free. */
	t.until = this->now + (t.count < 3 ? 0 : t.count > 8 ? 60 : double(1 << (t.count - 2)));
	if (this->tries.size() > 5000) std::erase_if(this->tries, [&](const auto &o) { return o.second.until + 60 < this->now; });
}

size_t Host::Guests() const { size_t n = 0; for (auto &[line, g] : this->guests) n += !g.over && g.stage != Stage::Stranger; return n; }

std::string Host::PauseText() const
{
	if (this->paused) return "The host has paused the game.";
	const HouseRules &rules = this->book.rules;
	int people = this->me != 0;
	for (auto &[line, g] : this->guests) {
		if (g.over) continue;
		people += g.stage == Stage::Playing;
		if (rules.pause_joining && (g.stage == Stage::Copying || g.stage == Stage::Loading) && this->now - g.since < PAUSE_FOR_JOINING) return rv::ItemOf(this->book.accounts, g.player).name + " is joining. The game goes on in a moment.";
	}
	if (people < rules.pause_below) return "The game waits for more players.";
	return "";
}

/** Makes the list of players again, for this computer. The guests get it at the end of Update. */
void Host::Refresh()
{
	Table t;
	auto person = [&](uint8_t id) {
		const Account &a = rv::ItemOf(this->book.accounts, id);
		Person p;
		p.id = id; p.name = a.name; p.company = a.company;
		return p;
	};
	if (this->me) { Person p = person(this->me); p.host = p.manager = p.here = true; t.people.push_back(p); }
	for (auto &[line, g] : this->guests) if (!g.over && g.stage != Stage::Stranger) {
		Person p = person(g.player);
		p.manager = g.manager; p.here = g.stage == Stage::Playing; p.delay = g.delay;
		p.behind = p.here ? g.behind : 0;
		t.people.push_back(p);
	}
	std::sort(t.people.begin(), t.people.end(), [](const Person &a, const Person &b) { return a.id < b.id; });
	for (auto &[id, g] : this->book.gates) t.doors.push_back({id, g.entry});
	t.rules = this->book.rules;
	t.pause_text = this->PauseText();
	t.paused = !t.pause_text.empty();
	t.speed = this->speed;
	this->table = std::move(t);
	this->table_changed = true;
}

/* ---------------------------------------------------------------- Somebody comes */

void Host::Connected(uint32_t line, std::string address, const secret::Key &bond)
{
	Visitor &g = this->guests[line];
	g = {};
	g.line = line;
	g.address = std::move(address);
	g.bond = bond;
	g.since = g.heard = this->now;
	size_t strangers = 0, same = 0;
	for (auto &[n, o] : this->guests) if (!o.over && o.stage == Stage::Stranger) { strangers++; same += o.address == g.address; }
	if (this->book.banned.contains(g.address)) this->Dismiss(g, End::Banned, "You cannot join this game any more.");
	else if (strangers > MOST_STRANGERS || same > STRANGERS_EACH) this->Dismiss(g, End::Full, "Too many people are at the door. Try again in a moment.");
	else {
		g.question = secret::Ask(this->lock);
		this->Send(g, Greet{MAGIC, this->version, this->book.rules.name, this->lock.Closed(), g.question, this->book.game});
	}
	this->Sweep();
}

void Host::Received(uint32_t line, const uint8_t *bytes, size_t count)
{
	auto found = this->guests.find(line);
	if (found == this->guests.end()) return;
	Visitor &g = found->second;
	g.heard = this->now;
	const std::string nonsense = "The host does not understand what your game sends.";
	std::vector<uint8_t> message;
	/* In pieces, so that a giant message is noticed before it is here. */
	for (size_t at = 0; at < count && !g.over; at += MOST_FROM_GUEST) {
		const size_t part = std::min(count - at, MOST_FROM_GUEST);
		if (!g.bytes.Take(double(part)) || !g.inbox.Add(bytes + at, part)) { this->Dismiss(g, End::Nonsense, nonsense, "is gone: what this player sent made no sense."); break; }
		while (!g.over && g.inbox.Next(message)) {
			Loader l(message);
			l.longest = LONGEST_LIST;
			l.strict = true;
			ToHost m;
			l(m);
			const bool may = g.stage != Stage::Stranger || std::holds_alternative<Enter>(m) || std::holds_alternative<Goodbye>(m);
			if (!l.Good() || !l.AtEnd() || !may || !g.messages.Take(1)) { this->Dismiss(g, End::Nonsense, nonsense, "is gone: what this player sent made no sense."); break; }
			std::visit([&](auto &one) { this->On(g, one); }, m);
		}
		if (!g.over && !g.inbox.Add(nullptr, 0)) this->Dismiss(g, End::Nonsense, nonsense, "is gone: what this player sent made no sense.");
	}
	this->Sweep();
}

void Host::Gone(uint32_t line)
{
	if (auto g = this->guests.find(line); g != this->guests.end()) this->Dismiss(g->second, End::Lost, "", "has lost the connection.");
	this->Sweep();
}

void Host::On(Visitor &g, Enter &m)
{
	if (g.stage != Stage::Stranger) { this->Dismiss(g, End::Nonsense); return; }
	if (m.version != this->version) { this->Dismiss(g, End::Version, "The host has version " + this->version + ", and you have " + m.version + ". Both need the same one."); return; }
	secret::Key reply{};
	if (this->lock.Closed()) {
		if (int wait = this->TriedToo(g.address)) { this->Dismiss(g, End::Wait, "Too many wrong passwords. Try again in " + std::to_string(wait) + " seconds."); return; }
		if (!secret::Opens(this->lock, g.question, m.proof, Bound("game", g.bond), &reply)) { this->WrongPassword(g.address); this->Dismiss(g, End::Password, "This password is not right."); return; }
		this->tries.erase(g.address);
	}
	auto &accounts = this->book.accounts;
	auto connected = [&](uint8_t player) { Visitor *v = nullptr; for (auto &[line, o] : this->guests) if (!o.over && o.player == player) v = &o; return v; };
	/* All 0 stands for nobody, and a signature for it can be made up. */
	if (secret::Same(m.key, secret::Key{}) || !secret::Signed(m.key, m.signature, WhoFor(g.question.once, g.bond))) { this->Dismiss(g, End::Nonsense, "Your game does not prove who you are."); return; }
	/* Somebody who was here before. */
	uint8_t player = 0;
	bool known = false;
	for (auto &[id, a] : accounts) if (id != this->me && secret::Same(a.key, m.key)) { player = id; break; }
	if (player) {
		known = true;
		if (Visitor *old = connected(player)) this->Dismiss(*old, End::Left, "You came in again from another place.");
	}
	if (int32_t(this->Guests()) + (this->me != 0) >= this->book.rules.most_players) { this->Dismiss(g, End::Full, "This game is full. There is room for " + std::to_string(this->book.rules.most_players) + " players."); return; }
	if (!player) {
		for (int id = 1; id <= 250 && !player; id++) if (!accounts.contains(uint8_t(id))) player = uint8_t(id);
		/* Who was away longest makes room. */
		if (!player) {
			uint64_t oldest = UINT64_MAX;
			for (auto &[id, a] : accounts) if (id != this->me && !connected(id) && a.seen < oldest) { oldest = a.seen; player = id; }
			for (auto &[id, gate] : this->book.gates) gate.invited.erase(player);
		}
		if (!player) { this->Dismiss(g, End::Full, "This game is full."); return; }
		accounts[player] = {};
	}
	Account &a = accounts[player];
	std::string name = Trimmed(m.name, 32);
	if (name.empty()) name = "Player " + std::to_string(player);
	auto taken = [&](const std::string &n) { for (auto &[id, o] : accounts) if (id != player && o.name == n && (id == this->me || connected(id))) return true; return false; };
	const std::string wanted = name;
	for (int n = 2; taken(name); n++) name = wanted + " " + std::to_string(n);
	a.name = name;
	a.seen = ++this->book.visits;
	a.key = m.key;
	g.player = player;
	g.inbox.most = MOST_FROM_GUEST;
	this->Send(g, Welcome{player, reply});
	if (!known || !this->Resume(g, m)) this->MoveOn(g, Stage::Waiting);
	if (!this->stock.empty()) this->Send(g, this->Offered());
}

/** When only the last minutes are missing, those are enough. */
bool Host::Resume(Visitor &g, const Enter &m)
{
	auto past = this->pasts.find(g.player);
	if (m.evening != this->evening || past == this->pasts.end() || m.heard > this->go) return false;
	if (m.heard < this->go && (this->log.empty() || this->log.front().number > m.heard + 1)) return false;
	g.handled = past->second.handled;
	g.refused = std::move(past->second.refused);
	this->pasts.erase(past);
	this->Send(g, Resumed{g.handled});
	for (const Refused &r : g.refused) this->Send(g, r);
	for (const Said &s : this->log) if (s.number > m.heard) this->wires.send(g.line, s.bytes);
	this->IsIn(g);
	return true;
}

/** It has a world, and plays from now on. */
void Host::IsIn(Visitor &g)
{
	this->MoveOn(g, Stage::Playing);
	g.tick = this->world->tick; // The next answer to a ping says how far it really is.
	g.slow_since = -1;
	if (!g.differed.empty()) return;
	const Account &a = this->book.accounts[g.player];
	this->Seat(g.player, a.company);
	this->Tell(a.name + (a.company ? " is back." : " has come to watch."));
}

void Host::On(Visitor &g, Goodbye &m) { this->Dismiss(g, End::Left, "", m.why == End::World ? "could not load the world." : "has left the game."); }
void Host::On(Visitor &g, GotParts &m) { if (m.count <= g.sent && m.count > g.got) { g.got = m.count; g.got_at = this->now; } }

void Host::On(Visitor &g, Ready &)
{
	if (g.stage == Stage::Loading) this->IsIn(g);
}

void Host::On(Visitor &g, Here &m)
{
	if (m.ping != g.ping || g.answered == g.ping) return;
	g.answered = g.ping;
	g.delay = int32_t((this->now - g.ping_at) * 1000);
	if (g.stage != Stage::Playing) return;
	g.tick = std::min(m.tick, this->world->tick);
	g.behind = int32_t(std::min<uint64_t>(this->world->tick - g.tick, 1000000));
}

void Host::On(Visitor &g, Differs &)
{
	if (g.stage != Stage::Playing) return;
	while (!g.differed.empty() && g.differed.front() < this->now - 600) g.differed.pop_front();
	g.differed.push_back(this->now);
	if (g.differed.size() > 3) { this->Dismiss(g, End::Differs, "Your world became different from the others again and again. Please send the report to the makers of the game.", "is gone: the world of this player became different."); return; }
	this->MoveOn(g, Stage::Waiting);
}

/* ---------------------------------------------------------------- Companies and players */

/** The company of a player changes. */
void Host::Seat(uint8_t player, uint8_t company)
{
	Account &a = rv::ItemOf(this->book.accounts, player);
	/* Who was in it may come back. */
	if (a.company && a.company != company) if (auto g = this->book.gates.find(a.company); g != this->book.gates.end()) g->second.invited.insert(player);
	a.company = company;
	for (auto &[line, g] : this->guests) if (g.player == player && !g.over && g.stage != Stage::Stranger) {
		Deeds d;
		if (company) for (size_t i = this->deeds.size(); i-- > 0 && d.list.size() < 200;) if (this->deeds[i].company == company) d.list.insert(d.list.begin(), this->deeds[i]);
		this->Send(g, d);
	}
	this->Hands();
	this->Refresh();
}

/** The computer waits while somebody plays its company, and goes on when nobody does. */
void Host::Hands()
{
	const Economy *e = this->world->Money();
	if (!e) return;
	std::vector<std::pair<uint8_t, bool>> other;
	for (auto &[id, c] : e->companies) if (c.computer) {
		const bool played = std::any_of(this->book.accounts.begin(), this->book.accounts.end(), [company = id](const auto &a) { return a.second.company == company; });
		if (c.by_hand != played) other.emplace_back(id, played);
	}
	for (auto [id, played] : other) this->Carry({0, StoryCommand{Sandbox{Sandbox::What::Play, id, played}}, 0});
}

/** Companies come and go in the world. */
void Host::SeeCompanies()
{
	const Economy *e = this->world->Money();
	if (!e) return;
	auto &gates = this->book.gates;
	if (gates.size() == e->companies.size() && std::equal(gates.begin(), gates.end(), e->companies.begin(), [](const auto &a, const auto &b) { return a.first == b.first; })) return;
	for (auto &[id, c] : e->companies) if (!gates.contains(id)) {
		Gate g;
		g.played = e->clock.day;
		bool played = false;
		for (auto &[player, a] : this->book.accounts) played |= a.company == id;
		/* One that nobody plays, at a host without a player, would otherwise be closed for ever. */
		g.entry = this->book.rules.open_companies || (!this->me && !played && this->world->tick == 0) ? Entry::Open : Entry::Invited;
		if (c.computer) g.entry = Entry::Invited;
		gates[id] = g;
	}
	std::erase_if(gates, [&](const auto &g) { return !e->companies.contains(g.first); });
	for (auto &[player, a] : this->book.accounts) if (a.founded && !gates.contains(a.founded)) a.founded = 0;
	for (auto &[player, a] : this->book.accounts) if (a.company && !gates.contains(a.company)) {
		a.company = 0;
		this->Seat(player, 0);
	}
	this->Refresh();
}

/** Closes what nobody plays, if that is wanted. */
void Host::MonthOfCompanies()
{
	const Economy *e = this->world->Money();
	if (!e) return;
	const int32_t day = e->clock.day;
	if (this->month == day / MONTH_DAYS) return;
	this->month = day / MONTH_DAYS;
	std::vector<uint8_t> closing;
	for (auto &[id, gate] : this->book.gates) {
		bool plays = this->me && this->CompanyOf(this->me) == id;
		for (auto &[line, g] : this->guests) plays |= !g.over && g.stage == Stage::Playing && this->CompanyOf(g.player) == id;
		if (plays || gate.played > day) gate.played = day;
		const auto c = e->companies.find(id);
		if (plays || c == e->companies.end() || c->second.computer) continue;
		bool empty = true;
		if (const Railway *r = this->world->Rail()) for (auto &[n, t] : r->trains) if (t.company == id) { empty = false; break; }
		const HouseRules &rules = this->book.rules;
		if ((rules.close_unused > 0 && day - gate.played > rules.close_unused * MONTH_DAYS) || (rules.close_empty && empty && day - gate.played > 12 * MONTH_DAYS)) closing.push_back(id);
	}
	for (uint8_t id : closing) this->Carry({this->me, EconomyCommand{CloseCompany{id}}, 0});
}

void Host::On(Visitor &g, online::Join &m)
{
	const uint8_t old = this->CompanyOf(g.player);
	if (m.company == old) return;
	g.asking = false;
	if (m.company == 0) { this->Seat(g.player, 0); return; }
	auto gate = this->book.gates.find(m.company);
	if (gate == this->book.gates.end()) { this->Refuse(g, 0, "This company does not exist."); return; }
	const Gate &door = gate->second;
	const std::string name = rv::ItemOf(this->world->Money()->companies, m.company).name, who = this->book.accounts[g.player].name;
	if (door.entry == Entry::Open || door.invited.contains(g.player)) { this->Seat(g.player, m.company); this->Tell(who + " now works for " + name + "."); return; }
	if (door.entry == Entry::Password) {
		if (int wait = this->TriedToo(g.address)) { this->Refuse(g, 0, "Too many wrong passwords. Try again in " + std::to_string(wait) + " seconds."); return; }
		g.question = secret::Ask(door.lock);
		g.asked = m.company;
		g.asking = true;
		this->Send(g, AskAgain{g.question});
		return;
	}
	this->Refuse(g, 0, name + " only lets in who is invited. Its players have been told that you would like to come.");
	if (g.chats.Take(1)) this->Tell(who + " would like to join your company.", m.company);
}

void Host::On(Visitor &g, BeManager &)
{
	if (!this->manager_lock.Closed()) { this->Refuse(g, 0, "Only the host can look after this game."); return; }
	if (int wait = this->TriedToo(g.address)) { this->Refuse(g, 0, "Too many wrong passwords. Try again in " + std::to_string(wait) + " seconds."); return; }
	g.question = secret::Ask(this->manager_lock);
	g.asked = MANAGER;
	g.asking = true;
	this->Send(g, AskAgain{g.question});
}

void Host::On(Visitor &g, Answered &m)
{
	if (!g.asking) return;
	g.asking = false;
	/* The company may have closed, or have another password by now. */
	const auto gate = this->book.gates.find(g.asked);
	if (g.asked != MANAGER && gate == this->book.gates.end()) { this->Refuse(g, 0, "This company does not exist."); return; }
	const secret::Lock &l = g.asked == MANAGER ? this->manager_lock : gate->second.lock;
	if (int wait = this->TriedToo(g.address)) { this->Refuse(g, 0, "Too many wrong passwords. Try again in " + std::to_string(wait) + " seconds."); return; }
	if (!secret::Opens(l, g.question, m.proof, Bound(g.asked == MANAGER ? "manager" : "company " + std::to_string(g.asked), g.bond))) {
		this->WrongPassword(g.address);
		if (g.asked == MANAGER && this->on_note) this->on_note(this->book.accounts[g.player].name + " (" + g.address + ") gave a wrong password for managers.");
		this->Refuse(g, 0, "This password is not right.");
		return;
	}
	this->tries.erase(g.address);
	if (g.asked == MANAGER) {
		g.manager = true;
		if (this->on_note) this->on_note(this->book.accounts[g.player].name + " (" + g.address + ") can look after the game now.");
		if (this->on_line) this->Send(g, OwnerSays{"You can look after this game now. To see what you can type here: server help"});
		this->Refresh();
		return;
	}
	this->Seat(g.player, g.asked);
	this->Tell(this->book.accounts[g.player].name + " now works for " + rv::ItemOf(this->world->Money()->companies, g.asked).name + ".");
}

void Host::On(Visitor &g, online::SetDoor &m)
{
	const uint8_t company = this->CompanyOf(g.player);
	auto gate = this->book.gates.find(company);
	if (!company || gate == this->book.gates.end()) { this->Refuse(g, 0, "You have no company."); return; }
	if (m.entry == Entry::Password && (!m.lock.Closed() || m.lock.rounds > secret::MOST_ROUNDS)) { this->Refuse(g, 0, "Choose a password."); return; }
	gate->second.entry = m.entry;
	gate->second.lock = m.entry == Entry::Password ? m.lock : secret::Lock{};
	this->Refresh();
}

void Host::On(Visitor &g, online::Invite &m)
{
	const uint8_t company = this->CompanyOf(g.player);
	auto gate = this->book.gates.find(company);
	if (!company || gate == this->book.gates.end() || !this->book.accounts.contains(m.player)) { this->Refuse(g, 0, "This is not possible."); return; }
	if (!m.on) { gate->second.invited.erase(m.player); return; }
	if (gate->second.invited.contains(m.player)) return;
	if (!g.chats.Take(1)) { this->Refuse(g, 0, "Not so fast. Wait a moment before you invite somebody again."); return; }
	gate->second.invited.insert(m.player);
	Chat c;
	c.to = Chat::To::Player; c.from = g.player; c.target = m.player; c.name = this->book.accounts[g.player].name;
	c.text = "You can join " + rv::ItemOf(this->world->Money()->companies, company).name + ".";
	this->Deliver(c);
}

void Host::On(Visitor &g, online::Rename &m)
{
	const std::string name = Trimmed(m.name, 32);
	for (const Person &p : this->table.people) if (p.name == name) { this->Refuse(g, 0, "Somebody already has this name."); return; }
	if (name.empty() || !g.chats.Take(1)) { this->Refuse(g, 0, "This is not possible now."); return; }
	std::string &mine = this->book.accounts[g.player].name;
	this->Tell(mine + " is now called " + name + ".");
	mine = name;
	this->Refresh();
}

void Host::On(Visitor &g, Chat &m)
{
	m.text = Trimmed(m.text, LONGEST_LIST);
	if (m.text.empty() || m.to == Chat::To::Notice) return;
	if (!g.chats.Take(1)) { this->Refuse(g, 0, "Not so fast. Wait a moment before you say more."); return; }
	if (m.to == Chat::To::Company && !this->CompanyOf(g.player)) { this->Refuse(g, 0, "You have no company."); return; }
	m.from = g.player;
	m.name = this->book.accounts[g.player].name;
	this->Deliver(m);
}

void Host::On(Visitor &g, Manage &m)
{
	if (!g.manager || m.what == Manage::What::Seat) { this->Refuse(g, 0, "Only the host can do this."); return; }
	std::string problem;
	if (!this->Look(m, &problem)) this->Refuse(g, 0, problem);
}

void Host::On(Visitor &g, OwnerLine &m)
{
	m.text = Trimmed(m.text, LONGEST_LIST);
	if (m.text.empty()) return;
	if (!this->on_line) { this->Send(g, OwnerSays{"This game takes no typed commands. The owner of a server can allow them."}); return; }
	if (!g.manager) { this->Send(g, OwnerSays{"First the password of the managers. Type: server password"}); return; }
	if (!g.lines.Take(1)) { this->Send(g, OwnerSays{"Not so fast. This line was not carried out: " + m.text}); return; }
	this->on_line(g.player, m.text);
}
void Host::Answer(uint8_t player, const std::string &text)
{
	/* A guest takes no text with an end of a line in it. */
	std::vector<std::string> lines;
	for (size_t at = 0; at <= text.size();) {
		const size_t end = std::min(text.find('\n', at), text.size());
		if (end > at) lines.push_back(ShortText(Cut(text, at, end - at), 1000));
		at = end + 1;
	}
	for (auto &[line, g] : this->guests) if (g.player == player && g.stage != Stage::Stranger && !g.over) for (const std::string &l : lines) this->Send(g, OwnerSays{l});
}
void Host::Locks(const secret::Lock &game, const secret::Lock &managers)
{
	this->lock = game;
	if (managers.rounds != this->manager_lock.rounds || !secret::Same(managers.stored, this->manager_lock.stored) || managers.salt != this->manager_lock.salt) {
		this->manager_lock = managers;
		for (auto &[line, g] : this->guests) g.manager = false;
		this->Refresh();
	}
}

/* ---------------------------------------------------------------- Commands */

std::string Host::WhyNot(const Command &c, uint8_t player, bool host) const
{
	if (const StoryCommand *s = std::get_if<StoryCommand>(&c.what)) if (const Sandbox *b = std::get_if<Sandbox>(s); b && b->what == Sandbox::What::Play && player != this->me) return "Only who gives this game can play as another company.";
	if (ForHost(c)) return host ? "" : "Only the host changes the rules of the game.";
	if (std::holds_alternative<PlaceTrain>(c.what) && this->world->Map()) return "Trains come out of a depot.";
	if (this->table.paused && !this->book.rules.build_paused) return "The game is paused.";
	const uint8_t company = this->CompanyOf(player);
	if (const EconomyCommand *e = std::get_if<EconomyCommand>(&c.what); e && std::holds_alternative<StartCompany>(*e)) {
		if (company) return "You already have a company.";
		/* Otherwise one player could take all the places, by leaving each company again. */
		if (auto a = this->book.accounts.find(player); a != this->book.accounts.end() && a->second.founded) return "You started " + rv::ItemOf(this->world->Money()->companies, a->second.founded).name + " before, and it is still there. Join it again, or ask the host to close it.";
		int people = 0;
		for (auto &[id, o] : this->world->Money()->companies) people += !o.computer;
		if (people >= this->book.rules.most_companies) return "There are as many companies as this game allows. Join one of them, or watch.";
		return "";
	}
	return company ? "" : "You are watching. Start a company or join one first.";
}

/** Does it here, and lets the others do the same. */
Result Host::Carry(const Command &command)
{
	const Result r = this->world->Do(command, this->parallel);
	this->events.push_back(command);
	const EconomyCommand *e = std::get_if<EconomyCommand>(&command.what);
	const StartCompany *start = e ? std::get_if<StartCompany>(e) : nullptr;
	if (r.ok && start && !start->computer && command.player) { this->Seat(command.player, uint8_t(r.id)); rv::ItemOf(this->book.accounts, command.player).founded = uint8_t(r.id); }
	if (const StoryCommand *s = std::get_if<StoryCommand>(&command.what); s && r.ok && command.player) if (const Sandbox *b = std::get_if<Sandbox>(s); b && b->what == Sandbox::What::Play) this->Seat(command.player, uint8_t(b->id));
	Command told = command;
	if (r.ok && start) told.company = uint8_t(r.id);
	this->Note(*this->world, told, r);
	if (e) this->SeeCompanies();
	return r;
}

Result Host::Do(Command command)
{
	command.player = this->me;
	command.company = this->CompanyOf(this->me);
	Result r;
	if (r.message = this->WhyNot(command, this->me, true); r.message.empty()) r = this->Carry(command);
	if (this->on_done) this->on_done(command, r, 0);
	return r;
}

void Host::On(Visitor &g, Please &m)
{
	if (g.stage != Stage::Playing) { this->Refuse(g, m.number, "Your world is not ready yet."); return; }
	/* The numbers go up, or the guest would wait for the wrong one. */
	if (m.number <= g.handled || (!g.queue.empty() && m.number <= g.queue.back().number)) { this->Dismiss(g, End::Nonsense); return; }
	if (g.queue.size() >= MOST_WAITING) { this->Dismiss(g, End::Nonsense, "Your game sent far too much at once.", "is gone: far too much at once."); return; }
	m.command.player = g.player;
	g.queue.push_back(std::move(m));
}

/** Everybody in turn, so that nobody with a thousand commands holds up the others. */
void Host::RunQueues()
{
	const double begin = Clock();
	for (bool any = true; any;) {
		any = false;
		std::vector<Visitor *> all;
		for (auto &[line, g] : this->guests) if (!g.over && !g.queue.empty() && g.time.left > 0) all.push_back(&g);
		for (size_t i = 0; i < all.size(); i++) {
			Visitor &g = *all[(i + this->turn) % all.size()];
			if (g.over || g.queue.empty()) continue;
			if (Clock() - begin > WORK) { this->turn++; return; }
			Please p = std::move(g.queue.front());
			g.queue.pop_front();
			p.command.company = this->CompanyOf(g.player);
			const double t = Clock();
			if (std::string no = this->WhyNot(p.command, g.player, g.manager); !no.empty()) { this->Refuse(g, p.number, no); any = true; continue; }
			g.handled = p.number;
			const Result r = this->Carry(p.command);
			g.time.left -= Clock() - t;
			if (this->on_done) this->on_done(p.command, r, 0);
			any = true;
		}
	}
	this->turn++;
}

/* ---------------------------------------------------------------- Time */

void Host::OneStep()
{
	this->world->Step(&this->parallel);
	if (Steps *s = this->events.empty() ? nullptr : std::get_if<Steps>(&this->events.back())) s->count++; else this->events.push_back(Steps{1});
	if (this->world->tick % COMPARE_EVERY == 0) { this->events.push_back(online::Compare{this->compared, this->world->Piece(this->compared)}); this->compared++; }
	this->SeeCompanies();
	this->MonthOfCompanies();
}

void Host::Flush()
{
	if (this->events.empty()) return;
	bool any = false;
	for (auto &[line, g] : this->guests) any |= !g.over && g.stage >= Stage::Copying;
	this->go++;
	if (any || this->now - this->left_at < KEPT) {
		this->log.push_back({this->go, this->now, Packed(ToGuest{Go{this->go, std::move(this->events)}})});
		const std::vector<uint8_t> &bytes = this->log.back().bytes;
		this->log_size += bytes.size();
		for (auto &[line, g] : this->guests) if (!g.over && g.stage >= Stage::Copying) this->wires.send(line, bytes);
	} else { this->log.clear(); this->log_size = 0; }
	while (!this->log.empty() && (this->now - this->log.front().at > KEPT || this->log_size > MOST_KEPT)) { this->log_size -= this->log.front().bytes.size(); this->log.pop_front(); }
	this->events.clear();
	this->sent_at = this->now;
}

/** Who waits gets a copy of the world. The game goes on meanwhile. */
void Host::ServeCopies()
{
	if (this->copying && this->copying->done) {
		for (auto &[line, g] : this->guests) if (!g.over && g.stage == Stage::Copying) {
			g.copy = this->copying->bytes;
			g.sent = g.got = 0;
			this->MoveOn(g, Stage::Loading);
			this->Send(g, online::Copy{g.copy->size(), this->copying->seal});
		}
		this->copying = nullptr;
	}
	bool waiting = false;
	for (auto &[line, g] : this->guests) waiting |= !g.over && g.stage == Stage::Waiting;
	if (waiting && !this->copying) {
		this->Carry({this->me, Settle{}, 0});
		this->Flush();
		std::shared_ptr<const Frozen> frozen = this->world->Freeze();
		for (auto &[line, g] : this->guests) if (!g.over && g.stage == Stage::Waiting) {
			if (!frozen) { this->Dismiss(g, End::World, "This world cannot be shared."); continue; }
			this->Send(g, Copying{this->world->tick, g.handled, frozen->goods ? frozen->goods->digest : 0, this->evening, this->go});
			this->MoveOn(g, Stage::Copying);
		}
		if (frozen) {
			auto job = this->copying = std::make_shared<Job>();
			this->aside([job, frozen, parallel = this->parallel] {
				auto bytes = std::make_shared<const std::vector<uint8_t>>(Pack(*frozen, SaveCard{}, 0, parallel));
				job->seal = SealOf(bytes->data(), bytes->size());
				job->bytes = std::move(bytes);
				job->done = true;
			});
		}
	}
	for (auto &[line, g] : this->guests) while (!g.over && g.stage == Stage::Loading && g.copy && uint64_t(g.sent) * PART < g.copy->size() && g.sent - g.got < PARTS_AHEAD) {
		const auto from = g.copy->begin() + long(uint64_t(g.sent) * PART);
		online::Part p;
		p.bytes.assign(from, from + long(std::min<uint64_t>(PART, g.copy->size() - uint64_t(g.sent) * PART)));
		this->Send(g, p);
		if (uint64_t(++g.sent) * PART >= g.copy->size()) g.copy = nullptr;
	}
}

/* ---------------------------------------------------------------- Files of add-ons */

Offers Host::Offered() const { Offers o; for (const AddOnFile &f : this->stock) o.files.push_back(f.note); return o; }

void Host::Give(std::vector<AddOnFile> files)
{
	if (files.empty() && this->stock.empty()) return;
	if (files.size() > MOST_FILES) files.resize(MOST_FILES);
	this->stock = std::move(files);
	const std::vector<uint8_t> bytes = Packed(ToGuest{this->Offered()});
	for (auto &[line, g] : this->guests) {
		g.fetched.clear(); g.wants.clear(); g.file_at = 0;
		if (!g.over && g.stage != Stage::Stranger) this->wires.send(line, bytes);
	}
}

void Host::On(Visitor &g, Fetch &m)
{
	if (g.stage == Stage::Stranger) return;
	for (uint32_t n : m.files) if (n < this->stock.size() && g.fetched.insert(n).second) g.wants.push_back(n);
}
void Host::On(Visitor &g, GotFiles &m) { if (m.count <= g.files_sent && m.count > g.files_got) g.files_got = m.count; }

/** Beside the game, and never while the world is on its way. */
void Host::ServeFiles()
{
	for (auto &[line, g] : this->guests) while (!g.over && g.stage == Stage::Playing && !g.wants.empty() && g.files_sent - g.files_got < FILES_AHEAD) {
		const std::vector<uint8_t> &all = *this->stock[g.wants.front()].bytes;
		const uint32_t much = uint32_t(std::min<size_t>(PART, all.size() - g.file_at));
		if (!g.files.Take(much)) break;
		FilePart p;
		p.number = g.wants.front();
		p.bytes.assign(all.begin() + g.file_at, all.begin() + g.file_at + much);
		this->Send(g, p);
		g.files_sent++;
		if ((g.file_at += much) >= all.size()) { g.wants.pop_front(); g.file_at = 0; }
	}
}

void Host::Update(double seconds)
{
	seconds = std::clamp(seconds, 0.0, 1.0);
	this->now += seconds;
	for (auto &[line, g] : this->guests) {
		if (g.over) continue;
		for (Tap *t : {&g.messages, &g.bytes, &g.chats, &g.lines, &g.time, &g.files}) t->Fill(seconds);
		if (g.stage == Stage::Stranger) { if (this->now - g.since > STRANGER) this->Dismiss(g, End::Silent, "It took too long. Try again."); continue; }
		if (this->now - g.heard > (g.stage == Stage::Playing && this->now - g.since < SETTLING ? SETTLING : SILENCE)) { this->Dismiss(g, End::Silent, "The host has not heard from you for a while.", "does not answer any more."); continue; }
		if (g.stage == Stage::Loading && this->now - std::max(g.since, g.got_at) > LOADING) { this->Dismiss(g, End::Slow, "Loading the world took too long.", "could not load the world in time."); continue; }
		if ((g.answered == g.ping && this->now - g.ping_at > 2) || this->now - g.ping_at > 6) { g.ping++; g.ping_at = this->now; this->Send(g, Ping{g.ping}); }
		if (g.stage != Stage::Playing) continue;
		const bool slow = this->world->tick > g.tick + uint64_t(SLOW_BEHIND / World::STEP * std::max(1.0, this->speed / 100.0));
		if (!slow) g.slow_since = -1;
		else if (g.slow_since < 0 || g.behind < g.nearest) { g.slow_since = this->now; g.nearest = g.behind; } // Who comes nearer is not too slow.
		else if (this->now - g.slow_since > SLOW_ENDS) this->Dismiss(g, End::Slow, "Your computer or your connection cannot keep up with this game.", "is gone: this computer or connection could not keep up.");
		else if (this->now - g.slow_since > SLOW_TOLD && this->now - g.slow_since - seconds <= SLOW_TOLD) this->Refuse(g, 0, "You are far behind the others. Close other programs, or ask for a lower speed.");
	}

	if (this->making && this->making->done) { auto job = std::move(this->making); this->making = nullptr; if (job->world) this->Change(std::move(job->world)); }
	if (const Economy *e = this->world->Money(); e && this->book.rules.again_in && e->Today().year >= this->book.rules.again_in && this->make_again && !this->making) this->Look({Manage::What::BeginAgain, 0, 0, "", {}});

	const std::string pause = this->PauseText();
	if (pause != this->table.pause_text) this->Refresh();
	this->RunQueues();
	if (pause.empty()) this->due += seconds / World::STEP * this->speed / 100.0; else this->due = std::min(this->due, 1.0);
	const double begin = Clock();
	while (this->due >= 1 && pause.empty()) {
		this->OneStep();
		this->due -= 1;
		if (this->due >= 1 && Clock() - begin > 0.05) { this->due = 0; break; } // This computer cannot do more. The game becomes slower.
	}
	if (this->book.rules.keep_every && this->now - this->kept_at > this->book.rules.keep_every * 60) this->Keep();
	this->ServeCopies();
	this->ServeFiles();

	/* Steps can wait for a moment, what people do cannot. */
	const bool something = std::any_of(this->events.begin(), this->events.end(), [](const Event &e) { return std::holds_alternative<Command>(e); });
	if (something || this->now - this->sent_at >= 0.0999) this->Flush();
	if (this->table_changed || this->now - this->table_at > 2) {
		this->Refresh();
		const std::vector<uint8_t> bytes = Packed(ToGuest{this->table});
		for (auto &[line, g] : this->guests) if (!g.over && g.stage != Stage::Stranger) this->wires.send(line, bytes);
		const Heirs heirs = this->Leaves();
		const std::vector<uint8_t> left = Packed(ToGuest{heirs});
		const uint64_t seal = SealOf(left.data(), left.size());
		for (auto &[line, g] : this->guests) if (!g.over && g.stage == Stage::Playing && g.heirs != seal) { this->wires.send(line, left); g.heirs = seal; }
		this->table_changed = false;
		this->table_at = this->now;
	}
	this->Sweep();
}

/* ---------------------------------------------------------------- What the host does */

void Host::Say(Chat chat)
{
	chat.text = Trimmed(chat.text, LONGEST_LIST);
	if (chat.text.empty()) return;
	chat.from = this->me;
	chat.name = this->me ? this->book.accounts[this->me].name : this->book.rules.name.empty() ? "Host" : this->book.rules.name; // A server that nobody plays at speaks with its own name.
	if (!this->me && chat.to != Chat::To::Player) chat.to = Chat::To::Everybody;
	this->Deliver(chat);
}

bool Host::Look(const Manage &m, std::string *problem)
{
	auto no = [&](const char *why) { if (problem) *problem = why; return false; };
	Visitor *who = nullptr;
	for (auto &[line, g] : this->guests) if (!g.over && g.player && g.player == m.who) who = &g;
	switch (m.what) {
		case Manage::What::Remove:
			if (!who) return no("This player is not here.");
			this->Dismiss(*who, End::Removed, m.text.empty() ? "The host has removed you from the game." : "The host has removed you from the game: " + m.text, "has been removed by the host.");
			return true;
		case Manage::What::Ban: {
			if (!who) return no("This player is not here.");
			this->book.banned.insert(who->address);
			this->book.accounts[who->player].key = {};
			this->Dismiss(*who, End::Banned, m.text.empty() ? "The host does not want you in this game." : "The host does not want you in this game: " + m.text, "has been banned by the host.");
			return true;
		}
		case Manage::What::LiftBan: return this->book.banned.erase(m.text) > 0 || no("This address is not on the list.");
		case Manage::What::OnlyWatch:
			if (!this->book.accounts.contains(m.who)) return no("This player is not here.");
			if (const uint8_t company = this->CompanyOf(m.who)) { this->Seat(m.who, 0); this->book.gates[company].invited.erase(m.who); }
			return true;
		case Manage::What::Seat: {
			if (!this->book.accounts.contains(m.who)) return no("This player is not here.");
			const Economy *e = this->world->Money();
			const auto c = e ? e->companies.find(uint8_t(std::clamp(m.value, 0, 255))) : decltype(e->companies.end()){};
			if (!e || c == e->companies.end()) return no("This company does not exist.");
			if (c->second.computer) return no("This company belongs to the computer.");
			if (this->CompanyOf(m.who) == c->first) return true;
			this->Seat(m.who, c->first);
			this->Tell(rv::ItemOf(this->book.accounts, m.who).name + " now works for " + c->second.name + ".");
			return true;
		}
		case Manage::What::CloseCompany: {
			const Result r = this->Carry({this->me, EconomyCommand{CloseCompany{m.who}}, 0});
			if (problem) *problem = r.message;
			return r.ok;
		}
		case Manage::What::Pause: this->paused = m.value != 0; this->Refresh(); return true;
		case Manage::What::Speed: this->speed = std::clamp(m.value, 25, 1000); this->Refresh(); return true;
		case Manage::What::Save: if (!this->on_keep) return no("Saving is not possible here."); this->Keep(); return true;
		case Manage::What::BeginAgain: {
			if (!this->make_again) return no("This is not possible here.");
			if (this->making) return true;
			auto job = this->making = std::make_shared<Job>();
			this->aside([job, make = this->make_again] { job->world = make(); job->done = true; });
			this->Tell("The game begins anew in a moment.");
			return true;
		}
		case Manage::What::Rules: {
			HouseRules r = m.rules;
			r.name = Trimmed(r.name, 60);
			if (r.name.empty()) r.name = this->book.rules.name;
			r.most_players = std::clamp(r.most_players, 1, 250);
			r.most_companies = std::clamp(r.most_companies, 1, COLOURS - 1);
			r.pause_below = std::clamp(r.pause_below, 0, r.most_players);
			r.close_unused = std::clamp(r.close_unused, 0, 1200);
			r.again_in = std::clamp(r.again_in, 0, 10000);
			r.keep_every = std::clamp(r.keep_every, 0, 1440);
			this->book.rules = r;
			this->Refresh();
			return true;
		}
		default: return no("This is not possible.");
	}
}

void Host::Password(const std::string &text, uint32_t rounds) { this->lock = text.empty() ? secret::Lock{} : secret::LockFor(text, rounds); }
void Host::ManagerPassword(const std::string &text, uint32_t rounds) { this->manager_lock = text.empty() ? secret::Lock{} : secret::LockFor(text, rounds); }

void Host::Join(uint8_t company) { if (this->me && (company == 0 || this->book.gates.contains(company))) this->Seat(this->me, company); }

void Host::SetDoor(Entry entry, const std::string &text, uint32_t rounds)
{
	auto gate = this->book.gates.find(this->CompanyOf(this->me));
	if (gate == this->book.gates.end() || (entry == Entry::Password && text.empty())) return;
	gate->second.entry = entry;
	gate->second.lock = entry == Entry::Password ? secret::LockFor(text, rounds) : secret::Lock{};
	this->Refresh();
}

void Host::Invite(uint8_t player, bool on)
{
	auto gate = this->book.gates.find(this->CompanyOf(this->me));
	if (gate == this->book.gates.end() || !this->book.accounts.contains(player)) return;
	if (on) gate->second.invited.insert(player); else gate->second.invited.erase(player);
}

void Host::Change(std::unique_ptr<World> next, const std::vector<uint8_t> &records)
{
	if (this->world && this->on_old_world) this->on_old_world();
	this->world = std::move(next);
	this->Give({});
	this->events.clear();
	this->log.clear();
	this->pasts.clear();
	this->log_size = 0;
	this->evening = secret::RandomNumber();
	this->copying = nullptr;
	this->deeds.clear();
	this->due = 0;
	this->month = -1;
	this->book.gates.clear();
	for (auto &[id, a] : this->book.accounts) a.company = a.founded = 0;
	for (auto &[line, g] : this->guests) if (!g.over && g.stage != Stage::Stranger) {
		for (const Please &p : g.queue) g.handled = p.number;
		g.queue.clear();
		g.copy = nullptr;
		g.asking = false;
		this->MoveOn(g, Stage::Waiting);
	}
	if (this->me) if (const Economy *e = this->world->Money(); e && !e->companies.empty()) this->book.accounts[this->me].company = e->companies.begin()->first;
	if (!records.empty()) this->Recall(records);
	this->SeeCompanies();
	this->Refresh();
	if (this->on_new_world) this->on_new_world();
}

void Host::Close(const std::string &text)
{
	for (auto &[line, g] : this->guests) this->Dismiss(g, End::Closed, text.empty() ? "The host has ended the game." : text);
	this->Sweep();
	this->Refresh();
}

void Host::Keep()
{
	this->kept_at = this->now;
	if (!this->on_keep) return;
	if (auto frozen = this->world->Freeze()) this->on_keep(frozen, this->Book());
}

std::string Host::AddressOf(uint8_t player) const { for (auto &[line, g] : this->guests) if (player && !g.over && g.player == player) return g.address; return ""; }

std::vector<uint8_t> Host::Book() const
{
	Saver s;
	s.version = BOOK;
	s.Number(BOOK);
	s(this->book, this->lock, this->manager_lock);
	return Sealed(std::move(s));
}

Heirs Host::Leaves() const
{
	Heirs h;
	for (auto &[id, a] : this->book.accounts) if (!secret::Same(a.key, secret::Key{})) h.list.push_back({id, a.company, a.founded, a.name, a.key, {}, {}, {}});
	/* Where they are is only for who plays here, only as long as they are here, and only when they have agreed. */
	if (this->introduces) for (auto &[line, g] : this->guests) if (!g.over && g.port) for (Heir &one : h.list) if (one.player == g.player) {
		one.address = (g.address.find(':') == std::string::npos ? g.address : "[" + g.address + "]") + ":" + std::to_string(g.port);
		one.mark = g.mark; one.way = g.way;
	}
	return h;
}

void Host::Tried(uint8_t player, bool open) { for (auto &[line, g] : this->guests) if (!g.over && g.player == player) g.way = open ? Heir::Way::Open : Heir::Way::Shut; }

std::vector<uint8_t> Host::BookOf(const Heirs &heirs, uint8_t me, const HouseRules &rules, uint64_t game)
{
	Records r;
	r.rules = rules;
	r.game = game;
	for (const Heir &h : heirs.list) {
		Account &a = r.accounts[h.player == me ? 1 : h.player == 1 ? me : h.player];
		a.name = h.name; a.company = h.company; a.founded = h.founded; a.key = h.key;
	}
	Saver s;
	s.version = BOOK;
	s.Number(BOOK);
	const secret::Lock none;               // The passwords stay with the first host.
	s(std::as_const(r), none, none);
	return Sealed(std::move(s));
}

bool Host::Recall(const std::vector<uint8_t> &bytes)
{
	std::vector<uint8_t> inside;
	if (!Unseal(bytes, inside)) return false;
	Loader l(inside);
	l.Number(l.version);
	Records r;
	secret::Lock a, b;
	l(r, a, b);
	if (!l.Good() || !l.AtEnd() || l.version != BOOK) return false;
	/* Who is here now stays, and gets the company that the book knows only by coming in again. */
	for (auto &[id, account] : this->book.accounts) {
		bool here = id == this->me;
		for (auto &[line, g] : this->guests) here |= !g.over && g.player == id;
		if (!here) continue;
		const Account old = id == this->me && r.accounts.contains(id) ? r.accounts[id] : Account{};
		r.accounts[id] = account;
		r.accounts[id].company = old.company;
		if (id == this->me) { r.accounts[id].founded = old.founded; r.accounts[id].key = old.key; }
	}
	this->book = std::move(r);
	this->lock = a;
	this->manager_lock = b;
	this->SeeCompanies();
	this->Refresh();
	return true;
}

} // namespace rv::online

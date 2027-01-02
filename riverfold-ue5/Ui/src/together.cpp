// Riverfold: playing together, without its windows: those are in play.cpp.
#include "rvui/together.h"
#include "rvui/style.h"
#include "rv/save.h"
#include "rv/safe.h"
#include <algorithm>
#include <tuple>

namespace rvui {

using namespace rv;
namespace on = rv::online;

/** Eight letters that are easy to tell apart. */
static std::string MadeWord()
{
	std::string out;
	for (uint64_t n = rv::secret::RandomNumber(); out.size() < 8; n >>= 5) out += "23456789abcdefghjkmnpqrstuvwxyz2"[n & 31];
	return out;
}
/** Nobody answered there at all. Otherwise somebody did, and the sentence of the line says what was wrong. */
static bool NobodyThere(const std::string &why) { return why != on::Wire::OTHER && !why.starts_with("What answers") && !why.starts_with("The line was disturbed"); }
/** Through the relay a line that stays silent says nothing of the other side: perhaps they have not found each other yet. */
static bool MaySeek(const std::string &why) { return NobodyThere(why) || why.starts_with("What answers there says nothing"); }

/** The name of the host at the relay, when one of these addresses is that. */
static std::string RelayIn(const std::string &addresses) { for (const std::string &a : on::Addresses(addresses)) if (std::string name = on::RelayOf(a); !name.empty()) return name; return ""; }

/** Who comes in through the relay has an address of this computer itself (Bridge). */
static bool ThroughRelay(const std::string &address)
{
#ifdef __APPLE__
	return address == "127.0.0.1"; // shortcut: a second game on the same Mac looks the same.
#else
	return address.starts_with("127.") && address != "127.0.0.1";
#endif
}

static constexpr double SEEKING = 60;      ///< Seconds that the relay gets for a first call. Two homes may find each other long after one line has given up, which is after 10 seconds.
static constexpr double COMING_BACK = 300; ///< Seconds that a guest tries by itself. A host whose computer stopped can be back by then.

Together::Together(std::string version, Parallel parallel) : version(std::move(version)), parallel(std::move(parallel)) {}
Together::~Together()
{
	if (this->guest) this->guest->Leave();
	if (this->host && this->open) this->host->Close();
	for (Work &w : this->works) w.thread.join(); // They use nothing of this, but the program may not end before them.
}

on::Aside Together::Aside()
{
	return [this](rv::SafeFunction<void()> work) {
		auto over = std::make_shared<std::atomic<bool>>(false);
		this->works.push_back({std::thread([work = std::move(work), over] { work(); *over = true; }), over}); // throws: no, only when the computer has no room for one more thread, as with memory.
	};
}

void Together::Hear(const on::Chat &c)
{
	this->chat.push_back(c);
	if (this->chat.size() > 300) this->chat.pop_front();
	if (c.to != on::Chat::To::Notice && c.from != this->Player()) this->unread++;
	if (this->said) this->said(c);
}

/* ---------------------------------------------------------------- The world */

void Together::Begin(std::unique_ptr<World> world, uint8_t company, const std::vector<uint8_t> &book)
{
	if (this->guest) { this->guest->Leave(); this->wire.Close(this->line); this->guest = nullptr; this->inside = this->following = false; this->away = 0; }
	this->expected.clear();
	this->waiting.reset();
	if (this->host && this->open) {
		this->host->Change(std::move(world), book);
		this->host->Join(company);
		this->Stock();
		this->SeeLacking(true);
		if (this->fresh) this->fresh();
		return;
	}
	this->host = std::make_unique<on::Host>(std::move(world), this->version, this->wishes.name, on::Host::Wires{[this](uint32_t l, std::vector<uint8_t> b) { this->wire.Send(l, std::move(b)); }, [this](uint32_t l) { this->wire.Close(l); }}, this->parallel, this->Aside());
	if (!book.empty() && !this->host->Recall(book)) this->Tell("The list of players of this game is damaged, or from an older version. The world is fine, but everybody comes in as a new player.");
	this->host->Join(company);
	this->host->on_done = [this](const Command &c, const Result &r, uint32_t) { if (this->done) this->done(c, r, c.player == this->host->Me()); };
	this->host->on_old_world = [this] { if (this->leaving) this->leaving(); };
	this->host->on_chat = [this](const on::Chat &c) { this->Hear(c); };
	this->host->on_keep = [this](std::shared_ptr<const Frozen> f, std::vector<uint8_t> b) { if (this->keep) this->keep(std::move(f), std::move(b)); };
	this->chat.clear();
	this->unread = 0;
	this->problem.clear();
	this->SeeLacking(true);
	if (this->fresh) this->fresh();
}

const on::Party *Together::Who() const { if (this->inside) return this->guest.get(); return this->host.get(); }
const World *Together::Now() const { return this->inside ? static_cast<const on::Guest &>(*this->guest).Now() : this->host ? &static_cast<const on::Host &>(*this->host).Now() : nullptr; }
World *Together::Now() { return this->inside ? this->guest->Now() : this->host ? &this->host->Now() : nullptr; }
double Together::Between() const { const on::Party *p = this->Who(); return p ? p->Between() : 0; }
uint8_t Together::Company() const { const on::Party *p = this->Who(); return p ? p->Company() : 0; }
uint8_t Together::Player() const { const on::Party *p = this->Who(); return p ? p->Me() : 0; }
const std::deque<on::Please> &Together::Hoped() const { static const std::deque<on::Please> none; return this->inside && !this->over ? this->guest->Hoped() : none; }
bool Together::Rules() const { const on::Party *p = this->Who(); const on::Person *me = p ? p->Find(p->Me()) : nullptr; return me && (me->host || me->manager); }

Together::Answer Together::Do(const Command &command)
{
	Answer a;
	if (this->inside) {
		if (this->away <= 0 && this->guest->Stands() == on::Guest::State::Ended) { a.result.message = "You are no longer in this game."; return a; }
		if (this->away > 0 && (this->guest->Stands() < on::Guest::State::Waiting || this->guest->Stands() == on::Guest::State::Ended)) { a.result.message = "There is no connection with the host at this moment."; return a; }
		a.sent = true;
		a.number = this->guest->Do(command);
	} else if (this->host) a.result = this->host->Do(command);
	else a.result.message = "There is no game.";
	return a;
}

std::string Together::Look(const on::Manage &what)
{
	if (this->inside) { this->guest->Look(what); return ""; }
	std::string no;
	if (!this->host) return "There is no game.";
	if (const on::Person *p = this->host->Find(what.who); p && what.what == on::Manage::What::Ban) this->barred[this->host->AddressOf(what.who)] = p->name;
	return this->host->Look(what, &no) ? "" : no;
}
void Together::Pause(bool on) { this->Look({on::Manage::What::Pause, 0, on ? 1 : 0, "", {}}); }
void Together::Speed(int per_cent) { this->Look({on::Manage::What::Speed, 0, std::clamp(per_cent, 25, 1000), "", {}}); }
bool Together::Paused() const { const on::Party *p = this->Who(); return p && p->Room().paused; }
int Together::Speed() const { const on::Party *p = this->Who(); return p ? p->Room().speed : 100; }
void Together::Save() { if (this->host && !this->inside && this->keep) if (auto f = this->host->Now().Freeze()) this->keep(f, this->host->Book()); }

/** The world of somebody else is there. */
void Together::Arrive()
{
	this->waiting.reset();
	if (!this->inside) {
		this->Save();
		this->host = nullptr;
		this->inside = true;
		this->chat.clear();
		this->unread = 0;
	}
	this->SeeLacking(false);
	if (uint64_t size = 0; !this->Missing(size).empty()) this->Tell("This game has add-ons with pictures or sounds that you do not have. You can get them in \"Play together\".");
	if (this->fresh) this->fresh();
}

void Together::End()
{
	this->Leave();
	this->Shut();
	this->waiting.reset();
	this->Save();
	this->host = nullptr;
	this->lacking.clear();
	if (this->fresh) this->fresh();
}

/* ---------------------------------------------------------------- Add-ons */

/** The world that comes has other add-ons, so the own one cannot stay beside it. */
void Together::MakeRoom()
{
	if (this->host) {
		if (auto f = this->host->Now().Freeze()) {
			const uint8_t company = this->host->Company();
			std::vector<uint8_t> book = this->host->Book();
			this->waiting = Packed{Pack(*f, {}, company, this->parallel), book, company};
			if (this->keep) this->keep(f, std::move(book));
		}
		this->host = nullptr;
	}
	if (this->fresh) this->fresh();
}

/** Joining failed after that: the own world comes back. */
void Together::Return()
{
	if (!this->waiting || this->guest || !this->works.empty()) return; // The other world may still be loading.
	const Packed was = std::move(*this->waiting);
	this->waiting.reset();
	std::string no;
	const std::string why = this->problem;
	if (auto world = Unpack(was.bytes, this->parallel, no)) { this->Begin(std::move(world), was.company, was.book); this->problem = why; }
	else this->Tell("Your own game could not come back. Load it again. " + no);
}

/** What the host can give to guests. */
void Together::Stock()
{
	this->stocking = nullptr;
	if (!this->open || this->shelf.empty() || Goods().used.empty()) return;
	this->stocking = std::make_shared<Loading>();
	this->Aside()([job = this->stocking, root = this->shelf, used = Goods().used] { job->stock = StockOf(root, used, job->left); job->over = true; });
}

void Together::SeeLacking(bool tell)
{
	this->lacking = this->shelf.empty() ? std::vector<LackingAddOn>() : Lacking(this->shelf, Goods().used);
	if (tell) for (const LackingAddOn &l : this->lacking) this->Tell(l.Text());
}

std::vector<uint32_t> Together::Missing(uint64_t &size) const
{
	std::vector<uint32_t> out;
	size = 0;
	if (!this->inside || this->shelf.empty()) return out;
	const auto &all = this->guest->Offered();
	for (size_t i = 0; i < all.size(); i++) for (const LackingAddOn &l : this->lacking) if (l.key == all[i].addon && std::binary_search(l.paths.begin(), l.paths.end(), all[i].path)) { out.push_back(uint32_t(i)); size += all[i].size; }
	return out;
}

/** The player has agreed. */
std::string Together::Take()
{
	uint64_t size = 0;
	const std::vector<uint32_t> all = this->Missing(size);
	if (all.empty()) return "There is nothing to get.";
	this->still.clear();
	for (uint32_t n : all) this->still[this->guest->Offered()[n].addon]++;
	this->guest->Fetch(all);
	return "";
}

void Together::Took(const FileNote &note, std::vector<uint8_t> bytes)
{
	std::string text;
	const Catalog &goods = Goods();
	for (size_t i = 0; i < goods.addons.size(); i++) if (goods.addons[i].key == note.addon) text = goods.used[i].text;
	auto job = std::make_shared<Loading>();
	job->addon = note.addon;
	this->storing.push_back(job);
	/* One after the other: the first one makes the folder. */
	std::shared_ptr<Loading> before = this->storing.size() > 1 ? this->storing[this->storing.size() - 2] : nullptr;
	this->Aside()([job, before, root = this->shelf, text = std::move(text), note, bytes = std::move(bytes)] {
		while (before && !before->over) std::this_thread::sleep_for(std::chrono::milliseconds(2));
		job->problem = PutFile(root, text, note, bytes);
		job->over = true;
	});
}

void Together::Update(double seconds)
{
	if (const int32_t every = std::clamp(this->save_every, 0, 1440); this->host && !this->inside && this->host->Room().rules.keep_every != every) {
		on::HouseRules rules = this->host->Room().rules;
		rules.keep_every = every;
		std::string no;
		this->host->Look({on::Manage::What::Rules, 0, 0, "", rules}, &no);
	}
	for (auto w = this->works.begin(); w != this->works.end();) if (*w->over) { w->thread.join(); w = this->works.erase(w); } else ++w;

	this->wire.Poll({
		[this](uint32_t l, std::string who) { if (l == this->echo) { this->echoed = true; this->wire.Close(l); return; }
			if (this->open && l != this->trying && (!on::AtHome(who) || (this->Relays() && ThroughRelay(who))) && !this->router.Now().four.starts_with(who + ":")) this->came = true;
			if (l == this->trying) { this->host->Tried(this->tried, true); this->wire.Close(l); this->trying = 0; } else if (l != this->line && this->host && this->open && (who == "127.0.0.1" || this->door.Lets(who))) this->host->Connected(l, std::move(who), this->wire.Bond(l)); else if (l != this->line) this->wire.Close(l);
			else if (this->guest) { this->guest->Bond(this->wire.Bond(l)); this->mark = this->wire.MarkOf(l); } },
		[this](uint32_t l, const uint8_t *b, size_t n) { if (l == this->line) { if (this->guest) this->guest->Received(b, n); } else if (this->host) this->host->Received(l, b, n); },
		[this](uint32_t l, std::string why) {
			if (l == this->echo) return;
			if (l == this->trying) { this->host->Tried(this->tried, false); this->trying = 0; return; }
			if (l != this->line) { if (this->host) this->host->Gone(l); return; }
			if (this->CallByRelay(why)) return;
			const bool sought = this->ByRelay();
			if (this->guest && !this->inside && this->guest->Stands() == on::Guest::State::Connecting) this->problem = why != on::Wire::OTHER || this->invited ? why : "Another computer answers there than the last time. If you trust it, forget this game under \"Where you have been\", and join again."; // It never began, so the line knows best.
			if (this->guest && !this->inside && this->guest->Stands() == on::Guest::State::Connecting && !on::AtHome(this->address) && NobodyThere(why)) this->problem = std::count(this->address.begin(), this->address.end(), ':') > 1 && this->address.find(',') == std::string::npos && !on::IsPublic(on::OwnAddress(true)) ? "This invitation only works with a new kind of internet address (IPv6), and your home has none. Open a game yourself, and let your friend join you."
				: "Your friend's computer cannot be reached. Ask whether the game is still open there, and what it says about the router. If it lets nobody in, open a game yourself, and let your friend join you. In one home together? Then the game stands under \"Games at home\".";
			if (sought && MaySeek(why)) this->problem = this->strange ? "This game could not be reached. Perhaps it has just closed. Choose another one." : "Your friend could not be reached, also not through Epic's relay. Ask whether the game is still open there, and whether Epic's relay is switched on. Otherwise open a game yourself, and let your friend join you.";
			if (this->guest) this->guest->Gone();
		}});

	if (this->stocking && this->stocking->over) {
		const auto job = std::move(this->stocking);
		this->stocking = nullptr;
		if (this->host && this->open) this->host->Give(std::move(job->stock));
		for (size_t i = 0; i < job->left.size() && i < 3; i++) this->Tell("Guests do not get a file of an add-on. " + job->left[i]);
	}
	while (!this->storing.empty() && this->storing.front()->over) {
		const auto job = this->storing.front();
		this->storing.erase(this->storing.begin());
		if (!job->problem.empty()) this->Tell(job->problem);
		if (auto s = this->still.find(job->addon); s != this->still.end() && --s->second <= 0) {
			this->still.erase(s);
			this->SeeLacking(false);
			if (this->files) this->files(job->addon);
		}
	}
	if (this->bridge && (this->wishes.relay || this->ending > 0)) this->bridge->Update();
	this->ending = std::max(0.0, this->ending - seconds);
	if (this->relayed && this->ByRelay()) this->sought += seconds;
	if (this->relaying < 0) this->relaying = this->relaying + seconds < 0 ? this->relaying + seconds : 0.001;
	else if (this->relaying > 0 && this->guest) {
		const std::string name = RelayIn(this->address), no = this->bridge->Problem();
		this->relaying += seconds;
		if (!this->bridge->Own().empty()) { this->relaying = 0; this->relayed = true; this->line = this->wire.Dial(this->bridge->Reach(name), this->must); }
		else if (!no.empty() || this->relaying > 20) { this->relaying = 0; this->problem = no.empty() ? "Epic's relay does not answer. Try again later." : no; this->guest->Gone(); }
	}
	this->Return();
	auto agreed = [&] { return !this->strange && std::count(this->wishes.agreed.begin(), this->wishes.agreed.end(), this->guest->Game()) > 0; };
	if (this->guest) {
		/* Before the first line is there no host can be silent, and Wire says when nobody is found. Else the guest gives up after 15 seconds, also when it only waits for the relay or for the third address. */
		if (this->inside || !this->mark.empty()) this->guest->Update(seconds);
		/* Who goes on as the next host outside needs an open router too. Nobody hears where that is before the router has answered. */
		const bool found = this->Found() && this->guest->Stands() != on::Guest::State::Ended;
		if (found != this->hearing && !on::AtHome(this->address)) { if (found) this->router.Ask(uint16_t(this->wishes.port), this->pretended); else this->router.Stop(); }
		const on::Router::Answer way = this->router.Now();
		uint16_t port = this->Found() && way.state != on::Router::State::Asking ? uint16_t(this->wishes.port) : uint16_t(0);
		if (std::string host; port && way.state == on::Router::State::Open) on::ReadAddress(way.four, host, port);
		/* As long as the host is there it can try whether a call comes through. Nobody gets in: Poll() closes each such line. */
		if (found != this->hearing) { this->hearing = found; if (found) this->wire.Listen(uint16_t(this->wishes.port)); else this->wire.Deaf(); }
		if (port != this->guest->FoundAt()) {
			secret::Key mark{};
			if (const std::string own = this->wire.Mark(); own.size() == mark.size()) std::copy(own.begin(), own.end(), mark.begin());
			this->guest->BeFound(port, mark);
		}
		if (this->inside || this->guest->Now()) {
			Known one{this->address, this->guest->Room().rules.name, {}, this->given, this->strange};
			if (this->mark.size() == one.seen.size()) std::copy(this->mark.begin(), this->mark.end(), one.seen.begin());
			this->Remember(one);
		}
		/* A new line is there sooner than the old one, which asks more and more rarely. */
		if (this->inside && this->guest->Silent() > 8 && (this->guest->Stands() == on::Guest::State::Playing || this->guest->Stands() == on::Guest::State::CatchingUp)) this->guest->Gone();
		const on::Guest::State stands = this->guest->Stands();
		if (this->inside && stands != on::Guest::State::Ended && stands >= on::Guest::State::CatchingUp) {
			this->away = 0;
			if (this->following) for (const on::Person &p : this->guest->People()) if (p.host) this->Tell("The game goes on. The host is now " + p.name + ".");
			this->following = false;
		}
		if (!this->over && this->inside && stands == on::Guest::State::Ended && (this->guest->Why() == on::End::Lost || this->guest->Why() == on::End::Silent) && this->away < COMING_BACK) {
			if (this->away <= 0) { this->away = 0.001; this->knock = 0; this->Tell("The connection is broken. The game comes back by itself as soon as it can."); }
			if (this->following) this->knock = std::min(this->knock, 1.0); // The next one.
		} else if (const on::End why = this->guest->Why(); !this->over && this->inside && !this->following && agreed() && stands == on::Guest::State::Ended && (why == on::End::Lost || why == on::End::Silent || why == on::End::Closed)) {
			this->Follow();
		} else if (!this->over && stands == on::Guest::State::Ended) {
			if (this->following) {
				this->following = false;
				this->address = this->places[0].address; this->mark = this->places[0].mark;
				if (why == on::End::Lost || why == on::End::Silent) this->problem = "None of the others could be reached for five minutes. Perhaps nobody goes on, or the router of who does lets nobody in. You can go on as the host yourself.";
			}
			this->over = true;
			this->away = 0;
			this->wire.Close(this->line);
			this->lost = this->guest->Why() == on::End::Lost || this->guest->Why() == on::End::Silent || this->guest->Why() == on::End::Slow || this->guest->Why() == on::End::Differs;
			if (this->problem.empty()) this->problem = this->guest->Text();
			this->Tell(this->problem);
			/* Without a world there is nothing to look at, and one's own game goes on. */
			if (!this->inside) this->guest = nullptr;
		}
	}
	if (this->away > 0) {
		this->away += seconds;
		if ((this->knock -= seconds) <= 0 && this->guest->Stands() == on::Guest::State::Connecting) this->guest->Gone(); // A line that asked while the cable was out takes long to ask again.
		if (this->knock <= 0 && this->guest->Stands() == on::Guest::State::Ended && this->away < COMING_BACK) {
			if (!this->following && this->away > 20 && agreed()) this->Follow(); else this->ComeBack(); // Following asks the host of before too.
		}
	}
	if (this->host && this->open) this->opened += seconds;
	if (this->open && this->far && !this->public_game && !this->echo) if (const on::Router::Answer way = this->router.Now(); way.state == on::Router::State::Open) this->echo = this->wire.Dial(way.four, this->wire.Mark());
	/* One after the other. The mark says that it is this player, and not another computer behind the same router. */
	if (this->host && this->open && !this->trying) for (const on::Heir &h : this->host->Leaves().list) if (!h.address.empty() && h.way == on::Heir::Way::Untried) { this->tried = h.player; this->trying = this->wire.Dial(h.address, std::string(h.mark.begin(), h.mark.end())); break; }
	/* While somebody asks to come in elsewhere, the own world waits. */
	if (this->host && !this->guest) this->host->Update(this->hold && !this->open ? 0 : seconds);
	if (this->open && this->host && this->beacon) this->beacon->Update(this->Card());
	/* Epic takes 30 changes in a minute. Now and then it is written again, in case the service has lost it. */
	this->posted_at += seconds;
	if (this->open && this->host && this->listed && !this->bridge->Own().empty()) if (const on::Notice now = this->Card(); this->posted_at > 300 || (this->posted_at > 5 && !(now == this->posted))) { this->posted = now; this->posted_at = 0; this->board->Show(&now); }
	/* Looks around only while the window is open: Make says so. */
	if (this->following) this->looking = 3;
	if ((this->looking -= seconds) > 0) {
		if ((this->asked += seconds) > 2) { this->asked = 0; this->finder.Look(); if (this->wishes.port != on::PORT) this->finder.Look(uint16_t(this->wishes.port)); }
		this->finder.Update(seconds);
		if (this->browsing && this->Relays() && !this->bridge->Own().empty() && (this->browse -= seconds) <= 0) { this->browse = 15; this->board->Look(); }
	}
}

/* ---------------------------------------------------------------- Others */

Together::Role Together::Is() const
{
	if (this->inside) return Role::Guest;
	if (this->guest) return Role::Joining;
	return !this->host ? Role::Nothing : this->open ? Role::Open : Role::Alone;
}

void Together::MakeLock()
{
	if (this->wishes.word.empty()) { this->wishes.word = MadeWord(); this->locking = nullptr; }
	if (this->locking) return;
	this->locking = std::make_shared<Locking>();
	this->Aside()([job = this->locking, word = this->wishes.word] { job->lock = rv::secret::LockFor(word); job->over = true; });
}

on::Notice Together::Card() const
{
	const World &w = this->host->Now();
	std::string map = w.Map() ? std::to_string(w.Map()->Choices().width) + " km" : "";
	if (w.Money()) map += (map.empty() ? "" : ", ") + std::to_string(w.Money()->Today().year);
	return {this->host->Room().rules.name, this->version, map, int32_t(this->host->People().size()), this->host->Room().rules.most_players, this->guarded || !this->password.empty(), this->wire.Port(), ""};
}

/** Strangers wrote this, so nothing in it is trusted. */
std::vector<on::Notice> Together::Publics() const
{
	std::vector<on::Notice> all;
	for (on::Notice n : this->board->Found()) {
		if (on::RelayOf(n.address).empty() || n.address == this->bridge->Own()) continue;
		n.name = ShortText(n.name, 60); n.map = ShortText(n.map, 40); n.version = ShortText(n.version, 60);
		if (n.name.find_first_not_of(' ') == std::string::npos) n.name = "Riverfold";
		n.most = std::clamp(n.most, 1, 250); n.players = std::clamp(n.players, 0, n.most);
		all.push_back(std::move(n));
	}
	auto order = [this](const on::Notice &n) { return std::tuple(n.version != this->version, n.players >= n.most, -n.players); };
	std::sort(all.begin(), all.end(), [&](const on::Notice &a, const on::Notice &b) { return std::tuple(order(a), a.name, a.address) < std::tuple(order(b), b.name, b.address); });
	return all;
}

void Together::BeginRelay()
{
	if (this->board) this->board->Cover(this->wishes.met);
	this->bridge->Begin();
}

std::string Together::OpenToAll()
{
	if (!this->board) return "This version of the game has no public list.";
	if (this->open) return "Close the game for others first.";
	const bool relay = this->wishes.relay, met = this->wishes.met;
	this->wishes.relay = this->wishes.met = this->public_game = true;
	if (std::string no = this->Open(true, false); !no.empty()) { this->wishes.relay = relay; this->wishes.met = met; this->public_game = false; return no; }
	return this->List(true);
}

std::string Together::List(bool on)
{
	if (!this->board || (on && !this->public_game)) return "";
	this->listed = on;
	this->posted_at = 300; // At once.
	this->posted = {};
	if (!on) this->board->Show(nullptr);
	return "";
}

std::string Together::Meet(const std::string &address)
{
	if (this->open) return "Your own game is open to others. Close it for them first.";
	this->wishes.relay = this->wishes.met = true;
	const std::string no = this->Join(address);
	this->strange = no.empty();
	return no;
}

std::string Together::Open(bool far, bool guarded)
{
	if (this->guest || !this->host) return "Start or load a game of your own first.";
	if (this->open) return "";
	this->wire.Own(this->wishes.own);
	if (std::string no = this->wire.Listen(uint16_t(std::clamp(this->wishes.port, 1, 65535))); !no.empty()) return no;
	this->far = far;
	this->guarded = far && guarded && this->password.empty();
	this->came = this->echoed = false;
	this->echo = 0;
	if (far && !this->public_game) this->router.Ask(this->wire.Port(), this->pretended);
	if (far && this->Relays()) { this->BeginRelay(); this->bridge->Host(this->wire.Port()); }
	this->host->introduces = !this->public_game;
	if (this->guarded) this->MakeLock();
	if (this->guarded && this->locking->over) this->host->Password(this->locking->lock);
	else this->host->Password(this->guarded ? this->wishes.word : this->password);
	this->host->Own(this->wishes.own);
	on::HouseRules rules = this->host->Room().rules;
	rules.name = this->wishes.game; rules.most_players = this->wishes.most; rules.open_companies = this->wishes.open_companies;
	std::string no;
	if (!this->host->Look({on::Manage::What::Rules, 0, 0, "", rules}, &no)) { this->wire.Deaf(); this->router.Stop(); return no; }
	this->beacon = std::make_unique<on::Beacon>();
	if (!this->beacon->Begin(this->wire.Port()).empty()) this->beacon = nullptr; // They can still come with the address.
	this->open = true;
	this->Stock();
	return "";
}

void Together::Shut()
{
	if (!this->open) return;
	if (this->listed) this->List(false);
	this->open = this->public_game = false;
	this->stocking = nullptr;
	if (this->trying) this->wire.Close(this->trying);
	this->trying = 0;
	this->wire.Deaf();
	this->router.Stop();
	if (this->bridge) this->bridge->Host(0);
	this->beacon = nullptr;
	if (this->host) { this->host->Close(); this->host->Give({}); }
}

std::string Together::Invitation() const
{
	if (!this->open) return "";
	if (this->public_game) { const std::string own = this->bridge->Own(); return own.empty() ? "" : on::Invitation(own + ", " + own, this->wire.Mark()); } // Twice: a public game. Join knows that.
	std::string at = this->wishes.outside, host;
	uint16_t port = 0;
	if (at.empty() && this->far) {
		const on::Router::Answer way = this->router.Now();
		const bool six = way.six_open && way.state != on::Router::State::Open; // The surest one first.
		at = six ? way.six : way.four;
		if (const std::string &other = six ? way.four : way.six; !other.empty()) at += (at.empty() ? "" : ", ") + other;
		if (const std::string own = this->Relays() ? this->bridge->Own() : ""; !own.empty()) at += (at.empty() ? "" : ", ") + own;
		return at.empty() ? "" : on::Invitation(at, this->wire.Mark(), this->guarded ? this->wishes.word : "");
	}
	if (at.empty()) at = on::OwnAddress();
	if (!on::ReadAddress(at, host, port)) return "";
	/* An address without a port: the one that is open here. */
	if (port == on::PORT && this->wire.Port() != on::PORT && !at.ends_with(":" + std::to_string(on::PORT))) at = (host.find(':') != std::string::npos ? "[" + host + "]" : host) + ":" + std::to_string(this->wire.Port());
	return on::Invitation(at, this->wire.Mark(), this->guarded ? this->wishes.word : "");
}

void Together::Call(const std::string &must)
{
	std::string direct;
	for (const std::string &a : on::Addresses(this->address)) if (on::RelayOf(a).empty()) direct += (direct.empty() ? "" : ",") + a;
	this->must = must;
	this->line = 0;
	this->relaying = 0;
	if (this->Relays() && !RelayIn(this->address).empty() && (this->relayed || direct.empty())) { this->BeginRelay(); this->relaying = 0.001; }
	else this->line = this->wire.Dial(this->address, must);
}

bool Together::CallByRelay(const std::string &why)
{
	/* The service goes on looking for the other home while a new line follows an old one at once: Bridge forgets somebody only after 5 seconds without one. */
	if (this->ByRelay() && this->relayed && this->sought < SEEKING && MaySeek(why)) { this->line = 0; this->relaying = -1; return true; }
	if (!this->guest || this->guest->Stands() != on::Guest::State::Connecting || this->relayed || !this->Relays() || RelayIn(this->address).empty() || !NobodyThere(why)) return false;
	this->BeginRelay();
	this->line = 0;
	this->relaying = 0.001;
	return true;
}

std::string Together::UseRelay(bool on)
{
	this->wishes.relay = on;
	if (!this->bridge || !this->open || !this->far) return "";
	if (on) this->BeginRelay();
	else {
		const std::vector<on::Person> all = this->host->People();
		for (const on::Person &p : all) if (ThroughRelay(this->host->AddressOf(p.id))) this->Look({on::Manage::What::Remove, p.id, 0, "Epic's relay is switched off.", {}});
		this->ending = 5;
	}
	this->bridge->Host(on ? this->wire.Port() : uint16_t(0));
	return "";
}

std::string Together::Join(const std::string &text)
{
	if (this->open) return "Your own game is open to others. Close it for them first.";
	std::string where = text, must;
	this->given.clear();
	this->invited = on::ReadInvitation(text, where, must, &this->given);
	if (!this->invited && on::Addresses(where).empty()) return "This is no invitation, and no address either. An invitation begins with RF. An address looks like 192.168.1.20 or name.example:28470.";
	const std::vector<std::string> ways = on::Addresses(where);
	const bool open = this->invited && ways.size() == 2 && !on::RelayOf(ways[0]).empty() && on::RelayOf(ways[0]) == on::RelayOf(ways[1]);
	if (open) { where = ways[0]; this->wishes.met = true; } // As from the list: covered from the first packet on.
	if (this->guest) { this->guest->Leave(); this->wire.Close(this->line); }
	if (this->inside) { this->inside = false; this->guest = nullptr; if (this->fresh) this->fresh(); }
	this->address = this->wishes.address = where;
	this->called = text;
	this->problem.clear();
	this->lost = this->over = this->following = false;
	this->away = 0;
	this->wire.Own(this->wishes.own);
	/* At home an address often goes to another computer. Outside, somebody else there is a reason to stop. */
	this->strange = open;
	for (const Known &k : this->wishes.known) if (k.address == where && !this->invited) { this->given = k.word; this->strange = k.open; if (!on::AtHome(where)) must = k.Mark(); }
	this->mark.clear();
	this->relayed = false;
	this->sought = 0;
	this->Call(must);
	this->guest = std::make_unique<on::Guest>(this->version, this->wishes.name, [this](std::vector<uint8_t> b) { this->wire.Send(this->line, std::move(b)); }, this->parallel, this->Aside(), this->wishes.own);
	this->guest->Password(this->given);
	this->guest->on_done = [this](const Command &c, const Result &r, uint32_t number) {
		if (this->done) this->done(c, r, number != 0);
		if (number && this->answered) this->answered(number, r);
	};
	this->guest->on_refused = [this](uint32_t number, const std::string &why) {
		this->Tell(why);
		if (number && this->answered) { Result no; no.message = why; this->answered(number, no); }
	};
	this->guest->on_old_world = [this] { if (this->leaving) this->leaving(); };
	this->guest->on_chat = [this](const on::Chat &c) { this->Hear(c); };
	this->guest->on_answer = [this](const std::string &text) { if (this->server_said) this->server_said(text); };
	this->guest->on_new_world = [this] { this->Arrive(); };
	this->guest->on_offers = [this] { if (uint64_t size = 0; !this->Missing(size).empty()) this->Tell("The host offers pictures and sounds of add-ons that you do not have. You can get them in \"Play together\"."); };
	this->guest->on_room = [this] { this->MakeRoom(); };
	this->guest->on_file = [this](const FileNote &note, std::vector<uint8_t> b) { this->Took(note, std::move(b)); };
	return "";
}

/** To the game whose last world is still here. That world stays until the next one has come, so that "Go on alone" is possible all the time. */
std::string Together::ComeBack()
{
	if (!this->inside) return this->Join(this->address);
	this->problem.clear();
	this->over = this->lost = false;
	this->away = std::max(this->away, 0.001);
	this->knock = 4;
	this->wire.Close(this->line);
	if (this->following) {
		/* Also who opened a game at home: behind one router the address that the last host saw leads nowhere. Another game sends the guest away. */
		std::vector<Place> all = this->places;
		for (const on::Notice &n : this->finder.Found()) if (n.version == this->version) all.push_back({n.name, n.address, ""});
		const Place &next = all[this->turn++ % all.size()];
		this->address = next.address; this->mark = next.mark;
	}
	this->Call(this->mark); // Only the same host.
	if (this->relaying > 0) this->knock = 15; // Finding each other through the relay takes longer.
	this->guest->Again(this->following);
	return "";
}

static void KeepGame(std::vector<uint64_t> &list, uint64_t game)
{
	std::erase(list, game);
	list.insert(list.begin(), game);
	if (list.size() > 50) list.resize(50);
}

std::string Together::BeFound(bool on)
{
	if (!this->inside) return "";
	if (on) KeepGame(this->wishes.found, this->guest->Game()); else std::erase(this->wishes.found, this->guest->Game());
	return "";
}

std::string Together::Follow()
{
	if (!this->inside || this->following) return "";
	if (this->strange) return "This was a public game, so nobody is followed: that would show your internet address."; // Whoever the host was, it may have sent any address.
	KeepGame(this->wishes.agreed, this->guest->Game());
	this->places = {{"", this->address, this->mark}};
	/* An address of the home of the last host is somebody else here. */
	for (const on::Heir &h : this->guest->Others()) if (h.player != this->guest->Me() && !h.address.empty() && (!on::AtHome(h.address) || on::AtHome(this->address))) this->places.push_back({h.name, h.address, std::string(h.mark.begin(), h.mark.end())});
	this->turn = 0;
	this->following = true;
	this->away = 0;
	this->Tell("The host has stopped, or cannot be reached. Looking for who goes on with the game.");
	return this->ComeBack();
}

std::string Together::Able(const std::vector<on::Heir> &all, uint8_t me) const
{
	std::string names;
	for (const on::Heir &h : all) if (h.way == on::Heir::Way::Open) names += (names.empty() ? "" : ", ") + (h.player == me ? "you" : h.name);
	return names;
}

std::string Together::GoOn()
{
	if (!this->inside || !this->guest->Now()) return "There is no world to go on with.";
	const on::HouseRules rules = this->guest->Room().rules;
	std::vector<std::string> names;
	for (const on::Person &p : this->guest->People()) if (p.id != this->guest->Me() && !p.host) names.push_back(p.name);
	bool hidden = true;
	for (const on::Heir &h : this->guest->Others()) if (h.player == this->guest->Me()) hidden = h.address.empty();
	this->password = this->guest->Password();
	this->wishes.game = rules.name; this->wishes.most = std::clamp(rules.most_players, 2, 250); this->wishes.open_companies = rules.open_companies;
	const bool far = !on::AtHome(this->address);
	if (std::string no = this->Alone(); !no.empty()) return no;
	this->expected = std::move(names);
	this->hidden = hidden;
	this->opened = 0;
	return this->Open(far, false); // The others come back with what they know.
}

std::string Together::ToServer(const std::string &line, bool password)
{
	if (!this->guest || !this->inside) return "This is only for a game on a server of your own, when you play on it.";
	if (line.size() > on::LONGEST_LIST) return "This line is too long.";
	if (password) this->guest->Manager(line); else this->guest->Order(line);
	return "";
}

void Together::Leave()
{
	if (!this->guest) return;
	const bool was = this->inside;
	this->guest->Leave();
	this->wire.Close(this->line);
	if (this->hearing) { this->wire.Deaf(); this->router.Stop(); }
	this->hearing = false;
	this->inside = this->lost = this->following = false;
	this->away = 0;
	this->guest = nullptr;
	this->problem.clear();
	if (was && this->fresh) this->fresh();
}

std::string Together::Alone()
{
	if (!this->inside || !this->guest->Now()) return "There is no world to go on with.";
	const uint8_t company = this->guest->Company();
	const std::vector<uint8_t> book = this->guest->Book();
	std::unique_ptr<World> world = this->guest->Give();
	world->Do({0, Settle{}}, this->parallel); // The players get other numbers, and nobody should undo what somebody else did.
	if (this->hearing) { this->wire.Deaf(); this->router.Stop(); }
	this->hearing = false;
	this->Begin(std::move(world), company, book);
	return "";
}

void Together::Remember(const Known &one)
{
	auto &all = this->wishes.known;
	if (!all.empty() && all[0].address == one.address && all[0].name == one.name && all[0].word == one.word && all[0].open == one.open && secret::Same(all[0].seen, one.seen)) return;
	std::erase_if(all, [&](const Known &k) { return k.address == one.address; });
	all.insert(all.begin(), one);
	if (all.size() > 20) all.resize(20);
}

bool Together::ByRelay() const { return this->guest && !this->inside && this->mark.empty() && (this->relayed || this->relaying != 0) && this->guest->Stands() == on::Guest::State::Connecting; }
std::string Together::Status() const
{
	if (!this->guest) return this->host ? this->host->Room().pause_text : "";
	if (this->away > 0 && (this->guest->Stands() < on::Guest::State::Waiting || this->guest->Stands() == on::Guest::State::Ended)) return this->following ? "Looking for who goes on with the game." : "The connection is broken. Coming back by itself.";
	return !this->problem.empty() ? this->problem : this->ByRelay() ? this->strange ? "Trying to reach this game through Epic's relay. This can take a minute." : "Trying to reach your friend through Epic's relay. This can take a minute." : this->guest->Text();
}
bool Together::Steady() const
{
	if (this->waiting) return false;
	if (!this->guest) return this->host != nullptr;
	const on::Guest::State s = this->guest->Stands();
	return this->inside && this->guest->Now() && s != on::Guest::State::Loading;
}
bool Together::NeedsPassword() const { return this->guest && this->guest->Stands() == on::Guest::State::NeedsPassword; }
double Together::Progress() const { return this->guest && this->guest->Stands() == on::Guest::State::Loading ? this->guest->Progress() : -1; }

std::vector<uint8_t> Together::Remember() const { Saver s; s.Number(uint32_t(8)); s(this->wishes); return Sealed(std::move(s)); }
bool Together::Recall(const std::vector<uint8_t> &bytes)
{
	std::vector<uint8_t> inside;
	if (!Unseal(bytes, inside)) return false;
	Loader l(inside);
	l.strict = true;
	uint32_t form = 0;
	Wishes w;
	l.Number(form);
	if (form < 1 || form > 8) return false;
	l.version = form;
	l(w);
	if (!l.Good() || !l.AtEnd() || w.port < 1 || w.port > 65535 || w.most < 1 || w.most > 250 || w.known.size() > 20) return false;
	this->wishes = std::move(w);
	this->locking = nullptr;
	return true;
}

Sheet Together::Make(const Ask &from)
{
	Ask ask = from;
	ask.host = !this->inside;
	Sheet s;
	switch (ask.window) {
		case Window::Play: s = this->MakePlay(ask); break;
		case Window::Players: s = this->MakePlayers(ask); break;
		case Window::Chat: s = this->MakeChat(ask); break;
		case Window::HouseRules: s = this->MakeRules(ask); break;
		default:
			if (const World *w = this->Now()) s = rvui::Make(*w, ask); else s.gone = true;
			if (ask.window != Window::AddOns || s.gone) return s;
			this->PartOfAddOns(s, ask);
			s.stamp = DigestOf(s);
			return s;
	}
	if (ask.taste) Dress(*ask.taste, s);
	s.stamp = DigestOf(s);
	return s;
}

} // namespace rvui

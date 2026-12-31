// Riverfold: playing together, without its windows: those are in play.cpp.
#include "rvui/together.h"
#include "rvui/style.h"
#include "rv/save.h"
#include "rv/safe.h"
#include <algorithm>

namespace rvui {

using namespace rv;
namespace on = rv::online;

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
	if (this->guest) { this->guest->Leave(); this->wire.Close(this->line); this->guest = nullptr; this->inside = false; this->away = 0; }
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
	if (!book.empty() && !this->host->Recall(book)) this->Tell("What was kept about the players of this game is damaged. The world is fine.");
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
		[this](uint32_t l, std::string who) { if (l != this->line && this->host && this->open) this->host->Connected(l, std::move(who), this->wire.Bond(l)); else if (l != this->line) this->wire.Close(l);
			else if (this->guest) { this->guest->Bond(this->wire.Bond(l)); this->mark = this->wire.MarkOf(l); } },
		[this](uint32_t l, const uint8_t *b, size_t n) { if (l == this->line) { if (this->guest) this->guest->Received(b, n); } else if (this->host) this->host->Received(l, b, n); },
		[this](uint32_t l, std::string why) {
			if (l != this->line) { if (this->host) this->host->Gone(l); return; }
			if (this->guest && !this->inside && this->guest->Stands() == on::Guest::State::Connecting) this->problem = why != on::Wire::OTHER || this->invited ? why : "Another computer answers there than the last time. If you trust it, forget this game under \"Where you have been\", and join again."; // It never began, so the line knows best.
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
	this->Return();
	if (this->guest) {
		this->guest->Update(seconds);
		if (this->inside || this->guest->Now()) {
			Known one{this->address, this->guest->Room().rules.name, this->guest->Pass(), {}, this->guest->Game()};
			if (this->mark.size() == one.seen.size()) std::copy(this->mark.begin(), this->mark.end(), one.seen.begin());
			this->Remember(one);
		}
		/* A new line is there sooner than the old one, which asks more and more rarely. */
		if (this->inside && this->guest->Silent() > 8 && (this->guest->Stands() == on::Guest::State::Playing || this->guest->Stands() == on::Guest::State::CatchingUp)) this->guest->Gone();
		const on::Guest::State stands = this->guest->Stands();
		if (this->inside && stands != on::Guest::State::Ended && stands >= on::Guest::State::CatchingUp) this->away = 0;
		if (!this->over && this->inside && stands == on::Guest::State::Ended && (this->guest->Why() == on::End::Lost || this->guest->Why() == on::End::Silent) && this->away < COMING_BACK) {
			if (this->away <= 0) { this->away = 0.001; this->knock = 0; this->Tell("The connection is broken. The game comes back by itself as soon as it can."); }
		} else if (!this->over && stands == on::Guest::State::Ended) {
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
		if (this->knock <= 0 && this->guest->Stands() == on::Guest::State::Ended && this->away < COMING_BACK) this->ComeBack();
	}
	/* While somebody asks to come in elsewhere, the own world waits. */
	if (this->host && !this->guest) this->host->Update(this->hold && !this->open ? 0 : seconds);
	if (this->open && this->host && this->beacon) {
		const World &w = this->host->Now();
		std::string map = w.Map() ? std::to_string(w.Map()->Choices().width) + " km" : "";
		if (w.Money()) map += (map.empty() ? "" : ", ") + std::to_string(w.Money()->Today().year);
		this->beacon->Update({this->host->Room().rules.name, this->version, map, int32_t(this->host->People().size()), this->host->Room().rules.most_players, !this->password.empty(), this->wire.Port(), ""});
	}
	/* Looks around only while the window is open: Make says so. */
	if ((this->looking -= seconds) > 0) {
		if ((this->asked += seconds) > 2) { this->asked = 0; this->finder.Look(); if (this->wishes.port != on::PORT) this->finder.Look(uint16_t(this->wishes.port)); }
		this->finder.Update(seconds);
	}
}

/* ---------------------------------------------------------------- Others */

Together::Role Together::Is() const
{
	if (this->inside) return Role::Guest;
	if (this->guest) return Role::Joining;
	return !this->host ? Role::Nothing : this->open ? Role::Open : Role::Alone;
}

std::string Together::Open()
{
	if (this->guest || !this->host) return "Start or load a game of your own first.";
	if (this->open) return "";
	this->wire.Own(this->wishes.own);
	if (std::string no = this->wire.Listen(uint16_t(std::clamp(this->wishes.port, 1, 65535))); !no.empty()) return no;
	this->host->Password(this->password);
	this->host->Own(this->OwnTicket(this->host->Game()));
	on::HouseRules rules = this->host->Room().rules;
	rules.name = this->wishes.game; rules.most_players = this->wishes.most; rules.open_companies = this->wishes.open_companies;
	std::string no;
	if (!this->host->Look({on::Manage::What::Rules, 0, 0, "", rules}, &no)) { this->wire.Deaf(); return no; }
	this->beacon = std::make_unique<on::Beacon>();
	if (!this->beacon->Begin(this->wire.Port()).empty()) this->beacon = nullptr; // They can still come with the address.
	this->open = true;
	this->Stock();
	return "";
}

void Together::Shut()
{
	if (!this->open) return;
	this->open = false;
	this->stocking = nullptr;
	this->wire.Deaf();
	this->beacon = nullptr;
	if (this->host) { this->host->Close(); this->host->Give({}); }
}

std::string Together::Invitation() const
{
	if (!this->open) return "";
	std::string at = this->wishes.outside.empty() ? on::OwnAddress() : this->wishes.outside, host;
	uint16_t port = 0;
	if (!on::ReadAddress(at, host, port)) return "";
	/* An address without a port: the one that is open here. */
	if (port == on::PORT && this->wire.Port() != on::PORT && !at.ends_with(":" + std::to_string(on::PORT))) at = (host.find(':') != std::string::npos ? "[" + host + "]" : host) + ":" + std::to_string(this->wire.Port());
	return on::Invitation(at, this->wire.Mark());
}

std::string Together::Join(const std::string &text)
{
	if (this->open) return "Your own game is open to others. Close it for them first.";
	std::string name;
	uint16_t port = 0;
	std::string where = text, must;
	this->invited = on::ReadInvitation(text, where, must);
	if (!this->invited && !on::ReadAddress(where, name, port)) return "This is no invitation, and no address either. An invitation begins with RF. An address looks like 192.168.1.20 or name.example:28470.";
	if (this->guest) { this->guest->Leave(); this->wire.Close(this->line); }
	if (this->inside) { this->inside = false; this->guest = nullptr; if (this->fresh) this->fresh(); }
	this->address = this->wishes.address = where;
	this->problem.clear();
	this->lost = this->over = false;
	this->away = 0;
	on::Ticket ticket;
	/* At home an address often goes to another computer. Outside, somebody else there is a reason to stop. */
	for (const Known &k : this->wishes.known) if (k.address == where) { ticket = k.ticket; if (!this->invited && !on::AtHome(where)) must = k.Mark(); }
	if (this->invited) for (const Known &k : this->wishes.known) if (k.Mark().starts_with(must)) ticket = k.ticket; // The same host, somewhere else.
	this->mark.clear();
	this->line = this->wire.Dial(where, must);
	this->guest = std::make_unique<on::Guest>(this->version, this->wishes.name, [this](std::vector<uint8_t> b) { this->wire.Send(this->line, std::move(b)); }, this->parallel, this->Aside(), ticket);
	this->guest->on_game = [this, where](uint64_t game) -> on::Ticket {
		for (const Known &k : this->wishes.known) if (k.game == game) return k.ticket;   // Also when somebody else goes on with it, at another address.
		for (const Known &k : this->wishes.known) if (k.address == where && !k.game) return {};
		return {1, this->OwnTicket(game)};                                              // Perhaps it was one's own.
	};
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

/** For the player who opened this game: always the same one, so that it need not be kept. */
secret::Key Together::OwnTicket(uint64_t game) const { return secret::Hmac(this->wishes.own.data(), this->wishes.own.size(), "game " + std::to_string(game)); }

/** To the game whose last world is still here. That world stays until the next one has come, so that "Go on alone" is possible all the time. */
std::string Together::ComeBack()
{
	if (!this->inside) return this->Join(this->address);
	this->problem.clear();
	this->over = this->lost = false;
	this->away = std::max(this->away, 0.001);
	this->knock = 4;
	this->wire.Close(this->line);
	this->line = this->wire.Dial(this->address, this->mark); // Only the same host.
	this->guest->Again();
	return "";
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
	this->inside = this->lost = false;
	this->away = 0;
	this->guest = nullptr;
	this->problem.clear();
	if (was && this->fresh) this->fresh();
}

std::string Together::Alone()
{
	if (!this->inside || !this->guest->Now()) return "There is no world to go on with.";
	/* Written and read again, because the world belongs to the guest. */
	std::string no;
	const uint8_t company = this->guest->Company();
	auto world = Unpack(Pack(*this->guest->Now()->Freeze(), {}, company, this->parallel), this->parallel, no);
	if (!world) return no;
	const std::vector<uint8_t> book = this->guest->Book();
	this->Begin(std::move(world), company, book);
	return "";
}

void Together::Remember(const Known &one)
{
	auto &all = this->wishes.known;
	if (!all.empty() && all[0].address == one.address && all[0].name == one.name && secret::Same(all[0].seen, one.seen) && all[0].game == one.game && all[0].ticket.player == one.ticket.player && secret::Same(all[0].ticket.key, one.ticket.key)) return;
	if (!one.ticket.player) return;
	std::erase_if(all, [&](const Known &k) { return k.address == one.address; });
	all.insert(all.begin(), one);
	if (all.size() > 20) all.resize(20);
}

std::string Together::Status() const
{
	if (!this->guest) return this->host ? this->host->Room().pause_text : "";
	if (this->away > 0 && (this->guest->Stands() < on::Guest::State::Waiting || this->guest->Stands() == on::Guest::State::Ended)) return "The connection is broken. Coming back by itself.";
	return this->problem.empty() ? this->guest->Text() : this->problem;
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

std::vector<uint8_t> Together::Remember() const { Saver s; s.Number(uint32_t(3)); s(this->wishes); return Sealed(std::move(s)); }
bool Together::Recall(const std::vector<uint8_t> &bytes)
{
	std::vector<uint8_t> inside;
	if (!Unseal(bytes, inside)) return false;
	Loader l(inside);
	l.strict = true;
	uint32_t form = 0;
	Wishes w;
	l.Number(form);
	if (form < 1 || form > 3) return false;
	l.version = form;
	l(w);
	if (!l.Good() || !l.AtEnd() || w.port < 1 || w.port > 65535 || w.most < 1 || w.most > 250 || w.known.size() > 20) return false;
	this->wishes = std::move(w);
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
			this->PartOfAddOns(s);
			s.stamp = DigestOf(s);
			return s;
	}
	if (ask.taste) Dress(ask.taste->style, s);
	s.stamp = DigestOf(s);
	return s;
}

} // namespace rvui

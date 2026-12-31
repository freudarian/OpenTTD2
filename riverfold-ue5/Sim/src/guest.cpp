// Riverfold: somebody who plays in the world of another computer. See multiplayer.h.
#include "rv/multiplayer.h"
#include "rv/safe.h"
#include <algorithm>
#include <chrono>

namespace rv::online {

static constexpr double SILENCE = 15, SILENT_TOLD = 4; ///< Seconds without a sign of life. The host asks for one every two seconds.
static constexpr double BEHIND = 200;      ///< Steps.
static double Clock() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

Guest::Guest(std::string version, std::string name, SafeFunction<void(std::vector<uint8_t>)> send, Parallel parallel, Aside aside, const secret::Key &own, uint32_t least)
	: Party(std::move(version), std::move(parallel), std::move(aside)), send(std::move(send)), name(std::move(name)), own(own), least(least)
{
	this->inbox.most = MOST_FROM_HOST;
}

void Guest::Finish(End reason, const std::string &message)
{
	if (this->state == State::Ended) return;
	this->state = State::Ended;
	this->why = reason;
	this->text = message;
	this->loading = nullptr;
	this->jobs.clear();
}

void Guest::Gone() { this->Finish(End::Lost, "The connection is broken. You can come back, and your company waits for you."); }

void Guest::Again(bool same)
{
	this->same = same;
	this->state = State::Connecting;
	this->gap = true;
	if (this->world && !this->copying && !this->lost) this->resume = true; // Perhaps the host still knows what comes next.
	this->lost = true;
	this->copying = false;
	this->arrived = 0;
	this->silent = this->progress = 0;
	this->inbox = {};
	this->inbox.most = MOST_FROM_HOST;
	if (!this->resume) { this->events.clear(); this->known = 0; }
	this->fetching.clear(); this->file.clear();
	this->fetch_size = this->fetch_got = 0;
	this->file_parts = 0;                  // The host counts for each line.
}

void Guest::Leave()
{
	if (this->state == State::Ended) return;
	this->Send(Goodbye{});
	this->Finish(End::Left, "You have left the game.");
}

std::string Guest::Text() const
{
	switch (this->state) {
		case State::Connecting: return "Looking for the host.";
		case State::NeedsPassword: return "This game has a password.";
		case State::Entering: return "Knocking at the door.";
		case State::Waiting: return "The host is making a copy of the world.";
		case State::Loading: return "Loading the world: " + std::to_string(int(this->progress * 100)) + "%.";
		case State::CatchingUp:
		case State::Playing:
			if (this->silent > SILENT_TOLD) return "The host has not answered for " + std::to_string(int(this->silent)) + " seconds. What you do now arrives when the line is back.";
			return this->state == State::Playing ? this->table.pause_text : "Catching up with the others.";
		case State::Ended: return this->text;
	}
	return "";
}

/* ---------------------------------------------------------------- What arrives */

void Guest::Received(const uint8_t *more, size_t count)
{
	if (this->state == State::Ended) return;
	this->silent = 0;
	if (!this->inbox.Add(more, count)) { this->Finish(End::Nonsense, "This does not seem to be a game of Riverfold."); return; }
	std::vector<uint8_t> message;
	while (this->state != State::Ended && this->inbox.Next(message)) {
		Loader l(message);
		l.longest = uint32_t(MOST_FROM_HOST);
		l.strict = true;
		ToGuest m;
		l(m);
		if (!l.Good() || !l.AtEnd()) { this->Finish(End::Nonsense, "The host says something that this game does not understand."); return; }
		this->Take(m);
	}
	if (this->state != State::Ended && !this->inbox.Add(nullptr, 0)) this->Finish(End::Nonsense, "This does not seem to be a game of Riverfold.");
}

void Guest::Enter()
{
	this->state = State::Entering;
	auto job = std::make_shared<Job>();
	this->jobs.push_back(job);
	this->aside([job, version = this->version, name = this->name, question = this->question, password = this->password, key = KeyFor(this->own, this->game), bond = this->bond, evening = this->resume ? this->evening : 0, heard = this->go] {
		online::Enter e;
		e.evening = evening; e.heard = heard;
		e.version = version; e.name = name; e.key = secret::SignerOf(key);
		if (question.rounds) e.proof = secret::Prove(password, question, Bound("game", bond), &job->reply);
		e.signature = secret::Sign(key, WhoFor(question.once, bond));
		job->answer = std::move(e);
		job->done = true;
	});
}

void Guest::Password(const std::string &given)
{
	this->password = given;
	if (this->state == State::NeedsPassword && !given.empty()) this->Enter();
}

void Guest::Take(ToGuest &message)
{
	if (Greet *m = std::get_if<Greet>(&message)) {
		if (this->state != State::Connecting) return;
		if (m->magic != MAGIC) { this->Finish(End::Nonsense, "This does not seem to be a game of Riverfold."); return; }
		if (m->version != this->version) { this->Finish(End::Version, "The host has version " + m->version + ", and you have " + this->version + ". Both need the same one."); return; }
		if (this->same && m->game != this->game) { this->Gone(); return; }
		this->question = m->question;
		this->game = m->game;
		this->table.rules.name = m->name;
		if (!m->password) this->question.rounds = 0;
		else if (m->question.rounds < this->least || m->question.rounds > secret::MOST_ROUNDS) { this->Finish(End::Nonsense, "This host does not keep passwords in a safe way."); return; }
		if (m->password && this->password.empty()) this->state = State::NeedsPassword; else this->Enter();
	} else if (Goodbye *m = std::get_if<Goodbye>(&message)) {
		this->Finish(m->why, m->text);
	} else if (Welcome *m = std::get_if<Welcome>(&message)) {
		if (this->state != State::Entering) return;
		if (this->question.rounds && !secret::Same(m->reply, this->expected)) { this->Finish(End::Nonsense, "This host does not know the password, so it is not the game that you were looking for."); return; }
		this->me = m->player;
		this->state = State::Waiting;
		if (this->found.port) this->Send(this->found);
	} else if (this->me == 0) {
		this->Finish(End::Nonsense, "The host says something at the wrong moment.");
	} else if (Copying *m = std::get_if<Copying>(&message)) {
		this->copying = true;
		this->resume = false;
		this->evening = m->evening;
		this->go = m->go;
		if (this->gap) {
			this->gap = false;
			const std::deque<Please> gone = std::move(this->hoped);
			this->hoped.clear();
			for (size_t i = 0; i < gone.size() && this->on_refused; i++) this->on_refused(gone[i].number, i ? "" : "What you did last, before the line broke, did not arrive. Do it again."); // Each one, because somebody waits for the answer.
		}
		this->arrived = 0;
		this->loading = nullptr;
		this->events.clear();
		this->known = 0;
		this->bytes.clear();
		this->copy = {};
		this->parts = 0;
		this->goods = m->goods;
		this->progress = 0;
		this->state = State::Waiting;
		while (!this->hoped.empty() && this->hoped.front().number <= m->handled) this->hoped.pop_front();
	} else if (Resumed *m = std::get_if<Resumed>(&message)) {
		if (!this->resume || this->state != State::Waiting) { this->Finish(End::Nonsense, "The host says something at the wrong moment."); return; }
		this->resume = this->lost = this->gap = false;
		this->due = 0;
		this->state = State::CatchingUp;
		for (const Please &p : this->hoped) if (p.number > m->handled) this->Send(p); // These never arrived.
	} else if (Heirs *m = std::get_if<Heirs>(&message)) {
		this->heirs = std::move(*m);
	} else if (online::Copy *m = std::get_if<online::Copy>(&message)) {
		if (!this->copying || m->size > (1ull << 30)) { this->Finish(End::Nonsense, "The host sends a world that cannot be right."); return; }
		this->copy = *m;
		this->state = State::Loading;
	} else if (Part *m = std::get_if<Part>(&message)) {
		if (!this->copying || this->loading || m->bytes.empty() || this->bytes.size() + m->bytes.size() > this->copy.size) { this->Finish(End::Nonsense, "The host sends a world that cannot be right."); return; }
		this->bytes.insert(this->bytes.end(), m->bytes.begin(), m->bytes.end());
		this->progress = 0.5 * double(this->bytes.size()) / double(this->copy.size);
		const bool whole = this->bytes.size() == this->copy.size;
		if (++this->parts % 4 == 0 || whole) this->Send(GotParts{this->parts});
		if (whole) this->arrived = 1;
	} else if (Go *m = std::get_if<Go>(&message)) {
		if (this->lost && !this->copying) return; // These belong to the world that is given up.
		this->go = m->number;
		for (Event &e : m->events) {
			if (const Steps *s = std::get_if<Steps>(&e)) this->known += s->count;
			this->events.push_back(std::move(e));
		}
	} else if (Table *m = std::get_if<Table>(&message)) {
		this->table = std::move(*m);
	} else if (Ping *m = std::get_if<Ping>(&message)) {
		this->Send(Here{m->number, this->world && !this->copying ? this->world->tick : 0});
	} else if (AskAgain *m = std::get_if<AskAgain>(&message)) {
		if (m->question.rounds < this->least || m->question.rounds > secret::MOST_ROUNDS) return;
		auto job = std::make_shared<Job>();
		this->jobs.push_back(job);
		this->aside([job, question = m->question, password = this->second, purpose = Bound(this->purpose, this->bond)] {
			job->answer = Answered{secret::Prove(password, question, purpose)};
			job->done = true;
		});
		this->second.clear();
	} else if (Refused *m = std::get_if<Refused>(&message)) {
		if (m->number && !std::erase_if(this->hoped, [&](const Please &p) { return p.number == m->number; })) return; // Known already, from before the line broke.
		if (this->on_refused) this->on_refused(m->number, m->text);
	} else if (OwnerSays *m = std::get_if<OwnerSays>(&message)) {
		if (this->on_answer) this->on_answer(m->text);
	} else if (Deeds *m = std::get_if<Deeds>(&message)) {
		this->deeds.assign(m->list.begin(), m->list.end());
	} else if (Offers *m = std::get_if<Offers>(&message)) {
		uint64_t sum = 0;
		bool good = m->files.size() <= MOST_FILES;
		for (const FileNote &f : m->files) { sum += f.size; good &= f.size > 0 && f.size <= MOST_FILE && f.addon.size() <= 40 && f.path.size() <= 160; }
		if (!good || sum > MOST_OF_FILES) { this->Finish(End::Nonsense, "The host offers files that cannot be right."); return; }
		this->offers = std::move(m->files);
		this->fetching.clear(); this->file.clear();
		this->fetch_size = this->fetch_got = 0;
		if (this->on_offers) this->on_offers();
	} else if (FilePart *m = std::get_if<FilePart>(&message)) {
		if (this->fetching.empty() || m->number != this->fetching.front() || m->bytes.empty() || this->file.size() + m->bytes.size() > this->offers[m->number].size) { this->Finish(End::Nonsense, "The host sends a file that nobody asked for."); return; }
		this->file.insert(this->file.end(), m->bytes.begin(), m->bytes.end());
		this->fetch_got += m->bytes.size();
		const bool whole = this->file.size() == this->offers[m->number].size;
		if (++this->file_parts % 2 == 0 || whole) this->Send(GotFiles{this->file_parts});
		if (!whole) return;
		std::vector<uint8_t> done;
		done.swap(this->file);
		this->fetching.pop_front();
		if (this->fetching.empty()) this->fetch_size = this->fetch_got = 0;
		if (this->on_file) this->on_file(this->offers[m->number], std::move(done));
	} else if (Chat *m = std::get_if<Chat>(&message)) {
		this->Hear(*m);
	}
}

void Guest::Fetch(const std::vector<uint32_t> &numbers)
{
	online::Fetch f;
	for (uint32_t n : numbers) if (n < this->offers.size() && std::find(this->fetching.begin(), this->fetching.end(), n) == this->fetching.end()) {
		f.files.push_back(n);
		this->fetching.push_back(n);
		this->fetch_size += this->offers[n].size;
	}
	if (!f.files.empty()) this->Send(f);
}

void Guest::Load()
{
	if (SealOf(this->bytes.data(), this->bytes.size()) != this->copy.seal) { this->Finish(End::World, "The world arrived damaged. Try again."); return; }
	if (this->goods != Goods().digest) {
		if (this->world && this->on_old_world) this->on_old_world();
		this->world = nullptr;
		if (this->on_room) this->on_room();
	}
	this->loading = std::make_shared<Job>();
	this->aside([job = this->loading, bytes = std::move(this->bytes), parallel = this->parallel, map = this->world ? this->world->Map() : nullptr] {
		job->world = Unpack(bytes, parallel, job->problem, [&](const char *, double done) { job->progress = std::max(job->progress.load(), done); return true; }, map);
		job->done = true;
	});
	this->bytes = {};
}

/* ---------------------------------------------------------------- The world */

void Guest::Update(double seconds, double work)
{
	if (this->state == State::Ended) return;
	seconds = std::clamp(seconds, 0.0, 1.0); // After a long pause of this computer the host gets time to answer.
	this->silent += seconds;
	if (this->silent > SILENCE) { this->Finish(End::Lost, "The host does not answer any more. You can come back, and your company waits for you."); return; }
	for (size_t i = 0; i < this->jobs.size();) {
		if (!this->jobs[i]->done) { i++; continue; }
		const std::shared_ptr<Job> job = this->jobs[i];
		this->jobs.erase(this->jobs.begin() + long(i));
		if (std::holds_alternative<online::Enter>(job->answer)) this->expected = job->reply;
		this->Send(job->answer);
	}
	/* Not in the update in which the last part came: whoever draws the world sees first, in Stands(), that it is about to go. */
	if (this->arrived && this->arrived++ > 1) { this->arrived = 0; this->Load(); if (this->state == State::Ended) return; }
	if (this->loading) {
		this->progress = 0.5 + 0.5 * this->loading->progress;
		if (!this->loading->done) return;
		const std::shared_ptr<Job> job = std::move(this->loading);
		this->loading = nullptr;
		if (!job->world) { this->Send(Goodbye{End::World, ""}); this->Finish(End::World, "The world could not be loaded. " + job->problem); return; }
		if (this->world && this->on_old_world) this->on_old_world();
		this->world = std::move(job->world);
		this->copying = this->lost = false;
		this->due = 0;
		this->state = State::CatchingUp;
		this->Send(Ready{});
		if (this->on_new_world) this->on_new_world();
	}
	if (!this->world || this->copying || this->lost) return;

	/* A few steps always wait, so that small delays of the line do not show. When there are too many, it goes faster. */
	const double pace = this->table.speed / 100.0;
	if (!this->table.paused || this->known > 0) this->due += seconds / World::STEP * pace * (this->hurry ? 1.06 : 1.0);
	const double begin = Clock();
	if (this->known > BEHIND * std::max(1.0, pace)) work = std::max(work, 0.05); // Rather a picture that stutters than a slow computer that never gets there.
	const uint64_t many = uint64_t(6 + 6 * pace), enough = uint64_t(2 + pace);
	bool rush = this->known > many;
	for (bool first = true; !this->events.empty() && !this->lost && this->state != State::Ended; ) {
		if (std::holds_alternative<Steps>(this->events.front())) {
			if (rush && this->known <= enough) rush = false;
			if (this->due < 1 && !rush) break;
			if (!first && Clock() - begin > work) break;
			first = false;
			if (this->due >= 1) this->due -= 1;
		}
		this->RunEvent();
	}
	/* On a good line fewer steps have to wait. A little more speed takes them away, and nobody sees it. */
	this->spare = std::min(this->spare, this->known);
	if ((this->spared += seconds) >= 1.5) { this->hurry = this->spare > 1; this->spare = UINT64_MAX; this->spared = 0; }
	if (this->due > 1) this->due = 1; // Nothing more is known, or this computer is too slow. The rest is caught up later.
	if (!this->lost) this->state = this->known > uint64_t(40 * std::max(1.0, pace)) ? State::CatchingUp : State::Playing;
}

void Guest::RunEvent()
{
	Event &front = this->events.front();
	if (Steps *s = std::get_if<Steps>(&front)) {
		if (s->count > 0) { this->world->Step(&this->parallel); s->count--; this->known--; }
		if (s->count == 0) this->events.pop_front();
		return;
	}
	const Event e = std::move(front);
	this->events.pop_front();
	if (const Compare *c = std::get_if<Compare>(&e)) {
		const uint64_t mine = this->world->Piece(c->number);
		if (mine == c->piece) return;
		this->lost = true;
		this->state = State::Loading;
		this->progress = 0;
		this->report += "Version " + this->version + ", step " + std::to_string(this->world->tick) + ", piece " + std::to_string(c->number % World::PIECES) + ": here " + std::to_string(mine) + ", host " + std::to_string(c->piece) + ". Before it:\n";
		for (size_t i = this->deeds.size() - std::min<size_t>(this->deeds.size(), 20); i < this->deeds.size(); i++) this->report += "  " + std::to_string(this->deeds[i].tick) + " player " + std::to_string(this->deeds[i].player) + " " + this->deeds[i].what + "\n";
		this->events.clear();
		this->known = 0;
		this->Send(Differs{this->world->tick, c->number});
		return;
	}
	const Command *said = std::get_if<Command>(&e);
	if (!said) return;
	const Command &c = *said;
	Result r = this->world->Do(c, this->parallel);
	uint32_t mine = 0;
	if (c.player == this->me && !this->hoped.empty()) { mine = this->hoped.front().number; this->hoped.pop_front(); }
	/* Two people build at one place at the same time: the reason of the rules says nothing about the other one. */
	if (int32_t x = 0, y = 0; PlaceOf(c, x, y)) {
		while (!this->others.empty() && this->others.front().tick + 100 < this->world->tick) this->others.pop_front();
		if (r.ok && c.player && c.player != this->me) this->others.push_back({this->world->tick, c.player, x, y});
		else if (!r.message.empty() && !r.ok && mine) for (const Other &o : this->others) if (std::abs(int64_t(o.x) - x) < 150000 && std::abs(int64_t(o.y) - y) < 150000) {
			const Person *p = this->Find(o.player);
			r.message = (p ? p->name : "Somebody else") + " was building here just before you. " + r.message;
			break;
		}
	}
	if (c.company && c.company == this->Company()) this->Note(*this->world, c, r);
	if (this->on_done) this->on_done(c, r, mine);
}

/* ---------------------------------------------------------------- What the player does */

uint32_t Guest::Do(Command command)
{
	const uint32_t n = ++this->number;
	auto no = [&](const char *text) { if (this->on_refused) this->on_refused(n, text); return n; };
	if (!this->world || this->state == State::Ended) return no("The world is not there yet.");
	if (this->state < State::Waiting) return no("There is no connection with the host at this moment.");
	command.player = this->me;
	command.company = this->Company();
	Please p{n, std::move(command)};
	/* The host would take this for an attack. */
	Saver s;
	s(p);
	Loader l(s.bytes);
	l.longest = LONGEST_LIST;
	l.strict = true;
	Please copy;
	l(copy);
	if (!l.Good() || s.bytes.size() > MOST_FROM_GUEST / 2) return no("This is too long, or has letters that are not possible.");
	this->Send(p);
	this->hoped.push_back(std::move(p));
	return n;
}

void Guest::Say(Chat chat) { if (this->state != State::Ended && this->me && !chat.text.empty() && chat.text.size() <= LONGEST_LIST && IsText(chat.text)) this->Send(chat); }

void Guest::Join(uint8_t company, const std::string &given)
{
	if (!this->me || this->state == State::Ended) return;
	this->second = given;
	this->purpose = "company " + std::to_string(company);
	this->Send(online::Join{company});
}

void Guest::Manager(const std::string &given)
{
	if (!this->me || this->state == State::Ended) return;
	this->second = given;
	this->purpose = "manager";
	this->Send(BeManager{});
}

void Guest::SetDoor(Entry entry, const std::string &given, uint32_t rounds)
{
	if (!this->me || this->state == State::Ended) return;
	auto job = std::make_shared<Job>();
	this->jobs.push_back(job);
	this->aside([job, entry, given, rounds] {
		online::SetDoor d;
		d.entry = entry;
		if (entry == Entry::Password) d.lock = secret::LockFor(given, rounds);
		job->answer = d;
		job->done = true;
	});
}

void Guest::Invite(uint8_t player, bool on) { if (this->me && this->state != State::Ended) this->Send(online::Invite{player, on}); }
void Guest::Rename(const std::string &now) { if (this->me && this->state != State::Ended && IsText(now)) this->Send(online::Rename{now}); }
void Guest::BeFound(uint16_t port, const secret::Key &mark)
{
	this->found = {port, mark};
	if (this->state >= State::Waiting && this->state != State::Ended) this->Send(this->found); // Otherwise as soon as it is let in.
}
void Guest::Order(const std::string &line) { if (this->me && this->state != State::Ended && !line.empty() && line.size() <= LONGEST_LIST && IsText(line)) this->Send(OwnerLine{line}); }
void Guest::Look(const Manage &what) { if (this->me && this->state != State::Ended) this->Send(what); }

} // namespace rv::online

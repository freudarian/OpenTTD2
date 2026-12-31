// Riverfold: looking after a server from another program.
#include "rvserver/control.h"
#include <algorithm>

namespace rvserver {

using namespace rv;
namespace on = rv::online;

namespace {

constexpr double STRANGER = 60;            ///< Seconds to give the password: somebody has to type it.
constexpr const char *WHAT = "server control";

/** Only who knows the password can make this, and the server from its lock. It is another one for each line. */
secret::Key Shared(const secret::Key &stored, const secret::Question &q, const secret::Proof &p)
{
	return secret::Hmac(stored.data(), stored.size(), std::string(WHAT) + " keys " + secret::TextOf(q.once) + secret::TextOf(p.once));
}
template <class M> bool Read(const std::vector<uint8_t> &bytes, M &out)
{
	Loader l(bytes);
	l.longest = on::MOST_FROM_GUEST;
	l(out);
	return l.Good() && l.AtEnd();
}

} // namespace

/* ---------------------------------------------------------------- Sealing */

Seal::Seal(const secret::Key &shared, std::string_view way)
	: hide(secret::Hmac(shared.data(), shared.size(), "hide " + std::string(way))), prove(secret::Hmac(shared.data(), shared.size(), "prove " + std::string(way))) {}

/** Encrypts and decrypts: HMAC as a source of numbers that only the two sides know, counted per piece and per 32 bytes. No number is used twice. */
void Seal::Mix(std::vector<uint8_t> &bytes) const
{
	for (size_t at = 0; at < bytes.size(); at += 32) {
		const secret::Key pad = secret::Hmac(this->hide.data(), this->hide.size(), std::to_string(this->number) + "/" + std::to_string(at / 32));
		for (size_t i = 0; i < 32 && at + i < bytes.size(); i++) bytes[at + i] ^= pad[i];
	}
}
secret::Key Seal::Mark(const std::vector<uint8_t> &bytes) const
{
	return secret::Hmac(this->prove.data(), this->prove.size(), std::to_string(this->number) + "/" + std::string(bytes.begin(), bytes.end()));
}
std::vector<uint8_t> Seal::Close(std::string_view text)
{
	std::vector<uint8_t> bytes(text.begin(), text.end());
	this->Mix(bytes);
	const secret::Key mark = this->Mark(bytes);
	bytes.insert(bytes.end(), mark.begin(), mark.end());
	this->number++;
	return bytes;
}
bool Seal::Open(const std::vector<uint8_t> &sealed, std::string &text)
{
	secret::Key mark;
	if (sealed.size() < mark.size()) return false;
	std::vector<uint8_t> bytes(sealed.begin(), sealed.end() - ptrdiff_t(mark.size()));
	std::copy(sealed.end() - ptrdiff_t(mark.size()), sealed.end(), mark.begin());
	if (!secret::Same(mark, this->Mark(bytes))) return false;
	this->Mix(bytes);
	text.assign(bytes.begin(), bytes.end());
	this->number++;
	return true;
}

/* ---------------------------------------------------------------- The server */

std::string Desk::Begin(uint16_t port, bool everywhere, const secret::Lock &lock)
{
	this->End();
	if (!lock.Closed()) return "Control from outside needs a password. Type: password control";
	this->lock = lock;
	this->wire = std::make_unique<on::Wire>();
	const std::string problem = this->wire->Listen(port, !everywhere);
	if (!problem.empty()) this->wire = nullptr;
	return problem;
}
void Desk::End() { this->callers.clear(); this->wire = nullptr; }

size_t Desk::Inside() const { return size_t(std::count_if(this->callers.begin(), this->callers.end(), [](const auto &c) { return c.second.in && !c.second.over; })); }

void Desk::Send(uint32_t line, const FromServer &message) { this->wire->Send(line, on::Packed(message)); }

void Desk::Drop(uint32_t line, const std::string &why)
{
	auto c = this->callers.find(line);
	if (c == this->callers.end() || c->second.over) return;
	if (!why.empty()) this->Send(line, No{why});
	this->wire->Close(line);
	if (c->second.in && this->note) this->note("The program at " + c->second.address + " no longer controls this server.");
	c->second.over = true;
}

void Desk::Hear(uint32_t line, const uint8_t *bytes, size_t count)
{
	const auto found = this->callers.find(line);
	if (found == this->callers.end() || found->second.over) return;
	Caller &c = found->second;
	if (!c.inbox.Add(bytes, count)) { this->Drop(line, "This is not a program that this server knows."); return; }
	std::vector<uint8_t> message;
	while (!c.over && c.inbox.Next(message)) {
		ToServer m;
		if (!Read(message, m) || std::holds_alternative<Told>(m) != c.in) { this->Drop(line, "This is not a program that this server knows."); return; }
		if (const secret::Proof *p = std::get_if<secret::Proof>(&m)) {
			Tries &t = this->tries[c.address];
			if (t.until > this->now) { this->Drop(line, "Too many wrong passwords. Try again in " + std::to_string(int(t.until - this->now) + 1) + " seconds."); return; }
			secret::Key reply;
			if (!secret::Opens(this->lock, c.question, *p, WHAT, &reply)) {
				/* Through SSH everybody comes from this computer itself, the owner as well: so there it never gets longer than some seconds. */
				const bool here = c.address == "127.0.0.1" || c.address == "::1";
				if (++t.count >= 3) t.until = this->now + std::min(5.0 * double(1 << std::min(t.count - 3, 10)), here ? 10.0 : 3600.0);
				if (this->note) this->note("Somebody at " + c.address + " tried a wrong password to control this server.");
				this->Drop(line, "This password is not right.");
				return;
			}
			this->tries.erase(c.address);
			const secret::Key shared = Shared(this->lock.stored, c.question, *p);
			c.to = Seal(shared, "from the server"); c.from = Seal(shared, "to the server");
			c.in = true;
			c.inbox.most = 4 * MOST_LINE;
			this->Send(line, Let{reply});
			if (this->note) this->note("A program at " + c.address + " controls this server now.");
			continue;
		}
		std::string text;
		if (!c.from.Open(std::get<Told>(m).bytes, text) || text.size() > MOST_LINE) { this->Drop(line, "The line was disturbed. Call again."); return; }
		if (c.tap < 1) { this->Drop(line, "Too many lines at once."); return; }
		c.tap--;
		for (char &letter : text) if (static_cast<unsigned char>(letter) < 32) letter = ' ';
		if (this->typed) this->typed(text);
		if (!this->wire) return; // The line said that control must end.
	}
}

void Desk::Update(double seconds)
{
	if (!this->wire) return;
	this->now += seconds;
	std::vector<uint32_t> late;
	for (auto &[line, c] : this->callers) { c.tap = std::min(20.0, c.tap + seconds * 5); if (!c.in && !c.over && this->now - c.since > STRANGER) late.push_back(line); }
	for (uint32_t line : late) this->Drop(line, "It took too long. Call again.");
	std::erase_if(this->callers, [](const auto &c) { return c.second.over; });
	std::erase_if(this->tries, [&](const auto &t) { return t.second.until + 3600 < this->now && t.second.count >= 3; });
	if (this->tries.size() > 10000) this->tries.clear();
	/* What was heard is kept first: a line may end this desk, and with it the wire that is telling. */
	std::vector<std::pair<uint32_t, std::vector<uint8_t>>> heard;
	this->wire->Poll({
		[&](uint32_t line, std::string address) {
			Caller c;
			c.address = std::move(address); c.since = this->now;
			c.inbox.most = on::MOST_FROM_STRANGER;
			/* Who came first and still has not given a password makes room, so that silent strangers never keep the owner out. */
			if (size_t(std::count_if(this->callers.begin(), this->callers.end(), [](const auto &x) { return !x.second.over; })) >= MOST_CALLERS) {
				auto oldest = this->callers.end();
				for (auto x = this->callers.begin(); x != this->callers.end(); ++x) if (!x->second.in && !x->second.over && (oldest == this->callers.end() || x->second.since < oldest->second.since)) oldest = x;
				if (oldest != this->callers.end()) this->Drop(oldest->first, "Too many programs call at the same time. Call again.");
			}
			const bool full = size_t(std::count_if(this->callers.begin(), this->callers.end(), [](const auto &x) { return !x.second.over; })) >= MOST_CALLERS;
			c.question = secret::Ask(this->lock);
			const secret::Question q = c.question;
			this->callers[line] = std::move(c);
			if (full) this->Drop(line, "Too many programs call at the same time."); else this->Send(line, Hail{HAIL, q});
		},
		[&](uint32_t line, const uint8_t *bytes, size_t count) { heard.push_back({line, {bytes, bytes + count}}); },
		[&](uint32_t line, std::string) { heard.push_back({line, {}}); }});
	for (auto &[line, bytes] : heard) {
		if (!this->wire) return;
		if (!bytes.empty()) { this->Hear(line, bytes.data(), bytes.size()); continue; }
		const auto c = this->callers.find(line);
		if (c == this->callers.end()) continue;
		if (c->second.in && !c->second.over && this->note) this->note("The program at " + c->second.address + " no longer controls this server.");
		this->callers.erase(c);
	}
}

void Desk::Tell(const std::string &text)
{
	if (!this->wire) return;
	for (auto &[line, c] : this->callers) if (c.in && !c.over) for (size_t at = 0; at < text.size(); at += 16000) this->Send(line, Told{c.to.Close(std::string_view(text).substr(at, 16000))});
}

/* ---------------------------------------------------------------- The owner */

Remote::Remote(const std::string &address)
{
	std::string host;
	uint16_t port = 0;
	this->inbox.most = on::MOST_FROM_GUEST;
	if (!on::ReadAddress(address, host, port)) { this->Finish("This is not an address. It looks like 192.168.1.20:28471."); return; }
	this->line = this->wire.Dial(address);
}
void Remote::Finish(const std::string &text)
{
	if (this->state == State::Ended) return;
	this->state = State::Ended;
	this->why = text;
	if (this->line) this->wire.Close(this->line);
}
void Remote::Take(FromServer &message)
{
	if (const Hail *h = std::get_if<Hail>(&message); h && this->state == State::Calling) {
		/* Somebody else could ask for few rounds, to guess the password from the answer. */
		if (h->magic != HAIL || h->question.rounds < secret::ROUNDS || h->question.rounds > secret::MOST_ROUNDS) { this->Finish("This is no server that can be controlled."); return; }
		this->question = h->question;
		this->state = State::NeedsPassword;
	} else if (const Let *l = std::get_if<Let>(&message); l && this->state == State::Proving) {
		if (!secret::Same(l->reply, this->expected)) { this->Finish("This server does not know the password itself. It may be another one than you think."); return; }
		this->state = State::In;
	} else if (const No *n = std::get_if<No>(&message)) this->Finish(n->why);
	else if (const Told *t = std::get_if<Told>(&message); t && this->state == State::In) {
		std::string text;
		if (!this->from.Open(t->bytes, text)) { this->Finish("The line was disturbed. Call again."); return; }
		this->fresh += text;
	} else this->Finish("This is no server that can be controlled.");
}
void Remote::Password(const std::string &text)
{
	if (this->state != State::NeedsPassword) return;
	const secret::Proof proof = secret::Prove(text, this->question, WHAT, &this->expected);
	/* The same key as in the lock of the server: see Lock::stored in rv/secret.h. */
	const secret::Key slow = secret::Stretch(text, this->question.salt, this->question.rounds), client = secret::Hmac(slow.data(), slow.size(), "Client Key"), stored = secret::Sha256(client.data(), client.size());
	const secret::Key shared = Shared(stored, this->question, proof);
	this->to = Seal(shared, "to the server"); this->from = Seal(shared, "from the server");
	this->state = State::Proving;
	this->wire.Send(this->line, on::Packed(ToServer{proof}));
}
void Remote::Type(const std::string &text) { if (this->state == State::In && !text.empty()) this->wire.Send(this->line, on::Packed(ToServer{Told{this->to.Close(rv::Cut(text, 0, Desk::MOST_LINE))}})); }
std::string Remote::Fresh() { std::string out; out.swap(this->fresh); return out; }

void Remote::Update()
{
	this->wire.Poll({
		[](uint32_t, std::string) {},
		[&](uint32_t, const uint8_t *bytes, size_t count) {
			if (this->state == State::Ended) return;
			if (!this->inbox.Add(bytes, count)) { this->Finish("This is no server that can be controlled."); return; }
			std::vector<uint8_t> message;
			while (this->state != State::Ended && this->inbox.Next(message)) {
				FromServer m;
				if (!Read(message, m)) { this->Finish("This is no server that can be controlled."); return; }
				this->Take(m);
			}
		},
		[&](uint32_t, std::string problem) { this->Finish(this->state == State::Calling ? "Nobody answers there. " + problem : "The line ended."); }});
}

} // namespace rvserver

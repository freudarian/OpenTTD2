// Riverfold: looking after a server from another program. See Docs/server.md, "Control from outside".
// It has a port, a password and messages of its own, and never uses the lines of the players.
// The password never travels: both sides prove that they know it (as SCRAM does), and make keys of it for this one line. Everything after that is sealed:
// nobody on the way can read or change it, repeat it or leave something out. Who listens can still try passwords at home, so a short one is no good.
#pragma once
#include "rv/multiplayer.h"
#include "rv/wire.h"

namespace rvserver {

/** Seals what goes one way, and opens it on the other side. In order: one piece that is missing or changed ends the line. */
class Seal {
public:
	Seal() = default;
	Seal(const rv::secret::Key &shared, std::string_view way);
	std::vector<uint8_t> Close(std::string_view text);
	bool Open(const std::vector<uint8_t> &bytes, std::string &text); ///< False: it was not made by the other side for this moment.
private:
	rv::secret::Key hide{}, prove{};
	uint64_t number = 0;
	void Mix(std::vector<uint8_t> &bytes) const;
	rv::secret::Key Mark(const std::vector<uint8_t> &bytes) const;
};

/** What travels. */
struct Hail { uint32_t magic = 0; rv::secret::Question question; template <class S, class A> static void Fields(S &s, A &a) { a(s.magic, s.question); } };
struct Let { rv::secret::Key reply{}; template <class S, class A> static void Fields(S &s, A &a) { a(s.reply); } }; ///< The password was right, and this side knows it too.
struct No { std::string why; template <class S, class A> static void Fields(S &s, A &a) { a(s.why); } };
struct Told { std::vector<uint8_t> bytes; template <class S, class A> static void Fields(S &s, A &a) { a(s.bytes); } }; ///< Sealed.
using FromServer = std::variant<Hail, Let, No, Told>;
using ToServer = std::variant<rv::secret::Proof, Told>;

/** The side of the server. */
class Desk {
public:
	static constexpr size_t MOST_LINE = 1000, MOST_CALLERS = 8;
	/** Gives what went wrong, or nothing. @param port 0: any free one. */
	std::string Begin(uint16_t port, bool everywhere, const rv::secret::Lock &lock);
	void End();
	bool Open() const { return this->wire && this->wire->Port(); }
	uint16_t Port() const { return this->wire ? this->wire->Port() : uint16_t(0); }
	size_t Inside() const;                 ///< So many programs are controlling now.
	void Update(double seconds);
	void Tell(const std::string &text);    ///< To all of them.
	rv::SafeFunction<void(const std::string &line)> typed;
	rv::SafeFunction<void(const std::string &text)> note; ///< For the owner: who came, who tried.
private:
	struct Caller { std::string address; rv::online::Inbox inbox; rv::secret::Question question; bool in = false, over = false; double since = 0, tap = 20; Seal to, from; };
	struct Tries { int count = 0; double until = 0; };
	std::unique_ptr<rv::online::Wire> wire;
	rv::secret::Lock lock;
	std::map<uint32_t, Caller> callers;
	std::map<std::string, Tries> tries;
	double now = 0;
	void Send(uint32_t line, const FromServer &message);
	void Hear(uint32_t line, const uint8_t *bytes, size_t count);
	void Drop(uint32_t line, const std::string &why);
};

/** The side of the owner somewhere else. */
class Remote {
public:
	enum class State : uint8_t { Calling, NeedsPassword, Proving, In, Ended };
	explicit Remote(const std::string &address);
	void Update();
	void Password(const std::string &text); ///< Takes a part of a second.
	void Type(const std::string &line);
	State Stands() const { return this->state; }
	const std::string &Why() const { return this->why; } ///< Why it ended.
	std::string Fresh();                   ///< What the server told since the last time.
private:
	rv::online::Wire wire;
	uint32_t line = 0;
	State state = State::Calling;
	rv::online::Inbox inbox;
	rv::secret::Question question;
	rv::secret::Key expected{};
	Seal to, from;
	std::string why, fresh;
	void Take(FromServer &message);
	void Finish(const std::string &text);
};

constexpr uint32_t HAIL = 0x52465331;

} // namespace rvserver

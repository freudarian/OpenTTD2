// Riverfold: asks the router at home to let friends in from outside. See Docs/connection.md, "Outside the home".
// Three ways of asking, one after the other, until one works: PCP (RFC 6887), NAT-PMP (RFC 6886) and UPnP (Internet Gateway Device 1 and 2).
// Only the router of this home hears of it: nothing goes to any server on the internet.
#pragma once
#include "rv/wire.h"
#include <cstdint>
#include <memory>
#include <string>

namespace rv::online {

/** One of the addresses that hold for everybody: no home address, and none that a provider shares between homes (100.64 to 100.127). */
bool IsPublic(const std::string &address);

class Router {
public:
	enum class State : uint8_t {
		Idle,                              ///< Nobody has asked.
		Asking,
		Open,                              ///< It lets the port through.
		Silent,                            ///< It doesn't answer, or may not do this. Somebody has to open the port in its settings.
		Shared,                            ///< It did, but it has no address of its own on the internet: another router, or the provider, stands before it.
	};
	struct Answer {
		State state = State::Idle;
		std::string four, six;             ///< The addresses from outside, ready for Wire::Dial. Empty: not known, or there is none. Four may be known without being open.
		bool six_open = false;             ///< The router has agreed to let in calls to `six`. Otherwise nobody knows.
		bool Reached() const { return this->state == State::Open || this->six_open; }
	};
	/** For a test: another computer that plays the router, and a new address for this one. */
	struct Where { std::string router; uint16_t ask = 5351, find = 1900; std::string six; };

	Router();
	~Router();                             ///< Ends what it has opened. At most two seconds.
	Router(const Router &) = delete;
	Router &operator=(const Router &) = delete;

	/** Never waits. It goes on asking now and then, because what a router allows ends by itself. Again: from the beginning. */
	void Ask(uint16_t port) { this->Ask(port, Where()); }
	void Ask(uint16_t port, const Where &where);
	void Stop();                           ///< Ends what it has opened, beside the game.
	Answer Now() const;
private:
	struct Works;
	std::shared_ptr<Works> works;
};

} // namespace rv::online

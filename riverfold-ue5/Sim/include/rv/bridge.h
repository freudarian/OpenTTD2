// Riverfold: a line to somebody whose router lets nobody in, through a service such as Epic's relay. See Docs/connection.md, "Outside the home".
// The service only brings packets. This puts an address of this computer itself before each of them, so Wire, its encryption and the mark of the host stay as they are.
#pragma once
#include "rv/safe.h"
#include <cstdint>
#include <memory>
#include <string>

namespace rv::online {

/** What the service has to give. Everything is called on the thread of the game, and never waits. People have a name of 32 numbers and letters from a to f there. */
class Service {
public:
	virtual ~Service() = default;
	virtual void Begin() = 0;              ///< Signs in. Before this the service hears nothing of this player. Again: nothing, or once more after a fault.
	virtual std::string Own() const = 0;   ///< The name of this computer. Empty: not signed in yet.
	virtual std::string Problem() const = 0; ///< A sentence for the player. Empty: none.
	virtual void Hosts(bool open) = 0;     ///< Whether somebody new may come. If not, who asks hears nothing, and does not learn the address of this home. Before this: no.
	/** Reliable and in order. False: no room now, so again later. */
	virtual bool Send(const std::string &to, const uint8_t *bytes, size_t n) = 0;
	virtual void Forget(const std::string &who) = 0; ///< Nobody talks with this one any more.
	/** What has come since the last time. `ended`: the service cannot reach this one any more. */
	virtual void Update(const SafeFunction<void(const std::string &from, const uint8_t *bytes, size_t n)> &heard, const SafeFunction<void(const std::string &who)> &ended) = 0;
};

/** "relay:" and the name. Gives the name, or nothing when it is another kind of address. */
std::string RelayOf(const std::string &address);

class Bridge {
public:
	static constexpr size_t PACKET = 1170; ///< The largest of Epic's peer to peer service.

	explicit Bridge(std::unique_ptr<Service> service);
	~Bridge();
	Bridge(const Bridge &) = delete;
	Bridge &operator=(const Bridge &) = delete;

	void Begin();
	std::string Own() const;               ///< "relay:" and the name of this computer. Empty: not signed in.
	std::string Problem() const;
	/** Who calls through the service comes in at this port of Wire, each with an own address that begins with 127. 0: nobody. */
	void Host(uint16_t port);
	/** An address for Wire::Dial, which leads to this one. Good for a minute, and for one call. Empty: no room. */
	std::string Reach(const std::string &name);
	void Update();                         ///< Each frame.
private:
	struct Works;
	std::unique_ptr<Works> works;
};

} // namespace rv::online

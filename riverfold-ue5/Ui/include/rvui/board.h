// Riverfold: the public list of games, and the door for who comes from it. See Docs/connection.md, "The public list".
#pragma once
#include "rv/bridge.h"
#include "rv/wire.h"
#include <chrono>
#include <map>

namespace rvui {

/** A service that also keeps a list of games that everybody may join, such as the sessions of Epic. */
class Board : public rv::online::Service {
public:
	virtual void Show(const rv::online::Notice *game) = 0; ///< Puts the own game on the list, or changes what stands there. Null: takes it off.
	virtual bool Shown() const = 0;        ///< It stands there.
	virtual void Look() = 0;               ///< Asks for the list. Only after signing in, and a few times in a minute at most.
	virtual bool Looked() const = 0;       ///< An answer has come.
	virtual const std::vector<rv::online::Notice> &Found() const = 0; ///< Anybody can write anything in it. The address is "relay:" and the name of the host.
	virtual std::string Fault() const = 0; ///< Why the list does not work, as a sentence. Empty: it does.
	virtual void Cover(bool on) = 0;       ///< On: lines only go through computers of the service, never straight to the other home, so nobody there learns the address of this one. When that does not work, Own() is empty, Problem() says why, and nothing is sent.
};

/** So often somebody may call: a few times in a row, then every five seconds. Each call costs the host work, and a whole world for who gets in. */
class Door {
public:
	bool Lets(const std::string &who)
	{
		const double now = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
		if (this->calls.size() > 1000) std::erase_if(this->calls, [&](const auto &c) { return now - c.second.at > FULL * EACH; });
		Calls &c = this->calls.try_emplace(who, Calls{FULL, now}).first->second;
		c.left = std::min(FULL, c.left + (now - c.at) / EACH);
		c.at = now;
		if (c.left < 1) return false;
		c.left--;
		return true;
	}
private:
	static constexpr double FULL = 20, EACH = 5;
	struct Calls { double left, at; };
	std::map<std::string, Calls> calls;
};

/** Stands before a service, so that nobody can keep a host busy by beginning one line after the other. */
class Doorman final : public rv::online::Service {
public:
	explicit Doorman(std::shared_ptr<rv::online::Service> service) : service(std::move(service)) {}
	void Begin() override { this->service->Begin(); }
	std::string Own() const override { return this->service->Own(); }
	std::string Problem() const override { return this->service->Problem(); }
	void Hosts(bool open) override { this->service->Hosts(open); }
	bool Send(const std::string &to, const uint8_t *bytes, size_t n) override { return this->service->Send(to, bytes, n); }
	void Forget(const std::string &who) override { this->service->Forget(who); }
	void Update(const rv::SafeFunction<void(const std::string &, const uint8_t *, size_t)> &heard, const rv::SafeFunction<void(const std::string &)> &ended) override
	{
		/* 2 begins a line, OPEN in bridge.cpp, with five bytes or more. Nobody hears of who is not let in. */
		this->service->Update([&](const std::string &who, const uint8_t *b, size_t n) { if (n < 5 || (b[0] & 0x7f) != 2 || this->door.Lets(who)) heard(who, b, n); }, ended);
	}
private:
	std::shared_ptr<rv::online::Service> service;
	Door door;
};

} // namespace rvui

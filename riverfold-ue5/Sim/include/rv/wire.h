// Riverfold: lines between computers over TCP, and finding a game on the home network. See Docs/connection.md.
// This is the only part of the rules library that knows a network. Nothing here reaches the world: it only brings bytes to rv::online.
// Everything on a line is encrypted (cipher.h). Only finding a game at home is not: that card is for everybody.
#pragma once
#include "rv/safe.h"
#include "rv/secret.h"
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace rv::online {

constexpr uint16_t PORT = 28470;           ///< The standard one. TCP for the game, UDP for finding it.

/** "192.168.1.20", "house.example:28471", "[fe80::1]:28470". False: this is no address. */
bool ReadAddress(const std::string &text, std::string &host, uint16_t &port);

/** The address of this computer at home, to tell somebody. Empty when there is no network. Nothing is sent for it. */
std::string OwnAddress();

/** An address of this home network, or of this computer itself: there it changes easily which computer has it. */
bool AtHome(const std::string &address);

/** One word for a friend: where the game is, and the mark of its computer, so that no other one can pretend to be it. It is no password. Empty: this is no address. */
std::string Invitation(const std::string &address, const std::string &mark);
/** Small letters, spaces and lines in between do not matter. False: this is no invitation, or a letter is wrong. @param must For Wire::Dial. */
bool ReadInvitation(const std::string &text, std::string &address, std::string &must);

/** All lines of this computer. One thread of its own reads and writes. Everything here is called on the thread of the game, and never waits. */
class Wire {
public:
	struct Ears {
		SafeFunction<void(uint32_t line, std::string address)> connected; ///< The address has no port: it is who, not where.
		SafeFunction<void(uint32_t line, const uint8_t *bytes, size_t count)> received;
		SafeFunction<void(uint32_t line, std::string why)> gone; ///< Not after one's own Close().
	};
	static constexpr size_t MOST_WAITING = 96 * 1024 * 1024; ///< Bytes for one line that the other side does not fetch. More: the line is broken.
	static constexpr size_t MOST_UNREAD = 4 * 1024 * 1024;   ///< Bytes that the game has not taken yet. Then the other side has to wait.
	static constexpr size_t MOST_LINES = 256;

	Wire();
	~Wire();                               ///< Sends what is left for at most a second.
	Wire(const Wire &) = delete;
	Wire &operator=(const Wire &) = delete;

	/** Lets others in. @param port 0: any free one. @param only_here Only programs on this computer. Gives what went wrong, or nothing. */
	std::string Listen(uint16_t port = PORT, bool only_here = false);
	uint16_t Port() const;                 ///< Where it listens, or 0.
	void Deaf();                           ///< Lets nobody in any more. Lines go on.
	/** Calls somebody. `connected` or `gone` tells later how that went. */
	uint32_t Dial(const std::string &address, const std::string &must = {}); ///< `must`: the Mark() of the host has to begin like this, or the line ends with OTHER.
	static constexpr char OTHER[] = "Another computer answers there than the one that you were looking for.";
	/** The lasting key of this computer, for who calls it. Out of secret::RandomKey(), and kept, so that others know it again. Before Listen(). */
	void Own(const secret::Key &key);
	std::string Mark() const;              ///< 32 bytes that belong to that key. Anybody may know them.
	std::string MarkOf(uint32_t line) const; ///< Of the host of this line. Empty: it is not ready, or has ended.
	secret::Key Bond(uint32_t line) const; ///< The same on both ends, and on no other line. For Host::Connected and Guest::Bond.
	void Send(uint32_t line, std::vector<uint8_t> bytes);
	void Close(uint32_t line);             ///< After what was sent before, or five seconds later.
	void Poll(const Ears &ears);           ///< Each frame: tells what has happened since the last time.
	/** To look for a fault: from now on it writes down each step of calling, with the codes of the system. */
	void Tell();
	std::vector<std::string> Steps() const;
private:
	static std::string MarkOf(const secret::Key &open);
	struct Works;
	std::shared_ptr<Works> works;
};

/** What a game tells about itself on the home network. */
struct Notice {
	std::string name, version, map;        ///< Map: for people, such as "16 km, north, 1954".
	int32_t players = 0, most = 0;
	bool password = false;
	uint16_t port = PORT;
	std::string address;                   ///< Filled in by who finds it: ready for Wire::Dial.
	bool operator==(const Notice &) const = default;
};

/** Answers who looks for games on the home network. Only private addresses get an answer. */
class Beacon {
public:
	std::string Begin(uint16_t port = PORT); ///< Gives what went wrong, or nothing. The game goes on without it.
	void Update(const Notice &now);        ///< Each frame.
	Beacon();
	~Beacon();
private:
	struct Works;
	std::unique_ptr<Works> works;
};

/** Looks for games on the home network. */
class Finder {
public:
	Finder();
	~Finder();
	void Look(uint16_t port = PORT);       ///< Asks again. Once in two seconds while the window is open.
	bool Update(double seconds);           ///< Each frame. True: the list has changed. Who does not answer for seven seconds goes away.
	const std::vector<Notice> &Found() const { return this->found; } ///< By name.
private:
	struct Works;
	std::unique_ptr<Works> works;
	std::vector<Notice> found;
	std::map<std::string, double> age;
};

} // namespace rv::online

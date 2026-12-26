/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file link.h Connections: streams of bytes between two computers, or inside one for tests. */

#ifndef RIVERFOLD_NET_LINK_H
#define RIVERFOLD_NET_LINK_H

#include <memory>
#include <optional>

#include "crypto.h"
#include "protocol.h"

namespace rf::net {

/** Stream of bytes in both directions. No call ever waits. */
class Link {
public:
	virtual ~Link() = default;
	virtual void Send(const uint8_t *data, size_t size) = 0; ///< What does not fit yet is kept.
	virtual void Receive(Bytes &to) = 0; ///< Add what has come in.
	virtual void Pump() {}               ///< Send more of what was kept.
	virtual bool IsOpen() const = 0;
	virtual void Close() = 0;
	virtual size_t Unsent() const { return 0; }
	virtual std::string Address() const = 0;
};

/** Two ends of a connection inside one program. */
std::pair<std::unique_ptr<Link>, std::unique_ptr<Link>> MakePipe();

/** Connect to a server. It can still fail after this. @return nullptr and a reason when the name of the server is not known. */
std::unique_ptr<Link> Connect(const std::string &host, uint16_t port, std::string &error);

/** Waits for clients, over IPv4 and IPv6. */
class Listener {
public:
	virtual ~Listener() = default;
	virtual std::unique_ptr<Link> Accept() = 0; ///< The next client, or nullptr.
	virtual uint16_t Port() const = 0;
};

/**
 * @param port 0 for any that is free.
 * @param only_here Only programs on this computer can connect.
 */
std::unique_ptr<Listener> Listen(uint16_t port, std::string &error, bool only_here = false);

struct Message {
	MessageType type = MessageType::End;
	Bytes data;
};

/** Messages over a link, encrypted once both sides have a key. */
class Channel {
public:
	explicit Channel(std::unique_ptr<Link> link) : link(std::move(link)) {}

	void Send(MessageType type, const Bytes &data);
	template <typename T>
	void Send(MessageType type, const T &message) requires (!std::is_same_v<T, Bytes>) { this->Send(type, Pack(message)); }
	/** The next whole message, if there is one. The link closes when somebody sends nonsense. */
	std::optional<Message> Next();
	void Encrypt(const Cipher &send, const Cipher &receive);
	void SetLimit(size_t limit) { this->limit = limit; } ///< Bytes of the largest message to accept.

	Link &GetLink() { return *this->link; }
	const Link &GetLink() const { return *this->link; }

private:
	std::unique_ptr<Link> link;
	Bytes buffer;
	size_t used = 0; ///< Bytes of the buffer that are done.
	size_t limit = limits::FIRST_MESSAGE;
	bool encrypted = false;
	Cipher sending, receiving;
};

} // namespace rf::net

#endif /* RIVERFOLD_NET_LINK_H */

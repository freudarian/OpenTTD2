/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file link.cpp Messages over a stream of bytes. Adapted from src/network/core/packet.cpp and tcp.cpp of OpenTTD. */

#include "link.h"

#include <algorithm>

namespace rf::net {

std::string CleanText(std::string text, size_t most)
{
	std::erase_if(text, [](char c) { return static_cast<uint8_t>(c) < 32 || c == 127; });
	if (text.size() > most) {
		/* The first byte that goes must not be the middle of a character. */
		while (most > 0 && (static_cast<uint8_t>(text[most]) & 0xC0) == 0x80) most--;
		text.resize(most);
	}
	const size_t first = text.find_first_not_of(' '), last = text.find_last_not_of(' ');
	return first == std::string::npos ? "" : text.substr(first, last - first + 1);
}

/** One end of a pipe. */
class PipeEnd : public Link {
public:
	std::shared_ptr<Bytes> in, out;
	std::shared_ptr<bool> open;

	~PipeEnd() override { *this->open = false; }
	void Send(const uint8_t *data, size_t size) override
	{
		if (*this->open) this->out->insert(this->out->end(), data, data + size);
	}
	void Receive(Bytes &to) override
	{
		to.insert(to.end(), this->in->begin(), this->in->end());
		this->in->clear();
	}
	bool IsOpen() const override { return *this->open; }
	void Close() override { *this->open = false; }
	std::string Address() const override { return "here"; }
};

std::pair<std::unique_ptr<Link>, std::unique_ptr<Link>> MakePipe()
{
	auto a = std::make_unique<PipeEnd>(), b = std::make_unique<PipeEnd>();
	a->in = b->out = std::make_shared<Bytes>();
	a->out = b->in = std::make_shared<Bytes>();
	a->open = b->open = std::make_shared<bool>(true);
	return {std::move(a), std::move(b)};
}

void Channel::Encrypt(const Cipher &send, const Cipher &receive)
{
	this->sending = send;
	this->receiving = receive;
	this->encrypted = true;
}

/* A message is its size, then a code that proves who sent it once there are keys, then its type and its contents. */

void Channel::Send(MessageType type, const Bytes &data)
{
	ByteWriter io;
	io.data.reserve(data.size() + 1 + sizeof(uint32_t) + sizeof(Mac));
	io.Count(data.size() + 1);
	const size_t start = sizeof(uint32_t) + (this->encrypted ? sizeof(Mac) : 0);
	io.data.resize(start);
	io.data.push_back(static_cast<uint8_t>(type));
	io.Raw(data.data(), data.size());
	if (this->encrypted) {
		const Mac mac = this->sending.Encrypt(io.data.data() + start, data.size() + 1);
		std::copy(mac.begin(), mac.end(), io.data.begin() + sizeof(uint32_t));
	}
	this->link->Send(io.data.data(), io.data.size());
}

std::optional<Message> Channel::Next()
{
	if (this->used > 0 && (this->used == this->buffer.size() || this->used > (1 << 20))) {
		this->buffer.erase(this->buffer.begin(), this->buffer.begin() + static_cast<ptrdiff_t>(this->used));
		this->used = 0;
	}
	const size_t start = sizeof(uint32_t) + (this->encrypted ? sizeof(Mac) : 0);
	uint32_t size = 0;
	/* Is there a whole message? */
	auto look = [&] {
		const size_t left = this->buffer.size() - this->used;
		if (left < start) return false;
		std::memcpy(&size, this->buffer.data() + this->used, sizeof(size));
		if (size == 0 || size > this->limit) {
			this->link->Close();
			return false;
		}
		return left >= start + size;
	};
	/* Only take more when it is needed. So whoever sends too much has to wait, and does not fill the memory here. */
	if (!look()) {
		this->link->Receive(this->buffer);
		if (!look()) return {};
	}
	uint8_t *at = this->buffer.data() + this->used;
	if (this->encrypted) {
		Mac mac;
		std::copy_n(at + sizeof(size), mac.size(), mac.begin());
		if (!this->receiving.Decrypt(mac, at + start, size)) {
			this->link->Close();
			return {};
		}
	}
	this->used += start + size;
	if (at[start] >= static_cast<uint8_t>(MessageType::End)) {
		this->link->Close();
		return {};
	}
	return Message{static_cast<MessageType>(at[start]), Bytes(at + start + 1, at + start + size)};
}

} // namespace rf::net

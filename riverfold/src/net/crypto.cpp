/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file crypto.cpp Keys and encryption. Adapted from src/network/network_crypto.cpp of OpenTTD, with its copy of Monocypher. */

#include "crypto.h"

#include <algorithm>
#include <random>

#include "../../../src/3rdparty/monocypher/monocypher.h"

namespace rf::net {

static_assert(sizeof(crypto_aead_ctx) == 48);

void SecretRandom(uint8_t *to, size_t size)
{
	/* This asks the operating system, on Windows as well as on Linux. */
	std::random_device device;
	for (size_t i = 0; i < size; i++) to[i] = static_cast<uint8_t>(device());
}

Key HashPassword(std::string_view password, const Key &salt)
{
	Key hash;
	crypto_blake2b_keyed(hash.data(), hash.size(), salt.data(), salt.size(), reinterpret_cast<const uint8_t *>(password.data()), password.size());
	return hash;
}

bool IsSame(const Key &a, const Key &b) { return crypto_verify32(a.data(), b.data()) == 0; }

static crypto_aead_ctx Load(const std::array<uint64_t, 6> &from)
{
	crypto_aead_ctx context;
	std::memcpy(&context, from.data(), sizeof(context));
	return context;
}

Cipher::Cipher(const uint8_t *key, const Nonce &nonce)
{
	crypto_aead_ctx c;
	crypto_aead_init_x(&c, key, nonce.data());
	std::memcpy(this->context.data(), &c, sizeof(c));
	crypto_wipe(&c, sizeof(c));
}

Cipher::~Cipher() { crypto_wipe(this->context.data(), sizeof(this->context)); }

Mac Cipher::Encrypt(uint8_t *data, size_t size)
{
	crypto_aead_ctx c = Load(this->context);
	Mac mac;
	crypto_aead_write(&c, data, mac.data(), nullptr, 0, data, size);
	std::memcpy(this->context.data(), &c, sizeof(c));
	crypto_wipe(&c, sizeof(c));
	return mac;
}

bool Cipher::Decrypt(const Mac &mac, uint8_t *data, size_t size)
{
	crypto_aead_ctx c = Load(this->context);
	const bool good = crypto_aead_read(&c, data, mac.data(), nullptr, 0, data, size) == 0;
	std::memcpy(this->context.data(), &c, sizeof(c));
	crypto_wipe(&c, sizeof(c));
	return good;
}

KeyExchange::KeyExchange()
{
	SecretRandom(this->secret.data(), this->secret.size());
	SecretRandom(this->first_nonce.data(), this->first_nonce.size());
	SecretRandom(this->nonce.data(), this->nonce.size());
	crypto_x25519_public_key(this->own.data(), this->secret.data());
}

KeyExchange::~KeyExchange()
{
	crypto_wipe(this->secret.data(), this->secret.size());
	crypto_wipe(this->keys.data(), this->keys.size());
}

bool KeyExchange::Mix(const Key &peer, bool server, std::string_view password)
{
	Key shared;
	crypto_x25519(shared.data(), this->secret.data(), peer.data());
	/* Only somebody who wants to force a known key gets this. */
	if (std::all_of(shared.begin(), shared.end(), [](uint8_t v) { return v == 0; })) return false;
	const Key &first = server ? this->own : peer, &second = server ? peer : this->own;
	crypto_blake2b_ctx c;
	crypto_blake2b_init(&c, this->keys.size());
	crypto_blake2b_update(&c, shared.data(), shared.size());
	crypto_blake2b_update(&c, first.data(), first.size());
	crypto_blake2b_update(&c, second.data(), second.size());
	crypto_blake2b_update(&c, reinterpret_cast<const uint8_t *>(password.data()), password.size());
	crypto_blake2b_final(&c, this->keys.data());
	crypto_wipe(shared.data(), shared.size());
	return true;
}

Bytes KeyExchange::Challenge()
{
	ByteWriter io;
	io.Raw(this->own.data(), this->own.size());
	io.Raw(this->first_nonce.data(), this->first_nonce.size());
	return std::move(io.data);
}

bool KeyExchange::Respond(const Bytes &challenge, std::string_view password, Bytes &response)
{
	ByteReader in(challenge);
	Key peer;
	in.Raw(peer.data(), peer.size());
	in.Raw(this->first_nonce.data(), this->first_nonce.size());
	if (!in.Succeeded() || !this->Mix(peer, false, password)) return false;
	std::array<uint8_t, 8> message;
	SecretRandom(message.data(), message.size());
	Mac mac;
	crypto_aead_lock(message.data(), mac.data(), this->keys.data(), this->first_nonce.data(), this->own.data(), this->own.size(), message.data(), message.size());
	ByteWriter out;
	out.Raw(this->own.data(), this->own.size());
	out.Raw(mac.data(), mac.size());
	out.Raw(message.data(), message.size());
	response = std::move(out.data);
	return true;
}

bool KeyExchange::CheckResponse(const Bytes &response, std::string_view password)
{
	ByteReader in(response);
	Key peer;
	Mac mac;
	std::array<uint8_t, 8> message;
	in.Raw(peer.data(), peer.size());
	in.Raw(mac.data(), mac.size());
	in.Raw(message.data(), message.size());
	if (!in.Succeeded() || !this->Mix(peer, true, password)) return false;
	return crypto_aead_unlock(message.data(), mac.data(), this->keys.data(), this->first_nonce.data(), peer.data(), peer.size(), message.data(), message.size()) == 0;
}

Bytes KeyExchange::Accept() { return Bytes(this->nonce.begin(), this->nonce.end()); }

bool KeyExchange::Accepted(const Bytes &accept)
{
	ByteReader in(accept);
	in.Raw(this->nonce.data(), this->nonce.size());
	return in.Succeeded();
}

} // namespace rf::net

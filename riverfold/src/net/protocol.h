/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file protocol.h Messages between a server and its clients. Adapted from src/network/core/tcp_game.h of OpenTTD. */

#ifndef RIVERFOLD_NET_PROTOCOL_H
#define RIVERFOLD_NET_PROTOCOL_H

#include "../sim/save.h"
#include "../sim/world.h"
#include "bytes.h"

namespace rf::net {

template <> struct EnumLimit<StructureMode> { static constexpr uint8_t value = static_cast<uint8_t>(StructureMode::Tunnel); };
template <> struct EnumLimit<BrushMode> { static constexpr uint8_t value = static_cast<uint8_t>(BrushMode::Ramp); };
template <> struct EnumLimit<LoanChoice> { static constexpr uint8_t value = static_cast<uint8_t>(LoanChoice::Amount); };
template <> struct EnumLimit<OrderLoad> { static constexpr uint8_t value = static_cast<uint8_t>(OrderLoad::None); };
template <> struct EnumLimit<OrderUnload> { static constexpr uint8_t value = static_cast<uint8_t>(OrderUnload::None); };

/** End is what the model normally carries, in BuyShip. */
template <> struct EnumLimit<CargoType> { static constexpr uint8_t value = static_cast<uint8_t>(CargoType::End); };

using ClientID = uint32_t;
constexpr ClientID NOBODY = 0;
constexpr ClientID HOST = 1; ///< The player at the server.

constexpr CompanyID SPECTATOR = 0;
constexpr CompanyID NEW_COMPANY = 255;

constexpr uint16_t DEFAULT_PORT = 3969;
constexpr uint32_t PROTOCOL = 1; ///< Goes up when the messages change.

namespace limits {
	constexpr size_t MESSAGE = 4 << 20;    ///< Bytes of the largest message.
	constexpr size_t FIRST_MESSAGE = 1024; ///< The same, for somebody without access yet.
	constexpr size_t CLIENT_MESSAGE = 64 << 10; ///< The same, for one from a client.
	constexpr size_t FRAME = 1 << 20;      ///< Bytes of commands in one frame. What does not fit waits for the next one.
	/* What a server hears of each client. Adapted from network.bytes_per_frame and bytes_per_frame_burst. */
	constexpr size_t HEAR_PER_FRAME = 4 << 10;
	constexpr size_t HEAR_AT_ONCE = 128 << 10;
	constexpr size_t MESSAGE_COST = 64;    ///< Counts with the bytes of each message.
	constexpr size_t HARD_MESSAGE_COST = 1024; ///< For one that everybody hears about, or with a password.
	constexpr uint32_t WRONG_PASSWORDS = 8; ///< From one address in a minute.
	constexpr size_t MAP_PART = 64 << 10;
	constexpr size_t MAP = 512 << 20;      ///< Bytes of the largest world.
	constexpr size_t NAME = 24;            ///< Characters could take more bytes, but this counts bytes.
	constexpr size_t CHAT = 900;
	constexpr size_t PASSWORD = 64;
}

/** The first ones keep their number, so that any two versions can tell each other that they differ. */
enum class MessageType : uint8_t {
	Hello,       ///< Client: my version, and what I want.
	Refuse,      ///< Server: no, and why. Also later, when somebody must leave.
	Info,        ///< Server: what game this is.
	Challenge,   ///< Server: start of the exchange of keys.
	Response,    ///< Client: the other half, which only works with the right password.
	Accept,      ///< Server: from here on everything is encrypted.

	Identify,    ///< Client: my name.
	Welcome,     ///< Server: your number.
	MapBegin,    ///< Server: size of the world that comes.
	MapPart,
	MapEnd,
	Ready,       ///< Client: I have the world.
	Frame,       ///< Server: do these commands, and then one step.
	Ack,         ///< Client: I am this far.
	OutOfStep,   ///< Client: my world is not the same any more.
	Request,     ///< Client: please do this command for my company.
	Rejected,    ///< Server: no, and why.
	Players,     ///< Server: everybody, and which companies have a password.
	Move,        ///< Client: I want to play for another company.
	Password,    ///< Client: a new password for my company.
	Chat,
	Rename,      ///< Client: another name.
	Leave,
	End
};

enum class Purpose : uint8_t { Join, Info, End };

struct HelloMessage { uint32_t protocol = PROTOCOL; uint32_t version = SAVE_VERSION; uint32_t commands = std::variant_size_v<Command>; Purpose purpose = Purpose::Join; };
struct RefuseMessage { std::string reason; };
struct InfoMessage {
	std::string name;
	uint32_t protocol = PROTOCOL;
	uint32_t version = SAVE_VERSION;
	uint32_t commands = std::variant_size_v<Command>;
	bool password = false;
	uint32_t players = 0, most_players = 0;
	uint32_t companies = 0, most_companies = 0;
	int32_t width = 0, height = 0; ///< Of the map, in km.
	int32_t year = 0;

	/** Can this program join that game? */
	bool Fits() const { return this->protocol == PROTOCOL && this->version == SAVE_VERSION && this->commands == std::variant_size_v<Command>; }
};
struct IdentifyMessage { std::string name; };
struct WelcomeMessage { ClientID you = NOBODY; std::string server; };
struct MapBeginMessage { uint32_t size = 0; };
struct AckMessage { uint32_t frame = 0; };
struct RequestMessage { uint32_t number = 0; Command command; };
struct RejectedMessage { uint32_t number = 0; std::string reason; };
struct MoveMessage { CompanyID company = SPECTATOR; std::string password; };
struct PasswordMessage { std::string password; };
struct RenameMessage { std::string name; };

/** Command that everybody does in the same frame. */
struct FrameCommand {
	ClientID client = NOBODY;
	uint32_t number = 0; ///< Given by that client.
	CompanyID company = FIRST_COMPANY;
	Command command;
};

struct FrameMessage {
	uint32_t frame = 0;
	bool paused = false;       ///< Commands, but no step.
	bool forget_edits = false; ///< Somebody joins, and does not know what could be undone.
	uint64_t check = 0;        ///< World::QuickHash() before the commands, or 0.
	uint64_t full_check = 0;   ///< World::Hash(), or 0.
	std::vector<FrameCommand> commands;
};

struct Player {
	ClientID id = NOBODY;
	std::string name;
	CompanyID company = SPECTATOR;
	bool playing = false; ///< False while the world is on its way.
};

struct PlayersMessage {
	std::vector<Player> players;
	std::vector<CompanyID> locked; ///< Companies with a password.
};

enum class ChatTo : uint8_t { Everybody, Company, Player, End };
struct ChatMessage {
	ChatTo to = ChatTo::Everybody;
	uint32_t whom = 0; ///< Company or player.
	ClientID from = NOBODY; ///< Filled in by the server.
	std::string text;
};

template <typename T>
Bytes Pack(T message)
{
	ByteWriter io;
	Value(io, message);
	return std::move(io.data);
}

template <typename T>
bool Unpack(const Bytes &data, T &message)
{
	ByteReader io(data);
	Value(io, message);
	return io.Succeeded();
}

/** Take away what does not belong in a line of text, and cut it off without breaking a character. */
std::string CleanText(std::string text, size_t most);

} // namespace rf::net

#endif /* RIVERFOLD_NET_PROTOCOL_H */

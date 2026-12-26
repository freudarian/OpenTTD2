/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file server.h The computer that decides what happens in a game with several players. Adapted from src/network/network_server.cpp of OpenTTD. */

#ifndef RIVERFOLD_NET_SERVER_H
#define RIVERFOLD_NET_SERVER_H

#include <deque>
#include <map>
#include <set>

#include "link.h"

namespace rf::net {

/** Something that the game can show. */
enum class EventKind : uint8_t {
	Done,        ///< A command of this player: number and result.
	Chat,        ///< From who, to whom, and the text.
	Joined,
	Left,        ///< With the reason in the text.
	Moved,       ///< Somebody plays for another company now.
	Renamed,     ///< With the old name in the text.
	NewWorld,    ///< Client: the world is another one now, so forget everything about the old one.
	Closed,      ///< Client: the connection is gone, with the reason in the text.
};

struct Event {
	EventKind kind = EventKind::Done;
	Player player = {};      ///< Who it is about.
	uint32_t number = 0;     ///< Of the command.
	CommandResult result = {};
	ChatMessage chat = {};
	std::string text = {};
};

struct ServerSettings {
	std::string name = "Riverfold";
	std::string password;            ///< Nobody needs one when this is empty.
	std::string host_name = "Host";
	bool dedicated = false;          ///< Nobody plays at the server itself.
	uint32_t max_clients = 25;
	uint32_t max_companies = 15;
	uint32_t min_players = 0;        ///< Pause while fewer than this play for a company.
	bool pause_on_join = true;       ///< Wait for somebody who joins.
	uint32_t commands_per_frame = 4; ///< From each client.
	uint32_t max_waiting_commands = 64;
	/* In frames of 1/20 s. */
	uint32_t check_every = 100;      ///< Compare the worlds.
	uint32_t full_check_every = 0;   ///< Compare everything, which takes longer. 0: never.
	uint32_t max_hello = 200;        ///< To get access.
	uint32_t max_loading = 2400;     ///< To receive and load the world.
	uint32_t max_lag = 400;
	/* In months. 0: never. */
	uint32_t clean_after = 0;        ///< Close a company that nobody played for this long.
	uint32_t clean_empty_after = 0;  ///< The same for one without vehicles.
};

class Server {
public:
	/** @param world Stays with the caller, but from now on only the server changes it. */
	Server(World &world, ServerSettings settings);
	~Server();

	void Add(std::unique_ptr<Link> link); ///< A client that connects.
	/** Do one frame: hear the clients, tell everybody what happens, and do it. Call this 20 times per second. */
	void Step();
	/** Only hear and answer the clients. Step() does this too. */
	void Pump();

	/** Do something for the company of the host, in the next frame. @return Number that comes back in an event. */
	uint32_t Execute(Command command);
	void SetPaused(bool paused) { this->paused = paused; }
	bool IsPaused() const; ///< Also while somebody joins.
	void Chat(ChatTo to, uint32_t whom, const std::string &text);
	std::string MoveHost(CompanyID company, const std::string &password = {}); ///< @return Why not, or nothing.
	void SetCompanyPassword(CompanyID company, const std::string &password); ///< An empty one opens the company.
	void Kick(ClientID client, const std::string &reason);
	void Ban(ClientID client, const std::string &reason); ///< Nobody can come back from that address.
	void Unban(const std::string &address) { this->banned.erase(address); }
	const std::set<std::string> &Banned() const { return this->banned; }
	void Shutdown(const std::string &reason);

	const std::vector<Player> &Players() const { return this->players.players; }
	const std::vector<CompanyID> &LockedCompanies() const { return this->players.locked; }
	CompanyID HostCompany() const { return this->host.company; }
	uint32_t Lag(ClientID client) const; ///< Frames.
	uint32_t Frame() const { return this->frame; }
	std::vector<Event> TakeEvents() { return std::exchange(this->events, {}); }

private:
	enum class State : uint8_t {
		Hello,    ///< It has not said what it wants.
		Keys,
		Name,
		WantsMap,
		Loading,  ///< The world is on its way. Frames follow it.
		Playing,
	};
	struct Waiting {
		uint32_t number;
		Command command;
		size_t size; ///< Bytes.
	};
	struct Client {
		Channel channel;
		KeyExchange keys;
		State state = State::Hello;
		Player player;
		std::deque<Waiting> commands;
		uint32_t since = 0;    ///< Frame in which the state began.
		uint32_t acked = 0;    ///< Last frame that it did.
		uint32_t resyncs = 0;  ///< Worlds that it needed again.
		uint32_t resynced = 0; ///< Frame of the last one.
		uint32_t chats = 0;    ///< Since a while.
		size_t may_send = limits::HEAR_AT_ONCE; ///< Bytes that the server still hears now. The rest waits.

		explicit Client(std::unique_ptr<Link> link) : channel(std::move(link)) {}
		bool HasMap() const { return this->state >= State::Loading; }
	};
	struct Lock {
		Key salt, hash;
	};

	World &world;
	ServerSettings settings;
	std::map<ClientID, std::unique_ptr<Client>> clients;
	std::map<ClientID, std::string> leaving; ///< Clients that go when it is safe, with the reason.
	std::map<CompanyID, Lock> locks;
	std::map<ClientID, std::string> founding; ///< Who gets a new company in the next frame, with its password.
	Player host;
	std::deque<Waiting> host_commands;
	PlayersMessage players;
	std::set<std::string> banned;
	std::map<std::string, uint32_t> wrong_passwords; ///< In this minute, for each address.
	std::vector<Event> events;
	ClientID next_client = HOST + 1;
	uint32_t next_number = 1;
	uint32_t frame = 0;
	std::map<CompanyID, uint32_t> months_empty;
	uint64_t cleaned = 0;  ///< Step in which it last looked for companies that nobody plays for.
	std::vector<CompanyID> Unused();
	bool paused = false;
	bool closed = false;

	uint32_t Ticks() const { return this->frame_calls; }
	uint32_t frame_calls = 0; ///< Goes on in every Step().

	template <typename T>
	void SendAll(MessageType type, const T &message);
	void Handle(ClientID id, Client &client, const Message &message);
	void HandleHello(ClientID id, Client &client, const Message &message);
	void Enter(Client &client, State state);
	void Drop(ClientID id, const std::string &reason);
	void RemoveLeaving();
	void CheckTimes();
	void SendMaps();
	void UpdatePlayers();
	void CheckCompanies();
	bool Exists(CompanyID company) const { return company >= 1 && company <= this->world.Companies().size() && !this->world.GetCompany(company).gone; }
	std::string UniqueName(const std::string &wanted, ClientID self) const;
	std::string CompanyNameFor(const Player &player) const;
	std::string Move(Player &player, CompanyID company, const std::string &password);
	std::string AddressOf(ClientID id) const;
	void Lockup(CompanyID company, const std::string &password);
	void Deliver(ChatMessage chat, const Player &from);
	Player *FindPlayer(ClientID id);
	InfoMessage Info() const;
};

} // namespace rf::net

#endif /* RIVERFOLD_NET_SERVER_H */

/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file client.h A computer that plays in the game of a server. Adapted from src/network/network_client.cpp of OpenTTD. */

#ifndef RIVERFOLD_NET_CLIENT_H
#define RIVERFOLD_NET_CLIENT_H

#include "server.h"

namespace rf::net {

enum class ClientState : uint8_t {
	Connecting,
	Entering,  ///< Exchanging keys and names.
	Receiving, ///< The world is on its way.
	Playing,
	Closed,    ///< See Client::Problem().
};

class Client {
public:
	/** @param link From Connect(), which can still be busy. */
	Client(std::unique_ptr<Link> link, std::string name, std::string password = {});
	~Client();

	/**
	 * Hear the server and do the frames that it sent. Call this 20 times per second.
	 * @param most Frames to do in one go, to catch up when this computer is behind.
	 * @return Frames done.
	 */
	uint32_t Step(uint32_t most = 10);

	ClientState State() const { return this->state; }
	const std::string &Problem() const { return this->problem; }
	/** Part of the world that has come in, from 0 to 1. */
	double Progress() const { return this->map_size == 0 ? 0 : static_cast<double>(this->map.size()) / this->map_size; }
	/** The world, or nullptr before it is there. It becomes another one with EventKind::NewWorld. Only look at it. */
	const World *GetWorld() const { return this->world.get(); }
	const std::string &ServerName() const { return this->server; }

	/** Ask the server to do something for the company of this player. @return Number that comes back in an event. */
	uint32_t Execute(Command command);
	void MoveTo(CompanyID company, const std::string &password = {}); ///< Also SPECTATOR and NEW_COMPANY.
	void SetCompanyPassword(const std::string &password);
	void Chat(ChatTo to, uint32_t whom, const std::string &text);
	void Rename(const std::string &name);
	void Leave();

	ClientID ID() const { return this->id; }
	CompanyID Company() const;
	bool IsPaused() const { return this->paused; }
	size_t Behind() const { return this->frames.size(); } ///< Frames that wait.
	const std::vector<Player> &Players() const { return this->players.players; }
	const std::vector<CompanyID> &LockedCompanies() const { return this->players.locked; }
	std::vector<Event> TakeEvents() { return std::exchange(this->events, {}); }

	World *WorldForTests() { return this->world.get(); }

private:
	Channel channel;
	KeyExchange keys;
	std::string name, password, server, problem;
	ClientState state = ClientState::Connecting;
	std::unique_ptr<World> world;
	Bytes map;
	size_t map_size = 0;
	bool map_open = false;   ///< Parts of a world are coming in.
	bool wants_map = true;   ///< Frames mean nothing until the next world.
	std::deque<FrameMessage> frames;
	uint32_t last_frame = 0;
	uint32_t next_number = 1;
	ClientID id = NOBODY;
	bool paused = false;
	PlayersMessage players;
	std::vector<Event> events;

	void Hear();
	bool Handle(const Message &message);
	bool HandleMap(const Message &message);
	void DoFrame(FrameMessage &frame);
	void Close(const std::string &reason);
	void TakePlayers(PlayersMessage now);
	bool IsInside() const { return this->state == ClientState::Receiving || this->state == ClientState::Playing; }
};

/** Asks a server what game it has. */
class InfoQuery {
public:
	explicit InfoQuery(std::unique_ptr<Link> link);
	/** Call this until it returns something, or until IsDone(). */
	std::optional<InfoMessage> Step();
	bool IsDone() const { return this->done; }

private:
	Channel channel;
	bool done = false;
};

} // namespace rf::net

#endif /* RIVERFOLD_NET_CLIENT_H */

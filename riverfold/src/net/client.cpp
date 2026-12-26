/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file client.cpp A computer that plays in the game of a server. */

#include "client.h"

#include <algorithm>

namespace rf::net {

Client::Client(std::unique_ptr<Link> link, std::string name, std::string password) : channel(std::move(link)), name(std::move(name)), password(std::move(password))
{
	this->channel.SetLimit(limits::MESSAGE);
	this->channel.Send(MessageType::Hello, HelloMessage{});
}

Client::~Client() { this->Leave(); }

void Client::Leave()
{
	if (this->IsInside()) this->channel.Send(MessageType::Leave, Bytes{});
	this->Close("You left the game.");
}

void Client::Close(const std::string &reason)
{
	if (this->state == ClientState::Closed) return;
	this->state = ClientState::Closed;
	this->problem = reason;
	this->channel.GetLink().Close();
	this->frames.clear();
	this->events.push_back({EventKind::Closed, {}, 0, {}, {}, reason});
}

CompanyID Client::Company() const
{
	auto me = std::find_if(this->players.players.begin(), this->players.players.end(), [this](const Player &p) { return p.id == this->id; });
	return me == this->players.players.end() ? SPECTATOR : me->company;
}

void Client::Hear()
{
	this->channel.GetLink().Pump();
	while (this->state != ClientState::Closed) {
		/* What came in before the connection closed still counts. */
		const std::optional<Message> message = this->channel.Next();
		if (!message.has_value()) break;
		if (!this->Handle(*message)) this->Close("The server said something strange.");
	}
	if (!this->channel.GetLink().IsOpen()) this->Close(this->state == ClientState::Connecting ? "The server does not answer." : "The connection is lost.");
}

/** @return False when the message makes no sense. */
bool Client::Handle(const Message &message)
{
	switch (message.type) {
		case MessageType::Refuse: {
			RefuseMessage refuse;
			if (!Unpack(message.data, refuse)) return false;
			this->Close(CleanText(refuse.reason, limits::CHAT));
			return true;
		}
		case MessageType::Challenge: {
			Bytes response;
			if (this->state != ClientState::Connecting || !this->keys.Respond(message.data, this->password, response)) return false;
			this->channel.Send(MessageType::Response, response);
			this->state = ClientState::Entering;
			return true;
		}
		case MessageType::Accept:
			if (this->state != ClientState::Entering || !this->keys.Accepted(message.data)) return false;
			this->channel.Encrypt(this->keys.ToServer(), this->keys.ToClient());
			this->channel.Send(MessageType::Identify, IdentifyMessage{this->name});
			return true;
		case MessageType::Welcome: {
			WelcomeMessage welcome;
			if (this->state != ClientState::Entering || !Unpack(message.data, welcome)) return false;
			this->id = welcome.you;
			this->server = CleanText(welcome.server, 80);
			this->state = ClientState::Receiving;
			return true;
		}
		default: break;
	}
	if (!this->IsInside()) return false;
	switch (message.type) {
		case MessageType::MapBegin:
		case MessageType::MapPart:
		case MessageType::MapEnd:
			return this->HandleMap(message);

		case MessageType::Frame: {
			if (this->wants_map) return true;
			FrameMessage frame;
			if (!Unpack(message.data, frame)) return false;
			this->frames.push_back(std::move(frame));
			return true;
		}
		case MessageType::Players: {
			PlayersMessage now;
			if (!Unpack(message.data, now)) return false;
			this->TakePlayers(std::move(now));
			return true;
		}
		case MessageType::Rejected: {
			RejectedMessage rejected;
			if (!Unpack(message.data, rejected)) return false;
			this->events.push_back({EventKind::Done, {}, rejected.number, {CleanText(rejected.reason, limits::CHAT)}});
			return true;
		}
		case MessageType::Chat: {
			ChatMessage chat;
			if (!Unpack(message.data, chat)) return false;
			Event event{EventKind::Chat, {}, 0, {}, chat};
			event.player.id = chat.from;
			for (const Player &p : this->players.players) {
				if (p.id == chat.from) event.player = p;
			}
			this->events.push_back(std::move(event));
			return true;
		}
		default: return false;
	}
}

bool Client::HandleMap(const Message &message)
{
	if (message.type == MessageType::MapBegin) {
		MapBeginMessage begin;
		if (!Unpack(message.data, begin) || begin.size > limits::MAP) return false;
		this->map.clear();
		this->map_size = begin.size;
		this->map_open = true;
		return true;
	}
	if (!this->map_open) return false;
	if (message.type == MessageType::MapPart) {
		if (this->map.size() + message.data.size() > this->map_size) return false;
		this->map.insert(this->map.end(), message.data.begin(), message.data.end());
		return true;
	}
	this->map_open = false;
	std::string error;
	std::unique_ptr<World> next = this->map.size() == this->map_size ? UnpackWorld(this->map, error) : nullptr;
	this->map = {};
	if (next == nullptr) {
		this->Close("The world did not arrive in one piece. " + error);
		return true;
	}
	this->world = std::move(next);
	this->wants_map = false;
	this->frames.clear();
	this->last_frame = 0;
	this->state = ClientState::Playing;
	this->channel.Send(MessageType::Ready, Bytes{});
	this->events.push_back({EventKind::NewWorld});
	return true;
}

/** Tell the game who came, left or changed. */
void Client::TakePlayers(PlayersMessage now)
{
	auto find = [](const std::vector<Player> &in, ClientID id) {
		auto it = std::find_if(in.begin(), in.end(), [id](const Player &p) { return p.id == id; });
		return it == in.end() ? nullptr : &*it;
	};
	for (Player &p : now.players) p.name = CleanText(p.name, limits::NAME + 8);
	for (const Player &p : now.players) {
		const Player *old = find(this->players.players, p.id);
		if (p.playing && (old == nullptr || !old->playing)) this->events.push_back({EventKind::Joined, p});
		if (old == nullptr) continue;
		if (old->company != p.company) this->events.push_back({EventKind::Moved, p});
		if (old->name != p.name) this->events.push_back({EventKind::Renamed, p, 0, {}, {}, old->name});
	}
	for (const Player &p : this->players.players) {
		if (p.playing && find(now.players, p.id) == nullptr) this->events.push_back({EventKind::Left, p});
	}
	this->players = std::move(now);
}

void Client::DoFrame(FrameMessage &frame)
{
	World &w = *this->world;
	if (frame.forget_edits) w.ForgetEdits();
	const bool same = (this->last_frame == 0 || frame.frame == this->last_frame + 1) && (frame.check == 0 || frame.check == w.QuickHash()) && (frame.full_check == 0 || frame.full_check == w.Hash());
	if (!same) {
		/* Get the world again. OpenTTD sends the player away here. */
		this->wants_map = true;
		this->frames.clear();
		this->state = ClientState::Receiving;
		this->map_size = 0;
		this->channel.Send(MessageType::OutOfStep, AckMessage{frame.frame});
		return;
	}
	this->last_frame = frame.frame;
	this->paused = frame.paused;
	for (FrameCommand &c : frame.commands) {
		CommandResult result = w.Execute(c.command, c.company);
		if (c.client == this->id && c.company != SPECTATOR) this->events.push_back({EventKind::Done, {}, c.number, std::move(result)});
	}
	if (!frame.paused) w.Tick();
	if (frame.frame % 10 == 0) this->channel.Send(MessageType::Ack, AckMessage{frame.frame});
}

uint32_t Client::Step(uint32_t most)
{
	this->Hear();
	/* A few frames in store hide small delays, so only a longer row is worked away. */
	const size_t waiting = this->frames.size();
	uint32_t goal = waiting == 0 ? 0 : 1 + static_cast<uint32_t>(waiting / 5);
	goal = std::min(goal, most);
	uint32_t done = 0;
	for (; done < goal && !this->frames.empty(); done++) {
		FrameMessage frame = std::move(this->frames.front());
		this->frames.pop_front();
		this->DoFrame(frame);
	}
	return done;
}

uint32_t Client::Execute(Command command)
{
	const uint32_t number = this->next_number++;
	const Bytes request = Pack(RequestMessage{number, std::move(command)});
	if (!this->IsInside()) {
		this->events.push_back({EventKind::Done, {}, number, {"You are not in a game."}});
	} else if (request.size() >= limits::CLIENT_MESSAGE) {
		this->events.push_back({EventKind::Done, {}, number, {"This is too much at once."}});
	} else {
		this->channel.Send(MessageType::Request, request);
	}
	return number;
}

void Client::MoveTo(CompanyID company, const std::string &with)
{
	if (this->IsInside()) this->channel.Send(MessageType::Move, MoveMessage{company, with.substr(0, limits::PASSWORD)});
}

void Client::SetCompanyPassword(const std::string &with)
{
	if (this->IsInside()) this->channel.Send(MessageType::Password, PasswordMessage{with.substr(0, limits::PASSWORD)});
}

void Client::Chat(ChatTo to, uint32_t whom, const std::string &text)
{
	if (this->IsInside()) this->channel.Send(MessageType::Chat, ChatMessage{to, whom, this->id, CleanText(text, limits::CHAT)});
}

void Client::Rename(const std::string &to)
{
	if (this->IsInside()) this->channel.Send(MessageType::Rename, RenameMessage{CleanText(to, limits::NAME)});
}

InfoQuery::InfoQuery(std::unique_ptr<Link> link) : channel(std::move(link))
{
	HelloMessage hello;
	hello.purpose = Purpose::Info;
	this->channel.Send(MessageType::Hello, hello);
}

std::optional<InfoMessage> InfoQuery::Step()
{
	if (this->done) return {};
	this->channel.GetLink().Pump();
	const std::optional<Message> message = this->channel.Next();
	if (!message.has_value()) {
		this->done = !this->channel.GetLink().IsOpen();
		return {};
	}
	this->done = true;
	this->channel.GetLink().Close();
	InfoMessage info;
	if (message->type != MessageType::Info || !Unpack(message->data, info)) return {};
	info.name = CleanText(info.name, 80);
	return info;
}

} // namespace rf::net

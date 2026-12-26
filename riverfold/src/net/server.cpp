/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file server.cpp The computer that decides what happens in a game with several players. */

#include "server.h"

#include <algorithm>

namespace rf::net {

/** Commands that change the rules or names for everybody, like CommandFlag::Server in OpenTTD. FoundCompany comes from Move() instead. */
static bool IsOnlyForHost(const Command &c)
{
	return std::holds_alternative<ChangeSetting>(c) || std::holds_alternative<RenameModel>(c) || std::holds_alternative<RenameTown>(c) || std::holds_alternative<FoundCompany>(c) || std::holds_alternative<CloseCompany>(c);
}

static const char *const TOO_MANY_GUESSES = "There were too many wrong passwords. Try again in a minute.";

Server::Server(World &world, ServerSettings settings) : world(world), settings(std::move(settings))
{
	this->host.id = HOST;
	this->host.name = CleanText(this->settings.host_name, limits::NAME);
	this->host.playing = true;
	this->host.company = !this->settings.dedicated && this->Exists(FIRST_COMPANY) ? FIRST_COMPANY : SPECTATOR;
	this->UpdatePlayers();
}

Server::~Server() { this->Shutdown("The server has stopped."); }

void Server::Shutdown(const std::string &reason)
{
	for (auto &[id, c] : this->clients) {
		c->channel.Send(MessageType::Refuse, RefuseMessage{reason});
		c->channel.GetLink().Close();
	}
	this->clients.clear();
	this->closed = true;
}

template <typename T>
void Server::SendAll(MessageType type, const T &message)
{
	const Bytes data = Pack(message);
	for (auto &[id, c] : this->clients) {
		if (c->HasMap()) c->channel.Send(type, data);
	}
}

void Server::Enter(Client &client, State state)
{
	client.state = state;
	client.since = this->Ticks();
}

void Server::Add(std::unique_ptr<Link> link)
{
	if (this->closed) return;
	auto client = std::make_unique<Client>(std::move(link));
	if (this->banned.contains(client->channel.GetLink().Address())) {
		client->channel.Send(MessageType::Refuse, RefuseMessage{"You cannot join this game any more."});
		client->channel.GetLink().Close();
		return;
	}
	/* Some more than can play, for those who only ask what game this is. */
	if (this->clients.size() >= this->settings.max_clients + 10) return client->channel.GetLink().Close();
	this->Enter(*client, State::Hello);
	client->player.id = this->next_client++;
	const ClientID id = client->player.id;
	this->clients.emplace(id, std::move(client));
}

InfoMessage Server::Info() const
{
	InfoMessage info;
	info.name = this->settings.name;
	info.password = !this->settings.password.empty();
	info.players = static_cast<uint32_t>(this->players.players.size());
	info.most_players = this->settings.max_clients + (this->settings.dedicated ? 0 : 1);
	info.companies = this->world.CountCompanies();
	info.most_companies = this->settings.max_companies;
	const MapSize size = this->world.GetLand().Size();
	info.width = size.width;
	info.height = size.height;
	info.year = static_cast<int32_t>(this->world.Year());
	return info;
}

void Server::HandleHello(ClientID id, Client &client, const Message &message)
{
	auto &channel = client.channel;
	if (client.state == State::Hello && message.type == MessageType::Hello) {
		/* A version with other messages can still read the start. */
		HelloMessage hello;
		ByteReader io(message.data);
		Value(io, hello);
		if (io.Failed()) return this->Drop(id, "This is not a player.");
		if (hello.purpose == Purpose::Info) {
			channel.Send(MessageType::Info, this->Info());
			return this->Drop(id, {});
		}
		if (hello.protocol != PROTOCOL || hello.version != SAVE_VERSION || hello.commands != std::variant_size_v<Command>) return this->Drop(id, "The server has another version of Riverfold.");
		channel.Send(MessageType::Challenge, client.keys.Challenge());
		return this->Enter(client, State::Keys);
	}
	if (client.state == State::Keys && message.type == MessageType::Response) {
		uint32_t &wrong = this->wrong_passwords[channel.GetLink().Address()];
		if (wrong >= limits::WRONG_PASSWORDS && !this->settings.password.empty()) return this->Drop(id, TOO_MANY_GUESSES);
		if (!client.keys.CheckResponse(message.data, this->settings.password)) {
			wrong++;
			return this->Drop(id, "The password is wrong.");
		}
		channel.Send(MessageType::Accept, client.keys.Accept());
		channel.Encrypt(client.keys.ToClient(), client.keys.ToServer());
		return this->Enter(client, State::Name);
	}
	IdentifyMessage identify;
	if (client.state != State::Name || message.type != MessageType::Identify || !Unpack(message.data, identify)) return this->Drop(id, "This is not a player.");
	const size_t inside = static_cast<size_t>(std::count_if(this->clients.begin(), this->clients.end(), [](const auto &c) { return c.second->state > State::Name; }));
	if (inside >= this->settings.max_clients) return this->Drop(id, "The server is full.");
	client.player.name = this->UniqueName(identify.name, id);
	channel.SetLimit(limits::CLIENT_MESSAGE);
	channel.Send(MessageType::Welcome, WelcomeMessage{id, this->settings.name});
	this->Enter(client, State::WantsMap);
}

void Server::Handle(ClientID id, Client &client, const Message &message)
{
	if (client.state <= State::Name) return this->HandleHello(id, client, message);
	Player &player = client.player;
	switch (message.type) {
		case MessageType::Ready:
			if (client.state != State::Loading) break;
			this->Enter(client, State::Playing);
			client.acked = this->frame;
			if (!player.playing) {
				player.playing = true;
				this->UpdatePlayers();
				this->events.push_back({EventKind::Joined, player});
			}
			return;

		case MessageType::Ack: {
			AckMessage ack;
			if (!Unpack(message.data, ack) || ack.frame > this->frame) break;
			client.acked = std::max(client.acked, ack.frame);
			return;
		}

		case MessageType::OutOfStep:
			if (client.state == State::WantsMap) return;
			/* It is no fun to play when this happens all the time. */
			if (this->Ticks() - client.resynced > 12000) client.resyncs = 0;
			client.resynced = this->Ticks();
			if (++client.resyncs > 3) return this->Drop(id, "The worlds do not stay the same.");
			return this->Enter(client, State::WantsMap);

		case MessageType::Request: {
			RequestMessage request;
			if (!Unpack(message.data, request)) break;
			const char *problem = nullptr;
			if (player.company == SPECTATOR) problem = "You only watch this game.";
			if (IsOnlyForHost(request.command)) problem = "Only the host can do this.";
			if (problem != nullptr) return client.channel.Send(MessageType::Rejected, RejectedMessage{request.number, problem});
			if (client.commands.size() >= this->settings.max_waiting_commands) return this->Drop(id, "You did too much at the same time.");
			client.commands.push_back({request.number, std::move(request.command), message.data.size()});
			return;
		}

		case MessageType::Move: {
			MoveMessage move;
			if (!Unpack(message.data, move)) break;
			if (std::string problem = this->Move(player, move.company, move.password); !problem.empty()) client.channel.Send(MessageType::Rejected, RejectedMessage{0, std::move(problem)});
			return;
		}

		case MessageType::Password: {
			PasswordMessage password;
			if (!Unpack(message.data, password) || password.password.size() > limits::PASSWORD) break;
			if (player.company != SPECTATOR) this->SetCompanyPassword(player.company, password.password);
			return;
		}

		case MessageType::Chat: {
			ChatMessage chat;
			if (!Unpack(message.data, chat)) break;
			if (++client.chats > 20) return; // Reset in CheckTimes().
			return this->Deliver(std::move(chat), player);
		}

		case MessageType::Rename: {
			RenameMessage rename;
			if (!Unpack(message.data, rename)) break;
			if (++client.chats > 20) return;
			const std::string old = std::exchange(player.name, this->UniqueName(rename.name, id));
			this->UpdatePlayers();
			this->events.push_back({EventKind::Renamed, player, 0, {}, {}, old});
			return;
		}

		case MessageType::Leave: return this->Drop(id, {});
		default: break;
	}
	this->Drop(id, "The server did not understand this player.");
}

void Server::Drop(ClientID id, const std::string &reason) { this->leaving.emplace(id, reason); }

void Server::RemoveLeaving()
{
	bool changed = false;
	for (const auto &[id, reason] : std::exchange(this->leaving, {})) {
		auto it = this->clients.find(id);
		if (it == this->clients.end()) continue;
		Client &c = *it->second;
		if (!reason.empty()) c.channel.Send(MessageType::Refuse, RefuseMessage{reason});
		c.channel.GetLink().Close();
		if (c.player.playing) this->events.push_back({EventKind::Left, c.player, 0, {}, {}, reason});
		changed |= c.state > State::Name;
		this->founding.erase(id);
		this->clients.erase(it);
	}
	if (changed) this->UpdatePlayers();
}

void Server::Pump()
{
	for (auto &[id, c] : this->clients) {
		c->channel.GetLink().Pump();
		while (!this->leaving.contains(id) && c->may_send > 0) {
			const std::optional<Message> message = c->channel.Next();
			if (!message.has_value()) break;
			const bool hard = message->type == MessageType::Move || message->type == MessageType::Password || message->type == MessageType::Rename;
			c->may_send -= std::min(c->may_send, message->data.size() + (hard ? limits::HARD_MESSAGE_COST : limits::MESSAGE_COST));
			this->Handle(id, *c, *message);
		}
		if (!c->channel.GetLink().IsOpen()) this->Drop(id, {});
	}
	this->RemoveLeaving();
}

/** Clients that are too slow must not stop the others, as in NetworkServer_Tick(). */
void Server::CheckTimes()
{
	if (this->Ticks() % 1200 == 0) this->wrong_passwords.clear();
	for (auto &[id, c] : this->clients) {
		const uint32_t past = this->Ticks() - c->since;
		if (this->Ticks() % 200 == 0) c->chats = 0;
		if (c->state <= State::Name && past > this->settings.max_hello) this->Drop(id, "This took too long.");
		if (c->state == State::Loading && past > this->settings.max_loading) this->Drop(id, "It took too long to load the world.");
		if (c->state == State::Playing && this->frame - c->acked > this->settings.max_lag) this->Drop(id, "The connection is too slow.");
		if (c->channel.GetLink().Unsent() > limits::MAP) this->Drop(id, "The connection is too slow.");
	}
	this->RemoveLeaving();
}

uint32_t Server::Lag(ClientID client) const
{
	auto it = this->clients.find(client);
	return it == this->clients.end() || it->second->state != State::Playing ? 0 : this->frame - it->second->acked;
}

/** Send the world to everybody who needs it. The frames that follow are for them too. */
void Server::SendMaps()
{
	const Bytes save = PackWorld(this->world);
	for (auto &[id, c] : this->clients) {
		if (c->state != State::WantsMap) continue;
		c->channel.Send(MessageType::MapBegin, MapBeginMessage{static_cast<uint32_t>(save.size())});
		for (size_t at = 0; at < save.size(); at += limits::MAP_PART) {
			c->channel.Send(MessageType::MapPart, Bytes(save.begin() + static_cast<ptrdiff_t>(at), save.begin() + static_cast<ptrdiff_t>(std::min(save.size(), at + limits::MAP_PART))));
		}
		c->channel.Send(MessageType::MapEnd, Bytes{});
		c->channel.Send(MessageType::Players, this->players);
		this->Enter(*c, State::Loading);
	}
}

bool Server::IsPaused() const
{
	if (this->paused) return true;
	if (this->settings.min_players > 0) {
		auto plays = [](const Player &p) { return p.playing && p.company != SPECTATOR; };
		const auto playing = std::count_if(this->clients.begin(), this->clients.end(), [&](const auto &c) { return plays(c.second->player); }) + (!this->settings.dedicated && plays(this->host) ? 1 : 0);
		if (static_cast<uint32_t>(playing) < this->settings.min_players) return true;
	}
	return this->settings.pause_on_join && std::any_of(this->clients.begin(), this->clients.end(), [](const auto &c) { return c.second->state == State::Loading; });
}

/** Companies that nobody plays for since a while. Adapted from NetworkAutoCleanCompanies(). */
std::vector<CompanyID> Server::Unused()
{
	std::vector<CompanyID> unused;
	const uint64_t now = this->world.TickCount();
	if ((this->settings.clean_after == 0 && this->settings.clean_empty_after == 0) || now == 0 || now % calendar::MONTH != 0 || now == this->cleaned) return unused;
	this->cleaned = now;
	for (CompanyID id = 1; id <= this->world.Companies().size(); id++) {
		const Company &c = this->world.GetCompany(id);
		const bool played = this->host.company == id || std::any_of(this->clients.begin(), this->clients.end(), [id](const auto &client) { return client.second->player.company == id; });
		if (c.gone || c.computer || played) {
			this->months_empty.erase(id);
			continue;
		}
		const uint32_t months = ++this->months_empty[id];
		auto has_some = [id](const auto &vehicles) { return std::any_of(vehicles.begin(), vehicles.end(), [id](const auto &v) { return v.second.owner == id; }); };
		const bool vehicles = has_some(this->world.Trains()) || has_some(this->world.RoadVehicles()) || has_some(this->world.Ships()) || has_some(this->world.Planes());
		if ((this->settings.clean_after != 0 && months > this->settings.clean_after) || (this->settings.clean_empty_after != 0 && months > this->settings.clean_empty_after && !vehicles)) unused.push_back(id);
	}
	return unused;
}

void Server::Step()
{
	if (this->closed) return;
	this->frame_calls++;
	for (auto &[id, c] : this->clients) c->may_send = std::min(c->may_send + limits::HEAR_PER_FRAME, limits::HEAR_AT_ONCE);
	this->Pump();
	this->CheckTimes();
	this->CheckCompanies();

	FrameMessage next;
	next.frame = ++this->frame;
	/* Everybody who has the world by now gets this frame. */
	next.forget_edits = std::any_of(this->clients.begin(), this->clients.end(), [](const auto &c) { return c.second->state == State::WantsMap; });
	if (next.forget_edits) {
		this->world.ForgetEdits();
		this->SendMaps();
	}
	next.paused = this->IsPaused();
	if (this->settings.check_every != 0 && this->frame % this->settings.check_every == 0) next.check = this->world.QuickHash();
	if (this->settings.full_check_every != 0 && this->frame % this->settings.full_check_every == 0) next.full_check = this->world.Hash();

	size_t room = limits::FRAME;
	auto take = [&next, &room](const Player &player, std::deque<Waiting> &commands, size_t most) {
		for (; most > 0 && !commands.empty() && commands.front().size <= room; most--) {
			room -= commands.front().size;
			if (player.company != SPECTATOR) next.commands.push_back({player.id, commands.front().number, player.company, std::move(commands.front().command)});
			commands.pop_front();
		}
	};
	for (const auto &[id, password] : this->founding) {
		const Player *player = this->FindPlayer(id);
		if (player != nullptr) next.commands.push_back({id, 0, SPECTATOR, FoundCompany{this->CompanyNameFor(*player)}});
	}
	for (CompanyID company : this->Unused()) next.commands.push_back({HOST, 0, SPECTATOR, CloseCompany{company}});
	take(this->host, this->host_commands, this->host_commands.size());
	for (auto &[id, c] : this->clients) take(c->player, c->commands, this->settings.commands_per_frame);
	this->SendAll(MessageType::Frame, next);

	for (const FrameCommand &c : next.commands) {
		CommandResult result = this->world.Execute(c.command, c.company);
		if (std::holds_alternative<CloseCompany>(c.command)) continue;
		if (c.company == SPECTATOR) {
			const std::string password = this->founding[c.client];
			this->founding.erase(c.client);
			Player *player = this->FindPlayer(c.client);
			if (!result.Succeeded() || player == nullptr) continue;
			player->company = static_cast<CompanyID>(result.id);
			this->Lockup(player->company, password);
			this->UpdatePlayers();
			this->events.push_back({EventKind::Moved, *player});
		} else if (c.client == HOST) {
			this->events.push_back({EventKind::Done, this->host, c.number, std::move(result)});
		}
	}
	if (!next.paused) this->world.Tick();
}

uint32_t Server::Execute(Command command)
{
	const uint32_t number = this->next_number++;
	if (this->host.company == SPECTATOR) {
		this->events.push_back({EventKind::Done, this->host, number, {"You only watch this game."}});
		return number;
	}
	const size_t size = Pack(command).size();
	if (size >= limits::CLIENT_MESSAGE) {
		this->events.push_back({EventKind::Done, this->host, number, {"This is too much at once."}});
	} else {
		this->host_commands.push_back({number, std::move(command), size});
	}
	return number;
}

/* ---- Players and companies. ---- */

Player *Server::FindPlayer(ClientID id)
{
	if (id == HOST) return &this->host;
	auto it = this->clients.find(id);
	return it == this->clients.end() ? nullptr : &it->second->player;
}

std::string Server::AddressOf(ClientID id) const
{
	auto it = this->clients.find(id);
	return it == this->clients.end() ? "" : it->second->channel.GetLink().Address();
}

/** Adapted from NetworkMakeClientNameUnique(). */
std::string Server::UniqueName(const std::string &wanted, ClientID self) const
{
	std::string base = CleanText(wanted, limits::NAME);
	if (base.empty()) base = "Player";
	auto taken = [&](const std::string &name) {
		if (self != HOST && !this->settings.dedicated && this->host.name == name) return true;
		return std::any_of(this->clients.begin(), this->clients.end(), [&](const auto &c) { return c.first != self && c.second->player.name == name; });
	};
	std::string name = base;
	for (int i = 2; taken(name); i++) name = base + " #" + std::to_string(i);
	return name;
}

std::string Server::CompanyNameFor(const Player &player) const
{
	const auto &companies = this->world.Companies();
	const std::string base = CleanText(player.name, 28) + " Lines";
	std::string name = base;
	for (int i = 2; std::any_of(companies.begin(), companies.end(), [&](const Company &c) { return c.name == name; }); i++) name = base + " " + std::to_string(i);
	return name;
}

void Server::UpdatePlayers()
{
	this->players = {};
	if (!this->settings.dedicated) this->players.players.push_back(this->host);
	for (const auto &[id, c] : this->clients) {
		if (c->state > State::Name) this->players.players.push_back(c->player);
	}
	for (const auto &[company, lock] : this->locks) this->players.locked.push_back(company);
	this->SendAll(MessageType::Players, this->players);
}

/** Let somebody play for another company. @return Why not, or nothing. */
std::string Server::Move(Player &player, CompanyID company, const std::string &password)
{
	if (this->founding.contains(player.id)) return "Your new company is on its way.";
	if (company == NEW_COMPANY) {
		if (this->world.CountCompanies() + this->founding.size() >= this->settings.max_companies) return "There is no room for another company.";
		this->founding[player.id] = password.substr(0, limits::PASSWORD);
		return {};
	}
	if (company == player.company) return {};
	if (company != SPECTATOR) {
		if (!this->Exists(company)) return "This company does not exist.";
		auto lock = this->locks.find(company);
		if (lock != this->locks.end() && player.id != HOST) {
			uint32_t &wrong = this->wrong_passwords[this->AddressOf(player.id)];
			if (wrong >= limits::WRONG_PASSWORDS) return TOO_MANY_GUESSES;
			if (!IsSame(lock->second.hash, HashPassword(password, lock->second.salt))) {
				wrong++;
				return "The password of this company is wrong.";
			}
		}
	}
	player.company = company;
	this->UpdatePlayers();
	this->events.push_back({EventKind::Moved, player});
	return {};
}

std::string Server::MoveHost(CompanyID company, const std::string &password) { return this->Move(this->host, company, password); }

void Server::Lockup(CompanyID company, const std::string &password)
{
	this->locks.erase(company);
	if (password.empty()) return;
	Lock lock;
	SecretRandom(lock.salt.data(), lock.salt.size());
	lock.hash = HashPassword(password, lock.salt);
	this->locks.emplace(company, lock);
}

void Server::SetCompanyPassword(CompanyID company, const std::string &password)
{
	if (!this->Exists(company)) return;
	this->Lockup(company, password);
	this->UpdatePlayers();
}

/** Whoever played for a company that is bankrupt or sold can only watch, until they choose another one. */
void Server::CheckCompanies()
{
	bool changed = std::erase_if(this->locks, [this](const auto &lock) { return !this->Exists(lock.first); }) > 0;
	auto check = [&](Player &player) {
		if (player.company == SPECTATOR || this->Exists(player.company)) return;
		player.company = SPECTATOR;
		changed = true;
		this->events.push_back({EventKind::Moved, player});
	};
	check(this->host);
	for (auto &[id, c] : this->clients) check(c->player);
	if (changed) this->UpdatePlayers();
}

void Server::Deliver(ChatMessage chat, const Player &from)
{
	chat.from = from.id;
	chat.text = CleanText(std::move(chat.text), limits::CHAT);
	if (chat.text.empty()) return;
	auto hears = [&](const Player &p) {
		switch (chat.to) {
			case ChatTo::Everybody: return true;
			case ChatTo::Company: return p.id == from.id || (p.company == from.company && chat.whom == from.company);
			default: return p.id == from.id || p.id == chat.whom;
		}
	};
	for (auto &[id, c] : this->clients) {
		if (c->HasMap() && hears(c->player)) c->channel.Send(MessageType::Chat, chat);
	}
	if (hears(this->host)) this->events.push_back({EventKind::Chat, from, 0, {}, chat});
}

void Server::Chat(ChatTo to, uint32_t whom, const std::string &text) { this->Deliver({to, whom, HOST, text}, this->host); }

void Server::Kick(ClientID client, const std::string &reason)
{
	this->Drop(client, reason.empty() ? "The host removed you from the game." : reason);
	this->RemoveLeaving();
}

void Server::Ban(ClientID client, const std::string &reason)
{
	auto it = this->clients.find(client);
	if (it == this->clients.end()) return;
	const std::string address = it->second->channel.GetLink().Address();
	this->banned.insert(address);
	for (const auto &[id, c] : this->clients) {
		if (c->channel.GetLink().Address() == address) this->Drop(id, reason.empty() ? "The host removed you from the game." : reason);
	}
	this->RemoveLeaving();
}

} // namespace rf::net

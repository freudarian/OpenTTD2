/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file online.cpp Games with several players: hosting, joining, chat and the window for them. */

#include "ui.h"

#include "sim/save.h"

#include <fstream>

namespace rf {

/* ---- Commands. ---- */

/** Do something for the company of the player. The answer comes at once, or after the server has done it. */
void Game::Do(Command command, Answer answer)
{
	if (!answer) answer = [this](const CommandResult &result) { if (!result.Succeeded()) this->Say(result.error, true); };
	if (!this->IsOnline()) return answer(this->world->Execute(command, this->me));
	if (this->watching) return this->Say("You are only watching. Choose a company in the window \"Play together\".", true);
	const uint32_t number = this->server != nullptr ? this->server->Execute(std::move(command)) : this->client->Execute(std::move(command));
	this->answers.emplace(number, std::move(answer));
}

void Game::Do(Command command, std::string success)
{
	this->Do(std::move(command), [this, success = std::move(success)](const CommandResult &result) { this->Report(result, success); });
}

/** Select a vehicle that was just bought. */
void Game::ShowVehicle(const CommandResult &result)
{
	if (!result.Succeeded()) return;
	this->ClearSelection();
	this->selected_train = result.id;
}

void Game::TogglePause()
{
	if (this->client != nullptr && this->IsOnline()) return this->Say("Only the host can pause this game.", true);
	this->paused = !this->paused;
	if (this->server != nullptr) this->server->SetPaused(this->paused);
}

/* ---- Hosting and joining. ---- */

/** Names of the player and of the last game, so that nobody has to write them again. */
void Game::LoadPlayer()
{
	std::ifstream file(this->player_path);
	std::string line;
	for (std::string *value : {&this->player_name, &this->game_name, &this->join_address}) {
		if (std::getline(file, line) && !line.empty()) *value = net::CleanText(line, 80);
	}
}

void Game::SavePlayer() const
{
	std::error_code ignored;
	std::filesystem::create_directories(this->player_path.parent_path(), ignored);
	std::ofstream(this->player_path) << this->player_name << "\n" << this->game_name << "\n" << this->join_address << "\n";
}

void Game::HostGame()
{
	std::string error;
	this->LeaveOnline();
	this->listener = net::Listen(static_cast<uint16_t>(this->port), error, !this->open_to_network);
	if (this->listener == nullptr) return this->Say(error, true);
	net::ServerSettings settings;
	settings.name = this->game_name;
	settings.password = this->game_password;
	settings.host_name = this->player_name;
	this->server = std::make_unique<net::Server>(*this->world, settings);
	this->server->SetPaused(this->paused);
	this->chat.clear();
	this->SavePlayer();
	this->Say(this->open_to_network ? "Others can join you now, at the address of this computer." : "Others on this computer can join you now.");
}

void Game::JoinGame()
{
	std::string host = this->join_address, error;
	uint16_t to = net::DEFAULT_PORT;
	/* "name", "name:port" or "[address]:port". An address of IPv6 without brackets has more than one colon. */
	const size_t colon = host.rfind(':');
	if (host.starts_with('[')) {
		const size_t end = host.find(']');
		if (end != std::string::npos && colon == end + 1) to = static_cast<uint16_t>(std::atoi(host.c_str() + colon + 1));
		host = host.substr(1, end == std::string::npos ? end : end - 1);
	} else if (colon != std::string::npos && host.find(':') == colon) {
		to = static_cast<uint16_t>(std::atoi(host.c_str() + colon + 1));
		host.resize(colon);
	}
	if (host.empty() || to == 0) return this->Say("Write the address of the other computer first.", true);
	std::unique_ptr<net::Link> link = net::Connect(host, to, error);
	if (link == nullptr) return this->Say(error, true);
	this->SavePlayer();
	this->chat.clear();
	this->client = std::make_unique<net::Client>(std::move(link), this->player_name, this->game_password);
	this->paused = true;
}

/** Stop playing together. Whoever calls this gives the screen another world when it came from a server. */
void Game::LeaveOnline()
{
	if (this->server != nullptr) this->server->Shutdown("The host stopped the game.");
	this->server.reset();
	this->listener.reset();
	this->client.reset();
	this->answers.clear();
	this->watching = this->chatting = false;
}

/* ---- During the game. ---- */

void Game::AddChat(const std::string &text, bool ours)
{
	this->chat.push_back({text, 0, ours});
	if (this->chat.size() > 60) this->chat.pop_front();
}

void Game::HandleEvents(std::vector<net::Event> events)
{
	for (net::Event &e : events) {
		switch (e.kind) {
			case net::EventKind::Done: {
				auto it = this->answers.find(e.number);
				if (it == this->answers.end()) {
					if (!e.result.Succeeded()) this->Say(e.result.error, true); // Of moving to another company.
					break;
				}
				const Answer answer = std::move(it->second);
				this->answers.erase(it);
				answer(e.result);
				break;
			}
			case net::EventKind::Chat: this->AddChat(e.player.name + (e.chat.to == net::ChatTo::Company ? " (company): " : ": ") + e.chat.text, true); break;
			case net::EventKind::Joined: this->AddChat(e.player.name + " joins the game."); break;
			case net::EventKind::Left: this->AddChat(e.player.name + " leaves the game. " + e.text); break;
			case net::EventKind::Renamed: this->AddChat(e.text + " is called " + e.player.name + " now."); break;
			case net::EventKind::Moved:
				this->AddChat(e.player.name + (e.player.company == net::SPECTATOR || e.player.company > this->world->Companies().size() ? std::string(" watches.") : " plays for " + this->world->GetCompany(e.player.company).name + "."));
				break;
			case net::EventKind::NewWorld: {
				const bool first = this->own != nullptr;
				/* The game only looks at it. Everything that changes it goes through the server. */
				this->ShowWorld(const_cast<World *>(this->client->GetWorld()), first);
				this->own.reset();
				this->answers.clear();
				if (first) this->Say("Welcome. You are watching. Choose a company in this window, or start your own.");
				if (first) this->side_panel = SidePanel::Online;
				break;
			}
			case net::EventKind::Closed: {
				if (this->client->GetWorld() != nullptr) {
					/* Keep a copy, to go on alone. */
					std::string error;
					std::unique_ptr<World> copy = UnpackWorld(PackWorld(*this->client->GetWorld()), error);
					if (copy == nullptr) copy = std::make_unique<World>(1, GameMode::Company);
					this->ShowWorld(copy.get(), false);
					this->own = std::move(copy);
				}
				this->LeaveOnline();
				this->paused = true;
				this->Say(e.text + (e.text.ends_with(".") ? "" : "."), true);
				return;
			}
		}
	}
}

/** Before the world of the server is here. */
void Game::UpdateJoining(float dt)
{
	this->tick_time += std::min(dt, 0.1f);
	if (this->tick_time < 1.0 / TICKS_PER_SECOND) return;
	this->tick_time = 0;
	this->client->Step();
	this->HandleEvents(this->client->TakeEvents());
}

void Game::UpdateOnline(float dt)
{
	constexpr double STEP = 1.0 / TICKS_PER_SECOND;
	/* The host catches up after a slow frame, or everybody would lose time. */
	this->tick_time = std::min(this->tick_time + dt, STEP * 10);
	while (this->tick_time >= STEP && this->IsOnline()) {
		this->tick_time -= STEP;
		this->RememberPositions();
		if (this->server != nullptr) {
			while (std::unique_ptr<net::Link> link = this->listener->Accept()) this->server->Add(std::move(link));
			this->server->Step();
			this->HandleEvents(this->server->TakeEvents());
		} else {
			this->client->Step();
			this->HandleEvents(this->client->TakeEvents());
		}
	}
	if (!this->IsOnline()) return;
	this->paused = this->server != nullptr ? this->server->IsPaused() : this->client->IsPaused();

	/* Whose company is this? */
	const CompanyID company = this->server != nullptr ? this->server->HostCompany() : this->client->Company();
	const auto &all = this->world->Companies();
	auto exists = [&all](CompanyID c) { return c >= 1 && c <= all.size() && !all[c - 1u].gone; };
	this->watching = !exists(company);
	CompanyID now = company;
	if (this->watching) {
		now = this->me;
		for (CompanyID c = 1; !exists(now) && c <= all.size(); c++) now = c;
	}
	if (now == this->me) return;
	this->me = now;
	this->ClearSelection();
	this->ClearDraft();
	this->road_draft = {};
	this->shown_group = 0;
	const auto &deliveries = this->world->GetCompany(this->me).deliveries;
	this->last_paid = deliveries.empty() ? 0 : deliveries.back().tick;
}

/* ---- Windows. ---- */

/** The last lines of the chat, above the lower left corner, and the line to write in. */
void Game::ChatLines()
{
	if (!this->IsOnline()) return;
	const double height = this->GetLogicalHeight();
	if (this->field.empty() && !this->chatting && this->tool == Tool::Select && this->input.IsPressed(wi::input::KEYBOARD_BUTTON_ENTER)) {
		this->chatting = true;
		this->field = "Say something";
		this->field_text.clear();
		this->input.pressed.clear();
		this->input.typed.clear();
	}
	double y = height - 130;
	if (this->chatting) {
		std::string text;
		this->Panel({14, y - 6, 480, 42});
		if (this->TextField({20, y, 468, 30}, "Say something", text)) {
			if (this->server != nullptr) this->server->Chat(net::ChatTo::Everybody, 0, text); else this->client->Chat(net::ChatTo::Everybody, 0, text);
		}
		if (this->field != "Say something") this->chatting = false;
	}
	y -= 32;
	int shown = 0;
	for (size_t i = this->chat.size(); i-- > 0 && shown < 6;) {
		ChatLine &line = this->chat[i];
		line.age += 1 / 60.0;
		if (line.age > 15 && !this->chatting) continue;
		this->rects.push_back({{14, y - 2, 480, 24}, PANEL, 4});
		this->Text(22, y + 1, line.text, 15, line.ours ? INK : INK_DIM);
		y -= 26;
		shown++;
	}
}

void Game::OnlinePanel(double x, double &y, double width)
{
	this->Text(x, y, "Play together", 21, INK);
	y += 36;
	auto field = [&](const char *label, const char *id, std::string &value, const char *empty = "", bool secret = false) {
		this->Text(x, y + 6, label, 15, INK_DIM);
		const bool done = this->TextField({x + 130, y, width - 130, 30}, id, value, empty, secret);
		y += 36;
		return done;
	};

	if (this->client != nullptr && !this->IsOnline()) {
		static const char *const STATES[] = {"Looking for the server", "Saying hello", "Receiving the world", "Starting", "Stopped"};
		this->Text(x, y, STATES[static_cast<size_t>(this->client->State())], 16, INK);
		y += 28;
		this->rects.push_back({{x, y, width, 12}, wi::Color(8, 12, 13, 180), 3});
		if (this->client->Progress() > 0) this->rects.push_back({{x, y, width * std::min(1.0, this->client->Progress()), 12}, BUTTON_ACTIVE, 3});
		y += 24;
		if (this->Button({x, y, 120, 32}, "Cancel")) this->LeaveOnline();
		y += 40;
		return;
	}

	if (!this->IsOnline()) {
		(void)field("Your name", "Name of the player", this->player_name);
		(void)field("Password", "Password of the game", this->game_password, "None", true);
		y += 6;
		this->Text(x, y, "Let others join this game", 17, INK);
		y += 28;
		(void)field("Name of the game", "Name of the game", this->game_name);
		const double b = (width - 6) / 2;
		if (this->Button({x, y, b, 30}, "Only this computer", !this->open_to_network)) this->open_to_network = false;
		if (this->Button({x + b + 6, y, b, 30}, "My network", this->open_to_network)) this->open_to_network = true;
		y += 38;
		if (this->NumberField(x, y, width, "Port", this->port, 1, "%.0f")) this->port = std::clamp(std::round(this->port), 1024.0, 65535.0);
		y += 36;
		if (this->open_to_network) this->Paragraph(x, y, width, "Windows can ask whether Riverfold may use your network. Others can only join when you allow that. Give the game a password when you don't know everybody in your network.", 14, INK_DIM);
		if (this->Button({x, y, width, 34}, "Start", true)) this->HostGame();
		y += 48;
		this->Text(x, y, "Join another game", 17, INK);
		y += 28;
		(void)field("Address", "Address of the server", this->join_address, "Name or number of the computer");
		if (this->Button({x, y, width, 34}, "Join", true)) this->JoinGame();
		y += 42;
		this->Paragraph(x, y, width, "Save your own game first if you want to keep it.", 14, INK_DIM);
		return;
	}

	const auto &players = this->server != nullptr ? this->server->Players() : this->client->Players();
	const auto &locked = this->server != nullptr ? this->server->LockedCompanies() : this->client->LockedCompanies();
	auto move = [this](CompanyID to) {
		if (this->client != nullptr) return this->client->MoveTo(to, this->company_password);
		if (const std::string error = this->server->MoveHost(to, this->company_password); !error.empty()) this->Say(error, true);
	};
	this->Text(x, y, this->server != nullptr ? this->game_name + Format(", port %u", this->listener->Port()) : this->client->ServerName(), 16, INK);
	y += 26;
	this->Text(x, y, "Players", 17, INK);
	y += 26;
	for (const net::Player &p : players) {
		const bool plays = p.company != net::SPECTATOR && p.company <= this->world->Companies().size();
		this->Text(x + 6, y + 4, p.name, 15, p.id == (this->server != nullptr ? net::HOST : this->client->ID()) ? INK_GOOD : INK);
		this->Text(x + width - (this->server != nullptr ? 76 : 0), y + 4, !p.playing && p.id != net::HOST ? std::string("comes in") : plays ? this->world->GetCompany(p.company).name : std::string("watches"), 15, INK_DIM, wi::font::WIFALIGN_RIGHT);
		if (this->server != nullptr && p.id != net::HOST && this->Button({x + width - 68, y, 68, 26}, "Remove")) {
			this->server->Kick(p.id, {});
			return; // The list is another one now.
		}
		y += 30;
	}
	y += 6;
	this->Text(x, y, "Companies", 17, INK);
	y += 26;
	const CompanyID mine = this->watching ? net::SPECTATOR : this->me;
	for (CompanyID id = 1; id <= this->world->Companies().size(); id++) {
		const Company &c = this->world->GetCompany(id);
		if (c.gone) continue;
		const bool closed = std::find(locked.begin(), locked.end(), id) != locked.end();
		this->Text(x + 6, y + 4, c.name + (closed ? " (password)" : ""), 15, id == mine ? INK_GOOD : INK);
		const bool used = std::any_of(players.begin(), players.end(), [id](const net::Player &p) { return p.company == id; });
		if (this->server != nullptr && id != mine && !used && this->Button({x + width - 172, y, 66, 26}, "Close")) {
			this->Do(CloseCompany{id}, c.name + " is closed.");
			return;
		}
		this->Text(x + width - (this->server != nullptr ? 180 : 110), y + 4, FormatMoney(c.money), 15, INK_DIM, wi::font::WIFALIGN_RIGHT);
		if (this->Button({x + width - 100, y, 100, 26}, id == mine ? "Yours" : "Play for it", id == mine, id != mine)) {
			move(id);
			return;
		}
		this->buttons.back().label = "Play for " + c.name;
		y += 30;
	}
	const double b = (width - 6) / 2;
	if (this->Button({x, y, b, 30}, "Start a new company")) return move(net::NEW_COMPANY);
	if (this->Button({x + b + 6, y, b, 30}, "Only watch", this->watching)) return move(net::SPECTATOR);
	y += 38;
	const bool done = field("Password", "Password of the company", this->company_password, "Of the company", true);
	if (done && !this->watching) {
		if (this->server != nullptr) this->server->SetCompanyPassword(this->me, this->company_password); else this->client->SetCompanyPassword(this->company_password);
		this->Say(this->company_password.empty() ? "Everybody can join your company now." : "Others need this password to join your company.");
	}
	this->Paragraph(x, y, width, this->watching ? "Write the password of a company here before you choose it, or one for your new company." : "With a password, only friends who know it can join your company. Press Enter in the game to chat.", 14, INK_DIM);
	if (this->Button({x, y, width, 32}, this->server != nullptr ? "Stop letting others in" : "Leave")) {
		if (this->server != nullptr) {
			this->LeaveOnline();
			this->Say("You play alone again.");
		} else {
			this->client->Leave(); // The game keeps a copy of the world after this.
		}
	}
	y += 40;
}

} // namespace rf

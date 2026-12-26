/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */



/** @file server.cpp A server without a screen, for games that go on when nobody plays. */

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <mutex>
#include <sstream>
#include <thread>

#include "net/server.h"

using namespace rf;

static constexpr const char *HELP = "players | say TEXT | kick NUMBER | ban NUMBER | pause | go | save | quit";

/** riverfold_server [port=N] [name=TEXT] [password=TEXT] [save=FILE] [seed=N] [width=KM] [height=KM] [climate=N] [clients=N] [companies=N] [clean=MONTHS] [clean_empty=MONTHS] [autosave=MINUTES] [frames=N] */
int main(int argc, char **argv)
{
	auto text = [&](const char *name, const char *otherwise) -> std::string {
		const size_t length = std::strlen(name);
		for (int i = 1; i < argc; i++) {
			if (std::strncmp(argv[i], name, length) == 0 && argv[i][length] == '=') return argv[i] + length + 1;
		}
		return otherwise;
	};
	auto number = [&](const char *name, int otherwise) { return std::atoi(text(name, std::to_string(otherwise).c_str()).c_str()); };

	const std::string file = text("save", "server.save");
	std::string error;
	std::unique_ptr<World> world;
	if (std::filesystem::exists(file)) {
		world = LoadWorld(file, error);
		if (world == nullptr) {
			std::cerr << file << ": " << error << "\n";
			return 1;
		}
	} else {
		MapSettings settings;
		const int climate = number("climate", 0);
		if (climate < 0 || climate > static_cast<int>(Climate::End) - 1) {
			std::cerr << "There is no such climate.\n";
			return 1;
		}
		settings.climate = static_cast<Climate>(climate);
		const MapSize size{number("width", 8), number("height", number("width", 8))};
		if (!IsValid(size) || !settings.IsValid()) {
			std::cerr << "Choose 2, 4, 8, 16 or 32 km for the width and height.\n";
			return 1;
		}
		std::cout << "Making a map...\n";
		world = std::make_unique<World>(static_cast<uint32_t>(number("seed", 1)), GameMode::Company, size, settings);
		world->FoundTowns(PlaceTowns(*world));
	}

	const auto listener = net::Listen(static_cast<uint16_t>(number("port", net::DEFAULT_PORT)), error);
	if (listener == nullptr) {
		std::cerr << error << "\n";
		return 1;
	}
	net::ServerSettings settings;
	settings.name = text("name", "Riverfold server");
	settings.password = text("password", "");
	settings.dedicated = true;
	settings.max_clients = static_cast<uint32_t>(std::max(1, number("clients", 25)));
	settings.max_companies = static_cast<uint32_t>(std::max(1, number("companies", 15)));
	settings.clean_after = static_cast<uint32_t>(std::max(0, number("clean", 0)));
	settings.clean_empty_after = static_cast<uint32_t>(std::max(0, number("clean_empty", 0)));
	net::Server server(*world, settings);
	std::cout << "Waiting for players on port " << listener->Port() << ". Commands: " << HELP << std::endl;

	/* Reading a line waits, so that happens beside the game. */
	static std::mutex mutex;
	static std::vector<std::string> lines;
	std::thread([] {
		for (std::string line; std::getline(std::cin, line);) {
			const std::lock_guard lock(mutex);
			lines.push_back(line);
		}
	}).detach();

	auto save = [&] {
		const std::string problem = SaveWorld(*world, file);
		std::cout << (problem.empty() ? "Saved." : problem) << std::endl;
	};
	const int autosave = number("autosave", 10) * 60 * TICKS_PER_SECOND, frames = number("frames", 0);
	bool paused = false;
	auto next = std::chrono::steady_clock::now();
	for (int frame = 1; frames == 0 || frame <= frames; frame++) {
		while (auto link = listener->Accept()) server.Add(std::move(link));
		/* Nobody has to miss anything. */
		server.SetPaused(paused || server.Players().empty());
		server.Step();
		for (const net::Event &e : server.TakeEvents()) {
			switch (e.kind) {
				case net::EventKind::Joined: std::cout << e.player.name << " (" << e.player.id << ") joined.\n"; break;
				case net::EventKind::Left: std::cout << e.player.name << " left. " << e.text << "\n"; break;
				case net::EventKind::Moved: std::cout << e.player.name << (e.player.company == net::SPECTATOR ? " watches." : " plays for " + world->GetCompany(e.player.company).name + ".") << "\n"; break;
				case net::EventKind::Renamed: std::cout << e.text << " is now " << e.player.name << ".\n"; break;
				case net::EventKind::Chat: std::cout << (e.chat.from == net::HOST ? "Server" : e.player.name) << ": " << e.chat.text << "\n"; break;
				default: break;
			}
			std::cout.flush();
		}
		if (autosave > 0 && frame % autosave == 0 && !server.IsPaused()) save();

		std::vector<std::string> typed;
		{
			const std::lock_guard lock(mutex);
			typed.swap(lines);
		}
		for (const std::string &line : typed) {
			std::istringstream in(line);
			std::string word, rest;
			in >> word >> std::ws;
			std::getline(in, rest);
			const auto who = static_cast<net::ClientID>(std::strtoul(rest.c_str(), nullptr, 10));
			if (word == "players") {
				for (const net::Player &p : server.Players()) std::cout << p.id << " " << p.name << ", company " << static_cast<int>(p.company) << ", " << server.Lag(p.id) << " frames behind\n";
			} else if (word == "say") {
				server.Chat(net::ChatTo::Everybody, 0, rest);
			} else if (word == "kick") {
				server.Kick(who, {});
			} else if (word == "ban") {
				server.Ban(who, {});
			} else if (word == "pause" || word == "go") {
				paused = word == "pause";
			} else if (word == "save") {
				save();
			} else if (word == "quit") {
				save();
				server.Shutdown("The server has stopped.");
				return 0;
			} else {
				std::cout << HELP << "\n";
			}
			std::cout.flush();
		}

		next += std::chrono::milliseconds(1000 / TICKS_PER_SECOND);
		const auto now = std::chrono::steady_clock::now();
		/* After a long pause of the computer, don't try to make up for all of it. */
		if (now - next > std::chrono::seconds(2)) next = now;
		std::this_thread::sleep_until(next);
	}
	save();
	return 0;
}

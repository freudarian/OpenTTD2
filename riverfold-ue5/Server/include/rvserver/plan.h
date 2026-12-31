// Riverfold: what the owner of a server chooses, from its file "server.txt". See Docs/server.md.
#pragma once
#include "rv/wire.h"
#include "rvui/game.h"

namespace rvserver {

struct Plan {
	std::string name = "Riverfold";
	int32_t port = rv::online::PORT;
	int32_t players = 16, companies = 8;
	bool home = true;                      ///< Others at home find it by themselves.
	bool introduces = false;               ///< Players who agreed to be found get each other's address.
	bool empty_pause = true;               ///< Time stands still while nobody plays.
	int32_t save_every = 10;               ///< Minutes.
	int32_t keep = 5;                      ///< So many saves by itself, in turn.
	int32_t again_in = 0;                  ///< In this year a new world begins. 0: never.
	std::string open;                      ///< A saved game to begin with. Empty: the newest one, or else a new world.
	uint32_t world = 0;                    ///< The number of a new world. 0: by chance.
	std::vector<std::string> addons;       ///< Their keys, for a new world.
	bool control = false;                  ///< Can be controlled from another program.
	bool control_everywhere = false;       ///< Also from other computers.
	int32_t control_port = rv::online::PORT + 1;
	bool managers_type = false;            ///< Players with the password of the managers can type commands in the console of the game.
	bool log = false;                      ///< Everything that is told also goes to a file.
	rvui::Shelf shelf;                     ///< The land and the rules of a new world. Its add-ons and languages are read from the disk.
};

/** Reads that file. Gives what is wrong with it, with the number of the line, or nothing. Then nothing of it counts. */
std::string ReadPlan(const std::string &text, Plan &out);
/** The file for a new server: every choice of the server itself with a line that explains it. */
std::string FirstPlan();
/** All settings of a world with what they can be, as lines for that file. */
std::string AllSettings(const Plan &plan);

} // namespace rvserver

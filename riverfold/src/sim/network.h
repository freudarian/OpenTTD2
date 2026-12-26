/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */


/** @file network.h How tracks hang together: switches, crossings, signals and the blocks between them. */

#ifndef RIVERFOLD_SIM_NETWORK_H
#define RIVERFOLD_SIM_NETWORK_H

#include "planner.h"

#include <map>

namespace rf {

struct TrackSection;
struct TrackNode;

using SignalID = uint32_t;

/** The kinds of signals of OpenTTD, with the values of SignalType in its src/signal_type.h. */
enum class SignalType : uint8_t {
	Block,      ///< Green when the whole block behind it is free.
	Entry,      ///< Also needs a green exit signal in that block.
	Exit,
	Combo,      ///< Entry and exit in one.
	Path,       ///< Green when a path through the block is reserved. Trains may pass it from behind.
	PathOneWay, ///< The same, but trains cannot pass it from behind.
	End,
};

/** Trains that must obey a signal. */
enum SignalFaces : uint8_t { FACES_FORWARD = 1, FACES_BACKWARD = 2, FACES_BOTH = 3 };

struct Signal {
	CompanyID owner = FIRST_COMPANY;
	SectionID section = INVALID_ID;
	double at = 0; ///< Distance along the section.
	SignalType type = SignalType::PathOneWay;
	bool semaphore = false; ///< Arms instead of lights. This changes only the looks.
	uint8_t faces = FACES_FORWARD; ///< Forward trains run from the start to the end of the section.

	bool Faces(bool reversed) const { return (this->faces & (reversed ? FACES_BACKWARD : FACES_FORWARD)) != 0; }
	bool IsPath() const { return this->type == SignalType::Path || this->type == SignalType::PathOneWay; }
	bool IsEntry() const { return this->type == SignalType::Entry || this->type == SignalType::Combo; }
	bool IsExit() const { return this->type == SignalType::Exit || this->type == SignalType::Combo; }
	/** Can no train pass in this direction? */
	bool Stops(bool reversed) const { return !this->Faces(reversed) && this->type != SignalType::Path; }
	bool operator==(const Signal &) const = default;
};

/** End of a section at a node. */
struct TrackEnd {
	SectionID section = INVALID_ID;
	bool at_end = false; ///< Is it the end of the section, and not its start?
	bool side = false;   ///< Trains run between ends at different sides.
	double heading = 0;  ///< Away from the node.
	double clear = 0.5;  ///< Up to this distance from the node, a train is in the way of trains on other branches.
};

/** Two tracks that cross at the same height. */
struct Crossing {
	struct Leg {
		SectionID section = INVALID_ID;
		double from = 0; ///< Stretch that is in the way of the other track.
		double to = 0;
	};
	Leg legs[2];
	Vec3 pos;
	double angle = 0;
	double heading = 0; ///< Of the first track.
	std::vector<Leg> more = {}; ///< What lies beyond a switch and is still too close, and the tracks of a slip.
};

/** Stretch between signals and nodes. */
struct TrackPiece {
	double from = 0;
	double to = 0;
	uint32_t block = 0;
};

/** Worked out from the tracks and signals after each change. */
struct Network {
	std::map<NodeID, std::vector<TrackEnd>> nodes;
	std::vector<Crossing> crossings;
	std::map<SectionID, std::vector<SignalID>> signals; ///< In order along each section.
	std::map<SectionID, std::vector<TrackPiece>> pieces;
	uint32_t blocks = 0;

	const TrackEnd *EndAt(NodeID node, SectionID section) const;
	uint32_t BlockAt(SectionID section, double at) const;
	/** Is there a choice between tracks at this node? */
	bool IsSwitch(NodeID node) const;
};

Network BuildNetwork(const std::map<SectionID, TrackSection> &sections, const std::map<NodeID, TrackNode> &nodes, const std::map<SignalID, Signal> &signals);

const char *SignalTypeName(SignalType type);

} // namespace rf

#endif /* RIVERFOLD_SIM_NETWORK_H */

/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file airport_layouts.cpp The places on each kind of airport, and the ways between them. Adapted from OpenTTD's src/table/airport_movement.h and src/table/airport_defaults.h. */

#include "airport.h"

#include <algorithm>

namespace rf {

using namespace airport_move;
using G = AirportGoal;

static constexpr AirportPlace COUNTRY_PLACES[] = {
	{53, 3, EXACT, 2}, // 0
	{53, 27, 0, 5}, // 1
	{32, 23, EXACT, 6}, // 2
	{10, 23, EXACT, 6}, // 3
	{43, 37, 0, 5}, // 4
	{24, 37, 0, 5}, // 5
	{53, 37, 0, 5}, // 6
	{61, 40, EXACT, 4}, // 7
	{3, 40, FAST, 5}, // 8
	{-79, 40, FAST | TAKE_OFF, 5}, // 9
	{177, 40, FAST | FLY, 5}, // 10
	{56, 40, FAST | LAND, 5}, // 11
	{3, 40, FAST | BRAKE, 5}, // 12
	{7, 40, 0, 5}, // 13
	{53, 40, 0, 5}, // 14
	{1, 193, FAST | FLY, 5}, // 15
	{1, 1, FAST | FLY, 5}, // 16
	{257, 1, FAST | FLY, 5}, // 17
	{273, 47, FAST | FLY, 5}, // 18
	{44, 37, RISE, 5}, // 19
	{44, 40, FAST | FLY, 5}, // 20
	{44, 40, LOWER, 5}, // 21
};

static constexpr AirportStep COUNTRY_STEPS[] = {
	{0, G::Hangar, block::Nothing, 1},
	{1, G::StandGroup, block::AirportBusy, 0}, {1, G::Hangar, 0, 0}, {1, G::Stand1, block::Term1, 2}, {1, G::Stand2, 0, 4}, {1, G::HeliTakeOff, 0, 19}, {1, G::Any, 0, 6},
	{2, G::Stand1, block::Term1, 1},
	{3, G::Stand2, block::Term2, 5},
	{4, G::StandGroup, block::AirportBusy, 0}, {4, G::Stand2, 0, 5}, {4, G::Hangar, 0, 1}, {4, G::TakeOff, 0, 6}, {4, G::HeliTakeOff, 0, 1},
	{5, G::StandGroup, block::AirportBusy, 0}, {5, G::Stand2, block::Term2, 3}, {5, G::Any, 0, 4},
	{6, G::Any, block::AirportBusy, 7},
	{7, G::TakeOff, block::AirportBusy, 8},
	{8, G::StartTakeOff, block::Nothing, 9},
	{9, G::EndTakeOff, block::Nothing, 0},
	{10, G::Flying, block::Nothing, 15}, {10, G::Landing, 0, 11}, {10, G::HeliLanding, 0, 20},
	{11, G::Landing, block::AirportBusy, 12},
	{12, G::Any, block::AirportBusy, 13},
	{13, G::EndLanding, block::AirportBusy, 14}, {13, G::Stand2, 0, 5}, {13, G::Any, 0, 14},
	{14, G::Any, block::AirportBusy, 1},
	{15, G::Any, block::Nothing, 16},
	{16, G::Any, block::Nothing, 17},
	{17, G::Any, block::Nothing, 18},
	{18, G::Any, block::Nothing, 10},
	{19, G::HeliTakeOff, block::Nothing, 0},
	{20, G::HeliLanding, block::AirportBusy, 21},
	{21, G::HeliEndLanding, block::AirportBusy, 1},
};

static constexpr AirportPlace CITY_PLACES[] = {
	{85, 3, EXACT, 2}, // 0
	{85, 22, 0, 5}, // 1
	{26, 41, EXACT, 0}, // 2
	{56, 22, EXACT, 2}, // 3
	{38, 8, EXACT, 0}, // 4
	{65, 6, 0, 5}, // 5
	{80, 27, 0, 5}, // 6
	{44, 63, 0, 5}, // 7
	{58, 71, 0, 5}, // 8
	{72, 85, 0, 5}, // 9
	{89, 85, EXACT, 4}, // 10
	{3, 85, FAST, 5}, // 11
	{-79, 85, FAST | TAKE_OFF, 5}, // 12
	{177, 87, HOLD | FLY, 5}, // 13
	{89, 87, HOLD | LAND, 5}, // 14
	{20, 87, FAST | BRAKE, 5}, // 15
	{20, 87, 0, 5}, // 16
	{36, 71, 0, 5}, // 17
	{160, 87, HOLD | FLY, 5}, // 18
	{140, 1, FAST | FLY, 5}, // 19
	{257, 1, HOLD | FLY, 5}, // 20
	{273, 49, HOLD | FLY, 5}, // 21
	{44, 63, RISE, 5}, // 22
	{28, 74, FAST | FLY, 5}, // 23
	{28, 74, LOWER, 5}, // 24
	{145, 1, HOLD | FLY, 5}, // 25
	{-32, 1, FAST | FLY, 5}, // 26
	{300, -48, FAST | FLY, 5}, // 27
	{140, -48, FAST | FLY, 5}, // 28
	{-32, 120, FAST | FLY, 5}, // 29
};

static constexpr AirportStep CITY_STEPS[] = {
	{0, G::Hangar, block::Nothing, 1}, {0, G::TakeOff, block::OutWay, 1}, {0, G::Any, 0, 1},
	{1, G::StandGroup, block::TaxiwayBusy, 0}, {1, G::Hangar, 0, 0}, {1, G::Stand2, 0, 6}, {1, G::Stand3, 0, 6}, {1, G::Any, 0, 7},
	{2, G::Stand1, block::Term1, 7}, {2, G::TakeOff, block::OutWay, 7}, {2, G::Any, 0, 7},
	{3, G::Stand2, block::Term2, 5}, {3, G::TakeOff, block::OutWay, 6}, {3, G::Any, 0, 6},
	{4, G::Stand3, block::Term3, 5}, {4, G::TakeOff, block::OutWay, 5}, {4, G::Any, 0, 5},
	{5, G::StandGroup, block::TaxiwayBusy, 0}, {5, G::Stand2, block::Term2, 3}, {5, G::Stand3, block::Term3, 4}, {5, G::Any, 0, 6},
	{6, G::StandGroup, block::TaxiwayBusy, 0}, {6, G::Stand2, block::Term2, 3}, {6, G::Stand3, 0, 5}, {6, G::Hangar, 0, 1}, {6, G::Any, 0, 7},
	{7, G::StandGroup, block::TaxiwayBusy, 0}, {7, G::Stand1, block::Term1, 2}, {7, G::TakeOff, block::OutWay, 8}, {7, G::HeliTakeOff, 0, 22}, {7, G::Hangar, 0, 1}, {7, G::Any, 0, 6},
	{8, G::Any, block::OutWay, 9},
	{9, G::Any, block::RunwayInOut, 10},
	{10, G::TakeOff, block::RunwayInOut, 11},
	{11, G::StartTakeOff, block::Nothing, 12},
	{12, G::EndTakeOff, block::Nothing, 0},
	{13, G::Flying, block::Nothing, 18}, {13, G::Landing, 0, 14}, {13, G::HeliLanding, 0, 23},
	{14, G::Landing, block::RunwayInOut, 15},
	{15, G::Any, block::RunwayInOut, 17},
	{16, G::Any, block::RunwayInOut, 17},
	{17, G::EndLanding, block::InWay, 7},
	{18, G::Any, block::Nothing, 25},
	{19, G::Any, block::Nothing, 20},
	{20, G::Any, block::Nothing, 21},
	{21, G::Any, block::Nothing, 13},
	{22, G::HeliTakeOff, block::Nothing, 0},
	{23, G::HeliLanding, block::InWay, 24},
	{24, G::HeliEndLanding, block::InWay, 17},
	{25, G::Any, block::Nothing, 20},
	{26, G::Any, block::Nothing, 19},
	{27, G::Any, block::Nothing, 28},
	{28, G::Any, block::Nothing, 19},
	{29, G::Any, block::Nothing, 26},
};

static constexpr AirportPlace HELIPORT_PLACES[] = {
	{5, 9, EXACT, 4}, // 0
	{2, 9, RISE, 5}, // 1
	{-3, 9, FAST | FLY, 5}, // 2
	{-3, 9, LOWER, 5}, // 3
	{2, 9, 0, 5}, // 4
	{-31, 59, FAST | FLY, 5}, // 5
	{-31, -49, FAST | FLY, 5}, // 6
	{49, -49, FAST | FLY, 5}, // 7
	{70, 9, FAST | FLY, 5}, // 8
};

static constexpr AirportStep HELIPORT_STEPS[] = {
	{0, G::Helipad1, block::Helipad1, 1},
	{1, G::HeliTakeOff, block::Nothing, 0},
	{2, G::StandGroup, block::AirportBusy, 0}, {2, G::HeliLanding, 0, 3}, {2, G::HeliTakeOff, 0, 1},
	{3, G::HeliLanding, block::AirportBusy, 4},
	{4, G::HeliEndLanding, block::AirportBusy, 4}, {4, G::Helipad1, block::Helipad1, 0}, {4, G::HeliTakeOff, 0, 2},
	{5, G::Any, block::Nothing, 6},
	{6, G::Any, block::Nothing, 7},
	{7, G::Any, block::Nothing, 8},
	{8, G::Flying, block::Nothing, 5}, {8, G::HeliLanding, block::Helipad1, 2},
};

static constexpr AirportPlace METROPOLITAN_PLACES[] = {
	{85, 3, EXACT, 2}, // 0
	{85, 22, 0, 5}, // 1
	{26, 41, EXACT, 0}, // 2
	{56, 22, EXACT, 2}, // 3
	{38, 8, EXACT, 0}, // 4
	{65, 6, 0, 5}, // 5
	{80, 27, 0, 5}, // 6
	{49, 58, 0, 5}, // 7
	{72, 58, 0, 5}, // 8
	{72, 69, 0, 5}, // 9
	{89, 69, EXACT, 4}, // 10
	{3, 69, FAST, 5}, // 11
	{-79, 69, FAST | TAKE_OFF, 5}, // 12
	{177, 85, FAST | FLY, 5}, // 13
	{89, 85, FAST | LAND, 5}, // 14
	{3, 85, FAST | BRAKE, 5}, // 15
	{21, 85, 0, 5}, // 16
	{21, 69, 0, 5}, // 17
	{21, 58, EXACT, 0}, // 18
	{1, 193, FAST | FLY, 5}, // 19
	{1, 1, FAST | FLY, 5}, // 20
	{257, 1, FAST | FLY, 5}, // 21
	{273, 49, FAST | FLY, 5}, // 22
	{44, 58, 0, 5}, // 23
	{44, 63, RISE, 5}, // 24
	{15, 54, FAST | FLY, 5}, // 25
	{15, 54, LOWER, 5}, // 26
	{21, 58, EXACT, 0}, // 27
};

static constexpr AirportStep METROPOLITAN_STEPS[] = {
	{0, G::Hangar, block::Nothing, 1},
	{1, G::StandGroup, block::TaxiwayBusy, 0}, {1, G::Hangar, 0, 0}, {1, G::Stand2, 0, 6}, {1, G::Stand3, 0, 6}, {1, G::Any, 0, 7},
	{2, G::Stand1, block::Term1, 7},
	{3, G::Stand2, block::Term2, 6},
	{4, G::Stand3, block::Term3, 5},
	{5, G::StandGroup, block::TaxiwayBusy, 0}, {5, G::Stand2, block::Term2, 3}, {5, G::Stand3, block::Term3, 4}, {5, G::Any, 0, 6},
	{6, G::StandGroup, block::TaxiwayBusy, 0}, {6, G::Stand2, block::Term2, 3}, {6, G::Stand3, 0, 5}, {6, G::Hangar, 0, 1}, {6, G::Any, 0, 7},
	{7, G::StandGroup, block::TaxiwayBusy, 0}, {7, G::Stand1, block::Term1, 2}, {7, G::TakeOff, 0, 8}, {7, G::HeliTakeOff, 0, 23}, {7, G::Hangar, 0, 1}, {7, G::Any, 0, 6},
	{8, G::Any, block::OutWay, 9},
	{9, G::Any, block::RunwayOut, 10},
	{10, G::TakeOff, block::RunwayOut, 11},
	{11, G::StartTakeOff, block::Nothing, 12},
	{12, G::EndTakeOff, block::Nothing, 0},
	{13, G::Flying, block::Nothing, 19}, {13, G::Landing, 0, 14}, {13, G::HeliLanding, 0, 25},
	{14, G::Landing, block::RunwayIn, 15},
	{15, G::Any, block::RunwayIn, 16},
	{16, G::StandGroup, block::RunwayIn, 0}, {16, G::EndLanding, block::InWay, 17},
	{17, G::StandGroup, block::RunwayOut, 0}, {17, G::EndLanding, block::InWay, 18},
	{18, G::EndLanding, block::InWay, 27},
	{19, G::Any, block::Nothing, 20},
	{20, G::Any, block::Nothing, 21},
	{21, G::Any, block::Nothing, 22},
	{22, G::Any, block::Nothing, 13},
	{23, G::Any, block::Nothing, 24},
	{24, G::HeliTakeOff, block::Nothing, 0},
	{25, G::HeliLanding, block::InWay, 26},
	{26, G::HeliEndLanding, block::InWay, 18},
	{27, G::StandGroup, block::TaxiwayBusy, 27}, {27, G::Stand1, block::Term1, 2}, {27, G::Any, 0, 7},
};

static constexpr AirportPlace INTERNATIONAL_PLACES[] = {
	{7, 55, EXACT, 2}, // 0
	{100, 21, EXACT, 2}, // 1
	{7, 70, 0, 5}, // 2
	{100, 36, 0, 5}, // 3
	{38, 70, EXACT, 0}, // 4
	{38, 54, EXACT, 0}, // 5
	{38, 38, EXACT, 0}, // 6
	{70, 70, EXACT, 4}, // 7
	{70, 54, EXACT, 4}, // 8
	{70, 38, EXACT, 4}, // 9
	{104, 71, EXACT, 4}, // 10
	{104, 55, EXACT, 4}, // 11
	{22, 87, 0, 5}, // 12
	{60, 87, 0, 5}, // 13
	{66, 87, 0, 5}, // 14
	{86, 87, EXACT, 6}, // 15
	{86, 70, 0, 5}, // 16
	{86, 54, 0, 5}, // 17
	{86, 38, 0, 5}, // 18
	{86, 22, 0, 5}, // 19
	{66, 22, 0, 5}, // 20
	{60, 22, 0, 5}, // 21
	{38, 22, 0, 5}, // 22
	{22, 70, 0, 5}, // 23
	{22, 58, 0, 5}, // 24
	{22, 38, 0, 5}, // 25
	{22, 22, EXACT, 6}, // 26
	{22, 6, 0, 5}, // 27
	{3, 6, EXACT, 0}, // 28
	{60, 6, FAST, 5}, // 29
	{105, 6, FAST, 5}, // 30
	{190, 6, FAST | TAKE_OFF, 5}, // 31
	{193, 104, FAST | FLY, 5}, // 32
	{105, 104, FAST | LAND, 5}, // 33
	{3, 104, FAST | BRAKE, 5}, // 34
	{12, 104, FLY, 5}, // 35
	{7, 84, 0, 5}, // 36
	{1, 209, FAST | FLY, 5}, // 37
	{1, 6, FAST | FLY, 5}, // 38
	{273, 6, FAST | FLY, 5}, // 39
	{305, 81, FAST | FLY, 5}, // 40
	{128, 80, FAST | FLY, 5}, // 41
	{128, 80, FAST | FLY, 5}, // 42
	{96, 71, FAST | FLY, 5}, // 43
	{96, 55, FAST | FLY, 5}, // 44
	{96, 71, LOWER, 5}, // 45
	{96, 55, LOWER, 5}, // 46
	{104, 71, RISE, 5}, // 47
	{104, 55, RISE, 5}, // 48
	{104, 32, FAST | FLY, 5}, // 49
	{104, 32, LOWER, 5}, // 50
	{7, 70, RISE, 5}, // 51
	{100, 36, RISE, 5}, // 52
};

static constexpr AirportStep INTERNATIONAL_STEPS[] = {
	{0, G::Hangar, block::Nothing, 2}, {0, G::StandGroup, block::TermGroup1, 0}, {0, G::StandGroup, block::TermGroup2Enter1, 1}, {0, G::HeliTakeOff, block::AirportEntrance, 2}, {0, G::Any, 0, 2},
	{1, G::Hangar, block::Nothing, 3}, {1, G::StandGroup, block::Hangar2Area, 1}, {1, G::HeliTakeOff, block::Hangar2Area, 3}, {1, G::Any, 0, 3},
	{2, G::StandGroup, block::AirportEntrance, 0}, {2, G::Hangar, 0, 0}, {2, G::Stand4, 0, 12}, {2, G::Stand5, 0, 12}, {2, G::Stand6, 0, 12}, {2, G::Helipad1, 0, 12}, {2, G::Helipad2, 0, 12}, {2, G::HeliTakeOff, 0, 51}, {2, G::Any, 0, 23},
	{3, G::StandGroup, block::Hangar2Area, 0}, {3, G::Hangar, 0, 1}, {3, G::HeliTakeOff, 0, 52}, {3, G::Any, 0, 18},
	{4, G::Stand1, block::Term1, 23}, {4, G::Hangar, block::AirportEntrance, 23}, {4, G::Any, 0, 23},
	{5, G::Stand2, block::Term2, 24}, {5, G::Hangar, block::AirportEntrance, 24}, {5, G::Any, 0, 24},
	{6, G::Stand3, block::Term3, 25}, {6, G::Hangar, block::AirportEntrance, 25}, {6, G::Any, 0, 25},
	{7, G::Stand4, block::Term4, 16}, {7, G::Hangar, block::Hangar2Area, 16}, {7, G::Any, 0, 16},
	{8, G::Stand5, block::Term5, 17}, {8, G::Hangar, block::Hangar2Area, 17}, {8, G::Any, 0, 17},
	{9, G::Stand6, block::Term6, 18}, {9, G::Hangar, block::Hangar2Area, 18}, {9, G::Any, 0, 18},
	{10, G::Helipad1, block::Helipad1, 10}, {10, G::Hangar, block::Hangar2Area, 16}, {10, G::HeliTakeOff, 0, 47},
	{11, G::Helipad2, block::Helipad2, 11}, {11, G::Hangar, block::Hangar2Area, 17}, {11, G::HeliTakeOff, 0, 48},
	{12, G::Any, block::TermGroup2Enter1, 13},
	{13, G::Any, block::TermGroup2Enter1, 14},
	{14, G::Any, block::TermGroup2Enter2, 15},
	{15, G::Any, block::TermGroup2Enter2, 16},
	{16, G::StandGroup, block::TermGroup2, 0}, {16, G::Stand4, block::Term4, 7}, {16, G::Helipad1, block::Helipad1, 10}, {16, G::HeliTakeOff, block::Helipad1, 10}, {16, G::Any, 0, 17},
	{17, G::StandGroup, block::TermGroup2, 0}, {17, G::Stand5, block::Term5, 8}, {17, G::Stand4, 0, 16}, {17, G::Helipad1, 0, 16}, {17, G::Helipad2, block::Helipad2, 11}, {17, G::HeliTakeOff, block::Helipad2, 11}, {17, G::Any, 0, 18},
	{18, G::StandGroup, block::TermGroup2, 0}, {18, G::Stand6, block::Term6, 9}, {18, G::TakeOff, 0, 19}, {18, G::Hangar, block::Hangar2Area, 3}, {18, G::Any, 0, 17},
	{19, G::Any, block::TermGroup2Exit1, 20},
	{20, G::Any, block::TermGroup2Exit1, 21},
	{21, G::Any, block::TermGroup2Exit2, 22},
	{22, G::Any, block::TermGroup2Exit2, 26},
	{23, G::StandGroup, block::TermGroup1, 0}, {23, G::Stand1, block::Term1, 4}, {23, G::Hangar, block::AirportEntrance, 2}, {23, G::Any, 0, 24},
	{24, G::StandGroup, block::TermGroup1, 0}, {24, G::Stand2, block::Term2, 5}, {24, G::Stand1, 0, 23}, {24, G::Hangar, 0, 23}, {24, G::Any, 0, 25},
	{25, G::StandGroup, block::TermGroup1, 0}, {25, G::Stand3, block::Term3, 6}, {25, G::TakeOff, 0, 26}, {25, G::Any, 0, 24},
	{26, G::StandGroup, block::TaxiwayBusy, 0}, {26, G::TakeOff, 0, 27}, {26, G::Any, 0, 25},
	{27, G::Any, block::OutWay, 28},
	{28, G::TakeOff, block::OutWay, 29},
	{29, G::Any, block::RunwayOut, 30},
	{30, G::StartTakeOff, block::Nothing, 31},
	{31, G::EndTakeOff, block::Nothing, 0},
	{32, G::Flying, block::Nothing, 37}, {32, G::Landing, 0, 33}, {32, G::HeliLanding, 0, 41},
	{33, G::Landing, block::RunwayIn, 34},
	{34, G::Any, block::RunwayIn, 35},
	{35, G::Any, block::RunwayIn, 36},
	{36, G::EndLanding, block::InWay, 36}, {36, G::StandGroup, block::TermGroup1, 0}, {36, G::StandGroup, block::TermGroup2Enter1, 1}, {36, G::Stand4, 0, 12}, {36, G::Stand5, 0, 12}, {36, G::Stand6, 0, 12}, {36, G::Any, 0, 2},
	{37, G::Any, block::Nothing, 38},
	{38, G::Any, block::Nothing, 39},
	{39, G::Any, block::Nothing, 40},
	{40, G::Any, block::Nothing, 32},
	{41, G::HeliLanding, block::PreHelipad, 42},
	{42, G::HeliEndLanding, block::PreHelipad, 42}, {42, G::Helipad1, 0, 43}, {42, G::Helipad2, 0, 44}, {42, G::Hangar, 0, 49},
	{43, G::Any, block::Nothing, 45},
	{44, G::Any, block::Nothing, 46},
	{45, G::StandGroup, block::Nothing, 0}, {45, G::Helipad1, block::Helipad1, 10},
	{46, G::StandGroup, block::Nothing, 0}, {46, G::Helipad2, block::Helipad2, 11},
	{47, G::HeliTakeOff, block::Nothing, 0},
	{48, G::HeliTakeOff, block::Nothing, 0},
	{49, G::Any, block::Hangar2Area, 50},
	{50, G::Any, block::Hangar2Area, 3},
	{51, G::HeliTakeOff, block::Nothing, 0},
	{52, G::HeliTakeOff, block::Nothing, 0},
};

static constexpr AirportPlace COMMUTER_PLACES[] = {
	{69, 3, EXACT, 2}, // 0
	{72, 22, 0, 5}, // 1
	{8, 22, EXACT, 0}, // 2
	{24, 36, EXACT, 2}, // 3
	{40, 36, EXACT, 2}, // 4
	{56, 36, EXACT, 2}, // 5
	{40, 8, EXACT, 4}, // 6
	{56, 8, EXACT, 4}, // 7
	{24, 22, 0, 0}, // 8
	{40, 22, 0, 0}, // 9
	{56, 22, 0, 0}, // 10
	{72, 40, 0, 2}, // 11
	{72, 54, EXACT, 4}, // 12
	{7, 54, FAST, 5}, // 13
	{5, 54, FAST, 5}, // 14
	{-79, 54, FAST | TAKE_OFF, 5}, // 15
	{145, 54, FAST | FLY, 5}, // 16
	{73, 54, FAST | LAND, 5}, // 17
	{3, 54, FAST | BRAKE, 5}, // 18
	{12, 54, FLY, 6}, // 19
	{8, 32, 0, 6}, // 20
	{1, 149, FAST | FLY, 5}, // 21
	{1, 6, FAST | FLY, 5}, // 22
	{193, 6, FAST | FLY, 5}, // 23
	{225, 62, FAST | FLY, 5}, // 24
	{80, 0, FAST | FLY, 5}, // 25
	{80, 0, FAST | FLY, 5}, // 26
	{32, 8, FAST | FLY, 5}, // 27
	{48, 8, FAST | FLY, 5}, // 28
	{32, 8, LOWER, 5}, // 29
	{48, 8, LOWER, 5}, // 30
	{32, 8, RISE, 5}, // 31
	{48, 8, RISE, 5}, // 32
	{64, 22, FAST | FLY, 5}, // 33
	{64, 22, LOWER, 5}, // 34
	{40, 8, EXACT, 5}, // 35
	{56, 8, EXACT, 5}, // 36
	{64, 25, RISE, 5}, // 37
};

static constexpr AirportStep COMMUTER_STEPS[] = {
	{0, G::Hangar, block::Nothing, 1}, {0, G::HeliTakeOff, block::TaxiwayBusy, 1}, {0, G::Any, 0, 1},
	{1, G::StandGroup, block::TaxiwayBusy, 0}, {1, G::Hangar, 0, 0}, {1, G::TakeOff, 0, 11}, {1, G::Stand1, block::TaxiwayBusy, 10}, {1, G::Stand2, block::TaxiwayBusy, 10}, {1, G::Stand3, block::TaxiwayBusy, 10}, {1, G::Helipad1, block::TaxiwayBusy, 10}, {1, G::Helipad2, block::TaxiwayBusy, 10}, {1, G::HeliTakeOff, block::TaxiwayBusy, 37}, {1, G::Any, 0, 0},
	{2, G::StandGroup, block::AirportEntrance, 2}, {2, G::Hangar, 0, 8}, {2, G::Stand1, 0, 8}, {2, G::Stand2, 0, 8}, {2, G::Stand3, 0, 8}, {2, G::Helipad1, 0, 8}, {2, G::Helipad2, 0, 8}, {2, G::HeliTakeOff, 0, 8}, {2, G::Any, 0, 2},
	{3, G::Stand1, block::Term1, 8}, {3, G::Hangar, 0, 8}, {3, G::TakeOff, 0, 8}, {3, G::Any, 0, 3},
	{4, G::Stand2, block::Term2, 9}, {4, G::Hangar, 0, 9}, {4, G::TakeOff, 0, 9}, {4, G::Any, 0, 4},
	{5, G::Stand3, block::Term3, 10}, {5, G::Hangar, 0, 10}, {5, G::TakeOff, 0, 10}, {5, G::Any, 0, 5},
	{6, G::Helipad1, block::Helipad1, 6}, {6, G::Hangar, block::TaxiwayBusy, 9}, {6, G::HeliTakeOff, 0, 35},
	{7, G::Helipad2, block::Helipad2, 7}, {7, G::Hangar, block::TaxiwayBusy, 10}, {7, G::HeliTakeOff, 0, 36},
	{8, G::StandGroup, block::TaxiwayBusy, 8}, {8, G::TakeOff, block::TaxiwayBusy, 9}, {8, G::Hangar, block::TaxiwayBusy, 9}, {8, G::Stand1, block::Term1, 3}, {8, G::Any, block::TaxiwayBusy, 9},
	{9, G::StandGroup, block::TaxiwayBusy, 9}, {9, G::TakeOff, block::TaxiwayBusy, 10}, {9, G::Hangar, block::TaxiwayBusy, 10}, {9, G::Stand2, block::Term2, 4}, {9, G::Helipad1, block::Helipad1, 6}, {9, G::HeliTakeOff, block::Helipad1, 6}, {9, G::Stand1, block::TaxiwayBusy, 8}, {9, G::Any, block::TaxiwayBusy, 10},
	{10, G::StandGroup, block::TaxiwayBusy, 10}, {10, G::Stand3, block::Term3, 5}, {10, G::Helipad1, 0, 9}, {10, G::Helipad2, block::Helipad2, 7}, {10, G::HeliTakeOff, 0, 1}, {10, G::TakeOff, block::TaxiwayBusy, 1}, {10, G::Hangar, block::TaxiwayBusy, 1}, {10, G::Any, block::TaxiwayBusy, 9},
	{11, G::Any, block::OutWay, 12},
	{12, G::TakeOff, block::RunwayInOut, 13},
	{13, G::Any, block::RunwayInOut, 14},
	{14, G::StartTakeOff, block::RunwayInOut, 15},
	{15, G::EndTakeOff, block::Nothing, 0},
	{16, G::Flying, block::Nothing, 21}, {16, G::Landing, block::InWay, 17}, {16, G::HeliLanding, 0, 25},
	{17, G::Landing, block::RunwayInOut, 18},
	{18, G::Any, block::RunwayInOut, 19},
	{19, G::Any, block::RunwayInOut, 20},
	{20, G::EndLanding, block::InWay, 2},
	{21, G::Any, block::Nothing, 22},
	{22, G::Any, block::Nothing, 23},
	{23, G::Any, block::Nothing, 24},
	{24, G::Any, block::Nothing, 16},
	{25, G::HeliLanding, block::PreHelipad, 26},
	{26, G::HeliEndLanding, block::PreHelipad, 26}, {26, G::Helipad1, 0, 27}, {26, G::Helipad2, 0, 28}, {26, G::Hangar, 0, 33},
	{27, G::Any, block::Nothing, 29},
	{28, G::Any, block::Nothing, 30},
	{29, G::StandGroup, block::Nothing, 0}, {29, G::Helipad1, block::Helipad1, 6},
	{30, G::StandGroup, block::Nothing, 0}, {30, G::Helipad2, block::Helipad2, 7},
	{31, G::HeliTakeOff, block::Nothing, 0},
	{32, G::HeliTakeOff, block::Nothing, 0},
	{33, G::Any, block::TaxiwayBusy, 34},
	{34, G::Any, block::TaxiwayBusy, 1},
	{35, G::Any, block::Helipad1, 31},
	{36, G::Any, block::Helipad2, 32},
	{37, G::HeliTakeOff, block::Nothing, 0},
};

static constexpr AirportPlace HELIDEPOT_PLACES[] = {
	{24, 4, EXACT, 4}, // 0
	{24, 28, 0, 5}, // 1
	{5, 38, FAST | FLY, 5}, // 2
	{-15, -15, FAST | FLY, 5}, // 3
	{-15, -49, FAST | FLY, 5}, // 4
	{49, -49, FAST | FLY, 5}, // 5
	{49, -15, FAST | FLY, 5}, // 6
	{8, 32, FAST | FLY, 6}, // 7
	{8, 32, FAST | FLY, 6}, // 8
	{8, 16, FAST | FLY, 6}, // 9
	{8, 16, LOWER, 6}, // 10
	{8, 24, RISE, 5}, // 11
	{32, 24, FAST | FLY, 6}, // 12
	{32, 24, LOWER, 6}, // 13
	{8, 24, EXACT, 6}, // 14
	{24, 28, RISE, 5}, // 15
	{8, 24, RISE, 0}, // 16
	{8, 24, FLY | EXACT, 3}, // 17
};

static constexpr AirportStep HELIDEPOT_STEPS[] = {
	{0, G::Hangar, block::Nothing, 1},
	{1, G::StandGroup, block::Hangar2Area, 0}, {1, G::Hangar, 0, 0}, {1, G::Helipad1, block::Helipad1, 14}, {1, G::HeliTakeOff, 0, 15}, {1, G::Any, 0, 0},
	{2, G::Flying, block::Nothing, 3}, {2, G::HeliLanding, block::PreHelipad, 7}, {2, G::Hangar, 0, 12}, {2, G::HeliTakeOff, block::Nothing, 16},
	{3, G::Any, block::Nothing, 4},
	{4, G::Any, block::Nothing, 5},
	{5, G::Any, block::Nothing, 6},
	{6, G::Any, block::Nothing, 2},
	{7, G::HeliLanding, block::PreHelipad, 8},
	{8, G::HeliEndLanding, block::PreHelipad, 8}, {8, G::Helipad1, 0, 9}, {8, G::Hangar, 0, 12}, {8, G::Any, 0, 2},
	{9, G::Any, block::Nothing, 10},
	{10, G::StandGroup, block::Nothing, 10}, {10, G::Helipad1, block::Helipad1, 14}, {10, G::Hangar, 0, 1}, {10, G::Any, 0, 14},
	{11, G::HeliTakeOff, block::Nothing, 0},
	{12, G::Any, block::Hangar2Area, 13},
	{13, G::Any, block::Hangar2Area, 1},
	{14, G::Helipad1, block::Helipad1, 14}, {14, G::Hangar, 0, 1}, {14, G::HeliTakeOff, 0, 17},
	{15, G::HeliTakeOff, block::Nothing, 0},
	{16, G::HeliTakeOff, 0, 14},
	{17, G::Any, block::Nothing, 11},
};

static constexpr AirportPlace INTERCONTINENTAL_PLACES[] = {
	{8, 87, EXACT, 2}, // 0
	{136, 72, EXACT, 2}, // 1
	{8, 104, 0, 5}, // 2
	{136, 88, 0, 5}, // 3
	{56, 120, EXACT, 7}, // 4
	{56, 104, EXACT, 0}, // 5
	{56, 88, EXACT, 0}, // 6
	{56, 72, EXACT, 0}, // 7
	{88, 120, EXACT, 5}, // 8
	{88, 104, EXACT, 4}, // 9
	{88, 88, EXACT, 4}, // 10
	{88, 72, EXACT, 4}, // 11
	{88, 56, EXACT, 2}, // 12
	{72, 56, EXACT, 4}, // 13
	{40, 136, 0, 5}, // 14
	{56, 136, 0, 5}, // 15
	{88, 136, 0, 5}, // 16
	{104, 136, 0, 5}, // 17
	{104, 120, 0, 5}, // 18
	{104, 104, 0, 5}, // 19
	{104, 88, 0, 5}, // 20
	{104, 72, 0, 5}, // 21
	{104, 56, 0, 5}, // 22
	{104, 40, 0, 5}, // 23
	{56, 40, 0, 5}, // 24
	{40, 40, 0, 5}, // 25
	{40, 120, 0, 5}, // 26
	{40, 104, 0, 5}, // 27
	{40, 88, 0, 5}, // 28
	{40, 72, 0, 5}, // 29
	{18, 72, 0, 6}, // 30
	{8, 40, 0, 6}, // 31
	{8, 24, EXACT, 0}, // 32
	{119, 24, FAST, 5}, // 33
	{117, 24, FAST, 5}, // 34
	{197, 24, FAST | TAKE_OFF, 5}, // 35
	{254, 84, FAST | FLY, 5}, // 36
	{117, 168, FAST | LAND, 5}, // 37
	{8, 168, FAST | BRAKE, 5}, // 38
	{8, 168, 0, 5}, // 39
	{8, 144, 0, 6}, // 40
	{8, 128, 0, 6}, // 41
	{8, 120, EXACT, 6}, // 42
	{56, 344, FAST | FLY, 5}, // 43
	{-200, 88, FAST | FLY, 5}, // 44
	{56, -168, FAST | FLY, 5}, // 45
	{312, 88, FAST | FLY, 5}, // 46
	{96, 40, FAST, 5}, // 47
	{96, 40, FAST, 5}, // 48
	{82, 54, FAST | FLY, 5}, // 49
	{64, 56, FAST | FLY, 5}, // 50
	{81, 55, LOWER, 5}, // 51
	{64, 56, LOWER, 5}, // 52
	{80, 56, RISE, 5}, // 53
	{64, 56, RISE, 5}, // 54
	{136, 96, FAST | FLY, 5}, // 55
	{136, 96, LOWER, 5}, // 56
	{126, 104, 0, 2}, // 57
	{136, 136, 0, 4}, // 58
	{136, 152, EXACT, 4}, // 59
	{16, 152, FAST, 5}, // 60
	{20, 152, FAST, 5}, // 61
	{-56, 152, FAST | TAKE_OFF, 5}, // 62
	{24, 8, FAST | LAND, 5}, // 63
	{136, 8, FAST | BRAKE, 5}, // 64
	{136, 8, 0, 5}, // 65
	{136, 24, 0, 2}, // 66
	{136, 40, 0, 2}, // 67
	{136, 56, EXACT, 4}, // 68
	{-56, 8, FAST | FLY, 5}, // 69
	{88, 40, 0, 5}, // 70
	{72, 40, 0, 5}, // 71
	{88, 57, EXACT, 2}, // 72
	{71, 56, EXACT, 4}, // 73
	{8, 120, RISE, 5}, // 74
	{136, 104, RISE, 5}, // 75
	{197, 168, FAST | FLY, 5}, // 76
};

static constexpr AirportStep INTERCONTINENTAL_STEPS[] = {
	{0, G::Hangar, block::Nothing, 2}, {0, G::StandGroup, block::Hangar1Area | block::TermGroup1, 0}, {0, G::StandGroup, block::Hangar1Area | block::TermGroup1, 1}, {0, G::TakeOff, block::Hangar1Area | block::TermGroup1, 2}, {0, G::Any, 0, 2},
	{1, G::Hangar, block::Nothing, 3}, {1, G::StandGroup, block::Hangar2Area, 1}, {1, G::StandGroup, block::Hangar2Area, 0}, {1, G::Any, 0, 3},
	{2, G::StandGroup, block::Hangar1Area, 0}, {2, G::StandGroup, block::TermGroup1, 0}, {2, G::StandGroup, block::TermGroup1, 1}, {2, G::Hangar, 0, 0}, {2, G::TakeOff, block::TermGroup1, 27}, {2, G::Stand5, 0, 26}, {2, G::Stand6, 0, 26}, {2, G::Stand7, 0, 26}, {2, G::Stand8, 0, 26}, {2, G::Helipad1, 0, 26}, {2, G::Helipad2, 0, 26}, {2, G::HeliTakeOff, 0, 74}, {2, G::Any, 0, 27},
	{3, G::StandGroup, block::Hangar2Area, 0}, {3, G::Hangar, 0, 1}, {3, G::HeliTakeOff, 0, 75}, {3, G::TakeOff, 0, 59}, {3, G::Any, 0, 20},
	{4, G::Stand1, block::Term1, 26}, {4, G::Hangar, block::Hangar1Area | block::TermGroup1, 26}, {4, G::Any, 0, 26},
	{5, G::Stand2, block::Term2, 27}, {5, G::Hangar, block::Hangar1Area | block::TermGroup1, 27}, {5, G::Any, 0, 27},
	{6, G::Stand3, block::Term3, 28}, {6, G::Hangar, block::Hangar1Area | block::TermGroup1, 28}, {6, G::Any, 0, 28},
	{7, G::Stand4, block::Term4, 29}, {7, G::Hangar, block::Hangar1Area | block::TermGroup1, 29}, {7, G::Any, 0, 29},
	{8, G::Stand5, block::Term5, 18}, {8, G::Hangar, block::Hangar2Area, 18}, {8, G::Any, 0, 18},
	{9, G::Stand6, block::Term6, 19}, {9, G::Hangar, block::Hangar2Area, 19}, {9, G::Any, 0, 19},
	{10, G::Stand7, block::Term7, 20}, {10, G::Hangar, block::Hangar2Area, 20}, {10, G::Any, 0, 20},
	{11, G::Stand8, block::Term8, 21}, {11, G::Hangar, block::Hangar2Area, 21}, {11, G::Any, 0, 21},
	{12, G::Helipad1, block::Helipad1, 12}, {12, G::Hangar, 0, 70}, {12, G::HeliTakeOff, 0, 72},
	{13, G::Helipad2, block::Helipad2, 13}, {13, G::Hangar, 0, 71}, {13, G::HeliTakeOff, 0, 73},
	{14, G::Any, block::TermGroup2Enter1, 15},
	{15, G::Any, block::TermGroup2Enter1, 16},
	{16, G::Any, block::TermGroup2Enter2, 17},
	{17, G::Any, block::TermGroup2Enter2, 18},
	{18, G::StandGroup, block::TermGroup2, 0}, {18, G::Stand5, block::Term5, 8}, {18, G::TakeOff, 0, 19}, {18, G::HeliTakeOff, block::Helipad1, 19}, {18, G::Any, block::TermGroup2Exit1, 19},
	{19, G::StandGroup, block::TermGroup2, 0}, {19, G::Stand6, block::Term6, 9}, {19, G::Stand5, 0, 18}, {19, G::TakeOff, 0, 57}, {19, G::HeliTakeOff, block::Helipad1, 20}, {19, G::Any, block::TermGroup2Exit1, 20},
	{20, G::StandGroup, block::TermGroup2, 0}, {20, G::Stand7, block::Term7, 10}, {20, G::Stand5, 0, 19}, {20, G::Stand6, 0, 19}, {20, G::Hangar, block::Hangar2Area, 3}, {20, G::TakeOff, 0, 19}, {20, G::Any, block::TermGroup2Exit1, 21},
	{21, G::StandGroup, block::TermGroup2, 0}, {21, G::Stand8, block::Term8, 11}, {21, G::Hangar, block::Hangar2Area, 20}, {21, G::Stand5, 0, 20}, {21, G::Stand6, 0, 20}, {21, G::Stand7, 0, 20}, {21, G::TakeOff, 0, 20}, {21, G::Any, block::TermGroup2Exit1, 22},
	{22, G::StandGroup, block::TermGroup2, 0}, {22, G::Hangar, 0, 21}, {22, G::Stand5, 0, 21}, {22, G::Stand6, 0, 21}, {22, G::Stand7, 0, 21}, {22, G::Stand8, 0, 21}, {22, G::TakeOff, 0, 21}, {22, G::Any, 0, 23},
	{23, G::Any, block::TermGroup2Exit1, 70},
	{24, G::Any, block::TermGroup2Exit2, 25},
	{25, G::StandGroup, block::TermGroup2Exit2, 0}, {25, G::Hangar, block::Hangar1Area | block::TermGroup1, 29}, {25, G::Any, 0, 29},
	{26, G::StandGroup, block::TermGroup1, 0}, {26, G::Stand1, block::Term1, 4}, {26, G::Hangar, block::Hangar1Area, 27}, {26, G::Stand5, block::TermGroup2Enter1, 14}, {26, G::Stand6, block::TermGroup2Enter1, 14}, {26, G::Stand7, block::TermGroup2Enter1, 14}, {26, G::Stand8, block::TermGroup2Enter1, 14}, {26, G::Helipad1, block::TermGroup2Enter1, 14}, {26, G::Helipad2, block::TermGroup2Enter1, 14}, {26, G::HeliTakeOff, block::TermGroup2Enter1, 14}, {26, G::Any, 0, 27},
	{27, G::StandGroup, block::TermGroup1, 0}, {27, G::Stand2, block::Term2, 5}, {27, G::Hangar, block::Hangar1Area, 2}, {27, G::Stand1, 0, 26}, {27, G::Stand5, 0, 26}, {27, G::Stand6, 0, 26}, {27, G::Stand7, 0, 26}, {27, G::Stand8, 0, 26}, {27, G::Helipad1, 0, 14}, {27, G::Helipad2, 0, 14}, {27, G::Any, 0, 28},
	{28, G::StandGroup, block::TermGroup1, 0}, {28, G::Stand3, block::Term3, 6}, {28, G::Hangar, block::Hangar1Area, 27}, {28, G::Stand1, 0, 27}, {28, G::Stand2, 0, 27}, {28, G::Stand4, 0, 29}, {28, G::Stand5, 0, 14}, {28, G::Stand6, 0, 14}, {28, G::Stand7, 0, 14}, {28, G::Stand8, 0, 14}, {28, G::Helipad1, 0, 14}, {28, G::Helipad2, 0, 14}, {28, G::Any, 0, 29},
	{29, G::StandGroup, block::TermGroup1, 0}, {29, G::Stand4, block::Term4, 7}, {29, G::Hangar, block::Hangar1Area, 27}, {29, G::TakeOff, 0, 30}, {29, G::Any, 0, 28},
	{30, G::Any, block::OutWay3, 31},
	{31, G::Any, block::OutWay, 32},
	{32, G::TakeOff, block::RunwayOut, 33},
	{33, G::Any, block::RunwayOut, 34},
	{34, G::StartTakeOff, block::Nothing, 35},
	{35, G::EndTakeOff, block::Nothing, 0},
	{36, G::Any, 0, 0},
	{37, G::Landing, block::RunwayIn, 38},
	{38, G::Any, block::RunwayIn, 39},
	{39, G::Any, block::RunwayIn, 40},
	{40, G::EndLanding, block::RunwayIn, 41},
	{41, G::Any, block::InWay, 42},
	{42, G::StandGroup, block::InWay, 0}, {42, G::StandGroup, block::TermGroup1, 0}, {42, G::StandGroup, block::TermGroup1, 1}, {42, G::Hangar, 0, 2}, {42, G::Any, 0, 26},
	{43, G::Any, 0, 44},
	{44, G::Flying, 0, 45}, {44, G::HeliLanding, 0, 47}, {44, G::Landing, 0, 69}, {44, G::Any, 0, 45},
	{45, G::Any, 0, 46},
	{46, G::Flying, 0, 43}, {46, G::Landing, 0, 76}, {46, G::Any, 0, 43},
	{47, G::HeliLanding, block::PreHelipad, 48},
	{48, G::HeliEndLanding, block::PreHelipad, 48}, {48, G::Helipad1, 0, 49}, {48, G::Helipad2, 0, 50}, {48, G::Hangar, 0, 55},
	{49, G::Any, block::Nothing, 51},
	{50, G::Any, block::Nothing, 52},
	{51, G::StandGroup, block::Nothing, 0}, {51, G::Helipad1, block::Helipad1, 12}, {51, G::Hangar, 0, 55}, {51, G::Any, 0, 12},
	{52, G::StandGroup, block::Nothing, 0}, {52, G::Helipad2, block::Helipad2, 13}, {52, G::Hangar, 0, 55}, {52, G::Any, 0, 13},
	{53, G::HeliTakeOff, block::Nothing, 0},
	{54, G::HeliTakeOff, block::Nothing, 0},
	{55, G::Any, block::Hangar2Area, 56},
	{56, G::Any, block::Hangar2Area, 3},
	{57, G::StandGroup, block::OutWay2, 0}, {57, G::TakeOff, 0, 58}, {57, G::Any, 0, 58},
	{58, G::Any, block::OutWay2, 59},
	{59, G::TakeOff, block::RunwayOut2, 60},
	{60, G::Any, block::RunwayOut2, 61},
	{61, G::StartTakeOff, block::Nothing, 62},
	{62, G::EndTakeOff, block::Nothing, 0},
	{63, G::Landing, block::RunwayIn2, 64},
	{64, G::Any, block::RunwayIn2, 65},
	{65, G::Any, block::RunwayIn2, 66},
	{66, G::EndLanding, block::RunwayIn2, 0}, {66, G::StandGroup, 0, 1}, {66, G::StandGroup, 0, 0}, {66, G::Any, 0, 67},
	{67, G::Any, block::InWay2, 68},
	{68, G::StandGroup, block::InWay2, 0}, {68, G::StandGroup, block::TermGroup2, 1}, {68, G::StandGroup, block::TermGroup1, 0}, {68, G::Hangar, block::Hangar2Area, 22}, {68, G::Any, 0, 22},
	{69, G::StandGroup, block::RunwayIn2, 0}, {69, G::Any, block::RunwayIn2, 63},
	{70, G::StandGroup, block::TermGroup2Exit1, 0}, {70, G::Helipad1, block::Helipad1, 12}, {70, G::HeliTakeOff, block::Helipad1, 12}, {70, G::Any, 0, 71},
	{71, G::StandGroup, block::TermGroup2Exit1, 0}, {71, G::Helipad2, block::Helipad2, 13}, {71, G::HeliTakeOff, block::Helipad1, 12}, {71, G::Any, 0, 24},
	{72, G::Any, block::Helipad1, 53},
	{73, G::Any, block::Helipad2, 54},
	{74, G::HeliTakeOff, block::Nothing, 0},
	{75, G::HeliTakeOff, block::Nothing, 0},
	{76, G::StandGroup, block::RunwayIn, 0}, {76, G::Any, block::RunwayIn, 37},
};

static constexpr AirportPlace HELISTATION_PLACES[] = {
	{8, 3, EXACT, 2}, // 0
	{8, 22, 0, 5}, // 1
	{116, 24, FAST | FLY, 5}, // 2
	{14, 22, RISE, 5}, // 3
	{24, 22, 0, 5}, // 4
	{40, 22, 0, 5}, // 5
	{40, 8, EXACT, 4}, // 6
	{56, 8, EXACT, 4}, // 7
	{56, 24, EXACT, 4}, // 8
	{40, 8, EXACT, 5}, // 9
	{56, 8, EXACT, 5}, // 10
	{56, 24, EXACT, 5}, // 11
	{32, 8, RISE, 5}, // 12
	{48, 8, RISE, 5}, // 13
	{48, 24, RISE, 5}, // 14
	{84, 24, FAST | FLY, 5}, // 15
	{68, 24, FAST | FLY, 5}, // 16
	{32, 8, FAST | FLY, 5}, // 17
	{48, 8, FAST | FLY, 5}, // 18
	{48, 24, FAST | FLY, 4}, // 19
	{40, 8, LOWER, 5}, // 20
	{48, 8, LOWER, 5}, // 21
	{48, 24, LOWER, 5}, // 22
	{0, 22, FAST | FLY, 5}, // 23
	{0, 22, LOWER, 5}, // 24
	{148, -8, FAST | FLY, 5}, // 25
	{148, 8, FAST | FLY, 5}, // 26
	{132, 24, FAST | FLY, 5}, // 27
	{100, 24, FAST | FLY, 5}, // 28
	{84, 8, FAST | FLY, 5}, // 29
	{84, -8, FAST | FLY, 5}, // 30
	{100, -24, FAST | FLY, 5}, // 31
	{132, -24, FAST | FLY, 5}, // 32
};

static constexpr AirportStep HELISTATION_STEPS[] = {
	{0, G::Hangar, block::Nothing, 8}, {0, G::Helipad1, 0, 1}, {0, G::Helipad2, 0, 1}, {0, G::Helipad3, 0, 1}, {0, G::HeliTakeOff, 0, 1}, {0, G::Any, 0, 0},
	{1, G::StandGroup, block::Hangar2Area, 0}, {1, G::Hangar, 0, 0}, {1, G::HeliTakeOff, 0, 3}, {1, G::Any, 0, 4},
	{2, G::Flying, block::Nothing, 28}, {2, G::HeliLanding, 0, 15}, {2, G::Any, 0, 28},
	{3, G::HeliTakeOff, block::Nothing, 0},
	{4, G::StandGroup, block::TaxiwayBusy, 0}, {4, G::Hangar, block::Hangar2Area, 1}, {4, G::HeliTakeOff, 0, 1}, {4, G::Any, 0, 5},
	{5, G::StandGroup, block::TaxiwayBusy, 0}, {5, G::Helipad1, block::Helipad1, 6}, {5, G::Helipad2, block::Helipad2, 7}, {5, G::Helipad3, block::Helipad3, 8}, {5, G::Any, 0, 4},
	{6, G::Helipad1, block::Helipad1, 5}, {6, G::Hangar, block::Hangar2Area, 5}, {6, G::HeliTakeOff, 0, 9}, {6, G::Any, 0, 6},
	{7, G::Helipad2, block::Helipad2, 5}, {7, G::Hangar, block::Hangar2Area, 5}, {7, G::HeliTakeOff, 0, 10}, {7, G::Any, 0, 7},
	{8, G::Helipad3, block::Helipad3, 5}, {8, G::Hangar, block::Hangar2Area, 5}, {8, G::HeliTakeOff, 0, 11}, {8, G::Any, 0, 8},
	{9, G::Any, block::Helipad1, 12},
	{10, G::Any, block::Helipad2, 13},
	{11, G::Any, block::Helipad3, 14},
	{12, G::HeliTakeOff, block::Nothing, 0},
	{13, G::HeliTakeOff, block::Nothing, 0},
	{14, G::HeliTakeOff, block::Nothing, 0},
	{15, G::HeliLanding, block::PreHelipad, 16},
	{16, G::HeliEndLanding, block::PreHelipad, 16}, {16, G::Helipad1, 0, 17}, {16, G::Helipad2, 0, 18}, {16, G::Helipad3, 0, 19}, {16, G::Hangar, 0, 23},
	{17, G::Any, block::Nothing, 20},
	{18, G::Any, block::Nothing, 21},
	{19, G::Any, block::Nothing, 22},
	{20, G::StandGroup, block::Nothing, 0}, {20, G::Helipad1, block::Helipad1, 6}, {20, G::Hangar, 0, 23}, {20, G::Any, 0, 6},
	{21, G::StandGroup, block::Nothing, 0}, {21, G::Helipad2, block::Helipad2, 7}, {21, G::Hangar, 0, 23}, {21, G::Any, 0, 7},
	{22, G::StandGroup, block::Nothing, 0}, {22, G::Helipad3, block::Helipad3, 8}, {22, G::Hangar, 0, 23}, {22, G::Any, 0, 8},
	{23, G::Any, block::Hangar2Area, 24},
	{24, G::Any, block::Hangar2Area, 1},
	{25, G::Any, block::Nothing, 26},
	{26, G::Any, block::Nothing, 27},
	{27, G::Any, block::Nothing, 2},
	{28, G::Any, block::Nothing, 29},
	{29, G::Any, block::Nothing, 30},
	{30, G::Any, block::Nothing, 31},
	{31, G::Any, block::Nothing, 32},
	{32, G::Any, block::Nothing, 25},
};

const AirportSpec &GetAirportSpec(AirportKind kind)
{
	constexpr int ALWAYS = 1000000;
	static const AirportSpec specs[AIRPORT_KINDS] = {
		{"Country airfield", 4, 3, 0, 1959, 4, 3, 7, true, true, 0, 0, 1, {2, 0}, {16, 15, 18, 17}, "bbbH" "gggg" "rrrr", COUNTRY_PLACES, COUNTRY_STEPS},
		{"City airport", 6, 6, 1955, ALWAYS, 5, 5, 24, true, false, 0, 0, 1, {3, 0}, {26, 29, 27, 28}, "basaaH" "bbbsaa" "bsbaaa" "daaaat" "gaaaad" "rrrrrr", CITY_PLACES, CITY_STEPS},
		{"Heliport", 1, 1, 1963, ALWAYS, 4, 1, 4, false, false, 1, 20, 0, {0, 0}, {7, 7, 7, 7}, "h", HELIPORT_PLACES, HELIPORT_STEPS},
		{"Metropolitan airport", 6, 6, 1980, ALWAYS, 6, 8, 28, true, false, 0, 0, 1, {3, 0}, {20, 19, 22, 21}, "basaaH" "bbbsaa" "bsbaaa" "daaaat" "rrrrrr" "rrrrrr", METROPOLITAN_PLACES, METROPOLITAN_STEPS},
		{"International airport", 7, 7, 1990, ALWAYS, 8, 17, 42, true, false, 2, 0, 2, {3, 3}, {38, 37, 40, 39}, "rrrrrrr" "daaaaaH" "basbsaa" "Hasbsah" "aastsah" "aaaaaad" "rrrrrrr", INTERNATIONAL_PLACES, INTERNATIONAL_STEPS},
		{"Commuter airport", 5, 4, 1983, ALWAYS, 4, 4, 20, true, true, 2, 0, 1, {3, 0}, {22, 21, 24, 23}, "tbhhH" "aaaaa" "asssa" "rrrrr", COMMUTER_PLACES, COMMUTER_STEPS},
		{"Helicopter depot", 2, 2, 1976, ALWAYS, 4, 2, 7, false, false, 1, 0, 1, {0, 0}, {4, 4, 4, 4}, "bH" "ha", HELIDEPOT_PLACES, HELIDEPOT_STEPS},
		{"Intercontinental airport", 9, 11, 2002, ALWAYS, 10, 25, 72, true, false, 2, 0, 2, {4, 4}, {44, 43, 46, 45},
			"drrrrrrrr" "rrrrrrrra" "agaaaaada" "aaathhaaa" "aaasbsabH" "Hbasbsaaa" "aaasbsaaa" "aaasbsaaa" "agaaaaaga" "arrrrrrrr" "rrrrrrrrg", INTERCONTINENTAL_PLACES, INTERCONTINENTAL_STEPS},
		{"Helicopter station", 4, 2, 1980, ALWAYS, 4, 3, 14, false, false, 3, 0, 1, {0, 0}, {25, 25, 25, 25}, "Hbhh" "aaah", HELISTATION_PLACES, HELISTATION_STEPS},
	};
	return specs[std::min(static_cast<size_t>(kind), AIRPORT_KINDS - 1)];
}

std::span<const AirportStep> AirportSpec::StepsAt(uint8_t place) const
{
	/* They are in the order of their places. */
	const auto [first, last] = std::equal_range(this->steps.begin(), this->steps.end(), AirportStep{place, AirportGoal::Any, 0, 0}, [](const AirportStep &a, const AirportStep &b) { return a.place < b.place; });
	return {first, last};
}

} // namespace rf

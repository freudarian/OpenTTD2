// Riverfold: people of one soft piece each. Their own walk stands in a table (the texture T_People), and the material M_ArtSoft bends the piece with it.
// So somebody is one instance for the graphics card, and no coat or sleeve is stiff. Made for version 49: before, a person was 7 to 13 stiff pieces.
#pragma once
#include "street.h"
#include <array>
#include <vector>

namespace rv::art {

/** What a body does. Each is a circle of SOFT_FRAMES frames: two steps, or SOFT_SECONDS for who stands or sits. There is room for no more: with all BODY_KINDS the table has 15,808 of the 16,384 rows that a texture may have. */
enum class SoftClip : uint8_t {
	Easy, Brisk,                     ///< Walks with free arms.
	Grip,                            ///< With something in the left hand that hangs down.
	Umbrella, Pull, PullUmbrella,    ///< The left hand up; the right one forward, for a dog or a child.
	Push, Cane,
	Stands, Talks, StandsUmbrella, Reads, Phones, HandAtSide, StandsPush, StandsPull,
	Sits, SitsReads, SitsDrives,     ///< On a seat .45 m above the origin.
	Cycles,                          ///< Once around is once around with the pedals. The origin is that of the CYCLE.
	Hammers, Shovels, Sweeps, Points, Cheers, Waves, ///< See WorkOf.
	COUNT
};
constexpr int SOFT_FRAMES = 32, SOFT_BONES = 23, SOFT_ROWS = SOFT_FRAMES * static_cast<int>(SoftClip::COUNT); ///< Rows of the table for one kind of body.
constexpr double SOFT_SECONDS = 12;
constexpr double SOFT_REACH = 1.3; ///< Metres that a corner goes from where it is in the piece, at most.

/** Two clips mixed: all of the first one at `much` 1. */
struct SoftMotion {
	SoftClip first = SoftClip::Easy, second = SoftClip::Stands;
	double at = 0, then = 0;         ///< Where they are in their circle: each whole number is once around.
	double much = 1;
	double passed = 0;               ///< How far `at` went since the frame before, for the smoothing over time.
};
/** What a soft piece is made of. `head`: 0 that of the body, or one of SoftHead. */
struct SoftLook { int body, tone; bool bare = false; int head = 0; };
const SoftLook &LookOf(int piece);
/** The piece of somebody with such a body. `who` chooses between its heads. */
int SoftOf(int body, bool bare, uint64_t who);
constexpr bool IsSoft(int piece) { return piece >= piece::SOFT_GENT && piece < piece::SOFT_GENT + piece::SOFT_KINDS; }
/** Metres of one step for somebody of size 1. */
double SoftStep(int piece, SoftClip clip);
/** The motion in the three numbers that go along with an instance: Placement::stretch of a soft piece. The row of the first clip, that of the second one, and `much` in 255 steps with `passed` behind the point. */
V3 SoftNumbers(int piece, const SoftMotion &motion);
/** Where the left and the right hand are, for somebody of size 1 whose feet stand in the origin. */
std::array<V3, 2> SoftHands(int piece, const SoftMotion &motion);

/** Somebody at work or who cheers: how far the back is bent, both arms forward, how high they jump and how far they turn. `at` once around is one blow, one shovel, three waves of who cheers. */
struct SoftWork { double bend = 0, left = .1, right = .1, hop = 0, turn = 0; };
SoftWork WorkOf(SoftClip clip, double at);

/* ---- Only to make the assets. ---- */

/** Eight strips of a coat around the hips: how far its cloth is from the middle, for each 6 cm further down, and its lowest place. */
struct SoftCoat { std::array<std::array<double, 16>, 8> wall{}; double hem = 0; };
struct SoftCorner { V3 p, n; int bone[3]; double weight[3]; };
struct SoftBody { std::vector<std::array<SoftCorner, 3>> corners; std::vector<Paint> paint; SoftCoat coat; };
SoftBody MakeSoft(int piece);
/** For the body of this piece, which all its heads share: SOFT_ROWS rows of SOFT_BONES times three lines of 4 numbers: what moves a corner of the piece, in metres. A corner p goes to p + the sum of its weights x (line · (p, 1)). */
std::vector<float> SoftTable(int piece);
/** Somebody soft as they stand there, bent and painted: for pictures made without Unreal, the same sum as in M_ArtSoft. */
Shape Bend(const Placement &who);

}

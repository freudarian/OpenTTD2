// Riverfold: the bones of soft people, for soft.cpp and soft_models.cpp.
#pragma once
#include "rvart/soft.h"
#include "walk.h"

namespace rv::art {
/** Another head for the same body, 1 to 11: SoftLook::head. */
Shape SoftHead(int head);
}

namespace rv::art::bones {

/** The origin of the piece is at the hips. */
enum Bone { PELVIS, SPINE, CHEST, NECK, HEAD, ARM_L, FORE_L, ARM_R, FORE_R, THIGH_L, CALF_L, FOOT_L, THIGH_R, CALF_R, FOOT_R, COAT };
static_assert(COAT + 8 == SOFT_BONES);
using Pose = std::array<Frame, SOFT_BONES>;
constexpr double HIPS = .86;  ///< Height of the hips in the piece. Below, in the bones at rest, they are the origin.
constexpr double WAIST = .06; ///< Where the strips of a coat begin.
double Rise(double a, double b, double x); ///< Softly from 0 at a to 1 at b.
Frame Rest(int bone);                      ///< Where a bone is in the piece.
/** How a body walks: metres of a step, how far the back is bent, and which of the recorded walks it has, easy and brisk. */
struct Gait { double step, bent; int easy, brisk; };
/** Ten people who walked, in walk_data.cpp. Lengths are parts of a leg, x ahead and y left, from the hips if these moved evenly; angles as Frame has them, all from the way ahead. */
enum WalkLine { HIP_X, HIP_Y, HIP_Z, HIP_TURN, HIP_ROLL, HIP_TIP, FOOT_X, FOOT_Y, FOOT_Z, FOOT_TIP, FOOT_TURN, CHEST_TURN = 16, CHEST_ROLL, CHEST_TIP, HEAD_TURN, HEAD_ROLL, HEAD_TIP, ARM_FORE, ARM_OUT, ARM_BEND, WALK_LINES = 28 }; ///< A right foot is 5 after the left one, a right arm 3.
constexpr int WALKERS = 10, WALK_TERMS = 13;
extern const double WALK_STEP[WALKERS]; ///< Their step, in parts of a leg.
extern const int16_t WALK[WALKERS][WALK_LINES][WALK_TERMS];
Gait GaitOf(int body);
Pose BonesOf(const Gait &gait, SoftClip clip, double at, const SoftCoat *coat, bool hangs = true); ///< From the ground between the feet. Without a coat its strips are left out.

inline Paint SkinOf(int tone) { constexpr uint32_t ALL[] = {0xEDBB96, 0xC68A62, 0x8A5A40}; return Made(Surface::Plain, ALL[tone], .75); }

}

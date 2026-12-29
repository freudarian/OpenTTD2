// Riverfold: small pictures of company managers, put together from ten parts. Drawn by code, without meshes: the game makes a texture from it.
#pragma once
#include "shape.h"
#include <array>
#include <cstdint>
#include <vector>

namespace rv::art {

/** The parts, in the order of rv::Company::face. New ones only at the end: a face must not change. */
enum class FacePart : uint8_t { Skin, Head, Hair, HairColour, Eyes, Brows, Nose, Mouth, Beard, Clothes, End };
constexpr int FACE_PARTS = static_cast<int>(FacePart::End);
/** How many choices each part has. Numbers below that are exactly that choice. */
constexpr std::array<int, FACE_PARTS> FACE_CHOICES = {8, 6, 20, 10, 12, 6, 8, 8, 9, 32};
const char *NameOf(FacePart part);
/** The choices behind any numbers from 0 to 255, such as those that the rules draw by chance. Those faces go well together: long hair has no beard, and half have no glasses. Settled numbers stay as they are. */
std::array<uint8_t, FACE_PARTS> Settled(const std::array<uint8_t, FACE_PARTS> &parts);

struct FaceArt {
	std::array<uint8_t, FACE_PARTS> parts{};
	V3 colours[2] = {Rgb(0x2F6B5E), Rgb(0xE3B04B)}; ///< Of the company: behind the head, and in the pattern there.
	int width = 256, height = 320;                  ///< In pixels. Everything scales; 4 to 5 fits best.
};
/** Four bytes for each pixel: red, green, blue (sRGB) and 255, from the top row down. Takes about .15 s at 256 x 320: draw it on a worker thread, and keep the picture. */
std::vector<uint8_t> DrawFace(const FaceArt &face);

} // namespace rv::art

// Riverfold: a world from a picture of heights: a PNG, light is high. See Docs/windows.md.
#pragma once
#include "rv/map.h"
#include <string>

namespace rvui {

inline constexpr int PICTURE_WIDEST = 8192;    ///< Points on a side that a file may have.
inline constexpr int PICTURE_KEEPS = 1024;     ///< And what is kept of it: the land has a point every 32 m, and the picture goes into each saved game.
inline constexpr size_t PICTURE_BYTES = 64u << 20;

/**
 * Reads a PNG of any kind, except an interlaced one, without trusting a word of it: the size is checked first, and it never needs more memory than a few rows.
 * Colours become grey. The darkest point becomes 0 and the lightest 65535, so that HeightPicture::highest is the highest place. A picture of 256 greys loses its steps.
 * @param out Only changed when all is well: grey, width, height and sea_level. A large black part becomes sea.
 * @return What is wrong with it, for the player. Empty: nothing.
 */
std::string ReadHeights(const std::string &png, rv::HeightPicture &out);

/** Puts it in the land of the next game: with the shape of the picture, as far as maps can have it. */
void UseHeights(rv::MapChoices &map, rv::HeightPicture picture);

} // namespace rvui

// Riverfold: a world from a picture of heights: a PNG, light is high. See Docs/windows.md.
#pragma once
#include "rv/map.h"
#include "rv/world.h"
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

/**
 * A list of real towns for that picture, a line for each: name, percent from the left, percent from the top, people (500 when it is left out). `#` begins a remark.
 * For finer places a line "size, 4096, 2048" says how large the picture is, and the places are points of it. No towns are added by chance then: the player can choose that again.
 * @param map Only changed when all is well, and it has a picture.
 * @return What is wrong with it, for the player. Empty: nothing.
 */
std::string UseTowns(rv::MapChoices &map, std::string text);
/** Keeps those towns at their places in the picture, when the map got another size or the picture was turned. @param was The choices before. */
void KeepTowns(rv::MapChoices &map, const rv::MapChoices &was);

/**
 * The land as it lies now, with everything that players did to it, as a PNG of 16 bits that ReadHeights understands: the sea is black, and light is high.
 * How high the highest place is stands in it too, so that a new game with it has the same hills. It only reads the world. Put it in the folder of RvFilesFolder, where New game finds it.
 */
std::string LandPicture(const rv::World &world, const rv::Parallel &parallel, int widest = PICTURE_KEEPS);
/** A name that every computer can have for a file. Empty: "Land". */
std::string FileNameOf(const std::string &name);

} // namespace rvui

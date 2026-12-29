// Riverfold: what the player likes about orders, the mouse, texts and windows: its buttons in the settings, and as text in the file of the player. See Docs/likes.md.
#pragma once
#include "rvui/sheet.h"

namespace rvui {

/** The parts of the page "You" of the settings. */
std::vector<Part> LikesOf(const Ask &ask);
/** For new orders, also beside the tool that adds stops. @param kind For which vehicles, or Kind::All as a number. */
std::vector<Button> OrderLikes(const Ask &ask, uint8_t kind);
/** Taste::orders, steering, style and frames. One line for each thing that is not as usual. */
std::string TextOfLikes(const Taste &taste);
void ReadLikes(Taste &taste, const std::string &text); ///< What makes no sense stays as usual.

} // namespace rvui

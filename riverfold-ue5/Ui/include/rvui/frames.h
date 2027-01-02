// Riverfold: windows that open where the player left them. Without Unreal. See Docs/likes.md.
//
//     Frames frames;                                      // One for each player.
//     a window opens:            Box box = frames.Where(ask, {wide, high}, screen, open);   // Open: the boxes of all other windows.
//     the player let it go:      frames.Put(ask, box, screen, true when the size was changed);
//     the screen changed:        box = Inside(box, screen);
//
// All sizes in the units of the windows, so after the scale of the interface.
#pragma once
#include "rvui/sheet.h"

namespace rvui {

struct Size { double wide = 0, high = 0; };
struct Box { double x = 0, y = 0, wide = 0, high = 0; };
struct Screen {
	double wide = 1920, high = 1080;
	double top = 0, bottom = 0;            ///< Of the bars there: windows begin and end between them.
};
Box Inside(Box box, const Screen &screen); ///< Moves and shrinks it until the title and all the rest can be reached.
/** While a window is pulled along: it clings to the edges of the screen and of the other windows when it is this near. */
Box Cling(Box box, const Screen &screen, const std::vector<Box> &open, double near = 9);
/** A place for what gives way to the windows, as the newspaper does: the nearest one to `best` where nothing is open. Nothing: there is no room. */
std::optional<Box> Beside(const Box &best, const Screen &screen, const std::vector<Box> &open, double apart = 8);
/** The place for the words about a building that is not there yet: where they cover the least of its ground and nothing of `taken`, such as the windows and the arrow at its front, and then as near to the mouse as possible.
 *  @param grounds Corners on the screen. What lies behind the camera is left out. */
Box BesideGround(Size words, rv::Vec2 mouse, const Screen &screen, const std::vector<std::vector<rv::Vec2>> &grounds, const std::vector<Box> &taken, double apart = 12);
/** How far a window can be made wider or narrower, and lower. @param usual Its own width. */
Size Fitting(Size wanted, double usual, const Screen &screen);

class Frames {
public:
	/** One place for the window that follows the player (follow.h), whatever it shows, and one for each of those that stand on their own.
	 *  @param usual How large this window is by itself. @param is That is how large it is now, with SizeOf() in it already: only its place is asked. */
	Box Where(const Ask &ask, Size usual, const Screen &screen, const std::vector<Box> &open, bool is = false) const;
	void Put(const Ask &ask, const Box &box, const Screen &screen, bool sized);
	void Resize(const Ask &ask, Size size); ///< Only for a window that has a place already.
	bool Knows(const Ask &ask) const;      ///< The player gave it a place, and wants that kept.
	std::optional<Size> SizeOf(const Ask &ask) const; ///< And made it another size: then nothing in it may be wider or higher.
	void Clear() { this->kept.clear(); }   ///< For Act::frames_back.
	bool Empty() const { return this->kept.empty(); }
	/** To keep with the settings. */
	std::string Text() const;
	void Read(const std::string &text);    ///< What makes no sense is left out.
private:
	/** Each side counts from the nearest edge, or from the middle: so it is right on another screen too. */
	struct Spot { int8_t across = 0, down = 0; double x = 0, y = 0, wide = 0, high = 0; }; ///< -1 left or top, 0 middle, 1 right or bottom. Wide 0: as usual.
	std::map<uint32_t, Spot> kept;
};

} // namespace rvui

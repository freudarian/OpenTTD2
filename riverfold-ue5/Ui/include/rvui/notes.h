// Riverfold: what the game tells by itself while it goes on: how full a vehicle is, advice, the books at New Year, and who refuses something. Without Unreal. See Docs/windows.md.
//
// Nothing here changes the world, and nothing is saved with a game.
#pragma once
#include "rvui/sheet.h"
#include "rv/paper.h"
#include <map>

namespace rvui {

/** The number above a vehicle that is loading or unloading now. */
struct Full { Vec3 p; int32_t percent = 0; uint32_t vehicle = 0; uint8_t kind = 0; bool unloads = false; std::string text; }; ///< Kind: as in vehicles.h.
/** The own vehicles at a stop in this rectangle, for Tag::Loading. A few times in a second. */
std::vector<Full> Filling(const rv::World &world, uint8_t company, Vec2 low, Vec2 high);

/** Looks for vehicles that need attention, and gives them to the newspaper. After loading a game it begins quietly: what was wrong already comes back after a year. */
class Adviser {
public:
	void Look(const rv::World &world, uint8_t company, rv::NewsDesk &desk); ///< Once in a few seconds is enough.
private:
	std::map<std::pair<rv::AdviceKind, uint32_t>, int32_t> quiet; ///< Known when it began, and since which day.
	std::map<std::pair<rv::AdviceKind, uint32_t>, int32_t> open;  ///< Given to the newspaper.
	uint64_t tick = 0;
	uint8_t company = 0;
};
/** The small window for one piece of advice. Its rows are in Ask::picked: a vehicle that is all right again disappears from it, and the last one closes it. */
Ask AdviceAsk(const rv::Advice &advice, const Ask &me);
Sheet MakeAdvice(const rv::World &world, const Ask &ask);

/** The books that were closed at the last New Year. */
struct Closed { int32_t year = 0; bool good = true; }; ///< Year 0: this company has no whole year yet.
Closed BooksOf(const rv::World &world, uint8_t company);

/** Whose thing it is, when the rules say no because it belongs to somebody else. 0: nobody, or that is not the reason. For the face beside the message. @param at Where the player clicked. */
uint8_t RefusedBy(const rv::World &world, uint8_t company, const std::string &message, std::optional<Vec2> at);
std::optional<Face> FaceOf(const rv::World &world, uint8_t company); ///< Of its manager. Nothing: there is no such company.

/** The picture on a page of the newspaper. */
struct PressPicture {
	std::optional<Face> face;              ///< The manager that it is about.
	const char *icon = "News";             ///< Otherwise a large icon, or the land itself when the page has a place.
	std::string name;                      ///< Below the picture: who or what.
	bool land = false;                     ///< The place is worth a picture from the air.
};
PressPicture PressOf(const rv::World &world, const rv::Page &page);

const std::vector<Maker> &NoteWindows();

} // namespace rvui

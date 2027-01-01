// Riverfold: the newspaper, the line with small news, advice, and the list of the past. Everything here belongs to one
// player on one computer. It only reads the world, so it is not part of the fingerprint and may use the real clock.
#pragma once
#include "rv/economy.h"
#include <optional>

namespace rv {

/** Kinds of news that a player can choose about. */
enum class NewsGroup : uint8_t { Arrivals, Industries, Companies, Money, Vehicles, Accidents, Towns, Stations, Advice, COUNT };
const char *NameOf(NewsGroup group);
NewsGroup GroupOf(NewsKind kind);
std::string OneFor(NewsKind kind, int count); ///< One sentence for many of the same, or nothing for news that should always stand alone.
enum class Show : uint8_t { Off, Small, Page, COUNT }; ///< Off: only in the list of the past.

struct NewsChoice {
	Show mine = Show::Page, others = Show::Page;
};

enum class PageLook : uint8_t { Place, Vehicle, Company, Text }; ///< The picture on the page: a live view, a model, a face, or none.
enum class PaperEra : uint8_t { Engraved, BlackAndWhite, Colour };
PaperEra EraOf(int32_t year);

struct Page {
	uint32_t news = 0;
	PageLook look = PageLook::Text;
	PaperEra era = PaperEra::Colour;
	std::string paper, date, headline, text;
	Party about;
	int32_t x = 0, y = 0;    ///< Millimetres, when has_place.
	bool has_place = false;
	uint8_t company = 0;     ///< For the face and the colours.
	int32_t number = 0;      ///< Victims, or the model of the vehicle.
	double seconds = 0;      ///< How long it stays open.
};

struct Line {
	NewsGroup group = NewsGroup::Money;
	NewsKind kind = NewsKind::YearEnds;
	std::string text;
	int32_t day = 0;
	int32_t x = 0, y = 0;
	bool has_place = false, mine = false;
	int count = 1;           ///< How many became one.
};

/** Something that the player can improve. */
enum class AdviceKind : uint8_t { Lost, Loss, Old, Orders, NoOrders, ShortPlatform, ShortRunway, FarDepot, HoldsUp, COUNT };
struct Advice {
	AdviceKind kind = AdviceKind::Lost;
	Fleet fleet = Fleet::Trains;
	bool truck = false;      ///< Of the road fleet: a truck, not a bus.
	std::vector<uint32_t> vehicles;
	std::vector<std::string> names;
	std::string text, remedy;
};
void PutIntoWords(Advice &advice); ///< Fills in the text and the remedy, from the rest.

class NewsDesk {
public:
	uint8_t company = 1;                     ///< Of the player.
	std::array<NewsChoice, size_t(NewsGroup::COUNT)> choice;
	std::string paper;                       ///< Name of the newspaper.
	std::deque<Line> past;                   ///< The newest at the back. At most 1,000.

	explicit NewsDesk(uint8_t company, const std::string &town, uint32_t seed); ///< The largest town gives the paper its name.
	/** Reads what is new. The first time, everything goes only into the list, so that a loaded game begins quietly. */
	void Read(const Economy &economy);
	/** Call as often as you like. @param now Seconds on the clock of the player. */
	std::optional<Page> NextPage(double now);
	std::optional<Line> NextLine(double now);
	std::optional<Advice> NextAdvice(double now);
	void ClosePage(double now);              ///< The player clicked.
	/** A vehicle needs attention. The same again within a year is ignored. */
	void Advise(AdviceKind kind, uint32_t vehicle, const std::string &name, Fleet fleet, bool truck, int32_t day);
	void Solved(AdviceKind kind, uint32_t vehicle); ///< Nobody needs to read about it any more.
	std::vector<const Line *> Find(const std::string &words, NewsGroup group = NewsGroup::COUNT) const; ///< The newest first. COUNT: all groups.

private:
	uint32_t seed, last = 0;
	bool started = false;
	std::deque<Page> pages;
	std::deque<Line> lines;
	std::optional<News> light;               ///< The newest small story, for a day without pages.
	std::optional<double> page_last;         ///< When the last page came.
	std::vector<Advice> advice;
	std::map<std::pair<AdviceKind, uint32_t>, int32_t> told;
	double page_until = -1e9, line_until = -1e9, advice_until = -1e9;
	std::array<int, size_t(NewsKind::COUNT)> versions{}; ///< The next version of each text, so that the same never comes twice in a row.

	Page MakePage(const News &news);
	void AddLine(Line line);
};

} // namespace rv

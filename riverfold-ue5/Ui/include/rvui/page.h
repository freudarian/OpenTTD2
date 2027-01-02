// Riverfold: where everything stands in a window: panels, buttons, icons and texts, and what a click on each place does. Without Unreal and without pixels.
// The game and the pictures in the project use the same code, so a picture shows what a player will see. See Docs/page.md.
//
//     PageLook look;  look.wide = 720; look.tall = 900; look.hover = page.At(mouse.x, mouse.y);
//     Page page = Lay(sheet, look, type);          // Again when sheet.stamp, the size or what is under the mouse changed. Not in every frame.
//     Mesh mesh = atlas.Weave(page, ...);          // paint.h: the triangles.
//     a click at x, y:  int i = page.At(x, y);  if (i >= 0) page.hits[i] says what it does.
#pragma once
#include "rvui/sheet.h"
#include "rvui/tools.h"
#include "rvart/panel.h"
#include "rv/safe.h"

namespace rvui {

struct NextStep;

/** The colours of texts. paint.h makes real ones of them, for light and for dark windows. */
enum class Ink : uint8_t {
	Ink, Soft, Good, Bad, Gold, Line,
	OnPaint,      ///< On the colour of a company: light or dark, whichever is easier to read.
	OnAmber,      ///< On what is chosen.
	OnDanger, OnTip,
	Paint,        ///< The colour of a company itself: `paint`.
	Exact,        ///< `rgb`.
	COUNT
};

/** One thing to draw. All sizes are units: the screen is 1080 units high, times the size that the player likes. From the upper left corner of the window. */
constexpr int SIGNS = 2;                   ///< For Element::head.
struct Element {
	enum class Kind : uint8_t {
		Skin,      ///< `skin`, for those that need it in colour `paint`.
		Rule,      ///< A plain rectangle in `ink`.
		Face,      ///< `face`.
		Picture,   ///< `name`: a picture for a choice (rvart/choice.h). `alpha`.
		Ride,      ///< `ride`: a vehicle, RIDE_WIDE to RIDE_HIGH. `alpha`.
		Story,     ///< The picture of `key`: of a page of the story, or of a saved game.
		Graph,     ///< `part`: its lines, as large as w and h. Kit::Graph has made it already.
		View,      ///< `part`: the land through a camera of its own, or its image: of that `piece` of `pieces` beside each other.
		Icon,      ///< `name`, `badge`. Square, `alpha`.
		Glyph,     ///< `glyph` in `ink`. Square.
		Sign,      ///< The sign of line `part` of a graph, in `ink`. Square.
		Text,      ///< `text` from x, with y in the middle of the line, `h` high. Not wider than it says: it is cut already.
		COUNT
	} kind = Kind::Skin;
	uint8_t layer = 0;                     ///< A higher one lies on top. Within a layer the order of `Kind` counts.
	bool body = false;                     ///< It moves with Page::scroll, and nothing of it may be seen outside the body.
	double x = 0, y = 0, w = 0, h = 0;
	rv::art::Skin skin = rv::art::Skin::Window;
	int32_t paint = -1;                    ///< A number for rv::art::PaintOf. -1: the usual one.
	Ink ink = Ink::Ink;
	int32_t rgb = 0;
	int32_t edge = -1;                     ///< Of a text on a picture: an edge in this colour, so that it can be read on everything. -1: none.
	uint8_t head = 0;                      ///< 1: the bold font. SIGNS: the letters of the logo.
	float alpha = 1;
	rv::art::Glyph glyph = rv::art::Glyph::Left;
	std::string text;
	const char *name = "", *badge = "";
	int32_t part = -1;
	int32_t piece = 0, pieces = 1;
	uint64_t key = 0;
	std::optional<Face> face;
	std::optional<Ride> ride;
};

/** A place that listens to the mouse. */
struct Hit {
	enum class What : uint8_t {
		Window,    ///< Nothing happens, but the click is not for the land either.
		Title,     ///< Pull here to move the window.
		Close,
		Back,      ///< To what the window showed before, otherwise to Sheet::back.
		Help,      ///< The question mark: open Sheet::help.
		Button,    ///< `button`. With `option` 0 or more: button->Do({number: button->input.options[option].value}). Otherwise, when it needs something: ask that first.
		Slide,     ///< `button`: a bar with a value. SlideTo() gives the number.
		Act,       ///< `act`: of a row, a cell or the title of a column.
		Give,      ///< The answer to the question that is open: `give`.
		Page,      ///< `button`: another window of the same strip, in the same place. See Sheet::pages.
		Pin,       ///< This window stays, or no longer.
		Pan,       ///< The scroll bar of the whole window: PanTo().
		COUNT
	} what = What::Window;
	double x = 0, y = 0, w = 0, h = 0;
	bool body = false;
	bool enabled = true;
	uint8_t layer = 0;
	const Button *button = nullptr;        ///< These two point into the sheet: keep it as long as the page.
	const Act *act = nullptr;
	int32_t option = -1;
	int32_t give = 0;                      ///< 0 or more: that option. Otherwise one of these.
	static constexpr int32_t CANCEL = -1, READY = -2, LESS = -3, MORE = -4;
	/* For dragging: see drag.h. */
	uint64_t row = ~uint64_t(0), cell = 0;
	int32_t id = 0;
	bool spot = false;                     ///< Something can be pulled from here, or put here.
	std::string tip;                       ///< To show when the mouse rests here. With the reason why not.
};

struct PageLook {
	double wide = 0;                       ///< Units. 0: WideOf(window).
	double tall = 900;                     ///< It may not become higher than this.
	int32_t hover = -1;                    ///< The number of the hit below the mouse in the page before. -1: none.
	bool down = false;                     ///< The left button of the mouse.
	double scroll = 0;                     ///< Units, of the body. Page::scroll is what it became.
	bool rolled = false;                   ///< Only its title: the player rolled it up, with two clicks there.
	bool back = false;                     ///< It showed something else before (Trail in follow.h), so it has an arrow, also without Sheet::back.
	bool pinned = false;                   ///< Closing all windows leaves it, and no other window takes its place.
	bool pins = false;                     ///< It can be pinned: no tool, bar or question.
	bool pulls = false;                    ///< Something is dragged: the places between things become wider.
	/* The question of a button of this window (Button::input). */
	const Button *asked = nullptr;
	std::string typed;                     ///< For a text.
	int64_t number = 0;                    ///< For a number.
	bool caret = true;                     ///< It blinks.
	uint8_t own = 1;                       ///< The company of the player: its colour is that of windows about nobody.
	bool clear = false;                    ///< Taste::clear: the spots of legends get their colours and patterns from ClearAt().
	rv::SafeFunction<int32_t(uint8_t company)> paint;                       ///< The number of its colour. None: the number of the company.
	rv::SafeFunction<std::string(const std::string &)> say;                 ///< Every text goes through this: a translation. None: as it is.
};

/** What the layout must know about letters and graphs: see Atlas in paint.h. */
class Kit {
public:
	virtual ~Kit() = default;
	virtual double Wide(const std::string &text, double size, int head) = 0;   ///< Units. Head: as in Element.
	/** The graph, made for that size in units, and kept until it changes. Null: later. */
	virtual const rv::art::GraphPicture *Graph(const rv::art::GraphArt &art, double wide, double high) = 0;
	virtual double Scale() const = 0;                                           ///< Pixels for one unit.
};

struct Page {
	std::vector<Element> items;               ///< In the order to draw them.
	std::vector<Hit> hits;                 ///< The last one that fits is the one that counts.
	double wide = 0, high = 0;
	double top = 0, bottom = 0;            ///< The body is seen between these.
	double scroll = 0, most = 0;           ///< How far the body is moved, and how far it can. Most 0: all of it fits.
	int32_t rows = 0;                      ///< So many rows of the long list fit: for Ask::count. 0: there is no list.
	double table_top = 0, table_bottom = 0;///< Where that list is, for the wheel.
	int At(double x, double y) const;      ///< Of `hits`, or -1.
	int64_t SlideTo(const Hit &hit, double x) const;
	double PanTo(const Hit &hit, double y) const;
};

double WideOf(Window window);              ///< A good width.
double WideOf(Window window, const Sheet &sheet); ///< With room for its pages. A build bar: as wide as the screen, and its page is as wide as it needs.
Page Lay(const Sheet &sheet, const PageLook &look, Kit &kit);
/** The words beside the mouse: what a button does (text only), or what a tool would do (the panel of a preview). Its place is x, y; keep it on the screen. */
Page TipPage(const std::string &text, const PageLook &look, Kit &kit);
Page NotePage(const Preview &preview, const PageLook &look, Kit &kit);
/** A question that is answered on the map: a line for the top of the screen, with the choices that there are beside it. `corners`: for an area. */
Page AskPage(const Button &asked, int corners, const PageLook &look, Kit &kit);
/** What a player wants while a tool is in the hand, for the bottom of the screen: the buttons of its window with Button::handy, large, with their key below. Empty: there are none. The hits point into the sheet. */
Page HandyPage(const Sheet &tool, const PageLook &look, Kit &kit);
/** The help for a new player (first.h): a strip of paper with one sentence, and a cross (Hit::What::Close). */
Page StripPage(const NextStep &step, const PageLook &look, Kit &kit);
/** An achievement that was just earned: a card for the top of the screen. */
Page MedalPage(const struct MedalNote &note, const PageLook &look, Kit &kit);
/** What a graph looks like. */
rv::art::GraphArt GraphOf(const Part &part, const PageLook &look);

/** To put small things of the game itself together in the same style: labels, messages, the bar with the money. */
class Pen {
public:
	Pen(Page &page, const PageLook &look, Kit &kit) : page(page), look(look), kit(kit) {}
	Page &page;
	const PageLook &look;
	Kit &kit;
	uint8_t layer = 0;
	bool body = false;
	bool quiet = false;                    ///< Only measure.
	Element &Add(Element::Kind kind, double x, double y, double w, double h);
	void Skin(rv::art::Skin skin, double x, double y, double w, double h, int32_t paint = -1);
	void Rule(double x, double y, double w, double h, Ink ink, int32_t paint = -1);
	double Text(const std::string &text, double x, double middle, double size = 16, Ink ink = Ink::Ink, int head = 0, char side = 'l', int32_t paint = -1); ///< Returns the width. Side: l, m or r of x.
	void Icon(const char *name, double x, double y, double size = 26, const char *badge = "", double alpha = 1, int32_t paint = -1);
	void Glyph(rv::art::Glyph glyph, double x, double y, double size = 16, Ink ink = Ink::Ink);
	double Wide(const std::string &text, double size = 16, int head = 0) { return text.empty() ? 0 : this->kit.Wide(text, size, head); }
	std::string Cut(const std::string &text, double wide, double size = 16, int head = 0);
	std::vector<std::string> Wrap(const std::string &text, double wide, double size = 16, int head = 0);
	std::string Say(const std::string &text) const { return this->look.say && !text.empty() ? this->look.say(text) : text; }
	int32_t PaintOf(uint8_t company) const { return this->look.paint ? this->look.paint(company) : company ? company - 1 : 0; }
	Hit &Listen(Hit::What what, double x, double y, double w, double h);
	bool Hovers() const { return int32_t(this->page.hits.size()) - 1 == this->look.hover; } ///< The mouse is over what Listen was just called for.
	/** A clay button. Returns its width. Listen is called for it. */
	double Press(const std::string &text, double x, double y, const char *icon, rv::art::Skin skin, bool enabled, double high = 34, double wide = 0);
};

} // namespace rvui

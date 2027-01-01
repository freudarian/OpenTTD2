// Riverfold: the map window: its pictures, what lies on it, and what a click means. The buttons and the legend beside it are an ordinary
// Sheet: Window::Map. See Docs/map-window.md.
// All on the thread of the game. Pixels are counted from the upper left corner of the map inside the window, y goes down.
#pragma once
#include "rv/survey.h"
#include "rvui/sheet.h"
#include "rv/safe.h"

namespace rvui {

using rv::Dot, rv::MapView;

/* Ask::tab is the MapView. Ask::filter: which vehicles are hidden (one bit for each Dot::Kind), 1 for only one's own, 1 for no names; then what is
   switched off in the legend. Ask::about: a town to show, with the area of its council. */
const std::vector<Maker> &MapWindows();

/** A picture and the land that it shows. While the map moves, the old one stays a moment: draw it where its corners are now. */
struct MapPicture {
	Vec2 low, high;
	int width = 0, height = 0;
	std::vector<uint32_t> pixels;          ///< 0xAARRGGBB, from the corner with small x and large y, the north-east: turn the picture over for the screen. Clear where nothing is.
	uint32_t number = 0;                   ///< Another one: make the texture again.
};

/** Something small on the map: a vehicle. */
struct MapMark {
	double x = 0, y = 0;
	Dot::Kind kind = Dot::Kind::Train;
	Dot::Mood mood = Dot::Mood::Drives;
	uint8_t company = 0;
	uint32_t id = 0;
	uint32_t colour = 0;                   ///< Of its company, 0xRRGGBB. Trouble has a red ring.
};

struct MapName {
	enum class Kind : uint8_t { Town, City, Station, Industry } kind = Kind::Town;
	double x = 0, y = 0;                   ///< The middle of the text.
	std::string text;
	uint32_t id = 0;
};

/** What is under the mouse. */
struct MapHit {
	enum class What : uint8_t { Nothing, Land, Vehicle, Station, Industry, Town } what = What::Nothing; ///< Nothing: outside the region.
	uint32_t id = 0;
	Dot::Kind kind = Dot::Kind::Train;     ///< Of a vehicle.
	Vec2 place;                            ///< Where the camera goes.
	std::string name, more;                ///< For the tip. More: a second line, or nothing.
	std::string means;                     ///< What the colour there says, in the words of the legend, so that nobody has to know a colour. Empty: nothing.
};

/** The window that a click on it opens: of a vehicle, station, industry or town. Window::None: nothing. */
Ask AboutHit(const Ask &ask, const MapHit &hit);

struct MapLine { double ax = 0, ay = 0, bx = 0, by = 0; };

class MapWindow {
public:
	/** The colour of a company, 0xRRGGBB, such as rv::art::PaintOf(company.colours[0]). */
	using Paint = rv::SafeFunction<uint32_t(const rv::Company &)>;
	explicit MapWindow(Paint paint) : paint(std::move(paint)) {}

	/* The size and the place */
	void Resize(int width, int height);    ///< Pixels of the map itself, without legend and buttons.
	void Whole(const rv::World &world);        ///< The whole region.
	void GoTo(Vec2 place);                 ///< The middle of the map.
	void Drag(double dx, double dy);       ///< Pixels that the mouse has moved.
	void Zoom(double steps, double x, double y); ///< Of the wheel, more is closer. What is under the mouse stays there.
	Vec2 PlaceOf(double x, double y) const;
	void PixelOf(Vec2 place, double &x, double &y) const;
	double Metres() const { return this->metres; } ///< One pixel.

	/* What it shows */
	void Take(const Ask &ask);             ///< The view and the switches, as the buttons of Window::Map have set them.
	MapView View() const { return this->view; }
	/** Water for a ship of this size, instead of the view, while somebody chooses a ship, a dock or a canal. Null ends it. @param from Only water that can be reached from here. */
	void ShowWater(const rv::ShipSize *size, const Vec2 *from = nullptr);

	/** Each frame while the window is open. It works at most a few milliseconds, so a picture may need some frames. @param seconds Real ones. */
	void Update(const rv::World &world, double seconds, const rv::Parallel &parallel);
	const MapPicture &Land() const { return this->land; } ///< Below. Paler when the view is about something else than the network.
	const MapPicture &Over() const { return this->over; }

	/* Drawn over the pictures, each frame */
	std::vector<MapMark> Marks(const rv::World &world) const;
	std::vector<MapName> Names(const rv::World &world, double letter = 7) const; ///< That do not cover each other. @param letter Pixels, the usual width of one.
	std::vector<MapLine> View(const Vec2 (&corners)[4]) const; ///< What the camera sees: where its four corners meet the land.
	std::string Ruler(double most, double &pixels, const Taste *taste = nullptr) const; ///< A round length for the scale: "2 km" or "1 mi", and how long that is.

	MapHit At(const rv::World &world, double x, double y) const;

private:
	Paint paint;
	int width = 400, height = 400;
	Vec2 middle, half{4000, 4000};
	double metres = 0;                     ///< 0: not known yet.
	MapView view = MapView::Network;
	int32_t hidden = 0;                    ///< One bit for each kind of vehicle.
	rv::MapHide hide;                      ///< Switched off in the legend.
	uint32_t town = 0;                     ///< To go there once.
	bool go = false;
	bool only_mine = false, names = true, water = false, bounded = false, clear = false;
	rv::ShipSize ship;
	Vec2 from;
	uint8_t company = 0;
	MapPicture land, over, land_next, over_next;
	std::vector<uint32_t> bright;          ///< The land in its own colours.
	int land_row = 0, over_row = 0;        ///< So far they are.
	bool land_old = true, over_old = true, pale = false;
	double rest = 0, age = 0, since = 0;   ///< Seconds: since the last move, of the view, and since the last picture.
	uint32_t number = 0;

	bool Quiet(rv::Works kind) const;      ///< Switched off, in the view about industries.
	double Closest() const;
	double Furthest() const;
	void Keep();                           ///< Inside the region, and not too close.
	void Moved() { this->Keep(); this->rest = 0; this->land_old = this->over_old = true; }
	void Begin(MapPicture &p, int &row) const;
	void Finish(MapPicture &from, MapPicture &to);
	void Colour();
	uint32_t ColourOf(const rv::World &world, uint8_t company) const;
	std::string MeaningAt(const rv::World &world, Vec2 place) const;
};

} // namespace rvui

// Riverfold: cameras that move by themselves, seeing through things, and pictures. Plain data, without Unreal. See Docs/cameras.md.
// Nothing here is saved or sent, and nothing changes the world: ask it in each picture, also while the game is paused, with real seconds.
#pragma once
#include "rv/weather.h"
#include "rvui/sheet.h"

namespace rvui {

using rv::Vec3;

/** Where a camera stands. Up is always up. */
struct Shot {
	Vec3 eye{0, 0, 100}, at;
	double lens = 60;                      ///< Degrees that the picture is wide.
	double dark = 0;                       ///< From 0 to 1: how black the whole picture is, between two scenes that are far apart.
};

/** A vehicle as it is drawn now. */
struct Moving {
	Vec3 p;                                ///< Its front, or the middle of a ship or aircraft.
	Vec3 middle;                           ///< Of the whole train.
	Vec3 dir{1, 0, 0};                     ///< Length 1.
	double speed = 0;                      ///< Metres in a second.
	double body = 10;                      ///< Its length, of a train not more than 100.
	bool inside = false;                   ///< In a depot or a hangar.
	bool aims = true;                      ///< Its direction is known. Not while all of it is behind the door of a depot.
};
/** @param part Of a step, from 0 to 1, that the picture is ahead. None: it no longer exists. */
std::optional<Moving> MovingOf(const rv::World &world, uint8_t kind, uint32_t id, double part = 0);
/** Lowest height for a camera at this place: above the land, the water, and the roofs beside it. */
double ClearAt(const rv::World &world, Vec2 p);

/** One camera that keeps to its subject. For the views in windows, and for following with the large one. */
class Chaser {
public:
	/** @param seconds Since the last picture. The first time it stands there at once. */
	Shot Step(double seconds, const rv::World &world, const Subject &subject, Way way, double part = 0);
	void Jump() { this->set = false; }     ///< Go to the next subject at once, without a flight.
	bool Lost() const { return this->lost; } ///< The vehicle no longer exists. The camera stays where it was.
	/** To begin, for Round: a direction in radians, how fast it goes round, and how far above the horizon. */
	void Begin(double turn, double round, double slope) { this->turn = turn; this->round = round; this->slope = slope; }
	void Leave() { this->leaves = true; }  ///< Another scene comes: when a train turns round now, stay where it was.
private:
	bool set = false, lost = false, leaves = false, over = false;
	double blink = 0;                      ///< Seconds since the vehicle turned round while somebody rides along. 0: it did not.
	Vec3 p, v;
	double heading = 0, turn = 0.8, round = 0.03, slope = 0.45, lift = 0, rising = 0, swing = 0, far = 0;
	uint8_t kind = 0;
	uint32_t id = 0;
	Shot last;
};

/** The eyes of who sits in the place of the driver. The vehicle carries them, leaning and climbing with it, and the mouse turns the head. The large camera only. See Docs/driver-view.md. */
class Driver {
public:
	/** Where the driver sits, as the vehicle is drawn in this picture. */
	struct Seat {
		Vec3 eye, x{1, 0, 0}, y{0, 1, 0}, z{0, 0, 1}; ///< x ahead, y where a larger direction turns to, z up. Each of length 1.
		double down = .08;                 ///< Radians that the driver looks down.
		double side = 2.0944;              ///< Radians from ahead up to where the picture may show this vehicle. Behind that it has no walls on its inside.
	};
	void Turn(double turn, double rise);   ///< Turns the head, in radians. Softly slower at the end: no corner of the picture passes `side`.
	void Zoom(double times);               ///< Above 1: nearer.
	void LookAhead() { this->turn = this->rise = 0; }
	/** @param seat None: the vehicle is in a depot, or behind its door. Then it gets dark, and `Inside` ends. @param shape Of the picture: width by height. */
	void Step(double seconds, const std::optional<Seat> &seat, double shape = 16.0 / 9);
	bool Inside() const { return this->inside; } ///< Otherwise look from outside.
	bool Aside() const { return std::abs(this->turn) > .3 || std::abs(this->rise) > .3; }
	double Dark() const { return this->dark; }
	/** What the eyes see from there. `down` is 0 in it. Without a seat: as it was. */
	Seat From(const std::optional<Seat> &seat) const;
	double Lens(double shape) const;       ///< Degrees that the picture is wide.
private:
	double Most(double rise, double high) const; ///< How far the head may turn while it looks so far up, with a picture so many degrees high.
	bool inside = false;
	double turn = 0, rise = 0, now_turn = 0, now_rise = 0, high = 50, now_high = 50, dark = 0, shape = 16.0 / 9;
	Seat last;
};

/** For the line below the view of the driver, and the dials. Name empty: it is gone. */
struct Dash {
	std::string name, status, load;        ///< Load: "34 of 40", or empty.
	double most = 1, full = 0;             ///< Its highest speed in metres in a second, and how full it is from 0 to 1.
};
Dash DashOf(const rv::World &world, uint8_t kind, uint32_t id);

/** The camera that travels by itself: behind the main menu, and in a game when nobody touches anything. One scene after another, first of all the vehicles of the player.
 *  Near scenes are joined by a flight, others by a moment of darkness. */
class Tour {
public:
	/** @param seed From the clock of the computer. @param company Whose vehicles come first. 0: all are equal. @param calm For behind the menu: longer scenes, and it flies slowly and only to what is near. */
	explicit Tour(uint32_t seed, uint8_t company = 0, bool calm = false) : seed(seed), company(company), calm(calm) {}
	struct Now {
		Shot shot;
		std::string name;                  ///< Of what is to be seen: "Bramweir", "Kestrel 12". For a line at the lower edge.
		bool begins = false;               ///< A new scene. Load what is near `next` some seconds before.
		Vec3 next;                         ///< Where the next scene is.
	};
	Now Step(double seconds, const rv::World &world, double part = 0);
	/** Begin where the camera of the player is now, instead of in darkness. */
	void From(const Shot &shot) { this->now = this->from = shot; this->started = true; }
	void Skip() { this->left = std::min(this->left, 0.0); }
private:
	struct Scene { Subject subject; Way way = Way::Round; double seconds = 20, turn = 0, round = 0.02, slope = 0.4; std::string name; Vec3 p; };
	Scene Choose(const rv::World &world, uint32_t number) const;
	uint32_t seed, number = 0;
	uint8_t company;
	bool calm;
	bool started = false, chosen = false, fly = false;
	Scene scene, next;
	Chaser chaser, old;
	Scene before;
	double floor = 0, rising = 0, bend = 0;
	double left = 0, blend = 1, length = 1, still = 0;
	Shot now, from;
};

/* ---------------------------------------------------------------- Seeing through */

/** What fades now, for the materials. One set of numbers for the whole picture: no piece has to know anything. */
struct Glass {
	std::array<double, size_t(Thing::COUNT)> shown{1, 1, 1, 1, 1, 1}; ///< From 0 to 1. 0: don't draw it at all.
	Vec3 mouse;                            ///< Around this place trees, houses and industries fade more.
	double radius = 0, inside = 1;         ///< Metres. Inside: what is left in the middle, 1 at the edge. Radius 0: nowhere.
	bool Catches(Thing thing, Vec2 p) const; ///< A click at this place can still mean such a thing. Otherwise it goes through it.
};
class Fader {
public:
	/** @param held Things whose key is held, Bit(thing): they are glass as long as that lasts. @param building A tool is in the hand. @param far Metres from the camera to the mouse. */
	Glass Step(double seconds, const Taste &taste, uint32_t held, bool building, Vec3 mouse, double far);
private:
	bool set = false;
	Glass now;
};
constexpr uint32_t BitOf(Thing thing) { return 1u << int(thing); }

/* ---------------------------------------------------------------- Pictures */

/** What the photo window changes, only for this screen and only while it is open. It is in Ask::filter. */
struct Photo {
	double hour = -1;                      ///< For SkyChoices::hold. -1: as in the world.
	enum class Sky : uint8_t { World, Fine, Clouds, Mist, Rain, Storm, Snow, COUNT } sky = Sky::World;
	int32_t lens = 0;                      ///< Millimetres of a camera with film of 36 mm. 0: as usual.
	double focus = 0;                      ///< Metres. 0: everything is sharp.
	int32_t blur = 4;                      ///< From 1 to 10, of what is not in focus.
	enum class Frame : uint8_t { Screen, Wide, Classic, Square, Tall, COUNT } frame = Frame::Screen;
	int32_t times = 2;
	double Degrees() const;                ///< For Shot::lens.
	double Shape() const;                  ///< Width by height. 0: as the screen.
};
Photo PhotoOf(const Ask &ask);
rv::Weather WeatherFor(const Photo &photo, const rv::Weather &now); ///< In the place of WeatherAt().

/** The whole land from above, in pieces that a screen can draw. No perspective, north up. */
struct Tile { Vec2 low, high; int32_t x = 0, y = 0, wide = 0, tall = 0; }; ///< Metres of the land, and the points in the picture. The first row is in the north.
std::vector<Tile> TilesOf(Vec2 half, double metres, int32_t largest = 2048); ///< Half: MapPlan::Half().
std::string PictureName(const std::string &what, int32_t day, int32_t number); ///< "Riverfold Bramweir 1962-03-04 2.png": nothing that a file name cannot have.

/* ---------------------------------------------------------------- Windows */

/** An extra view. Ask::kind and Ask::about: a vehicle, or without them the place in Ask::filter 0 and 1, in decimetres. Ask::tab: Way. Filter 2: metres away. */
Sheet MakeView(const rv::World &world, const Ask &ask);
Ask ViewAt(const Ask &from, Vec2 p, double far = 200);
Ask ViewOf(const Ask &from, uint8_t kind, uint32_t id);
Sheet MakePhoto(const rv::World &world, const Ask &ask);
Sheet MakeSeeThrough(const rv::World &world, const Ask &ask); ///< Needs Ask::taste.
const std::vector<Maker> &CameraWindows();

} // namespace rvui

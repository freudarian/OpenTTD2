// Riverfold: which sound happens where, music that fits the time, and views for the travelling camera.
// It only looks at the world. Nothing here is saved, and every computer can listen in its own way. See Docs/atmosphere.md.
#pragma once
#include "rv/weather.h"
#include "rv/world.h"
#include <set>

namespace rv {

/** New ones only at the end: packs of sounds use these numbers. */
enum class Sound : uint8_t {
	/* They go on as long as something happens. */
	Steam, Diesel, Electric, Monorail, Motor, Tram, SteamShip, MotorShip, Hovercraft, Propeller, Jet, Helicopter, Wheels, Squeal,
	Mine, Quarry, Saw, Mill, Furnace, Power, Pumps, Workshop, Animals, Toys, Harbour, Market, Travellers, Traffic, CrossingBell,
	Birds, Crickets, Jungle, HighWind, River, Waves, Rain, Storm, Fire,
	/* They happen once. */
	ChurchBell, Applause, Till, Press, Crash, Thunder, Whistle, Horn, ShipHorn, Defect, Rumble, Fanfare, Warning,
	LayTrack, LayRoad, Hammer, Dig, Splash, Demolish, Plant, Fell, Buy, Sell, Click,
	Tyres, ///< Goes on: rubber on the road, beside the engine.
	Hooves, ///< Goes on: a trot, and as its second kind a walk.
	RoadHorn, ///< Once: of a bus or truck.
	COUNT
};
constexpr int SOUNDS = int(Sound::COUNT);
enum class SoundGroup : uint8_t { Vehicles, Places, Weather, Events, Building, COUNT }; ///< Each has its own volume. Music too.
struct SoundSpec {
	const char *name;        ///< Also the name of its file in a pack: "steam".
	SoundGroup group;
	bool goes_on;
	double reach;            ///< Metres. There it can't be heard any more.
	int kinds = 1;           ///< So many files: "motor", "motor2", "motor3". A pack may have fewer: then the first one.
};
const SoundSpec &SpecOf(Sound sound);

/** Which of the files of a sound, and its pitch: so that two models differ, and two of one model a little. It never changes for the same vehicle or place. */
struct Timbre { uint8_t kind = 0; double pitch = 1; double start = 0; }; ///< Kind: 0 is the first file, 1 has a 2 behind its name. Start: where in its loop it begins, from 0 to 1.
std::string FileOf(Sound sound, const Timbre &timbre); ///< "motor2"

/** Who listens: the camera. */
struct Listener {
	Vec3 ear;
	uint8_t company = 0;     ///< For the till, and for own messages. 0: only looks.
	size_t most = 24;        ///< So many sounds that go on at once.
	SkyChoices sky;
	double part = 0;         ///< Of a step, from 0 to 1, that the picture is ahead.
};

struct Voice {
	Sound sound = Sound::Wheels;
	uint64_t key = 0;        ///< The same as long as it is the same source, so that a sound goes on.
	Vec3 p;
	double loud = 0;         ///< From 0 to 1, with the distance. Without the volume of its group.
	double speed = 0;        ///< From 0 to 1, for its pitch.
	double effort = 0;       ///< From 0 to 1: how hard an engine works, or how busy a place is.
	Bed on = Bed::Ground;    ///< On a bridge it rings, in a tunnel it is dull.
	Timbre timbre;
};
/** How fast to play its file now, where 1 is as it was recorded: with its own pitch, and for vehicles with gears, speed and effort. Recordings sound wrong far from 1, so it stays from 0.75 to 1.6. */
double RateOf(const Voice &voice);
/** What goes on around the listener, the loudest first. Ask some times in a second, on the thread of the game. */
std::vector<Voice> VoicesNear(const World &world, const Listener &listener);

/** The soft background of a region, for a camera high above. Each from 0 to 1. */
struct Backdrop { double high = 0, town = 0, work = 0, traffic = 0, farm = 0, forest = 0, jungle = 0, water = 0, wind = 0, rain = 0; };
Backdrop BackdropAt(const World &world, const Listener &listener);

struct Noted {
	Sound sound = Sound::Click;
	Vec3 p;
	bool everywhere = false; ///< Not at a place: always as loud.
	double loud = 1;
	double delay = 0;        ///< Seconds. The thunder comes after the lightning.
	int64_t money = 0;       ///< Till: cents.
	Timbre timbre;
};
/** Notices what has happened since it was asked for the last time. Each screen has one. After loading another game: a new one. */
class Ears {
public:
	std::vector<Noted> Listen(const World &world, const Listener &listener);
private:
	bool awake = false;
	uint64_t tick = 0;
	uint32_t news = 0;
	std::set<uint32_t> broken;
	std::map<uint32_t, int64_t> paid;    ///< For each vehicle: what its last visit earned, as far as the till has rung.
};
/** The sound of a command of this player that was carried out. COUNT: none. */
Sound SoundOf(const Command &command);

/* ---------------------------------------------------------------- Smoke */

/** How hard an engine works now, from 0 to 1. */
double EffortOf(const Railway &railway, const RealTrain &train);
struct Smoke { double steam = 0, dark = 0, sparks = 0; bool broken = false; }; ///< From 0 to 1. Broken: black smoke, and it stands still.
Smoke SmokeOf(const Railway &railway, const RealTrain &train);
Sound VoiceOf(const TrainModel &model); ///< Steam, Diesel, Electric or Monorail.
Sound VoiceOf(const RoadModel &model);
Sound VoiceOf(const ShipModel &model);
Sound VoiceOf(const PlaneModel &model);
/** From the data of a model, so also for those of an add-on. Id: of the vehicle. The kinds are listed in Docs/atmosphere.md, "Which vehicle has which sound". */
Timbre TimbreOf(const TrainModel &model, uint32_t id);
Timbre TimbreOf(const RoadModel &model, uint32_t id);
Timbre TimbreOf(const ShipModel &model, uint32_t id);
Timbre TimbreOf(const PlaneModel &model, uint32_t id);
/** Its whistle or horn. Whistle: middle, small, large. Horn: diesel, electric, monorail. Ship's horn: large, small. On the road: a bulb to squeeze, an old truck, an old bus, a van, a city bus, a large truck. Trams have none. */
Timbre CallOf(const TrainModel &model, uint32_t id);
Timbre CallOf(const ShipModel &model, uint32_t id);
Timbre CallOf(const RoadModel &model, uint32_t id);
bool Awake(const Industry &industry, int32_t day); ///< It works, and vehicles come: smoke, moving parts, light. Day: Clock::day.

/* ---------------------------------------------------------------- Music */

/** What the player has in the folder with music. */
struct Piece { std::string name; int32_t from = 0, until = 9999; bool night = false; }; ///< Years that it fits. Night: only in the dark.
/** The number of the piece to play after so many others: every one that fits has its turn before one comes again, and never the same twice in a row. -1: none.
 *  @param own The list of the player. Empty: everything that fits the time. */
int NextPiece(const std::vector<Piece> &pieces, const std::vector<int> &own, int32_t year, bool dark, uint32_t seed, uint32_t played, int last);

/** A song that comes with the game. Those who made it must be named: show title, maker, license and link in the credits, and Name() and Artist() where it plays. */
struct Song {
	const char *file;        ///< Sound/music/FILE.ogg
	const char *title, *maker, *license, *link;
	double seconds;
	std::string Name() const;   ///< The title without a number at its end.
	std::string Artist() const; ///< The maker without the address of a site.
	Piece Fits() const { return {this->file, 0, 9999, false}; }
};
const std::vector<Song> &Songs();

/** What the player wants, from the settings. Volume: from 0 to 1, of the music alone. */
struct MusicWish {
	bool on = true;
	double volume = 0.5;
	bool mute = false;       ///< Silent, but the song goes on and the volume is kept.
	double hush = 0;         ///< From 0 to 1: something is important to hear, such as the fanfare of a first arrival. The music goes softer.
	std::vector<int> own;    ///< Only these, when it is not empty.
	int32_t year = 1950;
	bool dark = false;
};
/** Plays one song after another, in a mixed order: never one of those that were heard not long ago. Each screen has one; nothing of it is saved or sent.
 *  Ask in each picture, also while the game is paused, with the real seconds since the picture before: never a total, which would hurry through the songs. */
class Jukebox {
public:
	struct Now {
		int song = -1;       ///< Number in the list of pieces. -1: silence.
		bool begins = false; ///< Start its file from the beginning, and show title and maker.
		double loud = 0;     ///< Volume to play it with, with fades.
		bool paused = false; ///< Hold its sound where it is. When this is over, go on from there.
		double at = 0;       ///< Seconds since its beginning.
	};
	explicit Jukebox(uint32_t seed) : seed(seed) {} ///< From the clock of the computer, so that not every evening begins the same.
	/** @param lengths Seconds of each piece. */
	Now Step(double seconds, const std::vector<Piece> &pieces, const std::vector<double> &lengths, const MusicWish &wish);
	void Skip() { this->skip = true; this->hold = false; this->back = 0; } ///< The next one, after a short fade.
	void Back();             ///< To the beginning of this one, or in its first seconds to the one before. Again: one further back.
	void Pause(bool on) { this->hold = on; }
	bool Paused() const { return this->hold; }
private:
	int Choose(const std::vector<Piece> &pieces, const MusicWish &wish);
	uint32_t seed, played = 0;
	std::vector<int> heard;  ///< The last one at the back.
	std::vector<int> ahead;  ///< After Back(): what was heard after this one. The next one at the back.
	int back = 0;            ///< So many further back.
	int song = -1;
	double at = 0, rest = 3, level = 0, soft = 0; ///< Level: of the fades for skip, off and on. Soft: follows hush.
	double held = 1, open = 1; ///< Fades of pause and mute.
	bool skip = false, hold = false;
};

/* ---------------------------------------------------------------- The camera that travels by itself */

struct View {
	enum class What : uint8_t { Valley, Town, Train, Ship, Harbour, Industry, Airport, COUNT } what = What::Valley;
	uint32_t id = 0;         ///< Of the town, train, ship, station or industry. Follow a train or ship.
	Vec3 p;                  ///< To look at, when it begins.
	double turn = 0, distance = 400, slope = 0.5; ///< Where the camera is: direction in radians, metres, and radians above the horizon.
	double round = 0;        ///< Radians in a second that it goes round.
	double seconds = 20;
};
/** @param number 0, 1, 2 and so on. What there is to see changes: ask when the last view is over. */
View NextView(const World &world, uint32_t seed, uint32_t number);

} // namespace rv

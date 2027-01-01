// Riverfold: models and sounds that add-ons bring, read from files that strangers made. Plain C++ without an engine. See Docs/own-looks.md.
// Every number in a file is checked before it is used: its size, its form, and the memory that it will need. Nothing in a file is ever run.
#pragma once
#include "rv/addon.h"
#include <atomic>
#include <filesystem>
#include <memory>
#include <span>

namespace rvui {

constexpr int MOST_TRIANGLES = 40000;          ///< In one model. Houses, trains and road vehicles may have fewer: WhyNotFits.
constexpr int MOST_PICTURE = 2048;             ///< Points on a side of a picture that lies on a model.
constexpr double MOST_SECONDS = 60;            ///< Of one sound.
constexpr uint64_t MOST_OF_MODELS = 256u << 20, MOST_OF_SOUNDS = 64u << 20; ///< Bytes of memory for all add-ons together.
constexpr int MOST_MODELS = 256;               ///< Each shape of a wheel counts as one too.
constexpr size_t MOST_WHEELS = 32, MOST_TURNING = 4; ///< On one model, and how many shapes of them. More stand still.

/** Points with one picture, or without. Metres: x forwards, y to the right, z up. (p1 - p0) x (p2 - p0) points outwards, as in rvart/shape.h. */
struct OwnPart {
	struct Point {
		float p[3], n[3];
		float rgb[3], rough;                   ///< Linear light.
		float kind, grain;                     ///< As in the models of the game: kind 1 takes the colour of the company, -1 is a lamp, -2 a window. Grain 1 is metal.
		float uv[2];                           ///< On the picture.
	};
	int picture = -1;                          ///< In OwnModel::pictures. -1: none.
	std::vector<Point> points;
	std::vector<uint32_t> corners;             ///< Three for each triangle.
};
struct OwnModel {
	struct Picture { std::vector<uint8_t> bytes; int wide = 0, high = 0; }; ///< A PNG or JPEG, not yet unpacked. Its size is known, so nobody has to believe it later.
	std::vector<OwnPart> parts;
	std::vector<Picture> pictures;
	struct Wheel { float at[3] = {}; float round = 0; int shape = 0; }; ///< Its middle, how far its rim is from there, and its shape in `turning`. It turns around y.
	std::vector<Wheel> wheels;
	std::vector<std::vector<OwnPart>> turning; ///< Each around its own middle. Often one for all wheels.
	float low[3] = {}, high[3] = {};           ///< With the wheels.
	int triangles = 0;                         ///< Also.
	uint64_t Weight() const;                   ///< Bytes that it needs on the graphics card.
};
/** Reads a .glb. Gives why not, or nothing. Wheels: what is called "wheel" can turn by itself. Else it stands still with all the rest. */
std::string ReadModel(std::span<const uint8_t> file, OwnModel &out, bool wheels = false);
/** The size that a PNG or JPEG says it has. False: it is neither. */
bool PictureSize(std::span<const uint8_t> file, int &wide, int &high);

struct OwnSound {
	int rate = 0, channels = 0;
	int64_t frames = 0;
	std::vector<int16_t> samples;              ///< Of a .wav.
	std::vector<uint8_t> ogg;                  ///< Of an .ogg: still packed. It must become no more than `frames` when it is unpacked.
	uint64_t Weight() const { return uint64_t(this->frames) * uint64_t(this->channels) * 2; }
};
/** Reads a .wav, or looks through all of an .ogg with Vorbis in it. Gives why not, or nothing. */
std::string ReadSound(std::span<const uint8_t> file, OwnSound &out);

/** Everything that the add-ons of a game bring, as far as their files are on this computer. */
struct OwnThings {
	struct Look { rv::Good kind; int32_t number; std::shared_ptr<const OwnModel> model; };
	struct Tone { std::string name; std::shared_ptr<const OwnSound> sound; }; ///< Name: that of the file which it replaces, "whistle" or "motor2".
	std::vector<Look> looks;
	std::vector<Tone> tones;
	std::vector<std::string> left;             ///< What is not used, one sentence for each.
};
/** Reads the disk: only on a worker. Goods: those of the running game, which are never deleted. Stop: nobody waits for it any more. */
OwnThings LoadOwn(const std::vector<std::filesystem::path> &roots, const rv::Catalog &goods, const std::atomic<bool> *stop = nullptr);
/** Why a model does not fit the numbers of its thing. Empty: it fits. */
std::string WhyNotFits(const rv::Catalog &goods, rv::Good kind, int32_t number, const OwnModel &model);

} // namespace rvui

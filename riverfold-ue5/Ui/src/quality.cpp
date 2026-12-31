// Riverfold: the four qualities of the picture, and which one a computer can show.
#include "rvui/quality.h"
#include <algorithm>

namespace rvui {

Display OfQuality(Display d, Display::Level level)
{
	static constexpr int32_t SHARP[] = {50, 58, 67, 67};
	level = std::min(level, Display::Level::Ultra);
	d.sharp = SHARP[size_t(level)];
	d.light = level > Display::Level::Low; // Epic names an RTX 2000 or RX 6000 as the least for this light, and Low is for older cards.
	d.shadows = d.glow = d.mirrors = d.edges = d.air = d.reach = level;
	return d;
}

std::optional<Display::Level> QualityOf(const Display &screen)
{
	for (const auto level : {Display::Level::Low, Display::Level::Medium, Display::Level::High, Display::Level::Ultra}) if (OfQuality(screen, level) == screen) return level;
	return {};
}

/* 5% for the unexpected, and 8% because a world grows: street level in a full world of 2020 takes a fifth more than this view in a new one, which is then 57 pictures a second instead of 60. */
double Chooser::Most(const Display &screen) { return 870.0 / (screen.most ? screen.most : 60); }

bool Chooser::Frame(Display &screen, double seconds, double card, bool whole)
{
	if (!screen.choose) { on = false; return false; }
	auto look = [&](Display::Level level) { at = level; since = waited = 0; seen.clear(); screen = OfQuality(screen, level); return true; };
	if (!on) { on = true; return look(Display::Level::Ultra); }
	if (!whole && waited < LONGEST) { waited += seconds; since = 0; seen.clear(); return false; }
	since += seconds;
	if (since < SETTLE) return false;
	/* Without the time of the card that of the whole frame, 15% less: where pictures wait for the screen, as nearly always on a Mac, a quick one takes 16.7 ms too. */
	seen.push_back(card > 0 ? card : seconds * 850);
	if (since < SETTLE + LOOK || seen.size() < FEW) return false;
	/* The middle one: a frame that waits for something else says nothing about the card. */
	std::nth_element(seen.begin(), seen.begin() + seen.size() / 2, seen.end());
	took = seen[seen.size() / 2];
	if (took > Most(screen) && at > Display::Level::Low) return look(Display::Level(int(at) - 1));
	screen.choose = false;
	return true;
}

double LoadedPart(double views, int left, int most)
{
	if (views >= 1) return 1;
	/* A first start makes thousands of programs, which takes far longer than all views. Later starts make a handful. */
	const double share = most / (most + 300.0);
	return views * (1 - share) + (most ? share * (most - left) / most : 0);
}

} // namespace rvui

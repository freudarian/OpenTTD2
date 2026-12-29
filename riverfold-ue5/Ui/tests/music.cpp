// The small music player, with a real jukebox behind it and no world.
#include "look.h"
#include "rvui/game.h"
#include "rvui/music.h"

namespace rvui {

static void TestPlayer()
{
	std::vector<Piece> songs;
	std::vector<double> lengths;
	for (const Song &s : Songs()) { songs.push_back(s.Fits()); lengths.push_back(s.seconds); }
	Jukebox box(4);
	Taste taste;
	Ask ask;
	ask.window = Window::Music;
	bool good = true;
	const Shelf shelf;
	auto run = [&](double seconds) { Jukebox::Now now; for (double t = 0; t < seconds; t += 0.05) { now = box.Step(0.05, songs, lengths, WishOf(taste)); Fill(taste, now, box); } return now; };
	auto sheet = [&] { ask.taste = std::make_shared<Taste>(taste); const Sheet s = Make(shelf, ask); if (const std::string bad = s.gone ? "gone" : Wrong(s, ask); !bad.empty()) { good = false; std::printf("     %s\n", bad.c_str()); } return s; };
	auto press = [&](int32_t id, Given g = {}) { const Sheet s = sheet(); for (const Part &p : s.parts) for (const Button &b : p.buttons) if (b.id == id && b.enabled) { const Act a = b.Do(g); if (a.taste) taste = *a.taste; Carry(box, a); return true; } return false; };
	Keep(sheet(), "music-soon");
	const Jukebox::Now first = run(30);
	Keep(sheet(), "music");
	const Sheet s = sheet();
	std::string words;
	for (const Row &r : s.parts[0].rows) for (const Cell &c : r.cells) words += c.text + "|";
	std::printf("     %s\n", words.c_str());
	Check(words.find(Songs()[size_t(first.song)].Name() + "|" + Songs()[size_t(first.song)].Artist() + "|") == 0 && words.find("(") == std::string::npos && words.find("http") == std::string::npos, "the title and the artist, and nothing else");
	Check(press(2) && run(1).paused && run(5).loud == 0, "pause");
	Keep(sheet(), "music-paused");
	Check(press(2) && run(1).loud > 0.4, "play");
	Check(press(4) && run(1).loud == 0 && taste.music_loud == 5, "mute keeps the volume");
	Keep(sheet(), "music-muted");
	Check(press(4) && std::abs(run(1).loud - 0.5) < 0.01, "and gives it back");
	Check(press(3) && run(4).song != first.song, "next");
	Check(press(1) && run(4).song == first.song, "back");
	Given loud; loud.number = 80;
	Check(press(5, loud) && std::abs(run(3).loud - 0.8) < 0.01, "volume");
	taste.music = false; run(4);
	Check(!press(3) && press(2) && taste.music && run(4).loud > 0.7, "play also turns the music on");
	Check(good, "well-formed");
}

} // namespace rvui

int main()
{
	rvui::TestPlayer();
	std::printf("%d failed\n", failures);
	return failures != 0;
}

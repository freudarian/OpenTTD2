// The player's own songs: names, a folder that changes, strange files, and playing piece by piece. The two songs in data/ are plain tones that ffmpeg made.
#include "look.h"
#include "rvui/game.h"
#include "rvui/music.h"
#include <filesystem>
#include <fstream>
#include <thread>

namespace rvui {

namespace fs = std::filesystem;
using Bytes = std::vector<uint8_t>;

static Bytes ReadAll(const fs::path &p) { std::ifstream f(p, std::ios::binary); return Bytes((std::istreambuf_iterator<char>(f)), {}); }
static void Put(const fs::path &p, const Bytes &b) { std::ofstream f(p, std::ios::binary); f.write(reinterpret_cast<const char *>(b.data()), std::streamsize(b.size())); }
static Bytes operator+(Bytes a, const Bytes &b) { a.insert(a.end(), b.begin(), b.end()); return a; }
static Bytes Of(const std::string &s) { return Bytes(s.begin(), s.end()); }
static Bytes Size(size_t n, int bits, int bytes = 4) { Bytes out; for (int i = bytes - 1; i >= 0; i--) out.push_back(uint8_t(n >> (i * bits) & ((1 << bits) - 1))); return out; }
static Bytes Frame(int version, const std::string &name, const Bytes &text) { return version == 2 ? Of(name) + Size(text.size(), 8, 3) + text : Of(name) + Size(text.size(), version == 4 ? 7 : 8) + Bytes{0, 0} + text; }
static Bytes Tag(int version, const Bytes &frames) { return Of("ID3") + Bytes{uint8_t(version), 0, 0} + Size(frames.size() + 20, 7) + frames + Bytes(20, 0); }
static Bytes OldTag(std::string title, std::string artist) { title.resize(30); artist.resize(30); return Of("TAG") + Of(title) + Of(artist) + Bytes(65, 0); }

static void TestNames()
{
	struct { const char *file, *artist, *title; } names[] = {
		{"Some Band - Some Song.mp3", "Some Band", "Some Song"},
		{"03 - Some_Band - Some Song (Official Video) [www.site.com].mp3", "Some Band", "Some Song"},
		{"07. Night Train.MP3", "", "Night Train"},
		{"01 Night Train.mp3", "", "Night Train"},
		{"99 Balloons.mp3", "", "99 Balloons"},
		{"1979.mp3", "", "1979"},
		{"Somebody \xE2\x80\x93 R\xC3\xB6" "d (Live).mp3", "Somebody", "R\xC3\xB6" "d (Live)"},
		{"9.15 to Town.mp3", "", "9.15 to Town"}, {"(12) Band - Song - www.site.net.mp3", "Band", "Song"},
		{"song [320kbps].mp3", "", "song"},
		{"(official audio).mp3", "", "(official audio)"},
		{"-.mp3", "", "-"}, {".mp3", "", ".mp3"}, {"\xFF\xFE.mp3", "", "Unknown song"}};
	for (auto &n : names) { const Label l = CleanName(n.file); Check(l.artist == n.artist && l.title == n.title, std::string(n.file) + " is \"" + l.title + "\" by \"" + l.artist + "\""); }
}

static void TestTags(const fs::path &dir, const Bytes &tone)
{
	const fs::path f = dir / "Name of the file.mp3";
	auto is = [&](const Bytes &all, const std::string &artist, const std::string &title, const std::string &what) { Put(f, all); const Label l = LabelOf(f); Check(l.artist == artist && l.title == title && SongFile::Open(f), what + ": \"" + l.title + "\" by \"" + l.artist + "\""); };
	is(tone, "", "Name of the file", "no tags");
	is(Tag(3, Frame(3, "TPE1", Bytes{0} + Of("Bj\xF6rn")) + Frame(3, "TIT2", Bytes{0} + Of("Song"))) + tone, "Bj\xC3\xB6rn", "Song", "one byte for each letter");
	is(Tag(3, Frame(3, "TIT2", {1, 0xFF, 0xFE, 'H', 0, 0xE9, 0, 0x3D, 0xD8, 0x00, 0xDE, 0, 0, 'x', 0}) + Frame(3, "TPE1", {1, 0xFE, 0xFF, 0, 'A'})) + tone, "A", "H\xC3\xA9\xF0\x9F\x98\x80", "two bytes for each letter");
	is(Tag(4, Frame(4, "APIC", Bytes(5000, 7)) + Frame(4, "TIT2", Bytes{3} + Of("After a picture")) + Frame(4, "TPE1", Bytes{3} + Of(" Someone\n"))) + tone, "Someone", "After a picture", "version 4, behind a picture");
	is(Tag(2, Frame(2, "TT2", Bytes{0} + Of("Old")) + Frame(2, "TP1", Bytes{0} + Of("Older"))) + tone, "Older", "Old", "version 2");
	is(tone + OldTag("At the end", "Of the file"), "Of the file", "At the end", "the oldest kind");
	is(Tag(3, Frame(3, "TIT2", {3, 0xFF, 0xFF})) + tone, "", "Name of the file", "letters that do not exist");
	is(Tag(3, Frame(3, "TIT2", Bytes{3} + Of(std::string(5000, 'a')))) + tone, "", std::string(160, 'a'), "far too long");
	fs::remove(f);
}

static void TestSound(const fs::path &data)
{
	auto song = SongFile::Open(data / "tone.mp3");
	Check(song && song->Rate() == 44100 && song->Channels() == 2 && std::abs(song->Seconds() - 3) < 0.1, "a song opens", song ? song->Seconds() : 0);
	std::vector<int16_t> whole(44100 * 2 * 4);
	const size_t frames = song->Read(whole.data(), 44100 * 4);
	int turns = 0, loud = 0;
	for (size_t i = 1; i < frames; i++) { turns += (whole[i * 2] >= 0) != (whole[i * 2 - 2] >= 0); loud = std::max(loud, std::abs(int(whole[i * 2]))); }
	Check(std::abs(turns / 2 / 3.0 - 440) < 5 && loud > 2000, "the tone is right", turns / 6.0);
	/* The same through the feed, with two threads. */
	auto feed = Feed::Open(data / "tone.mp3");
	Check(feed != nullptr, "a feed opens");
	std::vector<int16_t> out;
	std::thread worker([&] { while (feed->Pump()) std::this_thread::sleep_for(std::chrono::milliseconds(1)); });
	std::vector<int16_t> piece(480 * 2);
	while (!feed->Over()) { const size_t n = feed->Take(piece.data(), 480); out.insert(out.end(), piece.begin(), piece.begin() + std::ptrdiff_t(n * 2)); std::this_thread::sleep_for(std::chrono::microseconds(300)); }
	worker.join();
	whole.resize(frames * 2);
	Check(out == whole, "piece by piece gives the same", double(out.size()));
	Check(feed->Take(piece.data(), 480) == 0 && piece == std::vector<int16_t>(960, 0), "afterwards it is silent");
	auto low = SongFile::Open(data / "tone-low.mp3");
	Check(low && low->Rate() == 22050 && low->Channels() == 1 && std::abs(low->Seconds() - 3) < 0.2, "one channel, and another rate");
}

static void TestDamage(const fs::path &dir, const Bytes &tone)
{
	const Bytes good = Tag(4, Frame(4, "TIT2", Bytes{1, 0xFF, 0xFE, 'H', 0}) + Frame(4, "TPE1", Bytes{3} + Of("Someone"))) + tone + OldTag("x", "y");
	uint32_t seed = 5;
	auto random = [&](uint32_t n) { seed = seed * 1664525 + 1013904223; return (seed >> 8) % n; };
	const fs::path f = dir / "broken.mp3";
	std::vector<int16_t> out(4096 * 2);
	int plays = 0;
	bool text = true;
	for (int k = 0; k < 1500; k++) {
		Bytes b = good;
		const int what = int(random(4));
		if (what == 0) b.resize(random(uint32_t(b.size())));
		if (what == 1) for (int i = 0; i < 40; i++) b[random(uint32_t(b.size()))] = uint8_t(random(256));
		if (what == 2) for (int i = 0; i < 10; i++) b[random(60)] = uint8_t(random(256));
		if (what == 3) { b.resize(random(5000)); for (uint8_t &x : b) x = uint8_t(random(256)); if (random(2)) b = Of("ID3") + b; }
		Put(f, b);
		const Label l = LabelOf(f);
		text &= !l.title.empty() && IsText(l.title) && IsText(l.artist);
		if (auto song = SongFile::Open(f)) { plays++; song->Seconds(); for (int i = 0; i < 100 && song->Read(out.data(), 4096) == 4096; i++) {} }
		if (auto feed = Feed::Open(f)) while (feed->Pump()) feed->Take(out.data(), 4096);
	}
	fs::remove(f);
	Check(text, "names stay good text");
	Check(plays > 200, "broken files never stop the program, and many still play", plays);
}

static void TestFolder(const fs::path &dir, const Bytes &tone)
{
	const fs::path folder = dir / "MP3";
	OwnMusic mine(folder);
	Taste taste;
	taste.mine = mine.State();
	Check(!taste.mine->looked, "nothing is known before the first look");
	mine.Look();
	Check(fs::is_directory(folder) && mine.State()->looked && !mine.State()->Count(), "the folder is made, and is empty");
	const auto same = mine.State();
	mine.Look();
	Check(mine.State() == same, "nothing new: the same list");

	/* Copied while the game runs: heard about after it rests. */
	Put(folder / "Band - One.mp3", tone);
	mine.Look();
	Check(!mine.State()->Count(), "a new file may still be on its way");
	mine.Look();
	Check(mine.State()->Count() == 1 && mine.State()->songs[0].title == "One" && mine.State()->songs[0].artist == "Band" && std::abs(mine.State()->songs[0].seconds - 3) < 0.1, "then it is there");
	fs::create_directories(folder / "Album" / "CD 1");
	Put(folder / "Album" / "CD 1" / "Two.MP3", tone);
	Put(folder / "No music.mp3", Of("This is only text, and no music at all."));
	Put(folder / "Empty.mp3", {});
	Put(folder / "._Band - One.mp3", tone);
	Put(folder / "Picture.jpg", tone);
	fs::create_directories(folder / "A folder.mp3");
	mine.Look(); mine.Look();
	Check(mine.State()->Count() == 2 && mine.State()->bad == 2, "folders inside, and files that are no music", mine.State()->bad);
	const auto before = mine.State();
	int32_t two = before->songs[1].title == "Two" ? 1 : -1;
	Check(two == 1, "numbers go on at the end");

	/* The player. */
	Jukebox box(3);
	Tracks tracks;
	auto run = [&](double seconds) { Jukebox::Now now; for (double t = 0; t < seconds; t += 0.05) { taste.mine = mine.State(); tracks.Take(taste); now = box.Step(0.05, tracks.pieces, tracks.lengths, WishOf(taste)); Fill(taste, now, box); } return now; };
	auto heard = [&](double seconds) { std::set<int> out; for (double t = 0; t < seconds; t += 1) { const int n = run(1).song; if (n >= 0) out.insert(n); } return out; };
	const int first = int(Songs().size());
	const Shelf shelf;
	Ask ask;
	ask.window = Window::Music;
	bool good = true;
	auto sheet = [&] { ask.taste = std::make_shared<Taste>(taste); const Sheet s = Make(shelf, ask); if (const std::string bad = Wrong(s, ask); !bad.empty()) { good = false; std::printf("     %s\n", bad.c_str()); } return s; };
	auto press = [&](int32_t id) { Act a; const Sheet s = sheet(); for (const Part &p : s.parts) for (const Button &b : p.buttons) if (b.id == id && b.enabled) { a = b.Do({}); if (a.taste) taste = *a.taste; Carry(box, a); } return a; };
	auto words = [&] { std::string out; for (const Part &p : sheet().parts) for (const Row &r : p.rows) for (const Cell &c : r.cells) out += c.text + "|"; return out; };
	for (int i = 0; i < 30; i++) { good &= run(5).song < first; box.Skip(); }
	Check(good, "own songs do not play before they are asked for");
	run(5);
	press(11);
	std::set<int> only = heard(120);
	only.erase(taste.song < first ? taste.song : -1);
	int foreign = 0;
	for (int n : heard(120)) foreign += n < first;
	Check(taste.from == MusicFrom::Mine && !foreign && heard(120).size() == 2, "only my music, and at once");
	while (run(0.5).song < 0) {}
	Check(words().find(OwnOf(taste, taste.song)->title + "|") == 0 && words().find("2 songs of your own") != std::string::npos, "its name stands in the window: " + words());
	Keep(sheet(), "music-mine");
	Check(press(13).open_music, "a button for the folder");
	press(12);
	int both = 0;
	for (int i = 0; i < 60; i++) { run(4); both |= taste.song >= first ? 1 : taste.song >= 0 ? 2 : 0; box.Skip(); }
	Check(both == 3, "both, mixed");

	/* One goes, one is changed, one cannot be played after all. */
	press(11);
	fs::remove(folder / "Band - One.mp3");
	mine.Look();
	Check(mine.State()->Count() == 1 && mine.State()->songs[0].gone && !mine.State()->songs[1].gone && before->Count() == 2, "a file that is gone keeps its number");
	Put(folder / "Album" / "CD 1" / "Two.MP3", Tag(3, Frame(3, "TIT2", Bytes{0} + Of("Two again"))) + tone);
	mine.Look(); mine.Look();
	Check(mine.State()->Count() == 1 && mine.State()->songs.size() == 3 && mine.State()->songs[2].title == "Two again", "a changed file is read again");
	mine.Broken(2); mine.Broken(-7); mine.Broken(99);
	mine.Look();
	Check(mine.State()->Count() == 0 && mine.State()->bad == 3, "a file that cannot be played is left out");
	box.Skip(); run(3);
	bool ours = true;
	for (int i = 0; i < 40; i++) { ours &= run(4).song < first; box.Skip(); }
	Check(ours, "with nothing left, the songs of the game play");
	Check(words().find("Put MP3 files in the folder") != std::string::npos && good, "and the window helps: " + words());
	Keep(sheet(), "music-empty");
	fs::remove_all(folder);
	mine.Look();
	Check(fs::is_directory(folder), "the folder comes back");
	Put(dir / "file", {1});
	OwnMusic no(dir / "file" / "MP3");
	no.Look();
	Check(!no.State()->folder && no.State()->looked, "a folder that cannot be made");
	taste.mine = no.State();
	Check(words().find("cannot be opened") != std::string::npos && good, "is said");

	/* Many. */
	fs::create_directories(folder);
	for (int i = 0; i < 600; i++) Put(folder / ("Song " + std::to_string(i) + ".mp3"), tone);
	OwnMusic many(folder);
	const double t0 = Now();
	many.Look();
	const double t1 = Now();
	many.Look();
	std::printf("     600 songs: first look %.0f ms, later %.1f ms\n", t1 - t0, Now() - t1);
	Check(many.State()->Count() == 600, "many songs", many.State()->Count());
	taste.mine = many.State();
	double worst = 0;
	for (int i = 0; i < 20; i++) { const double t = Now(); tracks.Take(taste); (void)WishOf(taste); (void)MakeMusic(ask); worst = std::max(worst, Now() - t); }
	Check(worst < 5, "a picture needs little time", worst);
}

} // namespace rvui

int main()
{
	const std::filesystem::path dir = std::filesystem::temp_directory_path() / ("rv_own_music_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
	std::filesystem::create_directories(dir);
	const rvui::Bytes tone = rvui::ReadAll(DATA "/tone.mp3");
	Check(!tone.empty(), "the tone is there");
	rvui::TestNames();
	rvui::TestTags(dir, tone);
	rvui::TestSound(DATA);
	rvui::TestDamage(dir, tone);
	rvui::TestFolder(dir, tone);
	std::filesystem::remove_all(dir);
	std::printf("%d failed\n", failures);
	return failures != 0;
}

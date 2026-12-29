// Riverfold: the small music player: who plays what, back, pause, next, mute and the volume.
#include "rvui/music.h"
#include "rvui/game.h"
#include "garage.h"
#include <algorithm>

namespace rvui {

using namespace rv;

MusicWish WishOf(const Taste &taste, int32_t year, bool dark, double hush)
{
	MusicWish w;
	w.on = taste.music; w.mute = taste.mute; w.hush = hush; w.year = year; w.dark = dark;
	w.volume = double(std::clamp(taste.music_loud, 0, Taste::LOUDEST)) / Taste::LOUDEST;
	w.own.assign(taste.own.begin(), taste.own.end());
	if (!taste.mine || taste.mine->songs.empty()) return w;
	const int32_t first = int32_t(Songs().size());
	const bool only = taste.from == MusicFrom::Mine && taste.mine->Count(); // Nothing there: better Riverfold's songs than silence.
	/* A list with numbers: those of the player have no year, and never play when they were not asked for. */
	if (only) w.own.clear();
	else if (w.own.empty()) {
		for (int32_t i = 0; i < first; i++) { const Piece p = Songs()[size_t(i)].Fits(); if (year >= p.from && year <= p.until && (dark || !p.night)) w.own.push_back(i); }
		if (w.own.empty()) for (int32_t i = 0; i < first; i++) w.own.push_back(i);
	}
	if (taste.from != MusicFrom::Riverfold) for (size_t i = 0; i < taste.mine->songs.size(); i++) if (!taste.mine->songs[i].gone) w.own.push_back(first + int32_t(i));
	return w;
}
void Tracks::Take(const Taste &taste)
{
	const std::vector<Song> &all = Songs();
	if (!this->pieces.empty() && this->from == taste.mine) return;
	this->from = taste.mine;
	const size_t own = this->from ? this->from->songs.size() : 0;
	for (size_t i = this->pieces.size(); i < all.size() + own; i++) {
		if (i < all.size()) { this->pieces.push_back(all[i].Fits()); this->lengths.push_back(all[i].seconds); continue; }
		Piece p;
		p.name = "own"; p.from = INT32_MIN; p.until = INT32_MAX;
		this->pieces.push_back(p); this->lengths.push_back(this->from->songs[i - all.size()].seconds);
	}
}
const OwnSong *OwnOf(const Taste &taste, int32_t song)
{
	const int64_t i = int64_t(song) - int64_t(Songs().size());
	return taste.mine && i >= 0 && i < int64_t(taste.mine->songs.size()) ? &taste.mine->songs[size_t(i)] : nullptr;
}
void Fill(Taste &taste, const Jukebox::Now &now, const Jukebox &box) { taste.song = now.song; taste.second = int32_t(now.at); taste.paused = box.Paused(); }
void Carry(Jukebox &box, const Act &act)
{
	if (act.next_song) box.Skip();
	if (act.last_song) box.Back();
	if (act.pause_song) box.Pause(*act.pause_song);
}

static std::string Minutes(int seconds) { return std::to_string(seconds / 60) + (seconds % 60 < 10 ? ":0" : ":") + std::to_string(seconds % 60); }

Sheet MakeMusic(const Ask &ask)
{
	const Taste now = ask.taste ? *ask.taste : Taste{};
	const std::vector<Song> &all = Songs();
	const OwnSong *own = OwnOf(now, now.song);
	const bool plays = now.music && now.song >= 0 && (own || size_t(now.song) < all.size());
	Sheet s;
	s.title = "Music"; s.icon = "Music"; s.company = ask.company;
	Part what;
	Row name, by, time;
	name.key = 1; by.key = 2; time.key = 3;
	if (plays) {
		name.cells = {Say(own ? own->title : all[size_t(now.song)].Name(), Tone::Title)};
		by.cells = {own && own->artist.empty() ? Say("Your own music", Tone::Dim) : Say(own ? own->artist : all[size_t(now.song)].Artist())};
		time.cells = {Say(Minutes(now.second) + " / " + Minutes(int((own ? own->seconds : all[size_t(now.song)].seconds) + 0.5)), Tone::Dim)};
	} else {
		name.cells = {Say(!now.music ? "The music is off" : now.paused ? "Paused" : "The next song comes soon", Tone::Title)};
		by.cells = {Say(!now.music ? "Play turns it on" : "The land is heard for a moment", Tone::Dim)};
	}
	what.rows = {name, by};
	if (plays) what.rows.push_back(time);
	s.parts.push_back(std::move(what));

	Part keys;
	keys.kind = Part::Kind::Buttons;
	const std::string silent = now.music ? "" : "The music is off.";
	Act back, next, play;
	back.last_song = true; next.next_song = true;
	const bool sounds = now.music && !now.paused;
	play.pause_song = sounds;
	if (!now.music) { Taste t = now; t.music = true; play.taste = t; }
	keys.buttons.push_back(Grey(Press(1, "PreviousSong", "", "To the beginning, or to the song before", back), silent));
	Button main = Press(2, sounds ? "Pause" : "Play", "", sounds ? "Pause the music" : "Play", play);
	main.shape = Shape::Main;
	keys.buttons.push_back(std::move(main));
	keys.buttons.push_back(Grey(Press(3, "NextSong", "", "The next song", next), silent));
	Taste other = now;
	other.mute = !now.mute;
	Act hush;
	hush.taste = other;
	Button mute = Press(4, now.mute ? "Mute" : "Sound", now.mute ? "Muted" : "Mute", now.mute ? "Hear the music again, as loud as before" : "No music for a moment. The volume is kept", hush);
	mute.pressed = now.mute;
	keys.buttons.push_back(Grey(std::move(mute), silent));
	Input in;
	in.need = Need::Number; in.question = "Volume of the music"; in.measure = Measure::Percent; in.least = 0; in.most = 100; in.step = 100 / Taste::LOUDEST;
	in.number = std::clamp(now.music_loud, 0, Taste::LOUDEST) * in.step;
	Button loud = Press(5, "Music", std::to_string(in.number) + "%", "Volume of the music", in, [now](const Given &g) {
		Act a;
		Taste t = now;
		t.music_loud = int32_t(std::clamp<int64_t>(g.number, 0, 100)) * Taste::LOUDEST / 100; t.mute = false;
		a.taste = t;
		return a;
	});
	loud.shape = Shape::Slider;
	keys.buttons.push_back(Grey(std::move(loud), silent));
	Ask songs = ask;
	songs.window = Window::Settings; songs.tab = 0; songs.about = songs.other = 0; songs.filter.clear(); songs.picked.clear(); songs.find.clear();
	keys.buttons.push_back(Press(6, "List", "", "Choose which songs may play", Go(songs)));
	s.parts.push_back(std::move(keys));

	/* Whose songs. Another choice is heard at once, when what plays does not belong to it. */
	Part from;
	from.kind = Part::Kind::Buttons; from.title = "Songs";
	const char *names[] = {"Riverfold", "My music", "Both"}, *tips[] = {"The songs of the game", "Your own MP3 files", "The songs of the game and your own, mixed"}, *icons[] = {"Music", "Person", "Shared"};
	const int32_t mine = now.mine ? now.mine->Count() : 0;
	for (int i = 0; i < int(MusicFrom::COUNT); i++) {
		Act a;
		Taste t = now;
		t.from = MusicFrom(i);
		a.taste = t;
		a.next_song = plays && mine && ((own && t.from == MusicFrom::Riverfold) || (!own && t.from == MusicFrom::Mine));
		Button b = Press(10 + i, icons[i], names[i], tips[i], a);
		b.pressed = now.from == t.from;
		from.buttons.push_back(std::move(b));
	}
	s.parts.push_back(std::move(from));
	if (now.from != MusicFrom::Riverfold) {
		Part help;
		auto line = [&](uint64_t key, std::string text, Tone tone) { Row r; r.key = key; r.cells = {Say(std::move(text), tone)}; help.rows.push_back(std::move(r)); };
		const bool looked = now.mine && now.mine->looked, folder = !now.mine || now.mine->folder;
		if (!folder) line(20, "The folder MP3 cannot be opened.", Tone::Bad);
		else if (!looked) line(20, mine ? "Your songs are being read: " + std::to_string(mine) + " so far" : "Your songs are being read", Tone::Dim);
		else if (!mine) { line(20, "Put MP3 files in the folder MP3 of the game.", Tone::Normal); line(21, "They play by themselves. Nobody else gets them.", Tone::Dim); }
		else line(20, mine == 1 ? "1 song of your own" : std::to_string(mine) + " songs of your own", Tone::Dim);
		if (now.mine && now.mine->bad) line(22, now.mine->bad == 1 ? "1 file cannot be played" : std::to_string(now.mine->bad) + " files cannot be played", Tone::Dim);
		s.parts.push_back(std::move(help));
		Part open;
		open.kind = Part::Kind::Buttons;
		Act a;
		a.open_music = true;
		Button b = Press(13, "Load", "Open the folder", "Shows the folder MP3 on your computer. Copy your files into it", a);
		if (!mine && looked) b.shape = Shape::Main;
		open.buttons.push_back(Grey(std::move(b), folder ? "" : "The folder cannot be made."));
		s.parts.push_back(std::move(open));
	}
	s.stamp = DigestOf(s);
	return s;
}
const std::vector<Maker> &MusicWindows()
{
	static const std::vector<Maker> LIST = {{Window::Music, "Music", [](const World &, const Ask &ask) { return MakeMusic(ask); }, false}};
	return LIST;
}

} // namespace rvui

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
	return w;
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
	const bool plays = now.music && now.song >= 0 && size_t(now.song) < all.size();
	Sheet s;
	s.title = "Music"; s.icon = "Music"; s.company = ask.company;
	Part what;
	Row name, by, time;
	name.key = 1; by.key = 2; time.key = 3;
	if (plays) {
		const Song &song = all[size_t(now.song)];
		name.cells = {Say(song.Name(), Tone::Title)};
		by.cells = {Say(song.Artist())};
		time.cells = {Say(Minutes(now.second) + " / " + Minutes(int(song.seconds + 0.5)), Tone::Dim)};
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
	s.stamp = DigestOf(s);
	return s;
}
const std::vector<Maker> &MusicWindows()
{
	static const std::vector<Maker> LIST = {{Window::Music, "Music", [](const World &, const Ask &ask) { return MakeMusic(ask); }, false}};
	return LIST;
}

} // namespace rvui

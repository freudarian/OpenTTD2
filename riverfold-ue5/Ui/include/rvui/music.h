// Riverfold: the small music player. It needs no world, so it is the same in the main menu and in a game.
//
//     each picture:   taste.mine = mine->State();                 // Own songs: see own_music.h.
//                     tracks.Take(taste);
//                     Jukebox::Now now = box.Step(seconds since the picture before, tracks.pieces, tracks.lengths, WishOf(taste, year, dark, hush));
//                     Fill(taste, now, box);                     // For the window.
//     the window:     ask.taste = taste; Sheet s = MakeMusic(ask);
//     after a click:  if (act.taste) taste = *act.taste;  Carry(box, act);
#pragma once
#include "rvui/sheet.h"
#include "rvui/own_music.h"
#include "rv/sound.h"

namespace rvui {

/** Riverfold's songs, and after them those of the player. The numbers never change while the program runs. */
struct Tracks {
	std::vector<rv::Piece> pieces;
	std::vector<double> lengths;
	void Take(const Taste &taste);         ///< Each picture: does nothing when there is nothing new.
private:
	std::shared_ptr<const OwnState> from;
};
const OwnSong *OwnOf(const Taste &taste, int32_t song); ///< Null: it is one of Songs(), or none.
Sheet MakeMusic(const Ask &ask);
rv::MusicWish WishOf(const Taste &taste, int32_t year = 1950, bool dark = false, double hush = 0);
void Fill(Taste &taste, const rv::Jukebox::Now &now, const rv::Jukebox &box);
void Carry(rv::Jukebox &box, const Act &act);
const std::vector<Maker> &MusicWindows();

} // namespace rvui

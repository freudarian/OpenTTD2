// Riverfold: the small music player. It needs no world, so it is the same in the main menu and in a game.
//
//     each picture:   Jukebox::Now now = box.Step(seconds since the picture before, pieces, lengths, WishOf(taste, year, dark, hush));
//                     Fill(taste, now, box);                     // For the window.
//     the window:     ask.taste = taste; Sheet s = MakeMusic(ask);
//     after a click:  if (act.taste) taste = *act.taste;  Carry(box, act);
#pragma once
#include "rvui/sheet.h"
#include "rv/sound.h"

namespace rvui {

Sheet MakeMusic(const Ask &ask);
rv::MusicWish WishOf(const Taste &taste, int32_t year = 1950, bool dark = false, double hush = 0);
void Fill(Taste &taste, const rv::Jukebox::Now &now, const rv::Jukebox &box);
void Carry(rv::Jukebox &box, const Act &act);
const std::vector<Maker> &MusicWindows();

} // namespace rvui

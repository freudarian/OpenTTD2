# Light, weather and sound

`rv/weather.h` and `rv/sound.h` only look at the world. Nothing is saved, nothing goes over the wire, and the rules never read it. So the money, the cargo and the trains are the same with and without it; the test `rail_sound` compares two games. World needs nothing new.

Every player sees the same sun and the same shower at the same time, because they follow from the number of the map and the tick. What a player chooses for the own screen (`SkyChoices`) is not told to others: nights off, a favourite hour, always fine weather, always summer. Keep these with the settings of the program, not in the game.

`seconds` is always `(tick + part) * World::STEP`. When the game is paused, the sky stands still too.

## For the picture

- **Sun, moon, stars:** `DaylightAt`. A day takes 24 minutes, 7 of them night. A year of the calendar takes 15, so the seasons don't belong to certain hours. Without nights the sun goes to and fro between half past eight and half past four.
- **Building at night** must be as clear as by day: raise the exposure while a tool is in the hand. The rules only say how dark it is.
- **Weather:** `WeatherAt` for some places around the camera, some times in a second. Clouds, rain, snow, thunder, mist, wet streets, snow on the ground, wind, dust. Showers drift over the map: 14 m in a second along the main wind of this map. Take the cloud shadows from the same wind. `StrikesIn` gives the flashes.
- **Seasons:** `SeasonOf`, and `SeasonOfTree` for each tree. `Season::winter` is what `MapPlan::SnowAt` wants.
- **Lamps and windows:** `Darkness`, then `LampOn` with a number of its own for each lamp, and `WindowLit` for each window. Homes light up one after another and go to bed; offices close; a hospital stays awake. Signals and headlights are always on when it is dark.
- **Smoke:** `SmokeOf` a train: steam with its load, dark puffs when a diesel starts, sparks, and a breakdown. The Jet flame of a refinery and the smoke of a works: `Awake(industry, clock.day)`: it works, and a vehicle came in the last 90 days.
- **Camera that travels:** `NextView(world, seed, 0, 1, 2 ...)`. Every second view is a train. Begin after some minutes without a hand on the mouse, or on request. Keep it above the ground.

## For the sound

- **`VoicesNear`** some times in a second: what goes on around the camera, the loudest first, at most 24 and at most three of one kind. The distance is in `loud` already, so switch off the weakening of the engine and use only its direction. `key` stays the same for the same source. `effort` is how hard it works, `on` a bridge or tunnel.
- **`RateOf(voice)`** is the pitch at which to play the file now, with `timbre.pitch` in it already: the gears of a bus, a diesel that works harder. Let it glide in about 0.15 seconds, and the loudness too. Never play a recording faster than this: far from their own speed they sound wrong.
- **`BackdropAt`** when the camera is high: single voices fade out between 250 and 1,300 m above the land, and shares of town, work, farm, forest and water take over. Mix with `high`.
- **`Ears`**, one for each screen: `Listen` tells once what has happened. The till for own income, applause, crashes, defects, whistles, bells of churches at 8, 12 and 18 o'clock, thunder with its delay, the press for a page in the newspaper.
- **`SoundOf(command)`** when a command of this player was carried out.
- **Variety:** `Voice::timbre` and `Noted::timbre` say which file to play and how. `FileOf(sound, timbre)` is its name, for instance `motor2` for a truck. For `Noted`, play it at `timbre.pitch`. Begin a loop at `timbre.start`. A model keeps its tone, and two of the same model differ by at most 4%.
- **`Sound::Tyres`** is the rubber on the road, beside the engine of a bus or truck. New, at the end of the list.
- **Where the files are:** `Sound/recorded/*.ogg`, 113 real recordings; `Sound/calculated/*.ogg`, the 12 others, made by `Sound/make_sounds.py`. A recording goes before a calculated file with the same name. The whole pack as WAV is in the project files, `riverfold-sounds/pack`.
- **Credits:** the recordings under CC BY must be named in the game. Show the table of `Sound/CREDITS.md` in the credits, with title, author, license and link, and the line above it that says what was changed.
- **Files:** `SpecOf(sound).name` is the name in a pack: `steam`, `squeal`, `churchbell`. A pack of a player only holds what it replaces. Volumes for `SoundGroup`, and one for music.
- **Music:** see "For the music" below.

## Which vehicle has which sound

`KindOf` in `Sim/src/sound.cpp` chooses by the data of a model, so vehicles of add-ons get a fitting one too. Since 2026-12-31 (17 new recordings, for the version after 37):

| Sound | For | Vehicles |
|---|---|---|
| steam, steam2, steam3 | large before 1920, small, large from 1920 | Kestrel, Teapot; Molehill; Badger, Marigold |
| diesel, diesel2, diesel3, diesel4 | old, from 1985, under 60 tonnes, from 180 km/h | Juniper, Granite; Tundra; Lantern, Breeze; Comet |
| electric, electric2, electric3 | 1940 to 1969, later, earlier | Thistle, Nutcracker; Larkspur, and everything on rails or roads that is new from 2015 on and no tram, because it runs on batteries or hydrogen; Bluebell, Tick-Tock |
| monorail | maglev and monorail | all eight |
| motor, motor4, motor5 | bus 1970 to 1989, before, after | Swallowtail; Dragonfly; Firefly |
| motor2, motor7, motor8 | truck before 1970, later, under 6 tonnes | Bison; Mammoth; Swift |
| motor3, motor6 | bus or truck before 1920, 1920 to 1944 | Cricket, Magpie, Donkey; Ladybird, Wagtail, Ox |
| tram, tram2, tram3 | before 1945, from 1960, between | Hazel, Linden, Oak, Centipede, Cotton reel; Silver birch; Maple |
| steamship, steamship2, steamship3 | small, for people with paddle wheels, coaster from 1870 | Otter, Bathtub; Duckling, Puffin, Paper boat; Walrus, Herring, Bottle |
| motorship, motorship2, motorship3 | large before 1960, under 60 m, large later | Narwhal, Sturgeon; Beaver, Gannet; Albatross, Blue whale |
| propeller to propeller4 | 1930 to 1944, turbine from 1950, biplane, 1945 to 1949 | Lapwing; Stork, Piggy bank; Dandelion; Curlew |
| jet, jet2 | before 1980, later | Goldfinch, Swan, Oriole, Pencil jet, Arrowtail; Wren, Mastodon |
| hooves, hooves2 | trot, walk | Carts in towns until 1940: a horse, a donkey (higher), an ox (walks, lower and softer). The toy horse has wheels and is silent |
| helicopter, helicopter2 | before 1970, later | Bumblebee; Hoverfly |
| roadhorn to roadhorn6 | before 1920 and toys: a bulb to squeeze; trucks 1920 to 1944: ahooga; buses until 1964: electric; vans from 1945: two tones; buses from 1965: a city bus; trucks from 1945: deep | Cricket, Donkey; Ox, Wagtail; Ladybird, Dragonfly; Swift; Swallowtail, Firefly; Bison, Mammoth. Trams have none. Chosen by Joris on 1 January 2027 |

Tick-Tock and Nutcracker counted as steam before, so they also made steam and dark smoke. That is over: they hum like a small electric motor, and `SmokeOf` asks `VoiceOf`. Five recordings of clockwork and toy motors were made for the toy world, and Joris found them bad (2026-12-31). So the other toy vehicles use the kinds above.

**Still missing:** no free recording of a maglev was found, so it keeps the even hum of an electric train. `steam` (Kestrel, Teapot) and the wheels of every train are still calculated.

**To check in Unreal:** make the sounds again (`RvMakeAssets -RvSounds`, the log must say 125 sounds), then stand beside a Dragonfly (motor4) and a Tick-Tock (electric3) and hear that they differ from a Swallowtail and a Kestrel. There is no switch: without the new files each vehicle plays the first file of its sound, as before.

## For the music

Twelve songs in `Sound/music/*.ogg`, 41 minutes, stereo, all equally loud (-18 LUFS), so the game changes nothing between them.

- **What plays:** keep one `Jukebox` for each screen, `Jukebox box(seed)` with the clock of the computer as seed. In each picture: `Jukebox::Now now = box.Step(seconds, pieces, lengths, wish)`, with the real seconds **since the picture before** (never a total: each call would then hurry on by a second, and the songs switch all the time), also while the game is paused and at any game speed. When `now.begins`, start the file of `pieces[now.song]` from its beginning. Set its volume to `now.loud` in each picture. When `now.paused`, hold the sound where it is, and let it go on afterwards from there. When `now.song` is -1, stop it. Not at a place in the world: plain stereo.
- **The list:** `pieces` from `Songs()[i].Fits()` and `lengths` from `.seconds`. `rvui::Tracks` makes both lists, with the player's own songs behind them.
- **Order:** mixed, and each evening another one. A song comes back only after at least eight others, as long as the whole list plays. Between two songs it is silent for 6 to 24 seconds, so that the sounds of the land are heard.
- **Fades:** built in: 1.5 seconds in, 4 out, and 1.2 for off, on and the next song.
- **Volume:** `MusicWish::volume` is a slider of its own, apart from the sounds; begin at 0.5. `on` is a switch beside it, `mute` is silence that keeps the volume and lets the song go on. `Skip()`, `Back()` and `Pause()` are the buttons of the player.
- **Softer for a moment:** `hush` 1 while the fanfare of a first arrival or a page of the newspaper sounds, else 0. It goes down in half a second and comes back in three.
- **The player:** `rvui::MakeMusic(ask)` in `Ui/include/rvui/music.h` is a small window of its own, 340 wide: title, artist, time, back, pause, next, mute, volume, and the list of songs. It needs no world, so it is the same in the main menu: `Make(shelf, ask)` with `Window::Music` gives it too. `WishOf`, `Fill` and `Carry` join it to the jukebox; the header shows the five lines. Good place: at the bottom right, never above the menu; it can be moved and closed, and a button with a note on the bar opens it again. Keep the place, whether it is open, and the taste with `mute` in the settings of the player.
- **Names:** always show `Song::Name()` and `Song::Artist()`: without the address of a site and without a number at the end. `title` and `maker` are only for the credits.
- **Credits:** all of `Songs()` in the credits, each with title, maker, license and link. The licenses ask for it.
- In the main menu the same box plays on, also while a game loads, so that the music does not begin again with the game.
- `NextPiece` is the older, simpler choice. The jukebox replaces it.

## The player's own music

A folder `MP3` beside the game. Whoever copies files into it hears them in the game, also while it runs. Everything is in `Ui/include/rvui/own_music.h`; its header shows the calls. Nothing of it stands in a saved game, goes to other players or belongs in the repository.

- **The folder:** `<folder of the game>/MP3`, beside the program that the player starts (in Unreal `FPaths::RootDir()`), not deep inside the packaged files. When `State()->folder` is false, because the game stands where Windows lets nobody write, make another `OwnMusic` with `FPaths::ProjectSavedDir() / "MP3"`. Give it a full path. `OwnMusic` makes the folder.
- **Looking:** one `OwnMusic` for the whole program. Call `Look()` on a worker thread, again 5 seconds after the last one ended, also in the main menu. A new file is taken when it is equally large in two looks, so a song that is still being copied is not read by half. Folders inside count too, four deep. At the end of the program: `Stop()`, and wait for the worker.
- **Choosing:** in each picture `taste.mine = mine->State()`, then `tracks.Take(taste)`, and give `tracks.pieces` and `tracks.lengths` to the jukebox. `WishOf` does the choice (`Taste::from`: Riverfold, my music, both). Keep `from` with the other settings of the player, never `mine`. While the folder has nothing that plays, Riverfold's songs play.
- **Playing:** when `now.begins`, ask `OwnOf(taste, now.song)`. Null: one of `Songs()`, as before. Otherwise open `Feed::Open(song->file)` on a worker. Null: `mine->Broken(now.song - Songs().size())` and `box.Skip()`. The file is never read as a whole: `Pump()` on a worker, each 100 to 500 ms, keeps two seconds ready, and `Take()` on the thread of the sound gives them without waiting. For Unreal a `USoundWaveProcedural` fits: `SetSampleRate(feed->Rate())`, `NumChannels = feed->Channels()`, and in its underflow call `Take` and `QueueAudio`, 16 bits. After loading, or when the computer was busy, silence is given and nothing is lost. Volume, pause and stop as for the other songs. Let the feed go only when neither thread uses it: a `shared_ptr` in both.
- **The window:** the player has the choice, and with "My music" or "Both" the number of songs, a line of help, and "Open the folder". For that button `Act::open_music` is true: `FPlatformProcess::ExploreFolder` with `mine->Folder()`.
- **Names:** title and artist from the tags (ID3 versions 1 and 2), and what is missing from the name of the file: "03 - Some_Band - Some Song (Official Video).mp3" is "Some Song" by "Some Band".
- **Strange files:** what is no MP3, is broken, or lasts less than a second is left out, and the window says how many. Tested with 1,500 damaged files under a memory checker.
- **The decoder:** `Ui/third/dr_mp3.h`, version 0.7.5 of [dr_libs](https://github.com/mackron/dr_libs) by David Reid, which has parts of minimp3 (CC0). It may be used as public domain (Unlicense) or under MIT No Attribution; the text is at its end. No thanks are required; a line in the credits is polite: "MP3 decoder: dr_mp3 by David Reid". Only `song_file.cpp` includes it, and all of it is `static`, so it cannot collide with a copy inside Unreal. Unreal's own Electra player reads MP3 only with an additional plugin, and its import of sound files works in the editor only.

## Choices

- Own songs know no years and no night: they play whenever they were chosen. In "Both" every song counts equally, so who brings many hears those more.

- The voice of a train follows from its data, so an add-on needs no field for it: with wires it is electric; one cab and built before 1960 is steam; the rest is diesel. Ships from before 1920 are steamers. Aircraft above 600 km/h on paper are jets.
- It rains more in the mild climate, snows in the north, and is dry in deserts. In the south there is no snow.
- **Where snow lies.** One answer for everything: `MapPlan::SnowFrom` is the height where it begins, with a soft bend over a kilometre and more. In the north it goes up in the summer and down in the winter. In the depth of the winter low land is white as well; `SkyChoices::low_snow = false` leaves that out. Fresh snow lies on top, and melts. In the cold months a snowfall can cover the whole region: about one in 150 seconds, with grey sky and colder air. It begins on the hills, comes down over the land, reaches the coast last, and goes back in the same order. Between them the air is milder, and showers on low land are rain. `FreshSnow(map, p, seconds, season, choices)` gives for each place the height where half of the ground is white, and how soft its edge is: ask it for each 250 m some times in a second, and take at each point the larger one of `edge.At(z)` and the old snow, so that the whole map is white from far away too. `SnowOn(map, p, season, choices)` is for one tree or roof, `WeatherAt(...).white` has the fresh snow too. A picture with one value for each 250 m can better store `SnowFrom` than the snow itself, and compare it with the height of each point: `(z - from) / SnowRange()`, from -0.35 (none) to 0.35 (white), and add its own patches. The rules ask `InSnow`, the mean of the year.
- An industry without transport makes no sound.

Not made: animals, people in the streets, and small additions such as ivy and benches. They are a picture only, and `Building::seed` is there for them. All 76 files with sounds are made by `Sound/make_sounds.py`; see `Sound/README.md`. The game plays a file at a speed that follows `Voice::speed`: for an engine from 1, standing, to 3, at its top speed.

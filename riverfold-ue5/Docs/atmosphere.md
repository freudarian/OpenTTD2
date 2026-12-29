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
- **Where the files are:** `Sound/recorded/*.ogg`, 64 real recordings; `Sound/calculated/*.ogg`, the 13 others, made by `Sound/make_sounds.py`. A recording goes before a calculated file with the same name. The whole pack as WAV is in the project files, `riverfold-sounds/pack`.
- **Credits:** the recordings under CC BY must be named in the game. Show the table of `Sound/CREDITS.md` in the credits, with title, author, license and link, and the line above it that says what was changed.
- **Files:** `SpecOf(sound).name` is the name in a pack: `steam`, `squeal`, `churchbell`. A pack of a player only holds what it replaces. Volumes for `SoundGroup`, and one for music.
- **Music:** `NextPiece` chooses by year and darkness, plays everything once before it repeats, or follows an own list. The pieces must be made for Riverfold, or be under CC0 or CC BY with credit.

## Choices

- The voice of a train follows from its data, so an add-on needs no field for it: with wires it is electric; one cab and built before 1960 is steam; the rest is diesel. Ships from before 1920 are steamers. Aircraft above 600 km/h on paper are jets.
- It rains more in the mild climate, snows in the north, and is dry in deserts. In the south there is no snow.
- **Where snow lies.** One answer for everything: `MapPlan::SnowFrom` is the height where it begins, with a soft bend over a kilometre and more. In the north it goes up in the summer and down in the winter. In the depth of the winter low land is white as well; `SkyChoices::low_snow = false` leaves that out. Fresh snow of a shower lies on top, and melts. `SnowOn(map, p, season, choices)` is for one tree or roof, `WeatherAt(...).white` has the fresh snow too. A picture with one value for each 250 m can better store `SnowFrom` than the snow itself, and compare it with the height of each point: `(z - from) / SnowRange()`, from -0.35 (none) to 0.35 (white), and add its own patches. The rules ask `InSnow`, the mean of the year.
- An industry without transport makes no sound.

Not made: animals, people in the streets, and small additions such as ivy and benches. They are a picture only, and `Building::seed` is there for them. Music. All 76 files with sounds are made by `Sound/make_sounds.py`; see `Sound/README.md`. The game plays a file at a speed that follows `Voice::speed`: for an engine from 1, standing, to 3, at its top speed.

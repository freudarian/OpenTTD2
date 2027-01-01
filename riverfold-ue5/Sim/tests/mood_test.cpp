// Riverfold: tests of light, weather, seasons and music. Sounds of a real railway: rail_test sound.
#include "common.h"
#include "rv/sound.h"
#include "rv/tuning.h"
#include <set>

static std::shared_ptr<const MapPlan> NewMap(uint32_t seed, Climate climate)
{
	MapChoices c;
	c.seed = seed; c.width = c.depth = 8; c.climate = climate;
	return MapPlan::Make(c, Threads);
}

static void TestLight()
{
	Check(std::abs(HourAt(0) - 9) < 1e-9, "a new game begins at nine in the morning", HourAt(0));
	double longest = 0, night = 0, jump = 0;
	Daylight before = DaylightAt(0);
	const double day = tune::LIGHT_DAY * 60;
	for (double s = 1; s < 3 * day; s += 1) {
		const Daylight d = DaylightAt(s);
		jump = std::max({jump, std::abs(d.day - before.day), std::abs(d.sun.z - before.sun.z), std::abs(d.glow - before.glow)});
		longest = std::max(longest, std::abs(std::sqrt(d.sun.x * d.sun.x + d.sun.y * d.sun.y + d.sun.z * d.sun.z) - 1));
		night += d.day < 0.1;
		before = d;
	}
	Check(jump < 0.03, "the light never jumps: most in one second", jump);
	int wrong = 0;
	for (int i = 0; i < 1440; i++) if (const Daylight d = DaylightAt(i); d.sun.z > 0.05) wrong += d.hour < 11 ? d.sun.x * EAST <= 0 : d.hour > 15 ? d.sun.x * EAST >= 0 : false;
	Check(wrong == 0 && EAST < 0, "the sun rises in the east, where x is small", wrong);
	Check(longest < 1e-9, "the direction to the sun has length 1", longest);
	Check(night / (3 * day) > 0.12 && night / (3 * day) < 0.3, "part of the day that is dark", night / (3 * day));
	Check(day > 900, "a day takes longer than a year of the calendar, so it feels calm", day / 900);
	SkyChoices bright; bright.night = false;
	double darkest = 1, last = HourAt(0, bright), leap = 0;
	for (double s = 0; s < 2 * day; s += 1) { darkest = std::min(darkest, DaylightAt(s, bright).day); const double h = HourAt(s, bright); leap = std::max(leap, std::abs(h - last)); last = h; }
	Check(darkest > 0.99 && leap < 0.05, "without nights it is always day, and the sun doesn't jump", darkest);
	SkyChoices dusk; dusk.hold = 20;
	Check(HourAt(5, dusk) == 20 && HourAt(5000, dusk) == 20 && DaylightAt(77, dusk).glow > 0.3, "a favourite time stands still, with warm light", DaylightAt(77, dusk).glow);
}

static void TestWeather()
{
	for (Climate climate : {Climate::Mild, Climate::North, Climate::South, Climate::Toy}) {
		const auto map = NewMap(7, climate);
		double rain = 0, snow = 0, sun = 0, jump = 0, mist = 0, thunder = 0, shine = 0, white = 0;
		int n = 0;
		SkyChoices fine; fine.always_fine = true;
		bool good = true, calm = true;
		for (int place = 0; place < 3; place++) {
			const Vec2 p{place * 1900.0 - 1900, 700.0 - 800 * place};
			Weather before;
			for (double s = 0; s < 16000; s += 4) {
				/* A year in 900 seconds. */
				const Season season = SeasonOf(int(std::fmod(s / 900 * 365, 365)), climate);
				const Weather w = WeatherAt(*map, p, s, season);
				if (s > 0 && s / 900 - std::floor(s / 900) > 0.01) jump = std::max({jump, std::abs(w.rain - before.rain), std::abs(w.clouds - before.clouds), std::abs(w.wet - before.wet) / 2, std::abs(w.wind.Length() - before.wind.Length()) / 10});
				for (double v : {w.clouds, w.rain, w.snow, w.thunder, w.mist, w.wet, w.white, w.dust}) good &= v >= 0 && v <= 1;
				rain += w.rain > 0.05; snow += w.snow > 0.05; sun += w.clouds < 0.35; mist += w.mist > 0.4; thunder += w.thunder > 0.2; shine += w.wet > 0.3 && w.rain < 0.02; white += w.white > 0.5; n++;
				const Weather f = WeatherAt(*map, p, s, season, fine);
				calm &= f.rain == 0 && f.snow == 0 && f.thunder == 0 && f.clouds <= 0.3 && f.wet == 0;
				before = w;
			}
		}
		std::printf("  climate %d: rain %.0f%%, snow %.0f%%, sun %.0f%%, mist %.0f%%, thunder %.1f%%, wet after rain %.0f%%, white %.0f%%\n", int(climate), rain * 100 / n, snow * 100 / n, sun * 100 / n, mist * 100 / n, thunder * 100 / n, shine * 100 / n, white * 100 / n);
		Check(good && calm, "all parts lie between 0 and 1, and always fine is always fine");
		Check(jump < 0.3, "weather comes and goes slowly: most in four seconds", jump);
		Check(rain + snow > 0.02 * n && rain + snow < 0.4 * n && sun > 0.2 * n, "both sun and rain");
		if (climate == Climate::Mild) Check(shine > 0.02 * n && mist > 0.01 * n, "streets still shine after the rain, and there is mist on some mornings", shine / n);
		if (climate == Climate::North) Check(snow > 0.02 * n, "snow in the north");
		if (climate == Climate::South) Check(snow == 0, "no snow in the south");
	}
	/* In a mild winter snow falls over the whole region: hills first, the coast last, slowly, and not in all of the winter. */
	{
		double most = 0, white = 0, all = 0, upside = 0, leap = 0, wide = 0;
		for (uint32_t seed : {1u, 7u, 21u}) {
			const auto map = NewMap(seed, Climate::Mild);
			std::vector<Vec2> low, high;
			for (int i = 0; i < 400; i++) {
				const Vec2 q{Hash01(i, 1, 5) * 7000 - 3500, Hash01(i, 2, 5) * 7000 - 3500};
				const double h = map->Height(q.x, q.y);
				if (map->Water(q.x, q.y) > -1e8) continue;
				if (h > 4 && h < 0.2 * map->Highest() && low.size() < 12) low.push_back(q);
				if (h > 0.6 * map->Highest() && high.size() < 12) high.push_back(q);
			}
			std::vector<double> was(low.size(), -1);
			for (double s = 750; s < 5400; s += 3) {
				const double part = std::fmod(s, 900);
				if (part > 200 && part < 750) { std::fill(was.begin(), was.end(), -1); continue; }
				const Season season = SeasonOf(int(part / 900 * 365), Climate::Mild);
				double here = 0, there = 0;
				for (size_t k = 0; k < low.size(); k++) { const double v = WeatherAt(*map, low[k], s, season).white; if (was[k] >= 0) leap = std::max(leap, std::abs(v - was[k])); was[k] = v; here += v / double(low.size()); }
				for (Vec2 q : high) there += WeatherAt(*map, q, s, season).white / double(high.size());
				if (!high.empty()) upside = std::max(upside, here - there);
				most = std::max(most, here); white += here; all++;
				if (here > 0.95) wide++;
			}
		}
		Check(most > 0.99 && wide > 10, "in a mild winter all the land becomes white", wide);
		Check(white / all > 0.1 && white / all < 0.5, "but not for the whole winter", white / all);
		Check(upside < 0.1, "hills are never greener than the low land", upside);
		Check(leap < 0.5, "it comes and melts slowly: most in three seconds", leap);
	}
	/* The same on every computer, and in any order. */
	const auto map = NewMap(7, Climate::Mild);
	const Season summer = SeasonOf(190, Climate::Mild), winter = SeasonOf(10, Climate::Mild);
	const Weather a = WeatherAt(*map, {300, 400}, 5000, summer);
	WeatherAt(*map, {-900, 100}, 100, winter);
	const Weather b = WeatherAt(*map, {300, 400}, 5000, summer);
	Check(a.rain == b.rain && a.wind.x == b.wind.x && a.wet == b.wet, "it follows from place and time only");
	Check(summer.leaves == 1 && winter.leaves == 0 && summer.winter < -0.9 && winter.winter > 0.9 && SeasonOf(300, Climate::Mild).autumn > 0.5 && SeasonOf(118, Climate::Mild).bloom > 0.9, "trees follow the year");
	double early = 1, late = 0;
	for (uint32_t t = 0; t < 200; t++) { const double v = SeasonOfTree(SeasonOf(272, Climate::Mild), t).autumn; early = std::min(early, v); late = std::max(late, v); }
	Check(late - early > 0.5, "but not all on the same day", late - early);

	/* Lightning only in a storm, and the same when it is asked in pieces. */
	size_t all = 0, pieces = 0;
	for (int k = 0; k < 40; k++) { all += StrikesIn(*map, {0, 0}, 4000, k * 100, k * 100 + 100, summer).size(); for (int j = 0; j < 10; j++) pieces += StrikesIn(*map, {0, 0}, 4000, k * 100 + j * 10, k * 100 + j * 10 + 10, summer).size(); }
	Check(all > 0 && all == pieces, "flashes of lightning in an hour", double(all));
	const double begin = Now();
	double sum = 0;
	for (int k = 0; k < 2000; k++) sum += WeatherAt(*map, {k * 1.0, 0}, 5000 + k, summer).wet;
	Check((Now() - begin) / 2000 < 0.2, "milliseconds for one place", (Now() - begin) / 2000 + sum * 1e-12);
}

static void TestLamps()
{
	Building house, office;
	house.kind = BuildingKind::TownFlats; house.id = 5; house.seed = 99;
	office.kind = BuildingKind::Offices; office.id = 6; office.seed = 98;
	auto lit = [](const Building &b, double hour) {
		SkyChoices c; c.hold = hour;
		const double dark = Darkness(DaylightAt(0, c), {});
		int n = 0;
		for (uint32_t w = 0; w < 400; w++) n += WindowLit(b, w, hour, dark);
		return n / 4.0;
	};
	std::printf("  hour, homes, offices:");
	for (double h : {12.0, 18.0, 20.0, 20.5, 21.0, 22.0, 23.0, 1.0, 3.0, 5.0, 5.4}) std::printf(" %.1f %.0f %.0f |", h, lit(house, h), lit(office, h));
	std::printf("\n");
	Check(lit(house, 12) == 0 && lit(house, 21.4) > 50 && lit(house, 3) < 10, "homes: dark by day, light in the evening, asleep at night");
	Check(lit(house, 20.6) < lit(house, 21.2) && lit(house, 22) > lit(house, 23.5), "one after another");
	Check(lit(office, 21) < 30, "offices are left", lit(office, 21));
	int on = 0;
	for (uint32_t s = 0; s < 100; s++) on += LampOn(s, 0.62);
	Check(on > 20 && on < 80 && !LampOn(3, 0.1) && LampOn(3, 1), "lamps too", on);
	Weather storm; storm.clouds = 1; storm.rain = 1;
	SkyChoices noon; noon.hold = 12;
	Check(Darkness(DaylightAt(0, noon), storm) > 0.5, "in a heavy shower the first lamps go on at noon", Darkness(DaylightAt(0, noon), storm));
}

static void TestMusic()
{
	const std::vector<Piece> all{{"old", 0, 1930}, {"older", 0, 1920}, {"any"}, {"moon", 0, 9999, true}, {"new", 1960, 9999}, {"newer", 1950, 9999}};
	std::set<int> heard;
	int last = -1;
	bool twice = false;
	for (uint32_t k = 0; k < 30; k++) { const int n = NextPiece(all, {}, 1965, false, 8, k, last); twice |= n == last; last = n; heard.insert(n); }
	Check(heard == std::set<int>({2, 4, 5}) && !twice, "music fits the time, all of it has its turn, and never twice in a row");
	Check(NextPiece(all, {0}, 1965, false, 8, 3, 0) == 0 && NextPiece({}, {}, 1965, false, 8, 0, -1) == -1, "an own list, and no music at all");
	/* The songs of the game for some hours: nothing comes back soon, everything has its turn, and no jumps in loudness. */
	std::vector<Piece> songs;
	std::vector<double> lengths;
	bool credited = true;
	for (const Song &one : Songs()) { songs.push_back(one.Fits()); lengths.push_back(one.seconds); credited &= *one.title && *one.maker && std::string(one.license).find("CC") == 0 && one.seconds > 60; }
	Check(songs.size() == 12 && credited, "twelve songs, each with its maker and license", double(songs.size()));
	std::vector<std::vector<int>> orders;
	double jump = 0;
	size_t soonest = 99;
	std::set<int> all_heard;
	for (uint32_t s = 1; s <= 5; s++) {
		Jukebox box(s);
		std::vector<int> order;
		double before = 0;
		for (int k = 0; k < 6 * 3600 * 10; k++) {
			MusicWish wish; wish.dark = k / 6000 % 3 == 0; wish.hush = k % 9000 < 40;
			const Jukebox::Now now = box.Step(0.1, songs, lengths, wish);
			if (k % 20000 == 19999) box.Skip();
			if (now.begins) { for (size_t back = 1; back <= order.size(); back++) if (order[order.size() - back] == now.song) { soonest = std::min(soonest, back); break; } order.push_back(now.song); all_heard.insert(now.song); }
			jump = std::max(jump, std::abs(now.loud - before)); before = now.loud;
		}
		orders.push_back(order);
	}
	Check(soonest >= 8 && all_heard.size() == songs.size(), "at least seven others before a song comes again", double(soonest));
	Check(jump < 0.13, "soft fades, also for skip and hush", jump);
	Check(orders[0] != orders[1] && orders[1] != orders[2], "and each evening has another order");
	Jukebox off(3);
	MusicWish none; none.on = false;
	double loud = 0;
	for (int k = 0; k < 600; k++) { none.on = k < 200; loud = off.Step(0.1, songs, lengths, none).loud; }
	Check(loud == 0 && off.Step(0.1, {}, {}, MusicWish{}).song == -1, "silence when it is off, or when there are no songs");
	/* The buttons of the player. */
	{
		Jukebox box(5);
		MusicWish wish;
		auto run = [&](double seconds) { Jukebox::Now now; for (double t = 0; t < seconds; t += 0.05) now = box.Step(0.05, songs, lengths, wish); return now; };
		const int one = run(20).song;
		box.Skip(); const int two = run(20).song;
		box.Skip(); const int three = run(20).song;
		box.Back(); const Jukebox::Now again = run(3);
		box.Back(); const int before_that = run(3).song;
		box.Back(); const int first = run(3).song;
		box.Back(); const int still = run(20).song;
		Check(one != two && two != three && again.song == three && again.at < 3 && before_that == two && first == one && still == one, "back: the beginning of this song, then the one before");
		box.Skip(); const int forward = run(3).song;
		box.Skip(); const int forward2 = run(3).song;
		box.Skip(); const int fresh = run(3).song;
		Check(forward == two && forward2 == three && fresh != one && fresh != two && fresh != three, "and forward again");
		box.Back(); box.Back(); Check(run(3).song == two, "back twice at once");
		run(10);
		box.Pause(true); const Jukebox::Now held = run(2), later = run(900);
		Check(held.paused && held.loud == 0 && later.song == two && later.at == held.at, "pause holds the song where it is");
		box.Pause(false); const Jukebox::Now goes = run(2);
		Check(!goes.paused && goes.loud > 0.4 && std::abs(goes.at - held.at - 2) < 0.2, "and it goes on from there", goes.at - held.at);
		wish.mute = true; const Jukebox::Now mute = run(5);
		Check(mute.loud == 0 && !mute.paused && mute.song == two && mute.at > goes.at + 4.5, "mute: silent, and the song goes on");
		wish.mute = false; Check(std::abs(run(3).loud - 0.5) < 0.01, "with the same volume as before");
		box.Pause(true); run(1); box.Skip(); Check(!box.Paused() && run(5).loud > 0, "next goes on playing");
		bool clean = true;
		for (const Song &s : Songs()) { const std::string all = s.Name() + s.Artist(); clean &= !s.Name().empty() && !s.Artist().empty() && all.find_first_of("().:/") == std::string::npos && !std::isdigit(uint8_t(s.Name().back())); }
		Check(clean, "names of songs and artists without numbers behind them and addresses");
	}
	std::set<std::string> names;
	bool named = true;
	for (int s = 0; s < SOUNDS; s++) { const SoundSpec &spec = SpecOf(Sound(s)); named &= spec.name && spec.reach >= 1 && spec.goes_on == (s < int(Sound::ChurchBell) || s == int(Sound::Tyres) || s == int(Sound::Hooves)) && names.insert(spec.name).second; }
	Check(named, "every sound has its own name");
	Check(SoundOf(Line(Kind::Track, {0, 0}, {100, 0})) == Sound::LayTrack && SoundOf({1, Remove{0, 0}}) == Sound::Demolish && SoundOf({1, Settle{}}) == Sound::COUNT, "building has its sounds");
	/* Kinds of vehicles differ, and two of the same model a little. */
	std::set<std::string> files;
	std::set<double> tones;
	double low = 9, high = 0;
	auto hears = [&](Sound sound, const Timbre &a, const Timbre &b) { files.insert(FileOf(sound, a)); tones.insert(a.pitch); low = std::min({low, a.pitch, b.pitch}); high = std::max({high, a.pitch, b.pitch}); return a.kind == b.kind && a.pitch != b.pitch && std::abs(a.pitch - b.pitch) < 0.05 && a.start >= 0 && a.start < 1; };
	bool sisters = true;
	size_t models = 0;
	for (const TrainModel &m : TrainModels()) if (m.engine) { models++; sisters &= hears(VoiceOf(m), TimbreOf(m, 1), TimbreOf(m, 2)); hears(VoiceOf(m) == Sound::Steam ? Sound::Whistle : Sound::Horn, CallOf(m, 1), CallOf(m, 1)); }
	for (const RoadModel &m : RoadModels()) { models++; sisters &= hears(VoiceOf(m), TimbreOf(m, 1), TimbreOf(m, 2)); if (!m.tram) hears(Sound::RoadHorn, CallOf(m, 1), CallOf(m, 1)); }
	for (const ShipModel &m : ShipModels()) { models++; sisters &= hears(VoiceOf(m), TimbreOf(m, 1), TimbreOf(m, 2)); hears(Sound::ShipHorn, CallOf(m, 1), CallOf(m, 1)); }
	for (const PlaneModel &m : PlaneModels()) { models++; sisters &= hears(VoiceOf(m), TimbreOf(m, 1), TimbreOf(m, 2)); }
	Check(sisters && low > 0.85 && high < 1.15, "two of the same model differ a little", high - low);
	std::string all_files;
	size_t want = 0;
	for (Sound x : {Sound::Steam, Sound::Diesel, Sound::Electric, Sound::Monorail, Sound::Motor, Sound::Tram, Sound::SteamShip, Sound::MotorShip, Sound::Hovercraft, Sound::Propeller, Sound::Jet, Sound::Helicopter, Sound::Whistle, Sound::Horn, Sound::ShipHorn, Sound::RoadHorn}) want += size_t(SpecOf(x).kinds);
	for (const std::string &f : files) all_files += f + " ";
	std::printf("  %s\n", all_files.c_str());
	Check(files.size() == want, "each kind of engine and horn has a model that uses it, of " + std::to_string(want), double(files.size()));
	Check(tones.size() > models * 0.8, "and models have their own tone", double(tones.size()));
	/* Recordings are never played far from their own speed, and gears only go up while it drives faster. */
	double slowest = 9, fastest = 0, idle = 0, before = 0;
	int shifts = 0;
	for (int x = 0; x < SOUNDS; x++) for (int i = 0; i <= 200; i++) { Voice v; v.sound = Sound(x); v.speed = i / 200.0; v.effort = 1; slowest = std::min(slowest, RateOf(v)); fastest = std::max(fastest, RateOf(v)); if (v.sound == Sound::Motor) { if (!i) idle = RateOf(v); shifts += RateOf(v) < before - 0.05; before = RateOf(v); } }
	Check(slowest >= 0.84 && fastest < 1.5 && idle == 1 && shifts == 3, "sounds stay near the speed of their recording, and a bus has four gears", fastest);
	bool toys = true; // Wound up with a key, so no steam.
	for (const TrainModel &m : TrainModels()) if (m.engine && m.climates == 1 << int(Climate::Toy) && m.from >= 1900) toys &= VoiceOf(m) != Sound::Steam;
	Check(toys, "engines of the toy world with a key have no steam");
	std::string kinds;
	for (const TrainModel &m : TrainModels()) if (m.engine) kinds += std::string(m.name) + "=" + SpecOf(VoiceOf(m)).name + " ";
	for (const ShipModel &m : ShipModels()) kinds += std::string(m.name) + "=" + SpecOf(VoiceOf(m)).name + " ";
	for (const PlaneModel &m : PlaneModels()) kinds += std::string(m.name) + "=" + SpecOf(VoiceOf(m)).name + " ";
	std::printf("  %s\n", kinds.c_str());
}

int main(int argc, char **argv)
{
	const std::string part = argc > 1 ? argv[1] : "";
	if (part.empty() || part == "light") TestLight();
	if (part.empty() || part == "weather") TestWeather();
	if (part.empty() || part == "lamps") TestLamps();
	if (part.empty() || part == "music") TestMusic();
	std::printf("%d failed\n", failures);
	return failures != 0;
}

// Riverfold: changed land in a saved game. Only what differs from the map, in the steps that the land itself has.
#include "squeeze.h"
#include "rv/map.h"
#include "rv/terrain.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <memory>

namespace rv {

/** Numbers of which many are equal to the one before, or close to it. A row of equal ones is a 0 and how many more follow. */
template <class F> static void SaveRow(Saver &s, int count, const F &value)
{
	int64_t last = 0;
	for (int i = 0; i < count;) {
		int64_t now = value(i++), step = now - last;
		s.Number(step);
		last = now;
		if (step != 0) continue;
		const int first = i;
		while (i < count && value(i) == now) i++;
		s.Short(uint64_t(i - first));
	}
}

template <class F> static bool LoadRow(Loader &l, int count, const F &put)
{
	int64_t last = 0;
	for (int i = 0; i < count && l.Good();) {
		int64_t step = 0;
		l(step);
		last = int64_t(uint64_t(last) + uint64_t(step));
		if (!put(i++, last)) return false;
		if (step != 0) continue;
		uint64_t more = l.Short();
		if (more > uint64_t(count - i)) return false;
		for (; more > 0; more--) if (!put(i++, last)) return false;
	}
	return l.Good();
}

static void SaveWater(Saver &s, const LandTile &land)
{
	s.Short(land.water ? 1 : 0);
	if (land.water) SaveRow(s, TILE * TILE, [&](int i) { return int64_t(std::bit_cast<uint32_t>((*land.water)[size_t(i)])); });
}

static bool LoadWater(Loader &l, std::shared_ptr<const LandTile::Levels> &out)
{
	const uint64_t wet = l.Short();
	if (wet > 1) return false;
	if (wet == 0) return l.Good();
	auto water = std::make_shared<LandTile::Levels>();
	if (!LoadRow(l, TILE * TILE, [&](int i, int64_t v) {
		if (v < 0 || v > int64_t(UINT32_MAX)) return false;
		(*water)[size_t(i)] = std::bit_cast<float>(uint32_t(v));
		return bool(std::isfinite((*water)[size_t(i)]));
	})) return false;
	out = std::move(water);
	return true;
}

/* ---------------------------------------------------------------- Up to version 9: every number as it lay in memory */

static bool LoadOldTile(Loader &l, const MapPlan &map, int tile, LandWork &land)
{
	const LandRect r = TileRect(tile);
	std::array<float, TILE * TILE> made;
	map.Heights(r.x0, r.y0, TILE, made.data());
	bool ok = LoadRow(l, TILE * TILE, [&](int i, int64_t v) {
		if (v < -int64_t(UINT32_MAX) || v > int64_t(UINT32_MAX)) return false;
		int64_t bits = v + std::bit_cast<uint32_t>(made[size_t(i)]);
		if (bits < 0 || bits > int64_t(UINT32_MAX)) return false;
		land.height[size_t(i)] = std::bit_cast<float>(uint32_t(bits));
		return std::abs(land.height[size_t(i)]) < LandTile::HIGHEST; // Also false when it is no number.
	});
	if (!ok || !LoadRow(l, TILE * TILE, [&](int i, int64_t v) { land.keep[size_t(i)] = uint8_t(v); return v >= 0 && v <= 255; })) return false;
	return l.version < 2 ? l.Good() : LoadWater(l, land.water);
}

/* ---------------------------------------------------------------- From version 10 on */

/* Each number is guessed from the ones left of it and above it. The writer and the reader both do this, so only the difference is in the file. */

/** @param number number(situation, difference) writes the difference, or reads it and gives it back. @return False when a height is impossible. */
template <class F> static bool Heights(const std::array<int32_t, TILE * TILE> &map, std::array<int32_t, TILE * TILE> &land, bool writing, const F &number)
{
	std::array<std::array<int32_t, TILE + 2>, 2> with{}, own{}; // How wrong both ways to guess were, in this row and the one above it.
	for (int j = 0; j < TILE; j++) {
		auto &now_with = with[size_t(j & 1)], &now_own = own[size_t(j & 1)];
		const auto &up_with = with[size_t(~j & 1)], &up_own = own[size_t(~j & 1)];
		now_with.fill(0); now_own.fill(0);
		for (int i = 0; i < TILE; i++) {
			const size_t at = size_t(j * TILE + i);
			int32_t by_map = map[at], by_land = map[at];
			bool untouched = true;
			if (at > 0) {
				const size_t left = i ? at - 1 : at - TILE, up = j ? at - TILE : at - 1, both = i && j ? at - TILE - 1 : left;
				by_land = land[left] + land[up] - land[both];
				by_map = map[at] + by_land - (map[left] + map[up] - map[both]); // The change goes on as it was, on top of the map.
				untouched = land[left] == map[left] && land[up] == map[up] && land[both] == map[both];
			}
			const size_t k = size_t(i) + 1;
			const int64_t a = int64_t(std::abs(now_with[k - 1])) + std::abs(up_with[k]) + std::abs(up_with[k + 1]) + std::abs(up_with[k - 1]);
			const int64_t b = int64_t(std::abs(now_own[k - 1])) + std::abs(up_own[k]) + std::abs(up_own[k + 1]) + std::abs(up_own[k - 1]);
			const int32_t guess = a <= b ? by_map : by_land;
			const int situation = std::min(std::bit_width(uint64_t(std::min(a, b))), 18) * 2 + untouched;
			if (writing) number(situation, land[at] - guess);
			else {
				const int64_t v = int64_t(guess) + number(situation, 0);
				if (std::abs(v) > LandTile::HIGHEST * LandTile::STEPS) return false;
				land[at] = int32_t(v);
			}
			now_with[k] = land[at] - by_map;
			now_own[k] = land[at] - by_land;
		}
	}
	return true;
}

template <class F> static bool Keeps(std::array<uint8_t, TILE * TILE> &keep, bool writing, const F &number)
{
	std::array<std::array<int, TILE + 1>, 2> wrong{};
	for (int j = 0; j < TILE; j++) for (int i = 0; i < TILE; i++) {
		const size_t at = size_t(j * TILE + i);
		int left = 0, up = 0, both = 0;
		if (at > 0) { left = keep[i ? at - 1 : at - TILE]; up = keep[j ? at - TILE : at - 1]; both = i && j ? keep[at - TILE - 1] : left; }
		const int guess = std::clamp(left + up - both, 0, 255), apart = std::max({left, up, both}) - std::min({left, up, both});
		auto &now = wrong[size_t(j & 1)];
		if (i == 0) now[0] = 0;
		const int kind = apart ? 2 + std::bit_width(unsigned(apart)) : left == 0 ? 0 : left == 255 ? 1 : 2;
		const int situation = kind * 2 + (std::abs(now[size_t(i)]) + std::abs(wrong[size_t(~j & 1)][size_t(i) + 1]) > 2);
		if (writing) number(situation, keep[at] - guess);
		else {
			const int v = guess + number(situation, 0);
			if (v < 0 || v > 255) return false;
			keep[at] = uint8_t(v);
		}
		now[size_t(i) + 1] = keep[at] - guess;
	}
	return true;
}
struct LandNumbers { Numbers<38> heights; Numbers<24> keeps; };

static void MapSteps(const MapPlan &map, int tile, std::array<int32_t, TILE * TILE> &out)
{
	const LandRect r = TileRect(tile);
	std::array<float, TILE * TILE> made;
	map.Heights(r.x0, r.y0, TILE, made.data());
	for (size_t i = 0; i < out.size(); i++) out[i] = LandTile::StepOf(made[i]);
}

void SaveLand(Saver &s, const MapPlan &map, const std::vector<std::pair<int, TilePtr>> &tiles, size_t first, size_t step)
{
	for (size_t i = first; i < tiles.size(); i += step) { s.Short(uint64_t(tiles[i].first) + 1); SaveWater(s, *tiles[i].second); }
	s.Short(0);
	if (first >= tiles.size()) return;
	Squeezer out(s.bytes);
	auto learned = std::make_unique<LandNumbers>();
	std::array<int32_t, TILE * TILE> made, land;
	std::array<uint8_t, TILE * TILE> keep;
	for (size_t i = first; i < tiles.size(); i += step) {
		MapSteps(map, tiles[i].first, made);
		for (int k = 0; k < TILE * TILE; k++) { land[size_t(k)] = tiles[i].second->Step(k); keep[size_t(k)] = tiles[i].second->Keep(k); }
		Heights(made, land, true, [&](int situation, int32_t v) { learned->heights.Write(out, situation, v); return 0; });
		const bool any = !tiles[i].second->Free();
		out.Plain(any, 1);
		if (any) Keeps(keep, true, [&](int situation, int32_t v) { learned->keeps.Write(out, situation, v); return 0; });
	}
	out.End();
}

bool LoadLand(Loader &l, const MapPlan &map, std::vector<std::pair<int, TilePtr>> &tiles, LandRoom &room)
{
	std::vector<std::pair<int, std::shared_ptr<const LandTile::Levels>>> all;
	LandWork work;
	for (uint64_t tile; (tile = l.Short()) != 0;) {
		if (tile > uint64_t(TILE_COUNT) * TILE_COUNT || room.taken[size_t(tile - 1)].exchange(1)) return false;
		const LandRect r = TileRect(int(tile - 1));
		constexpr double BESIDE = 1024; // Metres outside the map that a change can still reach.
		if (r.x0 > map.Half().x + BESIDE || r.y0 > map.Half().y + BESIDE || r.x1 < -map.Half().x - BESIDE || r.y1 < -map.Half().y - BESIDE) return false;
		work.water = nullptr;
		if (l.version >= 10) { if (!LoadWater(l, work.water) || (work.water && --room.large < 0)) return false; all.push_back({int(tile - 1), work.water}); continue; }
		if (!LoadOldTile(l, map, int(tile - 1), work) || (work.water && --room.large < 0)) return false;
		tiles.push_back({int(tile - 1), std::make_shared<LandTile>(work)});
		if (tiles.back().second->Wide() && --room.large < 0) return false;
	}
	if (all.empty() || !l.Good()) return l.Good() && l.AtEnd();
	Unsqueezer in(l.Rest(), l.Rest() + l.Left());
	auto learned = std::make_unique<LandNumbers>();
	std::array<int32_t, TILE * TILE> made, land;
	for (auto &[tile, water] : all) {
		MapSteps(map, tile, made);
		if (!Heights(made, land, false, [&](int situation, int32_t) { return learned->heights.Read(in, situation); })) return false;
		for (size_t i = 0; i < land.size(); i++) work.height[i] = float(land[i]) * (1.0f / LandTile::STEPS);
		work.keep.fill(0);
		if (in.Plain(1) && !Keeps(work.keep, false, [&](int situation, int32_t) { return learned->keeps.Read(in, situation); })) return false;
		work.water = std::move(water);
		if (in.Beyond()) return false;
		tiles.push_back({tile, std::make_shared<LandTile>(work)});
		if (tiles.back().second->Wide() && --room.large < 0) return false;
	}
	return in.AtEnd();
}

} // namespace rv

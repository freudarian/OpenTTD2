// Riverfold: names for towns. The made-up ones come from our own syllables, the real ones from GeoNames.
#include "rv/addon.h"
#include "rv/map.h"
#include "rv/safe.h"
#include <cstdlib>
#include <set>
#include <string_view>

namespace rv {

static const NameParts &PartsOf(NameStyle style)
{
	if (style > NameStyle::COUNT && Known(style)) return Goods().names[size_t(style) - size_t(NameStyle::COUNT) - 1];
	static const NameParts ALL[] = {
		{"", {"Ash", "Oak", "Alder", "Bram", "Whit", "Black", "Red", "Win", "Hart", "Fox", "Mill", "Stan", "Thorn", "Wether", "Hazel", "King", "Nor", "Sut", "Wes", "Eas", "Lang", "Kirk", "Raven", "Elm", "Corn", "Dun", "Farn", "Holl", "Marl", "Rook", "Swan", "Tad", "Wick", "Cold", "Bright", "Barrow"},
			{"ton", "ham", "ley", "wick", "field", "worth", "by", "stead", "croft", "bury", "well", "den", "cote", "thorpe"}, {"ford", "bridge", "brook", "weir", "water"}, {"haven", "mouth", "port", "sea", "ness"}, {"hill", "ridge", "crag", "down", "fell"}, {"Upper ", "Little ", "Great ", "Old ", "Long "}},
		{"", {"Berk", "Eik", "Els", "Hazel", "Linde", "Water", "Mole", "Oud", "Nieuw", "Zand", "Veen", "Broek", "Kerk", "Gras", "Riet", "Wilgen", "Vogel", "Roden", "Hoog", "Lage", "Ooster", "Wester", "Noorder", "Zuider", "Korten", "Heide", "Zwane", "Bever", "Doorn", "Lang"},
			{"dorp", "veld", "huizen", "hoven", "woude", "loo", "rode", "drecht", "horst", "wijk", "beek", "lo", "laar"}, {"brug", "voort", "sluis", "dam", "kade"}, {"haven", "zee", "duin", "strand"}, {"berg", "heuvel", "top"}, {"Oud ", "Nieuw ", "Klein ", "Groot "}},
		{"", {"Birken", "Eichen", "Linden", "Tannen", "Stein", "Gold", "Silber", "Hirsch", "Wolfs", "Hasel", "Klein", "Neu", "Alt", "Ober", "Unter", "Kirch", "Schwarz", "Weiss", "Rosen", "Falken", "Auer", "Grün", "Buchen", "Erlen", "Mühl", "Reh"},
			{"dorf", "heim", "hausen", "feld", "wald", "stadt", "rode", "ingen", "weiler", "hagen", "kirchen"}, {"furt", "brück", "bach", "au"}, {"hafen", "münde", "strand"}, {"berg", "stein", "höhe", "fels"}, {"Bad ", "Alt ", "Neu "}},
		{"", {"Mont", "Beau", "Clair", "Haute", "Belle", "Ville", "Roche", "Font", "Champ", "Val", "Bois", "Pont", "Neuf", "Grand", "Saint-Au", "Mar", "Char", "Ver", "Cour", "Lan", "Mou", "Per"},
			{"ville", "court", "champ", "ières", "igny", "ac", "enay", "bourg", "mont", "lieu", "oise"}, {"-sur-Rive", "gué", "pont", "eau"}, {"-sur-Mer", "port", "-la-Plage"}, {"roc", "mont", "-le-Haut"}, {"La ", "Le ", "Petit-", "Vieux-"}},
		{"", {"Berg", "Skog", "Fjell", "Lille", "Stor", "Nord", "Sør", "Øst", "Vest", "Elg", "Ulv", "Furu", "Gran", "Bjørk", "Hav", "Sol", "Snø", "Is", "Lang", "Stein", "Ørn", "Tor", "Frø", "Kvit"},
			{"by", "stad", "heim", "vik", "dal", "rud", "sund", "torp", "mark", "lund", "voll"}, {"elv", "bru", "foss", "å"}, {"havn", "vik", "nes", "strand"}, {"fjell", "ås", "haug", "berg"}, {"Gamle ", "Nye ", "Øvre ", "Nedre "}},
		{"", {"Alta", "Buena", "Casta", "Monte", "Villa", "Oli", "Sierra", "Roble", "Fuente", "Campo", "Ala", "Mira", "Torre", "Palo", "Agua", "Peña", "Valde", "Santa ", "Rosa", "Lagu"},
			{"villa", "nar", "mora", "flor", "sol", "bosque", "real", "seca", "verde", "linda", "nueva"}, {" del Río", "puente", "vado"}, {" del Mar", "puerto", "playa"}, {" del Monte", "cumbre", "alta"}, {"Vieja ", "Nueva ", "San ", "Los "}},
		{"", {"Pim", "Bub", "Zur", "Lolli", "Tik", "Snor", "Fizz", "Wob", "Marm", "Pep", "Kling", "Tum", "Dorr", "Glim", "Hop", "Zip", "Muf", "Bim"},
			{"pelo", "bel", "ville", "bury", "opolis", "ington", "dorp", "berry", "bam", "zel"}, {"splash", "drip", "bridge"}, {"wave", "shell", "port"}, {"bump", "peak", "top"}, {"New ", "Very ", "Big ", "Tiny "}},
	};
	return ALL[std::min(int(style), 6)];
}

static const char *const REAL[] = {
#include "place_names.inl"
};
static_assert(std::size(REAL) == size_t(NameStyle::COUNT) - size_t(NameStyle::England));

/** The name of a real place, or nothing when all are used. */
static std::string PlaceName(NameStyle style, bool river, bool coast, bool hill, bool city, Random &random, const std::vector<std::string> &used)
{
	const std::set<std::string_view> gone(used.begin(), used.end());
	const uint32_t luck = random.Below(100);
	const char want = city ? '*' : coast && luck < 55 ? '~' : river && luck < 50 ? '=' : hill && luck < 60 ? '^' : 0;
	/* Those that say what is there, those that say nothing, and then all others. */
	std::vector<std::string_view> fits, plain, other;
	for (std::string_view all = REAL[size_t(style) - size_t(NameStyle::England)]; !all.empty();) {
		const size_t end = all.find('|');
		std::string_view name = all.substr(0, end);
		all.remove_prefix(end + 1);
		const char sign = std::string_view("*~=^").find(name[0]) == std::string_view::npos ? 0 : name[0];
		if (sign) name.remove_prefix(1);
		if (!gone.count(name)) (sign == want && want ? fits : sign ? other : plain).push_back(name);
	}
	const std::vector<std::string_view> &from = !fits.empty() ? fits : !plain.empty() ? plain : other;
	return from.empty() ? "" : std::string(from[random.Below(uint32_t(from.size()))]);
}

std::string TownName(NameStyle style, bool river, bool coast, bool hill, bool city, Random &random, const std::vector<std::string> &used)
{
	if (style >= NameStyle::England && style < NameStyle::COUNT) {
		std::string name = PlaceName(style, river, coast, hill, city, random, used);
		/* Wales and Catalonia have too few for a full map: England and Spain stand before them. */
		if (name.empty() && style > NameStyle::England) name = PlaceName(NameStyle(int(style) - 1), river, coast, hill, city, random, used);
		if (!name.empty()) return name;
		style = NameStyle::English;
	}
	const NameParts &p = PartsOf(style);
	auto one = [&](const std::vector<const char *> &list) { return std::string(list[random.Below(uint32_t(list.size()))]); };
	std::string name;
	for (int tries = 0; tries < 400; tries++) {
		name = one(p.first);
		/* The place shows in about half of the names. */
		uint32_t luck = random.Below(100);
		std::string end = one(coast && luck < 55 ? p.coast : river && luck < 50 ? p.river : hill && luck < 60 ? p.hill : p.last);
		/* No letter three times, and no double hyphen. */
		if (name.size() > 1 && name.back() == end[0] && name[name.size() - 2] == end[0]) continue;
		if (end[0] == '-' && name.find('-') != std::string::npos) continue;
		name += end;
		if ((tries > 20 || random.Below(100) < 7) && !p.before.empty()) name = one(p.before) + name;
		if (std::find(used.begin(), used.end(), name) == used.end()) return name;
	}
	for (int n = 2;; n++) { std::string next = name + " " + std::to_string(n); if (std::find(used.begin(), used.end(), next) == used.end()) return next; }
}

bool ReadTowns(const std::string &text, std::vector<TownWish> &out, int &wrong_line)
{
	std::vector<TownWish> read;
	size_t at = 0;
	for (wrong_line = 1; at < text.size(); wrong_line++) {
		size_t end = std::min(text.find('\n', at), text.size());
		std::string line = rv::Cut(text, at, end - at);
		at = end + 1;
		while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
		if (line.empty() || line[0] == '#') continue;
		TownWish wish;
		int32_t *into[] = {&wish.x, &wish.y, &wish.people};
		size_t comma = line.find(',');
		if (comma == std::string::npos || comma > 60) return false;
		wish.name = line.substr(0, comma);
		for (int k = 0; k < 3; k++) {
			if (comma == std::string::npos) { if (k == 2) break; return false; }
			const char *from = line.c_str() + comma + 1;
			char *stop = nullptr;
			long v = std::strtol(from, &stop, 10);
			while (*stop == ' ') stop++;
			if (stop == from || (*stop != ',' && *stop != 0) || v < -10000000 || v > 10000000) return false;
			*into[k] = int32_t(v);
			comma = line.find(',', comma + 1);
		}
		read.push_back(std::move(wish));
		if (read.size() > 2000) return false;
	}
	out = std::move(read);
	wrong_line = 0;
	return true;
}

} // namespace rv

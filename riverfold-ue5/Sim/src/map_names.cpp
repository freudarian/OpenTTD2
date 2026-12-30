// Riverfold: names for towns. All lists are our own.
#include "rv/addon.h"
#include "rv/map.h"
#include "rv/safe.h"
#include <cstdlib>
#include <set>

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

std::string TownName(NameStyle style, bool river, bool coast, bool hill, Random &random, const std::vector<std::string> &used)
{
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

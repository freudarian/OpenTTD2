// Riverfold: for makers of add-ons. Reads one or more, says what is wrong and in which line, and what they bring.
//   rv_addon addon.txt [more.txt ...]
//   rv_addon show train kestrel [addon.txt ...]      all about one thing, in the words of an add-on
//   rv_addon list train [addon.txt ...]              all keys of a kind
#include "rv/addon.h"
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>

using namespace rv;

int main(int count, char **args)
{
	if (count < 2) { std::printf("rv_addon addon.txt ...\nrv_addon show KIND KEY [addon.txt ...]\nrv_addon list KIND [addon.txt ...]\n"); return 2; }
	const bool show = !std::strcmp(args[1], "show") && count > 3, list = !std::strcmp(args[1], "list") && count > 2;
	std::vector<UsedAddOn> used;
	for (int i = show ? 4 : list ? 3 : 1; i < count; i++) {
		std::ifstream in(args[i], std::ios::binary);
		if (!in) { std::printf("%s cannot be opened.\n", args[i]); return 2; }
		std::stringstream all;
		all << in.rdbuf();
		used.push_back({all.str(), {}});
	}
	std::vector<AddOnProblem> problems;
	const std::unique_ptr<Catalog> all = MakeCatalog(used, problems);
	for (const AddOnProblem &p : problems) std::printf("%s, line %d: %s\n", p.addon.empty() ? "?" : p.addon.c_str(), p.line, p.text.c_str());
	if (!all) return 1;
	if (show || list) {
		for (int k = 0; k < int(Good::COUNT); k++) if (!std::strcmp(args[2], WordOf(Good(k)))) {
			if (list) { for (const Origin &o : all->from[size_t(k)]) if (!o.key.empty()) std::printf("%s\n", o.key.c_str()); return 0; }
			const std::string text = all->Describe(Good(k), all->Find(Good(k), args[3]));
			std::printf("%s", text.empty() ? "There is nothing with this key.\n" : text.c_str());
			return text.empty();
		}
		std::printf("There are: train, road, ship, aircraft, house, industry, cargo and names.\n");
		return 2;
	}
	for (size_t i = 0; i < all->addons.size(); i++) {
		const AddOn &a = all->addons[i];
		std::printf("%s, version %d, by %s (%s)\n", a.name.c_str(), a.version, a.maker.c_str(), a.license.c_str());
		for (const AddOn::Option &o : a.options) std::printf("  setting %s: %s, %d to %d, normally %d\n", o.key.c_str(), o.name.c_str(), o.least, o.most, o.normal);
		for (int k = 0; k < int(Good::COUNT); k++) for (const Origin &o : all->from[size_t(k)]) if (o.addon == int(i)) std::printf("  %s %s%s%s\n", WordOf(Good(k)), o.key.c_str(), o.picture.empty() ? "" : ", drawn as ", o.picture.c_str());
		for (const AddOn::File &f : a.files) std::printf("  file %s %s: %s\n", f.kind.c_str(), f.key.c_str(), f.path.c_str());
	}
	std::printf("Everything fits together.\n");
	return 0;
}

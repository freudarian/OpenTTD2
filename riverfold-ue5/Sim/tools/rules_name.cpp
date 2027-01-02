// Riverfold: writes the name of the rules into a header: rules_name SIM HEADER
// Programs can only play together when their rules are the same, and the game and the server are two programs. So the name is made from the text of the rules. What only tests ask stands in include/rv/test and doesn't count.
// Game/Source/Riverfold/Riverfold.Build.cs makes the same name for the game: change both together.
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

int main(int count, char **args)
{
	namespace fs = std::filesystem;
	if (count != 3) { std::puts("rules_name SIM HEADER"); return 2; }
	uint64_t sum = 14695981039346656037ull;
	auto add = [&](const std::string &text) { for (char c : text) if (c != '\r') sum = (sum ^ static_cast<unsigned char>(c)) * 1099511628211ull; }; // Git may write other ends of lines on Windows.
	int files = 0;
	for (const char *folder : {"include/rv", "src"}) {
		std::vector<std::string> names;
		for (const auto &f : fs::directory_iterator(fs::path(args[1]) / folder)) if (const auto end = f.path().extension(); end == ".h" || end == ".cpp") names.push_back(f.path().filename().string());
		std::sort(names.begin(), names.end());
		for (const std::string &name : names) {
			std::ifstream in(fs::path(args[1]) / folder / name, std::ios::binary);
			const std::string text((std::istreambuf_iterator<char>(in)), {});
			if (!in) { std::printf("cannot read %s\n", name.c_str()); return 1; }
			add(name); add(text); files++;
		}
	}
	char line[80];
	std::snprintf(line, sizeof line, "#define RV_RULES_NAME \"%016llx\"\n", static_cast<unsigned long long>(sum));
	std::string old;
	if (std::ifstream in(args[2], std::ios::binary); in) old.assign((std::istreambuf_iterator<char>(in)), {});
	if (old != line) { std::ofstream out(args[2], std::ios::binary); out << line; if (!out) return 1; } // The same: nothing has to be built again.
	std::printf("%d files: %s", files, line);
}

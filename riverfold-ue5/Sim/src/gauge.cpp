// Riverfold: the table of what each part of a step takes.
#include "rv/gauge.h"
#include <algorithm>
#include <cstdio>

namespace rv {

const char *NameOf(Gauge::Part part)
{
	static const char *names[size_t(Gauge::Part::COUNT)] = {"economy", "stations", "vehicles", "water and disasters", "story", "towns", "rivals", "woods and land"};
	return names[std::min(size_t(part), size_t(Gauge::Part::COUNT) - 1)];
}

std::string Gauge::Text() const
{
	std::string out;
	char line[128];
	const double n = double(std::max<int64_t>(this->steps, 1));
	auto add = [&](const char *name, const Took &t) { std::snprintf(line, sizeof line, "%-20s mean %8.3f ms, most %8.2f ms\n", name, t.sum / n, t.most); out += line; };
	std::snprintf(line, sizeof line, "%lld steps\n", (long long)this->steps);
	out += line;
	add("a whole step", this->whole);
	for (size_t i = 0; i < this->parts.size(); i++) add(NameOf(Part(i)), this->parts[i]);
	return out;
}

} // namespace rv

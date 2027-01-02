// Riverfold: one window follows the player.
#include "rvui/follow.h"
#include "rvui/tools.h"

namespace rvui {

bool Stands(Window w)
{
	switch (w) {
		case Window::View: case Window::Photo: case Window::SeeThrough: case Window::Music: case Window::Chat: case Window::Advice:
		case Window::Help: case Window::Lessons: case Window::Page: case Window::Speeds: case Window::Inspect: return true;
		default: return IsTool(w) || (w >= Window::RailBar && w <= Window::LandBar);
	}
}
bool Partners(Window a, Window b)
{
	auto are = [&](Window x, Window y) { return (a == x && b == y) || (a == y && b == x); };
	return are(Window::Fleet, Window::Groups) || are(Window::Shed, Window::Shop);
}

int Heir(const std::vector<Opened> &open, Window wanted, int from, bool menu)
{
	auto takes = [&](size_t i) { return open[i].free && (menu || (!Stands(open[i].window) && !Stands(wanted) && !Partners(open[i].window, wanted))); };
	if (from >= 0 && size_t(from) < open.size() && takes(size_t(from))) return from;
	for (size_t i = open.size(); i-- > 0;) if (takes(i)) return int(i);
	return -1;
}

static bool Same(const Ask &a, const Ask &b) { return a.window == b.window && a.about == b.about && (a.kind == b.kind || !a.about); } // Trains or buses in the list of vehicles are only another page.
void Trail::Leave(Step now, const Ask &next)
{
	if (now.ask.window == Window::None || Same(now.ask, next)) return;
	if (!this->steps.empty() && Same(this->steps.back().ask, next)) { this->steps.pop_back(); return; }
	this->steps.push_back(std::move(now));
	if (this->steps.size() > MOST) this->steps.erase(this->steps.begin());
}
std::optional<Trail::Step> Trail::Back()
{
	if (this->steps.empty()) return {};
	Step last = std::move(this->steps.back());
	this->steps.pop_back();
	return last;
}

} // namespace rvui

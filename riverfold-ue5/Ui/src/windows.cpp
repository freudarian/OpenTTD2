// Riverfold: all windows together. A new group of windows adds one line to Lists().
#include "rvui/bars.h"
#include "rvui/map.h"
#include "rvui/places.h"
#include "rvui/camera.h"
#include "rvui/company.h"
#include "rvui/tools.h"
#include "rvui/follow.h"
#include "rvui/game.h"
#include "rvui/help.h"
#include "rvui/keys.h"
#include "rvui/makers.h"
#include "rvui/music.h"
#include "rvui/notes.h"
#include "rvui/style.h"
#include "rvui/vehicles.h"

namespace rvui {

static std::vector<const std::vector<Maker> *> Lists()
{
	return {
		&VehicleWindows(),
		&MapWindows(),
		&PlaceWindows(),
		&CompanyWindows(),
		&ToolWindows(),
		&BarWindows(),
		&GameWindows(),
		&MusicWindows(),
		&KeyWindows(),
		&HelpWindows(),
		&CameraWindows(),
		&NoteWindows(),
		&MakerWindows(),
	};
}
static const Maker *Of(Window window) { for (const auto *list : Lists()) for (const Maker &m : *list) if (m.window == window) return &m; return nullptr; }

Sheet Make(const rv::World &world, const Ask &ask)
{
	const Maker *m = Of(ask.window);
	Sheet s;
	/* The test region has no companies, so there is nothing to show. */
	if (m && world.Money()) s = m->make(world, ask); else s.gone = true;
	/* For makers: from any window to all that is known about its thing. */
	if (!s.gone && ask.window != Window::Inspect && Makers(ask)) if (const auto to = InspectorOf(world, ask)) {
		Part part;
		part.kind = Part::Kind::Buttons;
		part.buttons.push_back(Press(INSPECT, "Search", "Inspect", "All that the game knows about this, for makers", Go(*to)));
		s.parts.push_back(std::move(part));
	}
	s.pages = PagesOf(ask, s, false, &world);
	return Finish(std::move(s), ask);
}
Sheet Finish(Sheet s, const Ask &ask)
{
	if (const Topic page = TopicOf(ask); page != Topic::None) s.help = HelpOn(ask, page);
	if (ask.taste) Dress(*ask.taste, s);
	s.stamp = DigestOf(s);
	return s;
}
uint64_t Stamp(const rv::World &world, const Ask &ask) { return Make(world, ask).stamp; }
bool Slow(Window window) { const Maker *m = Of(window); return m && m->slow; }

} // namespace rvui

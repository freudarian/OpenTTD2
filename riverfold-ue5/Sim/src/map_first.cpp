// Riverfold: The River Bend, the first map.
#include "rv/map.h"

namespace rv {

FirstMap TheRiverBend()
{
	/* A river with a wide bend, wooded hills south of it and level fields in the north east. Found by looking at many maps. */
	FirstMap f;
	MapChoices &c = f.choices;
	c.seed = 15;
	c.width = c.depth = 32;
	c.sea = 20;
	c.sea_sides = MapChoices::EAST | MapChoices::SOUTH;
	f.town = {-227, 12277};
	f.farm = {481, 13250};
	f.mill = {-568, 11685};
	f.port = {11460, -8030};
	f.middle = {-50, 12350};
	auto whole = [](double v) { return int32_t(v); };
	c.town_wishes = {{"Alderbend", whole(f.town.x), whole(f.town.y), 1200}};
	c.site_wishes = {{Use::Farm, f.farm, 420}, {Use::Works, f.mill, 90}, {Use::Waterside, f.port, 120}};
	return f;
}

} // namespace rv

// Riverfold: the list of windows for vehicles.
#include "garage.h"

namespace rvui {

const std::vector<Maker> &VehicleWindows()
{
	static const std::vector<Maker> LIST = {
		{Window::Fleet, "Vehicles", MakeFleet, true},
	};
	return LIST;
}

} // namespace rvui

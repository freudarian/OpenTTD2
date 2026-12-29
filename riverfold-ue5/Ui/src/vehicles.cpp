// Riverfold: the list of windows for vehicles.
#include "garage.h"

namespace rvui {

const std::vector<Maker> &VehicleWindows()
{
	static const std::vector<Maker> LIST = {
		{Window::Fleet, "Vehicles", MakeFleet, true},
		{Window::Vehicle, "Vehicle", MakeVehicle},
		{Window::Shed, "Depot", MakeShed},
		{Window::Shop, "Buy", MakeShop},
		{Window::Groups, "Groups", MakeGroups},
		{Window::Replace, "Renewal", MakeReplace},
		{Window::Times, "Timetable", MakeTimes},
		{Window::Orders, "Orders", MakeOrders, true},
		{Window::Models, "Models", MakeModels},
	};
	return LIST;
}

} // namespace rvui

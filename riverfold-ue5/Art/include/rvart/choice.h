// Riverfold: a picture for each thing that a player chooses from: depots, stations, docks, airports, bridges, tracks, roads and signals.
// The pictures are files in Art/pictures/choices, drawn from the models by tools/choices.sh. See CHOICES.md.
#pragma once
#include <cstdint>
#include <string_view>

namespace rv::art {

#define RV_ART_CHOICES(X) \
	/* Railways */ X(TrackPlain) X(TrackElectric) X(TrackMonorail) X(TrackMaglev) \
	X(DepotTrain) X(DepotElectric) X(DepotMonorail) X(DepotMaglev) \
	X(StationHalt) X(StationVillage) X(StationTown) X(StationGlass) X(PlatformBeside) X(StationEntrance) X(WaypointRail) \
	X(ArmsPath) X(ArmsOneWay) X(ArmsBlock) X(ArmsEntrance) X(ArmsExit) X(ArmsCombined) \
	X(LampsPath) X(LampsOneWay) X(LampsBlock) X(LampsEntrance) X(LampsExit) X(LampsCombined) \
	/* Roads */ X(RoadStreet) X(RoadCountry) X(RoadAvenue) X(RoadHighway) X(RoadTramway) X(RoadFootpath) X(RoadCyclepath) X(RoadLane) \
	X(DepotRoad) X(BusStop) X(BusBay) X(BusYard) X(BusHall) X(TruckStop) X(TruckBay) X(TruckYard) X(TruckHall) X(WaypointRoad) \
	/* Trams */ X(DepotTram) X(TramStop) X(TramYard) X(TramHall) \
	/* Waterways */ X(Canal) X(Lock) X(Aqueduct) X(Shipyard) X(DockLanding) X(DockQuay) X(DockHarbour) X(Buoy) \
	/* Airports */ X(AirportGrass) X(AirportTown) X(AirportCity) X(AirportLarge) X(Heliport) X(HeliportHangar) X(RoofLanding) X(Hangar) X(AirportCommuter) X(AirportVast) \
	/* Bridges */ X(BridgeTimber) X(BridgeStone) X(BridgeIron) X(BridgeSteel) X(BridgeConcrete) X(BridgeSteelArch) X(BridgeHanging) X(BridgeCables) X(BridgeTube) X(BridgeOpening) X(Tunnel) \
	/* Pages of the help */ X(HelpSignals) X(HelpOrders) X(HelpIndustry) X(HelpTown) X(HelpTime) X(HelpTogether) X(HelpKeys) \
	/* Scenarios of the main menu, called after their keys in rv/tales.h */ X(TaleRiver) X(TaleIslands) X(TaleWinter) X(TalePass) X(TaleDesert)

enum class Choice : uint8_t {
#define RV_ART_CHOICE(name) name,
	RV_ART_CHOICES(RV_ART_CHOICE)
#undef RV_ART_CHOICE
	End
};
constexpr int CHOICES = static_cast<int>(Choice::End);
constexpr int CHOICE_WIDE = 360, CHOICE_HIGH = 270; ///< Pixels of each file.

/** As in the enum, and the name of the file without ".png". */
constexpr std::string_view NameOf(Choice choice)
{
	constexpr std::string_view ALL[] = {
#define RV_ART_CHOICE(name) #name,
		RV_ART_CHOICES(RV_ART_CHOICE)
#undef RV_ART_CHOICE
	};
	return ALL[static_cast<int>(choice)];
}
/** The one with this name, or End. */
constexpr Choice ChoiceOf(std::string_view name)
{
	int i = 0;
	while (i < CHOICES && NameOf(static_cast<Choice>(i)) != name) i++;
	return static_cast<Choice>(i);
}

} // namespace rv::art

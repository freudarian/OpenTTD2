// The rules, for use in Unreal. Unreal has macros with names such as PI, which must not reach them.
#pragma once
#include "CoreMinimal.h"
#pragma push_macro("PI")
#pragma push_macro("IN")
#pragma push_macro("OUT")
#undef PI
#undef IN
#undef OUT
#include "rv/surface.h"
#include "rv/world.h"
#pragma pop_macro("OUT")
#pragma pop_macro("IN")
#pragma pop_macro("PI")

/** What the picture and the windows need from one moment of the world. It never changes, so any thread can read it while the rules go on. */
struct FRvMoment
{
	rv::NetworkPtr Net;
	rv::HousesPtr Houses;                                    ///< Only in the test region. The others below only on a map.
	std::shared_ptr<const rv::MapPlan> Map;
	std::shared_ptr<const rv::Buildings> Homes;
	std::shared_ptr<const rv::Woods> Trees;
	std::shared_ptr<const rv::Surroundings> Around;
	std::shared_ptr<const std::vector<rv::TownSpot>> Towns;
	std::shared_ptr<const std::map<uint32_t, int>> Life;     ///< How busy each industry is.
	rv::SitesPtr Sites;
	rv::LayoutPtr Layout;
	std::vector<rv::Train> Trains;
	int32 Day = 0;                                           ///< Of the money clock.
	rv::Date Date;
	int64 Cash = 0, Loan = 0;                                ///< Cents.
	bool bUnlimited = false;                                 ///< The company may go below zero.
	std::string Company;
	rv::News News;                                           ///< The newest line for the player. Its id is 0 when there is none.
};

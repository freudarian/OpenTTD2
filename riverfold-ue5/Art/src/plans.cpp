#include "rvart/seat.h"
#include "rvart/harbour.h"
#include "rvart/street.h"
#include "rvart/soft.h"
#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

namespace rv::art {

using Kind = Slot::Kind;
using Roof = Volume::Roof;

V3 OpeningSize(Kind kind)
{
	switch (kind) {
		case Kind::Window: return {0, 1.0, 1.4};
		case Kind::Attic: return {0, .7, .8};
		case Kind::ShopWindow: return {0, 2.5, 2.0};
		case Kind::Door: return {0, 1.1, 2.25};
		case Kind::ArchWindow: return {0, 1.1, 2.7};
		case Kind::TallWindow: return {0, 1.4, 4.4};
		case Kind::Rose: return {0, 2.0, 2.0};
		case Kind::GreatDoor: return {0, 2.0, 3.1};
		case Kind::BarnDoor: return {0, 3.0, 3.2};
		case Kind::CoachGate: return {0, 3.0, 3.2};
		case Kind::Louvre: return {0, 1.0, 2.0};
		case Kind::HayDoor: return {0, 1.2, 1.4};
		case Kind::WideWindow: return {0, 1.5, 2.0};
		default: return {};
	}
}

V3 Plan::Low() const
{
	V3 v{1e9, 1e9, 1e9};
	for (const Volume &q : this->volumes) v = {std::min(v.x, q.x0), std::min(v.y, q.y0), std::min(v.z, q.z0)};
	return v;
}

V3 Plan::High() const
{
	V3 v{-1e9, -1e9, -1e9};
	for (const Volume &q : this->volumes) v = {std::max(v.x, q.x1), std::max(v.y, q.y1), std::max(v.z, q.z1)};
	return v;
}

namespace {

/** Adds openings to one side of a volume. `along` counts from the middle of that side, counterclockwise around the house seen from above. */
void Openings(Plan &plan, int volume, int side, int floor, Kind kind, double z, std::initializer_list<double> along)
{
	const Volume &v = plan.volumes[volume];
	const V3 mid{(v.x0 + v.x1) / 2, (v.y0 + v.y1) / 2, 0};
	for (double s : along) {
		Slot slot{kind, {}, side * Pi / 2, floor, volume, side};
		switch (side) {
			case 0: slot.at = {v.x1, mid.y + s, z}; break;
			case 1: slot.at = {mid.x - s, v.y1, z}; break;
			case 2: slot.at = {v.x0, mid.y - s, z}; break;
			default: slot.at = {mid.x + s, v.y0, z}; break;
		}
		plan.slots.push_back(slot);
	}
}

/** On a roof, at a height above the walls. */
void OnRoof(Plan &plan, int volume, Kind kind, V3 at, double yaw) { plan.slots.push_back({kind, at, yaw, 9, volume, 0}); }

std::vector<Plan> MakePlans()
{
	std::vector<Plan> all(BODIES);
	{
		Plan &p = all[static_cast<int>(Body::Gable)];
		p.volumes = {{-4.2, 4.0, -3.0, 3.0, 0, 2.95}, {-4.2, 4.4, -3.0, 3.0, 2.95, 5.6, Roof::AlongX, 1.22}};
		Openings(p, 0, 0, 0, Kind::Door, .12, {-1.75});
		Openings(p, 0, 0, 0, Kind::Window, 1.0, {.15, 1.75});
		Openings(p, 1, 0, 1, Kind::Window, 3.75, {-1.75, 0, 1.75});
		Openings(p, 1, 0, 2, Kind::Attic, 6.6, {0});
		for (int side : {1, 3}) {
			Openings(p, 0, side, 0, Kind::Window, 1.0, {-2.1, 1.6});
			Openings(p, 1, side, 1, Kind::Window, 3.75, {-2.3, 0, 2.3});
		}
		Openings(p, 0, 2, 0, Kind::Window, 1.0, {-1.5, 1.5});
		Openings(p, 1, 2, 1, Kind::Window, 3.75, {-1.5, 1.5});
		OnRoof(p, 1, Kind::Chimney, {-1.6, .75, 5.6 + 2.25 * 1.22}, 0);
	}
	{
		Plan &p = all[static_cast<int>(Body::Cottage)];
		p.volumes = {{-3.3, 3.3, -4.9, 4.9, 0, 2.85, Roof::AlongY, 1.12}};
		Openings(p, 0, 0, 0, Kind::Door, .12, {0});
		Openings(p, 0, 0, 0, Kind::Window, 1.0, {-3.55, -1.9, 1.9, 3.55});
		Openings(p, 0, 2, 0, Kind::Window, 1.0, {-3.0, 0, 3.0});
		for (int side : {1, 3}) {
			Openings(p, 0, side, 0, Kind::Window, 1.0, {-1.5, 1.5});
			Openings(p, 0, side, 1, Kind::Window, 3.55, {0});
		}
		for (double y : {-2.7, 2.7}) OnRoof(p, 0, Kind::Dormer, {2.55, y, 2.85 + .75 * 1.12}, 0);
		OnRoof(p, 0, Kind::Chimney, {-.7, -3.9, 2.85 + 2.6 * 1.12}, 0);
		OnRoof(p, 0, Kind::Chimney, {-.7, 3.9, 2.85 + 2.6 * 1.12}, 0);
	}
	{
		Plan &p = all[static_cast<int>(Body::Merchant)];
		p.volumes = {{-4.4, 4.4, -3.2, 3.2, 0, 8.5, Roof::AlongX, 1.2, true}};
		Openings(p, 0, 0, 0, Kind::Door, .12, {-1.9});
		Openings(p, 0, 0, 0, Kind::Window, 1.05, {.1, 1.8});
		Openings(p, 0, 0, 1, Kind::Window, 4.0, {-1.8, 0, 1.8});
		Openings(p, 0, 0, 2, Kind::Window, 6.6, {-1.8, 0, 1.8});
		Openings(p, 0, 0, 3, Kind::Attic, 9.5, {0});
		for (int side : {1, 3}) for (int floor = 0; floor < 3; floor++) Openings(p, 0, side, floor, Kind::Window, floor == 0 ? 1.05 : floor == 1 ? 4.0 : 6.6, {-2.4, 0, 2.4});
		for (int floor = 0; floor < 3; floor++) Openings(p, 0, 2, floor, Kind::Window, floor == 0 ? 1.05 : floor == 1 ? 4.0 : 6.6, {-1.6, 1.6});
		OnRoof(p, 0, Kind::Chimney, {.6, 1.5, 8.5 + 1.7 * 1.2}, 0);
	}
	{
		Plan &p = all[static_cast<int>(Body::Shop)];
		p.volumes = {{-4.1, 4.1, -4.3, 4.3, 0, 6.15, Roof::Hipped, .95}};
		Openings(p, 0, 0, 0, Kind::Door, .12, {0});
		Openings(p, 0, 0, 0, Kind::ShopWindow, .65, {-2.35, 2.35});
		Openings(p, 0, 0, 1, Kind::Window, 4.1, {-3.0, 0, 3.0});
		Openings(p, 0, 2, 0, Kind::Window, 1.0, {-2.5, 2.5});
		Openings(p, 0, 2, 1, Kind::Window, 4.1, {-2.5, 0, 2.5});
		for (int side : {1, 3}) {
			Openings(p, 0, side, 0, Kind::Window, 1.0, {-2.2, 1.4});
			Openings(p, 0, side, 1, Kind::Window, 4.1, {-2.5, 0, 2.5});
		}
		OnRoof(p, 0, Kind::Dormer, {3.2, 0, 6.15 + .9 * .95}, 0);
		OnRoof(p, 0, Kind::Chimney, {-1.5, -2.2, 6.15 + 2.0 * .95}, 0);
	}
	{
		Plan &p = all[static_cast<int>(Body::Corner)];
		p.volumes = {{-4.5, 1.3, -4.7, 4.7, 0, 5.5, Roof::AlongY, 1.1}, {-1.4, 4.3, .5, 4.64, 0, 5.2, Roof::AlongX, 1.2, false, 2.7}};
		Openings(p, 0, 0, 0, Kind::Door, .12, {-.75});
		Openings(p, 0, 0, 0, Kind::Window, 1.0, {-3.1});
		Openings(p, 0, 0, 1, Kind::Window, 3.75, {-3.2, -.95});
		Openings(p, 1, 0, 0, Kind::Window, 1.0, {-1.0, 1.0});
		Openings(p, 1, 0, 1, Kind::Window, 3.55, {-1.0, 1.0});
		Openings(p, 1, 0, 2, Kind::Attic, 5.75, {0});
		Openings(p, 1, 3, 1, Kind::Window, 3.55, {1.35});
		Openings(p, 1, 3, 0, Kind::Window, 1.0, {1.35});
		Openings(p, 0, 2, 0, Kind::Window, 1.0, {-3.0, 0, 3.0});
		Openings(p, 0, 2, 1, Kind::Window, 3.75, {-3.0, 0, 3.0});
		Openings(p, 0, 3, 0, Kind::Window, 1.0, {-1.4, 1.4});
		Openings(p, 0, 3, 1, Kind::Window, 3.75, {-1.4, 1.4});
		Openings(p, 0, 1, 0, Kind::Window, 1.0, {1.6});
		Openings(p, 0, 1, 1, Kind::Window, 3.75, {1.6});
		Openings(p, 1, 1, 0, Kind::Window, 1.0, {-1.3});
		OnRoof(p, 0, Kind::Chimney, {-2.3, -3.7, 5.5 + 2.2 * 1.1}, 0);
	}
	{
		Plan &p = all[static_cast<int>(Body::Station)];
		p.volumes = {{-4, 4, -5, 5, 0, 6.3, Roof::Hipped, .85}, {-3, 3, 4, 11.5, 0, 3.5, Roof::AlongY, .85, false, 1, 0}, {-3, 3, -11.5, -4, 0, 3.5, Roof::AlongY, .85, false, 0, 1}};
		for (int side : {0, 2}) { // The street, and the platform.
			Openings(p, 0, side, 0, Kind::Door, .12, {0});
			Openings(p, 0, side, 0, Kind::Window, 1.0, {-3.5, -1.8, 1.8, 3.5});
			Openings(p, 0, side, 1, Kind::Window, 4.2, {-3.4, -1.75, 1.75, 3.4});
			const double k = side == 0 ? 1 : -1;
			Openings(p, 1, side, 0, Kind::Window, 1.0, {k * -1.2, k * .75, k * 2.7});
			Openings(p, 2, side, 0, Kind::Window, 1.0, {k * 1.2, k * -.75, k * -2.7});
		}
		for (int v : {1, 2}) {
			Openings(p, v, v == 1 ? 1 : 3, 0, Kind::Window, 1.0, {-1.4, 1.4});
			Openings(p, v, v == 1 ? 1 : 3, 1, Kind::Attic, 3.75, {0});
		}
		OnRoof(p, 0, Kind::Chimney, {-1.2, -2.6, 6.3 + 2.4 * .85}, 0);
		OnRoof(p, 0, Kind::Chimney, {-1.2, 2.6, 6.3 + 2.4 * .85}, 0);
	}
	{
		Plan &p = all[static_cast<int>(Body::Farm)];
		p.volumes = {{-3.4, 3.2, -9.6, 2.7, 0, 2.9, Roof::AlongY, 1.15, false, 0, 2.6}, {-4.6, 4.5, 0, 9.6, 0, 4.4, Roof::AlongX, 1.0}};
		Openings(p, 0, 0, 0, Kind::Door, .12, {-1.55});
		Openings(p, 0, 0, 0, Kind::Window, 1.0, {-5.15, -3.35, .25, 2.05});
		Openings(p, 0, 2, 0, Kind::Window, 1.0, {-.9, 2, 5});
		Openings(p, 0, 3, 0, Kind::Window, 1.0, {-1.5, 1.5});
		Openings(p, 0, 3, 1, Kind::Window, 3.55, {0});
		for (int side : {0, 2}) {
			Openings(p, 1, side, 0, Kind::BarnDoor, .06, {0});
			Openings(p, 1, side, 1, Kind::HayDoor, 5.2, {0});
		}
		Openings(p, 1, 1, 0, Kind::Window, 1.4, {-2.6, 0, 2.6});
		for (double y : {-7.0, -2.6}) OnRoof(p, 0, Kind::Dormer, {2.45, y, 2.9 + .75 * 1.15}, 0);
		OnRoof(p, 0, Kind::Chimney, {-.7, -8.6, 2.9 + 2.5 * 1.15}, 0);
	}
	{
		Plan &p = all[static_cast<int>(Body::Row)];
		p.volumes = {{-4, 4, -2.5, 2.5, 0, 5.5, Roof::AlongY, 1.0}};
		p.volumes[0].coped = true;
		Openings(p, 0, 0, 0, Kind::Door, .12, {-1.45});
		Openings(p, 0, 0, 0, Kind::WideWindow, .85, {.85});
		Openings(p, 0, 0, 1, Kind::Window, 3.7, {-1.15, 1.15});
		Openings(p, 0, 2, 0, Kind::Window, 1.0, {-1.15, 1.15});
		Openings(p, 0, 2, 1, Kind::Window, 3.7, {-1.15, 1.15});
		for (int side : {1, 3}) {
			Openings(p, 0, side, 0, Kind::Window, 1.0, {0});
			Openings(p, 0, side, 1, Kind::Window, 3.7, {-1.6, 1.6});
		}
		OnRoof(p, 0, Kind::Chimney, {-.8, 1.55, 5.5 + 3.1}, 0);
	}
	{
		Plan &p = all[static_cast<int>(Body::Inn)];
		p.volumes = {{-4.6, 4.0, -6.9, 6.9, 0, 6.0, Roof::AlongY, .95}, {-.5, 4.8, 1.6, 6.6, 0, 6.3, Roof::AlongX, 1.15, false, 4.2}};
		Openings(p, 0, 0, 0, Kind::Door, .12, {-1.6});
		Openings(p, 0, 0, 0, Kind::Window, 1.0, {-5.6, -3.7, .5});
		Openings(p, 0, 0, 1, Kind::Window, 3.95, {-5.6, -3.7, -1.6, .5});
		Openings(p, 1, 0, 0, Kind::CoachGate, .16, {0});
		Openings(p, 1, 0, 1, Kind::Window, 4.2, {-1.2, 1.2});
		Openings(p, 1, 0, 2, Kind::Attic, 7.1, {0});
		for (int floor = 0; floor < 2; floor++) {
			Openings(p, 0, 2, floor, Kind::Window, floor == 0 ? 1.0 : 3.95, {-5.2, -2.6, 0, 2.6, 5.2});
			for (int side : {1, 3}) Openings(p, 0, side, floor, Kind::Window, floor == 0 ? 1.0 : 3.95, {-2.6, 0, 2.6});
		}
		for (double y : {-5.0, -1.4}) OnRoof(p, 0, Kind::Dormer, {3.15, y, 6.0 + .85 * .95}, 0);
		OnRoof(p, 0, Kind::Chimney, {-1.2, -5.6, 6.0 + 3.2 * .95}, 0);
		OnRoof(p, 0, Kind::Chimney, {-1.2, 4.9, 6.0 + 3.2 * .95}, 0);
	}
	{
		Plan &p = all[static_cast<int>(Body::Chapel)];
		p.volumes = {{-5.7, 5.3, -3.2, 3.2, 0, 4.4, Roof::AlongX, 1.25}, {2.9, 4.6, -.85, .85, 6.9, 11.0, Roof::Hipped, 2.3}};
		p.volumes[0].coped = true;
		p.volumes[1].eaves = .25;
		Openings(p, 0, 0, 0, Kind::GreatDoor, .12, {0});
		Openings(p, 0, 0, 1, Kind::Rose, 4.35, {0});
		for (int side : {1, 3}) Openings(p, 0, side, 0, Kind::ArchWindow, 1.2, {-3.5, 0, 3.5});
		Openings(p, 0, 2, 1, Kind::ArchWindow, 2.4, {0});
		for (int side = 0; side < 4; side++) Openings(p, 1, side, 2, Kind::Louvre, 8.75, {0});
	}
	{
		Plan &p = all[static_cast<int>(Body::Church)];
		p.volumes = {{9.4, 14.6, -2.6, 2.6, 0, 17, Roof::Hipped, 3.0}, {-9.4, 9.7, -4.7, 4.7, 0, 7.6, Roof::AlongX, 1.15}, {-6.6, -1.2, -6.9, 6.9, 0, 6.8, Roof::AlongY, 1.15}, {-14.7, -9.0, -3.4, 3.4, 0, 6.2, Roof::AlongX, 1.15}};
		p.volumes[0].eaves = .3;
		for (int i = 1; i < 4; i++) p.volumes[i].coped = true;
		Openings(p, 0, 0, 0, Kind::GreatDoor, .12, {0});
		Openings(p, 0, 0, 1, Kind::Rose, 4.6, {0});
		for (int side : {1, 3}) {
			const double k = side == 1 ? -1 : 1;
			Openings(p, 0, side, 0, Kind::ArchWindow, 2.4, {0});
			for (double x : {-8.0, .7, 3.7, 6.7}) Openings(p, 1, side, 0, Kind::TallWindow, 1.7, {k * (x - .15)});
			Openings(p, 2, side, 0, Kind::TallWindow, 1.7, {0});
			for (double s : {-1.4, 1.4}) Openings(p, 3, side, 0, Kind::ArchWindow, 1.9, {s});
		}
		Openings(p, 3, 2, 0, Kind::TallWindow, 1.7, {0});
		for (int side = 0; side < 4; side++) Openings(p, 0, side, 4, Kind::Louvre, 14.1, {-1.0, 1.0});
	}
	{
		Plan &p = all[static_cast<int>(Body::School)];
		p.volumes = {{-5.0, 3.8, -10.7, 10.7, 0, 6.9, Roof::Hipped, .8}, {-1, 5.4, -3.3, 3.3, 0, 7.0, Roof::AlongX, .95, false, 4.6}, {-1.4, .2, -.8, .8, 9.2, 13.4, Roof::Hipped, 1.7}};
		p.volumes[2].eaves = .25;
		Openings(p, 1, 0, 0, Kind::Door, .12, {0});
		for (int floor = 0; floor < 2; floor++) {
			const double z = floor == 0 ? .95 : 4.2;
			Openings(p, 0, 0, floor, Kind::WideWindow, z, {-9.2, -7.0, -4.8, 4.8, 7.0, 9.2});
			Openings(p, 0, 2, floor, Kind::WideWindow, z, {-9, -6, -3, 0, 3, 6, 9});
			for (int side : {1, 3}) Openings(p, 0, side, floor, Kind::WideWindow, z, {-2.5, 0, 2.5});
			Openings(p, 1, 0, floor, Kind::WideWindow, z, {-2.1, 2.1});
		}
		Openings(p, 1, 0, 1, Kind::WideWindow, 4.2, {0});
		for (int side = 0; side < 4; side++) Openings(p, 2, side, 2, Kind::Louvre, 11.1, {0});
		for (double y : {-5.0, 5.0}) OnRoof(p, 0, Kind::Chimney, {-1.9, y, 6.9 + 3.1 * .8}, 0);
	}
	{
		Plan &p = all[static_cast<int>(Body::Villa)];
		p.volumes = {{-4.8, 2.6, -5.6, 5.6, 0, 6.1, Roof::AlongY, 1.0}, {-1.0, 4.1, -5.3, -1.0, 0, 6.2, Roof::AlongX, 1.2, false, 3.6}, {.8, 4.7, 2.0, 5.9, 0, 10.6, Roof::Hipped, 1.7}};
		p.volumes[2].eaves = .4;
		Openings(p, 0, 0, 0, Kind::Door, .12, {.5});
		Openings(p, 0, 0, 1, Kind::Window, 4.0, {.5});
		Openings(p, 1, 0, 0, Kind::WideWindow, .85, {-.98, .98});
		Openings(p, 1, 0, 1, Kind::Window, 4.0, {-1.05, 1.05});
		Openings(p, 1, 0, 2, Kind::Attic, 6.9, {0});
		Openings(p, 2, 0, 0, Kind::WideWindow, .85, {0});
		Openings(p, 2, 0, 1, Kind::Window, 4.0, {0});
		for (int side = 0; side < 4; side++) Openings(p, 2, side, 2, Kind::Window, 8.75, {-.8, .8});
		for (int floor = 0; floor < 2; floor++) {
			const double z = floor == 0 ? 1.0 : 4.0;
			Openings(p, 2, 1, floor, Kind::Window, z, {0});
			Openings(p, 0, 1, floor, Kind::Window, z, {2.2});
			Openings(p, 0, 3, floor, Kind::Window, z, {-2.2, .4});
			Openings(p, 0, 2, floor, Kind::Window, z, {-3.9, -1.3, 1.3, 3.9});
		}
		OnRoof(p, 0, Kind::Chimney, {-2.2, -4.4, 6.1 + 2.6}, 0);
		OnRoof(p, 0, Kind::Chimney, {-2.6, 3.2, 6.1 + 2.2}, 0);
	}
	{
		Plan &p = all[static_cast<int>(Body::Twin)];
		p.volumes = {{-4.3, 3.4, -6.4, 6.4, 0, 5.6, Roof::Hipped, .95}, {-.8, 4.2, -5.7, -2.1, 0, 5.4, Roof::AlongX, 1.1, false, 4.2}, {-.8, 4.2, 2.1, 5.7, 0, 5.4, Roof::AlongX, 1.1, false, 4.2}};
		p.volumes[0].eaves = .65;
		Openings(p, 0, 0, 0, Kind::Door, .12, {-1.15, 1.15});
		Openings(p, 0, 0, 1, Kind::Window, 3.8, {-1.15, 1.15});
		for (int v : {1, 2}) { Openings(p, v, 0, 0, Kind::WideWindow, .85, {-.88, .88}); Openings(p, v, 0, 1, Kind::Window, 3.8, {-.8, .8}); Openings(p, v, 0, 2, Kind::Attic, 6.0, {0}); }
		for (int floor = 0; floor < 2; floor++) {
			const double z = floor == 0 ? 1.0 : 3.8;
			for (int side : {1, 3}) Openings(p, 0, side, floor, Kind::Window, z, {-1.6, 1.6});
			Openings(p, 0, 2, floor, Kind::Window, z, {-4.8, -1.8, 1.8, 4.8});
		}
		OnRoof(p, 0, Kind::Chimney, {-.9, 0, 5.6 + 3.2 * .95}, 0);
	}
	{
		Plan &p = all[static_cast<int>(Body::Workshop)];
		p.volumes = {{-4.4, 4.2, -4.9, 1.3, 0, 4.0, Roof::AlongX, 1.0}, {-3.4, 3.0, -.5, 4.9, 0, 3.1, Roof::AlongY, .95, false, 1.8}};
		Openings(p, 0, 0, 0, Kind::BarnDoor, .06, {0});
		Openings(p, 0, 0, 1, Kind::HayDoor, 4.6, {0});
		Openings(p, 0, 3, 0, Kind::WideWindow, 1.1, {-2.7, 0, 2.7});
		Openings(p, 0, 2, 0, Kind::WideWindow, 1.1, {-1.5, 1.5});
		Openings(p, 1, 0, 0, Kind::Door, .12, {.35});
		Openings(p, 1, 0, 0, Kind::Window, 1.0, {1.95});
		Openings(p, 1, 1, 0, Kind::Window, 1.0, {-1.5, 1.5});
		Openings(p, 1, 1, 1, Kind::Attic, 3.7, {0});
		Openings(p, 1, 2, 0, Kind::Window, 1.0, {-1.6});
		OnRoof(p, 0, Kind::Chimney, {-2.6, -2.6, 4.0 + 2.3}, 0);
		OnRoof(p, 1, Kind::Chimney, {-.7, 4.1, 3.1 + 2.4}, 0);
	}
	{
		Plan &p = all[static_cast<int>(Body::Cabin)];
		p.volumes = {{-3.6, 2.9, -4.8, 4.8, 0, 2.95, Roof::AlongY, .85}, {-.4, 4.3, -2.3, 2.3, 0, 3.05, Roof::AlongX, 1.0, false, 2.6}};
		p.volumes[0].eaves = .7; p.volumes[1].eaves = .6;
		Openings(p, 1, 0, 0, Kind::Door, .12, {-1.05});
		Openings(p, 1, 0, 0, Kind::Window, 1.0, {.95});
		Openings(p, 1, 0, 1, Kind::Attic, 3.55, {0});
		Openings(p, 0, 0, 0, Kind::Window, 1.0, {-3.6, 3.6});
		Openings(p, 0, 2, 0, Kind::Window, 1.0, {-3.0, 0, 3.0});
		for (int side : {1, 3}) { Openings(p, 0, side, 0, Kind::Window, 1.0, {-1.5, 1.5}); Openings(p, 0, side, 1, Kind::Attic, 3.55, {0}); }
		OnRoof(p, 0, Kind::Chimney, {-1.6, -3.2, 2.95 + 2.0 * .85}, 0);
	}
	{
		Plan &p = all[static_cast<int>(Body::Loft)];
		p.volumes = {{-3.6, 3.2, -2.6, 2.6, 0, 2.85}, {-4.2, 4.2, -3.1, 3.1, 2.85, 5.5, Roof::AlongX, 1.0}};
		p.volumes[1].eaves = .75;
		Openings(p, 0, 0, 0, Kind::Door, .12, {-1.35});
		Openings(p, 0, 0, 0, Kind::Window, 1.0, {1.1});
		Openings(p, 1, 0, 1, Kind::Window, 3.65, {-1.55, 1.55});
		Openings(p, 1, 0, 2, Kind::Attic, 6.2, {0});
		for (int side : {1, 3}) { Openings(p, 0, side, 0, Kind::Window, 1.0, {-1.7, 1.7}); Openings(p, 1, side, 1, Kind::Window, 3.65, {-2.4, 0, 2.4}); }
		Openings(p, 0, 2, 0, Kind::Window, 1.0, {0});
		Openings(p, 1, 2, 1, Kind::Window, 3.65, {-1.5, 1.5});
		OnRoof(p, 1, Kind::Chimney, {-1.8, .8, 5.5 + 2.2}, 0);
	}
	{
		Plan &p = all[static_cast<int>(Body::Lodge)];
		p.volumes = {{-4.3, 1.6, -4.6, 4.6, 0, 3.2, Roof::AlongY, 1.7}, {-1.6, 4.2, .1, 4.3, 0, 3.4, Roof::AlongX, 1.75, false, 2.4}};
		p.volumes[0].eaves = p.volumes[1].eaves = .55;
		Openings(p, 0, 0, 0, Kind::Door, .12, {-1.2});
		Openings(p, 0, 0, 0, Kind::Window, 1.0, {-3.2});
		Openings(p, 1, 0, 0, Kind::WideWindow, .85, {0});
		Openings(p, 1, 0, 1, Kind::Window, 4.1, {0});
		Openings(p, 1, 3, 0, Kind::Window, 1.0, {1.5});
		Openings(p, 1, 1, 0, Kind::Window, 1.0, {-1.4});
		Openings(p, 0, 2, 0, Kind::Window, 1.0, {-3.0, 0, 3.0});
		for (int side : {1, 3}) { Openings(p, 0, side, 0, Kind::Window, 1.0, {-1.5, 1.4}); Openings(p, 0, side, 1, Kind::Window, 4.0, {0}); }
		OnRoof(p, 0, Kind::Dormer, {.75, -2.4, 3.2 + .85 * 1.7}, 0);
		OnRoof(p, 0, Kind::Chimney, {-2.3, -3.4, 3.2 + 2.0 * 1.7}, 0);
	}
	{
		Plan &p = all[static_cast<int>(Body::ToyCake)];
		p.volumes = {{-3.3, 3.2, -4.4, 4.4, 0, 3.0, Roof::AlongY, 1.3}, {-.2, 3.9, -1.9, 1.9, 0, 3.4, Roof::AlongX, 1.5, false, 2.6}};
		p.volumes[0].eaves = .6;
		Openings(p, 1, 0, 0, Kind::Door, .12, {0});
		Openings(p, 1, 0, 1, Kind::Attic, 3.85, {0});
		Openings(p, 0, 0, 0, Kind::Window, 1.0, {-3.15, 3.15});
		Openings(p, 0, 2, 0, Kind::Window, 1.0, {-2.8, 0, 2.8});
		for (int side : {1, 3}) { Openings(p, 0, side, 0, Kind::Window, 1.0, {-1.5, 1.5}); Openings(p, 0, side, 1, Kind::Attic, 3.9, {0}); }
		OnRoof(p, 0, Kind::Chimney, {-1.3, -2.9, 3.0 + 2.0 * 1.3}, 0);
	}
	{
		Plan &p = all[static_cast<int>(Body::ToyBlocks)];
		p.volumes = {{-4.0, 3.8, -4.5, 4.5, 0, 3.15, Roof::Hipped, .45}, {-2.6, 2.2, -2.6, 2.6, 3.15, 6.5, Roof::Hipped, 1.25}};
		Openings(p, 0, 0, 0, Kind::Door, .12, {0});
		Openings(p, 0, 0, 0, Kind::Window, 1.0, {-3.1, -1.6, 1.6, 3.1});
		Openings(p, 0, 2, 0, Kind::Window, 1.0, {-2.8, 0, 2.8});
		for (int side : {1, 3}) Openings(p, 0, side, 0, Kind::Window, 1.0, {-2.0, 2.0});
		for (int side : {0, 2}) Openings(p, 1, side, 1, Kind::Window, 4.65, {-1.3, 1.3});
		for (int side : {1, 3}) Openings(p, 1, side, 1, Kind::Window, 4.65, {0});
	}
	{
		Plan &p = all[static_cast<int>(Body::ToyTower)];
		p.volumes = {{-3.1, 3.1, -3.0, 3.0, 0, 7.9, Roof::Hipped, 1.7}};
		p.volumes[0].eaves = .65;
		Openings(p, 0, 0, 0, Kind::Door, .12, {-1.3});
		Openings(p, 0, 0, 0, Kind::Window, 1.0, {1.3});
		for (int floor : {1, 2}) for (int side = 0; side < 4; side++) Openings(p, 0, side, floor, Kind::Window, floor == 1 ? 3.6 : 6.1, {-1.3, 1.3});
		for (int side = 1; side < 4; side++) Openings(p, 0, side, 0, Kind::Window, 1.0, {-1.3, 1.3});
	}
	return all;
}

} // namespace

double LightScale(const Shape &s)
{
	constexpr double FINE = 1.5;
	if (s.triangles.empty()) return FINE;
	V3 lo = s.triangles[0].p[0], hi = lo;
	std::vector<double> upto;
	double all = 0;
	for (const Triangle &t : s.triangles)
	{
		for (const V3 p : t.p) { lo = {std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z)}; hi = {std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z)}; }
		upto.push_back(all += Len(Cross(t.p[1] - t.p[0], t.p[2] - t.p[0])));
	}
	const double side = std::max({hi.x - lo.x, hi.y - lo.y, hi.z - lo.z});
	if (side > 25 || all <= 0) return FINE; // Its steps are wide already.
	/* The engine keeps 20 steps for a metre at 1, and at most 128 along a side, or 256 above 1. */
	const double fine = std::max(1 / 30.0, side / 256), coarse = std::max(1 / 20.0, side / 128);
	constexpr int SAMPLES = 300;
	int thin = 0;
	for (int i = 0; i < SAMPLES; i++)
	{
		/* A point on the surface, and from there inwards until the way comes out again. Parts may stand in each other. */
		const Triangle &t = s.triangles[std::min(size_t(std::lower_bound(upto.begin(), upto.end(), (i + .5) / SAMPLES * all) - upto.begin()), upto.size() - 1)];
		double a = std::fmod(i * .7549, 1), b = std::fmod(i * .5698, 1);
		if (a + b > 1) { a = 1 - a; b = 1 - b; }
		const V3 in = Norm(t.n[0] + t.n[1] + t.n[2]) * -1.0, from = t.p[0] + (t.p[1] - t.p[0]) * a + (t.p[2] - t.p[0]) * b + in * 1e-4;
		std::vector<std::pair<double, int>> hits;
		for (const Triangle &q : s.triangles)
		{
			const V3 u = q.p[1] - q.p[0], v = q.p[2] - q.p[0], h = Cross(in, v), w = from - q.p[0], g = Cross(w, u);
			const double det = Dot(u, h);
			if (std::abs(det) < 1e-12) continue;
			const double x = Dot(w, h) / det, y = Dot(in, g) / det, far = Dot(v, g) / det;
			if (x >= 0 && y >= 0 && x + y <= 1 && far > 0 && far < coarse) hits.push_back({far, Dot(q.n[0] + q.n[1] + q.n[2], in) > 0 ? -1 : 1});
		}
		std::sort(hits.begin(), hits.end());
		int inside = 1;
		for (const auto &[far, way] : hits) if ((inside += way) <= 0) { thin += far >= fine; break; }
	}
	return thin > SAMPLES / 5 ? FINE : 1;
}

bool KeepsBare(int i)
{
	using namespace piece;
	return (i >= COW && i <= HEN) || i == LUGGAGE || i == DUCK || i == GULL || (i >= WAITER_A && i <= WAITER_D) || (i >= BODY_GENT && i <= BUTTERFLY) || (i >= BODY_SUIT_A && i <= DEER_SHIN) || (i >= BODY_LONG && i <= PHONE) || (i >= HORSE && i <= TOY_HORSE) || (i >= BODY_CHEST && i < COUNT) || (i >= SHEEP && i <= PIG) || (i >= SAIL_LEFT && i <= SAIL_RIGHT) || i == ROWER || i == OAR || i == SWAN_BOAT || i == ANGLER || i == GREY_HERON || i == FISH ||
		(i >= HAMMER && i <= HAND_FLAG) || i == CONFETTO || (i >= LOAD_BOX && i <= STRONG_BOX) || i == LOAD_PIG;
}

Piece PieceAt(int i)
{
	static const char *const BODY[] = {"Gable", "Cottage", "Merchant", "Shop", "Corner", "Station", "Farm", "Row", "Inn", "Chapel", "Church", "School", "Villa", "Twin", "Workshop", "Cabin", "Loft", "Lodge", "ToyCake", "ToyBlocks", "ToyTower"}, *const FINISH[] = {"Plaster", "Brick", "Timber", "Boards", "Stone", "Log", "Block", "Cake"}, *const COVER[] = {"Pantile", "Slate"};
	static const char *const OTHER[] = {
		"Window_Casement", "Window_Sash", "Window_Leaded", "Window_Tall", "Window_Attic", "Window_Shop", "Window_Blind", "Door_Panels", "Door_Planks", "Door_Glass", "Door_Half", "Shutters", "FlowerBox", "Dormer", "Oriel", "Hood", "Porch", "WallLamp", "Awning",
		"Sign_Baker", "Sign_Cafe", "Sign_Florist", "Sign_Books", "Chimney_Two", "Chimney_Wide", "Chimney_One", "Vane", "Step", "Ivy", "Pickets", "Gate", "Hedge", "Bush", "Flowers", "Bench", "Barrel", "Pots", "Logs", "Crates", "Bicycle", "Laundry", "StreetLamp", "Tree_Oak", "Tree_Birch", "Tree_Spruce", "Tree_Pine", "Tree_Poplar", "Tree_Willow", "Tree_Apple", "Plant_Hazel", "Plant_Gorse", "Plant_Fern", "Plant_Reeds", "Plant_Grass", "Plant_Meadow", "Rock_Boulder", "Rock_Group", "Rock_Ledge", "Stump",
		"Platform_Edge", "Canopy", "Canopy_End", "Canopy_Posts", "CanopySlim", "CanopySlim_End", "CanopySlim_Posts", "Platform_Lamp", "Clock", "Clock_Hour", "Clock_Minute", "Clock_Wall", "NameBoard", "NameSign", "Timetable", "Platform_Bench", "Tub", "Luggage", "Bin", "Stairs", "Footbridge",
		"Tree_Beech", "Tree_Palm", "Tree_Acacia", "Tree_Cactus", "Tree_Jungle", "Tree_Lolly", "Tree_Cone", "Tree_Spruce_Snow", "Tree_Pine_Snow", "Tree_Birch_Snow", "Tree_Willow_Snow", "Plant_Hazel_Snow", "Tree_Bare", "Tree_Bare_Spruce",
		"Works_Brick_Blank", "Works_Brick_Window", "Works_Brick_Door", "Works_Brick_Tall", "Works_Brick_Gate", "Works_Brick_Corner", "Works_Brick_Gable_Small", "Works_Brick_Gable_Large",
		"Works_Wood_Blank", "Works_Wood_Window", "Works_Wood_Door", "Works_Wood_Gate", "Works_Wood_Corner", "Works_Wood_Gable_Small", "Works_Wood_Gable_Large",
		"Works_Roof_Small_Pantile", "Works_Roof_Small_Slate", "Works_Roof_Large_Pantile", "Works_Roof_Large_Slate", "Works_Cornice", "Works_Monitor", "Works_Monitor_End", "Works_Foot",
		"Stack_Foot", "Stack", "Stack_Top", "Cooler", "Headframe", "Headframe_Wheel", "Conveyor", "Conveyor_Trestle", "Conveyor_Head", "Conveyor_Goods", "Heap", "Silo", "Silo_Top", "Hoist", "WindPump", "WindPump_Wheel",
		"Paving", "Rails", "Tub_Coal", "Sacks", "Sack", "Hay", "Trough", "Fence", "Cart", "Cow", "Cow_Head", "Cow_Tail", "Cow_Lying", "Hen",
		"Crop_Green", "Crop_Ripe", "Crop_Stubble", "Crop_Furrows", "Stook", "Scarecrow",
		"Kestrel", "Kestrel_Axle", "Kestrel_Axle_Small", "Kestrel_Coupling", "Kestrel_Rod", "Kestrel_Piston", "Kestrel_Coal", "Coach", "Wagon_Coal", "Wagon_Grain", "Bogie", "Bogie_Axle", "Load_Lumps", "Load_Grain",
		"Signal_Post", "Signal_Post_Low", "Signal_Lamp", "Signal_Arm_Path", "Signal_Arm_Block", "Signal_Arm_Entrance", "Signal_Arm_Exit", "Signal_Mast", "Signal_Mast_Low", "Signal_Head", "Signal_Lens", "Signal_Plate", "Signal_Arrow", "Gantry", "Gantry_Leg",
		"Depot_Front", "Depot_Door", "Depot_Sign", "WaterTower", "WaterCrane", "Crossing_Post", "Crossing_Arm", "Crossing_Sign", "Crossing_Planks",
		"Bridge_Arch", "Bridge_Vault", "Bridge_Pier", "Bridge_Pier_Cap", "Bridge_Parapet", "Bridge_Parapet_Post", "Bridge_Parapet_Lamp", "Bridge_Girder", "Bridge_Floor", "Bridge_Railing", "Bridge_Railing_Post",
		"Window_Arch", "Window_High", "Window_Rose", "Door_Great", "Door_Barn", "Gate_Coach", "Louvre", "Door_Hay", "Window_Wide",
		"Buttress", "Cross", "Steps_Wide", "Ramp", "Sign_Inn", "Table_Garden", "Notice", "Swing", "Hopscotch",
		"Bridge_Truss", "Bridge_Truss_Top", "Bridge_Portal", "Bridge_Rib", "Bridge_Hanger", "Bridge_Brace", "Bridge_Cable", "Bridge_Tower_Leg", "Bridge_Tower_Beam", "Bridge_Tower_Top",
		"Bridge_Concrete_Deck", "Bridge_Concrete_Pier", "Bridge_Concrete_Head", "Bridge_Rail_Plain", "Bridge_Bent", "Bridge_Timber_Deck", "Bridge_Rail_Timber", "Bridge_Tube_Track", "Bridge_Tube_Road",
		"Tunnel_Mouth_Track", "Tunnel_Mouth_Road", "Tunnel_Lining_Track", "Tunnel_Lining_Road", "Wire_Mast", "Wire_Arm", "Wire_Drop", "Wire_Span",
		"Tunnel_Mouth_Double", "Tunnel_Lining_Double",
		"Tank", "Tank_Small", "Pumpjack", "Pumpjack_Beam", "Pumpjack_Crank", "Crane_Foot", "Crane_Mast", "Crane_Top", "Derrick", "Derrick_Top",
		"Log_Stack", "Planks", "Rollers", "Log", "Saw_Bench", "Rock_Face", "Stones", "Worn_Ground", "Timber_Cart",
		"Saw_Tooth", "Furnace", "Skip", "Column_Foot", "Column_Ring", "Column_Top", "Pipes", "Flare_Top", "Giant_Can", "Boat", "Net_Rack", "Fish_Boxes", "Steel_Stack",
		"Port_Legs", "Bollard", "Cargo", "Tower_Jib", "House_Frame", "Mixer", "Bank_Front", "Paper_Rolls", "Roof_Vent",
		"Pond", "Wheel_Stand", "Water_Wheel", "Watchtower", "Town_Tank", "Citrus", "Citrus_Green", "Fruit_Boxes", "Rubber_Tree", "Rubber_Sheets",
		"Buttons", "Yarn_Ball", "Toy_Mill", "Toy_Sails", "Breeze_Body", "Pinwheel", "Paint_Pond", "Moonberry", "Toy_Tower", "Kite", "Bear", "Bear_Head", "Jam_Jar", "Yarn_Plant",
		"City_Foot", "City_Base_Blank", "City_Base_Window", "City_Base_Door", "City_Base_Shop", "City_Base_Gate",
		"City_Plaster_Blank", "City_Plaster_Window", "City_Plaster_Tall", "City_Plaster_Balcony", "City_Brick_Blank", "City_Brick_Window", "City_Brick_Tall", "City_Brick_Balcony", "City_Stone_Blank", "City_Stone_Window", "City_Stone_Tall", "City_Stone_Balcony",
		"City_Corner_Plaster", "City_Corner_Brick", "City_Corner_Stone", "City_Corner_Base",
		"City_Cornice", "City_Cornice_Corner", "Mansard", "Mansard_Dormer", "Mansard_Low", "Mansard_High", "Balustrade", "Balustrade_Post", "Flat_Roof", "Coping", "Turret_Foot", "Turret", "Turret_Top", "Tower_Roof",
		"Stone_Porch", "Portico", "Grand_Steps", "Clock_Gable", "Town_Spire", "Flag_Pole", "Flag", "Dome", "Horn_Sign", "Care_Sign", "Post_Box", "Roof_Hut", "Roof_Tank", "Market_Side", "Market_Front", "Market_Roof", "Stall",
		"Modern_Base_Blank", "Modern_Base_Window", "Modern_Base_Door", "Modern_Base_Shop", "Modern_Base_Garage", "Modern_Blank", "Modern_Window", "Modern_Wide", "Modern_Balcony",
		"Modern_Corner", "Modern_Edge", "Modern_Edge_Corner", "Glass_Base", "Glass_Door", "Glass_Wall", "Glass_Corner_Base", "Glass_Corner", "Glass_Edge_Corner", "Glass_Foot", "Lift_Rail", "Lift_Car",
		"Planter", "Parasol", "Sun_Panels", "Market_Sign", "Trolleys", "Park_Line",
		"Stand", "Stand_Corner", "Light_Mast", "Goal", "Lawn", "Circle", "Score_Board", "Fountain", "Statue", "Bandstand", "Kiosk", "Ad_Column", "Round_Bench", "Slide", "Sandpit", "Rose_Arch", "Spout",
		"Wheel_Spokes", "Wheel_Disc", "Wheel_Truck", "Bus_Door", "Cricket", "Ladybird", "Dragonfly", "Swallowtail", "Swallowtail_Back", "Bus_Joint", "Firefly",
		"Magpie", "Wagtail", "Swift", "Donkey", "Ox", "Bison", "Mammoth", "Trailer",
		"Bed_Floor", "Bed_Tip", "Bed_Tip_End", "Bed_Stake", "Bed_Stake_End", "Bed_Low", "Bed_Low_End", "Bed_Head", "Bed_Pen", "Bed_Pen_End", "Bed_Tank", "Bed_Tank_End", "Bed_Box", "Bed_Box_End", "Bed_Safe", "Bed_Safe_End",
		"Heap_Load", "Log_Load", "Stack_Load", "Sack_Load", "Crate_Load", "Roll_Load",
		"Hazel_Tram", "Linden_Tram", "Maple_Tram", "Maple_Tram_Back", "Birch_Tram", "Oak_Tram", "Tram_Joint", "Tram_Bogie", "Pantograph", "Trolley_Pole",
		"Wheel_Car", "Car_Tourer", "Car_Saloon", "Car_Round", "Car_Wagon", "Car_Fins", "Car_Van", "Car_Boxy", "Car_Modern",
		"Molehill", "Molehill_Axle", "Molehill_Coupling", "Molehill_Rod", "Badger", "Badger_Front", "Badger_Back", "Badger_Axle", "Badger_Coupling", "Badger_Rod", "Short_Piston", "Marigold", "Marigold_Tender", "Marigold_Axle", "Marigold_Coupling", "Marigold_Rod", "Marigold_Piston",
		"Motor_Bogie", "Motor_Bogie_Six", "Modern_Bogie", "Disc_Axle", "Lantern", "Juniper", "Granite", "Comet", "Tundra", "Breeze", "Bluebell", "Bluebell_Nose", "Thistle", "Larkspur",
		"Van_Wagon", "Flat_Wagon", "Tank_Wagon", "Cattle_Wagon", "Steel_Hopper", "Grain_Hopper", "Sliding_Van", "Long_Flat", "Long_Tank", "Straw_Car", "Container", "Panorama", "Swift_Coach",
		"Canal_Edge", "Canal_Edge_Old", "Canal_Steps", "Canal_Post", "Milestone", "Lilies", "Duck", "Lock_Wall", "Lock_Coping", "Lock_Quoin", "Lock_Ladder", "Lock_Floor", "Lock_Gate", "Lock_Gate_Top", "Lock_Gate_Top_Right", "Lock_Lamp", "Lock_Stair", "Lock_House", "Aqueduct_Stone", "Aqueduct_Iron", "Aqueduct_Steel", "Aqueduct_Concrete", "Aqueduct_Floor", "Aqueduct_Arch", "Aqueduct_Pier", "Aqueduct_Pier_Cap", "Aqueduct_Rib", "Aqueduct_Columns", "Aqueduct_Columns_Head", "Aqueduct_Shaft", "Aqueduct_Shaft_Head", "Aqueduct_End",
		"Otter", "Beaver", "Duckling", "Puffin", "Gannet", "Albatross", "Skimmer", "Walrus", "Narwhal", "Blue_Whale", "Herring", "Sturgeon", "Paddle_Wheel", "Air_Screw", "Radar", "Ship_Crane", "Hatch_Cover",
		"Dock_Wood", "Dock_Stone", "Quay_Wood", "Quay_Stone", "Quay_Rail", "Ring_Post", "Harbour_Light", "Harbour_House", "Harbour_Shed", "Harbour_Store", "Dock_Shelter", "Crane_Rail", "Quay_Crane_Foot", "Quay_Crane_Top", "Crane_Rope", "Crane_Hook", "Rope_Coil", "Gull", "Gangway", "Ship_Hall", "Ship_Shop", "Slipway", "Boat_Ribs", "Buoy",
		"Dandelion", "Lapwing", "Curlew", "Stork", "Goldfinch", "Swan", "Arrowtail", "Wren", "Oriole", "Mastodon", "Bumblebee", "Hoverfly", "Prop_Two", "Prop_Three", "Prop_Four", "Rotor_Two", "Rotor_Four", "Gear_Two", "Gear_Four", "Stork_Ramp", "Mastodon_Nose",
		"Rig_Deck", "Rig_Edge", "Rig_Leg", "Rig_Leg_Wet", "Rig_Tube", "Rig_Lamp", "Rig_Stair", "Rig_Pier", "Rig_Arm", "Rig_House", "Rig_Derrick", "Rig_Block", "Rig_Tank", "Rig_Crane", "Rig_Crane_Top", "Rig_Flare", "Rig_Pipes", "Rig_Pad_Legs", "Helipad", "Windsock_Pole", "Windsock",
		"Strip_Lamp", "Strip_Lamp_End", "Strip_Board", "Taxi_Lamp", "Taxi_Sign", "Approach_Lamps", "Glide_Lamp", "Glide_Aerial", "Ramp_Mast", "Radar_Mast", "Radar_Dish", "Air_Hut", "Heli_Hut", "Helipad_Ground", "Extinguisher", "Terminal_Town", "Terminal_Town_End", "Terminal_City", "Terminal_City_End", "Terminal_Large", "Terminal_Large_End", "Terminal_Folk", "Terminal_Parasol", "Terminal_Gable", "Terminal_Porch", "Terminal_Sign", "Tower_Small", "Tower_Middle", "Tower_Foot", "Tower_Shaft", "Tower_Cab", "Hangar_Small", "Hangar_Middle", "Hangar_Large", "Hangar_Door", "Bridge_Room", "Bridge_Tunnel", "Bridge_Tunnel_In", "Bridge_Cab", "Bridge_Leg", "Stair_Truck", "Stair_Rise", "Door_Step", "Fuel_Truck", "Luggage_Tug", "Luggage_Cart", "Push_Truck", "Air_Cone", "Marshal",
		"Gear_Two_Low", "Gear_Four_Low",
		"Road_Depot_Hall", "Road_Depot_Front", "Tram_Depot_Front", "Road_Depot_Leaf", "Road_Depot_Ground", "Tram_Depot_Ground", "Fuel_Pump", "Tyre_Stack", "Disc_Bus", "Disc_Truck", "Disc_Tram", "Stop_Pole", "Stop_Shelter", "Stop_Shelter_Glass", "Stop_Bin", "Waiter_A", "Waiter_B", "Waiter_C", "Waiter_D", "Load_Shed", "Load_Scale", "Hand_Truck", "Bay_Island", "Bay_Roof", "Bay_Bench", "Yard_House", "Yard_Store", "Guard_Post", "Road_Light_Pole", "Road_Light_Arm", "Road_Light_Head", "Road_Lens", "Tram_Post", "Tram_Span", "Tram_Hold", "Tram_Line",
		"Beam_Foot", "Beam_Saddle", "Beam_Joint", "Beam_End", "Switch_Beam", "Lift_Beam", "Beam_Slot", "Glide_Coils", "Glide_Saddle", "Glide_End", "Glide_Stud", "Glide_Edge", "Way_Floor", "Power_Hut",
		"Beam_Tyre", "Beam_Bogie", "Heron", "Buffalo", "Damselfly", "Peregrine", "Beam_Coach", "Beam_Hopper", "Beam_Silo", "Beam_Van", "Beam_Flat", "Beam_Tank", "Beam_Stable",
		"Glide_Ski", "Moonbeam", "Whisper", "Glacier", "Meteor", "Glide_Coach", "Glide_Hopper", "Glide_Silo", "Glide_Van", "Glide_Flat", "Glide_Tank", "Glide_Stable",
		"Leaf_Road", "Leaf_Walk", "Leaf_Line", "Leaf_Tram", "Leaf_Rails", "Leaf_Glide", "Leaf_Girder", "Leaf_Cross", "Leaf_Tail", "Leaf_Weight", "Leaf_Tip", "Leaf_Joint", "Leaf_Wall", "Leaf_Coping", "Leaf_Pit", "Leaf_Fender", "Leaf_Light", "Leaf_Warn", "Leaf_Sill", "Leaf_House", "Leaf_House_Wood",
		"Light_Tower", "Light_Tower_Bands", "Light_Tower_Brick", "Light_Tower_Stone", "Light_Room", "Light_Lens", "Light_Home", "Light_Fence", "Light_Gate", "Light_Path", "Light_Garden", "Light_Boat", "Mast_Foot", "Mast_Part", "Mast_Top", "Mast_Floor", "Mast_Dish", "Mast_Lamp", "Mast_Hut", "Mast_Cable", "Mast_Fence", "Mast_Gate",
		"Body_Gent", "Body_Lady", "Body_Elder", "Body_Granny", "Body_Worker", "Body_Casual", "Body_Pack", "Body_Coat", "Body_Boy", "Body_Girl", "Person_Thigh", "Person_Shin", "Person_Arm_A", "Person_Arm_B", "Person_Arm_C", "Hand_Bag", "Hand_Basket", "Hand_Case", "Cane", "Umbrella", "Balloon", "Ball", "Pram", "Dog_Lead", "Newspaper", "Cycle", "Cycle_Wheel", "Cycle_Crank", "Dog", "Dog_Head", "Dog_Tail", "Paw_Leg", "Cat", "Cat_Head", "Cat_Tail", "Cat_Sits", "Fox", "Rabbit", "Deer", "Deer_Head", "Stag_Head", "Camel", "Camel_Head", "Hoof_Leg", "Pigeon", "Bird", "Bird_Wing_L", "Bird_Wing_R", "Seagull", "Seagull_Wing_L", "Seagull_Wing_R", "Goose", "Lake_Duck", "Lake_Duck_Brown", "Duck_Chick", "Lake_Swan", "Butterfly",
		"Station_Halt", "Station_Glass", "Light_Beam",
		"Head_Badge", "Head_Board", "Head_Banner", "Head_Frame",
		"Airship", "Airship_Wreck", "Load_Band", "Load_Cheese", "Load_Pig", "Load_Piano", "Visitor", "Visitor_Ring", "Visitor_Legs", "Visitor_Study", "Raider", "Clod", "Warning_Fence", "Submarine", "Periscope", "Sign_Give_Way", "Sign_First", "Sign_Ring", "Sign_One_Way", "Sign_No_Entry", "Sign_Toll", "Sign_Ring_Left", "Sign_Bend", "Sign_Bend_Left", "Word_Sign", "Track_Closed", "Land_Post", "Toll_House", "Ring_Wheel", "Door_Shaft", "Door_Top", "Hall_Column", "Hall_Beam", "Hall_Vault", "Hall_End", "Glow_White", "Glow_Red", "Glow_Green", "Light_Pool", "Light_Ahead", "Head_Beam",
		"Garden_Shed", "Glass_House", "Vegetables", "Beans", "Plank_Fence", "Garden_Wall", "Stone_Path", "Patio", "Wall_Fruit", "Wall_Roses", "Compost", "Bird_Table", "Tree_Grate", "Litter", "Bike_Stand", "Awning_Plain", "Awning_Round", "Awning_Board",
		"Hedge_Long", "Pickets_Long", "Plank_Long", "Wall_Long", "Border", "Shutters_Box", "Shop_Flowers", "Shop_Hats", "Shop_Books", "Shop_Toys", "Flower_Stand", "Book_Cart", "Cafe_Set", "Menu_Board", "Grill", "Trampoline", "Paddling_Pool", "Sled", "Clay_Jars", "Shade_Seat", "Mud_Wall", "Mosaic", "Water_Pump", "Flower_Ring", "Adobe_Blank", "Adobe_Window", "Adobe_Screen", "Adobe_Door", "Adobe_Shop", "Adobe_Corner", "Adobe_Foot", "Adobe_Top", "Adobe_Roof", "Adobe_Dome", "Adobe_Post", "Shade_Cloth",
		"Row_Boat", "Oar", "Rower", "Dinghy", "Sail_Left", "Sail_Right", "Fishing_Boat", "Canoe", "Swan_Boat", "Angler", "Jetty", "Jetty_Head", "Boat_Hut", "Beach_Hut", "Deck_Chair", "Float_Mark", "Crab_Pots", "Grey_Heron", "Driftwood", "Fish",
		"Log_Blank", "Log_Window", "Log_Door", "Log_Gate", "Log_Corner", "Log_Gable_Small", "Log_Gable_Large", "Shingle_Small", "Shingle_Large", "Thatch_Small", "Thatch_Large", "Adobe_Gate", "Vault", "Vault_End", "Head_Clad", "Sheep", "Sheep_Head", "Pig",
		"Canopy_Tile", "Canopy_Glass", "Canopy_Shingle", "Canopy_Thatch", "Canopy_Cloth", "Canopy_Slim_Tile", "Canopy_Slim_Glass", "Canopy_Slim_Shingle", "Canopy_Slim_Thatch", "Canopy_Slim_Cloth",
		"Site_Ground", "Site_Foot", "Site_String", "Brick_Run", "Post_Wood", "Post_Steel", "Joist_Wood", "Joist_Steel", "Knee_Wood", "Site_Boards", "Site_Slab", "Rafters", "Scaffold", "Scaffold_End", "Scaffold_Ladder", "Scaffold_Net", "Hoist_Arm", "Hoist_Bucket", "Brick_Pallet", "Site_Hut", "Site_Fence", "Site_Board", "Barrow", "Privy", "Cement_Bags", "Digger_Tracks", "Digger_Body", "Digger_Boom", "Digger_Stick", "Digger_Scoop", "Roller_Body", "Roller_Drum", "Road_Cone", "Works_Sign", "Works_Tent", "Clay_Tubes", "Earth_Heap", "Tar_Pot", "Hammer", "Shovel", "Broom", "Trumpet", "Drum", "Drum_Stick", "Hand_Flag", "Bunting", "Feast_Pole", "Flower_Arch", "Confetto", "Owner_Statue", "Statue_Bed", "Way_Board", "Way_Hut", "Load_Box", "Load_Pen", "Strong_Box",
		"Pebbles", "Bank_Stones", "Bank_Boulders", "Cattails", "Sedge", "Water_Iris", "Dune_Grass", "Sea_Wrack", "Field_Post", "Field_End", "Field_Wires", "Field_Rails",
		"Field_Hedge", "Wild_Verge", "Dry_Wall", "Crash_Rail", "Crash_End", "Road_Post", "Snow_Pole", "Tall_Lamp", "Lamp_Oil", "Lamp_Swan", "Lamp_Slim", "Lamp_Flat",
		"Hut_Blank", "Hut_Window", "Hut_Door", "Hut_Shop", "Hut_Post", "Hut_Deck", "Hut_Deck_Open", "Hut_Steps", "Hut_Thatch", "Hut_Tin",
		"Depot_Wood", "Depot_Log", "Depot_Clay", "Depot_Steel", "Depot_Toy", "Shed_Wall", "Shed_Door", "Shed_Corner", "Shed_Roof", "Shed_Back", "Shed_Leaf", "Road_Hall_Wood", "Road_Hall_Log", "Road_Hall_Clay", "Road_Hall_Steel", "Road_Hall_Toy", "Road_Roof_Shingle", "Road_Roof_Thatch", "Road_Roof_Arch", "Road_Front_Wood", "Road_Front_Log", "Road_Front_Clay", "Road_Front_Steel", "Road_Front_Toy", "Mural_Train", "Mural_Heron", "Mural_Balloons", "Mural_Flowers", "Dress_Blind", "Dress_Slats", "Dress_Drapes", "Dress_Net", "Dress_Plants", "Dress_Lamp", "Dress_Open", "Bramble", "Toe_Wall", "Bank_Step",
		"Great_Bay_Mild", "Great_Bay_North", "Great_Bay_Desert", "Great_Bay_Jungle", "Great_Bay_Toy",
		"Great_Entry_Mild", "Great_Entry_North", "Great_Entry_Desert", "Great_Entry_Jungle", "Great_Entry_Toy",
		"Great_Pillar_Mild", "Great_Pillar_North", "Great_Pillar_Desert", "Great_Pillar_Jungle", "Great_Pillar_Toy",
		"Great_Foot_Mild", "Great_Foot_North", "Great_Foot_Desert", "Great_Foot_Jungle", "Great_Foot_Toy",
		"Great_Roof_Mild", "Great_Roof_North", "Great_Roof_Desert", "Great_Roof_Jungle", "Great_Roof_Toy",
		"Great_Face_Mild", "Great_Face_North", "Great_Face_Desert", "Great_Face_Jungle", "Great_Face_Toy",
		"Great_Tower_Mild", "Great_Tower_North", "Great_Tower_Desert", "Great_Tower_Jungle", "Great_Tower_Toy",
		"Great_Dome_Mild", "Great_Dome_North", "Great_Dome_Desert", "Great_Dome_Jungle", "Great_Dome_Toy",
		"Great_Seats_Mild", "Great_Seats_North", "Great_Seats_Desert", "Great_Seats_Jungle", "Great_Seats_Toy",
		"Great_Seats_Round_Mild", "Great_Seats_Round_North", "Great_Seats_Round_Desert", "Great_Seats_Round_Jungle", "Great_Seats_Round_Toy",
		"Great_Gate_Mild", "Great_Gate_North", "Great_Gate_Desert", "Great_Gate_Jungle", "Great_Gate_Toy",
		"Great_Pavilion_Mild", "Great_Pavilion_North", "Great_Pavilion_Desert", "Great_Pavilion_Jungle", "Great_Pavilion_Toy",
		"Great_Ground_Mild", "Great_Ground_North", "Great_Ground_Desert", "Great_Ground_Jungle", "Great_Ground_Toy",
		"Great_Lake", "Great_Bridge", "View_Deck", "View_Rail", "View_Scope", "View_Board", "Easel", "Picnic",
		"Toy_Axle", "Toy_Bogie", "Toy_Wheel", "Toy_Key", "Teapot", "Tick_Tock", "Nutcracker", "Zipper", "Biscuit_Coach", "Button_Tub", "Toy_Chest", "Peg_Tray", "Paint_Pots", "Cream_Coach", "Big_Button_Tub", "Treasure_Chest", "Long_Tray", "Paint_Barrels", "Boot_Bus", "Duck_Bus", "Skate_Bus", "Envelope_Van", "Parcel_Van", "Block_Truck", "Crayon_Truck", "Crayon_Trailer", "Centipede", "Reel_Tram", "Drum_Truck", "Domino_Truck", "Paper_Boat", "Teacup_Ferry", "Bathtub", "Toy_Crate", "Bottle_Tanker", "Paper_Dart", "Rubber_Plane", "Pencil_Jet", "Piggy_Bank", "Whirligig",
		"Harbour_Side", "Harbour_Side_High", "Hangar_Work", "Wall_Gear", "Terminal_Clock",
		"Port_Store_Log", "Port_Store_Clay", "Port_Store_Hut", "Port_Store_Toy", "Port_Office_Log", "Port_Office_Clay", "Port_Office_Hut", "Port_Office_Toy", "Air_Lodge_Log", "Air_Lodge_Clay", "Air_Lodge_Hut", "Air_Lodge_Toy", "Field_Bay_Log", "Field_Bay_Clay", "Field_Bay_Hut", "Field_Bay_Toy", "Field_End_Log", "Field_End_Clay", "Field_End_Hut", "Field_End_Toy", "Field_Gable_Log", "Field_Gable_Clay", "Field_Gable_Hut", "Field_Gable_Toy",
		"Lamp_Toy", "Shelter_Log", "Shelter_Clay", "Shelter_Hut", "Shelter_Toy", "Shelter_Slim", "Gate_Wing", "Gate_Cane", "Car_Tall", "Car_Parcel", "Car_City", "Car_Pod", "Car_Tin", "Car_Bricks", "Car_Bubble",
		"Load_Bunker", "Load_Rack", "Load_Tank", "Load_Corral", "Load_Vault", "Road_Light_Pole_Old", "Road_Light_Arm_Old", "Road_Light_Head_Old", "Road_Light_Pole_Slim", "Road_Light_Arm_Slim", "Road_Light_Head_Slim", "Road_Light_Pole_Toy", "Road_Light_Arm_Toy", "Road_Light_Head_Toy", "Station_Blocks", "Station_Globes", "Body_Suit_A", "Body_Suit_B", "Body_Smart", "Body_Straw", "Deer_Neck", "Deer_Arm", "Deer_Thigh", "Deer_Shin", "Wall_Grass", "Wall_Weeds", "Vine", "Street_Clock", "Box_Planter", "Flower_Tub", "Milk_Cans", "Notice_Board", "Flower_Baskets", "Roof_Aerial", "Roof_Dish", "Body_Long", "Body_Tee", "Body_Summer", "Body_Puffer", "Body_Scarf", "Person_Calf", "Person_Shoe", "Person_Upper", "Person_Fore_A", "Person_Fore_B", "Person_Fore_C", "Person_Bare_A", "Person_Bare_B", "Person_Bare_C", "Phone",
		"Glass_Panel", "Glass_Pair", "Modern_Panel", "Modern_Pair", "Glass_Corner_Panel",
		"Toy_Buttons", "Toy_Bluebell", "Toy_Thistle", "Toy_Larkspur", "Toy_Heron", "Toy_Buffalo", "Toy_Damselfly", "Toy_Peregrine", "Toy_Moonbeam", "Toy_Whisper", "Toy_Glacier", "Toy_Meteor",
		"Blank_Trio", "Blank_High", "Blank_Tall", "Pane_Trio", "Pane_High", "Pane_Tall", "Balcony_Trio", "Balcony_High", "Balcony_Tall", "Low_Blank_Trio", "Low_Pane_Trio", "Corner_High", "Corner_Tall", "Foot_Trio", "Foot_Pair", "Roof_Nine", "Roof_Four", "Brick_Six", "Brick_Trio", "Brick_Tall_Pair", "Tall_Foot",
		"North_Gable", "North_Gable_Glass", "North_Gallery", "North_Porch", "North_Spire", "Arcade", "Wind_Tower", "Sun_Grid", "Claustra", "Louvres", "Sun_Fins", "Green_Edge", "Plain_Block",
		"North_Boards", "North_Pane", "Boards_Pane_Tall", "Boards_Pane_High", "Louvres_Six", "Louvres_Tall", "Claustra_Six", "Claustra_Tall", "Sun_Grid_Six", "Sun_Grid_Tall", "Sun_Fins_Six", "Sun_Fins_Tall", "Green_Pair", "Adobe_Window_Tall", "Hut_Blank_Tall", "Station_Wave", "Station_Wave_Part",
		"Local_Hangar_Cold_Small", "Local_Hangar_Cold_Middle", "Local_Hangar_Cold_Large", "Local_Hangar_Desert_Small", "Local_Hangar_Desert_Middle", "Local_Hangar_Desert_Large", "Local_Hangar_Rain_Small", "Local_Hangar_Rain_Middle", "Local_Hangar_Rain_Large", "Local_Bay_City_Cold", "Local_Bay_City_Desert", "Local_Bay_City_Desert_Porch", "Local_Bay_City_Rain", "Local_Bay_City_Rain_High", "Local_Bay_Large_Cold", "Local_Bay_Large_Desert", "Local_Bay_Large_Desert_Porch", "Local_Bay_Large_Rain", "Local_Bay_Large_Rain_High", "Local_End_Cold", "Local_End_Desert", "Local_End_Rain",
		"Lane_Cloth", "Lane_Arch",
		"Stairs_Cold", "Stairs_Desert", "Stairs_Rain", "Stairs_Toy", "Footbridge_Cold", "Footbridge_Desert", "Footbridge_Rain", "Footbridge_Toy",
		"Statue_Cold", "Statue_Desert", "Statue_Rain", "Statue_Toy", "Owner_Statue_Cold", "Owner_Statue_Desert", "Owner_Statue_Rain", "Owner_Statue_Toy", "Track_Pole", "Track_Span",
		"Horse", "Horse_Head", "Donkey_Head", "Ox_Body", "Ox_Head", "Horse_Arm", "Horse_Thigh", "Horse_Shin", "Harness", "Harness_Small", "Yoke", "Toy_Horse", "Cart_Shafts", "Cart_Reins", "Cart_Dray", "Cart_Van", "Cart_Carriage", "Cart_Shade", "Cart_Hoop", "Cart_Toy",
		"Sparrow", "Starling", "Pelican", "Crane", "Lark", "Mayfly", "Jackdaw", "Plover", "Sandpiper", "Bustard", "Siskin", "Martlet", "Toucan", "Condor", "Hawkmoth", "Merlin", "Tern", "Nightingale", "Goldcrest", "Falcon", "Dove", "Hummingbird", "Kingfisher", "Snowy_Owl", "Partridge", "Wide_Windows", "Cargo_Door", "Pelican_Left", "Pelican_Right", "Dove_Nose", "Tilt_Engine", "Jet_Round", "Jet_Thin", "Jet_Teeth", "Prop_Six", "Prop_Eight", "Rotor_Five", "Gear_Six",
		"Terminal_Fold", "Terminal_Fold_End", "Tower_On_Roof", "Terminal_Wave", "Terminal_Wave_End", "Stag_Beetle", "Grasshopper", "Glowworm", "Silkworm", "Silkworm_Back", "Ant_Bus", "Butterfly_Bus", "Chiffchaff", "Redstart", "Robin_Van", "Pony", "Yak", "Musk_Ox", "Ibex", "Reindeer", "Smooth_Trailer", "Larch_Tram", "Rowan_Tram", "Willow_Tram", "Ginkgo_Tram", "Primrose", "Foxglove", "Gentian", "Edelweiss", "Clover", "Aspen", "Arrow_Coach", "Quick_Hopper", "Quick_Silo", "Quick_Van", "Quick_Flat", "Quick_Tank", "Quick_Stable", "Porpoise", "Pilchard", "Swordfish", "Manatee", "Fin_Whale", "Petrel", "Kittiwake", "Beluga", "Flying_Fish", "Bowhead", "Marlin", "Stiff_Sail", "Rotor_Sail",
		"Cab_Brass", "Cab_Round", "Cab_Modern", "Cab_Tram", "Cab_Steam", "Cab_Desk", "Cab_Wheelhouse", "Cab_Bridge", "Cab_Cockpit", "Cab_Toy", "Cab_Needle", "Cab_Wheel_Brass", "Cab_Wheel_Round", "Cab_Wheel_Modern", "Cab_Wheel_Toy", "Cab_Helm", "Cab_Crank", "Cab_Regulator", "Cab_Lever", "Cab_Yoke",
	};
	static_assert(std::size(OTHER) == piece::DRIVER_HOOD - piece::WINDOW);
	if (i >= piece::DRIVER_HOOD && i < piece::GLASS_MAIN) return {"Hood_" + PieceAt(BodyOfHood(i)).name};
	static constexpr const char *LARGE[] = {"Glass_Main", "Glass_Main_Top", "Glass_Wing", "Glass_Wing_Top", "Glass_End", "Glass_End_Top", "Garden_Thing", "Garden_Basin", "Garden_Bed", "Garden_Rows", "Museum_Main", "Museum_Main_Top", "Museum_Right", "Museum_Right_Top", "Museum_Side", "Museum_Side_Top", "Museum_Thing", "View_Tower", "View_Tower_Low", "View_Tower_High", "View_Tower_Top"}, *WORLDS[] = {"Mild", "North", "Desert", "Jungle", "Toy"};
	static_assert(std::size(LARGE) * std::size(WORLDS) == piece::GARDEN_LAWN - piece::GLASS_MAIN);
	if (i == piece::GARDEN_LAWN) return {"Garden_Lawn"};
	if (i >= piece::GLASS_MAIN && i < piece::GARDEN_LAWN) { const int k = i - piece::GLASS_MAIN; return {std::string(LARGE[k / 5]) + "_" + WORLDS[k % 5] + (k / 5 == 14 || k / 5 == 15 ? "_Left" : "")}; }
	if (i >= piece::SITTER_HAT && i < piece::COUNT) return {std::array{"Sitter_Hat", "Sitter_Cap", "Window_Folk", "Window_Folk_Cap", "Coach_House", "Coach_House_Log", "Coach_House_Clay", "Coach_House_Hut", "Coach_House_Toy", "Garage", "Garage_Log", "Garage_Clay", "Garage_Hut", "Garage_Toy", "Coach_Way"}[i - piece::SITTER_HAT]};
	if (IsSoft(i)) { const SoftLook &l = LookOf(i); return {"Soft_" + PieceAt(l.body).name.substr(5) + (i < piece::SOFT_GENT + piece::BODY_KINDS ? "" : l.head ? "_" + std::to_string(l.head) : "_Bare")}; } // throws: no, because all names of bodies begin with "Body_".
	if (i >= piece::BODY_CHEST && i < piece::SOFT_GENT) return {PieceAt(piece::BodyOf((i - piece::BODY_CHEST) % piece::BODY_KINDS)).name + (i < piece::BODY_HEAD ? "_Chest" : "_Head")};
	if (i < piece::ROOFS) for (int b = 0; b < BODIES; b++) for (int f = 0; f < FINISHES; f++) if (Allows(static_cast<Body>(b), static_cast<Finish>(f)) && WallPiece(b, f) == i) return {std::string("Wall_") + BODY[b] + "_" + FINISH[f]};
	if (i < piece::FEET) return {std::string("Roof_") + BODY[(i - piece::ROOFS) / COVERS] + "_" + COVER[(i - piece::ROOFS) % COVERS]};
	if (i < piece::WINDOW) return {std::string("Foot_") + BODY[i - piece::FEET]};
	const bool leaves = (i >= piece::WALL_GRASS && i <= piece::VINE) || i == piece::BOX_PLANTER || i == piece::FLOWER_TUB || i == piece::FLOWER_BASKETS || (i >= piece::CATTAILS && i <= piece::DUNE_GRASS) || i == piece::LILIES || i == piece::HEDGE_LONG || i == piece::FIELD_HEDGE || i == piece::WILD_VERGE || i == piece::BRAMBLE || i == piece::BORDER || i == piece::SHUTTERS_BOX || i == piece::FLOWER_RING || i == piece::FLOWER_STAND || i == piece::VEGETABLES || i == piece::BEANS || i == piece::WALL_FRUIT || i == piece::WALL_ROSES || i == piece::ROSE_ARCH || i == piece::FLOWER_ARCH || i == piece::PLANTER || i == piece::MOONBERRY || i == piece::YARN_PLANT || i == piece::CITRUS || i == piece::CITRUS_GREEN || i == piece::RUBBER_TREE || i == piece::IVY || i == piece::HEDGE || i == piece::BUSH || i == piece::FLOWERS || i == piece::FLOWER_BOX || i == piece::POTS || (i >= piece::OAK && i < piece::BOULDER) || i == piece::TUB || (i >= piece::BEECH && i < piece::BARE && i != piece::CACTUS && i != piece::LOLLY && i != piece::CONE) || i == piece::HAY || i == piece::CART || i == piece::BELT_GOODS || (i >= piece::CROP_GREEN && i <= piece::STOOK);
	return {OTHER[i - piece::WINDOW], leaves};
}

int TreePiece(Wild kind, bool snow, bool dying, uint32_t pick)
{
	switch (kind) {
		case Wild::Bush: return snow ? piece::HAZEL_SNOW : pick % 4 == 0 ? piece::GORSE : piece::HAZEL;
		case Wild::Cactus: return piece::CACTUS;
		case Wild::Lolly: return piece::LOLLY;
		case Wild::Cone: return piece::CONE;
		case Wild::Pine: case Wild::Spruce:
			if (dying) return piece::BARE_SPRUCE;
			return kind == Wild::Pine ? (snow ? piece::PINE_SNOW : piece::PINE) : snow ? piece::SPRUCE_SNOW : piece::SPRUCE;
		default: break;
	}
	/* A palm keeps its leaves until it falls. */
	if (dying && kind != Wild::Palm) return piece::BARE;
	switch (kind) {
		case Wild::Tall: return piece::BEECH;
		case Wild::Willow: return snow ? piece::WILLOW_SNOW : piece::WILLOW;
		case Wild::Birch: return snow ? piece::BIRCH_SNOW : piece::BIRCH;
		case Wild::Palm: return piece::PALM;
		case Wild::Acacia: return piece::ACACIA;
		case Wild::Jungle: return piece::JUNGLE;
		default: return !snow && pick % 8 == 3 ? piece::APPLE : piece::OAK; // One of eight is a wild apple, for its blossom.
	}
}

int OfWorld(int index, Clime clime, bool dry)
{
	const int look = PortLook(clime, dry);
	if (look < 0) return index;
	switch (index) {
		case piece::STAIRS: return piece::STAIRS_COLD + look;
		case piece::FOOTBRIDGE: return piece::FOOTBRIDGE_COLD + look;
		case piece::STATUE: return piece::STATUE_COLD + look;
		case piece::OWNER_STATUE: return piece::OWNER_STATUE_COLD + look;
		default: return index;
	}
}

int SeasonalOf(int index)
{
	switch (index) {
		case piece::OAK: return 1;
		case piece::BEECH: return 2;
		case piece::BIRCH: case piece::BIRCH_SNOW: case piece::POPLAR: return 3;
		case piece::WILLOW: case piece::WILLOW_SNOW: return 4;
		case piece::APPLE: return 5;
		case piece::HAZEL: case piece::HAZEL_SNOW: return 6;
		case piece::VINE: return 7;
		default: return 0;
	}
}

int LampOf(int year, Clime clime)
{
	if (clime == Clime::Toy) return piece::LAMP_TOY;
	return year < 1885 ? piece::LAMP_OIL : year < 1935 ? piece::STREET_LAMP : year < 1972 ? piece::LAMP_SWAN : year < 2008 ? piece::LAMP_SLIM : piece::LAMP_FLAT;
}

bool SmallFromAfar(int i)
{
	using namespace piece;
	if (i >= CHIMNEY && i < VANE) return true;
	for (int k : {DORMER, GARDEN_SHED, GLASS_HOUSE, RAIL_PLAIN, RAIL_TIMBER, RAILING, RAILING_POST, PARAPET_POST, PARAPET_LAMP, CITY_CORNICE_CORNER, CROSS, COPING, BALUSTRADE_POST, HUT_DECK, HUT_DECK_OPEN, CITY_FOOT, FOOT_TRIO, FOOT_PAIR, MODERN_EDGE, MODERN_EDGE_CORNER}) if (i == k) return true;
	return false;
}

bool LiesFlat(int i)
{
	using namespace piece;
	if (i >= DRESS_BLIND && i < DRESS_OPEN) return true; // Behind glass.
	if (i >= MURAL_TRAIN && i <= MURAL_FLOWERS) return true;
	if ((i >= GREAT_GROUND && i < GREAT_LAKE) || i == GARDEN_LAWN) return true;
	for (int k : {SITE_GROUND, PAVING, WORN, FURROWS, PARK_LINE, LAWN, PATIO, STONE_PATH, LIGHT_PATH, LEAF_LINE, TRAM_LINE, HOPSCOTCH, CIRCLE, PEBBLES, EDGE, ROAD_DEPOT_GROUND, TRAM_DEPOT_GROUND, WILD_VERGE, WALL_GRASS, WALL_WEEDS}) if (i == k) return true;
	return false;
}

int DetailOf(int i)
{
	if (i >= piece::COACH_HOUSE) return i == piece::COACH_WAY ? 2 : 1;
	if (i == piece::TRACK_POLE || i == piece::TRACK_SPAN) return i == piece::TRACK_POLE ? 2 : 3;
	if (i >= piece::TERMINAL_FOLD && i <= piece::TERMINAL_WAVE_END) return 0;
	if (i >= piece::SPARROW && i <= piece::GEAR_SIX) return i <= piece::PARTRIDGE || (i >= piece::PELICAN_LEFT && i <= piece::DOVE_NOSE) ? 0 : 1;
	if (i >= piece::GLASS_PANEL && i < piece::BODY_CHEST) return i == piece::LANE_CLOTH || (i >= piece::STAIRS_COLD && i <= piece::STATUE_TOY) ? 1 : 0;
	if (i >= piece::BODY_SUIT_A) return i == piece::VINE || i == piece::STREET_CLOCK ? 2 : 3;
	if (i >= piece::STATION_BLOCKS) return 0;
	if (i >= piece::LOAD_BUNKER) return i <= piece::LOAD_VAULT ? 2 : 1;
	if (i >= piece::CAR_TALL) return 1;
	if (i >= piece::LAMP_TOY) return i == piece::LAMP_TOY ? 2 : 1;
	if (i >= piece::PORT_STORE_LOG) return 0;
	if (i >= piece::HARBOUR_SIDE) return i == piece::WALL_GEAR || i == piece::HANGAR_WORK ? 3 : i == piece::TERMINAL_CLOCK ? 0 : 2;
	if (i >= piece::TOY_AXLE) return 0;
	if (i >= piece::VIEW_DECK) return i <= piece::VIEW_RAIL ? 2 : 3;
	if (i < piece::WINDOW) return 0;
	if (i >= piece::GREAT_BAY) return 0;
	if (i >= piece::DRESS_BLIND) return 3;
	if (i >= piece::MURAL_TRAIN) return 2;
	if (i >= piece::DEPOT_WOOD) return i == piece::SHED_LEAF ? 1 : 0;
	if (i >= piece::HUT_BLANK) return i == piece::HUT_POST ? 2 : i == piece::HUT_DECK || i == piece::HUT_DECK_OPEN ? 1 : i == piece::HUT_STEPS ? 2 : 0;
	if (i >= piece::LAMP_OIL) return 2;
	if (i >= piece::FIELD_POST) return i == piece::FIELD_HEDGE || i == piece::DRY_WALL || i == piece::CRASH_RAIL || i == piece::TALL_LAMP ? 2 : 3;
	if (i >= piece::PEBBLES) return i == piece::BANK_BOULDERS ? 2 : 3;
	if (i >= piece::SITE_GROUND) {
		if (i == piece::SITE_STRING || i == piece::BARROW || i == piece::CEMENT_BAGS || i == piece::STRONG_BOX || i == piece::ROAD_CONE || (i >= piece::HAMMER && i <= piece::HAND_FLAG) || i == piece::CONFETTO || i == piece::STATUE_BED) return 3;
		return i == piece::SITE_GROUND || i == piece::POST_WOOD || i == piece::POST_STEEL || i == piece::JOIST_WOOD || i == piece::JOIST_STEEL || i == piece::RAFTERS || i == piece::SCAFFOLD || i == piece::SCAFFOLD_NET || i == piece::OWNER_STATUE ? 0 : i == piece::BRICK_PALLET || i == piece::PRIVY || i == piece::BUNTING || i == piece::EARTH_HEAP || i == piece::CLAY_TUBES || i == piece::TAR_POT || i == piece::LOAD_BOX || i == piece::LOAD_PEN || i == piece::KNEE_WOOD || i == piece::SCAFFOLD_LADDER ? 2 : 1;
	}
	if (i >= piece::CANOPY_TILE) return 0;
	if (i >= piece::LOG_BLANK) return i >= piece::SHEEP ? 3 : 0;
	if (i >= piece::ROW_BOAT) return i == piece::JETTY || i == piece::JETTY_HEAD || i == piece::BOAT_HUT || i == piece::BEACH_HUT ? 2 : 3;
	if (i >= piece::ADOBE_BLANK) return i <= piece::ADOBE_DOME ? 0 : i == piece::SHADE_CLOTH || i == piece::ADOBE_POST ? 2 : 1;
	if (i >= piece::HEDGE_LONG) return i == piece::PICKETS_LONG || i == piece::BORDER || i == piece::PADDLING_POOL || i == piece::SLED || i == piece::GRILL || (i >= piece::FLOWER_STAND && i <= piece::MENU_BOARD) || i == piece::CLAY_JARS ? 3 : 2;
	if (i >= piece::GARDEN_SHED) return i <= piece::GLASS_HOUSE ? 1 : i <= piece::GARDEN_WALL || i == piece::PATIO || i >= piece::AWNING_PLAIN || i == piece::WALL_FRUIT || i == piece::WALL_ROSES ? 2 : 3;
	if (i >= piece::LIGHT_POOL) return 0;
	if (i >= piece::SIGN_GIVE) return i <= piece::SIGN_BEND_LEFT || i == piece::LAND_POST ? 2 : i == piece::DOOR_SHAFT || i == piece::DOOR_TOP || i == piece::HALL_VAULT || i == piece::HALL_BEAM ? 0 : 1;
	if (i >= piece::AIRSHIP) return i >= piece::LOAD_BAND && i <= piece::LOAD_PIANO ? 2 : i == piece::CLOD || i == piece::WARNING_FENCE || i == piece::PERISCOPE ? 1 : 0;
	if (i >= piece::HEAD_BADGE) return i == piece::HEAD_FRAME ? 0 : 1;
	if (i >= piece::STATION_HALT) return 0;
	if (i >= piece::BODY_GENT) return 3;
	if (i >= piece::LIGHT_TOWER) return i == piece::LIGHT_FENCE || i == piece::LIGHT_GATE || i == piece::LIGHT_BOAT || i == piece::MAST_FENCE || i == piece::MAST_GATE || i == piece::MAST_CABLE ? 2 : i == piece::LIGHT_PATH || i == piece::LIGHT_GARDEN ? 3 : i == piece::MAST_FOOT || i == piece::MAST_DISH || i == piece::MAST_FLOOR ? 1 : 0;
	if (i >= piece::LEAF_ROAD) return i == piece::LEAF_LINE || i == piece::LEAF_JOINT || i == piece::LEAF_WARN ? 3 : i == piece::LEAF_FENDER || i == piece::LEAF_LIGHT || i == piece::LEAF_TRAM || i == piece::LEAF_SILL ? 2 : i == piece::LEAF_TIP || i == piece::LEAF_TAIL || i == piece::LEAF_WEIGHT || i == piece::LEAF_PIT ? 1 : 0;
	if (i >= piece::BEAM_TYRE) return i <= piece::BEAM_BOGIE || i == piece::GLIDE_SKI ? 1 : 0;
	if (i >= piece::BEAM_FOOT) return i == piece::SWITCH_BEAM || i == piece::LIFT_BEAM || i == piece::WAY_FLOOR || i == piece::POWER_HUT ? 0 : i == piece::BEAM_END || i == piece::GLIDE_END ? 1 : i == piece::GLIDE_COILS ? 2 : 3;
	if (i >= piece::ROAD_DEPOT_HALL) return i <= piece::TRAM_DEPOT_FRONT || i == piece::ROAD_DEPOT_GROUND || i == piece::TRAM_DEPOT_GROUND || i == piece::YARD_HOUSE || i == piece::YARD_STORE ? 0 : i == piece::ROAD_DEPOT_LEAF || i == piece::BAY_ISLAND || i == piece::BAY_ROOF || (i >= piece::ROAD_LIGHT_POLE && i <= piece::TRAM_LINE) ? 1 : i == piece::STOP_SHELTER || i == piece::STOP_SHELTER_GLASS || i == piece::LOAD_SHED ? 2 : 3;
	if (i >= piece::GEAR_TWO_LOW) return 1;
	if (i >= piece::STRIP_LAMP) return i <= piece::GLIDE_LAMP || i == piece::AIR_CONE || i == piece::EXTINGUISHER || i == piece::DOOR_STEP || i == piece::MARSHAL || i == piece::TERMINAL_FOLK || i == piece::TERMINAL_PARASOL ? 3 : (i >= piece::BRIDGE_ROOM && i <= piece::PUSH_TRUCK) || i == piece::GLIDE_AERIAL || i == piece::RAMP_MAST || i == piece::TERMINAL_PORCH || i == piece::TERMINAL_SIGN || i == piece::RADAR_DISH ? 1 : 0;
	if (i >= piece::RIG_DECK) return i == piece::RIG_EDGE || i == piece::RIG_LAMP || i == piece::RIG_STAIR || i == piece::RIG_ARM || i == piece::RIG_PIPES || i == piece::RIG_BLOCK || i >= piece::WINDSOCK_POLE ? 1 : 0;
	if (i >= piece::DANDELION) return i >= piece::PROP_TWO && i <= piece::GEAR_FOUR ? 1 : 0;
	if (i >= piece::DOCK_WOOD) return i == piece::GULL || i == piece::ROPE_COIL || i == piece::RING_POST || i == piece::CRANE_RAIL ? 3 : i == piece::QUAY_RAIL || i == piece::GANGWAY || i == piece::CRANE_ROPE || i == piece::CRANE_HOOK || i == piece::DOCK_SHELTER || i == piece::BOAT_RIBS ? 1 : 0;
	if (i >= piece::OTTER) return i == piece::RADAR ? 2 : i >= piece::PADDLE_WHEEL && i != piece::SHIP_CRANE ? 1 : 0;
	if (i >= piece::CANAL_EDGE) return i == piece::CANAL_POST || i == piece::MILESTONE || i == piece::DUCK || i == piece::LILIES ? 3 : i == piece::LOCK_LADDER ? 2 : i == piece::LOCK_QUOIN || i == piece::LOCK_LAMP || i == piece::AQUEDUCT_END ? 1 : 0;
	if (i >= piece::MOTOR_BOGIE) return i <= piece::DISC_AXLE ? 1 : 0;
	if (i >= piece::MOLEHILL) return i == piece::MOLEHILL || (i >= piece::BADGER && i <= piece::BADGER_BACK) || i == piece::MARIGOLD || i == piece::MARIGOLD_TENDER ? 0 : 1;
	if (i == piece::DORMER || (i >= piece::CHIMNEY && i < piece::VANE) || (i >= piece::OAK && i < piece::HAZEL)) return 1;
	if ((i >= piece::CANOPY && i <= piece::CANOPY_SLIM_POSTS) || i == piece::STAIRS || i == piece::FOOTBRIDGE || (i >= piece::BEECH && i < piece::BRICK_BLANK)) return 1;
	if (i >= piece::WHEEL_SPOKES) return i <= piece::BUS_DOOR || (i >= piece::BED_FLOOR && i <= piece::ROLL_LOAD) ? 2 : 1;
	if (i >= piece::STAND) return i <= piece::STAND_CORNER || i == piece::LAWN ? 0 : i == piece::LIGHT_MAST || i == piece::BANDSTAND || i == piece::KIOSK || i == piece::FOUNTAIN || i == piece::STATUE || i == piece::SCORE_BOARD ? 1 : 2;
	if (i >= piece::PLANTER) return i == piece::MARKET_SIGN || i == piece::PLANTER || i == piece::SUN_PANELS ? 2 : 3;
	if (i >= piece::MODERN_BASE) return i >= piece::LIFT_RAIL ? 1 : 0;
	if (i >= piece::STONE_PORCH) return i == piece::FLAG_POLE || i == piece::FLAG || i == piece::ROOF_HUT || i == piece::ROOF_TANK || i == piece::CLOCK_GABLE || i == piece::GRAND_STEPS ? 1 : i == piece::HORN_SIGN || i == piece::CARE_SIGN ? 2 : i == piece::POST_BOX || i == piece::STALL ? 3 : 0;
	if (i >= piece::CITY_FOOT) return i == piece::CITY_CORNICE_CORNER || i == piece::BALUSTRADE_POST || i == piece::COPING ? 1 : 0;
	if (i >= piece::BUTTONS) return i == piece::MOONBERRY || i == piece::YARN_PLANT ? 3 : i == piece::BREEZE_BODY || i == piece::TOY_TOWER ? 0 : 1;
	if (i >= piece::POND) return i == piece::FRUIT_BOXES || i == piece::RUBBER_SHEETS ? 3 : i == piece::TOWN_TANK ? 0 : 1;
	if (i >= piece::PORT_LEGS) return i == piece::BOLLARD || i == piece::MIXER || i == piece::PAPER_ROLLS || i == piece::ROOF_VENT ? 3 : 1;
	if (i >= piece::SAW_TOOTH) return i <= piece::FURNACE ? 0 : i >= piece::BOAT ? 3 : 1;
	if (i >= piece::TANK) return i == piece::ROLLERS || i == piece::LOG || i == piece::SAW_BENCH || i == piece::PLANKS || i == piece::STONES || i == piece::TIMBER_CART ? 3 : 1;
	if (i >= piece::TRUSS) return i == piece::RAIL_PLAIN || i == piece::RAIL_TIMBER || i == piece::HANGER || (i >= piece::MAST && i <= piece::WIRE) ? 1 : 0;
	if (i >= piece::ARCH_WINDOW) return i == piece::BUTTRESS || i == piece::CROSS ? 1 : i >= piece::TABLE ? 3 : 2;
	if (i >= piece::ARCH) return i == piece::PARAPET_LAMP || i == piece::RAILING || i == piece::RAILING_POST || i == piece::PARAPET_POST ? 1 : 0;
	if (i >= piece::SIGNAL_POST) return i == piece::DEPOT_FRONT ? 0 : i == piece::SIGNAL_PLATE || i == piece::SIGNAL_ARROW || i == piece::DEPOT_SIGN ? 2 : 1;
	if (i >= piece::KESTREL) return i == piece::KESTREL || (i >= piece::COACH && i <= piece::GRAIN_WAGON) || i >= piece::LOAD_LUMPS ? 0 : 1;
	if (i >= piece::CROP_GREEN && i <= piece::FURROWS) return 1;
	if (i >= piece::COW || (i >= piece::PAVING && i <= piece::CART)) return 3;
	if (i == piece::CORNICE || i == piece::WORKS_FOOT || i == piece::RAILS) return 2;
	if (i >= piece::BRICK_BLANK) return i < piece::STACK_FOOT ? 0 : 1;
	if (i < piece::PICKETS || i == piece::HEDGE || i == piece::STREET_LAMP || i == piece::HAZEL || i == piece::GORSE || (i >= piece::BOULDER && i < piece::STUMP) || i == piece::EDGE || i == piece::PLATFORM_LAMP) return 2;
	return 3;
}

const Plan &PlanOf(Body body)
{
	static const std::vector<Plan> plans = MakePlans();
	return plans[static_cast<int>(body)];
}

} // namespace rv::art

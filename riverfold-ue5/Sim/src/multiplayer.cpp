// Riverfold: what the host and the guests share. See multiplayer.h.
#include "rv/multiplayer.h"
#include "rv/safe.h"

namespace rv::online {

/* ---------------------------------------------------------------- Messages */

static uint32_t SizeAt(const std::vector<uint8_t> &b, size_t at) { return uint32_t(b[at]) | uint32_t(b[at + 1]) << 8 | uint32_t(b[at + 2]) << 16 | uint32_t(b[at + 3]) << 24; }

bool Inbox::TooLarge() const { return this->bytes.size() - this->at >= 4 && SizeAt(this->bytes, this->at) > this->most; }

bool Inbox::Add(const uint8_t *more, size_t count)
{
	if (this->at > 0 && (this->at == this->bytes.size() || this->at > 65536)) { this->bytes.erase(this->bytes.begin(), this->bytes.begin() + long(this->at)); this->at = 0; }
	this->bytes.insert(this->bytes.end(), more, more + count);
	return !this->TooLarge();
}

bool Inbox::Next(std::vector<uint8_t> &message)
{
	const size_t left = this->bytes.size() - this->at;
	if (left < 4 || this->TooLarge()) return false;
	const size_t size = SizeAt(this->bytes, this->at);
	if (left - 4 < size) return false;
	const auto from = this->bytes.begin() + long(this->at + 4);
	message.assign(from, from + long(size));
	this->at += 4 + size;
	return true;
}

/* ---------------------------------------------------------------- What a command does */

namespace {
template <class... F> struct Each : F... { using F::operator()...; };
template <class... F> Each(F...) -> Each<F...>;
}

std::string TextOf(const Command &command)
{
	return std::visit(Each{
		[](const Sculpt &) { return "shapes the land"; },
		[](const Build &c) { return c.draft.kind == Kind::Road ? "builds a road" : c.draft.kind == Kind::Canal ? "digs a canal" : "builds tracks"; },
		[](const DeepenRiver &) { return "deepens a river"; },
		[](const Remove &) { return "removes something"; },
		[](const Undo &) { return "undoes something"; },
		[](const Redo &) { return "does something again"; },
		[](const PlantTrees &) { return "plants trees"; },
		[](const FellTrees &) { return "fells trees"; },
		[](const PaintGround &) { return "paints the ground"; },
		[](const FillMap &c) { return c.towns ? "fills the map with towns" : "fills the map with industries"; },
		[](const BuildStation &) { return "builds at a station"; },
		[](const StationCommand &) { return "changes a station"; },
		[](const NewBridge &) { return "renews a bridge"; },
		[](const ChangeRail &) { return "changes the kind of track"; },
		[](const ChangeRoad &) { return "changes a road"; },
		[](const BuildRing &) { return "builds a roundabout"; },
		[](const DriveSide &) { return "chooses the side of the road"; },
		[](const BuildRoads &c) {
			switch (c.draft.tool) {
				case RoadTool::Yard: case RoadTool::TramYard: return "builds a depot";
				case RoadTool::Point: return "places a waypoint";
				case RoadTool::Rule: return "changes a crossing";
				default: return "removes a depot or a waypoint";
			}
		},
		[](const TrafficCommand &c) {
			return std::visit(Each{
				[](const BuyRoad &) { return "buys a vehicle"; },
				[](const SellRoad &) { return "sells a vehicle"; },
				[](const CopyRoad &) { return "copies a vehicle"; },
				[](const RunTrain &r) { return r.run ? "starts a vehicle" : "stops a vehicle"; },
				[](const SendToDepot &) { return "sends a vehicle to a depot"; },
				[](const SetOrders &) { return "changes orders"; },
				[](const UseOrders &) { return "changes orders"; },
				[](const CarsRule &) { return "changes the private cars"; },
				[](const auto &) { return "changes something about vehicles"; },
			}, c);
		},
		[](const Clear &) { return "clears an area"; },
		[](const PutSign &c) { return c.text.empty() ? "removes a sign" : "puts up a sign"; },
		[](const PutMark &) { return "places something in the landscape"; },
		[](const KeepDrafts &c) { return c.drafts.empty() ? "throws a drawing away" : "keeps a drawing for later"; },
		[](const BuyLand &c) { return c.sell ? "sells land" : "buys land"; },
		[](const BuildRails &c) {
			switch (c.draft.tool) {
				case RailTool::Junction:
				case RailTool::Signal: return "places signals";
				case RailTool::Depot: return "builds a depot";
				case RailTool::Waypoint: return "places a waypoint";
				default: return "removes signals or a depot";
			}
		},
		[](const TrainCommand &c) {
			return std::visit(Each{
				[](const BuyTrain &) { return "buys vehicles"; },
				[](const SellCars &) { return "sells vehicles"; },
				[](const CopyTrain &) { return "copies a train"; },
				[](const RunTrain &r) { return r.run ? "starts a train" : "stops a train"; },
				[](const SendToDepot &) { return "sends a train to a depot"; },
				[](const SetOrders &) { return "changes orders"; },
				[](const UseOrders &) { return "changes orders"; },
				[](const auto &) { return "changes something about trains"; },
			}, c);
		},
		[](const Deepen &) { return "makes the water deeper"; },
		[](const BuildHarbour &c) { return c.draft.tool == HarbourTool::Shipyard ? "builds a shipyard" : c.draft.tool == HarbourTool::Buoy ? "places a buoy" : "removes a shipyard or a buoy"; },
		[](const ShipCommand &c) {
			return std::visit(Each{
				[](const BuyShip &) { return "buys a ship"; },
				[](const SellShip &) { return "sells a ship"; },
				[](const CopyShip &) { return "copies a ship"; },
				[](const RunTrain &r) { return r.run ? "starts a ship" : "stops a ship"; },
				[](const SendToDepot &) { return "sends a ship to a shipyard"; },
				[](const SetOrders &) { return "changes orders"; },
				[](const UseOrders &) { return "changes orders"; },
				[](const auto &) { return "changes something about ships"; },
			}, c);
		},
		[](const PlaneCommand &c) {
			return std::visit(Each{
				[](const BuyPlane &) { return "buys an aircraft"; },
				[](const SellPlane &) { return "sells an aircraft"; },
				[](const CopyPlane &) { return "copies an aircraft"; },
				[](const PutPoint &) { return "puts down a point for aircraft"; },
				[](const DropPoint &) { return "takes away a point for aircraft"; },
				[](const CloseAirport &p) { return p.closed ? "closes an airport for landings" : "opens an airport for landings"; },
				[](const RunTrain &r) { return r.run ? "lets an aircraft fly again" : "holds an aircraft on the ground"; },
				[](const SendToDepot &) { return "sends an aircraft to a hangar"; },
				[](const SetOrders &) { return "changes orders"; },
				[](const UseOrders &) { return "changes orders"; },
				[](const auto &) { return "changes something about aircraft"; },
			}, c);
		},
		[](const StoryCommand &c) {
			return std::visit(Each{
				[](const PressButton &) { return "reads on"; },
				[](const Sandbox &) { return "plays without the rules"; },
				[](const BeginStory &) { return "starts the scenario"; },
				[](const auto &) { return "changes the scenario"; },
			}, c);
		},
		[](const ScriptCommand &c) { return std::holds_alternative<PutScript>(c) ? "brings a story or a rival" : "changes a story or a rival"; },
		[](const TownCommand &c) {
			return std::visit(Each{
				[](const FoundTown &) { return "founds a town"; },
				[](const AskTown &) { return "asks a town for something"; },
				[](const DrawDistrict &) { return "draws a district"; },
				[](const ChangePlot &) { return "changes a plot"; },
				[](const BuildGreat &) { return "pays for a great work"; },
				[](const auto &) { return "changes something about a town"; },
			}, c);
		},
		[](const EconomyCommand &c) {
			return std::visit(Each{
				[](const StartCompany &) { return "starts a company"; },
				[](const Borrow &) { return "borrows money"; },
				[](const Repay &) { return "pays back money"; },
				[](const PlaceHead &) { return "builds the headquarters"; },
				[](const BuyCompany &) { return "buys a company"; },
				[](const GiveMoney &) { return "gives money away"; },
				[](const AskToShare &) { return "asks another company to share"; },
				[](const FoundIndustry &) { return "builds an industry"; },
				[](const SearchIndustry &) { return "searches for a mine or a well"; },
				[](const ChangeSetting &) { return "changes the rules of the game"; },
				[](const CloseCompany &) { return "closes a company"; },
				[](const auto &) { return "changes the look of the company"; },
			}, c);
		},
		[](const auto &) { return "does something"; },
	}, command.what);
}

template <class T> static bool PlaceIn(const T &c, int32_t &x, int32_t &y)
{
	if constexpr (requires { c.draft.ax; }) { x = c.draft.ax; y = c.draft.ay; return true; }
	else if constexpr (requires { c.ax; }) { x = c.ax; y = c.ay; return true; }
	else if constexpr (requires { c.x; }) { x = c.x; y = c.y; return true; }
	else if constexpr (requires { c.index(); }) return std::visit([&](const auto &one) { return PlaceIn(one, x, y); }, c);
	else return false;
}
bool PlaceOf(const Command &command, int32_t &x, int32_t &y) { return PlaceIn(command.what, x, y); }

/* ---------------------------------------------------------------- Shared */

Party::Party(std::string version, Parallel parallel, Aside aside) : version(std::move(version)), parallel(std::move(parallel)), aside(aside ? std::move(aside) : [](SafeFunction<void()> work) { work(); }) {}

void Party::Hear(const Chat &chat) { if (this->on_chat && !(chat.from && this->muted.contains(chat.from))) this->on_chat(chat); }

void Party::Note(const World &world, const Command &command, const Result &result)
{
	if (!result.ok || std::holds_alternative<Settle>(command.what)) return;
	Deed d;
	d.tick = world.tick; d.player = command.player; d.company = command.company; d.cost = result.cost;
	if (const Person *p = this->Find(command.player)) d.name = p->name;
	d.what = TextOf(command);
	PlaceOf(command, d.x, d.y);
	/* A brush gives many commands. */
	if (!this->deeds.empty()) if (Deed &last = this->deeds.back(); last.player == d.player && last.company == d.company && last.what == d.what && std::holds_alternative<Sculpt>(command.what)) { last.cost += d.cost; last.tick = d.tick; return; }
	this->deeds.push_back(std::move(d));
	if (this->deeds.size() > 1000) this->deeds.pop_front();
}

} // namespace rv::online

// The tools for stations, depots and signals, and the window for trains.
#include "RvPlayer.h"
#include "RvWorld.h"
#include "rvart/icon.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerController.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

using namespace rv;

static const FLinearColor Panel(0.02f, 0.03f, 0.03f, 0.78f), Pale(0.93f, 0.9f, 0.82f), Warm(1, 0.68f, 0.25f), Blue(0.35f, 0.75f, 1), Red(1, 0.25f, 0.16f), Good(0.45f, 0.85f, 0.4f);
static int32 Mm(double Metres) { return int32(FMath::RoundToInt(Metres * 1000)); }
static FString Text(const std::string& S) { return FString(UTF8_TO_TCHAR(S.c_str())); }
static FString Dollars(int64 Cents) { return TEXT("$ ") + Text(MoneyText(Cents)); }

const TCHAR* SignalName(int32 Kind)
{
	const TCHAR* Names[] = {TEXT("path"), TEXT("block"), TEXT("entrance"), TEXT("exit"), TEXT("combined")};
	return Names[FMath::Clamp(Kind, 0, 4)];
}

/** Stations, depots and signals. The preview shows exactly what a click builds. */
void ARvPlayer::UseRails(const FVector2D& At)
{
	auto* PC = Cast<APlayerController>(GetController());
	auto Hit = [&](const FKey& K) { return PC->WasInputKeyJustPressed(K); };
	const bool bPressed = Hit(EKeys::LeftMouseButton), bDown = PC->IsInputKeyDown(EKeys::LeftMouseButton);
	FRvWish Wish;
	bool bStationGo = false; // The mouse button came up: build the railway station.
	/* B goes through the kinds: for trains, or for what drives on roads. */
	if (Tool == RvStation && Hit(EKeys::B)) { StopSort = (StopSort + 1) % 14; bChain = false; }
	if (Tool == RvDepot && Hit(EKeys::B)) DepotKind = (DepotKind + 1) % 5;
	if (Tool == RvStation && StopSort)
	{
		if (StopSort < 8 && Hit(EKeys::R)) Bays = FMath::Min(10, Bays + 1);
		if (StopSort < 8 && Hit(EKeys::F)) Bays = FMath::Max(1, Bays - 1);
		if ((StopSort == 3 || StopSort == 4) && Hit(EKeys::Y)) bYardRails = !bYardRails;
		if (StopSort >= 8 && Hit(EKeys::R)) AirTurn = FMath::Fmod(AirTurn + 15, 360.0);
		if (StopSort >= 8 && Hit(EKeys::F)) AirTurn = FMath::Fmod(AirTurn + 345, 360.0);
		if (StopSort >= 8 && Hit(EKeys::C)) bAirMirror = !bAirMirror;
		Wish.bStation = true;
		StationDraft& D = Wish.Station;
		D.kind = StopSort >= 8 ? StopKind::Air : StopSort >= 5 ? StopKind::Dock : StopSort == 2 || StopSort == 4 ? StopKind::Truck : StopKind::Bus;
		D.ax = D.bx = Mm(At.X); D.ay = D.by = Mm(At.Y);
		D.bays = StopSort >= 8 ? uint8(StopSort - 7) : StopSort >= 5 ? uint8(StopSort - 4) : StopSort >= 3 ? uint8(Bays) : 0;
		D.rails = (StopSort == 3 || StopSort == 4) && bYardRails && Bays > 1;
		if (StopSort >= 8)
		{
			/* Its middle is here, and aircraft fly in the chosen direction. */
			D.field.mirror = bAirMirror;
			D.has_dir = true;
			D.dx = Mm(At.X + 1000 * FMath::Cos(FMath::DegreesToRadians(AirTurn))); D.dy = Mm(At.Y + 1000 * FMath::Sin(FMath::DegreesToRadians(AirTurn)));
		}
	}
	else if (Tool == RvDepot && DepotKind >= 3)
	{
		Wish.bHarbour = true;
		Wish.Harbour.tool = DepotKind == 3 ? HarbourTool::Shipyard : HarbourTool::Buoy;
		Wish.Harbour.x = Mm(At.X); Wish.Harbour.y = Mm(At.Y);
	}
	else if (Tool == RvDepot && DepotKind)
	{
		Wish.bRoad = true;
		Wish.Road.tool = DepotKind == 2 ? RoadTool::TramYard : RoadTool::Yard;
		Wish.Road.x = Mm(At.X); Wish.Road.y = Mm(At.Y);
	}
	else if (Tool == RvStation)
	{
		if (Hit(EKeys::R)) Tracks = FMath::Min(12, Tracks + 1);
		if (Hit(EKeys::F)) Tracks = FMath::Max(1, Tracks - 1);
		if (Hit(EKeys::X)) StationTurn = FMath::Fmod(StationTurn + 15, 180.0);
		if (Hit(EKeys::C)) bOther = !bOther;
		/* One click is enough. Near a track of your own the platform lies along that track, around the mouse.
		 * On open land it is a station with new tracks. Holding the button and pulling gives another length. */
		if (bPressed) { bChain = true; From = At; }
		const bool bPulled = bChain && FVector2D::Distance(From, At) > 20;
		const FVector2D Middle = bChain ? From : At;
		const auto Net = World->Now().Net;
		const rv::Hit Near = Net ? Net->Nearest({Middle.X, Middle.Y}, 12, Kind::Track) : rv::Hit{};
		const Edge* Track = Net ? Net->GetEdge(Near.edge) : nullptr;
		bAlong = Track != nullptr;
		Wish.bStation = true;
		StationDraft& D = Wish.Station;
		D.tracks = uint8(Tracks); D.along = bAlong; D.other_side = bOther;
		if (bPulled) { D.ax = Mm(From.X); D.ay = Mm(From.Y); D.bx = Mm(At.X); D.by = Mm(At.Y); StationShown = FVector2D::Distance(From, At); }
		else if (Track)
		{
			/* As long as chosen where the piece of track allows it, and never past its ends. */
			const double Whole = Track->Length(), Long = FMath::Min(double(StationLong), Whole - 1);
			const double S0 = FMath::Clamp(Near.s - Long / 2, 0.5, FMath::Max(0.5, Whole - 0.5 - Long)), S1 = FMath::Min(Whole - 0.5, S0 + Long);
			const Vec2 A = Track->path.At(S0), B = Track->path.At(S1);
			D.ax = Mm(A.x); D.ay = Mm(A.y); D.bx = Mm(B.x); D.by = Mm(B.y);
			StationShown = S1 - S0;
		}
		else
		{
			const double Turn = FMath::DegreesToRadians(StationTurn);
			const FVector2D Half = FVector2D(FMath::Cos(Turn), FMath::Sin(Turn)) * (StationLong / 2.0);
			D.ax = Mm(Middle.X - Half.X); D.ay = Mm(Middle.Y - Half.Y); D.bx = Mm(Middle.X + Half.X); D.by = Mm(Middle.Y + Half.Y);
			StationShown = StationLong;
		}
		if (!bPulled)
		{
			/* The rules place it: along the whole track from switch to switch, however many pieces it was drawn in. */
			const double Turn = FMath::DegreesToRadians(StationTurn);
			Wish.bAt = true; Wish.Mouse = Middle; Wish.Long = StationLong; Wish.Way = FVector2D(FMath::Cos(Turn), FMath::Sin(Turn));
		}
		if (bChain && !bDown && !bPressed) { bStationGo = true; bChain = false; }
	}
	else
	{
		RailDraft& D = Wish.Rail;
		D.tool = Tool == RvDepot ? RailTool::Depot : RailTool::Signal;
		D.ax = Mm(At.X); D.ay = Mm(At.Y);
		if (Tool == RvSignal)
		{
			if (Hit(EKeys::V)) SignalType = (SignalType + 1) % 5;
			if (Hit(EKeys::C)) bOneWay = !bOneWay;
			if (Hit(EKeys::X)) bBoth = !bBoth;
			if (Hit(EKeys::R)) Every = FMath::Min(1000, Every + 50);
			if (Hit(EKeys::F)) Every = FMath::Max(50, Every - 50);
			D.kind = SignalKind(SignalType); D.one_way = bOneWay; D.both = bBoth; D.every = Every;
			/* Pulling along the track makes a row. */
			if (bPressed) { bRow = true; From = At; }
			if (bRow)
			{
				if (FVector2D::Distance(From, At) > 25) { D.drag = true; D.ax = Mm(From.X); D.ay = Mm(From.Y); D.bx = Mm(At.X); D.by = Mm(At.Y); }
				if (bDown) { World->WantSite(&Wish); return; }
				bRow = false;
				const Result R = World->Do(BuildRails{D});
				if (!R.ok) Tell(Text(R.message), false); else MessageTime = 0;
				return;
			}
		}
	}
	World->WantSite(&Wish);
	if (Tool == RvStation && !StopSort ? !bStationGo : !bPressed) return;
	/* A station is built as the preview showed it. Before the first preview is there, as the game placed it itself. */
	if (const FRvAnswer* Shown = World->Answer(); Wish.bStation && Shown && Shown->Wish.Same(Wish)) Wish.Station = Shown->Draft;
	const Result R = Wish.bHarbour ? World->Do(BuildHarbour{Wish.Harbour}) : Wish.bRoad ? World->Do(BuildRoads{Wish.Road}) : Wish.bStation ? World->Do(BuildStation{Wish.Station}) : World->Do(BuildRails{Wish.Rail});
	if (!R.ok) { Tell(Text(R.message), false); return; }
	EndChain();
	World->WantSite(nullptr);
	if (Wish.bHarbour && DepotKind == 4) Tell(TEXT("The buoy lies there"), true);
	else if (Wish.bHarbour)
	{
		ChooseTool(RvTrain);
		OpenDepot(R.id, false, true);
		Tell(TEXT("The shipyard is ready. Choose a ship."), true);
	}
	else if (Wish.bRoad)
	{
		ChooseTool(RvTrain);
		OpenDepot(R.id, true);
		Tell(DepotKind == 2 ? TEXT("The depot is ready. Choose a tram.") : TEXT("The depot is ready. Choose a bus or a truck."), true);
	}
	else if (Tool == RvStation && StopSort >= 8) Tell(TEXT("The airport is ready"), true);
	else if (Tool == RvStation && StopSort >= 5) Tell(TEXT("The dock is ready"), true);
	else if (Tool == RvStation && StopSort) Tell(StopSort >= 3 ? TEXT("The yard is ready") : TEXT("The stop is ready"), true);
	else if (Tool == RvDepot)
	{
		/* The next thing to do is to buy a train there. */
		uint32 Id = 0;
		for (const auto& [Other, D] : World->Now().Rails->depots) if (D.company == 1) Id = Other;
		ChooseTool(RvTrain);
		OpenDepot(Id);
		Tell(TEXT("The depot is ready. Choose the vehicles of a train."), true);
	}
	else Tell(TEXT("The station is ready"), true);
}

void ARvPlayer::OpenDepot(uint32 Id, bool bRoad, bool bShip, bool bAir) { bHangar = bAir; bShipyard = bShip; bYard = bRoad; Depot = Id; Chosen = 0; Basket.Empty(); bOrdering = false; ShopPage = 0; }

/** A click on the land without a building tool: a train, a depot or a station. */
void ARvPlayer::Select(const FVector2D& At)
{
	const FRvMoment& Now = World->Now();
	if (!Now.Rails || !Now.Infos) return;
	if (bOrdering && Chosen)
	{
		const FRvStationInfo* Best = nullptr;
		double Near = 400;
		if (Now.Layout) for (const auto& [Id, S] : Now.Layout->slabs)
		{
			const double Long = S.Length();
			double Far = 1e9;
			for (double s = 0; s <= Long; s += 10) { const Vec3 P = S.At(s); Far = FMath::Min(Far, FVector2D::Distance(At, FVector2D(P.x, P.y))); }
			if (Far < Near) if (const FRvStationInfo* I = Now.Infos->Stations.FindByPredicate([&](const FRvStationInfo& T) { return T.Id == S.station; })) { Near = Far; Best = I; }
		}
		/* Stops at the kerb have no platform. */
		if (Now.Layout) for (const auto& [Id, B] : Now.Layout->berths) if (B.kind == StopKind::Bus || B.kind == StopKind::Truck || B.kind == StopKind::Dock)
			if (const double Far = B.Distance({At.X, At.Y}); Far < FMath::Min(Near, B.kind == StopKind::Dock ? 90.0 : 60.0)) if (const FRvStationInfo* I = Now.Infos->Stations.FindByPredicate([&](const FRvStationInfo& T) { return T.Id == B.station; })) { Near = Far; Best = I; }
		const FRvTrainInfo* T = Info(Chosen);
		/* An aircraft can also fly over a point: Ctrl and a click anywhere. */
		if (auto* PC = Cast<APlayerController>(GetController()); T && RvFleetOf(Chosen) == 3 && PC && (PC->IsInputKeyDown(EKeys::LeftControl) || PC->IsInputKeyDown(EKeys::RightControl)))
		{
			const Result Put = World->Do(PlaneCommand{PutPoint{Mm(At.X), Mm(At.Y)}});
			if (!Put.ok) { Sent(Put, TEXT("")); return; }
			std::vector<Order> List = T->Orders;
			Order O;
			O.kind = OrderKind::Waypoint;
			O.target = Put.id;
			List.push_back(O);
			Sent(World->Do(PlaneCommand{SetOrders{Chosen, List}}), TEXT("It flies over this point"));
			return;
		}
		if (!Best) { Tell(RvFleetOf(Chosen) == 3 ? TEXT("Click on an airport, or hold Ctrl for a point to fly over") : TEXT("Click on a station"), false); return; }
		if (!T) return;
		std::vector<Order> List = T->Orders;
		Order O;
		O.target = Best->Id;
		List.push_back(O);
		if (RvFleetOf(Chosen) == 3) Sent(World->Do(PlaneCommand{SetOrders{Chosen, List}}), *(TEXT("Next stop: ") + Best->Name));
		else if (RvFleetOf(Chosen) == 2) Sent(World->Do(ShipCommand{SetOrders{Chosen, List}}), *(TEXT("Next stop: ") + Best->Name));
		else if (RvFleetOf(Chosen) == 1) CommandRoad(SetOrders{Chosen, List}, *(TEXT("Next stop: ") + Best->Name));
		else Command(SetOrders{Chosen, List}, *(TEXT("Next stop: ") + Best->Name));
		return;
	}
	double Near = FMath::Max(14.0, Distance * 0.02);
	uint32 Found = 0;
	for (const FRvTrainView& T : Now.Fleet) if (T.State != TrainState::InDepot) for (const FRvCarView& C : T.Cars)
		if (const double Far = FVector2D::Distance(At, FVector2D((C.Front + C.Back) / 2)); C.bShown && Far < Near) { Near = Far; Found = T.Id; }
	for (const FRvRoadView& V : Now.Wheels) if (!V.bCar && V.Company == 1 && V.Holds.Num())
		if (const double Far = FVector2D::Distance(At, FVector2D(V.Holds[0] + V.Holds.Last()) / 2); Far < Near) { Near = Far; Found = V.Id; }
	for (const FRvShipView& V : Now.Ships) if (V.Company == 1)
		if (const double Far = FVector2D::Distance(At, V.P) - ShipModels()[V.Model].length / 25.0; Far < Near) { Near = Far; Found = V.Id; }
	for (const FRvPlaneView& V : Now.Planes) if (V.Company == 1)
		if (const double Far = FVector2D::Distance(At, V.P) - PlaneModels()[V.Model].length / 25.0; Far < Near) { Near = Far; Found = V.Id; }
	/* A click on the train or ship that is already chosen: it answers with its whistle or horn. */
	if (Found && Found == Chosen && Tool == RvTrain)
	{
		Noted N;
		N.sound = Sound::COUNT;
		N.loud = 1;
		for (const FRvTrainView& T : Now.Fleet) if (T.Id == Found && T.Cars.Num())
		{
			const TrainModel& M = TrainModels()[T.Cars[0].Model];
			N.sound = VoiceOf(M) == Sound::Steam ? Sound::Whistle : Sound::Horn;
			N.timbre = CallOf(M, Found);
			N.p = {T.Cars[0].Front.X, T.Cars[0].Front.Y, T.Cars[0].Front.Z};
		}
		for (const FRvShipView& V : Now.Ships) if (V.Id == Found) { N.sound = Sound::ShipHorn; N.timbre = CallOf(ShipModels()[V.Model], Found); N.p = {V.P.X, V.P.Y, 0}; }
		if (N.sound != Sound::COUNT) World->SoundOnce(N);
	}
	if (Found) { ChooseTool(RvTrain); Chosen = Found; Depot = 0; return; }
	/* A hangar of an airport: its window sells aircraft. */
	if (Now.Layout) for (const auto& [Id, S] : Now.Layout->slabs) if (S.field.size && S.field.hangars && !S.rig)
		if (const FRvStationInfo* I = Now.Infos->Stations.FindByPredicate([&](const FRvStationInfo& T) { return T.Id == S.station; }); I && I->Company == 1)
			if (const FieldPtr Plan = PlanOf(S)) for (int32 H = 0; H < int32(S.field.hangars) && H < int32(Plan->slots.size()); H++)
				if (const Vec2 Q = Plan->links[Plan->slots[H]].line.back(); FVector2D::Distance(At, FVector2D(Q.x, Q.y)) < 40) { ChooseTool(RvTrain); OpenDepot(Id, false, false, true); return; }
	if (Now.Harbours) for (const auto& [Id, Y] : Now.Harbours->yards) if (Y.company == 1 && FVector2D::Distance(At, FVector2D(Y.p.x, Y.p.y)) < 30) { ChooseTool(RvTrain); OpenDepot(Id, false, true); return; }
	if (Now.Lanes) for (const auto& [Id, Y] : Now.Lanes->streets->yards) if (Y.company == 1 && InYard(Y, {At.X, At.Y}, FMath::Max(2.0, Distance * 0.008))) { ChooseTool(RvTrain); OpenDepot(Id, true); return; }
	for (const auto& [Id, D] : Now.Rails->depots) if (D.company == 1 && InDepot(D, {At.X, At.Y}, FMath::Max(4.0, Distance * 0.008))) { ChooseTool(RvTrain); OpenDepot(Id); return; }
	Station = 0;
	if (Now.Layout) for (const auto& [Id, S] : Now.Layout->slabs) for (double s = 0; s <= S.Length(); s += 8)
	{
		const Vec3 P = S.At(s);
		if (FVector2D::Distance(At, FVector2D(P.x, P.y)) < FMath::Max(9.0, Distance * 0.012)) { Station = S.station; Sheet = RvNoSheet; return; }
	}
	if (Now.Layout) for (const auto& [Id, B] : Now.Layout->berths) if ((B.kind == StopKind::Bus || B.kind == StopKind::Truck) && B.Distance({At.X, At.Y}) < FMath::Max(7.0, Distance * 0.012)) { Station = B.station; Sheet = RvNoSheet; return; }
	/* An industry, or the town of a building. */
	if (Now.Sites) for (const SitePtr& S : *Now.Sites) if (S->Distance({At.X, At.Y}) < 2) { OpenSheet(RvOneWorks, S->id); return; }
	if (Now.Homes) for (const BuildingPtr& H : Now.Homes->Near({At.X - 40, At.Y - 40}, {At.X + 40, At.Y + 40})) if (H->Distance({At.X, At.Y}) < 2) { OpenSheet(RvOneTown, H->town); return; }
}

const FRvTrainInfo* ARvPlayer::Info(uint32 Id) const
{
	const auto& Infos = World->Now().Infos;
	return Infos ? Infos->Trains.FindByPredicate([Id](const FRvTrainInfo& T) { return T.Id == Id; }) : nullptr;
}

bool ARvPlayer::Sent(const Result& R, const TCHAR* Done)
{
	if (!R.ok || Done) Tell(R.ok ? FString(Done) : Text(R.message), R.ok);
	return R.ok;
}

bool ARvPlayer::CommandRoad(const TrafficCommand& What, const TCHAR* Done)
{
	const Result R = World->Do(What);
	if (!R.ok || Done) Tell(R.ok ? FString(Done) : Text(R.message), R.ok);
	return R.ok;
}

bool ARvPlayer::Command(const TrainCommand& What, const TCHAR* Done)
{
	const Result R = World->Do(What);
	if (!R.ok || Done) Tell(R.ok ? FString(Done) : Text(R.message), R.ok);
	return R.ok;
}

/** What a button in the window does. */
void ARvPlayer::Press(const FRvButton& B)
{
	const FRvTrainInfo* T = Info(Chosen);
	/* Orders and starting are the same for everything; the rest has its own commands. */
	const bool bRoad = RvFleetOf(Chosen) == 1, bShip = RvFleetOf(Chosen) == 2, bPlane = RvFleetOf(Chosen) == 3;
	auto Send = [&](const auto& What, const TCHAR* Done) { return bPlane ? Sent(World->Do(PlaneCommand{What}), Done) : bShip ? Sent(World->Do(ShipCommand{What}), Done) : bRoad ? CommandRoad(TrafficCommand{What}, Done) : Command(TrainCommand{What}, Done); };
	if (B.Act == ERvAct::Style && Station)
	{
		if (Sent(World->Do(StationCommand{SetStyle{Station, StationStyle(B.Value)}}), TEXT("The station gets another building")))
			if (const FRvStationInfo* I = World->Now().Infos->Stations.FindByPredicate([&](const FRvStationInfo& S) { return S.Id == Station; })) World->Redraw(I->Place, 400);
		return;
	}
	switch (B.Act)
	{
		case ERvAct::OpenYard: OpenDepot(B.Value, true); break;
		case ERvAct::OpenShipyard: OpenDepot(B.Value, false, true); break;
		case ERvAct::OpenHangar: OpenDepot(B.Value, false, false, true); break;
		case ERvAct::BuyPlane:
		{
			const Result R = World->Do(PlaneCommand{BuyPlane{Depot, uint16(B.Value), NOTHING}});
			if (!R.ok) { Tell(Text(R.message), false); break; }
			Chosen = R.id;
			Depot = 0;
			bOrdering = true;
			Tell(TEXT("Now click on the airports where it must call, one after another"), true);
			break;
		}
		case ERvAct::BuyShip:
		{
			const Result R = World->Do(ShipCommand{BuyShip{Depot, uint16(B.Value), NOTHING}});
			if (!R.ok) { Tell(Text(R.message), false); break; }
			Chosen = R.id;
			Depot = 0;
			bOrdering = true;
			Tell(TEXT("Now click on the docks where it must call, one after another"), true);
			break;
		}
		case ERvAct::BuyRoad:
		{
			const Result R = World->Do(TrafficCommand{BuyRoad{Depot, uint16(B.Value), NOTHING}});
			if (!R.ok) { Tell(Text(R.message), false); break; }
			Chosen = R.id;
			Depot = 0;
			bOrdering = true;
			Tell(TEXT("Now click on the stops where it must call, one after another"), true);
			break;
		}
		case ERvAct::OpenTrain: Chosen = B.Value; Depot = 0; bOrdering = false; Taking = 0; break;
		case ERvAct::OpenDepot: OpenDepot(B.Value); break;
		case ERvAct::Back: Chosen = Depot = 0; Basket.Empty(); bOrdering = false; break;
		case ERvAct::Close: ChooseTool(RvLook); Station = 0; Sheet = RvNoSheet; break;
		case ERvAct::Page: ShopPage = B.Value; break;
		case ERvAct::Add: if (Basket.Num() < 40) Basket.Add(uint16(B.Value)); break;
		case ERvAct::Less: if (Basket.Num()) Basket.Pop(); break;
		case ERvAct::Buy:
		{
			const Result R = World->Do(TrainCommand{BuyTrain{Depot, std::vector<uint16_t>(Basket.GetData(), Basket.GetData() + Basket.Num()), 0}});
			if (!R.ok) { Tell(Text(R.message), false); break; }
			Basket.Empty();
			Chosen = R.id;
			Depot = 0;
			bOrdering = true;
			Tell(TEXT("Now click on the stations where the train must stop, one after another"), true);
			break;
		}
		case ERvAct::Run: if (T) { bOrdering = false; Send(RunTrain{Chosen, T->bStopped}, T->bStopped ? TEXT("It leaves") : TEXT("It stops")); } break;
		case ERvAct::Turn: if (bShip || bPlane) break; else if (bRoad) CommandRoad(TurnRoad{Chosen}, TEXT("It turns around where there is room")); else Command(TurnTrain{Chosen}, TEXT("The train turns around")); break;
		case ERvAct::Pass: Command(PassRed{Chosen}, TEXT("It goes on past the red signal. Take care!")); break;
		case ERvAct::ToDepot: if (T) Send(SendToDepot{Chosen, T->bToDepot}, T->bToDepot ? TEXT("It goes on with its orders") : bPlane ? TEXT("It flies to the nearest hangar") : TEXT("It goes to the nearest depot")); break;
		case ERvAct::Sell: if (bPlane ? Sent(World->Do(PlaneCommand{SellPlane{Chosen}}), TEXT("The aircraft is sold")) : bShip ? Sent(World->Do(ShipCommand{SellShip{Chosen}}), TEXT("The ship is sold")) : bRoad ? CommandRoad(SellRoad{Chosen}, TEXT("It is sold")) : Command(SellCars{Chosen, 0, 0}, TEXT("The train is sold"))) Chosen = 0; break;
		case ERvAct::Copy: if (T) { const Result R = bPlane ? World->Do(PlaneCommand{CopyPlane{Chosen, T->Depot, true}}) : bShip ? World->Do(ShipCommand{CopyShip{Chosen, T->Depot, true}}) : bRoad ? World->Do(TrafficCommand{CopyRoad{Chosen, T->Depot, true}}) : World->Do(TrainCommand{CopyTrain{Chosen, T->Depot, true}}); Tell(R.ok ? TEXT("The same train again, with the same orders") : Text(R.message), R.ok); if (R.ok) Chosen = R.id; } break;
		case ERvAct::Watch: bFollow = !bFollow; if (bFollow) WantedDistance = FMath::Min(WantedDistance, 160.0); break;
		case ERvAct::Orders: bOrdering = !bOrdering; break;
		case ERvAct::Skip: Send(SkipTo{Chosen, B.Value}, nullptr); break;
		case ERvAct::Taking: Taking = Taking == B.Value ? 0 : B.Value; break;
		case ERvAct::TakeFrom: Send(UseOrders{Chosen, uint32(B.Value), Taking == 2}, Taking == 2 ? TEXT("They share one list of orders now") : TEXT("The orders are copied")); Taking = 0; break;
		case ERvAct::OrderDo: if (T)
		{
			std::vector<Order> List = T->Orders;
			const int32 i = B.Value & 255, What = B.Value >> 8;
			if (What == 4) { Order Service; Service.kind = OrderKind::NearestDepot; Service.only_due = true; List.push_back(Service); }
			else if (What == 10) { Order Ask; Ask.kind = OrderKind::If; Ask.ask = rv::Ask::Full; Ask.less = true; Ask.value = 50; Ask.jump = 0; List.push_back(Ask); }
			else if (i >= int32(List.size())) break;
			else if (What == 5) List[i].ask = rv::Ask((int32(List[i].ask) + 1) % int32(rv::Ask::COUNT));
			else if (What == 6) List[i].less = !List[i].less;
			else if (What == 7) List[i].value = FMath::Max(0, List[i].value - 10);
			else if (What == 8) List[i].value += 10;
			else if (What == 9) List[i].jump = (List[i].jump + 1) % int32(List.size());
			else if (i >= int32(List.size())) break;
			else if (What == 0) List[i].load = List[i].load == Loading::Available ? Loading::FullAny : List[i].load == Loading::FullAny ? Loading::FullAll : List[i].load == Loading::FullAll ? Loading::Nothing : Loading::Available;
			else if (What == 1) List[i].unload = Unloading((int32(List[i].unload) + 1) % int32(Unloading::COUNT));
			else if (What == 2 && i > 0) std::swap(List[i], List[i - 1]);
			else if (What == 3 && i + 1 < int32(List.size())) std::swap(List[i], List[i + 1]);
			Send(SetOrders{Chosen, List}, nullptr);
			break;
		}
		break;
		case ERvAct::Forget: case ERvAct::Wait: if (T && B.Value < int32(T->Orders.size()))
		{
			std::vector<Order> List = T->Orders;
			if (B.Act == ERvAct::Forget) List.erase(List.begin() + B.Value); else List[B.Value].load = List[B.Value].load == Loading::FullAny ? Loading::Available : Loading::FullAny;
			Send(SetOrders{Chosen, List}, nullptr);
			break;
		}
		break;
		case ERvAct::Goto: { FVector P, F; if (World->TrainAt(Chosen, P, F)) { WantedFocus = FVector(P.X, P.Y, 0); WantedDistance = FMath::Min(WantedDistance, 400.0); } break; }
		case ERvAct::Ui: PressUi(B.Value); break;
		case ERvAct::Bar: OpenBar(B.Value); break;
		case ERvAct::UiGive: GiveUi(B.Value); break;
		default: PressSheet(B);
	}
}

/* ------------------------------------------------------------------ Screen */

void ARvHud::Button(ARvPlayer& P, const FString& Label, float& X, float Y, float S, ERvAct Act, int32 Value, bool bOn, bool bCan)
{
	UFont* Font = GEngine->GetMediumFont();
	float W = 0, H = 0;
	GetTextSize(Label, W, H, Font, S);
	W += 18 * S;
	const FBox2D Box(FVector2D(X, Y), FVector2D(X + W, Y + 25 * S));
	float Mx = 0, My = 0;
	const bool bOver = bCan && GetOwningPlayerController()->GetMousePosition(Mx, My) && Box.IsInside(FVector2D(Mx, My));
	DrawRect(bOn ? Warm.CopyWithNewOpacity(0.9f) : FLinearColor(1, 1, 1, bOver ? 0.24f : bCan ? 0.11f : 0.04f), X, Y, W, 25 * S);
	DrawText(Label, bOn ? FLinearColor::Black : Pale.CopyWithNewOpacity(bCan ? 1.f : 0.35f), X + 9 * S, Y + 4 * S, Font, S);
	if (bCan) P.Buttons.Add({Box, Act, Value});
	X += W + 6 * S;
}

/** The window for trains: a list, a depot or one train. Each frame also notes where its buttons are. */
void ARvHud::DrawTrains(ARvPlayer& P, float S)
{
	const FRvMoment& Now = P.World->Now();
	if (!Now.Infos || !Now.Rails) return;
	if (P.Sheet) { DrawSheet(P, S); return; }
	UFont* Font = GEngine->GetMediumFont();
	const float W = 520 * S, Left = 14 * S, X = Left + 12 * S, Top = 52 * S;
	auto Open = [&](float High) { P.Window = FBox2D(FVector2D(Left, Top), FVector2D(Left + W, Top + High * S)); DrawRect(Panel, Left, Top, W, High * S); float A = Left + W - 32 * S; Button(P, TEXT("x"), A, Top + 7 * S, S, ERvAct::Close, 0, false, true); };
	auto Line = [&](const FString& T, float Y, const FLinearColor& Ink, float Size = 1, float Dx = 0) { DrawText(T, Ink, X + Dx * S, Y, Font, Size * S); };
	const FLinearColor Dim = Pale.CopyWithNewOpacity(0.65f);

	if (P.Tool != RvTrain)
	{
		const FRvStationInfo* I = P.Station ? Now.Infos->Stations.FindByPredicate([&](const FRvStationInfo& T) { return T.Id == P.Station; }) : nullptr;
		if (!I) return;
		Open(96 + I->Lines.Num() * 22);
		float Y = Top + 9 * S;
		Line(I->Name, Y, Warm, 1.25f);
		Y += 32 * S;
		for (const FString& L : I->Lines) { Line(L, Y, Pale); Y += 22 * S; }
		/* How the building looks: all styles that are sold in this year, also those of add-ons. */
		Y += 8 * S;
		float Bx = X;
		Line(TEXT("Building"), Y + 4 * S, Dim);
		Bx += 84 * S;
		for (int32 k = 0; k < int32(Beyond<StationStyle>()); k++)
		{
			if (k == int32(StationStyle::COUNT)) continue;
			const StyleSpec& Spec = SpecOf(StationStyle(k));
			if (Spec.from > Now.Date.year) continue;
			Button(P, Text(Spec.name), Bx, Y, S, ERvAct::Style, k, I->Style == k, I->Company == 1);
		}
		return;
	}
	float Y = Top + 9 * S;
	const std::vector<TrainModel>& Models = TrainModels();
	if (P.Depot && P.bHangar)
	{
		const Slab* D = nullptr;
		if (Now.Layout) if (const auto F = Now.Layout->slabs.find(P.Depot); F != Now.Layout->slabs.end() && F->second.field.hangars) D = &F->second;
		if (!D) { P.Depot = 0; return; }
		const FieldSpec& Spec = FieldOf(D->field.size);
		const std::vector<PlaneModel>& All = PlaneModels();
		/* What is sold now and fits here: helicopters at a field for helicopters, and aircraft that are not too large for the stands. */
		TArray<int32> Shop;
		for (int32 i = 0; i < int32(All.size()); i++) if (OnSale(All[i], Now.Date.year) && (Spec.length > 0 || All[i].Rises()) && Fits(Spec, All[i].span / 10.0, All[i].length / 10.0)) Shop.Add(i);
		TArray<const FRvTrainInfo*> Inside;
		for (const FRvTrainInfo& T : Now.Infos->Trains) if (T.bPlane && T.bInDepot && T.Depot == P.Depot) Inside.Add(&T);
		const int32 Seen = FMath::Min(6, Inside.Num());
		Open(150 + FMath::Max(1, Shop.Num()) * 44 + Seen * 29);
		const FRvStationInfo* Name = Now.Infos->Stations.FindByPredicate([&](const FRvStationInfo& T) { return T.Id == D->station; });
		Line((Name ? Name->Name : FString(TEXT("Airport"))) + TEXT(": hangar"), Y, Warm, 1.25f);
		Y += 34 * S;
		for (int32 i = 0; i < Seen; i++) { float Bx = X; Button(P, Inside[i]->Name + TEXT(":  ") + Inside[i]->Status.Left(44), Bx, Y, S, ERvAct::OpenTrain, Inside[i]->Id, false, true); Y += 29 * S; }
		Line(TEXT("A new aircraft"), Y, Pale, 1.1f);
		Y += 30 * S;
		if (Shop.IsEmpty()) { Line(TEXT("Nothing that fits here is sold in this year."), Y, Dim); Y += 44 * S; }
		for (int32 i : Shop)
		{
			const PlaneModel& M = All[i];
			float Bx = X;
			Button(P, TEXT("Buy"), Bx, Y + 4 * S, S, ERvAct::BuyPlane, i, false, true);
			Line(Text(M.name), Y, Pale, 1.05f, 62);
			Line(Dollars(M.price), Y, Warm, 1, 400);
			const bool bShort = M.runway > D->field.length;
			Line(FString::Printf(TEXT("%s, %d km/h, %d %s%s%s, %d km far%s"), UTF8_TO_TCHAR(M.type), WorldSpeed(M.kmh, 3), M.room, UTF8_TO_TCHAR(SpecOf(M.load).unit), SpecOf(M.load).unit[0] ? TEXT(" ") : TEXT(""), UTF8_TO_TCHAR(SpecOf(M.load).name), M.range / 1000,
				M.Rises() ? TEXT(", needs no runway") : *FString::Printf(TEXT(", runway of %d m%s"), M.runway, bShort ? TEXT(": too short here") : TEXT(""))), Y + 19 * S, bShort ? Red : Dim, 0.9f, 62);
			Y += 44 * S;
		}
		Y += 8 * S;
		float Bx = X;
		Button(P, TEXT("All vehicles"), Bx, Y, S * 1.05f, ERvAct::Back, 0, false, true);
		return;
	}
	if (P.Depot && P.bShipyard)
	{
		const Shipyard* D = nullptr;
		if (Now.Harbours) if (const auto F = Now.Harbours->yards.find(P.Depot); F != Now.Harbours->yards.end()) D = &F->second;
		if (!D) { P.Depot = 0; return; }
		const std::vector<ShipModel>& Boats = ShipModels();
		TArray<int32> Shop;
		for (int32 i = 0; i < int32(Boats.size()); i++) if (OnSale(Boats[i], Now.Date.year)) Shop.Add(i);
		TArray<const FRvTrainInfo*> Inside;
		for (const FRvTrainInfo& T : Now.Infos->Trains) if (T.bShip && T.bInDepot && T.Depot == P.Depot) Inside.Add(&T);
		const int32 Seen = FMath::Min(6, Inside.Num());
		Open(150 + FMath::Max(1, Shop.Num()) * 44 + Seen * 29);
		Line(Text(D->name), Y, Warm, 1.25f);
		Y += 34 * S;
		for (int32 i = 0; i < Seen; i++) { float Bx = X; Button(P, Inside[i]->Name + TEXT(":  ") + Inside[i]->Status.Left(44), Bx, Y, S, ERvAct::OpenTrain, Inside[i]->Id, false, true); Y += 29 * S; }
		Line(TEXT("A new ship"), Y, Pale, 1.1f);
		Y += 30 * S;
		if (Shop.IsEmpty()) { Line(TEXT("No ships are sold in this year yet."), Y, Dim); Y += 44 * S; }
		for (int32 i : Shop)
		{
			const ShipModel& M = Boats[i];
			float Bx = X;
			Button(P, TEXT("Buy"), Bx, Y + 4 * S, S, ERvAct::BuyShip, i, false, true);
			Line(Text(M.name), Y, Pale, 1.05f, 62);
			Line(Dollars(M.price), Y, Warm, 1, 400);
			/* Only narrow and low boats fit in a canal. */
			const bool bCanal = M.size.beam <= 60 && M.size.height <= 75;
			Line(FString::Printf(TEXT("%s, %d km/h, %d %s%s%s, %d m long%s"), UTF8_TO_TCHAR(M.type), M.kmh, M.room, UTF8_TO_TCHAR(SpecOf(M.load).unit), SpecOf(M.load).unit[0] ? TEXT(" ") : TEXT(""), UTF8_TO_TCHAR(SpecOf(M.load).name), M.length / 10, bCanal ? TEXT(", fits in canals") : TEXT("")), Y + 19 * S, Dim, 0.9f, 62);
			Y += 44 * S;
		}
		Y += 8 * S;
		float Bx = X;
		Button(P, TEXT("All vehicles"), Bx, Y, S * 1.05f, ERvAct::Back, 0, false, true);
		return;
	}
	if (P.Depot && P.bYard)
	{
		/* A depot beside a road: each vehicle is bought on its own. */
		const Yard* D = nullptr;
		if (Now.Lanes) if (const auto F = Now.Lanes->streets->yards.find(P.Depot); F != Now.Lanes->streets->yards.end()) D = &F->second;
		if (!D) { P.Depot = 0; return; }
		const std::vector<RoadModel>& Wheels = RoadModels();
		TArray<int32> Shop;
		for (int32 i = 0; i < int32(Wheels.size()); i++) if (Wheels[i].tram == D->tram && OnSale(Wheels[i], Now.Date.year)) Shop.Add(i);
		TArray<const FRvTrainInfo*> Inside;
		for (const FRvTrainInfo& T : Now.Infos->Trains) if (T.bRoad && T.bInDepot && T.Depot == P.Depot) Inside.Add(&T);
		const int32 Seen = FMath::Min(6, Inside.Num());
		Open(150 + FMath::Max(1, Shop.Num()) * 44 + Seen * 29);
		Line(Text(D->name), Y, Warm, 1.25f);
		Y += 34 * S;
		for (int32 i = 0; i < Seen; i++) { float Bx = X; Button(P, Inside[i]->Name + TEXT(":  ") + Inside[i]->Status.Left(44), Bx, Y, S, ERvAct::OpenTrain, Inside[i]->Id, false, true); Y += 29 * S; }
		Line(D->tram ? TEXT("A new tram") : TEXT("A new bus or truck"), Y, Pale, 1.1f);
		Y += 30 * S;
		if (Shop.IsEmpty()) { Line(D->tram ? TEXT("No trams are sold in this year yet.") : TEXT("Nothing is sold in this year yet."), Y, Dim); Y += 44 * S; }
		for (int32 i : Shop)
		{
			const RoadModel& M = Wheels[i];
			float Bx = X;
			Button(P, TEXT("Buy"), Bx, Y + 4 * S, S, ERvAct::BuyRoad, i, false, true);
			Line(Text(M.name), Y, Pale, 1.05f, 62);
			Line(Dollars(M.price), Y, Warm, 1, 400);
			Line(FString::Printf(TEXT("%d km/h, %d %s%s%s"), M.kmh, M.room, UTF8_TO_TCHAR(SpecOf(M.load).unit), SpecOf(M.load).unit[0] ? TEXT(" ") : TEXT(""), UTF8_TO_TCHAR(SpecOf(M.load).name)), Y + 19 * S, Dim, 0.9f, 62);
			Y += 44 * S;
		}
		Y += 8 * S;
		float Bx = X;
		Button(P, TEXT("All vehicles"), Bx, Y, S * 1.05f, ERvAct::Back, 0, false, true);
		return;
	}
	if (P.Depot)
	{
		const auto D = Now.Rails->depots.find(P.Depot);
		if (D == Now.Rails->depots.end()) { P.Depot = 0; return; }
		TArray<int32> Shop;
		for (int32 i = 0; i < int32(Models.size()); i++) if (Models[i].engine == (P.ShopPage == 0) && OnSale(Models[i], Now.Date.year)) Shop.Add(i);
		TArray<const FRvTrainInfo*> Inside;
		for (const FRvTrainInfo& T : Now.Infos->Trains) if (T.bInDepot && T.Depot == P.Depot) Inside.Add(&T);
		const int32 Seen = FMath::Min(6, Inside.Num());
		Open(236 + Shop.Num() * 44 + Seen * 29);
		Line(Text(D->second.name), Y, Warm, 1.25f);
		Y += 34 * S;
		for (int32 i = 0; i < Seen; i++) { float Bx = X; Button(P, Inside[i]->Name + TEXT(":  ") + Inside[i]->Status.Left(44), Bx, Y, S, ERvAct::OpenTrain, Inside[i]->Id, false, true); Y += 29 * S; }
		Line(TEXT("A new train"), Y, Pale, 1.1f);
		Y += 26 * S;
		float Bx = X;
		Button(P, TEXT("Locomotives"), Bx, Y, S, ERvAct::Page, 0, P.ShopPage == 0, true);
		Button(P, TEXT("Wagons"), Bx, Y, S, ERvAct::Page, 1, P.ShopPage == 1, true);
		Y += 34 * S;
		for (int32 i : Shop)
		{
			const TrainModel& M = Models[i];
			Bx = X;
			Button(P, TEXT("+"), Bx, Y + 4 * S, S, ERvAct::Add, i, false, true);
			Line(Text(M.name), Y, Pale, 1.05f, 42);
			Line(Dollars(M.price), Y, Warm, 1, 380);
			FString About = M.engine ? FString::Printf(TEXT("%d km/h, %d kW, %d t"), M.kmh, M.power, M.tonnes) : M.load == NOTHING ? Text(M.about) : FString::Printf(TEXT("%d %s%s%s"), M.room, UTF8_TO_TCHAR(SpecOf(M.load).unit), SpecOf(M.load).unit[0] ? TEXT(" ") : TEXT(""), UTF8_TO_TCHAR(SpecOf(M.load).name));
			Line(About, Y + 19 * S, Dim, 0.9f, 42);
			Y += 44 * S;
		}
		int64 Price = 0;
		int32 Long = 0;
		TMap<uint16, int32> Count;
		TArray<uint16> Order;
		for (uint16 M : P.Basket) { Price += Models[M].price + (Models[M].partner >= 0 ? Models[Models[M].partner].price : 0); Long += Models[M].length; if (!Count.FindOrAdd(M)++) Order.Add(M); }
		FString List;
		for (uint16 M : Order) List += FString::Printf(TEXT("%s%d x %s"), List.IsEmpty() ? TEXT("") : TEXT(",  "), Count[M], UTF8_TO_TCHAR(Models[M].name));
		Y += 6 * S;
		Line(List.IsEmpty() ? FString(TEXT("Press + to add a locomotive, and then wagons")) : List.Left(62), Y, List.IsEmpty() ? Dim : Pale);
		Y += 24 * S;
		if (Long) Line(FString::Printf(TEXT("%.0f m long"), Long / 10.0), Y, Dim);
		Y += 26 * S;
		Bx = X;
		Button(P, TEXT("Buy for ") + Dollars(Price), Bx, Y, S * 1.05f, ERvAct::Buy, 0, P.Basket.Num() > 0, P.Basket.Num() > 0);
		Button(P, TEXT("Take one off"), Bx, Y, S * 1.05f, ERvAct::Less, 0, false, P.Basket.Num() > 0);
		Button(P, TEXT("All trains"), Bx, Y, S * 1.05f, ERvAct::Back, 0, false, true);
		return;
	}
	if (const FRvTrainInfo* T = P.Info(P.Chosen))
	{
		const int32 Stops = int32(T->Orders.size());
		int32 Others = 0;
		if (P.Taking) for (const FRvTrainInfo& Other : Now.Infos->Trains) Others += Other.Id != T->Id && !Other.Orders.empty() && Other.bRoad == T->bRoad && Other.bShip == T->bShip && Other.bPlane == T->bPlane;
		int32 Asked = 0;
		for (const Order& O : T->Orders) Asked += O.kind == OrderKind::If;
		Open(292 + FMath::Max(1, Stops) * 30 + Asked * 22 + T->Odd.Num() * 21 + (P.Taking ? FMath::Clamp(Others, 1, 6) * 28 : 0));
		Line(T->Name, Y, Warm, 1.25f);
		Y += 30 * S;
		Line(T->Status.Left(66), Y, Pale);
		Y += 23 * S;
		Line(FString::Printf(TEXT("%d km/h,  %d%% full,  earned %s this year,  cost %s"), T->Kmh, T->Full, *Dollars(T->Earned), *Dollars(T->Cost)), Y, Dim, 0.95f);
		Y += 28 * S;
		float Bx = X;
		IconButton(P, int32(T->bStopped ? art::Icon::Start : art::Icon::Halt), T->bStopped ? TEXT("Start") : TEXT("Stop"), Bx, Y, S, ERvAct::Run, 0, T->bStopped && T->WhyNot.IsEmpty() && Stops > 0, true);
		IconButton(P, int32(art::Icon::Camera), TEXT("Follow (T)"), Bx, Y, S, ERvAct::Watch, 0, P.bFollow, true);
		IconButton(P, int32(art::Icon::Place), TEXT("Show where it is"), Bx, Y, S, ERvAct::Goto, 0, false, true);
		if (!T->bShip && !T->bPlane) IconButton(P, int32(art::Icon::TurnRound), TEXT("Turn round"), Bx, Y, S, ERvAct::Turn, 0, false, !T->bInDepot);
		if (!T->bRoad && !T->bShip && !T->bPlane) IconButton(P, int32(art::Icon::PassSignal), TEXT("Pass a red signal"), Bx, Y, S, ERvAct::Pass, 0, false, !T->bInDepot);
		IconButton(P, int32(art::Icon::ToDepot), T->bPlane ? TEXT("To a hangar") : TEXT("To a depot"), Bx, Y, S, ERvAct::ToDepot, 0, T->bToDepot, !T->bInDepot);
		IconButton(P, int32(art::Icon::Copy), TEXT("Copy: buy the same one, in a depot"), Bx, Y, S, ERvAct::Copy, 0, false, T->bInDepot);
		IconButton(P, int32(art::Icon::Back), TEXT("All trains"), Bx, Y, S, ERvAct::Back, 0, false, true);
		Y += 40 * S;
		Bx = X;
		Button(P, TEXT("Sell for ") + Dollars(T->Value), Bx, Y, S, ERvAct::Sell, 0, false, T->bInDepot);
		Y += 29 * S;
		Line(TEXT("Orders"), Y, Pale, 1.1f);
		Bx = X + 90 * S;
		Button(P, P.bOrdering ? TEXT("Ready") : TEXT("Add stations"), Bx, Y - 3 * S, S, ERvAct::Orders, 0, P.bOrdering, true);
		if (P.bOrdering) DrawText(T->bPlane ? TEXT("click on airports; Ctrl + click: a point to fly over") : TEXT("click on stations in the world"), Dim, Bx + 4 * S, Y, Font, S);
		Y += 32 * S;
		if (!Stops) { Line(T->bPlane ? TEXT("None yet. It needs at least two airports.") : T->bShip ? TEXT("None yet. It needs at least two docks.") : T->bRoad ? TEXT("None yet. It needs at least two stops.") : TEXT("None yet. A train needs at least two stations."), Y, Dim); Y += 30 * S; }
		for (int32 i = 0; i < Stops; i++)
		{
			Bx = X;
			Button(P, FString::FromInt(i + 1), Bx, Y, S, ERvAct::Skip, i, T->Order == i, true);
			const bool bAsk = T->Orders[i].kind == OrderKind::If;
			if (bAsk) DrawText(T->OrderNames[i].Left(64), Pale, Bx + 2 * S, Y + 30 * S, Font, 0.9f * S); // A question needs the whole line below its buttons.
			else DrawText(T->OrderNames[i].Left(30), Pale, Bx + 2 * S, Y + 4 * S, Font, S);
			Bx = X + 290 * S;
			const Order& O = T->Orders[i];
			if (O.kind == OrderKind::Station)
			{
				static const TCHAR* Loads[] = {TEXT("Loads what is there. Click: wait until one cargo is full"), TEXT("Waits until all cargo is full. Click: load nothing"), TEXT("Waits until one cargo is full. Click: until all is full"), TEXT("Loads nothing. Click: load what is there")};
				static const TCHAR* Unloads[] = {TEXT("Unloads what the station takes. Click: unload everything"), TEXT("Unloads everything. Click: transfer to another vehicle"), TEXT("Leaves the cargo here for another vehicle. Click: keep it on board"), TEXT("Keeps its cargo on board. Click: unload what the station takes")};
				IconButton(P, int32(O.load == Loading::Nothing ? art::Icon::Closed : O.load == Loading::Available ? art::Icon::Wait : art::Icon::FullLoad), Loads[int32(O.load)], Bx, Y - 1 * S, S, ERvAct::OrderDo, i, O.load != Loading::Available, true, 27);
				IconButton(P, int32(O.unload == Unloading::Transfer ? art::Icon::Transfer : O.unload == Unloading::Keep ? art::Icon::Locked : art::Icon::Unload), Unloads[int32(O.unload)], Bx, Y - 1 * S, S, ERvAct::OrderDo, i | 1 << 8, O.unload != Unloading::Accepted, true, 27);
			}
			if (O.kind == OrderKind::If)
			{
				/* A question: what is asked, less or more, the number, and the order to go on with. */
				Bx = X + 40 * S;
				static const TCHAR* Asks[] = {TEXT("Asks how full it is, in percent"), TEXT("Asks how reliable it is, in percent"), TEXT("Asks its top speed, in km/h"), TEXT("Asks its age, in years"), TEXT("Asks how many years it has left"), TEXT("Asks whether service is due"), TEXT("Always goes on with that order")};
				IconButton(P, int32(art::Icon::Condition), FString(Asks[FMath::Min(int32(O.ask), 6)]) + TEXT(". Click: another question"), Bx, Y - 1 * S, S, ERvAct::OrderDo, i | 5 << 8, false, true, 27);
				IconButton(P, int32(O.less ? art::Icon::Down : art::Icon::Up), O.less ? TEXT("If it is less than the number. Click: if it is at least the number") : TEXT("If it is at least the number. Click: if it is less"), Bx, Y - 1 * S, S, ERvAct::OrderDo, i | 6 << 8, false, true, 27);
				IconButton(P, int32(art::Icon::Minus), TEXT("Number 10 lower"), Bx, Y - 1 * S, S, ERvAct::OrderDo, i | 7 << 8, false, true, 27);
				IconButton(P, int32(art::Icon::Plus), TEXT("Number 10 higher"), Bx, Y - 1 * S, S, ERvAct::OrderDo, i | 8 << 8, false, true, 27);
				IconButton(P, int32(art::Icon::Next), TEXT("Goes on with another order"), Bx, Y - 1 * S, S, ERvAct::OrderDo, i | 9 << 8, false, true, 27);
			}
			Bx = X + 356 * S;
			IconButton(P, int32(art::Icon::Up), TEXT("Earlier in the list"), Bx, Y - 1 * S, S, ERvAct::OrderDo, i | 2 << 8, false, i > 0, 27);
			IconButton(P, int32(art::Icon::Down), TEXT("Later in the list"), Bx, Y - 1 * S, S, ERvAct::OrderDo, i | 3 << 8, false, i + 1 < Stops, 27);
			IconButton(P, int32(art::Icon::Bin), TEXT("Take this order away"), Bx, Y - 1 * S, S, ERvAct::Forget, i, false, true, 27);
			Y += (bAsk ? 52 : 30) * S;
		}
		Bx = X;
		Y += 4 * S;
		IconButton(P, int32(art::Icon::Service), T->bPlane ? TEXT("Add: service in a hangar when it is due") : TEXT("Add: service in the nearest depot when it is due"), Bx, Y, S, ERvAct::OrderDo, 4 << 8, false, Stops > 0);
		IconButton(P, int32(art::Icon::Condition), TEXT("Add a question: if it is less than half full, go on with order 1"), Bx, Y, S, ERvAct::OrderDo, 10 << 8, false, Stops > 1);
		IconButton(P, int32(art::Icon::Copy), TEXT("Copy the orders of another vehicle"), Bx, Y, S, ERvAct::Taking, 1, P.Taking == 1, true);
		IconButton(P, int32(art::Icon::Shared), TEXT("Share the orders of another vehicle: a change counts for both"), Bx, Y, S, ERvAct::Taking, 2, P.Taking == 2, true);
		Y += 40 * S;
		if (P.Taking)
		{
			/* Which one? Those of the same kind that have orders. */
			int32 Shown = 0;
			for (const FRvTrainInfo& Other : Now.Infos->Trains)
			{
				if (Other.Id == T->Id || Other.Orders.empty() || Other.bRoad != T->bRoad || Other.bShip != T->bShip || Other.bPlane != T->bPlane || Shown >= 6) continue;
				Bx = X;
				Button(P, Other.Name + TEXT(":  ") + (Other.OrderNames.Num() ? Other.OrderNames[0].Left(24) : FString()) + FString::Printf(TEXT(" ... (%d)"), int32(Other.Orders.size())), Bx, Y, S, ERvAct::TakeFrom, Other.Id, false, true);
				Y += 28 * S;
				Shown++;
			}
			if (!Shown) { Line(TEXT("No other vehicle of this kind has orders yet."), Y, Dim); Y += 28 * S; }
		}
		for (const FString& O : T->Odd) { Line(O.Left(70), Y, Red, 0.9f); Y += 21 * S; }
		return;
	}
	P.Chosen = 0;
	/* All trains and depots. */
	int32 Yards = 0;
	if (Now.Lanes) for (const auto& [Id, D] : Now.Lanes->streets->yards) Yards += D.company == 1;
	if (Now.Harbours) for (const auto& [Id, D] : Now.Harbours->yards) Yards += D.company == 1;
	TArray<TPair<uint32, FString>> Hangars;
	if (Now.Layout) for (const auto& [Id, D] : Now.Layout->slabs) if (D.field.size && D.field.hangars && !D.rig)
		if (const FRvStationInfo* I = Now.Infos->Stations.FindByPredicate([&](const FRvStationInfo& T) { return T.Id == D.station; }); I && I->Company == 1) Hangars.Emplace(Id, I->Name + TEXT(": hangar"));
	Yards = FMath::Min(8, Yards + Hangars.Num());
	const int32 Trains = FMath::Min(16, Now.Infos->Trains.Num()), Depots = FMath::Min<int32>(8, int32(std::count_if(Now.Rails->depots.begin(), Now.Rails->depots.end(), [](const auto& D) { return D.second.company == 1; })));
	Open(104 + FMath::Max(1, Trains) * 29 + FMath::Max(1, Depots + Yards) * 29);
	Line(FString::Printf(TEXT("Trains and road vehicles (%d)"), Now.Infos->Trains.Num()), Y, Warm, 1.25f);
	Y += 34 * S;
	if (!Trains) Line(TEXT("None yet. They are bought in a depot."), Y, Dim), Y += 29 * S;
	for (int32 i = 0; i < Trains; i++)
	{
		const FRvTrainInfo& T = Now.Infos->Trains[i];
		float Bx = X;
		Button(P, T.Name, Bx, Y, S, ERvAct::OpenTrain, T.Id, false, true);
		DrawText(T.Status.Left(int32((Left + W - Bx) / (8.2f * S))), Dim, Bx + 4 * S, Y + 4 * S, Font, 0.95f * S);
		Y += 29 * S;
	}
	Y += 6 * S;
	Line(TEXT("Depots"), Y, Pale, 1.1f);
	Y += 28 * S;
	if (!Depots && !Yards) Line(TEXT("None yet. Press 8: the end of a track, or with B beside a road."), Y, Dim);
	int32 Shown = 0;
	for (const auto& [Id, D] : Now.Rails->depots)
	{
		if (D.company != 1 || Shown++ >= Depots) continue;
		float Bx = X;
		Button(P, Text(D.name), Bx, Y, S, ERvAct::OpenDepot, Id, false, true);
		Y += 29 * S;
	}
	Shown = 0;
	if (Now.Lanes) for (const auto& [Id, D] : Now.Lanes->streets->yards)
	{
		if (D.company != 1 || Shown++ >= Yards) continue;
		float Bx = X;
		Button(P, Text(D.name), Bx, Y, S, ERvAct::OpenYard, Id, false, true);
		Y += 29 * S;
	}
	if (Now.Harbours) for (const auto& [Id, D] : Now.Harbours->yards)
	{
		if (D.company != 1 || Shown++ >= Yards) continue;
		float Bx = X;
		Button(P, Text(D.name), Bx, Y, S, ERvAct::OpenShipyard, Id, false, true);
		Y += 29 * S;
	}
	for (const TPair<uint32, FString>& H : Hangars)
	{
		if (Shown++ >= Yards) continue;
		float Bx = X;
		Button(P, H.Value, Bx, Y, S, ERvAct::OpenHangar, H.Key, false, true);
		Y += 29 * S;
	}
}

/** The panel at the right for a station, a depot or signals. */
void ARvHud::DrawRails(ARvPlayer& P, float S)
{
	UFont* Font = GEngine->GetMediumFont();
	const float W = 370 * S, X = Canvas->ClipX - W - 14 * S;
	float Y = 14 * S;
	const FRvAnswer* A = P.World->Answer();
	/* Why it cannot be built, in full: over as many lines as it needs. */
	const TArray<FString> Why = A && !A->bOk ? Wrap(A->Problem, W - 28 * S, Font, S) : TArray<FString>();
	const int32 Rows = (P.Tool == RvStation ? (P.StopSort == 0 ? 6 : P.StopSort >= 8 ? 3 : P.StopSort >= 3 ? 2 : 1) : P.Tool == RvSignal ? 4 : 1) + (A ? 3 : 1) + FMath::Max(0, Why.Num() - 1);
	DrawRect(Panel, X, Y, W, (48 + Rows * 21) * S);
	Y += 9 * S;
	DrawText(P.Tool == RvStation ? TEXT("Station") : P.Tool == RvDepot ? TEXT("Depot") : TEXT("Signals"), Warm, X + 12 * S, Y, Font, 1.25f * S);
	Y += 28 * S;
	auto Row = [&](const TCHAR* Name, const FString& Value, const FLinearColor& Ink) {
		DrawText(Name, Pale.CopyWithNewOpacity(0.7f), X + 12 * S, Y, Font, S);
		DrawText(Value, Ink, X + 130 * S, Y, Font, S);
		Y += 21 * S;
	};
	if (P.Tool == RvDepot) Row(TEXT("For"), P.DepotKind == 0 ? TEXT("trains   (B)") : P.DepotKind == 1 ? TEXT("buses and trucks   (B)") : P.DepotKind == 2 ? TEXT("trams   (B)") : P.DepotKind == 3 ? TEXT("ships: a shipyard   (B)") : TEXT("ships: a buoy   (B)"), Pale);
	if (P.Tool == RvStation)
	{
		const TCHAR* Sorts[] = {TEXT("railway station   (B)"), TEXT("bus stop   (B)"), TEXT("truck stop   (B)"), TEXT("yard for buses   (B)"), TEXT("yard for trucks   (B)"), TEXT("landing for ships   (B)"), TEXT("quay for ships   (B)"), TEXT("harbour with cranes   (B)"), TEXT("grass airstrip   (B)"), TEXT("town airport   (B)"), TEXT("city airport   (B)"), TEXT("international airport   (B)"), TEXT("field for helicopters   (B)"), TEXT("helicopters with a hangar   (B)")};
		Row(TEXT("Kind"), Sorts[P.StopSort], Pale);
		if (P.StopSort == 3 || P.StopSort == 4) Row(TEXT("Bays"), P.Bays == 1 ? FString(TEXT("1, beside the lane   (R, F)")) : FString::Printf(TEXT("%d   (R, F)"), P.Bays), Pale);
		if ((P.StopSort == 3 || P.StopSort == 4) && P.Bays > 1) Row(TEXT("For"), P.bYardRails ? TEXT("trams, at a road with rails   (Y)") : TEXT("vehicles with wheels   (Y)"), P.bYardRails ? Blue : Pale);
		if (P.StopSort >= 8) { Row(TEXT("Flying towards"), FString::Printf(TEXT("%.0f degrees   (R, F)"), P.AirTurn), Pale); Row(TEXT("Terminal"), P.bAirMirror ? TEXT("on the right   (C)") : TEXT("on the left   (C)"), Pale); }
	}
	if (P.Tool == RvStation && P.StopSort == 0)
	{
		/* Buttons that are easy to see: how long, how many tracks, which side and which way. */
		auto Choice = [&](const TCHAR* Name, TFunctionRef<void(float&)> Draw) {
			DrawText(Name, Pale.CopyWithNewOpacity(0.7f), X + 12 * S, Y + 3 * S, Font, S);
			float Bx = X + 96 * S;
			Draw(Bx);
			Y += 28 * S;
		};
		Choice(TEXT("Length"), [&](float& Bx) { for (const int32 Long : {100, 150, 200, 300, 400}) Button(P, FString::Printf(TEXT("%d m"), Long), Bx, Y, S, ERvAct::StationSet, Long, P.StationLong == Long, true); });
		Choice(TEXT("Tracks"), [&](float& Bx) { for (const int32 Count : {1, 2, 3, 4, 6, 8}) Button(P, FString::FromInt(Count), Bx, Y, S, ERvAct::StationSet, Count, !P.bAlong && P.Tracks == Count, !P.bAlong); if (P.bAlong) DrawText(TEXT("along this track"), Pale, Bx + 6 * S, Y + 3 * S, Font, S); });
		Choice(TEXT("Place"), [&](float& Bx) { Button(P, P.bOther ? TEXT("Right side (C)") : TEXT("Left side (C)"), Bx, Y, S, ERvAct::StationSet, 20, false, true); Button(P, TEXT("Turn (X)"), Bx, Y, S, ERvAct::StationSet, 21, false, !P.bAlong); });
	}
	if (P.Tool == RvSignal)
	{
		Row(TEXT("Kind"), FString(SignalName(P.SignalType)) + TEXT("   (V)"), Pale);
		Row(TEXT("Direction"), P.bBoth ? TEXT("one for each direction   (X)") : TEXT("one direction   (X)"), Pale);
		Row(TEXT("One way"), P.bOneWay ? TEXT("yes, nothing comes back   (C)") : TEXT("no   (C)"), Pale);
		Row(TEXT("In a row"), FString::Printf(TEXT("every %d m   (R, F)"), P.Every), Pale);
	}
	if (!A) { Row(TEXT("Next"), P.Tool == RvStation ? (P.StopSort >= 8 ? TEXT("point at flat, open land") : P.StopSort >= 5 ? TEXT("point at a shore") : P.StopSort ? TEXT("point at a road") : TEXT("choose one end")) : P.Tool == RvDepot ? (P.DepotKind == 4 ? TEXT("point at open water") : P.DepotKind == 3 ? TEXT("point at a shore") : P.DepotKind ? TEXT("point beside a road") : TEXT("the end of a track")) : TEXT("point beside a track"), Pale); return; }
	Row(TEXT("Price"), A->bOk ? Dollars(A->Cost) : FString(TEXT("-")), Pale);
	if (A->bOk) { Row(TEXT(""), A->About, A->bTight ? Red : Pale); if (A->bMoved) for (const FString& Line : Wrap(TEXT("At the mouse: ") + A->First, W - 28 * S, Font, S)) { DrawText(Line, Warm, X + 12 * S, Y, Font, S); Y += 21 * S; } }
	else for (const FString& Line : Why) { DrawText(Line, Red, X + 12 * S, Y, Font, S); Y += 21 * S; }
	const double Dot = FMath::Max(2.0, P.World->ViewPoint.Z * 0.008);
	for (const FVector& M : A->Marks) Ring(P, M, Dot, A->bTight ? Warm : ::Good, 3 * S, false);
	if (A->bOk)
	{
		/* A short line beside the mouse says what a click does. */
		float Hx = 0, Hy = 0;
		if (P.Tool != RvStation || P.StopSort || P.bTest || !GetOwningPlayerController()->GetMousePosition(Hx, Hy)) return;
		const FString Help = A->bMoved ? FString::Printf(TEXT("It does not fit here. Click: a platform of %.0f m at the nearest place that fits, %.0f m away"), A->Long, A->Moved)
			: A->bAlong ? FString::Printf(TEXT("Click: a platform of %.0f m beside this track"), A->Long)
			: FString::Printf(TEXT("Click: a station of %.0f m with %d %s. Hold and pull for another length"), A->Long, P.Tracks, P.Tracks == 1 ? TEXT("track") : TEXT("tracks"));
		float Hw = 0, Hh = 0;
		GetTextSize(Help, Hw, Hh, Font, S);
		const float Tx = FMath::Clamp(Hx + 22 * S, 0.f, Canvas->ClipX - Hw - 24 * S), Ty = Hy + 22 * S;
		DrawRect(Panel, Tx, Ty, Hw + 20 * S, Hh + 12 * S);
		DrawText(Help, Pale, Tx + 10 * S, Ty + 6 * S, Font, S);
		return;
	}
	if (!A->Where.IsZero()) Ring(P, A->Where, Dot * 1.6, Red, 3 * S, false);
	float Mx = 0, My = 0;
	if (P.bTest || A->Problem.IsEmpty() || !GetOwningPlayerController()->GetMousePosition(Mx, My)) return;
	float Tw = 0, Th = 0;
	GetTextSize(A->Problem, Tw, Th, Font, S);
	const float Tx = FMath::Clamp(Mx + 22 * S, 0.f, Canvas->ClipX - Tw - 24 * S), Ty = My + 22 * S;
	DrawRect(FLinearColor(0.16f, 0.02f, 0.012f, 0.86f), Tx, Ty, Tw + 20 * S, Th + 12 * S);
	DrawText(A->Problem, Pale, Tx + 10 * S, Ty + 6 * S, Font, S);
}

/* -------------------------------------------------------- Pictures and the test */

/** Makes a strip of land flat, so that the tests do not depend on the hills. */
void ARvPlayer::MakeFlat(const FVector2D& A, const FVector2D& B, double Height)
{
	const int32 Count = FMath::CeilToInt(FVector2D::Distance(A, B) / 45);
	for (int32 i = 0; i <= Count; i++)
	{
		const FVector2D P = FMath::Lerp(A, B, double(i) / Count);
		for (int32 k = 0; k < 45; k++) World->Do(Sculpt{Brush::Flatten, Mm(P.X), Mm(P.Y), Mm(75), 1000, 100000, Mm(Height), 9000u + i});
	}
}

/** Two lines that cross, with stations, depots, signals and a train on each. Tries some places near the wanted one. */
bool ARvPlayer::StageLines()
{
	FString Why;
	const double Height = World->Land().Height(Building.X + 300, Building.Y);
	MakeFlat(Building + FVector2D(-160, 0), Building + FVector2D(800, 0), Height);
	MakeFlat(Building + FVector2D(365, -400), Building + FVector2D(365, 400), Height);
	for (int32 Try = 0; Try < 30; Try++)
	{
		const FVector2D O = Building + FVector2D((Try % 6) * 12.0, (Try / 6 % 5) * 8.0 - 16);
		const double Turned = 0;
		Stage = O; StageTurn = Turned;
		int32 Built = 0;
		auto At = [&](double X, double Y) { return OnStage(X, Y); };
		auto Ok = [&](const Result& R) { if (R.ok) Built++; else Why = Text(R.message); return R.ok; };
		auto Platform = [&](double Ax, double Ay, double Bx, double By) {
			StationDraft D; const FVector2D A = At(Ax, Ay), B = At(Bx, By);
			D.ax = Mm(A.X); D.ay = Mm(A.Y); D.bx = Mm(B.X); D.by = Mm(B.Y); D.tracks = 1; D.join = JOIN_NONE;
			const Result R = World->Do(BuildStation{D}); StageIds.Add(R.id); return R;
		};
		auto Line = [&](double Ax, double Ay, double Bx, double By) {
			rv::Draft D; const FVector2D A = At(Ax, Ay), B = At(Bx, By);
			D.kind = Kind::Track; D.ax = Mm(A.X); D.ay = Mm(A.Y); D.bx = Mm(B.X); D.by = Mm(B.Y); D.straight = true;
			return World->Do(Build{D});
		};
		auto Rail = [&](RailTool Tool, double X, double Y) { RailDraft D; const FVector2D P = At(X, Y); D.tool = Tool; D.ax = Mm(P.X); D.ay = Mm(P.Y); return World->Do(BuildRails{D}); };
		StageIds.Reset();
		if (Ok(Platform(0, 0, 130, 0)) && Ok(Platform(600, 0, 730, 0)) && Ok(Line(130, 0, 600, 0)) && Ok(Line(0, 0, -90, 0)) && Ok(Platform(365, 200, 365, 330)) && Ok(Line(365, 200, 365, -330)) && Ok(Rail(RailTool::Depot, -90, 0)) && Ok(Rail(RailTool::Depot, 365, -330))
			&& Ok(Rail(RailTool::Signal, 300, -3)))
		{
			UE_LOG(LogTemp, Display, TEXT("Riverfold: the lines for the test are built, try %d"), Try);
			return true;
		}
		while (Built-- > 0) World->Do(rv::Undo{});
	}
	UE_LOG(LogTemp, Error, TEXT("Riverfold: no place for the lines of the test: %s"), *Why);
	return false;
}

FVector2D ARvPlayer::OnStage(double X, double Y) const { return Stage + FVector2D(X, Y).GetRotated(FMath::RadiansToDegrees(StageTurn)); }

/** Buys the trains and lets them come to the crossing. Returns an error, or nothing. */
FString ARvPlayer::StageTrains()
{
	auto Model = [](const char* Name) { const auto& M = TrainModels(); for (size_t i = 0; i < M.size(); i++) if (!strcmp(M[i].name, Name)) return uint16_t(i); return uint16_t(0); };
	const auto& Depots = World->Now().Rails->depots;
	if (Depots.size() < 2) return TEXT("no depots");
	uint32 Sheds[2] = {0, 0};
	for (const auto& [Id, D] : Depots) for (int32 i = 0; i < 2; i++) if (FVector2D::Distance(FVector2D(D.p.x, D.p.y), i ? OnStage(365, -330) : OnStage(-90, 0)) < 30) Sheds[i] = Id;
	auto Buy = [&](uint32 Shed, int32 Coaches, std::vector<uint32> Stops) {
		std::vector<uint16_t> Cars{Model("Kestrel")};
		for (int32 i = 0; i < Coaches; i++) Cars.push_back(Model("Coach"));
		const Result R = World->Do(TrainCommand{BuyTrain{Shed, Cars, 0}});
		if (!R.ok) { Tell(Text(R.message), false); return 0u; }
		std::vector<Order> List;
		for (uint32 S : Stops) { Order O; O.target = S; List.push_back(O); }
		World->Do(TrainCommand{SetOrders{R.id, List}});
		return R.id;
	};
	StageTrain[0] = Buy(Sheds[0], 4, {uint32(StageIds[0]), uint32(StageIds[1])});
	StageTrain[1] = Buy(Sheds[1], 9, {uint32(StageIds[2])});
	if (!StageTrain[0] || !StageTrain[1]) return Message;
	const Result R = World->Do(TrainCommand{RunTrain{StageTrain[1], true}});
	return R.ok ? FString() : Text(R.message);
}

/** Goes on until something is true. */
bool ARvPlayer::HurryUntil(TFunctionRef<bool()> Good, int32 Most)
{
	for (int32 i = 0; i < Most; i++) { if (Good()) return true; World->Hurry(1); }
	return Good();
}

/** Everything at once, for the speed test with -RvTrains. */
bool ARvPlayer::StageCrash()
{
	if (!StageLines() || !StageTrains().IsEmpty()) return false;
	auto Head = [&](int32 i) { const FRvTrainView* T = World->Train(StageTrain[i]); return T ? FVector2D(T->Head) - Stage : FVector2D::ZeroVector; };
	if (!HurryUntil([&] { return Head(1).Y > -45; }, 6000)) return false;
	World->Do(TrainCommand{RunTrain{StageTrain[1], false}});
	World->Do(TrainCommand{RunTrain{StageTrain[0], true}});
	if (!HurryUntil([&] { const FRvTrainView* T = World->Train(StageTrain[0]); return T && T->Speed == 0 && Head(0).X > 200 && T->State == TrainState::Driving; }, 6000)) return false;
	return World->Do(TrainCommand{PassRed{StageTrain[0]}}).ok && HurryUntil([&] { return !World->Now().Wrecks.empty(); }, 4000);
}

/** Pictures of the railway, with -RvShots -RvTrains. */
void ARvPlayer::ShootTrains(float Delta)
{
	struct FView { const TCHAR* Name; double X, Y, Distance, Yaw, Pitch, Wait; bool bPanels; };
	static const FView Views[] = {{TEXT("1-lines"), 330, 0, 560, -60, -40, 3, false}, {TEXT("2-station"), 65, 0, 75, 30, -20, 2, false}, {TEXT("3-depot"), -95, 0, 60, 215, -18, 2, false}, {TEXT("4-shop"), -95, 0, 160, 215, -35, 2, true},
		{TEXT("5-leaving"), -80, 0, 55, 205, -16, 2, false}, {TEXT("6-train"), 0, 0, 34, 60, -12, 1.5, false}, {TEXT("7-window"), 0, 0, 200, 60, -30, 1.5, true}, {TEXT("8-red-signal"), 300, 0, 45, 130, -14, 1.5, false}, {TEXT("9-crossing"), 350, 0, 150, 120, -26, 2, false},
		{TEXT("10-crash"), 365, 0, 70, 130, -22, 1.2, false}, {TEXT("11-wreck"), 365, 0, 60, 60, -20, 7, true}, {TEXT("12-preview"), 200, 120, 300, 40, -45, 1, true}};
	const int32 Count = UE_ARRAY_COUNT(Views);
	const double Turned = FMath::RadiansToDegrees(StageTurn);
	auto Log = [](const TCHAR* What, bool bOk) { UE_LOG(LogTemp, Display, TEXT("Riverfold trains: %s %s"), What, bOk ? TEXT("ok") : TEXT("FAILED")); };
	const FView& V = Views[Shot];
	if (TestWait == 0)
	{
		auto Head = [&](int32 i) { const FRvTrainView* T = World->Train(StageTrain[i]); const FVector2D H = T ? FVector2D(T->Head) - Stage : FVector2D::ZeroVector; return H.GetRotated(-Turned); };
		switch (Shot)
		{
			case 0: if (!StageLines()) { FGenericPlatformMisc::RequestExit(false); return; } break;
			case 3: ChooseTool(RvTrain); OpenDepot(World->Now().Rails->depots.begin()->first); Basket = {0, 1, 1}; break;
			case 4:
			{
				ChooseTool(RvLook);
				const FString Why = StageTrains();
				Log(*(TEXT("two trains ") + Why), Why.IsEmpty());
				Log(TEXT("the long train is on the crossing"), HurryUntil([&] { return Head(1).Y > -45; }, 6000));
				World->Do(TrainCommand{RunTrain{StageTrain[1], false}});
				World->Do(TrainCommand{RunTrain{StageTrain[0], true}});
				Log(TEXT("the train comes out"), HurryUntil([&] { return Head(0).X > -60; }, 2000));
				break;
			}
			case 5: Log(TEXT("the train drives"), HurryUntil([&] { return Head(0).X > 170; }, 6000)); break;
			case 6:
				ChooseTool(RvTrain); Chosen = StageTrain[0]; Depot = 0;
				/* With -RvAsk: the window shows a question and a service order, and the second train shares the list. */
				if (FParse::Param(FCommandLine::Get(), TEXT("RvAsk"))) if (const FRvTrainInfo* T = Info(Chosen))
				{
					std::vector<Order> List = T->Orders;
					Order Ask; Ask.kind = OrderKind::If; Ask.ask = rv::Ask::Full; Ask.value = 50; Ask.jump = 0;
					Order Service; Service.kind = OrderKind::NearestDepot; Service.only_due = true;
					List.push_back(Ask); List.push_back(Service);
					const Result Set = World->Do(TrainCommand{SetOrders{Chosen, List}});
					const Result Share = World->Do(TrainCommand{UseOrders{StageTrain[1], Chosen, true}});
					UE_LOG(LogTemp, Display, TEXT("Riverfold orders: question and service %s %s, sharing %s %s"), Set.ok ? TEXT("accepted") : TEXT("REFUSED"), UTF8_TO_TCHAR(Set.message.c_str()), Share.ok ? TEXT("accepted") : TEXT("REFUSED"), UTF8_TO_TCHAR(Share.message.c_str()));
					Taking = 2;
				}
				break;
			case 7:
				ChooseTool(RvLook);
				Log(TEXT("the first one waits at the signal"), HurryUntil([&] { const FRvTrainView* T = World->Train(StageTrain[0]); return T && T->Speed == 0 && Head(0).X > 200 && T->State == TrainState::Driving; }, 6000));
				break;
			case 9:
			{
				const Result R = World->Do(TrainCommand{PassRed{StageTrain[0]}});
				Log(*(TEXT("sent past the red signal ") + Text(R.message)), R.ok);
				Log(TEXT("collision"), HurryUntil([&] { return !World->Now().Wrecks.empty(); }, 4000));
				break;
			}
			case 11: ChooseTool(RvStation); bChain = true; From = OnStage(150, 90); break;
		}
		if (const FRvTrainInfo* I = Info(StageTrain[0])) UE_LOG(LogTemp, Display, TEXT("Riverfold trains: %s, %s"), *I->Name, *I->Status);
	}
	if (Shot == 11) { FRvWish W; W.bStation = true; const FVector2D B = OnStage(280, 90); W.Station.ax = Mm(From.X); W.Station.ay = Mm(From.Y); W.Station.bx = Mm(B.X); W.Station.by = Mm(B.Y); World->WantSite(&W); }
	bShowPanels = V.bPanels;
	FVector P, F;
	const bool bTrain = (Shot == 5 || Shot == 6) && World->TrainAt(StageTrain[0], P, F);
	const FVector2D At = bTrain ? FVector2D(P) : OnStage(V.X, V.Y);
	Focus = WantedFocus = FVector(At, 0);
	Distance = WantedDistance = V.Distance;
	Yaw = WantedYaw = V.Yaw + Turned;
	Pitch = WantedPitch = V.Pitch;
	FocusHeight = World->Surface(At.X, At.Y);
	PlaceCamera(0);
	TestWait += Delta;
	Settled = World->IsComplete() ? Settled + 1 : 0;
	/* What moves can't wait for everything. */
	if (TestWait < 1000 && TestWait > V.Wait && (Settled > 20 || TestWait > (Shot == 9 ? V.Wait : 12)))
	{
		FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Shots") / (TestName + V.Name + TEXT(".png")), V.bPanels, false);
		TestWait = 1000;
	}
	if (TestWait > 1000.5) { TestWait = 0; Settled = 0; if (++Shot >= Count) { Shot = Count - 1; FGenericPlatformMisc::RequestExit(false); } }
}

/** Pictures of all bridges and of tunnels, with -RvShots -RvSpans -RvYear=2010. */
void ARvPlayer::ShootSpans(float Delta)
{
	struct FView { const TCHAR* Name; double X, Y, Distance, Yaw, Pitch; bool bPanels; };
	static const FView Views[] = {{TEXT("1-bridges"), 120, 110, 330, 60, -32, false}, {TEXT("2-early"), 60, 30, 90, 50, -14, false}, {TEXT("3-later"), 120, 95, 120, 50, -14, false}, {TEXT("4-tall"), 120, 180, 230, 40, -10, false},
		{TEXT("5-hill"), 420, 20, 420, 30, -32, false}, {TEXT("6-mouths"), 455, 12, 75, 5, -14, false}, {TEXT("7-double"), 462, 0, 30, 10, -8, false}, {TEXT("8-road"), 462, 32, 32, 20, -10, false}, {TEXT("9-above"), 468, 12, 70, 200, -50, false}, {TEXT("10-preview"), 520, 80, 420, 60, -40, true}};
	const FView& V = Views[Shot];
	auto Line = [&](Kind K, double Ax, double Ay, double Bx, double By, double High, BridgeKind Style) {
		rv::Draft D;
		const FVector2D A = OnStage(Ax, Ay), B = OnStage(Bx, By);
		D.kind = K; D.ax = Mm(A.X); D.ay = Mm(A.Y); D.bx = Mm(B.X); D.by = Mm(B.Y); D.a_up = D.b_up = Mm(High); D.straight = true; D.steady = true; D.bridge = Style;
		return D;
	};
	if (TestWait == 0 && Shot == 0)
	{
		Stage = Building;
		StageTurn = 0;
		const double Height = World->Land().Height(Stage.X + 120, Stage.Y + 100);
		for (double Y : {0.0, 60.0, 120.0, 180.0, 240.0}) MakeFlat(OnStage(-60, Y), OnStage(330, Y), Height);
		for (double Y : {-40.0, 20.0, 80.0}) MakeFlat(OnStage(330, Y), OnStage(900, Y), Height);
		for (double Y : {-20.0, 40.0}) MakeFlat(OnStage(540, Y), OnStage(690, Y), Height + 34);
		auto Try = [&](const TCHAR* What, const rv::Draft& D) { const Result R = World->Do(Build{D}); UE_LOG(LogTemp, Display, TEXT("Riverfold spans: %s %s %s"), What, R.ok ? TEXT("ok") : TEXT("FAILED"), *Text(R.message)); };
		for (int32 i = 1; i < int32(BridgeKind::COUNT); i++) Try(UTF8_TO_TCHAR(SpecOf(BridgeKind(i)).name), Line(i % 2 ? Kind::Track : Kind::Road, 0, i * 24 - 24, i == 1 ? 100 : i == 3 ? 240 : 260, i * 24 - 24, i == 1 ? 9 : 12, BridgeKind(i)));
		Try(TEXT("tunnel"), Line(Kind::Track, 400, -3, 840, -3, 0, BridgeKind::Auto));
		Try(TEXT("tunnel beside it"), Line(Kind::Track, 400, 2.6, 840, 2.6, 0, BridgeKind::Auto));
		Try(TEXT("road tunnel"), Line(Kind::Road, 400, 32, 840, 32, 0, BridgeKind::Auto));
	}
	if (TestWait == 0 && Shot > 4 && Shot < 9)
	{
		for (const FRvPortal& P : PortalsIn(*World->Now().Net, {Stage.X + 300, Stage.Y - 60}, {Stage.X + 600, Stage.Y + 90})) UE_LOG(LogTemp, Display, TEXT("Riverfold spans: opening kind %d at %.0f, %.0f"), int32(P.Kind), P.P.x - Stage.X, P.P.y - Stage.Y);
	}
	if (Shot == 9)
	{
		ChooseTool(RvDrawTrack);
		bChain = true; bSteady = true;
		From = OnStage(400, 75);
		Draft = Line(Kind::Track, 400, 75, 840, 75, 0, BridgeKind::Auto);
		World->WantPlan(&Draft);
	}
	bShowPanels = V.bPanels;
	FVector2D At = OnStage(V.X, V.Y);
	/* The openings are where the hill begins. */
	if (Shot > 4 && Shot < 9) for (const FRvPortal& P : PortalsIn(*World->Now().Net, {Stage.X + 300, Stage.Y - 60}, {Stage.X + 600, Stage.Y + 90}))
		if (P.In.x > 0 && (P.Kind == art::TunnelArt::Kind::Road) == (Shot == 7)) At = FVector2D(P.P.x - (Shot == 8 ? 0 : 4), P.P.y + (Shot == 5 ? 14 : 0));
	Focus = WantedFocus = FVector(At, 0);
	Distance = WantedDistance = V.Distance;
	Yaw = WantedYaw = V.Yaw;
	Pitch = WantedPitch = V.Pitch;
	FocusHeight = World->Surface(At.X, At.Y);
	PlaceCamera(0);
	TestWait += Delta;
	Settled = World->IsComplete() ? Settled + 1 : 0;
	if (TestWait < 1000 && TestWait > 2 && (Settled > 30 || TestWait > 15))
	{
		FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Shots") / (TestName + V.Name + TEXT(".png")), V.bPanels, false);
		TestWait = 1000;
	}
	if (TestWait > 1000.5) { TestWait = 0; Settled = 0; if (++Shot >= UE_ARRAY_COUNT(Views)) { Shot = 0; FGenericPlatformMisc::RequestExit(false); } }
}

/** Pictures of grass, track and road from fixed places, with -RvShots -RvGround. */
void ARvPlayer::ShootGround(float Delta)
{
	struct FView { const TCHAR* Name; double X, Y, Distance, Yaw, Pitch; bool bHome; };
	static const FView Views[] = {{TEXT("1-track"), 150, 0, 20, 25, -13, false}, {TEXT("2-track-above"), 150, 0, 55, 60, -45, false}, {TEXT("3-grass"), 150, 60, 11, 40, -14, false}, {TEXT("4-station"), 65, 0, 60, 30, -22, false},
		{TEXT("5-middle"), 150, 0, 230, 50, -30, false}, {TEXT("6-road"), 0, 0, 45, -60, -22, true}, {TEXT("7-road-edge"), 0, 0, 16, 120, -14, true}, {TEXT("8-low"), 150, 6, 7, 15, -9, false}, {TEXT("9-track-far"), 300, 0, 420, 60, -38, false}, {TEXT("10-crossroads"), 0, 0, 42, 25, -38, true}, {TEXT("11-crossroads-low"), 0, 0, 20, 115, -22, true}};
	const FView& V = Views[Shot];
	if (TestWait == 0 && Shot == 0 && !StageLines()) { FGenericPlatformMisc::RequestExit(false); return; }
	bShowPanels = false;
	FVector2D At = OnStage(V.X, V.Y);
	if (V.bHome)
	{
		/* The end of a street, where the town stops. */
		const Vec2 H = World->Home();
		At = FVector2D(H.x, H.y);
		double Far = 0;
		if (World->Now().Net) for (uint32_t Id : World->Now().Net->Near(H.x - 500, H.y - 500, H.x + 500, H.y + 500))
		{
			const Edge& E = *World->Now().Net->GetEdge(Id);
			if (E.kind != Kind::Road || E.line.empty()) continue;
			const Vec2 P = E.line[E.line.size() / 2];
			if (const double D = (P - H).Length(); D > Far && D < 480) { Far = D; At = FVector2D(P.x, P.y); }
		}
		/* The last views: the crossing of four streets that is nearest to the middle of the town. */
		if (Shot >= 9 && World->Now().Net)
		{
			double Near = 1e9;
			const Network& Net = *World->Now().Net;
			for (uint32 Id = 1; Id < Net.nodes.size(); Id++) if (const Node* N = Net.GetNode(Id); N && N->edges.size() >= 4)
				if (const double D = (N->p.XY() - H).Length(); D < Near) { Near = D; At = FVector2D(N->p.x, N->p.y); }
		}
	}
	Focus = WantedFocus = FVector(At, 0);
	Distance = WantedDistance = V.Distance;
	Yaw = WantedYaw = V.Yaw + (V.bHome ? 0 : FMath::RadiansToDegrees(StageTurn));
	Pitch = WantedPitch = V.Pitch;
	FocusHeight = World->Surface(At.X, At.Y);
	PlaceCamera(0);
	TestWait += Delta;
	Settled = World->IsComplete() ? Settled + 1 : 0;
	if (TestWait < 1000 && TestWait > 4 && (Settled > 20 || TestWait > 12))
	{
		FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Shots") / (TestName + V.Name + TEXT(".png")), false, false);
		TestWait = 1000;
	}
	if (TestWait > 1000.5) { TestWait = 0; Settled = 0; if (++Shot >= int32(UE_ARRAY_COUNT(Views))) { Shot = UE_ARRAY_COUNT(Views) - 1; FGenericPlatformMisc::RequestExit(false); } }
}

/** Pictures of the traffic on the roads, with -RvShots -RvRoads -RvYear=1975. */
void ARvPlayer::ShootRoads(float Delta)
{
	struct FView { const TCHAR* Name; int32 Spot; double Distance, Yaw, Pitch; };
	static const FView Views[] = {{TEXT("1-town"), 0, 130, 30, -40}, {TEXT("2-street"), 0, 26, 30, -13}, {TEXT("3-country"), 1, 38, 0, -20}, {TEXT("4-avenue"), 2, 46, 0, -24}, {TEXT("5-crossing"), 3, 34, 35, -17}, {TEXT("6-crossing-above"), 3, 60, 80, -50},
		{TEXT("7-depot"), 4, 42, 20, -22}, {TEXT("7b-depot-gate"), 4, 30, 110, -14}, {TEXT("7c-depot-gate"), 4, 30, 250, -14}, {TEXT("8-stop"), 5, 24, 25, -16}, {TEXT("9-yard"), 6, 80, 30, -34}, {TEXT("10-bus"), 7, 22, 30, -14},
		{TEXT("11-rails"), 2, 40, 20, -22}, {TEXT("11b-rails-above"), 2, 150, 20, -50}, {TEXT("12-lights"), 8, 34, 25, -20}, {TEXT("13-lights-above"), 8, 70, 70, -45}};
	static FVector2D Spots[9];
	static double Turns[9];
	static uint32 Bus = 0;
	if (TestWait == 0 && Shot == 0)
	{
		/* Three streets of the home town, far from each other: a country road, an avenue, and one that a track crosses. */
		const Vec2 H = World->Home();
		struct FRoad { uint32 Id; Vec2 P, Way; double Far; };
		TArray<FRoad> Roads;
		if (World->Now().Net) for (uint32_t Id : World->Now().Net->Near(H.x - 500, H.y - 500, H.x + 500, H.y + 500))
		{
			const Edge& E = *World->Now().Net->GetEdge(Id);
			if (E.kind != Kind::Road || E.Length() < 60) continue;
			const Vec2 P = E.path.At(E.Length() / 2);
			if ((P - H).Length() < 480) Roads.Add({Id, P, E.path.Direction(E.Length() / 2), (P - H).Length()});
		}
		Roads.Sort([](const FRoad& A, const FRoad& B) { return A.Far > B.Far; });
		/* The street view: along the street nearest to the middle. */
		Spots[0] = FVector2D(H.x, H.y); Turns[0] = 0;
		if (Roads.Num()) { const FRoad& R = Roads.Last(); Spots[0] = FVector2D(R.P.x, R.P.y); Turns[0] = FMath::RadiansToDegrees(FMath::Atan2(R.Way.y, R.Way.x)) - 30; }
		for (int32 Found = 1; Found < 4; Found++)
		{
			Spots[Found] = Spots[0]; Turns[Found] = 0;
			FString Why;
			for (const FRoad& R : Roads)
			{
				bool bNear = false;
				for (int32 i = 1; i < Found; i++) bNear |= FVector2D::Distance(Spots[i], FVector2D(R.P.x, R.P.y)) < 140;
				if (bNear) continue;
				Result Done;
				FVector2D At(R.P.x, R.P.y);
				if (Found == 1)
				{
					/* A new road out of the town. */
					const Vec2 Out = (R.P - H).Unit(), A = R.P + Out * 60, B = R.P + Out * 330;
					rv::Draft D;
					D.kind = Kind::Road; D.road = RoadKind::Country; D.ax = Mm(A.x); D.ay = Mm(A.y); D.bx = Mm(B.x); D.by = Mm(B.y); D.straight = true;
					Done = World->Do(Build{D});
					At = FVector2D((A.x + B.x) / 2, (A.y + B.y) / 2);
					Turns[Found] = FMath::RadiansToDegrees(FMath::Atan2(Out.y, Out.x)) - 55;
				}
				else if (Found == 2)
				{
					ChangeRoad C;
					C.ax = C.bx = Mm(R.P.x); C.ay = C.by = Mm(R.P.y);
					C.value = int8(RoadKind::Avenue);
					C.houses = true;
					Done = World->Do(C);
				}
				else
				{
					rv::Draft D;
					const Vec2 A = R.P + R.Way.Left() * 70, B = R.P - R.Way.Left() * 70;
					D.kind = Kind::Track; D.ax = Mm(A.x); D.ay = Mm(A.y); D.bx = Mm(B.x); D.by = Mm(B.y); D.straight = true;
					Done = World->Do(Build{D});
				}
				if (!Done.ok) { Why = Text(Done.message); continue; }
				Spots[Found] = At;
				if (Found > 1) Turns[Found] = FMath::RadiansToDegrees(FMath::Atan2(R.Way.y, R.Way.x)) - 55;
				Why = TEXT("ok");
				break;
			}
			UE_LOG(LogTemp, Display, TEXT("Riverfold roads: %s: %s"), Found == 1 ? TEXT("a country road") : Found == 2 ? TEXT("an avenue") : TEXT("a track over a street"), *Why);
		}
		/* A depot, two stops and a yard on the new road, and a bus that drives between the stops. */
		for (int32 i = 4; i < 8; i++) { Spots[i] = Spots[1]; Turns[i] = Turns[1]; }
		const Edge* E = nullptr;
		double Near = 80;
		if (const NetworkPtr Net = World->Now().Net) for (uint32_t Id : Net->Near(Spots[1].X - 100, Spots[1].Y - 100, Spots[1].X + 100, Spots[1].Y + 100))
		{
			const Edge& C = *Net->GetEdge(Id);
			if (C.kind != Kind::Road || C.road != RoadKind::Country) continue;
			const Vec2 P = C.path.At(C.Length() / 2);
			if (const double Far = FVector2D::Distance(Spots[1], FVector2D(P.x, P.y)); Far < Near) { Near = Far; E = &C; }
		}
		if (E)
		{
			const double Long = E->Length();
			auto On = [&](double Part, double Aside) { const Vec2 P = E->path.At(Long * Part) + E->path.Direction(Long * Part).Left() * Aside; return FVector2D(P.x, P.y); };
			auto Say = [](const TCHAR* What, const Result& R) { UE_LOG(LogTemp, Display, TEXT("Riverfold roads: %s: %s"), What, R.ok ? TEXT("ok") : *Text(R.message)); };
			RoadDraft Y;
			Y.x = Mm(On(0.14, 9).X); Y.y = Mm(On(0.14, 9).Y);
			const Result Shed = World->Do(BuildRoads{Y});
			Say(TEXT("a depot beside the road"), Shed);
			Spots[4] = On(0.14, 0);
			auto Stop = [&](double Part, double Aside, int32 Bays, const TCHAR* What) {
				StationDraft D;
				D.kind = StopKind::Bus; D.join = JOIN_NONE; D.bays = uint8(Bays);
				D.ax = D.bx = Mm(On(Part, Aside).X); D.ay = D.by = Mm(On(Part, Aside).Y);
				Say(What, World->Do(BuildStation{D}));
			};
			Stop(0.3, 3, 0, TEXT("a bus stop"));
			Stop(0.94, 3, 0, TEXT("a second bus stop"));
			Stop(0.62, 9, 3, TEXT("a yard with three bays"));
			Spots[5] = On(0.3, 0); Spots[6] = On(0.62, 14);
			/* With -RvPlots=N: a street with design N beside it, from the country road into the fields. */
			if (int32 Which = -1; FParse::Value(FCommandLine::Get(), TEXT("RvPlots="), Which) && Which >= 0 && Which < int32(OwnDesigns().size()))
			{
				for (const double Part : {0.2, 0.4, 0.75, 0.85, 0.15, 0.5})
				{
					for (const double Side : {-1.0, 1.0})
					{
						const FVector2D A = On(Part, 0), B = On(Part, Side * 260);
						rv::Draft D;
						D.kind = Kind::Road; D.ax = Mm(A.X); D.ay = Mm(A.Y); D.bx = Mm(B.X); D.by = Mm(B.Y); D.straight = true;
						const rv::Plan Line = MakePlan(World->Land(), *World->Now().Net, {}, D);
						const LayerPlan Extra = LayOut(*World->Now().Net, Line, OwnDesigns()[Which]);
						UE_LOG(LogTemp, Display, TEXT("Riverfold beside: %s: plan %d, problem '%s', %d more, %d rows, %d plots"), UTF8_TO_TCHAR(OwnDesigns()[Which].name.c_str()), int32(Line.ok), UTF8_TO_TCHAR(Extra.problem.c_str()), int32(Extra.more.size()), int32(Extra.rows.size()), int32(Extra.plots.size()));
						Build All{D, Extra.more, Extra.rows, Extra.walls, Extra.plots};
						const Result Done = World->Do(All);
						Say(TEXT("a street with a design beside it"), Done);
						if (Done.ok) { Spots[6] = On(Part, Side * 130); Which = -1; break; }
					}
					if (Which < 0) break;
				}
			}
			/* With -RvLay: one bay beside the lane, in the view of the yard. */
			if (FParse::Param(FCommandLine::Get(), TEXT("RvLay"))) for (double Part : {0.12, 0.45, 0.8, 0.2}) { const int32 Before = World->Now().Layout ? int32(World->Now().Layout->berths.size()) : 0; Stop(Part, -3, 1, TEXT("a bay beside the lane")); World->Hurry(2); if (World->Now().Layout && int32(World->Now().Layout->berths.size()) > Before) { Spots[6] = On(Part, -8); break; } }
			TArray<uint32> Stations;
			if (World->Now().Layout) for (const auto& [Id, B] : World->Now().Layout->berths) if (B.kind == StopKind::Bus && !B.yard) Stations.AddUnique(B.station);
			int32 Model = -1;
			for (int32 i = 0; i < int32(RoadModels().size()); i++) if (!RoadModels()[i].tram && OnSale(RoadModels()[i], World->Now().Date.year) && (Model < 0 || RoadModels()[i].load == Cargo::People)) { Model = i; if (RoadModels()[i].load == Cargo::People) break; }
			if (Shed.ok && Model >= 0 && Stations.Num() >= 2)
			{
				const Result Bought = World->Do(TrafficCommand{BuyRoad{Shed.id, uint16(Model), NOTHING}});
				Say(TEXT("buying a bus"), Bought);
				Bus = Bought.id;
				std::vector<Order> List(2);
				List[0].target = Stations[0]; List[1].target = Stations[1];
				Say(TEXT("its orders"), World->Do(TrafficCommand{SetOrders{Bus, List}}));
				Say(TEXT("starting it"), World->Do(TrafficCommand{RunTrain{Bus, true}}));
			}
			else UE_LOG(LogTemp, Display, TEXT("Riverfold roads: no bus: depot %d, model %d, %d stations"), int32(Shed.ok), Model, Stations.Num());
		}
		{
			/* Rails in the avenue, and lights at the nearest crossing of four roads. */
			ChangeRoad C;
			C.ax = C.bx = Mm(Spots[2].X); C.ay = C.by = Mm(Spots[2].Y);
			C.what = ChangeRoad::What::Tram; C.value = 1;
			const Result Railed = World->Do(C);
			UE_LOG(LogTemp, Display, TEXT("Riverfold roads: rails in the avenue: %s"), Railed.ok ? TEXT("ok") : *Text(Railed.message));
			Spots[8] = Spots[0]; Turns[8] = 0;
			double Best = 1e9;
			if (const NetworkPtr Net = World->Now().Net) for (uint32 i = 1; i < Net->nodes.size(); i++)
			{
				const Node* N = Net->GetNode(i);
				if (!N || N->edges.size() < 4) continue;
				bool bRoads = true;
				for (uint32_t Id : N->edges) bRoads &= Net->GetEdge(Id)->kind == Kind::Road;
				if (const double Far = FVector2D::Distance(FVector2D(N->p.x, N->p.y), Spots[2]); bRoads && Far < Best) { Best = Far; Spots[8] = FVector2D(N->p.x, N->p.y); }
			}
			RoadDraft L;
			L.tool = RoadTool::Rule; L.rule = Rule::Lights; L.x = Mm(Spots[8].X); L.y = Mm(Spots[8].Y);
			const Result Lit = World->Do(BuildRoads{L});
			UE_LOG(LogTemp, Display, TEXT("Riverfold roads: lights at a crossing: %s"), Lit.ok ? TEXT("ok") : *Text(Lit.message));
		}
		World->Hurry(2400);
		int32 Lamps = 0;
		for (uint8 Lamp : World->Now().Lamps) Lamps += Lamp != 0;
		UE_LOG(LogTemp, Display, TEXT("Riverfold roads: %d arms with a lamp near the camera"), Lamps);
		int32 Cars = 0;
		for (const FRvRoadView& V : World->Now().Wheels) Cars += V.bCar;
		UE_LOG(LogTemp, Display, TEXT("Riverfold roads: %d cars near the camera, %d level crossings"), Cars, World->Now().Gates ? World->Now().Gates->Num() : 0);
	}
	const FView& V = Views[Shot];
	bShowPanels = false;
	FVector2D At = Spots[V.Spot];
	/* The last view follows the bus. */
	FVector Place, Forward;
	if (V.Spot == 7 && Bus && World->TrainAt(Bus, Place, Forward)) { At = FVector2D(Place); Turns[7] = FMath::RadiansToDegrees(FMath::Atan2(Forward.Y, Forward.X)) + 120; if (TestWait < 0.1) if (const FRvTrainInfo* I = Info(Bus)) UE_LOG(LogTemp, Display, TEXT("Riverfold roads: the bus: %s"), *I->Status); }
	Focus = WantedFocus = FVector(At, 0);
	Distance = WantedDistance = V.Distance;
	Yaw = WantedYaw = V.Yaw + Turns[V.Spot];
	Pitch = WantedPitch = V.Pitch;
	FocusHeight = World->Surface(At.X, At.Y);
	PlaceCamera(0);
	TestWait += Delta;
	Settled = World->IsComplete() ? Settled + 1 : 0;
	if (TestWait < 1000 && TestWait > 5 && (Settled > 20 || TestWait > 14))
	{
		FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Shots") / (TestName + V.Name + TEXT(".png")), false, false);
		TestWait = 1000;
	}
	if (TestWait > 1000.5) { TestWait = 0.001; Settled = 0; if (++Shot >= int32(UE_ARRAY_COUNT(Views))) { Shot = UE_ARRAY_COUNT(Views) - 1; FGenericPlatformMisc::RequestExit(false); } }
}

/** Pictures of docks, a shipyard and a ship that sails between two docks, with -RvShots -RvShips. */
void ARvPlayer::ShootShips(float Delta)
{
	struct FView { const TCHAR* Name; int32 Spot; double Distance, Yaw, Pitch; };
	static const FView Views[] = {{TEXT("1-dock"), 0, 150, 30, -30}, {TEXT("2-dock-low"), 0, 60, 60, -14}, {TEXT("3-second-dock"), 1, 190, 30, -35}, {TEXT("4-shipyard"), 2, 130, 30, -28}, {TEXT("5-shipyard-low"), 2, 60, 70, -12},
		{TEXT("6-ship"), 3, 90, 40, -22}, {TEXT("7-ship-low"), 3, 45, 100, -9}, {TEXT("8-ship-far"), 3, 600, 30, -40}};
	static FVector2D Spots[4];
	static double Turns[4];
	static uint32 Boat = 0;
	if (TestWait == 0 && Shot == 0)
	{
		const Vec2 H = World->Home();
		for (int32 i = 0; i < 4; i++) { Spots[i] = FVector2D(H.x, H.y); Turns[i] = 0; }
		const Terrain& Land = World->Land();
		/* Places where land ends and water begins, nearest first. */
		struct FShore { Vec2 P, Out; };
		TArray<FShore> Shores;
		for (double R = 300; R < 9000 && Shores.Num() < 400; R += 120) for (int32 k = 0; k < 40; k++)
		{
			const Vec2 Way{FMath::Cos(k * 0.157), FMath::Sin(k * 0.157)}, P = H + Way * R;
			if (FMath::Abs(P.x) > 15500 || FMath::Abs(P.y) > 15500 || Land.Water(P.x, P.y) != Terrain::NO_WATER) continue;
			for (int32 d = 0; d < 8; d++)
			{
				const Vec2 Out{FMath::Cos(d * 0.785), FMath::Sin(d * 0.785)}, Wet = P + Out * 70, Far = P + Out * 200;
				if (Land.Water(Wet.x, Wet.y) != Terrain::NO_WATER && Land.Water(Far.x, Far.y) != Terrain::NO_WATER) { Shores.Add({P + Out * 30, Out}); break; }
			}
		}
		auto Say = [](const TCHAR* What, const Result& R) { UE_LOG(LogTemp, Display, TEXT("Riverfold ships: %s: %s"), What, R.ok ? TEXT("ok") : *Text(R.message)); return R.ok; };
		TArray<uint32> Stations;
		TArray<Vec2> Docks;
		FString Why;
		for (const FShore& S : Shores)
		{
			if (Docks.Num() >= 2) break;
			if (Docks.Num() == 1 && ((S.P - Docks[0]).Length() < 500 || (S.P - Docks[0]).Length() > 2500)) continue;
			StationDraft D;
			D.kind = StopKind::Dock; D.join = JOIN_NONE; D.bays = Docks.Num() ? 3 : 2;
			D.ax = D.bx = Mm(S.P.x); D.ay = D.by = Mm(S.P.y);
			const Result Done = World->Do(BuildStation{D});
			if (!Done.ok) { Why = Text(Done.message); continue; }
			Spots[Docks.Num()] = FVector2D(S.P.x, S.P.y); Turns[Docks.Num()] = FMath::RadiansToDegrees(FMath::Atan2(S.Out.y, S.Out.x)) + 180;
			Docks.Add(S.P);
		}
		UE_LOG(LogTemp, Display, TEXT("Riverfold ships: %d shores found, %d docks built, last refusal: %s"), Shores.Num(), Docks.Num(), *Why);
		if (World->Now().Layout) for (const auto& [Id, B] : World->Now().Layout->berths) if (B.kind == StopKind::Dock) Stations.AddUnique(B.station);
		uint32 Yard = 0;
		if (Docks.Num()) for (const FShore& S : Shores)
		{
			if ((S.P - Docks[0]).Length() < 250 || (S.P - Docks[0]).Length() > 1500 || (Docks.Num() > 1 && (S.P - Docks[1]).Length() < 250)) continue;
			HarbourDraft D;
			D.x = Mm(S.P.x); D.y = Mm(S.P.y);
			auto Draw = [&](const TCHAR* When) {
				/* A map of letters: W water, a to z the height of dry ground in half metres above the lowest water near it. */
				for (int32 y = 300; y >= -300; y -= 30)
				{
					FString Row;
					for (int32 x = -300; x <= 300; x += 15)
					{
						const double Gx = S.P.x + x, Gy = S.P.y + y, Hh = Land.Height(Gx, Gy), Ww = Land.Water(Gx, Gy, Hh);
						Row += Ww != Terrain::NO_WATER ? TEXT('~') : TCHAR(TEXT('a') + FMath::Clamp(int32(Hh * 2) % 26, 0, 25));
					}
					UE_LOG(LogTemp, Display, TEXT("Riverfold map %s %s"), When, *Row);
				}
			};
			if (FParse::Param(FCommandLine::Get(), TEXT("RvWaterLog"))) Draw(TEXT("before"));
			const Result Done = World->Do(BuildHarbour{D});
			if (!Done.ok) { Why = Text(Done.message); continue; }
			if (FParse::Param(FCommandLine::Get(), TEXT("RvWaterLog"))) { World->Hurry(300); Draw(TEXT("after ")); }
			Yard = Done.id;
			Spots[2] = FVector2D(S.P.x, S.P.y); Turns[2] = FMath::RadiansToDegrees(FMath::Atan2(S.Out.y, S.Out.x)) + 180;
			HarbourDraft Mark;
			Mark.tool = HarbourTool::Buoy; Mark.x = Mm(S.P.x + S.Out.x * 220); Mark.y = Mm(S.P.y + S.Out.y * 220);
			Say(TEXT("a buoy"), World->Do(BuildHarbour{Mark}));
			break;
		}
		UE_LOG(LogTemp, Display, TEXT("Riverfold ships: shipyard %u, %d stations with a dock, last refusal: %s"), Yard, Stations.Num(), *Why);
		if (Yard && Stations.Num() >= 2)
		{
			for (int32 i = 0; i < int32(ShipModels().size()) && !Boat; i++) if (OnSale(ShipModels()[i], World->Now().Date.year))
			{
				const Result Bought = World->Do(ShipCommand{BuyShip{Yard, uint16(i), NOTHING}});
				if (Say(TEXT("buying a ship"), Bought)) Boat = Bought.id;
			}
			std::vector<Order> List(2);
			List[0].target = Stations[0]; List[1].target = Stations[1];
			Say(TEXT("its orders"), World->Do(ShipCommand{SetOrders{Boat, List}}));
			Say(TEXT("starting it"), World->Do(ShipCommand{RunTrain{Boat, true}}));
		}
		World->Hurry(1500);
		UE_LOG(LogTemp, Display, TEXT("Riverfold ships: %d ships on the water"), World->Now().Ships.Num());
	}
	const FView& V = Views[Shot];
	bShowPanels = false;
	FVector2D At = Spots[V.Spot];
	FVector Place, Forward;
	if (V.Spot == 3 && Boat && World->TrainAt(Boat, Place, Forward)) { At = FVector2D(Place); Turns[3] = FMath::RadiansToDegrees(FMath::Atan2(Forward.Y, Forward.X)); if (TestWait < 0.1) if (const FRvTrainInfo* I = Info(Boat)) UE_LOG(LogTemp, Display, TEXT("Riverfold ships: the ship: %s"), *I->Status); }
	Focus = WantedFocus = FVector(At, 0);
	Distance = WantedDistance = V.Distance;
	Yaw = WantedYaw = V.Yaw + Turns[V.Spot];
	Pitch = WantedPitch = V.Pitch;
	FocusHeight = World->Surface(At.X, At.Y);
	PlaceCamera(0);
	TestWait += Delta;
	Settled = World->IsComplete() ? Settled + 1 : 0;
	if (TestWait < 1000 && TestWait > 5 && (Settled > 20 || TestWait > 14))
	{
		FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Shots") / (TestName + V.Name + TEXT(".png")), false, false);
		TestWait = 1000;
	}
	if (TestWait > 1000.5) { TestWait = 0.001; Settled = 0; if (++Shot >= int32(UE_ARRAY_COUNT(Views))) { Shot = UE_ARRAY_COUNT(Views) - 1; FGenericPlatformMisc::RequestExit(false); } }
}

/** Pictures of an airport of each size, with -RvShots -RvAir. */
void ARvPlayer::ShootAir(float Delta)
{
	struct FView { const TCHAR* Name; int32 Spot; double Distance, Yaw, Pitch; };
	static const FView Views[] = {{TEXT("1-grass"), 0, 420, 30, -35}, {TEXT("1-grass-low"), 0, 120, 60, -16}, {TEXT("2-town"), 1, 700, 30, -40}, {TEXT("2-town-low"), 1, 170, 70, -18}, {TEXT("3-city"), 2, 1100, 30, -42}, {TEXT("3-city-low"), 2, 220, 110, -18},
		{TEXT("4-large"), 3, 1700, 30, -45}, {TEXT("4-large-low"), 3, 300, 70, -20}, {TEXT("4-large-above"), 3, 500, 0, -85}, {TEXT("5-pads"), 4, 110, 30, -30}, {TEXT("6-pads-hangar"), 5, 130, 30, -30},
		{TEXT("7-plane"), 6, 70, 40, -14}, {TEXT("7-plane-b"), 6, 120, 130, -20}, {TEXT("7-plane-c"), 6, 60, 200, -8}, {TEXT("7-plane-d"), 6, 300, 60, -30}, {TEXT("7-plane-e"), 6, 80, 300, -12}, {TEXT("7-plane-f"), 6, 150, 20, -25},
		{TEXT("8-second"), 7, 70, 60, -14}, {TEXT("8-second-b"), 7, 110, 150, -18}, {TEXT("9-helicopter"), 8, 40, 40, -15}, {TEXT("9-helicopter-b"), 8, 70, 140, -20}, {TEXT("7-plane-g"), 6, 90, 40, -14}, {TEXT("7-plane-h"), 6, 200, 100, -30}};
	static FVector2D Spots[9];
	static double Turns[9];
	static uint32 Craft[3] = {};
	if (TestWait == 0 && Shot == 0)
	{
		const Vec2 H = World->Home();
		for (int32 i = 0; i < 9; i++) { Spots[i] = FVector2D(H.x, H.y); Turns[i] = 0; }
		TArray<Vec2> Built;
		uint32 Slabs[FIELDS + 1] = {}, Halts[FIELDS + 1] = {};
		for (int32 Size = 1; Size <= FIELDS; Size++)
		{
			FString Why;
			bool bDone = false;
			for (double R = 400; R < 12000 && !bDone; R += 300) for (int32 k = 0; k < 24 && !bDone; k++)
			{
				const Vec2 P = H + Vec2{FMath::Cos(k * 0.262), FMath::Sin(k * 0.262)} * R;
				if (FMath::Abs(P.x) > 14000 || FMath::Abs(P.y) > 14000) continue;
				bool bNear = false;
				for (const Vec2& Q : Built) bNear |= (Q - P).Length() < 3500;
				if (bNear) continue;
				for (int32 d = 0; d < 4 && !bDone; d++)
				{
					StationDraft D;
					D.kind = StopKind::Air; D.join = JOIN_NONE; D.bays = uint8(Size);
					D.ax = D.bx = Mm(P.x); D.ay = D.by = Mm(P.y);
					D.has_dir = true; D.dx = Mm(P.x + 1000 * FMath::Cos(d * 0.785)); D.dy = Mm(P.y + 1000 * FMath::Sin(d * 0.785));
					const Result Done = World->Do(BuildStation{D});
					if (!Done.ok) { Why = Text(Done.message); continue; }
					Spots[Size - 1] = FVector2D(P.x, P.y); Turns[Size - 1] = d * 45.0;
					Built.Add(P); bDone = true;
				}
			}
			UE_LOG(LogTemp, Display, TEXT("Riverfold air: size %d (%s): %s, last refusal: %s"), Size, UTF8_TO_TCHAR(FieldOf(Size).name), bDone ? TEXT("built") : TEXT("not built"), *Why);
		}
		if (World->Now().Layout) for (const auto& [Id, S] : World->Now().Layout->slabs) if (S.field.size)
			if (const FieldPtr Plan = PlanOf(S))
			{
				Slabs[S.field.size] = Id; Halts[S.field.size] = S.station;
				int32 Stands = 0;
				for (const auto& [Bid, B] : World->Now().Layout->berths) if (B.kind == StopKind::Air && B.yard == S.id) Stands++;
				UE_LOG(LogTemp, Display, TEXT("Riverfold air: slab %u size %d: %d stands as berths, %d hangars, %d runways of %d m, %d links, wall %.0f, row %.0f, lane %.0f, between runways %.0f"), S.id, int32(S.field.size), Stands, int32(S.field.hangars), int32(S.field.runways), S.field.length, int32(Plan->links.size()), Plan->wall, Plan->row_y, Plan->lane_y, Plan->height);
			}
		auto Say = [](const TCHAR* What, const Result& R) { UE_LOG(LogTemp, Display, TEXT("Riverfold air: %s: %s"), What, R.ok ? TEXT("ok") : *Text(R.message)); return R.ok; };
		/* Two aircraft between the airports with a runway, and a helicopter between the two fields for them. */
		auto Buy = [&](int32 Which, int32 From, int32 To, bool bRises, bool bLargest) {
			if (!Slabs[From] || !Halts[To]) return;
			const FieldSpec& Spec = FieldOf(From);
			int32 Best = -1;
			for (int32 i = 0; i < int32(PlaneModels().size()); i++)
			{
				const PlaneModel& M = PlaneModels()[i];
				if (!OnSale(M, World->Now().Date.year) || M.Rises() != bRises || !Fits(Spec, M.span / 10.0, M.length / 10.0) || M.runway > FieldOf(To).length || M.runway > Spec.length) continue;
				if (Best < 0 || (bLargest ? M.span > PlaneModels()[Best].span : M.span < PlaneModels()[Best].span)) Best = i;
			}
			if (Best < 0) { UE_LOG(LogTemp, Display, TEXT("Riverfold air: nothing fits at size %d"), From); return; }
			const Result Bought = World->Do(PlaneCommand{BuyPlane{Slabs[From], uint16(Best), NOTHING}});
			if (!Say(*FString::Printf(TEXT("buying a %s"), UTF8_TO_TCHAR(PlaneModels()[Best].name)), Bought)) return;
			Craft[Which] = Bought.id;
			std::vector<Order> List(2);
			List[0].target = Halts[To]; List[1].target = Halts[From];
			/* For a picture at a stand it waits there until it is full. */
			if (FParse::Param(FCommandLine::Get(), TEXT("RvAirStand"))) List[0].load = Loading::FullAny;
			/* With -RvAirPoint the first one also flies over a point beside its way. */
			if (Which == 0 && FParse::Param(FCommandLine::Get(), TEXT("RvAirPoint")))
			{
				const Result Put = World->Do(PlaneCommand{PutPoint{Mm(World->Home().x + 1500), Mm(World->Home().y + 2500)}});
				Say(TEXT("a point to fly over"), Put);
				if (Put.ok) { Order O; O.kind = OrderKind::Waypoint; O.target = Put.id; List.push_back(O); }
			}
			Say(TEXT("its orders"), World->Do(PlaneCommand{SetOrders{Craft[Which], List}}));
			Say(TEXT("starting it"), World->Do(PlaneCommand{RunTrain{Craft[Which], true}}));
		};
		Buy(0, Slabs[3] ? 3 : 2, Slabs[4] ? 4 : 2, false, true);
		Buy(1, 2, Slabs[3] ? 3 : 4, false, false);
		Buy(2, 6, 5, true, false);
		World->Hurry(FParse::Param(FCommandLine::Get(), TEXT("RvAirLong")) ? 2400 : 250);
		/* With -RvAirStand: go on until the first aircraft stands at a stand of the other airport. */
		if (FParse::Param(FCommandLine::Get(), TEXT("RvAirStand")) && Craft[0])
		{
			int32 Rounds = 0;
			bool bLeft = false;
			for (; Rounds < 1200; Rounds++)
			{
				World->Hurry(20);
				const FRvPlaneView* Mine = World->Now().Planes.FindByPredicate([](const FRvPlaneView& V) { return V.Id == Craft[0]; });
				if (Mine && Mine->Phase >= uint8(Plane::Phase::Flying)) bLeft = true;
				if (Mine && bLeft && Mine->Phase == uint8(Plane::Phase::Parked)) { World->Hurry(120); break; }
			}
			UE_LOG(LogTemp, Display, TEXT("Riverfold air: waited %d rounds for the first aircraft to stand at a stand"), Rounds);
		}
		UE_LOG(LogTemp, Display, TEXT("Riverfold air: %d aircraft are out"), World->Now().Planes.Num());
	}
	const FView& V = Views[Shot];
	bShowPanels = false;
	FVector2D At = Spots[V.Spot];
	FVector Place, Forward;
	double High = -1;
	if (V.Spot >= 6 && Craft[V.Spot - 6] && World->TrainAt(Craft[V.Spot - 6], Place, Forward))
	{
		At = FVector2D(Place); High = Place.Z; Turns[V.Spot] = FMath::RadiansToDegrees(FMath::Atan2(Forward.Y, Forward.X));
		if (TestWait >= 1000 && TestWait - Delta < 1000) if (const FRvTrainInfo* I = Info(Craft[V.Spot - 6])) UE_LOG(LogTemp, Display, TEXT("Riverfold air: %s: %s: %s, %.0f m above the land"), V.Name, *I->Name, *I->Status, Place.Z - World->Surface(At.X, At.Y));
	}
	Focus = WantedFocus = FVector(At, 0);
	Distance = WantedDistance = V.Distance;
	Yaw = WantedYaw = V.Yaw + Turns[V.Spot];
	Pitch = WantedPitch = V.Pitch;
	Aloft = High >= 0 ? FMath::Max(0.0, High - World->Surface(At.X, At.Y)) : 0;
	FocusHeight = World->Surface(At.X, At.Y) + Aloft;
	PlaceCamera(0);
	TestWait += Delta;
	Settled = World->IsComplete() ? Settled + 1 : 0;
	if (TestWait < 1000 && TestWait > 5 && (Settled > 20 || TestWait > 14))
	{
		FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Shots") / (TestName + V.Name + TEXT(".png")), false, false);
		TestWait = 1000;
	}
	if (TestWait > 1000.5) { TestWait = 0.001; Settled = 0; if (++Shot >= int32(UE_ARRAY_COUNT(Views))) { Shot = UE_ARRAY_COUNT(Views) - 1; FGenericPlatformMisc::RequestExit(false); } }
}

/** Pictures of a track with wires, a monorail and a maglev, each with a train, with -RvShots -RvWays -RvYear=2015. */
void ARvPlayer::ShootWays(float Delta)
{
	struct FView { const TCHAR* Name; int32 Kind; int32 Spot; double Distance, Yaw, Pitch; };
	static const FView Views[] = {{TEXT("1-wires-train"), 0, 2, 45, 35, -12},
		{TEXT("2-beam-bend"), 1, 0, 90, 30, -22}, {TEXT("2-beam-depot"), 1, 1, 70, 150, -20}, {TEXT("2-beam-train"), 1, 2, 45, 35, -12}, {TEXT("2-beam-train-front"), 1, 2, 30, 170, -6},
		{TEXT("2-beam-road"), 1, 4, 42, 40, -24}, {TEXT("2-beam-cross"), 1, 5, 42, 40, -28}, {TEXT("2-beam-switch"), 1, 6, 60, 200, -28},
		{TEXT("3-glide-bend"), 2, 0, 90, 30, -22}, {TEXT("3-glide-depot"), 2, 1, 70, 150, -20}, {TEXT("3-glide-train"), 2, 2, 45, 35, -12}, {TEXT("3-glide-train-front"), 2, 2, 30, 170, -6},
		{TEXT("3-glide-road"), 2, 4, 42, 40, -24}, {TEXT("3-glide-cross"), 2, 5, 42, 40, -28}, {TEXT("3-glide-switch"), 2, 6, 60, 200, -28}};
	static FVector2D Spots[3][7];
	static double Turns[3][7];
	static uint32 Riding[3] = {};
	if (TestWait == 0 && Shot == 0)
	{
		const Vec2 H = World->Home();
		const Rail Kinds[3] = {Rail::Electric, Rail::Monorail, Rail::Maglev};
		const char* Engines[3] = {"Larkspur", "Heron", "Moonbeam"};
		const char* Coaches[3] = {"Swift coach", "Beam coach", "Glide coach"};
		auto Model = [](const char* Name) { const auto& M = TrainModels(); for (size_t i = 0; i < M.size(); i++) if (!strcmp(M[i].name, Name)) return uint16_t(i); return uint16_t(0); };
		auto Say = [](const TCHAR* What, const Result& R) { UE_LOG(LogTemp, Display, TEXT("Riverfold ways: %s: %s"), What, R.ok ? TEXT("ok") : *Text(R.message)); return R.ok; };
		int32 Try = 0;
		for (int32 K = 0; K < 3; K++)
		{
			for (int32 s = 0; s < 7; s++) { Spots[K][s] = FVector2D(H.x, H.y); Turns[K][s] = 0; }
			FString Why;
			for (; Try < 90; Try++)
			{
				/* A straight piece, a bend and a straight piece. */
				const double Angle = Try * 0.71, Far = 700 + 260 * (Try % 9);
				const Vec2 Way{FMath::Cos(Angle), FMath::Sin(Angle)}, Side = Way.Left(), A = H + Way * Far, B = A + Way * 420, C = B + Way * 330 + Side * 240, D2 = C + Side * 380;
				auto Piece = [&](Vec2 From, Vec2 To) { rv::Draft D; D.kind = Kind::Track; D.rail = Kinds[K]; D.ax = Mm(From.x); D.ay = Mm(From.y); D.bx = Mm(To.x); D.by = Mm(To.y); return D; };
				/* On land that is nearly level already, made flat, so that a depot and platforms fit. */
				const Terrain& Land = World->Land();
				const double High = Land.Height(A.x, A.y), Base = Land.Height(H.x, H.y);
				bool bFits = High > Base - 8;
				for (const Vec2 Q : {B, C, D2, (B + C) * 0.5, A + Way * 290 + Side * 90, A + Way * 290 - Side * 90, A + Way * 540 - Side * 60}) bFits &= FMath::Abs(Land.Height(Q.x, Q.y) - High) < 14;
				if (!bFits) { Why = TEXT("hills or water"); continue; }
				auto Flat = [&](Vec2 From, Vec2 To) { MakeFlat(FVector2D(From.x, From.y), FVector2D(To.x, To.y), High); };
				Flat(A - Way * 60, B); Flat(A + Way * 250 - Side * 90, A + Way * 250 + Side * 90); Flat(A + Way * 330 - Side * 90, A + Way * 330 + Side * 90); Flat(A + Way * 370, A + Way * 540 - Side * 60); Flat(B, B + Way * 200 + Side * 40); Flat(B + Way * 200 + Side * 40, C); Flat(C, D2 + Side * 60);
				Build All{Piece(A, B)};
				All.more = {Piece(B, C), Piece(C, D2)};
				const Result Done = World->Do(All);
				if (!Done.ok) { Why = Text(Done.message); continue; }
				Try++;
				const Vec2 Bend = B + Way * 200 + Side * 60;
				Spots[K][0] = FVector2D(Bend.x, Bend.y); Turns[K][0] = FMath::RadiansToDegrees(Angle);
				Spots[K][1] = FVector2D(A.x, A.y); Turns[K][1] = FMath::RadiansToDegrees(Angle);
				Spots[K][3] = FVector2D(D2.x, D2.y); Turns[K][3] = FMath::RadiansToDegrees(Angle) + 90;
				/* A road over it, a track through it, and a track that leaves it. */
				for (int32 s = 4; s < 7; s++) { const Vec2 P = A + Way * (s == 4 ? 250 : s == 5 ? 330 : 395); Spots[K][s] = FVector2D(P.x, P.y); Turns[K][s] = FMath::RadiansToDegrees(Angle); }
				rv::Draft Street;
				Street.kind = Kind::Road; Street.straight = true;
				Street.ax = Mm((A + Way * 250 - Side * 70).x); Street.ay = Mm((A + Way * 250 - Side * 70).y); Street.bx = Mm((A + Way * 250 + Side * 70).x); Street.by = Mm((A + Way * 250 + Side * 70).y);
				Say(TEXT("a road over it"), World->Do(Build{Street}));
				Say(TEXT("a track through it"), World->Do(Build{Piece(A + Way * 330 - Side * 70, A + Way * 330 + Side * 70)}));
				rv::Draft Leg = Piece(A + Way * 370, A + Way * 540 - Side * 55);
				Leg.has_dir = true; Leg.dx = Mm(Way.x); Leg.dy = Mm(Way.y);
				Say(TEXT("a track that leaves it"), World->Do(Build{Leg}));
				if (const Network* Net = World->Now().Net.get()) { int32 Three = 0, Four = 0; for (const NodePtr& N : Net->nodes) if (N && N->edges.size() > 2) { bool bTrack = true; for (uint32 Id : N->edges) bTrack &= Net->GetEdge(Id)->kind == Kind::Track; if (bTrack) (N->edges.size() == 3 ? Three : Four)++; } UE_LOG(LogTemp, Display, TEXT("Riverfold ways: nodes of tracks with three ends: %d, with four: %d"), Three, Four); }
				RailDraft Shed;
				Shed.tool = RailTool::Depot; Shed.ax = Mm(A.x); Shed.ay = Mm(A.y);
				const Result Depot2 = World->Do(BuildRails{Shed});
				Say(TEXT("a depot"), Depot2);
				uint32 Halts[2] = {};
				for (int32 h = 0; h < 2; h++)
				{
					const Vec2 From = h ? C + Side * 120 : A + Way * 40, To = h ? C + Side * 300 : A + Way * 200;
					StationDraft St;
					St.ax = Mm(From.x); St.ay = Mm(From.y); St.bx = Mm(To.x); St.by = Mm(To.y); St.along = true; St.join = JOIN_NONE;
					if (Say(TEXT("a station beside the track"), World->Do(BuildStation{St})) && World->Now().Layout) for (const auto& [Id, S] : World->Now().Layout->slabs) Halts[h] = FMath::Max(Halts[h], S.station);
				}
				if (Depot2.ok)
				{
					const Result Bought = World->Do(TrainCommand{BuyTrain{Depot2.id, {Model(Engines[K]), Model(Coaches[K]), Model(Coaches[K]), Model(Coaches[K])}, 0}});
					if (Say(*FString::Printf(TEXT("buying a %s"), UTF8_TO_TCHAR(Engines[K])), Bought))
					{
						Riding[K] = Bought.id;
						std::vector<Order> List(2);
						List[0].target = Halts[1]; List[1].target = Halts[0];
						Say(TEXT("its orders"), World->Do(TrainCommand{SetOrders{Riding[K], List}}));
						if (!FParse::Param(FCommandLine::Get(), TEXT("RvWaysStill"))) Say(TEXT("starting it"), World->Do(TrainCommand{RunTrain{Riding[K], true}}));
					}
				}
				break;
			}
			UE_LOG(LogTemp, Display, TEXT("Riverfold ways: %s: %s, last refusal: %s"), UTF8_TO_TCHAR(SpecOf(Kinds[K]).name), Spots[K][0] != FVector2D(H.x, H.y) ? TEXT("built") : TEXT("not built"), *Why);
		}
		/* Until the trains are in the bend. */
		World->Hurry(FParse::Param(FCommandLine::Get(), TEXT("RvWaysLong")) ? 420 : 270);
		if (FParse::Param(FCommandLine::Get(), TEXT("RvWaysStill"))) Shot = 5;
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("RvWaysStill")) && Shot > 7 && Shot < 12) Shot = 12;
	const FView& V = Views[Shot];
	bShowPanels = false;
	FVector2D At = Spots[V.Kind][V.Spot];
	double Turn = Turns[V.Kind][V.Spot];
	FVector Place, Forward;
	if (V.Spot == 2 && Riding[V.Kind] && World->TrainAt(Riding[V.Kind], Place, Forward))
	{
		At = FVector2D(Place); Turn = FMath::RadiansToDegrees(FMath::Atan2(Forward.Y, Forward.X));
		if (TestWait >= 1000 && TestWait - Delta < 1000) if (const FRvTrainInfo* I = Info(Riding[V.Kind])) UE_LOG(LogTemp, Display, TEXT("Riverfold ways: %s: %s, %d km/h"), V.Name, *I->Status, I->Kmh);
	}
	Focus = WantedFocus = FVector(At, 0);
	Distance = WantedDistance = V.Distance;
	Yaw = WantedYaw = V.Yaw + Turn;
	Pitch = WantedPitch = V.Pitch;
	FocusHeight = World->Surface(At.X, At.Y);
	PlaceCamera(0);
	TestWait += Delta;
	Settled = World->IsComplete() ? Settled + 1 : 0;
	if (TestWait < 1000 && TestWait > 5 && (Settled > 20 || TestWait > 14))
	{
		FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Shots") / (TestName + V.Name + TEXT(".png")), false, false);
		TestWait = 1000;
	}
	if (TestWait > 1000.5) { TestWait = 0.001; Settled = 0; if (++Shot >= int32(UE_ARRAY_COUNT(Views))) { Shot = UE_ARRAY_COUNT(Views) - 1; FGenericPlatformMisc::RequestExit(false); } }
}

/** Pictures of canals and locks, with -RvShots -RvCanals. */
void ARvPlayer::ShootCanals(float Delta)
{
	struct FView { const TCHAR* Name; int32 Spot; double Distance, Yaw, Pitch; };
	static const FView Views[] = {{TEXT("1-canal"), 0, 70, 25, -28}, {TEXT("2-canal-low"), 0, 26, 15, -12}, {TEXT("3-canal-far"), 0, 420, 40, -40}, {TEXT("4-lock"), 1, 80, 30, -30}, {TEXT("5-lock-low"), 1, 34, 12, -14}, {TEXT("6-lock-above"), 1, 130, 90, -60}, {TEXT("7-lock-end"), 2, 38, 50, -38}, {TEXT("8-lock-end-above"), 2, 40, 90, -80}, {TEXT("9-lock-other-end"), 3, 38, 230, -38}};
	static FVector2D Spots[4];
	static double Turn = 0;
	if (TestWait == 0 && Shot == 0)
	{
		const Vec2 H = World->Home();
		Spots[0] = Spots[1] = FVector2D(H.x, H.y);
		int32 Built = 0;
		bool bLock = false;
		FString Why;
		for (int32 Try = 0; Try < 72 && !bLock && Built < 4; Try++)
		{
			const double Angle = Try * 0.61, Far = 350 + 170 * (Try % 9);
			const Vec2 Way{FMath::Cos(Angle), FMath::Sin(Angle)}, A = H + Way * Far, B = A + Vec2{FMath::Cos(Angle + 1.1), FMath::Sin(Angle + 1.1)} * 700;
			rv::Draft D;
			D.kind = Kind::Canal; D.ax = Mm(A.x); D.ay = Mm(A.y); D.bx = Mm(B.x); D.by = Mm(B.y); D.straight = true;
			const Result Done = World->Do(Build{D});
			if (!Done.ok) { Why = Text(Done.message); continue; }
			Built++;
			const Edge* Newest = nullptr;
			for (const EdgePtr& E : World->Now().Net->edges) if (E && E->kind == Kind::Canal && (!Newest || E->id > Newest->id)) Newest = E.get();
			if (!Newest) continue;
			const Vec2 M = Newest->path.At(Newest->Length() / 2), Dir = Newest->path.Direction(Newest->Length() / 2);
			if (Built == 1 || !Newest->locks.empty()) { Spots[0] = FVector2D(M.x, M.y); Turn = FMath::RadiansToDegrees(FMath::Atan2(Dir.y, Dir.x)); }
			if (!Newest->locks.empty()) { const double S = Newest->locks[0].s; const Vec2 L = Newest->path.At(S), A2 = Newest->path.At(S - 50), B2 = Newest->path.At(S + 50); Spots[1] = FVector2D(L.x, L.y); Spots[2] = FVector2D(A2.x, A2.y); Spots[3] = FVector2D(B2.x, B2.y); bLock = true; }
			UE_LOG(LogTemp, Display, TEXT("Riverfold canals: a canal of %.0f m with %d locks, water at %.1f m"), Newest->Length(), int32(Newest->locks.size()), Newest->Z(0));
		}
		UE_LOG(LogTemp, Display, TEXT("Riverfold canals: %d built, a lock: %d, last refusal: %s"), Built, int32(bLock), *Why);
		if (!bLock) Spots[1] = Spots[2] = Spots[3] = Spots[0];
		/* With -RvAqueduct: a canal with raised ends, until one stands on an aqueduct. The views of the lock show it. */
		if (FParse::Param(FCommandLine::Get(), TEXT("RvAqueduct"))) for (int32 Try = 0; Try < 60; Try++)
		{
			const double Angle = Try * 0.83 + 0.4, Far = 900 + 210 * (Try % 8);
			const Vec2 Way{FMath::Cos(Angle), FMath::Sin(Angle)}, A = H + Way * Far, B = A + Vec2{FMath::Cos(Angle + 1.3), FMath::Sin(Angle + 1.3)} * 420;
			rv::Draft D;
			D.kind = Kind::Canal; D.ax = Mm(A.x); D.ay = Mm(A.y); D.bx = Mm(B.x); D.by = Mm(B.y); D.straight = true;
			D.a_up = D.b_up = Mm(9); D.bridge = BridgeKind(int32(BridgeKind::Stone) + Try % 4);
			const Result Done = World->Do(Build{D});
			if (!Done.ok) { Why = Text(Done.message); continue; }
			const Edge* Found = nullptr;
			int32 At = 0;
			for (const EdgePtr& E : World->Now().Net->edges) if (E && E->kind == Kind::Canal) for (int32 i = 0; i < int32(E->bridge.size()); i++) if (E->bridge[i] == uint8(Bed::Bridge)) { Found = E.get(); At = i; break; }
			if (!Found) { World->Do(rv::Undo{}); continue; }
			int32 Last = At;
			while (Last + 1 < int32(Found->bridge.size()) && Found->bridge[Last + 1] == uint8(Bed::Bridge)) Last++;
			const double S = (At + Last) / 2.0 * Found->Spacing();
			const Vec2 M = Found->path.At(S), Dir = Found->path.Direction(S);
			Spots[1] = FVector2D(M.x, M.y); Turn = FMath::RadiansToDegrees(FMath::Atan2(Dir.y, Dir.x));
			UE_LOG(LogTemp, Display, TEXT("Riverfold canals: an aqueduct of %.0f m, kind %d, water at %.1f m, ground %.1f m"), (Last - At) * Found->Spacing(), int32(Found->bridge_kind), Found->Z(S), World->Land().Height(M.x, M.y));
			break;
		}
		UE_LOG(LogTemp, Display, TEXT("Riverfold canals: after the aqueduct, last refusal: %s"), *Why);
		/* With -RvLeaf: a road and a track over the first canal, on bridges that open. The views of the lock show them. */
		if (FParse::Param(FCommandLine::Get(), TEXT("RvLeaf")))
		{
			const Edge* Canal = nullptr;
			for (const EdgePtr& E : World->Now().Net->edges) if (E && E->kind == Kind::Canal && E->locks.empty() && (!Canal || E->Length() > Canal->Length())) Canal = E.get();
			if (Canal)
			{
				const double Mid = Canal->Length() / 2;
				const Vec2 M = Canal->path.At(Mid), Dir = Canal->path.Direction(Mid), Side = Dir.Left();
				int32 Spot = 1;
				for (int32 Which = 0; Which < 3; Which++)
				{
					static double Next = 70;
					Vec2 C = M;
					Result Done;
					for (; Next < Canal->Length() - 60 && !Done.ok; Next += 45)
					{
						C = Canal->path.At(Next);
						const Vec2 A = C - Side * 230, B = C + Side * 230;
						rv::Draft D;
						D.kind = Which == 1 ? Kind::Track : Kind::Road;
						D.ax = Mm(A.x); D.ay = Mm(A.y); D.bx = Mm(B.x); D.by = Mm(B.y); D.straight = true; D.steady = true; D.opens = true;
						if (Which == 1) D.rail = Rail::Electric;
						if (Which == 2) { D.road = RoadKind::Avenue; D.tram = true; D.bridge = BridgeKind::Iron; }
						Done = World->Do(Build{D});
						if (!Done.ok) UE_LOG(LogTemp, Display, TEXT("Riverfold leaf %d at %.0f m: %s"), Which, Next, *Text(Done.message));
					}
					Next += 60;
					int32 Leaves = 0;
					for (const EdgePtr& E : World->Now().Net->edges) if (E) for (const Leaf& L : E->leaves) { Leaves++; const Vec2 P = E->path.At(L.s); if (FVector2D::Distance(FVector2D(P.x, P.y), FVector2D(C.x, C.y)) < 60 && Spot < 4) { Spots[Spot] = FVector2D(P.x, P.y); } }
					if (Done.ok) Spot++;
					UE_LOG(LogTemp, Display, TEXT("Riverfold leaf %d: %s %s, %d parts that open in all"), Which, Done.ok ? TEXT("built") : TEXT("refused:"), *Text(Done.message), Leaves);
				}
				Turn = FMath::RadiansToDegrees(FMath::Atan2(Side.y, Side.x));
			}
		}
		/* With -RvMark: the first lighthouse in the views of the canal, and the first transmitter in those of the lock. */
		if (FParse::Param(FCommandLine::Get(), TEXT("RvMark")) && World->Now().Map)
		{
			int32 Seen[2] = {0, 0};
			for (const Landmark& Mark : World->Now().Map->Landmarks())
			{
				const int32 Which = Mark.kind == LandmarkKind::Lighthouse ? 0 : 1;
				if (!Seen[Which]++) { if (Which) Spots[1] = Spots[2] = Spots[3] = FVector2D(Mark.p.x, Mark.p.y); else Spots[0] = FVector2D(Mark.p.x, Mark.p.y); }
			}
			UE_LOG(LogTemp, Display, TEXT("Riverfold marks: %d lighthouses and %d transmitters"), Seen[0], Seen[1]);
		}
		World->Hurry(200);
	}
	const FView& V = Views[Shot];
	bShowPanels = false;
	const FVector2D At = Spots[V.Spot];
	Focus = WantedFocus = FVector(At, 0);
	Distance = WantedDistance = V.Distance;
	Yaw = WantedYaw = V.Yaw + Turn;
	Pitch = WantedPitch = V.Pitch;
	FocusHeight = World->Surface(At.X, At.Y);
	PlaceCamera(0);
	TestWait += Delta;
	Settled = World->IsComplete() ? Settled + 1 : 0;
	if (TestWait < 1000 && TestWait > 5 && (Settled > 20 || TestWait > 14))
	{
		FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Shots") / (TestName + V.Name + TEXT(".png")), false, false);
		TestWait = 1000;
	}
	if (TestWait > 1000.5) { TestWait = 0.001; Settled = 0; if (++Shot >= int32(UE_ARRAY_COUNT(Views))) { Shot = UE_ARRAY_COUNT(Views) - 1; FGenericPlatformMisc::RequestExit(false); } }
}

/**
 * Moves the camera as a player does and saves every frame, with -RvTest=NAME -RvFilm. A script then looks for squares that flash.
 * The camera follows the clock, so the speed is that of the game even when saving makes the frames slow.
 */
void ARvPlayer::Film(float Delta)
{
	static double T = -1;
	static int32 Count = 0;
	static FString Times;
	const Vec2 H = World->Home();
	bShowPanels = false;
	auto Set = [&](double X, double Y, double D, double InYaw, double InPitch) {
		Focus = WantedFocus = FVector(X, Y, 0); Distance = WantedDistance = D; Yaw = WantedYaw = InYaw; Pitch = WantedPitch = InPitch;
		FocusHeight = World->Surface(X, Y);
		PlaceCamera(0);
	};
	if (T < 0)
	{
		Set(H.x, H.y, 350, -60, -35);
		TestWait += Delta;
		Settled = World->IsComplete() ? Settled + 1 : 0;
		if (Settled > 40 || TestWait > 25) T = 0;
		return;
	}
	T += FMath::Min(Delta, 0.1f);
	auto Ease = [](double A) { A = FMath::Clamp(A, 0.0, 1.0); return A * A * (3 - 2 * A); };
	int32 Part = 0;
	if (T < 8) { Part = 0; Set(H.x + 400 * Ease(T / 8), H.y, 350, -60 + 90 * Ease(T / 8), -35); }                                   // A slow turn and walk.
	else if (T < 15) { Part = 1; Set(H.x + 400, H.y, 350 * FMath::Pow(5000.0 / 350, Ease((T - 8) / 7)), 30, -35 - 15 * Ease((T - 8) / 7)); } // Zooming out.
	else if (T < 22) { Part = 2; Set(H.x + 400, H.y, 5000 * FMath::Pow(90.0 / 5000, Ease((T - 15) / 7)), 30, -50 + 25 * Ease((T - 15) / 7)); } // And in.
	else if (T < 30) { Part = 3; Set(H.x + 400 + 2600 * Ease((T - 22) / 8), H.y + 900 * Ease((T - 22) / 8), 90 + 500 * FMath::Sin(UE_PI * (T - 22) / 8), 30, -25 - 15 * FMath::Sin(UE_PI * (T - 22) / 8)); } // A fast flight.
	else if (T < 38) { Part = 4; Set(H.x + 3000 - 700 * (T - 30) / 8, H.y + 900, 70, 30 + 40 * (T - 30) / 8, -16); }                    // Low and steady.
	else if (T < 44) { Part = 5; Set(H.x + 2300, H.y + 900, 70 * FMath::Pow(1500.0 / 70, Ease((T - 38) / 6)), 70, -16 - 30 * Ease((T - 38) / 6)); } // Zooming out from the ground.
	else
	{
		FFileHelper::SaveStringToFile(Times, *(FPaths::ProjectSavedDir() / TEXT("Film") / (TestName + TEXT(".txt"))));
		FGenericPlatformMisc::RequestExit(false);
		return;
	}
	Times += FString::Printf(TEXT("%d %.3f %d\n"), Count, T, Part);
	FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Film") / FString::Printf(TEXT("%s_%05d.bmp"), *TestName, Count++), false, false);
}

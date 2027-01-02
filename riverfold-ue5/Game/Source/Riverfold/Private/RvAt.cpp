// Pictures from any place of any world, for tests only: -RvShots -RvAt="view;view;..." (with -RvOpen=NAME for a saved game). No button and no key leads here.
// A view is  what:distance:yaw:pitch:seconds:extra  and everything after `what` may be left out.
//   what      x,y (metres) | town | town2 | farm | bus | truck | cart | car | train | ship | plane | stop | station | dock | airport | newbus | person.
//             newbus: buys a bus in the nearest own depot to the first town, gives it the two nearest own bus stops and starts it. Only on a copy of a game.
//             Later views with newbus follow that same bus. person: somebody who walks near where the camera was, so a view of a town comes first.
//             After a vehicle: #3 the third one, #empty the least loaded, #full the fullest. After a station: #3 the third one, otherwise the one where most waits.
//   yaw       Degrees. Of a vehicle: from its own direction, so 90 looks at its side and 0 from behind.
//   seconds   The world goes on for so long before the picture, so a row of the same view shows what happens.
//   extra     seat: from the driver's seat, and then yaw and pitch turn the head. window: with the window of that station or vehicle. seat+window: both.
// The log gets a line "Riverfold at:" for every vehicle and station that it could choose, and one for every picture.
#include "RvWorld.h"
#include "RvNear.h"
#include "RvPlayer.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

using namespace rv;

namespace {
struct FAtView { FString What, Pick, Extra; double Far = 60, Yaw = 0, Pitch = -25, Wait = 3; };
struct FAtFound { bool bIs = false, bWalks = false; uint32 Id = 0; FVector P = FVector::ZeroVector; double Yaw = 0; uint32 Station = 0; };

TArray<FAtView> AtViews()
{
	TArray<FAtView> All;
	FString Line;
	FParse::Value(FCommandLine::Get(), TEXT("RvAt="), Line, false);
	TArray<FString> Each;
	Line.ParseIntoArray(Each, TEXT(";"));
	for (const FString& One : Each)
	{
		TArray<FString> Parts;
		One.ParseIntoArray(Parts, TEXT(":"), false);
		if (Parts.IsEmpty() || Parts[0].IsEmpty()) continue;
		FAtView V;
		if (!Parts[0].Split(TEXT("#"), &V.What, &V.Pick)) V.What = Parts[0];
		auto Number = [&](int32 i, double& To) { if (Parts.IsValidIndex(i) && Parts[i].IsNumeric()) To = FCString::Atod(*Parts[i]); };
		Number(1, V.Far); Number(2, V.Yaw); Number(3, V.Pitch); Number(4, V.Wait);
		if (Parts.IsValidIndex(5)) V.Extra = Parts[5];
		V.Far = FMath::Clamp(V.Far, 2.0, 30000.0); V.Pitch = FMath::Clamp(V.Pitch, -89.0, 30.0); V.Wait = FMath::Clamp(V.Wait, 0.2, 600.0);
		All.Add(V);
	}
	return All;
}

/** The middle of a station's part, its number, and how much waits there in all. */
struct FAtStation { uint32 Station = 0; FVector P = FVector::ZeroVector; double Yaw = 0; int32 Waits = 0; const TCHAR* Kind = TEXT("station"); };
TArray<FAtStation> AtStations(const FRvMoment& Now)
{
	TArray<FAtStation> All;
	if (!Now.Layout) return All;
	auto Waits = [&](uint32 Station) { int32 Sum = 0; if (Now.More) if (const auto* List = Now.More->Goods.Find(Stations::PlaceOf(Station))) for (const auto& [Kind, Amount] : *List) Sum += Amount; return Sum; };
	for (const auto& [Id, S] : Now.Layout->slabs)
	{
		if (S.line.empty()) continue;
		const Vec3 M = S.At(S.Length() / 2);
		const Vec2 D = S.Direction(S.Length() / 2);
		All.Add({S.station, FVector(M.x, M.y, M.z), FMath::RadiansToDegrees(FMath::Atan2(D.y, D.x)), Waits(S.station), S.dock ? TEXT("dock") : S.field.size ? TEXT("airport") : S.bays ? TEXT("stop") : TEXT("station")});
	}
	for (const auto& [Id, B] : Now.Layout->berths)
	{
		if (B.kind == StopKind::Rail || B.yard || B.line.empty()) continue; // Those have a slab above.
		const Vec2 M = B.line[B.line.size() / 2], D = B.line.back() - B.line.front();
		All.Add({B.station, FVector(M.x, M.y, 0), FMath::RadiansToDegrees(FMath::Atan2(D.y, D.x)), Waits(B.station), TEXT("stop")});
	}
	All.StableSort([](const FAtStation& A, const FAtStation& B) { return A.Waits > B.Waits; });
	return All;
}

struct FAtRide { uint32 Id = 0; const TCHAR* Kind = TEXT(""); float Fill = 0; };
TArray<FAtRide> AtRides(const FRvMoment& Now)
{
	TArray<FAtRide> All;
	for (const FRvTrainView& T : Now.Fleet) if (T.State != TrainState::InDepot) All.Add({T.Id, TEXT("train"), 0});
	for (const FRvRoadView& R : Now.Wheels) All.Add({R.Id, R.bCart ? TEXT("cart") : R.bCar ? TEXT("car") : Cargo(R.Cargo) == Cargo::People ? TEXT("bus") : TEXT("truck"), R.Fill});
	for (const FRvShipView& S : Now.Ships) All.Add({S.Id, TEXT("ship"), S.Fill});
	for (const FRvPlaneView& P : Now.Planes) All.Add({P.Id, TEXT("plane"), 0});
	return All;
}
}

void ARvPlayer::ShootAt(float Delta)
{
	static const TArray<FAtView> Views = AtViews();
	static FAtFound Found;
	static bool bListed = false, bSits = false;
	static uint32 NewBus = 0;
	if (Views.IsEmpty()) { UE_LOG(LogTemp, Error, TEXT("Riverfold at: -RvAt= names no view")); RvQuit(TEXT("the test is done")); return; }
	const FRvMoment& Now = World->Now();
	const FAtView& V = Views[FMath::Min(Shot, Views.Num() - 1)];
	const bool bSeat = V.Extra.Contains(TEXT("seat")), bWindow = V.Extra.Contains(TEXT("window"));
	if (!bListed)
	{
		bListed = true;
		for (const FAtStation& S : AtStations(Now)) UE_LOG(LogTemp, Display, TEXT("Riverfold at: %s %u at %.0f,%.0f, %d wait there"), S.Kind, S.Station, S.P.X, S.P.Y, S.Waits);
		for (const FAtRide& R : AtRides(Now)) { FVector P(0), F(1, 0, 0); if (const FRvRoadView* Car = Now.Wheels.FindByPredicate([&](const FRvRoadView& W) { return W.Id == R.Id && W.bCar; })) { if (Car->Holds.Num()) P = Car->Holds[0]; } else World->TrainAt(R.Id, P, F); UE_LOG(LogTemp, Display, TEXT("Riverfold at: %s %u at %.0f,%.0f, %.0f%% full"), R.Kind, R.Id, P.X, P.Y, R.Fill * 100); }
	}
	if (TestWait == 0)
	{
		/* Chosen once for each picture. A vehicle is then followed by its number. */
		Found = {};
		const Vec2 H = World->Home();
		const int32 Nth = V.Pick.IsNumeric() ? FMath::Max(0, FCString::Atoi(*V.Pick) - 1) : 0;
		if (FString X, Y; V.What.Split(TEXT(","), &X, &Y)) { Found.bIs = true; Found.P = FVector(FCString::Atod(*X), FCString::Atod(*Y), 0); }
		else if (V.What == TEXT("town")) { Found.bIs = true; Found.P = FVector(H.x, H.y, 0); }
		else if (V.What == TEXT("town2")) { if (Now.Map && !Now.Map->Towns().empty()) { Found.bIs = true; Found.P = FVector(Now.Map->Towns()[0].p.x, Now.Map->Towns()[0].p.y, 0); } }
		else if (V.What == TEXT("newbus"))
		{
			if (!NewBus && Now.Lanes && Now.Lanes->streets && Now.Layout)
			{
				const Yard* Shed = nullptr;
				for (const auto& [Id, Y] : Now.Lanes->streets->yards) if (Y.company == RvMe() && !Y.tram && (!Shed || (Y.p.XY() - H).Length() < (Shed->p.XY() - H).Length())) Shed = &Y;
				TArray<TPair<double, uint32>> Stops;
				if (Shed) for (const auto& [Id, B] : Now.Layout->berths) if (B.kind == StopKind::Bus && !B.line.empty() && !Stops.ContainsByPredicate([&](const TPair<double, uint32>& S) { return S.Value == B.station; }))
					if (const auto Owner = Now.Layout->owners.find(B.station); Owner != Now.Layout->owners.end() && Owner->second == RvMe()) Stops.Add({(B.line[0] - Shed->p.XY()).Length(), B.station});
				Stops.Sort([](const TPair<double, uint32>& A, const TPair<double, uint32>& B) { return A.Key < B.Key; });
				int32 Model = -1;
				for (int32 i = 0; i < int32(RoadModels().size()) && Model < 0; i++) if (!RoadModels()[i].tram && RoadModels()[i].load == Cargo::People && OnSale(RoadModels()[i], Now.Date.year, int(RvClimeOf(Now.Map.get())))) Model = i;
				if (Shed && Model >= 0 && Stops.Num() >= 2)
				{
					const Result Bought = World->Do(TrafficCommand{BuyRoad{Shed->id, uint16(Model), NOTHING}});
					std::vector<Order> List(2);
					List[0].target = Stops[0].Value; List[1].target = Stops[1].Value;
					const Result Ordered = World->Do(TrafficCommand{SetOrders{Bought.id, List}}), Started = World->Do(TrafficCommand{RunTrain{Bought.id, true}});
					UE_LOG(LogTemp, Display, TEXT("Riverfold at: a new bus %u from depot %u to stations %u and %u: bought %d, orders %d, started %d"), Bought.id, Shed->id, Stops[0].Value, Stops[1].Value, int32(Bought.ok), int32(Ordered.ok), int32(Started.ok));
					if (Bought.ok) { NewBus = Bought.id; Found.P = FVector(Shed->p.x, Shed->p.y, Shed->p.z); Found.Yaw = FMath::RadiansToDegrees(FMath::Atan2(-Shed->in.y, -Shed->in.x)); }
				}
				else UE_LOG(LogTemp, Display, TEXT("Riverfold at: no new bus: depot %d, model %d, %d own bus stops"), int32(Shed != nullptr), Model, Stops.Num());
			}
			if (NewBus) { Found.bIs = true; Found.Id = NewBus; }
		}
		else if (V.What == TEXT("person")) { Found.bIs = Found.bWalks = true; Found.P = FVector(Focus.X, Focus.Y, 1e9); World->bWantWalkers = true; }
		else if (V.What == TEXT("farm")) { double Far = 1e12; if (Now.Sites) for (const SitePtr& S : *Now.Sites) if (S->kind == Works::Farm && (S->Middle() - H).Length() < Far) { Far = (S->Middle() - H).Length(); Found.bIs = true; Found.P = FVector(S->Middle().x, S->Middle().y, 0); } }
		else
		{
			TArray<FAtRide> Rides = AtRides(Now).FilterByPredicate([&](const FAtRide& R) { return V.What == R.Kind; });
			if (V.Pick == TEXT("empty")) Rides.StableSort([](const FAtRide& A, const FAtRide& B) { return A.Fill < B.Fill; });
			if (V.Pick == TEXT("full")) Rides.StableSort([](const FAtRide& A, const FAtRide& B) { return A.Fill > B.Fill; });
			const TArray<FAtStation> Places = AtStations(Now).FilterByPredicate([&](const FAtStation& S) { return V.What == S.Kind; });
			if (Rides.IsValidIndex(Nth)) { Found.bIs = true; Found.Id = Rides[Nth].Id; }
			else if (Places.IsValidIndex(Nth)) { Found.bIs = true; Found.P = Places[Nth].P; Found.Yaw = Places[Nth].Yaw; Found.Station = Places[Nth].Station; }
		}
		UE_LOG(LogTemp, Display, TEXT("Riverfold at: picture %d, %s%s%s: %s, vehicle %u, station %u"), Shot + 1, *V.What, V.Pick.IsEmpty() ? TEXT("") : TEXT("#"), *V.Pick, Found.bIs ? TEXT("found") : TEXT("NOT FOUND, so it is left out"), Found.Id, Found.Station);
		CloseUi(); bShowPanels = bWindow;
		if (bSits) { RideAlong(nullptr); bFollow = false; Chosen = 0; bSits = false; }
		if (Found.bIs && bWindow && Found.Station) ShowUi(rvui::Window::Station, Found.Station);
		if (Found.bIs && bWindow && Found.Id) ShowUi(rvui::Window::Vehicle, Found.Id, uint8(RvFleetOf(Found.Id) + 1));
	}
	bool bGone = !Found.bIs;
	if (Found.bWalks)
	{
		/* Nobody has a number, so the pieces nearest to where this one was are this one: the middle of them is the body. Z at 1e9: not chosen yet. */
		const bool bNew = Found.P.Z > 1e8;
		const FVector4* Near = nullptr;
		for (const FVector4& W : World->WalkersSeen) if (!Near || FVector2D::DistSquared(FVector2D(W), FVector2D(Found.P)) < FVector2D::DistSquared(FVector2D(*Near), FVector2D(Found.P))) Near = &W;
		if (Near && (bNew || FVector2D::Distance(FVector2D(*Near), FVector2D(Found.P)) < 1.5))
		{
			FVector Sum = FVector::ZeroVector; int32 Count = 0; double Low = 1e9;
			for (const FVector4& W : World->WalkersSeen) if (FVector2D::Distance(FVector2D(W), FVector2D(*Near)) < 0.6) { Sum += FVector(W); Count++; Low = FMath::Min(Low, W.Z); }
			Found.P = FVector(Sum.X / Count, Sum.Y / Count, Low);
			if (bNew) Found.Yaw = Near->W; // The side that is seen stays, also when the person turns.
		}
		else if (bNew) { if (TestWait > 6) bGone = true; else { TestWait += FMath::Max(Delta, 1e-4f); PlaceCamera(0); TakeEvening(); return; } } // They come after a moment.
	}
	if (Found.Id)
	{
		FVector F(1, 0, 0);
		/* Cars and carts of the town have numbers that TrainAt() takes for trains. */
		const FRvRoadView* Car = Now.Wheels.FindByPredicate([&](const FRvRoadView& R) { return R.Id == Found.Id && R.bCar; });
		const bool bThere = Car ? Car->Holds.Num() >= 2 : World->TrainAt(Found.Id, Found.P, F);
		if (Car && bThere) { Found.P = Car->Holds[0]; F = (Car->Holds[0] - Car->Holds.Last()).GetSafeNormal(); }
		if (bThere) Found.Yaw = FMath::RadiansToDegrees(FMath::Atan2(F.Y, F.X)); else bGone = TestWait < 1000;
	}
	if (Found.bIs && bSeat && Found.Id && !bGone)
	{
		/* As a player who follows it and sits down: Play() moves the eyes. The head turns once, by as much as a neck allows. */
		if (!bSits) { bSits = true; Chosen = Found.Id; bFollow = true; Yaw = WantedYaw = Found.Yaw; const rvui::Way Ride = rvui::Way::Ride; RideAlong(&Ride); WantedYaw += V.Yaw; WantedPitch += V.Pitch; }
		Play(Delta);
	}
	else if (Found.bIs)
	{
		Focus = WantedFocus = FVector(Found.P.X, Found.P.Y, 0); Distance = WantedDistance = V.Far; Yaw = WantedYaw = Found.Yaw + V.Yaw; Pitch = WantedPitch = V.Pitch;
		/* On a bridge or a deck the thing is above the ground: PlaceCamera() adds Aloft to the ground. */
		const double Ground = World->Surface(Found.P.X, Found.P.Y);
		Aloft = Found.Id || Found.Station || Found.bWalks ? FMath::Max(0.0, Found.P.Z - Ground) : 0;
		FocusHeight = Ground + Aloft;
		PlaceCamera(0);
		TakeEvening();
	}
	TestWait += FMath::Max(Delta, 1e-4f);
	Settled = World->IsComplete() ? Settled + 1 : 0;
	if (TestWait < 1000 && (bGone || (TestWait > V.Wait && (Settled > 30 || TestWait > V.Wait + 15))))
	{
		if (!bGone) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Shots") / FString::Printf(TEXT("%s%02d-%s%s.png"), *TestName, Shot + 1, *V.What.Replace(TEXT(","), TEXT("_")), V.Extra.IsEmpty() ? TEXT("") : *(TEXT("-") + V.Extra)), bWindow, false);
		TestWait = 1000;
	}
	if (TestWait > 1000.6)
	{
		TestWait = 0; Settled = 0;
		if (++Shot >= Views.Num()) { Shot = Views.Num() - 1; RvQuit(TEXT("the test is done")); }
	}
}

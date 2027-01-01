/* Choosing in the world with nothing in the hand: the outline of what lies under the mouse, a click, a double click, a click with Ctrl, and a box around vehicles.
 * What a thing is and which window it opens stands in Ui/src/select.cpp. Only where vehicles are on the screen is found here, because the picture runs a little behind the rules. See Docs/windows.md, "Choosing in the world". */
#include "RvPaper.h"
#include "RvWorld.h"
#include "Engine/Canvas.h"
#include "GameFramework/PlayerController.h"
#include "rv/planes.h"
#include "rv/ships.h"
#include "rvui/vehicles.h"

namespace {
	constexpr double SEEN = 6000;                ///< Metres: nobody points at a vehicle that is farther away.
	constexpr double SHORT_CLICK = 7;                  ///< Pixels that the mouse may move in a click.
	constexpr double TWICE = 0.4;                ///< Seconds between two clicks that belong together.

	/** Boxes around the parts of a vehicle: the two ends in metres, how wide and how high. */
	void PartsOf(const FRvMoment& Now, uint32 Id, TFunctionRef<void(const FVector& Front, const FVector& Back, double Half, double High)> Take)
	{
		switch (RvFleetOf(Id))
		{
			case 0:
				for (const FRvTrainView& T : Now.Fleet) if (T.Id == Id && T.State != rv::TrainState::InDepot) for (const FRvCarView& C : T.Cars) if (C.bShown)
				{
					const FVector More = (C.Front - C.Back) * 0.2; // The pivots stand some metres from the ends.
					Take(C.Front + More, C.Back - More, 1.6, 4);
				}
				return;
			case 1:
				for (const FRvRoadView& V : Now.Wheels) if (V.Id == Id && !V.bCar && V.Holds.Num()) Take(V.Holds[0], V.Holds.Last(), 1.4, 3.2);
				return;
			case 2:
				for (const FRvShipView& V : Now.Ships) if (V.Id == Id && V.Model < rv::ShipModels().size())
				{
					const double Half = rv::ShipModels()[V.Model].length / 20.0;
					Take(FVector(V.P + V.Dir * Half, V.Z), FVector(V.P - V.Dir * Half, V.Z), Half * 0.17, Half * 0.25);
				}
				return;
			default:
				for (const FRvPlaneView& V : Now.Planes) if (V.Id == Id && V.Model < rv::PlaneModels().size())
				{
					const rv::PlaneModel& M = rv::PlaneModels()[V.Model];
					Take(FVector(V.P + V.Dir * (M.length / 20.0), V.Z), FVector(V.P - V.Dir * (M.length / 20.0), V.Z), M.span / 20.0, M.height / 10.0);
				}
		}
	}

	/** The line around points on the screen. */
	TArray<FVector2D> HullOf(TArray<FVector2D> All)
	{
		TArray<FVector2D> Out;
		if (All.Num() < 3) return Out;
		All.Sort([](const FVector2D& A, const FVector2D& B) { return A.X < B.X || (A.X == B.X && A.Y < B.Y); });
		auto Walk = [&](const FVector2D& P, int32 Least) {
			while (Out.Num() >= Least + 2)
			{
				const FVector2D& A = Out[Out.Num() - 2];
				const FVector2D& B = Out.Last();
				if ((B.X - A.X) * (P.Y - B.Y) - (B.Y - A.Y) * (P.X - B.X) > 0) break;
				Out.Pop();
			}
			Out.Add(P);
		};
		for (int32 i = 0; i < All.Num(); i++) Walk(All[i], 0);
		const int32 Half = Out.Num() - 1;
		for (int32 i = All.Num() - 2; i >= 0; i--) Walk(All[i], Half);
		Out.Pop();
		return Out;
	}
	double FromPiece(const FVector2D& P, const FVector2D& A, const FVector2D& B)
	{
		const FVector2D On = B - A;
		const double Long = On.X * On.X + On.Y * On.Y, T = Long > 0 ? FMath::Clamp(((P.X - A.X) * On.X + (P.Y - A.Y) * On.Y) / Long, 0.0, 1.0) : 0;
		return FVector2D::Distance(P, A + On * T);
	}
}

/** The vehicle that is drawn under the mouse, also in the air or on a bridge. */
uint32 ARvPlayer::VehicleOnScreen(const FVector2D& At) const
{
	const auto* PC = Cast<APlayerController>(GetController());
	if (!PC || !World) return 0;
	const FRvMoment& Now = World->Now();
	const FVector Eye = World->ViewPoint;
	double Near = 14;
	uint32 Found = 0;
	auto Try = [&](uint32 Id, const FVector& Front, const FVector& Back, double High) {
		if (Id == Chosen && IsDriving()) return; // All around the driver.
		const FVector Up(0, 0, High / 2);
		FVector2D A, B, C;
		if (FVector::Dist(Eye, Front) > SEEN || !PC->ProjectWorldLocationToScreen((Front + Up) * 100, A) || !PC->ProjectWorldLocationToScreen((Back + Up) * 100, B)) return;
		/* From nearby it is large: its whole body counts. */
		double Body = 0;
		if (PC->ProjectWorldLocationToScreen(Front * 100, C)) Body = FVector2D::Distance(A, C);
		if (const double Far = FromPiece(At, A, B) - Body; Far < Near) { Near = Far; Found = Id; }
	};
	for (const FRvTrainView& T : Now.Fleet) if (T.State != rv::TrainState::InDepot) for (const FRvCarView& C : T.Cars) if (C.bShown) Try(T.Id, C.Front, C.Back, 4);
	for (const FRvRoadView& V : Now.Wheels) if (!V.bCar && V.Holds.Num()) Try(V.Id, V.Holds[0], V.Holds.Last(), 3);
	for (const FRvShipView& V : Now.Ships) if (V.Model < rv::ShipModels().size()) { const double Half = rv::ShipModels()[V.Model].length / 20.0; Try(V.Id, FVector(V.P + V.Dir * Half, V.Z), FVector(V.P - V.Dir * Half, V.Z), Half * 0.25); }
	for (const FRvPlaneView& V : Now.Planes) if (V.Model < rv::PlaneModels().size()) { const double Half = rv::PlaneModels()[V.Model].length / 20.0; Try(V.Id, FVector(V.P + V.Dir * Half, V.Z), FVector(V.P - V.Dir * Half, V.Z), rv::PlaneModels()[V.Model].height / 10.0); }
	return Found;
}

/** What a click here would open. The outline and the click ask the same, so they always agree. */
void ARvPlayer::FindPointed(const rv::World& W, const FVector2D& At, const FVector2D& On, FRvPointed& Out) const
{
	const rvui::Ask Me = Who();
	Out = FRvPointed();
	Out.Vehicle = VehicleOnScreen(On);
	if (!Out.Vehicle && bHasPoint)
	{
		Out.Thing = rvui::PointAt(W, Me, {At.X, At.Y}, Distance * 0.006);
		/* What is glass now cannot be meant. */
		if (Out.Thing.opens)
		{
			const rvui::Window Which = Out.Thing.opens->window;
			if ((Which == rvui::Window::Building && !CanSee(rvui::Thing::Houses, At)) || (Which == rvui::Window::Industry && !CanSee(rvui::Thing::Industries, At)) || (Which == rvui::Window::Station && !CanSee(rvui::Thing::Stations, At))) Out.Thing = rvui::Pointed();
		}
		if (!Out.Thing) Out.Vehicle = VehicleNear(At, 0); // From high up it is only a dot, and beside it is near enough.
	}
	if (Out.Vehicle) Out.Thing = rvui::PointAtVehicle(W, Me, rvui::Kind(1 + RvFleetOf(Out.Vehicle)), Out.Vehicle);
	if (!Out.Thing) Out.Vehicle = 0;
}

/** Ten times in a second, while nothing is in the hand. */
void ARvPlayer::SeePointed(float Delta, bool bMouse)
{
	PointWait += Delta;
	if (!GRvTaste.outline || Tool != RvLook || HasHand() || bUiAsked || bOverBar || !bMouse || bMenu || bBoxing || !World->Now().Map || Dragging() || bDragging) { Pointing = FRvPointed(); PointWait = 1; PointRest = 0; return; }
	/* The words come only when the mouse rests. */
	if (FVector2D::Distance(Mouse, PointWas) > 3) { PointWas = Mouse; PointRest = 0; } else PointRest += Delta;
	if (PointWait < 0.1) return;
	const FVector2D At(Point.X, Point.Y);
	if (World->Glance([&](const rv::World& W) {
		FindPointed(W, At, Mouse, Pointing);
		PointWords = rvui::Words(Pointing.Thing, Who(), W);
	}, PointWait > 0.4)) PointWait = 0;
}

/** The left button with nothing in the hand: a click when it comes up again near where it went down, and a box when it was pulled. */
void ARvPlayer::UsePointer(bool bPressed, bool bDown, bool bAdds, const FVector2D& At)
{
	if (bPressed && !bOverBar) { bPointerDown = true; bBoxing = false; BoxFrom = Mouse; BoxAt = At; bBoxLand = bHasPoint; }
	if (!bPointerDown) return;
	if (bDown)
	{
		if (FVector2D::Distance(Mouse, BoxFrom) <= SHORT_CLICK * 2) return;
		if (IsDriving()) bPointerDown = false; else bBoxing = true; // In a cab it turns the head: see HoldMouse.
		return;
	}
	bPointerDown = false;
	if (bBoxing) { bBoxing = false; TakeBox(bAdds); return; }
	if (bBoxLand || VehicleOnScreen(BoxFrom)) SelectAt(BoxAt, BoxFrom, bAdds);
}

bool ARvPlayer::OnlyPrice(const rvui::Preview& What)
{
	if (!Held(rvui::Deed::Price)) return false;
	Tell(RvOwn(UTF8_TO_TCHAR(rvui::PriceWords(What).c_str())), false);
	return true;
}

/** The window with the list of vehicles, with these chosen. */
void ARvPlayer::OpenChosen(const std::vector<uint64_t>& Keys, bool bAdds)
{
	const int32 Index = Panes.IndexOfByPredicate([](const FPane& P) { return !P.bTool && !P.bBar && P.Ask.window == rvui::Window::Fleet; });
	const rvui::Ask* Open = bAdds && Index >= 0 ? &Panes[Index].Ask : nullptr;
	const rvui::Ask List = rvui::ListOf(Who(), Keys, Open, bAdds && Keys.size() == 1);
	if (Index < 0) { OpenUi(List, -2); return; }
	Panes[Index].Ask = List;
	SendUi(FrontPane(Index));
}

void ARvPlayer::TakeBox(bool bAdds)
{
	const auto* PC = Cast<APlayerController>(GetController());
	if (!PC) return;
	const FVector2D Low(FMath::Min(BoxFrom.X, Mouse.X), FMath::Min(BoxFrom.Y, Mouse.Y)), High(FMath::Max(BoxFrom.X, Mouse.X), FMath::Max(BoxFrom.Y, Mouse.Y));
	std::vector<uint64_t> Keys;
	World->WithWorld([&](const rv::World& W) {
		Keys = rvui::InBox(W, Who(), [&](rv::Vec3 P) {
			FVector2D On;
			return PC->ProjectWorldLocationToScreen(FVector(P.x, P.y, P.z) * 100, On) && On.X >= Low.X && On.X <= High.X && On.Y >= Low.Y && On.Y <= High.Y;
		});
	});
	if (Keys.empty()) { Tell(TEXT("None of your vehicles is in the box"), false); return; }
	if (Keys.size() == 1 && !bAdds) { const uint32 Id = rvui::IdOf(Keys[0]); Chosen = Id; ShowUi(rvui::Window::Vehicle, Id, uint8(rvui::Kind(1 + RvFleetOf(Id)))); return; }
	OpenChosen(Keys, bAdds);
}

void ARvPlayer::SelectAt(const FVector2D& At, const FVector2D& On, bool bAdds)
{
	FRvPointed Is;
	World->WithWorld([&](const rv::World& W) { FindPointed(W, At, On, Is); });
	if (bAdds)
	{
		if (Is.Vehicle && !Is.Thing.company) OpenChosen({rvui::KeyOf(rvui::Kind(1 + RvFleetOf(Is.Vehicle)), Is.Vehicle)}, true);
		return;
	}
	const double Clock = FPlatformTime::Seconds();
	const bool bTwice = Clock - LastClick < TWICE && Is.Vehicle == LastVehicle && Is.Thing && (Is.Vehicle || Is.Thing.name == LastName);
	LastClick = Clock; LastVehicle = Is.Vehicle; LastName = Is.Thing.name;
	if (bTwice)
	{
		if (Is.Vehicle) { if (IsDriving()) RideAlong(nullptr); Chosen = Is.Vehicle; bFollow = true; WantedDistance = FMath::Min(WantedDistance, 260.0); }
		else GoTo(FVector2D(Is.Thing.p.x, Is.Thing.p.y), 420);
		return;
	}
	if (Is.Vehicle) { Greet(Is.Vehicle); if (!IsDriving()) Chosen = Is.Vehicle; ShowUi(rvui::Window::Vehicle, Is.Vehicle, uint8(rvui::Kind(1 + RvFleetOf(Is.Vehicle)))); return; }
	if (Is.Thing.opens) OpenUi(*Is.Thing.opens);
	else if (!Is.Thing.more.empty() || Is.Thing.company) World->WithWorld([&](const rv::World& W) {
		const auto C = W.Money()->companies.find(Is.Thing.company);
		if (C != W.Money()->companies.end()) Tell(RvOwn(UTF8_TO_TCHAR((Is.Thing.name + ". It belongs to " + C->second.name).c_str())), false);
	});
}

/** The outline, softly, and the box that is being pulled. */
void ARvHud::DrawPointed(const ARvPlayer& P, float S)
{
	auto Around = [&](const TArray<FVector2D>& Line, const FLinearColor& Colour) {
		for (int32 i = 0; i < Line.Num(); i++)
		{
			const FVector2D& A = Line[i];
			const FVector2D& B = Line[(i + 1) % Line.Num()];
			AHUD::DrawLine(A.X, A.Y, B.X, B.Y, Colour.CopyWithNewOpacity(0.22f), 6 * S);
			AHUD::DrawLine(A.X, A.Y, B.X, B.Y, Colour.CopyWithNewOpacity(0.85f), 1.6f * S);
		}
	};
	const FLinearColor Mine(1.f, 0.93f, 0.72f), Others(0.8f, 0.82f, 0.9f);
	if (P.bBoxing)
	{
		const float X = FMath::Min(P.BoxFrom.X, P.Mouse.X), Y = FMath::Min(P.BoxFrom.Y, P.Mouse.Y), W = FMath::Abs(P.BoxFrom.X - P.Mouse.X), H = FMath::Abs(P.BoxFrom.Y - P.Mouse.Y);
		DrawRect(Mine.CopyWithNewOpacity(0.12f), X, Y, W, H);
		TArray<FVector2D> Line;
		Line.Add(FVector2D(X, Y)); Line.Add(FVector2D(X + W, Y)); Line.Add(FVector2D(X + W, Y + H)); Line.Add(FVector2D(X, Y + H));
		Around(Line, Mine);
		return;
	}
	const auto& Is = P.Pointing;
	if (!Is.Thing) return;
	const FLinearColor Colour = Is.Thing.company ? Others : Mine;
	if (Is.Vehicle) PartsOf(P.World->Now(), Is.Vehicle, [&](const FVector& Front, const FVector& Back, double Half, double High) {
		const FVector2D On = FVector2D(Front - Back).GetSafeNormal();
		const FVector Side(-On.Y * Half, On.X * Half, 0), Up(0, 0, High);
		TArray<FVector2D> Corners;
		const FVector All[] = {Front + Side, Front - Side, Back + Side, Back - Side, Front + Side + Up, Front - Side + Up, Back + Side + Up, Back - Side + Up};
		for (const FVector& Each : All)
		{
			const FVector Q = Project(Each * 100);
			if (Q.Z <= 0) return;
			Corners.Add(FVector2D(Q.X, Q.Y));
		}
		Around(HullOf(Corners), Colour);
	});
	else for (const rvui::Mark& M : Is.Thing.marks)
	{
		TArray<FVector2D> Line;
		const bool bRound = M.shape == rvui::Mark::Shape::Circle;
		const int32 N = bRound ? 40 : int32(M.points.size());
		for (int32 i = 0; i < N; i++)
		{
			const double A = i * UE_TWO_PI / 40;
			const rv::Vec3 At = bRound ? rv::Vec3{M.points[0].x + FMath::Cos(A) * M.wide, M.points[0].y + FMath::Sin(A) * M.wide, 0} : M.points[i];
			const FVector Q = Project(FVector(At.x, At.y, (M.hangs ? At.z : P.World->Surface(At.x, At.y)) + 0.4) * 100);
			if (Q.Z > 0) Line.Add(FVector2D(Q.X, Q.Y));
			else { Line.Reset(); break; } // Partly behind the camera: then nobody sees its outline anyway.
		}
		if (M.shape == rvui::Mark::Shape::Line)
		{
			/* A stop on a road has no area: only the line itself. */
			for (int32 i = 0; i + 1 < Line.Num(); i++) AHUD::DrawLine(Line[i].X, Line[i].Y, Line[i + 1].X, Line[i + 1].Y, Colour.CopyWithNewOpacity(0.5f), 5 * S);
			continue;
		}
		Around(Line, Colour);
	}
	if (P.PointRest * 1000 >= FMath::Max(150, GRvTaste.tip_wait)) DrawTip(P, P.PointWords, S);
}

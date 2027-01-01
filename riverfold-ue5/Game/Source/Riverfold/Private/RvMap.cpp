/* The map window: the pictures, the marks and the names of rvui::MapWindow, with the buttons and the legend of Window::Map beside them. See Docs/map-window.md.
   MapWindow looks at the world itself, so ARvWorld calls MapStill() at a moment when the rules stand still. All that is seen each frame, and all that the
   mouse does, needs only where the map is: so drawing, pulling and zooming never wait for the rules. */
#include "RvPaper.h"
#include "RvWorld.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerController.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#include "rvart/icon.h"
#include "rvart/panel.h"
#include "rvui/map.h"
#include "rvui/wash.h"

namespace
{
	const FLinearColor &MapInk = GRvInks.Ink, &MapDim = GRvInks.Soft, &MapGold = GRvInks.Gold; // On paper: see RvPaper.h.
	const FLinearColor MapPale(0.93f, 0.9f, 0.82f), MapWarm(1, 0.68f, 0.25f), MapBad(1, 0.2f, 0.12f), MapSea(0.05f, 0.07f, 0.08f); // On the map itself.
	FString Words(const std::string& Text) { return FString(UTF8_TO_TCHAR(Text.c_str())); }
	FString Said(const std::string& Text) { return RvSay(Words(Text)); } // Before it is cut or put together.
	/** The colours of the canvas are those of the screen, as in RvPaintColour. */
	FLinearColor Shade(uint32 Rgb) { return FLinearColor((Rgb >> 16 & 255) / 255.f, (Rgb >> 8 & 255) / 255.f, (Rgb & 255) / 255.f); }
	FLinearColor Chosen(int32 Colour) { const rv::art::V3 P = rv::art::PaintOf(Colour); return FLinearColor(FMath::Pow(P.x, 1 / 2.2), FMath::Pow(P.y, 1 / 2.2), FMath::Pow(P.z, 1 / 2.2)); }
	uint32 PaintOnMap(const rv::Company& C)
	{
		const FLinearColor P = RvPaintColour(C.id); // As on its vehicles.
		auto Part = [](float V) { return uint32(FMath::Clamp(FMath::RoundToInt(V * 255), 0, 255)); };
		return Part(P.R) << 16 | Part(P.G) << 8 | Part(P.B);
	}
	int32 IconNumber(const char* Name)
	{
		if (Name && *Name) for (int32 i = 0; i < rv::art::ICONS; i++) if (!FCStringAnsi::Strcmp(rv::art::NameOf(rv::art::Icon(i)), Name)) return i;
		return -1;
	}
	/** Larger pictures are made with fewer points and drawn larger, so that they are ready as soon. */
	constexpr double MOST_POINTS = 600000;
}

struct FRvMap
{
	enum class EHold : uint8 { Nothing, Land, Window };
	enum class EOwn : uint8 { Act, Close, Large, Whole, Here };
	struct FSpot { FBox2D Box; EOwn Own; rvui::Act Act; };
	struct FMark { rv::Vec2 Place; uint32 Colour; rv::Dot::Mood Mood; };
	struct FName { rv::Vec2 Place; FString Text; rvui::MapName::Kind Kind; };

	rvui::MapWindow Map{PaintOnMap};
	rvui::Ask Ask;
	rvui::Sheet Sheet;                       ///< The buttons and the legend.
	bool bNewSheet = true, bWhole = false;
	double SheetAge = 0, NamesAge = 0, NamesMetres = 0;
	TArray<FMark> Marks;
	TArray<FName> Names;
	rvui::MapHit Hover;                      ///< Below the mouse.
	TOptional<FVector2D> Click;              ///< Points of the map: waits for a moment when the world can be asked.
	TOptional<rvui::MapHit> Clicked;

	/* Where it is on the screen, from the last time that it was drawn. */
	FBox2D Frame = FBox2D(ForceInit), Picture = FBox2D(ForceInit), List = FBox2D(ForceInit);
	TArray<FSpot> Spots;
	FVector2D Shift = FVector2D::ZeroVector; ///< How far the player has pulled the window away from its corner, for a screen of 1080 points high.
	bool bLarge = false;
	int32 Scroll = 0, MostScroll = 0;
	double Unit = 1, Grain = 1, Letter = 7;  ///< Grain: points of the screen for one point of the pictures.
	int32 Wide = 0, High = 0;                ///< Of the pictures.

	EHold Hold = EHold::Nothing;
	FVector2D Begin = FVector2D::ZeroVector, Last = FVector2D::ZeroVector, Mouse = FVector2D::ZeroVector;
	rvui::MapHit Went;                       ///< What was clicked last, for the tests.
	bool bPulls = false, bOver = false;
	double Longest = 0;                      ///< Seconds, for the tests: the longest that a frame has waited for the map.

	/* In the world of Unreal, who looks along +y has +x at the left. The library Ui draws +x at the right. So the picture is turned over here, and
	 * north stays at the top: then a bend to the left on the map is one to the left on the land. */
	int32 Across = 0;                        ///< The width that the library has now, in its points.
	FVector2D OnScreen(double X, double Y) const { return Picture.Min + FVector2D(Across - X, Y) * Grain; }
	FVector2D OnMap(const FVector2D& At) const { const FVector2D P = (At - Picture.Min) / Grain; return FVector2D(Across - P.X, P.Y); }
	FVector2D Screen(const rv::Vec2& Place) const { double X = 0, Y = 0; Map.PixelOf(Place, X, Y); return OnScreen(X, Y); }
};

/** Something for ships is in the hand: then the map shows where they can go, in the place of the view. */
static bool ForShips(const ARvPlayer& P)
{
	return (P.Tool == RvDrawRoad && P.bCanal) || (P.Tool == RvStation && P.StopSort >= 5 && P.StopSort < 8) || (P.Tool == RvDepot && P.DepotKind >= 3) || P.Panes.ContainsByPredicate([](const ARvPlayer::FPane& Pane) { return (Pane.Ask.window == rvui::Window::Shed || Pane.Ask.window == rvui::Window::Shop) && Pane.Ask.kind == uint8(rvui::Kind::Ship) && Pane.Ask.about; });
}

/** The map window, made when it is first needed. */
FRvMap& ARvPlayer::MapOf()
{
	if (Chart) return *Chart;
	Chart = MakeShared<FRvMap>();
	Chart->Ask.window = rvui::Window::Map;
	Chart->Ask.company = RvMe(); Chart->Ask.player = RvSeat();
	World->WhenStill = [Weak = TWeakObjectPtr<ARvPlayer>(this)](const rv::World& W, double Seconds, const rv::Parallel& Threads) { if (ARvPlayer* P = Weak.Get(); P && P->bChart) P->MapStill(W, Seconds, Threads); };
	return *Chart;
}

/** @param As What it must show, such as the area of a council. Null: as it was. */
void ARvPlayer::ShowMap(bool bOn, const rvui::Ask* As)
{
	bChart = bOn && World->Now().Map;
	World->WantChart(bChart);
	if (!bChart || !As) return;
	FRvMap& M = MapOf();
	/* It goes to a town once. So forget the town first: the player can ask for the same one again. */
	M.Ask = *As;
	M.Ask.about = 0;
	M.Map.Take(M.Ask);
	M.Ask.about = As->about;
	M.Ask.company = RvMe(); M.Ask.player = RvSeat();
	M.bNewSheet = true;
}

/** Everything that needs the world. The rules stand still now, and wait until this is ready: at most a few milliseconds. */
void ARvPlayer::MapStill(const rv::World& W, double Seconds, const rv::Parallel& Threads)
{
	FRvMap& M = MapOf();
	if (M.Wide <= 0 || !W.Money() || !W.Cities() || !W.Stops()) return;
	const double Start = FPlatformTime::Seconds();
	if (M.bWhole) { M.Map.Whole(W); M.bWhole = false; }
	M.Map.Take(M.Ask);
	if (ForShips(*this))
	{
		rv::ShipSize Size;
		if (Tool == RvStation) Size.draught = FMath::Max(Size.draught, rv::DockOf(StopSort - 4).depth);
		M.Map.ShowWater(&Size);
	}
	else M.Map.ShowWater(nullptr);
	M.Map.Resize(M.Wide, M.High);
	M.Across = M.Wide;
	M.Map.Update(W, Seconds, Threads);

	M.Marks.Reset();
	for (const rvui::MapMark& D : M.Map.Marks(W)) M.Marks.Add({M.Map.PlaceOf(D.x, D.y), D.colour, D.mood});
	/* Names are chosen for one scale: at once after zooming, otherwise some times in a second. */
	M.NamesAge += Seconds;
	if (M.NamesAge > 0.25 || M.NamesMetres != M.Map.Metres())
	{
		M.NamesAge = 0; M.NamesMetres = M.Map.Metres();
		M.Names.Reset();
		for (const rvui::MapName& N : M.Map.Names(W, M.Letter)) M.Names.Add({M.Map.PlaceOf(N.x, N.y), N.kind == rvui::MapName::Kind::Station ? Words(N.text) : RvAsIs(Words(N.text)), N.kind});
	}
	auto At = [&](const FVector2D& P) { return M.Map.At(W, P.X, P.Y); };
	if (M.Click) { M.Clicked = At(*M.Click); M.Click.Reset(); }
	M.Hover = M.bOver && M.Hold == FRvMap::EHold::Nothing ? At(M.OnMap(M.Mouse)) : rvui::MapHit();
	M.SheetAge += Seconds;
	if (M.bNewSheet || M.SheetAge > 0.5)
	{
		M.bNewSheet = false; M.SheetAge = 0;
		M.Ask.taste = std::make_shared<const rvui::Taste>(GRvTaste);
		M.Sheet = rvui::Make(W, M.Ask);
	}
	M.Longest = FMath::Max(M.Longest, FPlatformTime::Seconds() - Start);
}

/** Call in each frame. True: the mouse belongs to the map now, and nothing below it may listen. */
bool ARvPlayer::MapMouse(bool bMouse, const FVector2D& At, bool bPressed, bool bDown, int32 Wheel)
{
	if (!Chart) return false;
	FRvMap& M = *Chart;
	M.bOver = false;
	if (!bChart || bMenu || bHidden || !bMouse || !M.Frame.bIsValid) { M.Hold = FRvMap::EHold::Nothing; M.Click.Reset(); M.Clicked.Reset(); return false; }
	if (M.Clicked)
	{
		/* What was clicked is known now: the camera goes there, and its window opens unless a tool is in the hand. */
		const rvui::MapHit Hit = *M.Clicked;
		M.Clicked.Reset();
		M.Went = Hit;
		const bool bThing = Hit.what > rvui::MapHit::What::Land;
		if (Hit.what != rvui::MapHit::What::Nothing) GoTo(FVector2D(Hit.place.x, Hit.place.y), bThing ? 700.0 : FMath::Max(300.0, WantedDistance));
		if (const rvui::Ask Next = rvui::AboutHit(M.Ask, Hit); bThing && Next.window != rvui::Window::None && !HasHand() && (Tool == RvLook || Tool == RvTrain))
			OpenUi(Next, -2); // -2: from a window that is not one of the panes, so the map stays open beside it.
	}
	if (M.Hold != FRvMap::EHold::Nothing)
	{
		const bool bLand = M.Hold == FRvMap::EHold::Land;
		if (!M.bPulls && FVector2D::Distance(At, M.Begin) > 4 * M.Unit) M.bPulls = true;
		if (M.bPulls)
		{
			const FVector2D Step = At - M.Last;
			M.Last = At;
			if (bLand) M.Map.Drag(-Step.X / M.Grain, Step.Y / M.Grain); else M.Shift += Step / M.Unit;
		}
		if (bDown) return true;
		if (bLand && !M.bPulls) M.Click = M.OnMap(At);
		M.Hold = FRvMap::EHold::Nothing;
		return true;
	}
	if (!M.Frame.IsInside(At)) return false;
	/* The newspaper lies on top of the map. */
	if (Paper) for (const FRvButton& B : Buttons) if ((B.Act == ERvAct::ClosePage || B.Act == ERvAct::PagePlace) && B.Box.IsInside(At)) return false;
	M.Mouse = At;
	M.bOver = M.Picture.IsInside(At);
	if (Wheel && M.bOver) { const FVector2D P = M.OnMap(At); M.Map.Zoom(Wheel, P.X, P.Y); }
	else if (Wheel && M.List.bIsValid && M.List.IsInside(At)) M.Scroll = FMath::Clamp(M.Scroll - Wheel * 3, 0, M.MostScroll);
	if (!bPressed) return true;
	for (int32 i = M.Spots.Num() - 1; i >= 0; i--)
	{
		if (!M.Spots[i].Box.IsInside(At)) continue;
		const FRvMap::FSpot Spot = M.Spots[i];
		switch (Spot.Own)
		{
			case FRvMap::EOwn::Close: ShowMap(false); break;
			case FRvMap::EOwn::Large: M.bLarge = !M.bLarge; break;
			case FRvMap::EOwn::Whole: M.bWhole = true; break;
			case FRvMap::EOwn::Here: M.Map.GoTo({WantedFocus.X, WantedFocus.Y}); break;
			case FRvMap::EOwn::Act:
				if (Spot.Act.go && Spot.Act.go->window == rvui::Window::Map) { if (Spot.Act.go->tab != M.Ask.tab) M.Scroll = 0; M.Ask = *Spot.Act.go; M.bNewSheet = true; }
				else DoUi(Spot.Act);
				break;
		}
		return true;
	}
	M.Begin = M.Last = At;
	M.bPulls = false;
	if (M.bOver) M.Hold = FRvMap::EHold::Land;
	else if (At.Y < M.Picture.Min.Y && !M.bLarge) M.Hold = FRvMap::EHold::Window;
	return true;
}

/** Where the four corners of the picture meet the land, for the frame on the map. Above the horizon: far away. */
static bool SeenFrom(APlayerController* PC, const ARvWorld& World, const FVector2D& Size, rv::Vec2 (&Out)[4])
{
	const FVector2D Corners[4] = {{0, 0}, {Size.X, 0}, {Size.X, Size.Y}, {0, Size.Y}};
	const double Level = World.Surface(World.ViewPoint.X, World.ViewPoint.Y);
	for (int32 i = 0; i < 4; i++)
	{
		FVector From, Way;
		if (!PC->DeprojectScreenPositionToWorld(Corners[i].X, Corners[i].Y, From, Way)) return false;
		From /= 100;
		const double Flat = FMath::Max(Way.Size2D(), 1e-6), Most = 60000 / Flat;
		const double Far = Way.Z < -1e-4 ? FMath::Clamp((From.Z - Level) / -Way.Z, 0.0, Most) : Most;
		Out[i] = {From.X + Way.X * Far, From.Y + Way.Y * Far};
	}
	return true;
}

/** Puts a new picture into its texture. */
static void Upload(TObjectPtr<UTexture2D>& Texture, uint32& Shown, const rvui::MapPicture& Picture)
{
	if (Shown == Picture.number || Picture.width <= 0 || Picture.pixels.size() != size_t(Picture.width) * size_t(Picture.height)) return;
	if (!Texture || Texture->GetSizeX() != Picture.width || Texture->GetSizeY() != Picture.height)
	{
		Texture = UTexture2D::CreateTransient(Picture.width, Picture.height, PF_B8G8R8A8);
		if (!Texture) return;
		Texture->SRGB = true;
		Texture->Filter = TF_Bilinear;
		Texture->AddressX = Texture->AddressY = TA_Clamp;
	}
	if (!Texture->GetPlatformData()) return;
	/* 0xAARRGGBB lies in memory as blue, green, red, alpha: the same as the texture. */
	FTexture2DMipMap& Mip = Texture->GetPlatformData()->Mips[0];
	if (void* Data = Mip.BulkData.Lock(LOCK_READ_WRITE)) FMemory::Memcpy(Data, Picture.pixels.data(), Picture.pixels.size() * sizeof(uint32));
	Mip.BulkData.Unlock();
	Texture->UpdateResource();
	Shown = Picture.number;
}

void ARvHud::DrawChart(ARvPlayer& P, float S)
{
	if (!P.bChart || P.bMenu || !P.World->Now().Map) { if (P.Chart) P.Chart->Frame = FBox2D(ForceInit); return; }
	FRvMap& M = P.MapOf();
	APlayerController* PC = GetOwningPlayerController();
	UFont* Font = GEngine->GetMediumFont();
	auto Width = [&](const FString& Text, float Size) { float W = 0, H = 0; GetTextSize(Text, W, H, Font, Size * S); return W; };
	auto Short = [&](FString Text, float Room, float Size) { while (Text.Len() > 4 && Width(Text, Size) > Room) Text = Text.LeftChop(4) + TEXT("..."); return Text; };

	/* The place: at the right side below the bar, where the player pulled it, or over most of the screen. */
	const float Pad = 8 * S, Head = 36 * S, Side = 256 * S, Top = 62 * S, Bottom = (P.bMusic ? 276 : 122) * S;
	const float PicW = FMath::FloorToFloat(M.bLarge ? Canvas->ClipX - 28 * S - Side - 3 * Pad : 480 * S);
	const float PicH = FMath::FloorToFloat(FMath::Min(M.bLarge ? 1e6f : 470 * S, Canvas->ClipY - Top - Bottom - Head - Pad));
	if (PicW < 64 || PicH < 64) { M.Frame = FBox2D(ForceInit); return; }
	const float W = PicW + Side + 3 * Pad, H = PicH + Head + Pad;
	/* A tool of the windows has its options at the right side: then the map stands beside them. */
	const float Wanted = ((P.HasHand() ? 568 : 0) + (P.Bench.bar.window != rvui::Window::None ? 634 : 0)) * S, Taken = Canvas->ClipX - 14 * S - Wanted > W ? Wanted : 0;
	const FVector2D Usual(Canvas->ClipX - W - 14 * S - Taken, Top), Most(FMath::Max(0.f, Canvas->ClipX - W), FMath::Max(Top, Canvas->ClipY - H));
	FVector2D Corner = Usual;
	if (!M.bLarge)
	{
		Corner = FVector2D(FMath::Clamp(Usual.X + M.Shift.X * S, 0.0, Most.X), FMath::Clamp(Usual.Y + M.Shift.Y * S, double(Top), Most.Y));
		if (M.Hold != FRvMap::EHold::Window) M.Shift = (Corner - Usual) / S; // Not further away than can be seen.
	}
	Corner = FVector2D(FMath::RoundToDouble(Corner.X), FMath::RoundToDouble(Corner.Y));
	M.Unit = S;
	M.Frame = FBox2D(Corner, Corner + FVector2D(W, H));
	M.Picture = FBox2D(Corner + FVector2D(Pad, Head), Corner + FVector2D(Pad + PicW, Head + PicH));
	M.Grain = FMath::Max(1.0, FMath::Sqrt(double(PicW) * PicH / MOST_POINTS));
	M.Wide = FMath::Max(16, int32(FMath::RoundToInt(PicW / M.Grain)));
	M.High = FMath::Max(16, int32(FMath::RoundToInt(PicH / M.Grain)));
	M.Letter = Width(TEXT("Names of towns and stations"), 0.9f) / 27 / M.Grain;
	M.Spots.Reset();

	float Mx = -1, My = -1;
	PC->GetMousePosition(Mx, My);
	const FVector2D Mouse(Mx, My);
	if (M.Frame.IsInside(Mouse)) TipNow.Reset(); // What lies below the map says nothing.
	PaperBox(Corner.X, Corner.Y, W, H);
	DrawRect(MapSea, M.Picture.Min.X, M.Picture.Min.Y, PicW, PicH);

	/* The pictures lie where their corners are now, so an old one moves along until the new one is ready. Only the part inside the window. */
	const rvui::MapPicture* Pictures[2] = {&M.Map.Land(), &M.Map.Over()};
	for (int32 k = 0; k < 2; k++)
	{
		const rvui::MapPicture& Pic = *Pictures[k];
		Upload(MapTexture[k], MapShown[k], Pic);
		if (!MapTexture[k] || Pic.pixels.empty()) continue;
		const FVector2D A = M.Screen({Pic.high.x, Pic.high.y}), B = M.Screen({Pic.low.x, Pic.low.y}), Size = B - A;
		if (Size.X < 1 || Size.Y < 1) continue;
		const FVector2D From(FMath::Max(A.X, M.Picture.Min.X), FMath::Max(A.Y, M.Picture.Min.Y)), To(FMath::Min(B.X, M.Picture.Max.X), FMath::Min(B.Y, M.Picture.Max.Y));
		if (To.X <= From.X || To.Y <= From.Y) continue;
		DrawTexture(MapTexture[k], From.X, From.Y, To.X - From.X, To.Y - From.Y, 1 - (From.X - A.X) / Size.X, (From.Y - A.Y) / Size.Y, -(To.X - From.X) / Size.X, (To.Y - From.Y) / Size.Y, FLinearColor::White, BLEND_Translucent);
	}
	/* Vehicles in the colour of their company. Trouble has a red ring. */
	auto Spot = [&](const FVector2D& Q, float Size, const FLinearColor& Colour) { DrawRect(Colour, Q.X - Size / 2, Q.Y - Size / 2, Size, Size); };
	const FBox2D Inner = M.Picture.ExpandBy(-5 * S);
	for (const FRvMap::FMark& D : M.Marks)
	{
		const FVector2D Q = M.Screen(D.Place);
		if (!Inner.IsInside(Q)) continue;
		if (D.Mood == rv::Dot::Mood::Trouble) Spot(Q, 11 * S, MapBad);
		Spot(Q, 7 * S, FLinearColor(0.02f, 0.02f, 0.02f));
		const FLinearColor C = Shade(D.Colour);
		Spot(Q, 5 * S, D.Mood == rv::Dot::Mood::Stands ? FMath::Lerp(C, FLinearColor(0.75f, 0.75f, 0.75f), 0.45f) : C);
	}
	/* What the camera sees. */
	rv::Vec2 Corners[4];
	if (SeenFrom(PC, *P.World, FVector2D(Canvas->ClipX, Canvas->ClipY), Corners)) for (const rvui::MapLine& L : M.Map.View(Corners))
	{
		const FVector2D A = M.OnScreen(L.ax, L.ay), B = M.OnScreen(L.bx, L.by);
		Canvas->K2_DrawLine(A, B, 4 * S, FLinearColor(0, 0, 0, 0.5f));
		Canvas->K2_DrawLine(A, B, 2 * S, FLinearColor::White);
	}
	for (const FRvMap::FName& N : M.Names)
	{
		const bool bCity = N.Kind == rvui::MapName::Kind::City;
		const float Size = bCity ? 1.12f : 0.9f;
		float Tw = 0, Th = 0;
		GetTextSize(N.Text, Tw, Th, Font, Size * S);
		const FVector2D Q = M.Screen(N.Place) - FVector2D(Tw, Th) / 2;
		if (Q.X < M.Picture.Min.X || Q.Y < M.Picture.Min.Y || Q.X + Tw > M.Picture.Max.X || Q.Y + Th > M.Picture.Max.Y) continue;
		WriteText(N.Text, FLinearColor(0, 0, 0, 0.85f), Q.X + 1 * S, Q.Y + 1 * S, Font, Size * S);
		if (bCity) WriteText(N.Text, MapPale, Q.X + 0.6f * S, Q.Y, Font, Size * S); // Bold: twice, beside each other.
		WriteText(N.Text, N.Kind == rvui::MapName::Kind::Station ? MapWarm : MapPale, Q.X, Q.Y, Font, Size * S);
	}
	/* The scale. */
	{
		double Points = 0;
		const FString Long = Words(M.Map.Ruler(130 * S / M.Grain, Points, &GRvTaste));
		const float Rw = Points * M.Grain, Rx = M.Picture.Min.X + 10 * S, Ry = M.Picture.Max.Y - 12 * S;
		DrawRect(FLinearColor(0, 0, 0, 0.45f), Rx - 5 * S, Ry - 22 * S, FMath::Max(Rw, Width(Long, 0.85f)) + 10 * S, 29 * S);
		DrawRect(MapPale, Rx, Ry, Rw, 2 * S);
		DrawRect(MapPale, Rx, Ry - 5 * S, 2 * S, 7 * S);
		DrawRect(MapPale, Rx + Rw - 2 * S, Ry - 5 * S, 2 * S, 7 * S);
		WriteText(Long, MapPale, Rx + 5 * S, Ry - 20 * S, Font, 0.85f * S);
	}
	if (M.bOver && M.Hold == FRvMap::EHold::Nothing)
	{
		FString Tip = RvSay(RvStyled(Words(M.Hover.name)));
		for (const std::string& More : {M.Hover.more, M.Hover.means}) if (!More.empty()) Tip += (Tip.IsEmpty() ? TEXT("") : TEXT("   ")) + RvOwn(Words(More));
		if (!Tip.IsEmpty()) TipFor(Tip);
	}

	/* A button of this window: its click goes to MapMouse, not to the buttons of the game. */
	auto Press = [&](int32 Picture, const FString& Tip, float& X, float Y, bool bOn, bool bCan, FRvMap::EOwn Own, const rvui::Act* Act = nullptr) {
		const int32 Before = P.Buttons.Num();
		IconButton(P, Picture, Tip, X, Y, S, ERvAct::Close, 0, bOn, bCan, 27);
		if (P.Buttons.Num() > Before) M.Spots.Add({P.Buttons.Last().Box, Own, Act ? *Act : rvui::Act()});
		P.Buttons.SetNum(Before);
	};
	/* The head: pull it to move the window. */
	Icon(int32(rv::art::Icon::Map), Corner.X + Pad, Corner.Y + 6 * S, 24 * S);
	WriteText(TEXT("Map"), MapGold, Corner.X + Pad + 30 * S, Corner.Y + 7 * S, Font, 1.2f * S);
	{
		float X = Corner.X + W - Pad - 4 * 31 * S + 4 * S;
		const float Y = Corner.Y + 5 * S;
		Press(int32(rv::art::Icon::Home), TEXT("Show the whole region"), X, Y, false, true, FRvMap::EOwn::Whole);
		Press(int32(rv::art::Icon::Camera), TEXT("Show where the camera is"), X, Y, false, true, FRvMap::EOwn::Here);
		Press(int32(rv::art::Icon::FullScreen), M.bLarge ? TEXT("A small map") : TEXT("A large map"), X, Y, M.bLarge, true, FRvMap::EOwn::Large);
		Press(int32(rv::art::Icon::Close), TEXT("Close the map (M)"), X, Y, false, true, FRvMap::EOwn::Close);
	}

	/* Beside the map: the views, what the colours mean, and what is shown. */
	const float Left = M.Picture.Max.X + Pad, Right = Corner.X + W - Pad;
	float Y = M.Picture.Min.Y;
	auto Row = [&](const std::vector<rvui::Button>& All, float& X, float& At) {
		for (const rvui::Button& B : All)
		{
			if (X + 27 * S > Right + 1) { X = Left; At += 31 * S; }
			const FString Name = Words(B.text), What = Words(B.enabled || B.why.empty() ? B.tip : B.why);
			Press(FMath::Max(0, IconNumber(B.icon)), Name.IsEmpty() ? What : Name + TEXT(": ") + What, X, At, B.pressed, B.enabled, FRvMap::EOwn::Act, &B.act);
		}
	};
	M.List = FBox2D(ForceInit);
	const std::vector<rvui::Part>& Parts = M.Sheet.parts;
	if (Parts.empty()) return;
	{
		float X = Left;
		Row(Parts[0].buttons, X, Y);
		Y += 34 * S;
		for (const rvui::Button& B : Parts[0].buttons) if (B.pressed) { WriteText(Words(B.text), MapGold, Left, Y, Font, 1.1f * S); Y += 24 * S; }
	}
	/* The switches stand at the bottom. */
	float Limit = M.Picture.Max.Y;
	for (size_t i = Parts.size(); i-- > 1;)
	{
		if (Parts[i].kind != rvui::Part::Kind::Buttons) continue;
		const int32 Lines = (int32(Parts[i].buttons.size()) + 7) / 8;
		Limit -= Lines * 31 * S + 22 * S;
		WriteText(Words(Parts[i].title), MapGold, Left, Limit, Font, S);
		float X = Left, At = Limit + 22 * S;
		Row(Parts[i].buttons, X, At);
	}
	Limit -= 6 * S;
	/* Between them a list, which the wheel moves when it is longer than its room. */
	const float Line = 21 * S;
	M.List = FBox2D(FVector2D(Left, Y), FVector2D(Right, Limit));
	int32 Number = 0;
	auto Next = [&](float& At) { const int32 i = Number++ - M.Scroll; At = Y + i * Line; return i >= 0 && At + Line <= Limit; };
	auto Patch = [&](uint32 Rgb, float X, float At) {
		if (!GRvTaste.clear) { DrawRect(Shade(Rgb), X, At, 12 * S, 12 * S); return; }
		for (int32 j = 0; j < 6; j++) for (int32 i = 0; i < 6; i++) DrawRect(Shade(rvui::ClearAt(Rgb, i, j)), X + i * 2 * S, At + j * 2 * S, 2 * S, 2 * S);
	};
	auto Mark = [&](const rvui::Cell& C, float& X, float At) {
		const bool bSpot = C.rgb >= 0 || C.company || C.colour >= 0;
		if (C.rgb >= 0) Patch(uint32(C.rgb), X, At + 4 * S); else if (bSpot) DrawRect(C.company ? RvPaintColour(C.company) : Chosen(C.colour), X, At + 4 * S, 12 * S, 12 * S);
		if (bSpot) X += 18 * S;
		if (const int32 Picture = IconNumber(C.icon); Picture >= 0) { Icon(Picture, X, At, 19 * S, C.tone == rvui::Tone::Dim ? 0.4f : 1); X += 23 * S; }
	};
	if (ForShips(P))
	{
		float At = 0;
		for (const rv::MapKey& K : rv::KeysOfWater()) if (Next(At)) { Patch(K.rgb, Left, At + 4 * S); WriteText(Short(Said(K.name), Right - Left - 18 * S, 0.9f), MapInk, Left + 18 * S, At + 1 * S, Font, 0.9f * S); }
	}
	for (size_t i = 1; i < Parts.size(); i++)
	{
		const rvui::Part& Part = Parts[i];
		if (Part.kind == rvui::Part::Kind::Buttons) continue;
		float At = 0;
		if (!Part.title.empty() && Next(At))
		{
			WriteText(Words(Part.title), MapGold, Left, At + 2 * S, Font, S);
			float X = Right - Part.buttons.size() * 31 * S + 4 * S, By = At - 4 * S;
			Row(Part.buttons, X, By);
		}
		if (!Part.title.empty() && Part.buttons.size()) Number++; // Its buttons are higher than a line.
		if (Part.rows.empty() && !Part.empty.empty() && Next(At)) WriteText(Words(Part.empty), MapDim, Left, At + 1 * S, Font, 0.9f * S);
		for (const rvui::Row& R : Part.rows)
		{
			if (R.cells.empty()) continue;
			const rvui::Cell& C = R.cells[0];
			const bool bPlain = !R.act && C.rgb < 0 && !C.company && R.cells.size() == 1;
			if (bPlain) { for (const FString& T : Wrap(Words(C.text), Right - Left, Font, 0.9f * S)) if (Next(At)) WriteText(T, MapDim, Left, At + 1 * S, Font, 0.9f * S); continue; }
			if (!Next(At)) continue;
			const FBox2D Box(FVector2D(Left - 3 * S, At), FVector2D(Right, At + Line - 1 * S));
			const bool bOver = R.act && Box.IsInside(Mouse) && M.Hold == FRvMap::EHold::Nothing;
			if (bOver) { DrawRect(GRvInks.Over, Box.Min.X, Box.Min.Y, Box.GetSize().X, Box.GetSize().Y); if (!C.tip.empty()) TipFor(Words(C.tip)); }
			float X = Left, End = Right;
			if (R.cells.size() > 1) { const FString Much = Words(R.cells[1].text); End -= Width(Much, 0.9f); WriteText(Much, R.cells[1].tone == rvui::Tone::Dim ? MapDim : MapInk, End, At + 1 * S, Font, 0.9f * S); }
			Mark(C, X, At);
			WriteText(Short(Said(C.text), End - X - 6 * S, 0.9f), C.tone == rvui::Tone::Dim ? MapDim : C.tone == rvui::Tone::Title ? MapGold : MapInk, X, At + 1 * S, Font, 0.9f * S);
			if (R.act) M.Spots.Add({Box, FRvMap::EOwn::Act, *R.act});
		}
	}
	const int32 Room = FMath::Max(1, FMath::FloorToInt((Limit - Y) / Line));
	M.MostScroll = FMath::Max(0, Number - Room);
	M.Scroll = FMath::Min(M.Scroll, M.MostScroll);
	if (M.MostScroll > 0) DrawRect(MapDim, Right + 2 * S, Y + (Limit - Y) * M.Scroll / Number, 3 * S, (Limit - Y) * Room / Number);
}

/* ------------------------------------------------------------------ For the tests */

/** Both pictures are there. */
bool ARvPlayer::MapReady() const { return bChart && Chart && Chart->Frame.bIsValid && !Chart->Map.Land().pixels.empty() && !Chart->Map.Over().pixels.empty(); }
int32 ARvPlayer::MapTab() const { return Chart ? Chart->Ask.tab : -1; }

/** Where to click. 0: another view, 1: a vehicle, 2: the middle of the land, 3: the button for the whole region. */
bool ARvPlayer::MapFind(int32 What, FVector2D& At) const
{
	if (!MapReady()) return false;
	const FRvMap& M = *Chart;
	if (What == 0) for (const FRvMap::FSpot& B : M.Spots) if (B.Own == FRvMap::EOwn::Act && B.Act.go && B.Act.go->tab != M.Ask.tab) { At = B.Box.GetCenter(); return true; }
	if (What == 1) for (const FRvMap::FMark& D : M.Marks) if (const FVector2D Q = M.Screen(D.Place); M.Picture.ExpandBy(-8 * M.Unit).IsInside(Q)) { At = Q; return true; }
	if (What == 3) for (const FRvMap::FSpot& B : M.Spots) if (B.Own == FRvMap::EOwn::Whole) { At = B.Box.GetCenter(); return true; }
	if (What == 2) { At = M.Picture.GetCenter(); return true; }
	return false;
}

bool ARvPlayer::MapPlace(const FVector2D& Land, FVector2D& At) const
{
	if (!MapReady()) return false;
	At = Chart->Screen({Land.X, Land.Y});
	return Chart->Picture.ExpandBy(-4 * Chart->Unit).IsInside(At);
}

/**
 * How far the camera went beside a place that was clicked, in metres. A thing within reach of the mouse takes the click, as the player wants it:
 * then the camera must stand on that thing, and it must lie so near on the screen that the click could mean it.
 */
double ARvPlayer::MapMiss(const FVector2D& Land, FString& Thing) const
{
	const double Off = FVector2D::Distance(FVector2D(WantedFocus), Land);
	if (!Chart || Chart->Went.what <= rvui::MapHit::What::Land) return Off;
	const rvui::MapHit& Hit = Chart->Went;
	Thing = Words(Hit.name);
	const FVector2D On(Hit.place.x, Hit.place.y);
	double Radius = 3; // Pixels of the map, as in MapWindow::At, which adds nine for the mouse.
	if (Hit.what == rvui::MapHit::What::Industry) Radius = FMath::Max(Radius, 200 / Chart->Map.Metres());
	return FVector2D::Distance(On, Land) / Chart->Map.Metres() <= Radius + 10 ? FVector2D::Distance(FVector2D(WantedFocus), On) : Off;
}

/** Pictures of the map window, with -RvShots -RvMapWindow: each view, a town from near, and the large map. The rules go on four times as fast. With -RvFresh nothing is built first. */
void ARvPlayer::ShootMap(float Delta)
{
	static const TCHAR* Names[] = {TEXT("1-network"), TEXT("2-owners"), TEXT("3-towns"), TEXT("4-service"), TEXT("5-traffic"), TEXT("6-industries"), TEXT("7-flows"), TEXT("8-speed"), TEXT("9-near"), TEXT("10-large")};
	const rv::Vec2 Home = World->Home();
	FRvMap& M = MapOf();
	if (TestWait == 0)
	{
		if (Shot == 0 && !FParse::Param(FCommandLine::Get(), TEXT("RvFresh")))
		{
			const FString Why = StageLines() ? StageTrains() : FString(TEXT("no place for the lines"));
			UE_LOG(LogTemp, Display, TEXT("Riverfold map: two trains %s"), Why.IsEmpty() ? TEXT("ok") : *Why);
			if (Why.IsEmpty()) World->Do(rv::TrainCommand{rv::RunTrain{StageTrain[0], true}});
			World->Hurry(4000);
		}
		World->SetPace(4);
		ShowMap(true);
		M.Ask.tab = Shot < 8 ? Shot : 0;
		M.bNewSheet = true;
		M.bLarge = Shot == 9;
		if (Shot == 8) { M.Map.GoTo(Home); M.Map.Zoom(8, M.Wide / 2.0, M.High / 2.0); }
		if (Shot == 9) M.bWhole = true;
		M.Longest = 0;
	}
	bShowPanels = true;
	Focus = WantedFocus = FVector(Home.x, Home.y, 0);
	Distance = WantedDistance = 1800;
	Yaw = WantedYaw = -60;
	Pitch = WantedPitch = -42;
	FocusHeight = World->Surface(Home.x, Home.y);
	PlaceCamera(0);
	TestWait += Delta;
	Settled = World->IsComplete() ? Settled + 1 : 0;
	if (TestWait < 1000 && TestWait > RvEyeWait(3) && (Settled > 20 || TestWait > 12))
	{
		UE_LOG(LogTemp, Display, TEXT("Riverfold map: %s %s, %d vehicles, %d names, %d x %d points, the longest look took %.1f ms"), Names[Shot], MapReady() ? TEXT("ok") : TEXT("FAILED"), M.Marks.Num(), M.Names.Num(), M.Wide, M.High, M.Longest * 1000);
		FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Shots") / (TestName + TEXT("map-") + Names[Shot] + TEXT(".png")), true, false);
		TestWait = 1000;
	}
	if (TestWait > 1000.5) { TestWait = 0; Settled = 0; if (++Shot >= int32(UE_ARRAY_COUNT(Names)) || bOneShot) { Shot = FMath::Min(Shot, int32(UE_ARRAY_COUNT(Names)) - 1); RvQuit(TEXT("the test is done")); } }
}

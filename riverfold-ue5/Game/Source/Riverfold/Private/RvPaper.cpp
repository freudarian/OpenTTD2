/* Draws everything that lies over the land in one style: warm paper with clay buttons, or the dark evening version. The layout and the pixels come from Ui (page.h, paint.h), so here are only one texture, triangles, and what a click does. See Docs/page.md. */
#include "RvPaper.h"
#include "RvWorld.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "TextureResource.h"
#include "GameFramework/PlayerController.h"
#include "rvart/icon.h"

FRvInks GRvInks;
int32 RvIconNumber(const char* Name);

namespace
{
	constexpr float LETTERS = 15; // Units: as high as the texts of the engine's medium font, that this replaces.

	FString Words(const std::string& Text) { return FString(UTF8_TO_TCHAR(Text.c_str())); }
	FLinearColor Linear(uint32 Rgb, float Alpha = 1) { FLinearColor C = FLinearColor::FromSRGBColor(FColor(uint8(Rgb >> 16), uint8(Rgb >> 8), uint8(Rgb))); C.A = Alpha; return C; }

	/** Two triangles for each rectangle. */
	void AddQuads(TArray<FCanvasUVTri>& Out, const rvui::Mesh& Mesh, const rvui::Stroke& Stroke, const FVector2D& At, double Side, const FLinearColor& Tint)
	{
		Out.Reserve(Out.Num() + Stroke.count * 2);
		for (int32 i = Stroke.from; i < Stroke.from + Stroke.count; i++)
		{
			const rvui::Quad& Q = Mesh.quads[i];
			const FVector2D A(At.X + Q.x, At.Y + Q.y), B(A.X + Q.w, A.Y + Q.h), Ua(Q.u / Side, Q.v / Side), Ub((Q.u + Q.uw) / Side, (Q.v + Q.vh) / Side);
			const FLinearColor Is(Tint.R, Tint.G, Tint.B, Tint.A * Q.alpha);
			FCanvasUVTri T;
			T.V0_Color = T.V1_Color = T.V2_Color = Is;
			T.V0_Pos = A; T.V0_UV = Ua;
			T.V1_Pos = FVector2D(B.X, A.Y); T.V1_UV = FVector2D(Ub.X, Ua.Y);
			T.V2_Pos = B; T.V2_UV = Ub;
			Out.Add(T);
			T.V1_Pos = B; T.V1_UV = Ub;
			T.V2_Pos = FVector2D(A.X, B.Y); T.V2_UV = FVector2D(Ua.X, Ub.Y);
			Out.Add(T);
		}
	}
	/** The texture with all letters and panels, or none: then everything is drawn plainly (DrawPlain), so that the game can still be played. */
	const FTexture* PaperOf(const UTexture2D* Atlas) { return Atlas ? Atlas->GetResource() : nullptr; }
	UTexture2D* Picture(int32 Wide, int32 High, const uint8_t* Pixels)
	{
		UTexture2D* Made = UTexture2D::CreateTransient(Wide, High, PF_R8G8B8A8);
		if (!Made) return nullptr;
		Made->SRGB = true;
		Made->Filter = TF_Bilinear;
		Made->AddressX = Made->AddressY = TA_Clamp;
		FTexture2DMipMap& Mip = Made->GetPlatformData()->Mips[0];
		void* Data = Mip.BulkData.Lock(LOCK_READ_WRITE);
		if (Pixels) FMemory::Memcpy(Data, Pixels, SIZE_T(Wide) * High * 4); else FMemory::Memzero(Data, SIZE_T(Wide) * High * 4);
		Mip.BulkData.Unlock();
		Made->UpdateResource();
		return Made;
	}
}

/* ---------------------------------------------------------------- One frame */

void ARvHud::BeginPaper(float S)
{
	const double Unit = S * FMath::Clamp(GRvTaste.size, 50, 200) / 100.0;
	/* A larger screen or larger texts need more room for letters and icons. */
	const int32 Side = Unit > 1.45 ? 3072 : 2048;
	if (!Look || Look->Atlas.Side() != Side) { Look = MakeShared<FRvLook>(Side); AtlasTexture = nullptr; }
	static const bool bPlain = FParse::Param(FCommandLine::Get(), TEXT("RvNoPaper"));
	if (!AtlasTexture && !bPlain)
	{
		AtlasTexture = Picture(Side, Side, nullptr);
		Look->bZeroed = true;
		static bool bSaid = false;
		if (!AtlasTexture && !bSaid) { bSaid = true; UE_LOG(LogTemp, Warning, TEXT("Riverfold: no texture for the paper windows, so they are drawn plainly.")); }
	}
	Look->Unit = Unit;
	const rv::art::Mood Mood = GRvTaste.dark ? rv::art::Mood::Evening : rv::art::Mood::Day;
	Look->Atlas.Set(Unit, Mood);
	Look->Atlas.Begin(3);
	if (Look->Colours == int32(Mood)) return;
	Look->Colours = int32(Mood);
	auto Of = [&](rvui::Ink Ink) { return Linear(Look->Atlas.ColourOf(Ink)); };
	GRvInks.Ink = Of(rvui::Ink::Ink); GRvInks.Soft = Of(rvui::Ink::Soft); GRvInks.Gold = Of(rvui::Ink::Gold); GRvInks.Good = Of(rvui::Ink::Good); GRvInks.Bad = Of(rvui::Ink::Bad); GRvInks.Line = Of(rvui::Ink::Line);
	GRvInks.OnTip = Of(rvui::Ink::OnTip);
	GRvInks.Paper = Linear(Look->Atlas.Ground(rv::art::Skin::Window));
	GRvInks.Over = GRvInks.Ink.CopyWithNewOpacity(0.1f);
	GRvInks.bDark = GRvTaste.dark;
}

/** Sends what is new in the atlas to its texture. The drawing of this frame uses it: it goes to the renderer later than this. */
void ARvHud::EndPaper()
{
	if (!Look || !AtlasTexture) return;
	Look->Atlas.Ahead();
	std::vector<rvui::Area> All = Look->Atlas.Dirty();
	if (All.empty()) return;
	const int32 Side = Look->Atlas.Side();
	if (Look->bZeroed)
	{
		/* The first one is the whole atlas, and all of it that has no pixels yet is clear already. */
		Look->bZeroed = false;
		if (All[0].x1 - All[0].x0 == Side && All.size() > 1) All.erase(All.begin());
	}
	if (All.size() > 24)
	{
		rvui::Area One = All[0];
		for (const rvui::Area& A : All) One = {FMath::Min(One.x0, A.x0), FMath::Min(One.y0, A.y0), FMath::Max(One.x1, A.x1), FMath::Max(One.y1, A.y1)};
		All.assign(1, One);
	}
	for (const rvui::Area& A : All)
	{
		const int32 Wide = A.x1 - A.x0, High = A.y1 - A.y0;
		if (Wide <= 0 || High <= 0) continue;
		uint8* Data = static_cast<uint8*>(FMemory::Malloc(SIZE_T(Wide) * High * 4));
		for (int32 y = 0; y < High; y++) FMemory::Memcpy(Data + SIZE_T(y) * Wide * 4, Look->Atlas.Pixels() + (SIZE_T(A.y0 + y) * Side + A.x0) * 4, SIZE_T(Wide) * 4);
		FUpdateTextureRegion2D* Region = new FUpdateTextureRegion2D(A.x0, A.y0, 0, 0, Wide, High);
		AtlasTexture->UpdateTextureRegions(0, 1, Region, Wide * 4, 4, Data, [](uint8* Old, const FUpdateTextureRegion2D* Regions) { FMemory::Free(Old); delete Regions; });
	}
}

/* ---------------------------------------------------------------- Pages */

rvui::PageLook ARvHud::PaperLook() const
{
	rvui::PageLook Like;
	Like.own = RvMe();
	Like.clear = GRvTaste.clear;
	Like.paint = [](uint8_t Company) { return Company <= 1 ? 0 : (Company - 1) % 16; };
	if (!RvIsEnglish()) Like.say = [](const std::string& Text) { return RvSpoken(Text); };
	return Like;
}

/** The items of a page from From to To without the atlas: flat panels in the colours of the paper, and the engine's own letters. All places are the same, so every click still works. Pictures are left to the caller. */
void ARvHud::DrawPlain(const rvui::Page& Page, const FVector2D& At, const FLinearColor& Tint, int32 From, int32 To)
{
	using Kind = rvui::Element::Kind;
	using rv::art::Skin;
	const double U = Look->Unit;
	for (int32 i = From; i < To; i++)
	{
		const rvui::Element& Item = Page.items[i];
		const double Up = Item.body ? Page.scroll : 0, X = At.X + Item.x * U;
		double Top = Item.y - Up, End = Top + Item.h;
		if (Item.kind == Kind::Text)
		{
			if (Item.text.empty() || (Item.body && (Top - Item.h / 2 < Page.top || Top + Item.h / 2 > Page.bottom))) continue; // Here y is the middle of the line. Half a line is not shown.
			const FString Shown = Words(Item.text);
			float Wide = 0, High = 0;
			AHUD::GetTextSize(Shown, Wide, High);
			if (Wide <= 0 || High <= 0) continue;
			/* The engine's letters are wider: they become smaller until they fit. */
			const double Fits = Item.w > 0 ? Item.w * U : Look->Atlas.Wide(Item.text, Item.h, Item.head) * U;
			const float Scale = FMath::Min(Item.h * U * 1.2 / High, FMath::Max(Fits, 1.0) / Wide);
			FLinearColor Colour = Linear(Look->Atlas.ColourOf(Item.ink, Item.paint, Item.rgb), Item.alpha) * Tint;
			AHUD::DrawText(Shown, Colour, X, At.Y + Top * U - High * Scale / 2, nullptr, Scale);
			continue;
		}
		if (Item.body) { Top = FMath::Max(Top, Page.top); End = FMath::Min(End, Page.bottom); }
		if (End <= Top || Item.w <= 0) continue;
		const double Y = At.Y + Top * U, W = Item.w * U, H = (End - Top) * U;
		if (Item.kind == Kind::Skin)
		{
			const uint32 Is = Look->Atlas.Ground(Item.skin, Item.paint);
			const FLinearColor Colour = Linear(Is, (Is >> 24) / 255.f * Item.alpha) * Tint;
			/* Paper on paper needs an edge. */
			const bool bEdge = Item.skin != Skin::RowOver && Item.skin != Skin::RowOn && Item.skin != Skin::Title && W > 4 && H > 4;
			if (bEdge) { DrawRect(Linear(Look->Atlas.ColourOf(rvui::Ink::Line), Item.alpha) * Tint, X, Y, W, H); DrawRect(Colour, X + 1, Y + 1, W - 2, H - 2); }
			else DrawRect(Colour, X, Y, W, H);
		}
		else if (Item.kind == Kind::Rule || Item.kind == Kind::Sign) DrawRect(Linear(Look->Atlas.ColourOf(Item.ink, Item.paint, Item.rgb), Item.alpha) * Tint, X, Y, FMath::Max(1.0, W), FMath::Max(1.0, H));
		else if (Item.kind == Kind::Icon) { if (const int32 Which = RvIconNumber(Item.name); Which >= 0 && End - Top > Item.h * 0.9) Icon(Which, X, Y, W, Item.alpha * Tint.A, true); }
		else if (Item.kind == Kind::Glyph)
		{
			static const TCHAR* Signs[] = {TEXT("<"), TEXT(">"), TEXT("^"), TEXT("v"), TEXT("||"), TEXT("..."), TEXT(">")};
			const int32 Which = int32(Item.glyph);
			if (Which >= int32(UE_ARRAY_COUNT(Signs)) || End - Top < Item.h * 0.9) continue;
			float Wide = 0, High = 0;
			AHUD::GetTextSize(Signs[Which], Wide, High);
			if (Wide <= 0 || High <= 0) continue;
			const float Scale = FMath::Min(H / High, W / Wide);
			AHUD::DrawText(Signs[Which], Linear(Look->Atlas.ColourOf(Item.ink, Item.paint, Item.rgb), Item.alpha) * Tint, X + (W - Wide * Scale) / 2, Y + (H - High * Scale) / 2, nullptr, Scale);
		}
	}
}

/** A page of which the triangles are made in every frame: a few letters, a button, a small note. */
void ARvHud::DrawSmall(const rvui::Page& Page, float X, float Y, const FLinearColor& Tint)
{
	if (!Look || !Canvas || Page.items.empty()) return;
	const FVector2D At(FMath::RoundToDouble(X), FMath::RoundToDouble(Y));
	const FTexture* Texture = PaperOf(AtlasTexture);
	if (!Texture) { DrawPlain(Page, At, Tint, 0, int32(Page.items.size())); return; }
	const rvui::Mesh Mesh = Look->Atlas.Weave(Page);
	for (const rvui::Stroke& Each : Mesh.strokes)
	{
		if (Each.piece >= 0) continue;
		TArray<FCanvasUVTri> Triangles;
		AddQuads(Triangles, Mesh, Each, At, Look->Atlas.Side(), Tint);
		FCanvasTriangleItem Item(Triangles, Texture);
		Item.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Item);
	}
}

void ARvHud::DrawBetween(const rvui::Page& Page, double X, double Y, double From, double To, float Alpha)
{
	if (!Look || !Canvas || Page.items.empty() || From >= To) return;
	const FVector2D At(X, FMath::RoundToDouble(Y));
	const FLinearColor Tint(1, 1, 1, Alpha);
	const FTexture* Texture = PaperOf(AtlasTexture);
	if (!Texture) { if (X >= From && X < To) DrawPlain(Page, At, Tint, 0, int32(Page.items.size())); return; }
	rvui::Mesh Mesh = Look->Atlas.Weave(Page);
	for (rvui::Quad& Q : Mesh.quads)
	{
		/* What sticks out goes, and as much of the picture with it. */
		const double A = FMath::Clamp(At.X + Q.x, From, To), B = FMath::Clamp(At.X + Q.x + Q.w, From, To);
		if (Q.w <= 0) continue;
		const double Part = Q.uw / Q.w, Cut = A - (At.X + Q.x);
		Q.u = float(Q.u + Cut * Part); Q.uw = float((B - A) * Part);
		Q.x = float(A - At.X); Q.w = float(B - A);
	}
	for (const rvui::Stroke& Each : Mesh.strokes)
	{
		if (Each.piece >= 0) continue;
		TArray<FCanvasUVTri> Triangles;
		AddQuads(Triangles, Mesh, Each, At, Look->Atlas.Side(), Tint);
		FCanvasTriangleItem Item(Triangles, Texture);
		Item.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Item);
	}
}

/** A whole window. Its triangles stay from frame to frame: only the call to draw them comes again. */
void ARvHud::DrawMesh(ARvPlayer& P, FRvDrawn& Drawn, const FVector2D& Place)
{
	const FTexture* Texture = PaperOf(AtlasTexture);
	const FVector2D At(FMath::RoundToDouble(Place.X), FMath::RoundToDouble(Place.Y));
	const bool bOld = !Drawn.Mesh.whole || Drawn.Mesh.turn != Look->Atlas.Turn();
	if (bOld) Drawn.Mesh = Look->Atlas.Weave(Drawn.Page);
	if (bOld || Drawn.Items.Num() != int32(Drawn.Mesh.strokes.size()) || At != Drawn.At || Texture != Drawn.From)
	{
		Drawn.At = At; Drawn.From = Texture;
		Drawn.Items.Reset();
		for (const rvui::Stroke& Each : Drawn.Mesh.strokes)
		{
			TSharedPtr<FCanvasTriangleItem> Item;
			if (Each.piece < 0 && Texture)
			{
				TArray<FCanvasUVTri> Triangles;
				AddQuads(Triangles, Drawn.Mesh, Each, At, Look->Atlas.Side(), FLinearColor::White);
				Item = MakeShared<FCanvasTriangleItem>(Triangles, Texture);
				Item->BlendMode = SE_BLEND_Translucent;
			}
			Drawn.Items.Add(Item);
		}
	}
	int32 Plain = 0; // Without a texture: so many items are drawn.
	for (int32 i = 0; i < Drawn.Items.Num(); i++)
	{
		if (Drawn.Items[i]) { Canvas->DrawItem(*Drawn.Items[i]); continue; }
		const rvui::Stroke& Each = Drawn.Mesh.strokes[i];
		if (Each.piece < 0) continue;
		if (!Texture) { DrawPlain(Drawn.Page, At, FLinearColor::White, Plain, Each.piece); Plain = Each.piece + 1; }
		const rvui::Element& Piece = Drawn.Page.items[Each.piece];
		const float X = At.X + Each.x, Y = At.Y + Each.y;
		auto Show = [&](UTexture2D* Shown) { if (Shown) DrawTexture(Shown, X, Y, Each.w, Each.h, Each.u, Each.v, Each.uw, Each.vh, FLinearColor(1, 1, 1, Piece.alpha), BLEND_Translucent); return Shown != nullptr; };
		switch (Piece.kind)
		{
			case rvui::Element::Kind::Face: if (Piece.face) Show(FacePicture(*Piece.face, Each.w < 60)); break;
			case rvui::Element::Kind::Ride: if (Piece.ride) Show(RidePicture(*P.World, *Piece.ride, FMath::RoundToInt32(Each.w))); break;
			case rvui::Element::Kind::Picture:
				/* Without a file of that name: the icon of the button, large. */
				if (bool bComes = false; !Show(Choice(Piece.name, bComes)) && !bComes) if (const int32 Which = RvIconNumber(Piece.text.c_str()); Which >= 0 && Each.vh > 0.99f) { const float Side = FMath::Min(Each.h * 0.8f, 64 * float(Look->Unit)); Icon(Which, X + (Each.w - Side) / 2, Y + (Each.h - Side) / 2, Side, Piece.alpha); }
				break;
			case rvui::Element::Kind::Story:
			{
				/* The windows of saved games and of the web have pictures of their own. */
				UTexture2D* Shown = Drawn.Of == rvui::Window::Saves || Drawn.Of == rvui::Window::Tales ? SavePicture(*P.World, Piece.key) : Drawn.Of == rvui::Window::Finds ? FindPicture(Piece.key) : StoryPicture(*P.World, uint32(Piece.key));
				if (!Shown) break;
				/* As large as it can be without another shape. What the body cuts off is cut here too. */
				const double Pw = FMath::Max(1.f, Shown->GetSurfaceWidth()), Ph = FMath::Max(1.f, Shown->GetSurfaceHeight()), Whole = Each.h / FMath::Max(Each.vh, 0.001f), Scale = FMath::Min(Each.w / Pw, Whole / Ph);
				const double Wide = Pw * Scale, High = Ph * Scale, Top = Y - Each.v * Whole + (Whole - High) / 2, From = FMath::Max(Top, double(Y)), To = FMath::Min(Top + High, double(Y) + Each.h);
				if (To > From) DrawTexture(Shown, X + (Each.w - Wide) / 2, From, Wide, To - From, 0, (From - Top) / High, 1, (To - From) / High, FLinearColor::White, BLEND_Translucent);
				break;
			}
			case rvui::Element::Kind::Graph:
			{
				if (!Drawn.Sheet || Piece.part < 0 || Piece.part >= int32(Drawn.Sheet->parts.size())) break;
				const rv::art::GraphPicture* Graph = Look->Atlas.Graph(rvui::GraphOf(Drawn.Sheet->parts[Piece.part], PaperLook()), Piece.w, Piece.h);
				if (!Graph || Graph->pixels.empty()) break;
				int32 Wide = 0, High = 0;
				rvui::SizeOf(Piece, Look->Atlas.Scale(), Wide, High);
				if (Graph->pixels.size() != size_t(Wide) * High * 4) break;
				/* One texture for each graph, found again by some of its pixels. */
				uint64 Sum = uint64(Wide) << 32 ^ uint64(High);
				for (size_t k = 0; k < Graph->pixels.size(); k += 61) Sum = (Sum ^ Graph->pixels[k]) * 1099511628211ull;
				TObjectPtr<UTexture2D>* Known = GraphTextures.Find(Sum);
				if (!Known)
				{
					if (GraphTextures.Num() >= 12) GraphTextures.Reset();
					Known = &GraphTextures.Add(Sum, Picture(Wide, High, Graph->pixels.data()));
				}
				Show(Known->Get());
				break;
			}
			case rvui::Element::Kind::View:
				if (Drawn.Sheet && Piece.part >= 0 && Piece.part < int32(Drawn.Sheet->parts.size()))
				{
					/* A camera costs time: it rests while nobody sees its picture. */
					const FBox2D Box(FVector2D(X, Y), FVector2D(X + Each.w, Y + Each.h));
					bool bHides = Y + 40 * Look->Unit > Canvas->ClipY || X + Each.w < 0 || X > Canvas->ClipX;
					for (int32 k = P.PaneOf(Drawn.Slot) + 1; k > 0 && k < P.Panes.Num(); k++) bHides |= P.Panes[k].Box.bIsValid && P.Panes[k].Box.IsInside(Box.Min + FVector2D(1, 1)) && P.Panes[k].Box.IsInside(Box.Max - FVector2D(1, 1));
					DrawView(P, Drawn.Slot, Drawn.Sheet->parts[Piece.part], Box, FBox2D(FVector2D(Each.u, Each.v), FVector2D(Each.u + Each.uw, Each.v + Each.vh)), bHides);
				}
				break;
			default: break;
		}
	}
	if (!Texture) DrawPlain(Drawn.Page, At, FLinearColor::White, Plain, int32(Drawn.Page.items.size()));
}

/** How much room the row of a build bar takes above the buttons at the bottom, between these two places. 0: there is none, or the player pulled it away. */
float ARvHud::RowHigh(const ARvPlayer& P, float S, double Left, double Right) const
{
	const double Floor = Canvas->ClipY - 108 * S;
	for (const ARvPlayer::FPane& Is : P.Panes) if (Is.bBar && Is.Box.bIsValid && Is.Box.Max.Y > Floor - 60 * S && Is.Box.Min.X < Right && Is.Box.Max.X > Left) return float(FMath::Max(0.0, Floor - Is.Box.Max.Y + Is.Row + 6 * S));
	return 0;
}

/** One window: its layout when something changed, its pixels, and what a click on each place does. False: the list of windows changed. */
bool ARvHud::DrawPane(ARvPlayer& P, float S, int32 Index)
{
	bool bFresh = false;
	const int32 Slot = P.Panes[Index].Slot;
	const TSharedPtr<const rvui::Sheet, ESPMode::ThreadSafe> Held = P.Panes[Index].bShelf ? P.Panes[Index].Own : P.World->UiSheet(bFresh, Slot);
	bFresh |= P.Panes[Index].bShelf;
	if (!Held || !Look) return true;
	if (Held->gone) { if (!P.BackUi(Index)) P.ClosePane(Index); return false; }
	ARvPlayer::FPane& Pane = P.Panes[Index];
	if (bFresh) Pane.Ask.from = Held->from;
	if (bFresh && Held->is) { const rvui::Ask Is = *Held->is; Pane.Ask = Is; P.SendUi(Index); } // It was asked for what lies at a place. From now on it is about that thing, wherever it goes.
	const double U = Look->Unit;
	const float Roof = 56 * S; // Between the bars at the top and at the bottom.
	float Floor = Canvas->ClipY - 108 * S;
	if (!P.Panes[Index].bBar) Floor -= RowHigh(P, S, FMath::Max(0.0, Pane.At.X), FMath::Max(0.0, Pane.At.X) + FMath::Max(200.0, Pane.Box.bIsValid ? Pane.Box.GetSize().X : 0.0));
	const rvui::Screen Screen{Canvas->ClipX / U, Canvas->ClipY / U, Roof / U, (Canvas->ClipY - Floor) / U};
	const double Usual = FMath::Min(rvui::WideOf(Pane.Ask.window, *Held), (Canvas->ClipX - 20 * S) / U);
	const bool bNew = Pane.At.X < 0 && Pane.At.Y < 0, bFixed = Pane.bBar || Pane.bTool; // The bars and their tools keep their size.
	/* What the player made of it before. */
	const bool bKnown = !Pane.bShelf && GRvFrames.Knows(Pane.Ask) && GRvTaste.frames;
	const bool bMenu = P.World->Evening->Now.bMenu, bOther = Pane.SizeOf != Pane.Ask.window;
	if (bOther)
	{
		Pane.SizeOf = Pane.Ask.window;
		Pane.Size = rvui::Size();
		if (const auto Kept = GRvFrames.SizeOf(Pane.Ask); Kept && bKnown && !bFixed) Pane.Size = *Kept;
	}
	if (Pane.Size.wide > 0) Pane.Size = rvui::Fitting(Pane.Size, Usual, Screen);
	const double Wide = Pane.Size.wide > 0 ? Pane.Size.wide : Usual, W = Wide * U;

	/* The first drawing gives a window its place, below. A build bar is a row above the buttons at the bottom, and its tool stands at the right side. */
	if (bNew) Pane.At = Pane.bTool ? FVector2D(Canvas->ClipX - W - 14 * S, 70 * S) : FVector2D(14 * S, Roof);

	APlayerController* PC = GetOwningPlayerController();
	float Mx = -1, My = -1;
	PC->GetMousePosition(Mx, My);
	const FVector2D Mouse(Mx, My);
	/* A window under another one does not feel the mouse there. */
	bool bCovered = false;
	for (int32 i = Index + 1; i < P.Panes.Num(); i++) bCovered |= P.Panes[i].Box.bIsValid && P.Panes[i].Box.IsInside(Mouse);
	const bool bDown = PC->IsInputKeyDown(EKeys::LeftMouseButton), bPulls = P.UiSlides == Slot;
	const bool bMine = P.bUiAsked && P.UiAskedSlot == Slot && !P.OnMap(), bFree = !P.bUiAsked || P.OnMap() || bMine; // While another window asks something, this one does not listen.

	/* The layout, when something in it changed. */
	if (!Look->Panes[Slot]) Look->Panes[Slot] = MakeShared<FRvDrawn>();
	FRvDrawn& Drawn = *Look->Panes[Slot];
	Drawn.Slot = Slot;
	const FVector2D Under = bCovered && !bPulls ? FVector2D(-1e6, -1e6) : FVector2D((Mouse.X - FMath::RoundToDouble(Pane.At.X)) / U, (Mouse.Y - FMath::RoundToDouble(Pane.At.Y)) / U);
	/* The library makes each window again a few times in a second. While nothing that can be seen changed, the old one is good enough, until the mouse comes to it. */
	const bool bSame = Drawn.Sheet && Held->stamp && Drawn.Sheet->stamp == Held->stamp && (bCovered || !Pane.Box.bIsValid || !Pane.Box.IsInside(Mouse)) && Drawn.Of == Pane.Ask.window;
	const TSharedPtr<const rvui::Sheet, ESPMode::ThreadSafe> Used = bSame ? Drawn.Sheet : Held;
	const rvui::Sheet& Sheet = *Used;
	const bool bBefore = Drawn.Sheet.Get() == Used.Get();
	FRvDrawn::FKey Key;
	Key.Sheet = Used.Get(); Key.Wide = Wide; Key.Tall = Pane.Size.wide > 0 ? FMath::Min(Pane.Size.high, (Floor - Roof) / U) : (Floor - Roof) / U - (Pane.bBar || bMenu ? 0 : 24); /* A long page fits at the usual place, so that the window stays where it is when pages are turned. */ Key.Scroll = Pane.Scroll; Key.Scale = U; Key.bDark = GRvTaste.dark; Key.bClear = GRvTaste.clear; Key.Tongue = RvTongue();
	Key.bPulls = P.Dragging(); Key.bAsked = bMine; Key.bRolled = Pane.bRolled && !bMine; Key.bPinned = Pane.bPinned; Key.bBack = !Pane.Trail.Empty(); Key.bPins = !Pane.bTool && !Pane.bBar && !Pane.bShelf;
	if (bMine)
	{
		const rvui::Input& In = P.UiAsked.input;
		Key.Number = P.UiNumber; Key.Asked = In.question + "|" + P.UiAsked.tip + "|" + P.UiAsked.text;
		Key.bCaret = In.need != rvui::Need::Text || FMath::Fmod(FPlatformTime::Seconds(), 1.0) < 0.5;
		Key.Typed = TCHAR_TO_UTF8(*P.UiTyped);
	}
	Key.Hover = bBefore && bFree ? Drawn.Page.At(Under.X, Under.Y) : -1;
	Key.bDown = bDown && Key.Hover >= 0;
	for (int32 Round = 0; Round < 2 && !(bBefore && Key == Drawn.Key && !Drawn.Page.items.empty()); Round++)
	{
		rvui::PageLook Like = PaperLook();
		Like.wide = Key.Wide; Like.tall = Key.Tall; Like.hover = Key.Hover; Like.down = Key.bDown; Like.scroll = Key.Scroll; Like.pulls = Key.bPulls; Like.rolled = Key.bRolled; Like.pinned = Key.bPinned; Like.back = Key.bBack; Like.pins = Key.bPins;
		if (bMine) { Like.asked = &P.UiAsked; Like.typed = Key.Typed; Like.number = Key.Number; Like.caret = Key.bCaret; }
		Drawn.Sheet = Used;
		Drawn.Of = Pane.Ask.window;
		Drawn.Page = rvui::Lay(Sheet, Like, Look->Atlas);
		Drawn.Mesh = rvui::Mesh();
		Drawn.Items.Reset();
		Drawn.Key = Key;
		/* What each place does. */
		Drawn.Acts.clear();
		for (const rvui::Hit& Hit : Drawn.Page.hits)
		{
			std::optional<ARvPlayer::FUiAct> Does;
			switch (Hit.what)
			{
				case rvui::Hit::What::Close: { rvui::Act Shut; Shut.close = true; Does = ARvPlayer::FUiAct{Shut, Slot, false}; break; }
				case rvui::Hit::What::Help: if (Sheet.help) Does = ARvPlayer::FUiAct{rvui::Go(*Sheet.help), Slot, false}; break;
				case rvui::Hit::What::Page: if (Hit.button) Does = ARvPlayer::FUiAct{Hit.button->act, Slot, true}; break;
				case rvui::Hit::What::Act: if (Hit.act) Does = ARvPlayer::FUiAct{*Hit.act, Slot, false}; break;
				case rvui::Hit::What::Button:
					if (!Hit.button || !Hit.enabled) break;
					if (Hit.option >= 0 && Hit.option < int32(Hit.button->input.options.size())) { rvui::Given Given; Given.number = Hit.button->input.options[Hit.option].value; Does = ARvPlayer::FUiAct{Hit.button->Do(Given), Slot, false}; }
					else if (Hit.button->input.need == rvui::Need::Nothing) Does = ARvPlayer::FUiAct{Hit.button->act, Slot, false};
					break;
				default: break;
			}
			if (Does && !Does->Act.commands.empty()) Does->On = rvui::WhereIs(Sheet, Hit.button, Hit.act);
			Drawn.Acts.push_back(std::move(Does));
		}
		/* What lies under the mouse now can be another place than before: then once more. */
		const int32 Now = bFree ? Drawn.Page.At(Under.X, Under.Y) : -1;
		if (Now == Key.Hover) break;
		Key.Hover = Now;
		Key.bDown = bDown && Now >= 0;
	}
	const rvui::Page& Page = Drawn.Page;
	Pane.Scroll = Page.scroll; Pane.Most = Page.most;

	/* A new window that would end below the bar at the bottom moves up, and so does one that grew. */
	const float High = Page.high * U;
	const bool bScreen = Pane.Screen.wide > 0 && (FMath::Abs(Pane.Screen.wide - Screen.wide) > 0.5 || FMath::Abs(Pane.Screen.high - Screen.high) > 0.5);
	if (Pane.bBar && !bKnown && (bNew || bScreen)) Pane.At = FVector2D((Canvas->ClipX - Page.wide * U) / 2, Floor - High);
	else if (Pane.bBar && !bNew && !bScreen && Pane.Box.bIsValid && P.UiDrag != Slot) Pane.At += (Pane.Box.GetSize() - FVector2D(Page.wide, Page.high) * U) * FVector2D(0.5, 1); // Another bar, or a question over it: the middle of its lower edge stays.
	else if (bMenu && !bFixed && (bNew || bOther))
	{
		/* Over the main menu: in the middle, and there it stays while one page takes the place of another. */
		if (bNew) Pane.At.Y = Roof + FMath::Max(0.0, (Floor - Roof - High) * 0.4);
		Pane.At.X = FMath::Max(0.0, (Canvas->ClipX - Page.wide * U) / 2);
	}
	else if (bNew)
	{
		/* Where the player left it. Otherwise beside the others, as long as there is room. A bar and its tool have places of their own. */
		std::vector<rvui::Box> Open;
		for (int32 i = 0; i < P.Panes.Num(); i++) if (i != Index && P.Panes[i].Box.bIsValid && P.Panes[i].At.X >= 0) Open.push_back({P.Panes[i].Box.Min.X / U, P.Panes[i].Box.Min.Y / U, P.Panes[i].Box.GetSize().X / U, P.Panes[i].Box.GetSize().Y / U});
		if (bKnown || !bFixed)
		{
			rvui::Ask Which = Pane.Ask;
			Which.taste = std::make_shared<const rvui::Taste>(GRvTaste);
			const rvui::Box Is = GRvFrames.Where(Which, {Page.wide, Page.high}, Screen, Open, true);
			Pane.At = FVector2D(Is.x, Is.y) * U;
		}
	}
	else if (Pane.Screen.wide > 0 && Pane.Box.bIsValid && P.UiDrag != Slot && (bOther || bScreen))
	{
		/* The screen or the size of the windows changed, or something wider took its place. */
		const rvui::Box Is = rvui::Inside({Pane.At.X / U, Pane.At.Y / U, Page.wide, Page.high}, Screen);
		Pane.At = FVector2D(Is.x, Is.y) * U;
	}
	Pane.Screen = Screen;
	if (bNew || (High != Pane.High && P.UiDrag != Slot)) Pane.At.Y = FMath::Max(FMath::Min(Pane.At.Y, double(Roof)), FMath::Min(Pane.At.Y, double(Floor - High)));
	Pane.High = High;
	if (Pane.bBar && !bMine) Pane.Row = High; // A question stands over it, and is soon gone: nothing moves for that.
	const FVector2D At(FMath::RoundToDouble(Pane.At.X), FMath::RoundToDouble(Pane.At.Y));
	Pane.Box = FBox2D(At, At + FVector2D(Page.wide, Page.high) * U);
	Pane.TableTop = At.Y + (Page.table_top - Page.scroll) * U; Pane.TableEnd = Page.table_bottom > Page.table_top ? At.Y + (Page.table_bottom - Page.scroll) * U : Pane.TableTop;

	/* The library gets the number of rows that fit with the next question. */
	if (Page.rows > 0 && Page.rows != Pane.Ask.count) { Pane.Ask.count = Page.rows; P.SendUi(Index); }

	DrawMesh(P, Drawn, At);

	/* Bars that are pulled along with the mouse: a value, or how far the window is scrolled. */
	const FVector2D Here((Mouse.X - At.X) / U, (Mouse.Y - At.Y) / U);
	if (bPulls)
	{
		const rvui::Hit* Hit = P.UiSlideHit >= 0 && P.UiSlideHit < int32(Page.hits.size()) ? &Page.hits[P.UiSlideHit] : nullptr;
		if (!Hit || (Hit->what != rvui::Hit::What::Slide && Hit->what != rvui::Hit::What::Pan) || Hit->id != P.UiSlideId || Hit->row != P.UiSlideRow) P.UiSlides = -1; // The window changed: another bar lies there now.
		else if (Hit->what == rvui::Hit::What::Pan) { Pane.Scroll = Page.PanTo(*Hit, Here.Y); if (!bDown) P.UiSlides = -1; }
		else if (Hit->button)
		{
			const int64 Number = Page.SlideTo(*Hit, Here.X);
			if (Number != P.UiSlideNumber) { P.UiSlideNumber = Number; rvui::Given Given; Given.number = Number; P.UiSlid = ARvPlayer::FUiAct{Hit->button->Do(Given), Slot, false}; P.UiSlid->On = rvui::WhereIs(Sheet, Hit->button, nullptr); }
			P.bUiSlidLast = !bDown;
			if (!bDown) P.UiSlides = -1;
		}
	}
	else if (bFree && !bCovered && bDown && !P.bUiHeld && Key.Hover >= 0 && Page.hits[Key.Hover].enabled)
	{
		const rvui::Hit& Hit = Page.hits[Key.Hover];
		if (Hit.what == rvui::Hit::What::Slide || Hit.what == rvui::Hit::What::Pan) { P.UiSlides = Slot; P.UiSlideHit = Key.Hover; P.UiSlideId = Hit.id; P.UiSlideRow = Hit.row; P.UiSlideNumber = Hit.what == rvui::Hit::What::Slide ? Page.SlideTo(Hit, Here.X) - 1 : 0; } // Another number than now: the next frame does it.
	}

	/* Where the mouse finds what. The last one that fits counts, as in the page. */
	auto Lies = [&](const FBox2D& Box, uint64 Row, uint64 Cell, int32 Id, bool bButton) { rvui::Spot Is; Is.row = Row; Is.cell = Cell; Is.button = Id; P.UiSpots.Add({Box, Slot, Is, bButton}); };
	P.Buttons.Add({Pane.Box, ERvAct::Ui, -1000000 - Slot});
	Lies(Pane.Box, rvui::NO_ROW, 0, 0, false);
	for (int32 i = 0; i < int32(Page.hits.size()); i++)
	{
		const rvui::Hit& Hit = Page.hits[i];
		double Top = Hit.y - (Hit.body ? Page.scroll : 0), End = Top + Hit.h;
		if (Hit.body) { Top = FMath::Max(Top, Page.top); End = FMath::Min(End, Page.bottom); }
		if (End <= Top) continue;
		const FBox2D Box(At + FVector2D(Hit.x, Top) * U, At + FVector2D(Hit.x + Hit.w, End) * U);
		int32 Value = -1000000 - Slot;                                            // The window comes to the front, and nothing else.
		ERvAct Does = ERvAct::Ui;
		if (Hit.what == rvui::Hit::What::Title) Value = -2000000 - Slot;
		else if (Hit.what == rvui::Hit::What::Pin && bFree) Value = -3000000 - Slot;
		else if (Hit.what == rvui::Hit::What::Back && bFree) Value = -4000000 - Slot;
		else if (!bFree || !Hit.enabled) {}
		else if (Hit.what == rvui::Hit::What::Give) { Does = ERvAct::UiGive; Value = Hit.give; }
		else if (Drawn.Acts[i]) { P.UiActs.push_back(*Drawn.Acts[i]); Value = int32(P.UiActs.size()) - 1; }
		else if (Hit.what == rvui::Hit::What::Button && Hit.button) { P.UiNeeds.push_back({*Hit.button, Slot}); P.UiNeedsOn.push_back(rvui::WhereIs(Sheet, Hit.button, nullptr)); Value = -int32(P.UiNeeds.size()); }
		P.Buttons.Add({Box, Does, Value});
		if (Hit.spot) Lies(Box, Hit.row, Hit.cell, Hit.id, Hit.what == rvui::Hit::What::Button || Hit.what == rvui::Hit::What::Slide);
	}
	if (Key.Hover >= 0 && Key.Hover < int32(Page.hits.size()) && !Page.hits[Key.Hover].tip.empty()) TipFor(RvAsIs(Words(Page.hits[Key.Hover].tip))); // The page said it in the language of the player already.

	/* The corner at the right below: pull it, and the window becomes wider, narrower or lower. */
	if (!bFixed)
	{
		const FBox2D Corner(Pane.Box.Max - FVector2D(18, 18) * U, Pane.Box.Max);
		const bool bOver = bFree && !bCovered && Corner.IsInside(Mouse) && P.UiDrag < 0 && P.UiSlides < 0;
		if (bOver && bDown && !P.bUiHeld) { P.UiSizes = Slot; P.UiGrip = Pane.Box.Max - Mouse; P.UiWas = Pane.Box.Max; }
		if (P.UiSizes == Slot)
		{
			const FVector2D Size = (Mouse + P.UiGrip - At) / U;
			const bool bMoved = FVector2D::Distance(Mouse + P.UiGrip, P.UiWas) > 3;
			if (bMoved || Pane.Size.wide > 0) Pane.Size = rvui::Fitting({Size.X, Size.Y}, Usual, Screen);
			if (!bDown) { P.UiSizes = -1; if (bMoved) P.KeepFrame(Index, Screen, U); }
		}
		/* Three short lines, as if one could take hold of it. */
		const FLinearColor Is = bOver || P.UiSizes == Slot ? GRvInks.Gold : GRvInks.Line;
		for (int32 k = 0; k < 3; k++) for (int32 i = 0; i <= k; i++) DrawRect(Is, Pane.Box.Max.X - (6 + 4 * i) * U, Pane.Box.Max.Y - (6 + 4 * (2 - k)) * U, 2 * U, 2 * U);
		P.Buttons.Add({Corner, ERvAct::Ui, -1000000 - Slot});
		if (bOver) TipFor(TEXT("Pull here to change the size of the window"));
	}
	return true;
}

/* ---------------------------------------------------------------- Small things of the game itself */

void ARvHud::PaperBox(float X, float Y, float W, float H, int32 Skin, bool bBad)
{
	if (!Look) return;
	const double U = Look->Unit;
	rvui::Page Page;
	const rvui::PageLook Like;
	rvui::Pen Pen(Page, Like, Look->Atlas);
	Pen.Skin(rv::art::Skin(Skin), 0, 0, W / U, H / U);
	if (bBad) Pen.Rule(2, 6, 4, FMath::Max(2.0, H / U - 12), rvui::Ink::Bad); // Red words are not enough for everybody: a stripe at the side says it too.
	DrawSmall(Page, X, Y);
}

/** Texts of the game's own panels: white letters from the atlas, in the colour that is asked for and in the language of the player. */
void ARvHud::WriteText(const FString& Text, const FLinearColor& Colour, float X, float Y, UFont*, float Scale)
{
	const FString Shown = RvBare(Text);
	if (!Look || Shown.IsEmpty()) return;
	rvui::Page Page;
	rvui::Element One;
	One.kind = rvui::Element::Kind::Text;
	One.text = TCHAR_TO_UTF8(*Shown);
	One.h = LETTERS * Scale / Look->Unit;
	One.ink = rvui::Ink::Exact; One.rgb = 0xFFFFFF;
	Page.items.push_back(std::move(One));
	DrawSmall(Page, X, Y + 8.5f * Scale, Colour);
}
void ARvHud::GetTextSize(const FString& Text, float& W, float& H, UFont*, float Scale) const
{
	const FString Shown = RvBare(Text);
	H = 17 * Scale;
	W = Look && !Shown.IsEmpty() ? float(Look->Atlas.Wide(TCHAR_TO_UTF8(*Shown), LETTERS * Scale / Look->Unit, false) * Look->Unit) : 0;
}

/** The clay below a button of the game itself. Ink: the colour for its text. */
void ARvHud::ClayButton(const FBox2D& Box, bool bOn, bool bCan, bool bOver, FLinearColor& Ink)
{
	using rv::art::Skin;
	const bool bDown = bOver && GetOwningPlayerController()->IsInputKeyDown(EKeys::LeftMouseButton);
	PaperBox(Box.Min.X, Box.Min.Y, Box.GetSize().X, Box.GetSize().Y, int32(!bCan ? Skin::ButtonOff : bOn ? Skin::ButtonOn : bDown ? Skin::ButtonDown : bOver ? Skin::ButtonOver : Skin::Button));
	Ink = Look ? Linear(Look->Atlas.ColourOf(!bCan ? rvui::Ink::Soft : bOn ? rvui::Ink::OnAmber : rvui::Ink::Ink)) : GRvInks.Ink;
}

bool ARvHud::MouseAt(float& X, float& Y)
{
	if (const ARvPlayer* P = Cast<ARvPlayer>(GetOwningPawn()); P && P->HeldAt)
	{
		const FVector Q = Project(FVector(*P->HeldAt, P->World->Surface(P->HeldAt->X, P->HeldAt->Y)) * 100);
		X = float(Q.X); Y = float(Q.Y);
		return Q.Z > 0;
	}
	return GetOwningPlayerController()->GetMousePosition(X, Y);
}

void ARvHud::DrawWordsAtMouse(const rvui::Page& Page, float Dx, float Dy)
{
	float Mx = -1, My = -1;
	if (!Look || Page.items.empty() || !MouseAt(Mx, My)) return;
	const float W = Page.wide * Look->Unit, H = Page.high * Look->Unit;
	/* At the right below the mouse, or at another side where there is no room. */
	const float Left = FMath::Max(0.f, Mx - W - Dx * 0.6f), Up = FMath::Max(0.f, My - H - Dy * 0.6f);
	float X = Mx + Dx + W > Canvas->ClipX ? Left : Mx + Dx, Y = My + Dy + H > Canvas->ClipY ? Up : My + Dy;
	/* Windows are drawn over what belongs to the land. */
	if (const ARvPlayer* P = Cast<ARvPlayer>(GetOwningPawn()); P)
	{
		/* What a window says about itself lies over it, as the mouse does. */
		const bool bWithin = P->Panes.ContainsByPredicate([&](const ARvPlayer::FPane& Pane) { return Pane.Box.bIsValid && Pane.Box.IsInside(FVector2D(Mx, My)); });
		auto Free = [&](float Ax, float Ay) { return bWithin || (!(HandyBox.bIsValid && HandyBox.Intersect(FBox2D(FVector2D(Ax, Ay), FVector2D(Ax + W, Ay + H)))) && !P->Panes.ContainsByPredicate([&](const ARvPlayer::FPane& Pane) { return Pane.Box.bIsValid && Pane.Box.Intersect(FBox2D(FVector2D(Ax, Ay), FVector2D(Ax + W, Ay + H))); })); };
		for (const FVector2f& Side : {FVector2f(X, Y), FVector2f(Left, Y), FVector2f(X, Up), FVector2f(Left, Up)}) if (Free(Side.X, Side.Y)) { X = Side.X; Y = Side.Y; break; }
	}
	DrawSmall(Page, X, Y);
}

/* The newspaper. The old ones have brown paper and engravings, then come grey pictures, and colours at last: which one it is stands in rv::EraOf. The picture
 * is the place from the air, the manager of the company, or the kind of vehicle. The words come from rv/paper.h. */
#include "RvPaper.h"
#include "RvNear.h"
#include "Engine/Texture2D.h"
#include "RvWorld.h"
#include "rvart/icon.h"
#include "rvui/notes.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/TextureRenderTarget2D.h"
#include "GameFramework/PlayerController.h"

using namespace rv;
int32 RvIconNumber(const char* Name);

namespace
{
	constexpr int32 PRESS_WIDE = 840, PRESS_HIGH = 400; ///< Points of the picture of a place.
	constexpr int32 PRESS_SHOTS = 14;                   ///< So many pictures after each other: the first ones are too dark or too light, and have rough edges.
	FString PressText(const std::string& Text) { return FString(UTF8_TO_TCHAR(Text.c_str())); }
	bool HasPress() { static const bool bOn = RvHas(TEXT("Press")); return bOn && RvHas(TEXT("Eyes")); } ///< -RvNoPress: no pictures of places.
}

/** A photo as it was made in its time. How: 0 in colour, 1 grey, 2 brown. */
void RvFade(FPostProcessSettings& S, int32 How)
{
	const bool bOld = How > 0, bOldest = How > 1;
	S.bOverride_ColorSaturation = S.bOverride_ColorContrast = S.bOverride_ColorGain = bOld;
	S.ColorSaturation = FVector4(0, 0, 0, 1);
	S.ColorContrast = bOldest ? FVector4(1.35, 1.35, 1.35, 1) : FVector4(1.15, 1.15, 1.15, 1);
	S.ColorGain = bOldest ? FVector4(1.05, 0.9, 0.66, 1) : FVector4(1, 1, 1, 1);
}

void ARvPlayer::OpenPage()
{
	Shown = FPress();
	bPageNew = false;
	if (!Paper) return;
	World->WithWorld([this](const rv::World& W) { Shown.Is = rvui::PressOf(W, *Paper); });
	if (!HasPress()) Shown.Is.land = false;
	if (!Shown.Is.land) return;
	/* From another side each time, high enough to see over the houses and hills between. */
	const FVector2D Place = FVector2D(Paper->x, Paper->y) / 1000;
	const double Turn = Paper->news * 2.4, Far = 250;
	const FVector2D From = Place + FVector2D(FMath::Cos(Turn), FMath::Sin(Turn)) * Far;
	const double Ground = World->Surface(Place.X, Place.Y), Middle = World->Surface((Place.X + From.X) / 2, (Place.Y + From.Y) / 2);
	Shown.At = FVector(Place, Ground + 12);
	Shown.Eye = FVector(From, FMath::Max3(Ground + 125, World->Surface(From.X, From.Y) + 50, Middle + 70));
}

/** The land there may have to be made first. Until then the page has an empty frame. */
void ARvPlayer::MovePress(float Delta)
{
	if (!Paper || !Shown.Is.land || Shown.Taken >= PRESS_SHOTS) return;
	World->MoreEyes.Add(Shown.Eye);
	Shown.Frames++; Shown.Waited += Delta;
	if (!Shown.Taken && !(Shown.Frames > 8 && World->IsComplete()) && Shown.Waited < 3) return;
	USceneCaptureComponent2D* C = LensFor(RV_PANES + 1, PRESS_WIDE, PRESS_HIGH);
	if (!Shown.Taken)
	{
		C->FOVAngle = 48;
		C->MaxViewDistanceOverride = 600000;
		C->bCameraCutThisFrame = true;
		C->SetWorldLocationAndRotation(Shown.Eye * 100, (Shown.At - Shown.Eye).Rotation());
		RvFade(C->PostProcessSettings, Paper->era == PaperEra::Engraved ? 2 : Paper->era == PaperEra::BlackAndWhite ? 1 : 0);
	}
	else C->bCameraCutThisFrame = false;
	C->CaptureSceneDeferred();
	Shown.Taken++;
}

/** A page of the newspaper: at the right, or as near to it as no window stands. It goes away by itself. It is asked before the windows are drawn and after them, because it goes behind them when nothing is free. */
void ARvHud::DrawPaper(ARvPlayer& P, float S, bool bBehind)
{
	const double Now = FPlatformTime::Seconds();
	if (!P.Paper)
	{
		P.Paper = P.World->NextPage();
		if (P.Paper) { P.PaperUntil = Now + FMath::Max(6.0, P.Paper->seconds); P.bPageNew = true; }
	}
	if (!P.Paper || P.bPageNew || (!bBehind && P.bPaperBehind)) return; // Its picture is looked up first, outside the drawing.
	if (Now > P.PaperUntil) { P.Paper.reset(); return; }
	UFont* Font = GEngine->GetMediumFont();
	const PaperEra Era = P.Paper->era;
	const FLinearColor Print = Era == PaperEra::Engraved ? FLinearColor(0.075f, 0.045f, 0.022f) : FLinearColor(0.03f, 0.03f, 0.03f);
	const FLinearColor Sheet = Era == PaperEra::Engraved ? FLinearColor(0.74f, 0.62f, 0.42f) : Era == PaperEra::BlackAndWhite ? FLinearColor(0.76f, 0.75f, 0.70f) : FLinearColor(0.86f, 0.84f, 0.78f);
	const FLinearColor Frame = FLinearColor(Sheet.R * 0.72f, Sheet.G * 0.72f, Sheet.B * 0.72f);
	const rvui::PressPicture& Is = P.Shown.Is;
	const bool bNews = Is.face || Is.land || !Is.name.empty(); // Without any of these the words are enough.
	const float W = 460 * S, Right = Canvas->ClipX - W - 14 * S, Pw = W - 40 * S, Ph = !bNews ? 0 : Is.land ? Pw * PRESS_HIGH / PRESS_WIDE : 150 * S;
	const TArray<FString> Head = Wrap(RvOwn(PressText(P.Paper->headline)), W - 40 * S, Font, 1.6f * S), Lines = Wrap(RvOwn(PressText(P.Paper->text)), W - 40 * S, Font, 1.05f * S);
	const float High = (128 + Head.Num() * 31 + Lines.Num() * 22) * S + (bNews ? Ph + (Is.name.empty() ? 12 : 32) * S : 0);
	if (bBehind)
	{
		if (P.UiDrag < 0) // While a window is pulled, the page does not jump away below it.
		{
			std::vector<rvui::Box> Open;
			for (const ARvPlayer::FPane& Is : P.Panes) if (Is.Box.bIsValid) Open.push_back({Is.Box.Min.X, Is.Box.Min.Y, Is.Box.GetSize().X, Is.Box.GetSize().Y});
			const rvui::Box Best{Right, FMath::Max(60.0 * S, Canvas->ClipY - 130.0 * S - High - RowHigh(P, S, Right, Right + W)), W, High};
			const auto Place = rvui::Beside(Best, {Canvas->ClipX, Canvas->ClipY, 60.0 * S, 130.0 * S}, Open, 12.0 * S);
			P.bPaperBehind = !Place;
			P.PaperAt = Place ? FVector2D(Place->x, Place->y) : FVector2D(Best.x, Best.y);
		}
		if (!P.bPaperBehind) return;
	}
	const float X = P.PaperAt.X;
	float Y = P.PaperAt.Y;
	auto Middle = [&](const FString& T, float Size, const FLinearColor& Colour) { float Tw = 0, Th = 0; GetTextSize(T, Tw, Th, Font, Size * S); WriteText(T, Colour, X + (W - Tw) / 2, Y, Font, Size * S); };
	DrawRect(FLinearColor(0, 0, 0, 0.4f), X + 5 * S, Y + 5 * S, W, High);
	DrawRect(Sheet, X, Y, W, High);
	if (Era == PaperEra::Colour) DrawRect(FLinearColor(0.42f, 0.035f, 0.025f), X, Y, W, 42 * S); // The name on a red band.
	Y += 10 * S;
	Middle(RvAsIs(PressText(P.Paper->paper)), 1.5f, Era == PaperEra::Colour ? FLinearColor(1, 0.97f, 0.9f) : Print);
	Y += 32 * S;
	if (Era != PaperEra::Colour) DrawRect(Print, X + 16 * S, Y, W - 32 * S, 2 * S);
	if (Era == PaperEra::Engraved) DrawRect(Print, X + 16 * S, Y - 3 * S, W - 32 * S, 1 * S); // A double line, as they had then.
	Y += 4 * S;
	Middle(RvOwn(PressText(P.Paper->date)), 0.9f, Print);
	Y += 20 * S;
	DrawRect(Print, X + 16 * S, Y, W - 32 * S, 1 * S);
	Y += 10 * S;
	for (const FString& L : Head) { Middle(L, 1.6f, Print); Y += 31 * S; }
	if (bNews)
	{
		const float Px = X + 20 * S, Py = Y + 2 * S;
		if (Is.land)
		{
			DrawRect(Frame, Px, Py, Pw, Ph);
			if (P.Shown.Taken >= PRESS_SHOTS / 2 && P.Films.IsValidIndex(RV_PANES + 1) && P.Films[RV_PANES + 1]) DrawTexture(P.Films[RV_PANES + 1], Px, Py, Pw, Ph, 0, 0, 1, 1, FLinearColor::White, BLEND_Opaque);
			/* Lines, as if somebody had cut it into wood or copper. */
			if (Era == PaperEra::Engraved) for (float Line = 0; Line < Ph; Line += 4 * S) DrawRect(FLinearColor(Sheet.R, Sheet.G, Sheet.B, 0.22f), Px, Py + Line, Pw, FMath::Max(1.f, 1.5f * S));
		}
		else
		{
			const float Wide = Is.face ? Ph / 1.25f : Ph, Left = X + (W - Wide) / 2;
			DrawRect(Frame, Left, Py, Wide, Ph);
			if (Is.face)
			{
				if (UTexture2D* Picture = FacePicture(*Is.face, false, int32(Era))) DrawTexture(Picture, Left, Py, Wide, Ph, 0, 0, 1, 1, FLinearColor::White, BLEND_Opaque);
			}
			else Icon(FMath::Max(0, RvIconNumber(Is.icon)), Left + Ph * 0.1f, Py + Ph * 0.1f, Ph * 0.8f, 1, true);
			DrawRect(Print, Left, Py, Wide, 1 * S); DrawRect(Print, Left, Py + Ph - 1 * S, Wide, 1 * S);
			DrawRect(Print, Left, Py, 1 * S, Ph); DrawRect(Print, Left + Wide - 1 * S, Py, 1 * S, Ph);
		}
		Y += Ph + 6 * S;
		if (!Is.name.empty()) { Middle(RvAsIs(PressText(Is.name)), 0.85f, Print); Y += 20 * S; }
		Y += 6 * S;
	}
	for (const FString& L : Lines) { WriteText(L, Print, X + 20 * S, Y, Font, 1.05f * S); Y += 22 * S; }
	Y += 9 * S;
	float Bx = X + 20 * S;
	if (P.Paper->has_place) Button(P, TEXT("Show"), Bx, Y, S, ERvAct::PagePlace, 0, true, true);
	Button(P, TEXT("Close"), Bx, Y, S, ERvAct::ClosePage, 0, true, true);
}

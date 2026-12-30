/* What the tools of the game itself tell beside the mouse, the track that trains have claimed, and money that floats up. The words come from the library Ui: see Docs/tools.md, "Help for the tools that the game has" and "Measurements".
 * A tool of the library in the hand (bHand) is drawn elsewhere. DrawTip and DrawMark take the same rvui::Preview and rvui::Mark, so one drawing can serve both. */
#include "RvPlayer.h"
#include "RvWorld.h"
#include "rvui/measure.h"
#include "rvui/style.h"
#include "rvui/tools.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerController.h"

namespace {
	const FLinearColor TipBack(0.02f, 0.03f, 0.03f, 0.9f), TipInk(0.93f, 0.9f, 0.82f), TipDim(0.93f, 0.9f, 0.82f, 0.65f), TipGold(1, 0.68f, 0.25f), TipBad(1, 0.34f, 0.24f), TipGood(0.45f, 0.85f, 0.4f);
	constexpr double FLOATS_FOR = 2.6; // Seconds that an amount is seen.
	FString TipWords(const std::string& Text) { return FString(UTF8_TO_TCHAR(Text.c_str())); }
	FLinearColor TipColour(rvui::Tone Tone, uint8 Company)
	{
		switch (Tone)
		{
			case rvui::Tone::Dim: return TipDim;
			case rvui::Tone::Title: case rvui::Tone::Warning: return TipGold;
			case rvui::Tone::Good: return TipGood;
			case rvui::Tone::Bad: return TipBad;
			case rvui::Tone::Company: return RvPaintColour(Company);
			default: return TipInk;
		}
	}
}

/** Asks the rules a few times in a second. Nothing here changes the world. */
void ARvPlayer::UpdateTips(float Delta)
{
	TipWait += Delta; ClaimWait += Delta; TillWait += Delta;

	/* Beside the mouse. */
	const bool bLine = (Tool == RvDrawRoad || Tool == RvDrawTrack) && bChain, bBrush = Tool >= RvRaise && Tool <= RvFlatten, bTake = Tool == RvRemove;
	if (HasHand() || !bHasPoint || !(bLine || bBrush || bTake)) { Tip = {}; TipWait = 1; }
	else if (TipWait >= 0.1)
	{
		if (bLine)
		{
			const rv::Plan* Plan = World->Plan();
			Tip = Plan && Plan->line.size() > 1 ? rvui::TipOf(*Plan, &GRvTaste) : rvui::Preview{};
			TipWait = 0;
		}
		else if (bBrush)
		{
			static const char* const Names[] = {"Raise", "Lower", "Smooth", "Flatten"};
			Tip = {};
			Tip.shown = Tip.ok = true;
			Tip.what = Names[Tool - RvRaise];
			Tip.facts = rvui::AtBrush(World->Land(), {Point.X, Point.Y}, Radius).Rows();
			rvui::Dress(GRvTaste.style, Tip);
			TipWait = 0;
		}
		else if (World->Glance([this](const rv::World& W) {
			rvui::Ask Ask;
			Ask.company = 1; Ask.player = 1;
			Ask.taste = std::make_shared<const rvui::Taste>(GRvTaste);
			Tip = rvui::Removal(W, Ask, {TipAt.X, TipAt.Y});
		}, TipWait > 0.4)) TipWait = 0;
	}

	/* The track that the own trains have claimed, while a signal is in the hand. */
	if (Tool != RvSignal && !(HasHand() && (Bench.hand ? *Bench.hand : Hand).ask.window == rvui::Window::PlaceSignals)) { Claims.clear(); ClaimWait = 1; }
	else if (ClaimWait >= 0.3)
	{
		const double Far = FMath::Clamp(Distance * 1.2, 300.0, 3000.0);
		if (World->Glance([&](const rv::World& W) { Claims = rvui::Claimed(W, 1, {Focus.X - Far, Focus.Y - Far}, {Focus.X + Far, Focus.Y + Far}); }, ClaimWait > 0.8)) ClaimWait = 0;
	}

	/* Money that a vehicle has just earned. */
	for (int32 i = Floats.Num() - 1; i >= 0; i--) if ((Floats[i].Age += Delta) > FLOATS_FOR) Floats.RemoveAt(i);
	if (!GRvTaste.tags[size_t(rvui::Tag::Money)]) { Till = {}; Floats.Reset(); }
	else if (TillWait >= 0.3)
	{
		if (World->Glance([this](const rv::World& W) {
			if (W.tick < TillTick) { Till = {}; Floats.Reset(); } // Another game was loaded.
			TillTick = W.tick;
			for (rvui::Amount& Each : Till.Ring(W, 1)) if (Floats.Num() < 60) { Each.text = rvui::Written(GRvTaste.style, Each.text); Floats.Add({Each, 0}); }
		}, TillWait > 1)) TillWait = 0;
	}
}

/** One mark over the land, drawn on the screen. */
void ARvHud::DrawMark(const ARvPlayer& P, const rvui::Mark& Mark, float S)
{
	if (Mark.points.empty()) return;
	const FLinearColor Ink = TipColour(Mark.tone, Mark.company);
	auto Place = [&](const rv::Vec3& At) { return Project(FVector(At.x, At.y, (Mark.hangs ? At.z : P.World->Surface(At.x, At.y)) + 0.6) * 100); };
	if (Mark.shape == rvui::Mark::Shape::Circle) { const rv::Vec3& M = Mark.points[0]; Ring(P, FVector(M.x, M.y, M.z), Mark.wide, Ink, 3 * S, !Mark.hangs); return; }
	if (Mark.shape == rvui::Mark::Shape::Spot)
	{
		const FVector Q = Place(Mark.points[0]);
		if (Q.Z > 0 && !Mark.text.empty()) DrawText(TipWords(Mark.text), Ink, Q.X + 12 * S, Q.Y - 8 * S, GEngine->GetMediumFont(), S);
		if (Q.Z > 0) DrawRect(Ink, Q.X - 4 * S, Q.Y - 4 * S, 8 * S, 8 * S);
		return;
	}
	const bool bArea = Mark.shape == rvui::Mark::Shape::Area;
	const int32 Count = int32(Mark.points.size());
	FVector Before = Place(Mark.points[0]);
	double Way = 60 * S; // On the screen, since the last arrow.
	for (int32 i = 1; i < Count + (bArea ? 1 : 0); i++)
	{
		const FVector Now = Place(Mark.points[i % Count]);
		if (Before.Z <= 0 || Now.Z <= 0) { Before = Now; continue; }
		const FVector2D A(Before.X, Before.Y), B(Now.X, Now.Y);
		const double Long = FVector2D::Distance(A, B);
		if (Long < 3 && i + 1 < Count) continue; // Far away many points fall on one place.
		AHUD::DrawLine(A.X, A.Y, B.X, B.Y, Ink, 4 * S);
		Way += Long;
		if (Mark.arrows && Way > 70 * S && Long > 0.5)
		{
			Way = 0;
			const FVector2D D = (B - A) / Long, Side(-D.Y, D.X), Back = B - D * 9 * S;
			AHUD::DrawLine(B.X, B.Y, Back.X + Side.X * 6 * S, Back.Y + Side.Y * 6 * S, Ink, 3 * S);
			AHUD::DrawLine(B.X, B.Y, Back.X - Side.X * 6 * S, Back.Y - Side.Y * 6 * S, Ink, 3 * S);
		}
		Before = Now;
	}
}

/** What lies over the land, and so below all windows. */
void ARvHud::DrawFloats(const ARvPlayer& P, float S)
{
	for (const rvui::Mark& Mark : P.Claims) DrawMark(P, Mark, S);
	UFont* Font = GEngine->GetMediumFont();
	for (const ARvPlayer::FFloat& Each : P.Floats)
	{
		const FVector At(Each.Amount.p.x, Each.Amount.p.y, Each.Amount.p.z + 6);
		if (FVector::Dist(At, P.World->ViewPoint) > 3000) continue;
		const FVector Q = Project(At * 100);
		if (Q.Z <= 0) continue;
		const float Part = float(Each.Age / FLOATS_FOR), Alpha = FMath::Clamp((1 - Part) * 2.5f, 0.f, 1.f), Y = Q.Y - (14 + 44 * Part) * S;
		const FString Text = TipWords(Each.Amount.text);
		float Tw = 0, Th = 0;
		GetTextSize(Text, Tw, Th, Font, 1.1f * S);
		DrawText(Text, FLinearColor(0, 0, 0, 0.7f * Alpha), Q.X - Tw / 2 + 1.5f * S, Y + 1.5f * S, Font, 1.1f * S);
		DrawText(Text, TipGood.CopyWithNewOpacity(Alpha), Q.X - Tw / 2, Y, Font, 1.1f * S);
	}
}

/** The words beside the mouse: what it is, the price, the measurements, and why not. */
void ARvHud::DrawTip(const rvui::Preview& Tip, float S)
{
	float Mx = 0, My = 0;
	if (!Tip.shown || !GetOwningPlayerController()->GetMousePosition(Mx, My)) return;
	UFont* Font = GEngine->GetMediumFont();
	const rvui::Part Panel = Tip.Panel();
	auto Wide = [&](const FString& Text, float Size = 1) { float Tw = 0, Th = 0; GetTextSize(Text, Tw, Th, Font, Size * S); return Tw; };
	struct FLine { FString Name; TArray<FString> Texts; FLinearColor Ink; };
	TArray<FLine> Lines;
	float Names = 0, Texts = 0;
	for (const rvui::Row& Row : Panel.rows)
	{
		if (Row.cells.size() < 2) continue;
		FLine Line;
		Line.Name = TipWords(Row.cells[0].text);
		Line.Texts = Wrap(TipWords(Row.cells[1].text), 330 * S, Font, S);
		Line.Ink = TipColour(Row.cells[1].tone, Row.cells[1].company);
		if (!Line.Name.IsEmpty()) Names = FMath::Max(Names, Wide(Line.Name) + 14 * S);
		Lines.Add(Line);
	}
	const FString Title = TipWords(Panel.title);
	float High = Title.IsEmpty() ? 12 * S : 38 * S, W = Wide(Title, 1.1f);
	for (const FLine& Line : Lines)
	{
		High += FMath::Max(1, Line.Texts.Num()) * 20 * S;
		for (const FString& Text : Line.Texts) Texts = FMath::Max(Texts, Wide(Text) + (Line.Name.IsEmpty() ? 0 : Names));
	}
	W = FMath::Max(W, Texts) + 20 * S;
	/* At the right below the mouse, or at another side where there is no room. */
	const float X = Mx + 24 * S + W > Canvas->ClipX ? FMath::Max(0.f, Mx - W - 14 * S) : Mx + 24 * S;
	float Y = My + 22 * S + High > Canvas->ClipY - 100 * S ? FMath::Max(0.f, My - High - 12 * S) : My + 22 * S;
	DrawRect(Tip.problem.empty() ? TipBack : FLinearColor(0.16f, 0.02f, 0.012f, 0.9f), X, Y, W, High);
	Y += 6 * S;
	if (!Title.IsEmpty()) { DrawText(Title, TipGold, X + 10 * S, Y, Font, 1.1f * S); Y += 26 * S; }
	for (const FLine& Line : Lines)
	{
		const float From = X + 10 * S + (Line.Name.IsEmpty() ? 0 : Names);
		if (!Line.Name.IsEmpty()) DrawText(Line.Name, TipDim, X + 10 * S, Y, Font, S);
		for (const FString& Text : Line.Texts) { DrawText(Text, Line.Ink, From, Y, Font, S); Y += 20 * S; }
		if (Line.Texts.IsEmpty()) Y += 20 * S;
	}
}

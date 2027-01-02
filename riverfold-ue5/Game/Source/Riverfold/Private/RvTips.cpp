/* What the tools of the game itself tell beside the mouse, the track that trains have claimed, and money that floats up. The words come from the library Ui: see Docs/tools.md, "Help for the tools that the game has" and "Measurements".
 * All of it goes through DrawMark and DrawTip in RvSheets.cpp, which also draw what a tool of the library in the hand would do. */
#include "RvPaper.h"
#include "RvNear.h"
#include "RvWorld.h"
#include "rvui/lessons.h"
#include "rvui/measure.h"
#include "rvui/style.h"
#include "rvui/tools.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerController.h"

namespace {
	const FLinearColor TipGood(0.45f, 0.85f, 0.4f); // Over the land.
	constexpr double FULL_SEEN = 900; // Metres.
	constexpr double FLOATS_FOR = 2.6; // Seconds that an amount is seen.
	FString TipWords(const std::string& Text) { return FString(UTF8_TO_TCHAR(Text.c_str())); }
}

/** Asks the rules a few times in a second. Nothing here changes the world. */
void ARvPlayer::UpdateTips(float Delta)
{
	static const bool bOn = RvHas(TEXT("Tips"));
	if (!bOn) return;
	TipWait += Delta; ClaimWait += Delta; TillWait += Delta; FillWait += Delta;
	UpdateFirst(Delta);

	/* Beside the mouse. */
	const bool bLine = (Tool == RvDrawRoad || Tool == RvDrawTrack) && bChain, bBrush = Tool >= RvRaise && Tool <= RvFlatten, bTake = Tool == RvRemove;
	/* Who would drive over it: another one after each purchase. */
	RideWait += Delta;
	if (!bLine) RideOf = -1;
	else if ((RideOf != int32(Tool) + 256 * int32(RailSort) || RideWait > 5) && World->Glance([this](const rv::World& W) { Ride = rvui::RidingOn(W, RvMe(), Tool == RvDrawTrack ? rv::Kind::Track : rv::Kind::Road, RailSort); }, RideWait > 1)) { RideOf = int32(Tool) + 256 * int32(RailSort); RideWait = 0; }
	if (HasHand() || !bHasPoint || !(bLine || bBrush || bTake)) { Tip = {}; TipWait = 1; }
	else if (TipWait >= 0.1)
	{
		if (bLine)
		{
			const rv::Plan* Plan = World->Plan();
			Tip = Plan && Plan->line.size() > 1 ? rvui::TipOf(*Plan, &GRvTaste, &Ride, &World->Now().Purse) : rvui::Preview{};
			if (Tip.shown) if (const rvui::Preview* View = World->PlanView()) { Tip.facts.insert(Tip.facts.end(), View->facts.begin(), View->facts.end()); Tip.marks.insert(Tip.marks.end(), View->marks.begin(), View->marks.end()); }
			TipWait = 0;
		}
		else if (bBrush)
		{
			static const char* const Names[] = {"Raise", "Lower", "Smooth", "Flatten"};
			Tip = {};
			Tip.shown = Tip.ok = true;
			Tip.what = Names[Tool - RvRaise];
			if (StrokeCost) Tip.cost = StrokeCost;
			Tip.facts = rvui::AtBrush(World->Land(), {Point.X, Point.Y}, Radius).Rows();
			rvui::Dress(GRvTaste, Tip);
			TipWait = 0;
		}
		else if (World->Glance([this](const rv::World& W) {
			rvui::Ask Ask;
			Ask.company = RvMe(); Ask.player = RvSeat();
			Ask.taste = std::make_shared<const rvui::Taste>(GRvTaste);
			Tip = rvui::Removal(W, Ask, {TipAt.X, TipAt.Y});
		}, TipWait > 0.4)) TipWait = 0;
	}

	/* The track that the own trains have claimed, while a signal is in the hand. */
	if (Tool != RvSignal && InHand() != rvui::Window::PlaceSignals) { Claims.clear(); ClaimWait = 1; }
	else if (ClaimWait >= 0.3)
	{
		const double Far = FMath::Clamp(Distance * 1.2, 300.0, 3000.0);
		if (World->Glance([&](const rv::World& W) { Claims = rvui::Claimed(W, RvMe(), {Focus.X - Far, Focus.Y - Far}, {Focus.X + Far, Focus.Y + Far}); }, ClaimWait > 0.8)) ClaimWait = 0;
	}

	/* Money that a vehicle has just earned. */
	for (int32 i = Floats.Num() - 1; i >= 0; i--) if ((Floats[i].Age += Delta) > FLOATS_FOR) Floats.RemoveAt(i);
	if (!GRvTaste.tags[size_t(rvui::Tag::Money)]) { Till = {}; Floats.Reset(); }
	else if (TillWait >= 0.3)
	{
		if (World->Glance([this](const rv::World& W) {
			if (W.tick < TillTick) { Till = {}; Floats.Reset(); } // Another game was loaded.
			TillTick = W.tick;
			for (rvui::Amount& Each : Till.Ring(W, RvMe())) if (Floats.Num() < 60) { Each.text = rvui::Written(GRvTaste, Each.text); Floats.Add({Each, 0}); }
		}, TillWait > 1)) TillWait = 0;
	}

	/* How full a vehicle is while it stands at a stop. From far away nobody could read it. */
	if (!GRvTaste.tags[size_t(rvui::Tag::Loading)] || Distance > FULL_SEEN * 1.5) Filled.clear();
	else if (FillWait >= 0.3)
	{
		if (World->Glance([this](const rv::World& W) { Filled = rvui::Filling(W, RvMe(), {Focus.X - FULL_SEEN, Focus.Y - FULL_SEEN}, {Focus.X + FULL_SEEN, Focus.Y + FULL_SEEN}); }, FillWait > 1)) FillWait = 0;
	}
}

/** What a new player does next. It asks the rules four times in a second, and only until the first line of the player earns money. */
void ARvPlayer::UpdateFirst(float Delta)
{
	HelpAtFor -= Delta;
	static const bool bOn = RvHas(TEXT("FirstLine"));
	if (First.lesson == rvui::Lesson::None && !World->IsGone() && World->Now().Map && (First.lesson = World->Loop().Teaching()) != rvui::Lesson::None) // Each world has a player of its own, so this is once.
	{
		const rvui::Course& Course = rvui::CourseOf(First.lesson);
		Focus = WantedFocus = FVector(Course.at.x, Course.at.y, 0);
		Distance = WantedDistance = Course.far;
	}
	const bool bLesson = First.lesson != rvui::Lesson::None;
	if (!bOn || !(GRvTaste.first_line || bLesson) || (bTest && !TestsLines() && !bHelpInTest) || !World->Now().Map || World->IsGone() || World->Evening->Now.bMenu) { Step = {}; StepWait = 1; StepShown = 0; return; }
	if (Step.done && bLesson && !(GRvTaste.lessons >> int32(First.lesson) & 1)) { GRvTaste.lessons |= 1 << int32(First.lesson); RvKeepLoud(true); } // Its card gets a tick.
	if (Step.done && (StepShown += Delta) > rvui::FirstLine::STAYS) { StopHelp(); return; }
	if ((StepWait += Delta) < 0.25) return;
	if (World->Glance([this](const rv::World& W) {
		std::vector<rvui::Ask> Open;
		for (const FPane& P : Panes) if (!P.bTool) Open.push_back(P.Ask);
		Step = First.Look(W, Who(), Bench.hand ? &*Bench.hand : bHand ? &Hand : nullptr, Open);
	}, StepWait > 1)) StepWait = 0;
}

/** The other button of the strip: to the light on the land, or to the next lesson. */
void ARvPlayer::MoreHelp()
{
	if (Step.at) GoTo(FVector2D(Step.at->x, Step.at->y), 500);
	else ShowUi(rvui::Window::Lessons);
}

/** The player closed the strip, or needs it no more. "Your choices" has a switch that brings it back. */
void ARvPlayer::StopHelp()
{
	Step = {}; StepShown = 0;
	if (First.lesson != rvui::Lesson::None) { First.over = true; return; }
	GRvTaste.first_line = false;
	RvKeepLoud(true);
}

int32 ARvPlayer::ButtonFor(const std::function<bool(const rvui::Act&)>& Press, int32& Option) const
{
	Option = -1;
	if (!Press) return -1; // An empty std::function throws, and that ends the game without a message.
	for (int32 i = Buttons.Num() - 1; i >= 0; i--)
	{
		const FRvButton& B = Buttons[i];
		if (B.Act != ERvAct::Ui) continue;
		if (B.Value >= 0 && B.Value < int32(UiActs.size()) && Press(UiActs[B.Value].Act)) return i;
		const int32 Need = -B.Value - 1;
		if (B.Value >= 0 || Need >= int32(UiNeeds.size())) continue;
		const rvui::Button& Asks = UiNeeds[Need].first;
		if (Asks.input.need != rvui::Need::Pick) continue;
		for (size_t o = 0; o < Asks.input.options.size(); o++) if (Asks.input.options[o].enabled)
		{
			rvui::Given Given;
			Given.number = Asks.input.options[o].value;
			if (Press(Asks.Do(Given))) { Option = int32(o); return i; }
		}
	}
	return -1;
}

/** Above the build bars, and below all windows. */
void ARvHud::DrawFirst(ARvPlayer& P, float S)
{
	if (P.Step.text.empty() || !Look) return;
	rvui::PageLook Like = PaperLook();
	const double U = Look->Unit;
	float Mx = -1, My = -1;
	GetOwningPlayerController()->GetMousePosition(Mx, My);
	rvui::Page Page = rvui::StripPage(P.Step, Like, Look->Atlas);
	const FVector2D Size(Page.wide * U, Page.high * U);
	const double Middle = (Canvas->ClipX - Size.X) / 2, Y = FMath::RoundToDouble(Canvas->ClipY - 130 * S - Size.Y - RowHigh(P, S, Middle, Middle + Size.X)), Gap = 8 * S; // The hint of a tool stands between it and the bars.
	const auto Clear = [&](double X)
	{
		if (X < 0 || X + Size.X > Canvas->ClipX) return false;
		for (const ARvPlayer::FPane& Pane : P.Panes) if (Pane.Box.bIsValid && Pane.Box.Intersect(FBox2D(FVector2D(X, Y), FVector2D(X, Y) + Size))) return false;
		return true;
	};
	double X = Middle;
	if (!Clear(X)) // Beside the windows, as near to the middle as it can. Without any room it stays below them.
	{
		double Best = 1e9;
		for (const ARvPlayer::FPane& Pane : P.Panes)
		{
			if (!Pane.Box.bIsValid) continue;
			for (const double Try : {double(Pane.Box.Min.X) - Gap - Size.X, double(Pane.Box.Max.X) + Gap}) if (FMath::Abs(Try - Middle) < Best && Clear(Try)) { Best = FMath::Abs(Try - Middle); X = Try; }
		}
	}
	const FVector2D At(FMath::RoundToDouble(X), Y);
	bool bFree = true;
	for (const ARvPlayer::FPane& Pane : P.Panes) bFree &= !(Pane.Box.bIsValid && Pane.Box.IsInside(FVector2D(Mx, My)));
	Like.hover = bFree ? Page.At((Mx - At.X) / U, (My - At.Y) / U) : -1;
	if (Like.hover >= 0) Page = rvui::StripPage(P.Step, Like, Look->Atlas);
	DrawSmall(Page, At.X, At.Y);
	for (const rvui::Hit& Hit : Page.hits)
	{
		const bool bCross = Hit.what == rvui::Hit::What::Close, bMore = Hit.what == rvui::Hit::What::Act;
		P.Buttons.Add({FBox2D(At + FVector2D(Hit.x, Hit.y) * U, At + FVector2D(Hit.x + Hit.w, Hit.y + Hit.h) * U), bCross || bMore ? ERvAct::NoHelp : ERvAct::Ui, bCross ? 0 : bMore ? 1 : -1000000 - RV_PANES});
	}
	if (Like.hover >= 0 && !Page.hits[Like.hover].tip.empty()) TipFor(RvAsIs(TipWords(Page.hits[Like.hover].tip)));
}

/** An achievement, at the top in the middle. A click opens the window with all of them. */
void ARvHud::DrawMedal(ARvPlayer& P, float S)
{
	if (P.Medals.IsEmpty() || !Look) return;
	const double Now = FPlatformTime::Seconds(), Each = P.Medals.Num() > 3 ? 2.5 : 5;
	if (P.MedalUntil <= 0) P.MedalUntil = Now + Each;
	else if (Now > P.MedalUntil) { P.Medals.RemoveAt(0); P.MedalUntil = Now + Each; if (P.Medals.IsEmpty()) { P.MedalUntil = 0; return; } }
	const rvui::PageLook Like = PaperLook();
	const rvui::Page Page = rvui::MedalPage(P.Medals[0], Like, Look->Atlas);
	const double U = Look->Unit;
	const FVector2D At(FMath::RoundToDouble((Canvas->ClipX - Page.wide * U) / 2), FMath::RoundToDouble(72 * S));
	DrawSmall(Page, At.X, At.Y);
	P.Buttons.Add({FBox2D(At, At + FVector2D(Page.wide, Page.high) * U), ERvAct::Show, int32(rvui::Window::Medals)});
}

void ARvHud::DrawFirstLight(const ARvPlayer& P, float S)
{
	const rvui::NextStep Step = P.HelpAtFor > 0 ? rvui::Pointer(P.HelpAt, P.Bench.bar.window) : P.Step; // What the player asked for goes first.
	if (Step.text.empty()) return;
	const float Breath = 0.55f + 0.35f * FMath::Sin(float(FMath::Fmod(FPlatformTime::Seconds(), 1000.0)) * 3.2f);
	const FLinearColor Light = GRvInks.Gold.CopyWithNewOpacity(Breath);
	if (Step.at) Ring(P, FVector(Step.at->x, Step.at->y, 0), 16, Light, 4 * S, true);
	int32 Which = -1, Option = -1;
	if (Step.bar != rvui::Window::None)
	{
		const std::vector<rvui::BarLook>& All = rvui::Bars();
		for (int32 i = 0; i < P.Buttons.Num() && Which < 0; i++) if (const FRvButton& B = P.Buttons[i]; B.Act == ERvAct::Bar && B.Value >= 0 && B.Value < int32(All.size()) && All[B.Value].bar == Step.bar) Which = i;
	}
	else if (Step.press) Which = P.ButtonFor(Step.press, Option);
	if (Which < 0 || P.ButtonAt(P.Buttons[Which].Box.GetCenter()) != Which) return; // Another window lies over it.
	const FBox2D Box = P.Buttons[Which].Box.ExpandBy(3 * S);
	const float X = Box.Min.X, Y = Box.Min.Y, W = Box.GetSize().X, H = Box.GetSize().Y, T = FMath::Max(2.f, 3 * S);
	DrawRect(Light, X, Y, W, T); DrawRect(Light, X, Y + H - T, W, T);
	DrawRect(Light, X, Y + T, T, H - 2 * T); DrawRect(Light, X + W - T, Y + T, T, H - 2 * T);
}

/** What lies over the land, and so below all windows. */
void ARvHud::DrawFloats(const ARvPlayer& P, float S)
{
	for (const rvui::Mark& Mark : P.Claims) DrawMark(P, Mark, S);
	/* What a guest has asked for, until the host has built it. */
	for (const auto& [Number, Work] : P.UiWaits) for (const rvui::Mark& Mark : Work.Marks) DrawMark(P, Mark, S);
	UFont* Font = GEngine->GetMediumFont();
	/* The nearest first: when two of them would lie over each other, the one behind stays away. */
	TArray<TPair<double, int32>> Order;
	if (P.bNames && !P.IsTravelling()) for (int32 i = 0; i < int32(P.Filled.size()); i++) Order.Add({FVector::Dist(FVector(P.Filled[i].p.x, P.Filled[i].p.y, P.Filled[i].p.z), P.World->ViewPoint), i});
	Order.Sort([](const TPair<double, int32>& A, const TPair<double, int32>& B) { return A.Key < B.Key; });
	TArray<FBox2D> Taken;
	for (const auto& [Far, i] : Order)
	{
		if (Far > FULL_SEEN) break;
		const rvui::Full& Is = P.Filled[i];
		const FVector Q = Project(FVector(Is.p.x, Is.p.y, Is.p.z + 6) * 100);
		if (Q.Z <= 0 || Q.X < 0 || Q.Y < 0 || Q.X > Canvas->ClipX || Q.Y > Canvas->ClipY) continue;
		const FString Text = TipWords(Is.text);
		float Tw = 0, Th = 0;
		GetTextSize(Text, Tw, Th, Font, 0.95f * S);
		const float Wide = FMath::Max(Tw, 34 * S) + 12 * S, High = Th + 11 * S;
		const FBox2D Box(FVector2D(Q.X - Wide / 2, Q.Y - High), FVector2D(Q.X + Wide / 2, Q.Y));
		if (Taken.ContainsByPredicate([&](const FBox2D& B) { return B.Intersect(Box); })) continue;
		Taken.Add(Box);
		PaperBox(Box.Min.X, Box.Min.Y, Wide, High, int32(rv::art::Skin::Tip));
		WriteText(Text, GRvInks.OnTip, Q.X - Tw / 2, Box.Min.Y + 2 * S, Font, 0.95f * S);
		/* A small bar below it, so that it can be seen without reading. */
		const float Long = Wide - 12 * S, Top = Box.Max.Y - 6 * S;
		DrawRect(FLinearColor(1, 1, 1, 0.22f), Box.Min.X + 6 * S, Top, Long, 3 * S);
		DrawRect(Is.unloads ? FLinearColor(1, 0.68f, 0.25f) : GRvTaste.clear ? FLinearColor(0.35f, 0.7f, 1) : TipGood, Box.Min.X + 6 * S, Top, Long * Is.percent / 100, 3 * S);
	}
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
		WriteText(Text, FLinearColor(0, 0, 0, 0.7f * Alpha), Q.X - Tw / 2 + 1.5f * S, Y + 1.5f * S, Font, 1.1f * S);
		WriteText(Text, TipGood.CopyWithNewOpacity(Alpha), Q.X - Tw / 2, Y, Font, 1.1f * S);
	}
}

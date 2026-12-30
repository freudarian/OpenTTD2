// The line at the lower edge where small news runs by, with "Paused" and "Saving" at its beginning. The library Ui knows where everything is: see Docs/ticker.md.
#include "RvPaper.h"
#include "RvEvening.h"
#include "RvNear.h"
#include "RvWorld.h"
#include "rvui/page.h"
#include "Engine/Canvas.h"
#include "GameFramework/PlayerController.h"

namespace {
	constexpr double HIGH = 32; // Units: of the line, and of a picture in it.
	rvui::Ink InkFor(rvui::Tone Tone)
	{
		return Tone == rvui::Tone::Bad ? rvui::Ink::Bad : Tone == rvui::Tone::Good ? rvui::Ink::Good : Tone == rvui::Tone::Warning ? rvui::Ink::Gold : Tone == rvui::Tone::Dim ? rvui::Ink::Soft : rvui::Ink::Ink;
	}
}

/** At the left of the bars, below all windows. */
void ARvHud::DrawTicker(ARvPlayer& P, float S)
{
	static const bool bOn = RvHas(TEXT("Ticker"));
	const double Time = FPlatformTime::Seconds(), Since = TickerSince > 0 ? Time - TickerSince : 0;
	TickerSince = Time;
	P.TickerBox = FBox2D(ForceInit);
	if (!bOn || !Look) return;

	/* News. The texts come out in the language and the style of the player, so nothing below translates them again. */
	const FRvEveningNow& Evening = P.World->Evening->Now;
	const std::shared_ptr<const rv::Language> Language = RvLanguage();
	P.Ticker.runs = GRvTaste.news_runs;
	while (P.Ticker.Wants())
	{
		const std::optional<rv::Line> Line = P.World->NextLine();
		if (!Line) break;
		P.Ticker.Add(*Line, GRvTaste, Language.get());
	}
	P.Ticker.Signs(Evening.bSaving, Evening.Pace <= 0, Evening.bMenu, Language.get(), Since);
	if (P.Ticker.Empty()) return;

	const double U = Look->Unit, Edge = 12 * S, X = FMath::RoundToDouble(Edge), Y = FMath::RoundToDouble(Canvas->ClipY - Edge - HIGH * U), W = FMath::RoundToDouble((BarsLeft > 0 ? BarsLeft : Canvas->ClipX * 0.3) - 10 * S - X);
	if (W < 120 * U) return; // No room.
	const FBox2D Box(FVector2D(X, Y), FVector2D(X + W, Y + HIGH * U));
	float Mx = -1, My = -1;
	GetOwningPlayerController()->GetMousePosition(Mx, My);
	const FVector2D Mouse(Mx, My);
	bool bFree = Box.IsInside(Mouse);
	for (const ARvPlayer::FPane& Pane : P.Panes) bFree &= !(Pane.Box.bIsValid && Pane.Box.IsInside(Mouse));

	const std::vector<rvui::Ticker::Piece>& Pieces = P.Ticker.Step(Since, W / U, HIGH, bFree ? (Mx - X) / U : -1, [this](const std::string& Text) { return Look->Atlas.Wide(Text, 16, false); });
	PaperBox(X, Y, W, HIGH * U);
	const double Rim = 4 * U; // The paper has round corners.
	double From = X + Rim;
	for (const rvui::Ticker::Piece& Piece : Pieces) if (Piece.sign) From = FMath::Max(From, X + (Piece.x + Piece.wide + HIGH / 4) * U);
	for (const rvui::Ticker::Piece& Piece : Pieces)
	{
		rvui::Page Page;
		const rvui::PageLook Like;
		rvui::Pen Pen(Page, Like, Look->Atlas);
		Pen.Icon(Piece.icon, 3, 3, HIGH - 6);
		Pen.Text(Piece.text, 1.1 * HIGH, HIGH / 2 - 1, 16, InkFor(Piece.tone));
		/* The news goes under the signs: it ends where they end. */
		const double At = X + Piece.x * U, Left = Piece.sign ? X + Rim : From, Right = X + W - Rim;
		DrawBetween(Page, At, Y, Left, Right, float(Piece.shown));
		if (!Piece.over) continue;
		const double A = FMath::Max(At + 1.1 * HIGH * U, Left), B = FMath::Min(At + (Piece.wide - 0.1 * HIGH) * U, Right);
		if (B > A) DrawRect(GRvInks.Gold, A, Y + 26 * U, B - A, FMath::Max(1.0, 1.5 * U));
	}
	if (From > X + Rim) DrawRect(GRvInks.Line, From - 1, Y + 6 * U, FMath::Max(1.0, U), (HIGH - 12) * U);
	P.TickerBox = Box; P.TickerUnit = U;
	P.Buttons.Add({Box, ERvAct::News, 0}); // Also where there is no news: a click on paper is not for the land.
}

void ARvPlayer::PressTicker()
{
	if (!TickerBox.bIsValid) return;
	rvui::Ask Ask;
	Ask.company = RvMe(); Ask.player = RvSeat();
	Ask.taste = std::make_shared<const rvui::Taste>(GRvTaste);
	if (const std::optional<rvui::Act> Act = Ticker.Click((Mouse.X - TickerBox.Min.X) / TickerUnit, Ask)) DoUi(*Act, -1);
}

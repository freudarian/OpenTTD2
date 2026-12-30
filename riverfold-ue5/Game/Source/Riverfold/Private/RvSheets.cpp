/* Draws the windows that the library Ui describes, and passes on the clicks. One function for each kind of part draws every window. See Docs/windows.md. */
#include "RvPlayer.h"
#include "RvWorld.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "rvart/icon.h"

/* The colours of these windows, all here, so that they are easy to change. */
namespace
{
	const FLinearColor UiBack(0.02f, 0.03f, 0.03f, 0.88f), UiInk(0.93f, 0.9f, 0.82f), UiDim(0.93f, 0.9f, 0.82f, 0.6f), UiGold(1, 0.68f, 0.25f), UiBad(1, 0.34f, 0.24f), UiGood(0.45f, 0.85f, 0.4f);
	const FLinearColor UiRow(1, 1, 1, 0.045f), UiOver(1, 1, 1, 0.12f), UiPicked(1, 0.68f, 0.25f, 0.28f), UiBar(0.45f, 0.85f, 0.4f, 0.22f), UiShade(0, 0, 0, 0.5f);

	int32 IconNumber(const char* Name)
	{
		if (!Name || !*Name) return -1;
		static TMap<FString, int32> Names;
		if (Names.IsEmpty()) for (int32 i = 0; i < rv::art::ICONS; i++) Names.Add(UTF8_TO_TCHAR(rv::art::NameOf(rv::art::Icon(i))), i);
		const int32* Found = Names.Find(UTF8_TO_TCHAR(Name));
		return Found ? *Found : -1;
	}
	FString Words(const std::string& Text) { return FString(UTF8_TO_TCHAR(Text.c_str())); }
}

void ARvPlayer::OpenUi(const rvui::Ask& Ask)
{
	ChooseTool(RvLook);
	Sheet = RvNoSheet; bChart = false; World->WantChart(false);
	Ui = Ask; Ui.company = 1; Ui.player = 1;
	bUi = true; bUiAsked = false;
	World->WantSheet(&Ui);
}

void ARvPlayer::CloseUi()
{
	bUi = false; bUiAsked = false;
	World->WantSheet(nullptr);
}

/** Everything that a click does, in the order of Docs/windows.md. */
void ARvPlayer::DoUi(const rvui::Act& Act)
{
	bool bOk = true;
	FString Told;
	uint32 Made = 0;
	for (const rv::Command& C : Act.commands)
	{
		const rv::Result R = World->Do(C.what);
		if (R.ok) { Made = R.id; if (!R.message.empty()) Told = Words(R.message); continue; }
		if (bOk) Told = Words(R.message);
		bOk = false;
		if (!Act.each) break;
	}
	if (!bOk) Tell(Told.IsEmpty() ? TEXT("That is not possible") : Told, false);
	else if (!Told.IsEmpty()) Tell(Told, true);
	else if (!Act.done.empty()) Tell(Words(Act.done), true);
	if (bOk || Act.each)
	{
		if (Act.go)
		{
			rvui::Ask Next = *Act.go;
			if (Act.about_new) Next.about = Made;
			if (Next.window == rvui::Window::Orders)
			{
				/* The game has the window with orders itself, for trains. */
				if (Next.kind == uint8(rvui::Kind::Train)) { CloseUi(); ChooseTool(RvTrain); Chosen = Next.about; Depot = 0; return; }
				Tell(TEXT("Open this vehicle from its depot to see its orders"), false);
			}
			else { Ui = Next; Ui.company = 1; Ui.player = 1; }
		}
		if (Act.look) { GoTo(FVector2D(Act.look->p.x, Act.look->p.y), Act.look->far); }
		if (Act.close) { CloseUi(); return; }
	}
	if (bUi) World->WantSheet(&Ui);
}

void ARvPlayer::PressUi(int32 Value)
{
	if (Value >= 0) { if (Value < int32(UiActs.size())) { const rvui::Act Copy = UiActs[Value]; DoUi(Copy); } return; }
	const int32 i = -Value - 1;
	if (i >= int32(UiNeeds.size())) return;
	UiAsked = UiNeeds[i];
	bUiAsked = true;
	UiTyped = Words(UiAsked.input.text);
	UiNumber = UiAsked.input.number;
}

/** An answer in the small window that asks for something. -1: no, -2: yes or ready, -3 and -4: less and more, from 0: that option. */
void ARvPlayer::GiveUi(int32 Value)
{
	if (!bUiAsked) return;
	const rvui::Input& In = UiAsked.input;
	if (Value == -3) { UiNumber = FMath::Max<int64>(In.least, UiNumber - FMath::Max<int64>(1, In.step)); return; }
	if (Value == -4) { UiNumber = FMath::Min<int64>(In.most, UiNumber + FMath::Max<int64>(1, In.step)); return; }
	bUiAsked = false;
	if (Value == -1) return;
	rvui::Given Given;
	Given.text = TCHAR_TO_UTF8(*UiTyped);
	Given.number = UiNumber;
	if (Value >= 0 && Value < int32(In.options.size())) Given.number = In.options[Value].value;
	DoUi(UiAsked.Do(Given));
}

/** Letters for a field. True while a field is open: then no key does anything else. */
bool ARvPlayer::TypeUi(APlayerController* PC)
{
	if (!bUi || !bUiAsked || UiAsked.input.need != rvui::Need::Text) return false;
	static const FKey Digits[] = {EKeys::Zero, EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine};
	const bool bShift = PC->IsInputKeyDown(EKeys::LeftShift) || PC->IsInputKeyDown(EKeys::RightShift);
	if (UiTyped.Len() < 40)
	{
		for (TCHAR c = TEXT('A'); c <= TEXT('Z'); c++) if (PC->WasInputKeyJustPressed(FKey(FName(*FString::Chr(c))))) UiTyped.AppendChar(bShift ? c : FChar::ToLower(c));
		for (int32 i = 0; i < 10; i++) if (PC->WasInputKeyJustPressed(Digits[i])) UiTyped.AppendChar(TCHAR('0' + i));
		if (PC->WasInputKeyJustPressed(EKeys::SpaceBar)) UiTyped.AppendChar(TEXT(' '));
		if (PC->WasInputKeyJustPressed(EKeys::Hyphen)) UiTyped.AppendChar(TEXT('-'));
	}
	if (PC->WasInputKeyJustPressed(EKeys::BackSpace) && UiTyped.Len()) UiTyped.LeftChopInline(1);
	if (PC->WasInputKeyJustPressed(EKeys::Enter)) GiveUi(-2);
	else if (PC->WasInputKeyJustPressed(EKeys::Escape)) GiveUi(-1);
	return true;
}

void ARvHud::DrawUi(ARvPlayer& P, float S)
{
	if (!P.bUi) return;
	bool bFresh = false;
	const TSharedPtr<const rvui::Sheet, ESPMode::ThreadSafe> Held = P.World->UiSheet(bFresh);
	if (!Held) return;
	const rvui::Sheet& Sheet = *Held;
	if (Sheet.gone) { if (Sheet.back) P.OpenUi(*Sheet.back); else P.CloseUi(); return; }
	if (bFresh) P.Ui.from = Sheet.from;
	P.UiActs.clear(); P.UiNeeds.clear();
	UFont* Font = GEngine->GetMediumFont();
	const float W = 780 * S, Left = 14 * S, X = Left + 14 * S, Top = 52 * S, Right = Left + W - 14 * S, Line = 24 * S;
	const float Floor = Canvas->ClipY - 100 * S;
	static float High = 300;
	float Mx = -1, My = -1;
	GetOwningPlayerController()->GetMousePosition(Mx, My);
	const FVector2D Mouse(Mx, My);
	const bool bFree = !P.bUiAsked; // While the small window asks something, nothing below it listens.
	P.Window = FBox2D(FVector2D(Left, Top), FVector2D(Left + W, Top + High));
	DrawRect(UiBack, Left, Top, W, High);
	if (Sheet.company) DrawRect(RvPaintColour(Sheet.company), Left, Top, W, 3 * S);
	float Y = Top + 9 * S;

	auto Keep = [&](const rvui::Act& Act) { P.UiActs.push_back(Act); return int32(P.UiActs.size()) - 1; };
	auto Colour = [&](rvui::Tone Tone, uint8 Company) {
		switch (Tone)
		{
			case rvui::Tone::Dim: return UiDim;
			case rvui::Tone::Title: case rvui::Tone::Warning: return UiGold;
			case rvui::Tone::Good: return UiGood;
			case rvui::Tone::Bad: return UiBad;
			case rvui::Tone::Company: return RvPaintColour(Company);
			default: return UiInk;
		}
	};
	auto Wide = [&](const FString& Text, float Size = 1) { float Tw = 0, Th = 0; GetTextSize(Text, Tw, Th, Font, Size * S); return Tw; };
	/* One button, of any shape. */
	auto Press = [&](const rvui::Button& B, float& Bx, float By) {
		int32 Value = 0;
		if (B.input.need != rvui::Need::Nothing) { P.UiNeeds.push_back(B); Value = -int32(P.UiNeeds.size()); }
		else Value = Keep(B.act);
		FString Label = Words(B.text);
		if (B.shape == rvui::Shape::Field) Label = B.input.text.empty() ? (Label.IsEmpty() ? FString(TEXT("Search...")) : Label) : TEXT("\"") + Words(B.input.text) + TEXT("\"");
		if (B.input.need == rvui::Need::Pick) for (const rvui::Option& O : B.input.options) if (O.now && !O.text.empty()) Label = Words(O.text); // What is chosen now says more than the name of the menu.
		if (B.input.need == rvui::Need::Number && B.shape == rvui::Shape::Slider) Label += FString::Printf(TEXT(" %lld"), (long long)B.input.number);
		const FString Tip = Words(B.tip) + (B.enabled || B.why.empty() ? FString() : TEXT("  (") + Words(B.why) + TEXT(")"));
		const int32 Picture = IconNumber(B.icon);
		const float From = Bx;
		const int32 Before = P.Buttons.Num();
		if (Picture >= 0 && Label.IsEmpty()) IconButton(P, Picture, Tip, Bx, By - 1 * S, S, ERvAct::Ui, Value, B.pressed, B.enabled, 27);
		else
		{
			if (Picture >= 0) { Icon(Picture, Bx, By + 1 * S, 22 * S, B.enabled ? 1 : 0.35f); Bx += 24 * S; }
			Button(P, Label, Bx, By, S, ERvAct::Ui, Value, B.pressed, B.enabled);
			if (FBox2D(FVector2D(From, By), FVector2D(Bx, By + 25 * S)).IsInside(Mouse) && !Tip.IsEmpty()) TipFor(Tip);
		}
		if (!bFree) P.Buttons.SetNum(Before);
	};
	auto Head = [&](const rvui::Part& Part) {
		if (Part.title.empty() && (Part.kind == rvui::Part::Kind::Buttons || Part.buttons.empty())) return;
		DrawText(Words(Part.title), UiGold, X, Y, Font, 1.05f * S);
		if (Part.kind != rvui::Part::Kind::Buttons && !Part.buttons.empty()) { float Bx = X + Wide(Words(Part.title), 1.05f) + 16 * S; for (const rvui::Button& B : Part.buttons) Press(B, Bx, Y - 4 * S); }
		Y += 26 * S;
	};
	auto Put = [&](const rvui::Cell& C, float Cx, float Cy, float Room, bool bRight, float Size = 1) {
		if (C.share >= 0) DrawRect(UiBar, Cx, Cy + 2 * S, FMath::Clamp(float(C.share), 0.f, 1.f) * (Room - 8 * S), Line - 6 * S);
		float Tx = Cx;
		if (C.colour >= 0) { DrawRect(RvPaintColour(uint8(C.colour + 1)), Tx, Cy + 5 * S, 10 * S, 10 * S); Tx += 14 * S; }
		const int32 Picture = IconNumber(C.icon);
		if (Picture >= 0) { Icon(Picture, Tx, Cy, 20 * S); Tx += 23 * S; }
		FString Text = Words(C.text);
		while (Text.Len() > 3 && Wide(Text, Size) > Room - (Tx - Cx) - 6 * S) Text = Text.LeftChop(4) + TEXT("...");
		const float At = bRight ? Cx + Room - 10 * S - Wide(Text, Size) : Tx;
		DrawText(Text, Colour(C.tone, C.company), At, Cy + 3 * S, Font, Size * S);
		if (!C.tip.empty() && FBox2D(FVector2D(Cx, Cy), FVector2D(Cx + Room, Cy + Line)).IsInside(Mouse)) TipFor(Words(C.tip));
	};

	/* The head of the window. */
	{
		float Tx = X;
		if (const int32 Picture = IconNumber(Sheet.icon); Picture >= 0) { Icon(Picture, Tx, Y - 3 * S, 24 * S); Tx += 30 * S; }
		DrawText(Words(Sheet.title), UiGold, Tx, Y, Font, 1.25f * S);
		float A = Left + W - 32 * S;
		const int32 Before = P.Buttons.Num();
		Button(P, TEXT("x"), A, Top + 7 * S, S, ERvAct::Ui, Keep([] { rvui::Act Shut; Shut.close = true; return Shut; }()), false, true);
		if (Sheet.back) { A = Left + W - 96 * S; Button(P, TEXT("Back"), A, Top + 7 * S, S, ERvAct::Ui, Keep(rvui::Go(*Sheet.back)), false, true); }
		if (!bFree) P.Buttons.SetNum(Before);
		Y += 36 * S;
	}

	for (const rvui::Part& Part : Sheet.parts)
	{
		Head(Part);
		switch (Part.kind)
		{
			case rvui::Part::Kind::Text:
				for (const rvui::Row& R : Part.rows) if (!R.cells.empty()) { Put(R.cells[0], X, Y, Right - X, false); Y += 21 * S; }
				break;
			case rvui::Part::Kind::Facts:
				for (const rvui::Row& R : Part.rows)
				{
					if (R.cells.size() > 0) Put(R.cells[0], X, Y, 250 * S, false);
					if (R.cells.size() > 1) Put(R.cells[1], X + 250 * S, Y, Right - X - 250 * S, false);
					Y += 21 * S;
				}
				break;
			case rvui::Part::Kind::Buttons:
			{
				float Bx = X;
				for (const rvui::Button& B : Part.buttons)
				{
					const float Needed = (IconNumber(B.icon) >= 0 ? 30 * S : 0) + (B.text.empty() ? 0 : Wide(Words(B.text)) + 110 * S);
					if (Bx > X && Bx + FMath::Min(Needed, 260 * S) > Right) { Bx = X; Y += 31 * S; }
					Press(B, Bx, Y);
				}
				Y += 34 * S;
				break;
			}
			case rvui::Part::Kind::Table:
			{
				/* Each column as wide as its longest text; one of them takes what is left. */
				float Tools = 0;
				for (const rvui::Row& R : Part.rows) Tools = FMath::Max(Tools, R.buttons.size() * 31 * S);
				TArray<float> Widths;
				float Sum = 0;
				int32 Grows = -1;
				for (int32 c = 0; c < int32(Part.columns.size()); c++)
				{
					const rvui::Column& C = Part.columns[c];
					Widths.Add(FMath::Max(Wide(Words(C.widest)), Wide(Words(C.title)) + 14 * S) + 18 * S);
					Sum += Widths.Last();
					if (C.grows && Grows < 0) Grows = c;
				}
				const float Room = Right - X - Tools;
				if (Grows >= 0) Widths[Grows] = FMath::Max(60 * S, Widths[Grows] + Room - Sum);
				else if (Sum > Room) for (float& Each : Widths) Each *= Room / Sum;
				float Cx = X;
				for (int32 c = 0; c < int32(Part.columns.size()); c++)
				{
					const rvui::Column& C = Part.columns[c];
					const FString Title = Words(C.title) + (C.sorted > 0 ? TEXT(" ^") : C.sorted < 0 ? TEXT(" v") : TEXT(""));
					const FBox2D Box(FVector2D(Cx, Y), FVector2D(Cx + Widths[c], Y + Line));
					const bool bOver = bFree && C.act && Box.IsInside(Mouse);
					if (bOver) DrawRect(UiOver, Cx, Y, Widths[c] - 2 * S, Line);
					DrawText(Title, C.sorted ? UiGold : UiDim, C.right ? Cx + Widths[c] - 10 * S - Wide(Title) : Cx + 2 * S, Y + 3 * S, Font, S);
					if (bOver && !C.tip.empty()) TipFor(Words(C.tip));
					if (bFree && C.act) P.Buttons.Add({Box, ERvAct::Ui, Keep(*C.act)});
					Cx += Widths[c];
				}
				Y += Line + 2 * S;
				/* As many rows as fit: the library gets that number with the next question. */
				const int32 Fits = FMath::Clamp(FMath::FloorToInt((Floor - Y - 30 * S) / Line), 4, 40);
				if (Fits != P.Ui.count) { P.Ui.count = Fits; P.World->WantSheet(&P.Ui); }
				if (Part.rows.empty()) { DrawText(Words(Part.empty), UiDim, X, Y + 3 * S, Font, S); Y += Line; }
				int32 Shown = 0;
				for (const rvui::Row& R : Part.rows)
				{
					if (Shown++ >= Fits) break;
					const FBox2D Box(FVector2D(X - 4 * S, Y), FVector2D(Right, Y + Line - 1 * S));
					const bool bOver = bFree && Box.IsInside(Mouse);
					DrawRect(R.picked ? UiPicked : bOver ? UiOver : Shown % 2 ? UiRow : FLinearColor(0, 0, 0, 0), X - 4 * S, Y, Right - X + 4 * S, Line - 1 * S);
					if (bFree && R.act) P.Buttons.Add({Box, ERvAct::Ui, Keep(*R.act)});
					Cx = X + R.depth * 16 * S;
					for (int32 c = 0; c < int32(R.cells.size()) && c < Widths.Num(); c++)
					{
						const rvui::Cell& C = R.cells[c];
						const float Room = Widths[c] - (c == 0 ? R.depth * 16 * S : 0);
						Put(C, Cx, Y, Room, Part.columns[c].right || C.measure != rvui::Measure::None);
						if (bFree && C.act) P.Buttons.Add({FBox2D(FVector2D(Cx, Y), FVector2D(Cx + Room, Y + Line - 1 * S)), ERvAct::Ui, Keep(*C.act)});
						Cx += Room;
					}
					float Bx = Right - Tools;
					if (bOver || R.picked) for (const rvui::Button& B : R.buttons) Press(B, Bx, Y - 1 * S);
					Y += Line;
				}
				if (Part.total > int32(Part.rows.size()) || Part.from > 0)
				{
					DrawText(FString::Printf(TEXT("%d to %d of %d   (turn the wheel for more)"), Part.from + 1, Part.from + FMath::Min(Fits, int32(Part.rows.size())), Part.total), UiDim, X, Y + 4 * S, Font, 0.9f * S);
					Y += 22 * S;
				}
				Y += 8 * S;
				break;
			}
			case rvui::Part::Kind::Strip:
				for (const rvui::Row& R : Part.rows)
				{
					float Cx = X;
					for (int32 c = 0; c < int32(R.cells.size()) && Cx < Right - 40 * S; c++)
					{
						const rvui::Cell& C = R.cells[c];
						if (C.gap) { Cx += 5 * S; continue; }
						const float Room = c == 0 ? 150 * S : FMath::Max(34 * S, Wide(Words(C.text)) + (IconNumber(C.icon) >= 0 ? 34 : 14) * S);
						if (c > 0) DrawRect(C.picked ? UiPicked : UiRow, Cx, Y, Room - 3 * S, Line - 2 * S);
						Put(C, Cx + 2 * S, Y, Room, false, c == 0 ? 1 : 0.9f);
						if (bFree && C.act) P.Buttons.Add({FBox2D(FVector2D(Cx, Y), FVector2D(Cx + Room - 3 * S, Y + Line - 2 * S)), ERvAct::Ui, Keep(*C.act)});
						Cx += Room;
					}
					Y += Line + 2 * S;
				}
				Y += 6 * S;
				break;
			case rvui::Part::Kind::Graph:
			{
				/* Lines or bars between the lowest and the highest value. */
				const float Gh = 150 * S, Gw = Right - X - 150 * S;
				double Low = 0, Top2 = 1;
				for (const rvui::Line& L : Part.lines) for (const double V : L.values) if (V == V) { Low = FMath::Min(Low, V); Top2 = FMath::Max(Top2, V); }
				DrawRect(UiRow, X, Y, Gw, Gh);
				int32 Number = 0;
				for (const rvui::Line& L : Part.lines)
				{
					const FLinearColor Is = L.company ? RvPaintColour(L.company) : Colour(L.tone, 0);
					const int32 N = int32(L.values.size());
					for (int32 i = 0; i < N; i++)
					{
						if (L.values[i] != L.values[i]) continue;
						const float Px = X + Gw * (i + 0.5f) / FMath::Max(N, 1), Py = Y + Gh - Gh * float((L.values[i] - Low) / (Top2 - Low));
						if (Part.bars) DrawRect(Is, Px - 3 * S, Py, 6 * S, Y + Gh - Py);
						else if (i > 0 && L.values[i - 1] == L.values[i - 1]) Canvas->K2_DrawLine(FVector2D(X + Gw * (i - 0.5f) / N, Y + Gh - Gh * float((L.values[i - 1] - Low) / (Top2 - Low))), FVector2D(Px, Py), 2 * S, Is);
					}
					DrawRect(Is, X + Gw + 12 * S, Y + (4 + Number * 20) * S, 10 * S, 10 * S);
					DrawText(Words(L.name), UiInk, X + Gw + 28 * S, Y + Number * 20 * S, Font, 0.9f * S);
					Number++;
				}
				Y += Gh + 10 * S;
				break;
			}
			default: break;
		}
	}
	High = FMath::Clamp(Y - Top + 6 * S, 120 * S, Floor - Top + 40 * S);

	/* The small window that asks for something before a button can do its work. */
	if (!P.bUiAsked) return;
	const rvui::Input& In = P.UiAsked.input;
	const int32 Count = int32(In.options.size()), Columns = In.need == rvui::Need::Pick ? FMath::Max(1, (Count + 13) / 14) : 1, PerColumn = (Count + Columns - 1) / Columns;
	const float Aw = (In.need == rvui::Need::Pick ? 30 + Columns * 210 : 420) * S, Ah = (In.need == rvui::Need::Pick ? 86 + PerColumn * 28 : 124) * S;
	const float Ax = Left + (W - Aw) / 2, Ay = Top + 90 * S;
	if (Ay + Ah + 10 * S > Top + High) DrawRect(UiBack, Left, Top + High, W, Ay + Ah + 10 * S - Top - High); // A short window grows under the question.
	DrawRect(UiShade, Left, Top, W, High);
	DrawRect(UiBack.CopyWithNewOpacity(0.97f), Ax, Ay, Aw, Ah);
	DrawRect(UiGold, Ax, Ay, Aw, 2 * S);
	const FString Question = In.question.empty() ? Words(P.UiAsked.tip) : Words(In.question);
	DrawText(Question, UiGold, Ax + 14 * S, Ay + 12 * S, Font, 1.05f * S);
	float Bx = Ax + 14 * S;
	const float By = Ay + Ah - 36 * S;
	switch (In.need)
	{
		case rvui::Need::Pick:
			for (int32 i = 0; i < Count; i++)
			{
				const rvui::Option& O = In.options[i];
				float Ox = Ax + (14 + (i / PerColumn) * 210) * S;
				const float Oy = Ay + (42 + (i % PerColumn) * 28) * S;
				if (O.colour >= 0) { DrawRect(RvPaintColour(uint8(O.colour + 1)), Ox, Oy + 6 * S, 12 * S, 12 * S); Ox += 16 * S; }
				if (const int32 Picture = IconNumber(O.icon); Picture >= 0) { Icon(Picture, Ox, Oy + 1 * S, 22 * S, O.enabled ? 1 : 0.35f); Ox += 25 * S; }
				const float From = Ox;
				Button(P, O.text.empty() ? FString::Printf(TEXT("%lld"), (long long)O.value) : Words(O.text), Ox, Oy, S, ERvAct::UiGive, i, O.now, O.enabled);
				if (!O.enabled && !O.why.empty() && FBox2D(FVector2D(From, Oy), FVector2D(Ox, Oy + 25 * S)).IsInside(Mouse)) TipFor(Words(O.why));
			}
			Button(P, TEXT("Cancel"), Bx, By, S, ERvAct::UiGive, -1, false, true);
			break;
		case rvui::Need::Text:
			DrawRect(UiRow, Ax + 14 * S, Ay + 44 * S, Aw - 28 * S, 28 * S);
			DrawText(P.UiTyped + (FMath::Fmod(FPlatformTime::Seconds(), 1.0) < 0.5 ? TEXT("|") : TEXT("")), UiInk, Ax + 22 * S, Ay + 49 * S, Font, S);
			Button(P, TEXT("Ready (Enter)"), Bx, By, S, ERvAct::UiGive, -2, false, true);
			Button(P, TEXT("Cancel (Esc)"), Bx, By, S, ERvAct::UiGive, -1, false, true);
			break;
		case rvui::Need::Number:
		{
			float Nx = Ax + 14 * S;
			Button(P, TEXT("-"), Nx, Ay + 46 * S, S, ERvAct::UiGive, -3, false, P.UiNumber > In.least);
			const FString Shown = In.measure == rvui::Measure::Money ? Words(rvui::Cash(P.UiNumber)) : FString::Printf(TEXT("%lld"), (long long)P.UiNumber);
			DrawText(Shown, UiInk, Nx + 6 * S, Ay + 50 * S, Font, 1.1f * S);
			Nx += Wide(Shown, 1.1f) + 20 * S;
			Button(P, TEXT("+"), Nx, Ay + 46 * S, S, ERvAct::UiGive, -4, false, P.UiNumber < In.most);
			Button(P, TEXT("Ready"), Bx, By, S, ERvAct::UiGive, -2, false, true);
			Button(P, TEXT("Cancel"), Bx, By, S, ERvAct::UiGive, -1, false, true);
			break;
		}
		case rvui::Need::Sure:
			Button(P, TEXT("Yes"), Bx, By, S, ERvAct::UiGive, -2, false, true);
			Button(P, TEXT("No"), Bx, By, S, ERvAct::UiGive, -1, false, true);
			break;
		default:
			DrawText(TEXT("Clicking on the map for this comes in a later version."), UiDim, Ax + 14 * S, Ay + 46 * S, Font, S);
			Button(P, TEXT("Cancel"), Bx, By, S, ERvAct::UiGive, -1, false, true);
			break;
	}
}

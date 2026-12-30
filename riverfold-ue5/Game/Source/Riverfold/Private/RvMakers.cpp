/* The console for makers: its key, its letters, its panel, its file, and what it hears. What it can do stands in Ui/src/console.cpp, and the guide is Docs/makers.md.
 * Nothing here runs while the switch "Tools for makers" is off. */
#include "RvPaper.h"
#include "RvEvening.h"
#include "RvWorld.h"
#include "Engine/Canvas.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformApplicationMisc.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "rvui/makers.h"

struct FRvMakers
{
	rvui::Console Console;
	FString Text;                            ///< Of the game's evening, as last told.
	double NextLook = 0, NextFile = 0;
	int32 Quiet = 0;                         ///< Frames in which letters do not count: the key that opened it also gives one.
	bool bFile = false;                      ///< The place of the file was told.
	/* The panel as it was laid out last. */
	rvui::Page Page;
	uint64 Stamp = 0;
	double Wide = 0, High = 0;
	bool bCaret = false, bLaid = false;
	FBox2D Box = FBox2D(ForceInit);
};

/* Another world has another player object, and the console goes on. */
static TSharedPtr<FRvMakers> GMakers;

static FString FileOfConsole() { return FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Console.txt")); }

bool ARvPlayer::ConsoleOpen() const { return Makers && Makers->Console.open; }

/** The key. */
void ARvPlayer::ShowConsole()
{
	if (!GRvTaste.makers) return;
	if (!Makers) SeeMakers();
	if (!Makers) return;
	Makers->Console.open = !Makers->Console.open;
	Makers->Quiet = 2;
	SeeMakers();
}

void ARvPlayer::ConsoleHears(rvui::Voice Voice, const FString& Text)
{
	if (Makers && !Text.IsEmpty()) Makers->Console.Tell(Voice, TCHAR_TO_UTF8(*RvBare(Text)));
}

/** Once in each frame. It listens from the moment the switch is on, so that it also has what came before it was opened. */
void ARvPlayer::SeeMakers()
{
	URvEvening* Evening = World ? World->Evening : nullptr;
	if (!Evening) return;
	if (!GRvTaste.makers) { Makers.Reset(); GMakers.Reset(); Evening->Heard.clear(); Evening->Answered.clear(); return; }
	if (!GMakers)
	{
		static const bool bOnce = [] { RvBeforeEnd([] { GMakers.Reset(); }); return true; }();
		(void)bOnce;
		GMakers = MakeShared<FRvMakers>();
	}
	Makers = GMakers;
	FRvMakers& M = *Makers;
	rvui::Console& C = M.Console;
	if (C.version.empty()) C.version = "Riverfold, " + Evening->Program;
	for (const rv::online::Chat& Said : Evening->Heard) C.Tell(rvui::Voice::Chat, Said.name.empty() ? Said.text : Said.name + ": " + Said.text);
	Evening->Heard.clear();
	for (const std::string& Text : Evening->Answered) C.Tell(rvui::Voice::Answer, Text);
	Evening->Answered.clear();
	if (Evening->Now.Text != M.Text) { M.Text = Evening->Now.Text; ConsoleHears(rvui::Voice::Game, M.Text); }
	const double Clock = FPlatformTime::Seconds();
	if (Clock > M.NextLook && World->Now().Map)
	{
		M.NextLook = Clock + 1;
		World->WithWorld([&](const rv::World& W) { C.Watch(W); });
	}
	if (C.logs && Clock > M.NextFile)
	{
		M.NextFile = Clock + 0.5;
		const std::string Fresh = C.Fresh();
		if (!Fresh.empty())
		{
			const FString File = FileOfConsole();
			/* Bytes as they are: UTF-8, in a file that never becomes larger than twenty million of them. */
			const TArrayView<const uint8> Bytes(reinterpret_cast<const uint8*>(Fresh.data()), int32(Fresh.size()));
			const bool bRoom = IFileManager::Get().FileSize(*File) < 20'000'000;
			if (!bRoom || !FFileHelper::SaveArrayToFile(Bytes, *File, &IFileManager::Get(), FILEWRITE_Append))
			{
				C.logs = false;
				ConsoleHears(rvui::Voice::Warning, bRoom ? TEXT("The file cannot be written on this computer.") : TEXT("The file Console.txt is full. Take it away to begin a new one."));
			}
			else if (!M.bFile) { M.bFile = true; ConsoleHears(rvui::Voice::Answer, TEXT("It goes to the file Console.txt, in the folder Saved of the game.")); }
		}
	}
}

/** All keys while it is open. False: it is not. */
bool ARvPlayer::TypeConsole(APlayerController* PC, const TArray<TCHAR>& Letters)
{
	if (!ConsoleOpen()) return false;
	FRvMakers& M = *Makers;
	rvui::Console& C = M.Console;
	if (PC->WasInputKeyJustPressed(EKeys::Escape)) { C.open = false; return true; }
	/* The usual key closes it as well. One that the player chose may be a letter, and somebody who types a letter does not want that. */
	if (M.Quiet <= 0 && PC->WasInputKeyJustPressed(EKeys::Tilde) && rvui::KeyText(GRvTaste, rvui::Deed::Console) == rvui::KeyText(rvui::Taste(), rvui::Deed::Console)) { C.open = false; return true; }
	if (M.Quiet > 0) M.Quiet--;
	else for (int32 i = 0; i < Letters.Num(); i++)
	{
		const char32_t c = char32_t(uint16(Letters[i]));
		if (c == 13 || c == 10 || c == 9 || c == 27) continue; // Enter, Tab and Escape are looked at below.
		if (c >= 0xD800 && c < 0xDC00 && i + 1 < Letters.Num()) { i++; C.Put(0x10000 + ((c - 0xD800) << 10) + (char32_t(uint16(Letters[i])) - 0xDC00)); }
		else C.Put(c);
	}
	const bool bControl = PC->IsInputKeyDown(EKeys::LeftControl) || PC->IsInputKeyDown(EKeys::RightControl);
	if (!bTest && bControl && PC->WasInputKeyJustPressed(EKeys::V))
	{
		FString Copied;
		FPlatformApplicationMisc::ClipboardPaste(Copied);
		for (int32 i = 0; i < FMath::Min(Copied.Len(), 1000); i++) if (Copied[i] >= 32) C.Put(char32_t(uint16(Copied[i])));
	}
	using Key = rvui::Console::Key;
	const TPair<FKey, Key> Moves[] = {{EKeys::Up, Key::Earlier}, {EKeys::Down, Key::Later}, {EKeys::PageUp, Key::PageUp}, {EKeys::PageDown, Key::PageDown}, {EKeys::Tab, Key::Finish}};
	for (const auto& [Which, Does] : Moves) if (PC->WasInputKeyJustPressed(Which)) C.Press(Does);
	if (bControl && PC->WasInputKeyJustPressed(EKeys::Home)) C.Press(Key::Oldest);
	if (bControl && PC->WasInputKeyJustPressed(EKeys::End)) C.Press(Key::Newest);
	if (PC->WasInputKeyJustPressed(EKeys::Enter)) EnterConsole(C.Enter());
	return true;
}

/** Also for a test. */
void ARvPlayer::EnterConsole(const std::string& Line)
{
	if (!Makers || (Line.empty() && !Makers->Console.Secret())) return;
	if (!World->Now().Map) { ConsoleHears(rvui::Voice::Warning, TEXT("There is no game yet.")); return; }
	const TSharedPtr<FRvMakers> Keep = Makers; // The line may turn the switch off.
	/* Who plays along: the window of the players as text, so nothing that the window would not show. Before the world is held, because the loop waits for it too. */
	std::vector<std::string> Others;
	if (World->Evening->Now.bOthers)
	{
		rvui::Ask Ask = Who();
		Ask.window = rvui::Window::Players;
		const std::string All = rvui::PlainText(World->Loop().Make(Ask));
		for (size_t From = 0; From < All.size();)
		{
			const size_t End = std::min(All.find('\n', From), All.size());
			if (End > From) Others.push_back(rv::Cut(All, From, End - From));
			From = End + 1;
		}
	}
	Keep->Console.players = [&Others] { return Others; };
	Keep->Console.server = [Evening = World->Evening](const std::string& Text, bool bPassword) { return Evening->Loop().together.ToServer(Text, bPassword); };
	rvui::Act Act;
	World->WithWorld([&](const rv::World& W) { Act = Keep->Console.Run(W, Who(), Line); });
	Keep->Console.players = nullptr;
	Keep->Console.server = nullptr;
	DoUi(Act, -1);
	SeeMakers();
}

/** Whether the mouse is over the panel: then nothing below it gets the mouse, and the wheel goes through the lines. */
bool ARvPlayer::OverConsole(const FVector2D& At, int32 Turned)
{
	if (!ConsoleOpen() || !Makers->Box.bIsValid || !Makers->Box.IsInside(At)) return false;
	if (Turned) Makers->Console.Press(Turned > 0 ? rvui::Console::Key::PageUp : rvui::Console::Key::PageDown);
	return true;
}

/** Over everything, on the upper part of the screen. */
void ARvHud::DrawConsole(ARvPlayer& P, float S)
{
	if (!P.ConsoleOpen() || !Look || !Canvas) return;
	FRvMakers& M = *P.Makers;
	const double U = Look->Unit, Edge = 8;
	const double Wide = FMath::Max(300.0, Canvas->ClipX / U - 2 * Edge), High = FMath::Clamp(Canvas->ClipY / U * 0.45, 160.0, 620.0);
	const bool bCaret = FMath::Fmod(FPlatformTime::Seconds(), 1.0) < 0.55;
	if (!M.bLaid || M.Stamp != M.Console.stamp || M.Wide != Wide || M.High != High || M.bCaret != bCaret)
	{
		M.bLaid = true; M.Stamp = M.Console.stamp; M.Wide = Wide; M.High = High; M.bCaret = bCaret;
		rvui::PageLook Like = PaperLook();
		Like.wide = Wide; Like.tall = High; Like.caret = bCaret;
		M.Page = rvui::ConsolePage(M.Console, Like, Look->Atlas);
	}
	M.Box = FBox2D(FVector2D(Edge * U, Edge * U), FVector2D((Edge + Wide) * U, (Edge + High) * U));
	DrawSmall(M.Page, float(Edge * U), float(Edge * U));
}

/* Two programs on one computer play together, without a person:
 *     the host:   -RvKeys -RvPair -RvTest=pairhost -RvMap=7 -RvSize=8 -RvYear=1960 -RvRivals=0
 *     the guest:  -RvKeys -RvPair=127.0.0.1 -RvLines=bus -RvTest=pairguest -RvMap=7 -RvSize=8 -RvYear=1960 -RvRivals=0
 * The guest joins, starts a company, builds a bus line with the real mouse (RvLineTest.cpp), leaves, comes back, and then the host closes.
 * Both must use the same folder Saved: the guest tells the host through a file there when it may close. Reports: Saved/Tests/NAME.txt.
 * A new world brings a new level and so a new player, so what the test remembers is not a part of the player. */
#include "RvPlayer.h"
#include "RvWorld.h"
#include "RvEvening.h"
#include "HAL/FileManager.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace
{
	enum class EStep : uint8 { Start, Joining, Company, Lines, Leaving, Back, HostGoes, Home, Done };
	struct FPair
	{
		bool bAsked = false, bHost = false, bOpen = false, bGuestSeen = false;
		FString Address, Report;
		EStep Step = EStep::Start;
		double Time = 0, Whole = 0;
		int32 Good = 0, Bad = 0;
	};
	FPair& Pair()
	{
		static FPair P = [] {
			FPair Out;
			const TCHAR* Line = FCommandLine::Get();
			Out.bHost = FParse::Param(Line, TEXT("RvPair"));
			Out.bAsked = Out.bHost || FParse::Value(Line, TEXT("RvPair="), Out.Address);
			return Out;
		}();
		return P;
	}
	FString Flag() { return FPaths::ProjectSavedDir() / TEXT("Tests/pair-host-may-close.txt"); }
}

bool RvPairGuest() { return Pair().bAsked && !Pair().bHost; }

/** The lines of the guest are built: the test of the two programs goes on. */
bool RvPairLinesDone(const FString& Report, int32 Passed, int32 Failed)
{
	FPair& P = Pair();
	if (!P.bAsked || P.bHost) return false;
	P.Report += Report;
	P.Report += FString::Printf(TEXT("%s the guest builds a bus line through the host: %d of %d\n"), Failed == 0 && Passed > 0 ? TEXT("ok    ") : TEXT("FAILED"), Passed, Passed + Failed);
	(Failed == 0 && Passed > 0 ? P.Good : P.Bad)++;
	P.Step = EStep::Leaving; P.Time = 0;
	return true;
}

/** True: this frame belongs to the test of two programs, and no other test of the controls runs. */
bool ARvPlayer::PressPair(float Delta)
{
	FPair& P = Pair();
	if (!P.bAsked) return false;
	using ERole = rvui::Together::Role;
	const FString Base = FPaths::ProjectSavedDir() / TEXT("Tests") / ((TestName.IsEmpty() ? FString(TEXT("pair")) : TestName) + TEXT("-pair")); // The lines write their own report.
	rvui::GameLoop& Game = World->Loop();
	rvui::Together& T = Game.together;
	const ERole Role = T.Is();
	const bool bWorld = Game.Now() != nullptr && !World->Evening->Now.bMenu && !World->Evening->Now.bCovers;
	P.Time += Delta; P.Whole += Delta;
	auto Line = [&](bool bGood, const FString& Text) {
		P.Report += (bGood ? TEXT("ok     ") : TEXT("FAILED ")) + Text + TEXT("\n");
		(bGood ? P.Good : P.Bad)++;
		UE_LOG(LogTemp, Display, TEXT("Riverfold pair: %s %s"), bGood ? TEXT("ok") : TEXT("FAILED"), *Text);
		FFileHelper::SaveStringToFile(P.Report, *(Base + TEXT(".txt")));
	};
	auto Go = [&](EStep To) { P.Step = To; P.Time = 0; };
	auto End = [&](const TCHAR* Why) {
		P.Report += FString::Printf(TEXT("%d of %d checks are ok\n"), P.Good, P.Good + P.Bad);
		FFileHelper::SaveStringToFile(P.Report, *(Base + TEXT(".txt")));
		Go(EStep::Done);
		bKeys = false;
		RvQuit(Why);
	};
	if (P.Step == EStep::Done) return true;
	if (P.Whole > 520) { Line(false, FString::Printf(TEXT("the test took too long, it was at step %d"), int32(P.Step))); End(TEXT("the test took too long")); return true; }

	if (P.bHost)
	{
		if (!P.bOpen)
		{
			if (!bWorld || P.Time < 3) return true;
			IFileManager::Get().Delete(*Flag());
			const std::string Wrong = T.Open();
			Line(Wrong.empty() && T.Is() == ERole::Open, FString::Printf(TEXT("the host opens its game for others %s"), UTF8_TO_TCHAR(Wrong.c_str())));
			T.Speed(1000); // So that the bus of the guest arrives within the time of the test.
			P.bOpen = true; P.Time = 0;
			if (!Wrong.empty()) End(TEXT("the test is done"));
			return true;
		}
		if (FPaths::FileExists(Flag()))
		{
			Line(Role == ERole::Open && bWorld, TEXT("the host is still playing when the guest has left and come back"));
			End(TEXT("the test is done"));
		}
		return true;
	}

	switch (P.Step)
	{
	case EStep::Start:
	{
		if (!bWorld || P.Time < 3) return true;
		const std::string Wrong = T.Join(TCHAR_TO_UTF8(*P.Address));
		Line(Wrong.empty(), FString::Printf(TEXT("the guest asks to join %s %s"), *P.Address, UTF8_TO_TCHAR(Wrong.c_str())));
		if (!Wrong.empty()) { End(TEXT("the test is done")); return true; }
		Go(EStep::Joining);
		return true;
	}
	case EStep::Joining:
		if (Role == ERole::Guest && bWorld && P.Time > 2) { Line(true, FString::Printf(TEXT("the guest is in the world of the host after %.0f s, as player %d"), P.Time, int32(T.Player()))); World->Do(rv::EconomyCommand{rv::StartCompany{}}); Go(EStep::Company); }
		else if (P.Time > 90) { Line(false, FString::Printf(TEXT("the guest is in the world of the host: role %d, \"%s\""), int32(Role), UTF8_TO_TCHAR(T.Status().c_str()))); End(TEXT("the test is done")); }
		return true;
	case EStep::Company:
		if (T.Company() != 0 && P.Time > 1) { Line(true, FString::Printf(TEXT("the guest has a company of its own: number %d"), int32(T.Company()))); Go(EStep::Lines); }
		else if (P.Time > 20) { Line(false, TEXT("the guest has a company of its own")); End(TEXT("the test is done")); }
		return true;
	case EStep::Lines:
		if (Role != ERole::Guest) { Line(false, FString::Printf(TEXT("the guest stays in the game while it builds: \"%s\""), UTF8_TO_TCHAR(T.Status().c_str()))); End(TEXT("the test is done")); return true; }
		return false; // RvLineTest.cpp builds the line, and calls RvPairLinesDone.
	case EStep::Leaving:
		if (P.Time < 1) return true;
		if (Role == ERole::Guest) { if (P.Time < 1.5) { CloseUi(); Game.Leave(); P.Time = 1.5; } return true; }
		if (Role == ERole::Alone && World->Evening->Now.bMenu && !World->Evening->Now.bCovers && P.Time > 4 && P.Time < 30) { Line(true, TEXT("leaving shows the menu, with the own game behind it")); Game.Back(); P.Time = 30; return true; }
		if (bWorld && Role == ERole::Alone && P.Time > 4)
		{
			Line(T.Company() == 1, FString::Printf(TEXT("leaving brings the own world back, with company %d"), int32(T.Company())));
			Game.Back();
			const std::string Wrong = T.Join(TCHAR_TO_UTF8(*P.Address));
			Line(Wrong.empty(), FString::Printf(TEXT("the guest asks to come back %s"), UTF8_TO_TCHAR(Wrong.c_str())));
			Go(EStep::Back);
		}
		else if (P.Time > 60) { Line(false, FString::Printf(TEXT("leaving brings the own world back: role %d"), int32(Role))); End(TEXT("the test is done")); }
		return true;
	case EStep::Back:
		if (Role == ERole::Guest && bWorld && P.Time > 2)
		{
			Line(true, FString::Printf(TEXT("the guest is back after %.0f s, with company %d"), P.Time, int32(T.Company())));
			FFileHelper::SaveStringToFile(FString(TEXT("close")), *Flag());
			Go(EStep::HostGoes);
		}
		else if (P.Time > 90) { Line(false, FString::Printf(TEXT("the guest is back: role %d, \"%s\""), int32(Role), UTF8_TO_TCHAR(T.Status().c_str()))); FFileHelper::SaveStringToFile(FString(TEXT("close")), *Flag()); End(TEXT("the test is done")); }
		return true;
	case EStep::HostGoes:
		if (T.Ended() || Role != ERole::Guest) { Line(true, FString::Printf(TEXT("the host closes, and the guest hears it after %.0f s: \"%s\""), P.Time, UTF8_TO_TCHAR(T.Status().c_str()))); CloseUi(); Game.Leave(); Go(EStep::Home); }
		else if (P.Time > 60) { Line(false, TEXT("the host closes, and the guest hears it")); End(TEXT("the test is done")); }
		return true;
	case EStep::Home:
		if (bWorld && Role == ERole::Alone && P.Time > 3) { Line(true, TEXT("and the guest plays on in its own world")); End(TEXT("the test is done")); }
		else if (World->Evening->Now.bMenu && P.Time > 3 && P.Time < 3.5) Game.Back();
		else if (P.Time > 60) { Line(false, FString::Printf(TEXT("and the guest plays on in its own world: role %d"), int32(Role))); End(TEXT("the test is done")); }
		return true;
	default: return true;
	}
}

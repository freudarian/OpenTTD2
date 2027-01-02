/* What the game does while a picture takes too long. Only with -RvSlow: a thread of its own looks at the clock. When a frame lasts longer than 35 ms, it asks the engine where the thread of the game is at
 * that moment, and the threads that draw, again and again until the frame ends. The lines "pause" in Saved/slow.txt then name the functions, the innermost first. So one run tells what held the picture up,
 * also when it is a part of the engine, a file or a lock. The names need the .pdb file of the program: Riverfold-Win64-Shipping.pdb in Game/Binaries/Win64, or beside the .exe. Without it there are numbers. */
#include "RvWorld.h"
#include "RvEvening.h"
#include "Async/Async.h"
#include "HAL/PlatformProcess.h"
#include "HAL/PlatformStackWalk.h"
#include "HAL/PlatformTLS.h"
#include "HAL/RunnableThread.h"
#include "HAL/ThreadManager.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreDelegates.h"
#include "Misc/Paths.h"

namespace
{
	constexpr double LONG_FRAME = 0.035; ///< Seconds. As the line "long frame".
	constexpr int32 DEEP = 48, SAMPLES = 10, TOLD = 400; ///< Calls on a thread, looks at one frame, and frames that are told.
	struct FLook { double After = 0; uint64 At[3][DEEP] = {}; uint32 Count[3] = {}; };
	struct FCrew { int32 Number = 1, After = 0; FLook Look; };           ///< The same place on so many of the threads that help.
	struct FWatch
	{
		std::atomic<double> Beat{0};    ///< When the frame of now began. 0: nobody watches.
		std::atomic<uint64> Frame{0};
		std::atomic<uint32> Game{0};    ///< The number of the thread of the game.
		std::atomic<bool> bStop{false};
		TFuture<void> Thread;
	};
	FWatch* GWatch = nullptr; // Never deleted.

	/** Names of the functions, the innermost first. A function that calls itself stands there once. */
	FString Names(const uint64* At, uint32 Count)
	{
		static FProgramCounterSymbolInfo Is; // Large. Only this thread uses it.
		FString Text, Last;
		int32 Told = 0;
		for (uint32 i = 0; i < Count && Told < 24; i++)
		{
			if (!At[i]) continue;
			Is = FProgramCounterSymbolInfo();
			FPlatformStackWalk::ProgramCounterToSymbolInfo(At[i], Is);
			FString One = ANSI_TO_TCHAR(Is.FunctionName);
			if (One.IsEmpty()) One = FString::Printf(TEXT("%s+%llx"), *FPaths::GetCleanFilename(ANSI_TO_TCHAR(Is.ModuleName)), Is.OffsetInModule);
			else if (Is.LineNumber > 0) One += FString::Printf(TEXT(":%d"), Is.LineNumber);
			if (One == Last) continue;
			Last = One;
			Text += (Told++ ? TEXT(" < ") : TEXT("")) + One.Left(120);
		}
		return Text;
	}

	void Watch(FWatch& W)
	{
		TArray<FLook> Looks;
		double Seen = 0, Next = LONG_FRAME;
		uint64 Frame = 0;
		int32 Frames = 0;
		TArray<FCrew> Crews;
		uint32 Threads[3] = {}; // The game, the one that draws, and the one that talks to the graphics card.
		while (!W.bStop)
		{
			FPlatformProcess::Sleep(0.008f);
			const double Beat = W.Beat;
			if (Beat != Seen)
			{
				if (Looks.Num() && Frames++ < TOLD)
				{
					static const TCHAR* const Who[] = {TEXT("game"), TEXT("draws"), TEXT("card")};
					FString Before[3];
					for (const FLook& L : Looks) for (int32 k = 0; k < 3; k++)
					{
						if (!L.Count[k]) continue;
						const FString Is = Names(L.At[k], L.Count[k]);
						RvSlowSay(FString::Printf(TEXT("pause in frame %llu, after %.0f ms, %s: %s"), Frame, L.After * 1000, Who[k], Is == Before[k] ? TEXT("the same") : *Is));
						Before[k] = Is;
					}
				}
				for (const FCrew& C : Crews) RvSlowSay(FString::Printf(TEXT("pause in frame %llu, after %d ms, %d helpers: %s"), Frame, C.After, C.Number, *Names(C.Look.At[0], C.Look.Count[0])));
				Crews.Reset();
				Looks.Reset();
				Seen = Beat; Frame = W.Frame; Next = LONG_FRAME;
			}
			if (Seen <= 0 || Frames >= TOLD || Looks.Num() >= SAMPLES) continue;
			const double Lasts = FPlatformTime::Seconds() - Seen;
			if (Lasts < Next) continue;
			Next = Lasts * 1.3; // 35, 46, 59, 77, 100, 130, 170, 220, 290, 370 ms.
			Threads[0] = W.Game;
			if (!Threads[1] || !Threads[2]) FThreadManager::Get().ForEachThread([&Threads](uint32 Id, FRunnableThread* Thread) {
				if (!Thread) return;
				if (Thread->GetThreadName().StartsWith(TEXT("RenderThread"))) Threads[1] = Id;
				if (Thread->GetThreadName().StartsWith(TEXT("RHIThread"))) Threads[2] = Id;
			});
			FLook& L = Looks.AddDefaulted_GetRef();
			L.After = Lasts;
			for (int32 k = 0; k < 3; k++) if (Threads[k] && W.Beat == Seen) L.Count[k] = FMath::Min(uint32(DEEP), FPlatformStackWalk::CaptureThreadStackBackTrace(Threads[k], L.At[k], DEEP, nullptr));
			/* Long after that also the threads that help, once, and the two that send work to the card and hear when it is done: in the first start of 42 a frame of 400 ms waited for those, while all that help were idle. */
			if (Lasts < 0.1 || Crews.Num()) continue;
			TArray<uint32> Helpers;
			FThreadManager::Get().ForEachThread([&Helpers](uint32 Id, FRunnableThread* Thread) { if (Thread) for (const TCHAR* Name : {TEXT("Worker"), TEXT("RHISubmission"), TEXT("RHIInterrupt")}) if (Thread->GetThreadName().Contains(Name)) { Helpers.Add(Id); break; } });
			for (const uint32 Id : Helpers)
			{
				if (W.Beat != Seen) break;
				FCrew One;
				One.After = int32(Lasts * 1000);
				One.Look.Count[0] = FMath::Min(uint32(DEEP), FPlatformStackWalk::CaptureThreadStackBackTrace(Id, One.Look.At[0], DEEP, nullptr));
				FCrew* Same = Crews.FindByPredicate([&](const FCrew& C) { return FMemory::Memcmp(C.Look.At[0], One.Look.At[0], sizeof(One.Look.At[0])) == 0; });
				if (Same) Same->Number++; else Crews.Add(One);
			}
		}
	}
}

void RvBeat(bool bWatch)
{
	static const bool bSlow = FParse::Param(FCommandLine::Get(), TEXT("RvSlow")) && !FParse::Param(FCommandLine::Get(), TEXT("RvNoPause"));
	if (!bSlow) return;
	if (!GWatch)
	{
		GWatch = new FWatch;
		FPlatformStackWalk::InitStackWalking(); // Reads the names, which takes long: here it is behind the loading picture.
		GWatch->Game = FPlatformTLS::GetCurrentThreadId();
		GWatch->Thread = Async(EAsyncExecution::Thread, [W = GWatch] { Watch(*W); });
		RvBeforeEnd([] { GWatch->bStop = true; GWatch->Thread.Wait(); });
		/* What the game's thread reads at once, instead of asking for it early. */
		FCoreDelegates::OnSyncLoadPackage.AddLambda([](const FString& What) { if (GWatch->Beat > 0 && IsInGameThread()) RvSlowSay(TEXT("reads at once: ") + What); });
		FCoreDelegates::OnAsyncLoadingFlush.AddLambda([] { if (GWatch->Beat > 0 && IsInGameThread()) RvSlowSay(TEXT("waits for everything that is being read")); });
	}
	GWatch->Frame = GFrameCounter;
	GWatch->Beat = bWatch ? FPlatformTime::Seconds() : 0;
}

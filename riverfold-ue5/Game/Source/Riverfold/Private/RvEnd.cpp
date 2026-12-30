/* The end of the program. Every way to quit comes through RvQuit. In a test it also writes how far the end came, in Saved/Tests/end.txt: one line for each part, written at once,
 * so the last line tells after what the program broke, also when the log was closed already. See "When the game closes" in Docs/next-build.md. */
#include "RvEvening.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreDelegates.h"
#include "Misc/Paths.h"
#include "HAL/PlatformStackWalk.h"
#if PLATFORM_WINDOWS
#include "Windows/AllowWindowsPlatformTypes.h"
#include <windows.h>
#include "Windows/HideWindowsPlatformTypes.h"
#endif
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <fstream>

std::atomic<bool> GRvEngineGoes{false};

/* Both are never deleted: they are used until the last moment. */
static std::filesystem::path* GEndFile = nullptr;
static std::terminate_handler GOldTerminate = nullptr;

void RvEndMark(const char* Text)
{
	if (!GEndFile) return;
	std::ofstream Out(*GEndFile, std::ios::app);
	Out << Text << "\n";
}

/** One of the many objects that the program itself deletes at the very end. */
struct FRvLastOne { ~FRvLastOne() { RvEndMark("the static objects of the game go"); } };
static FRvLastOne GLastOne;

#if PLATFORM_WINDOWS
/** In a test: the first thing that goes wrong, with the place where. An error that leaves the loop of the engine makes it close, and what breaks while closing would hide it otherwise. */
static LONG WINAPI RvFirstFault(EXCEPTION_POINTERS* Info)
{
	static std::atomic<int> Count{0};
	const DWORD Code = Info->ExceptionRecord->ExceptionCode;
	if (Code != 0xE06D7363 && Code != EXCEPTION_ACCESS_VIOLATION && Code != EXCEPTION_STACK_OVERFLOW && Code != EXCEPTION_INT_DIVIDE_BY_ZERO && Code != EXCEPTION_ILLEGAL_INSTRUCTION) return EXCEPTION_CONTINUE_SEARCH;
	if (Count++ >= 2) return EXCEPTION_CONTINUE_SEARCH;
	char Line[600];
	snprintf(Line, sizeof(Line), "BROKEN: error %08lx at", static_cast<unsigned long>(Code));
	RvEndMark(Line);
	/* What kind of thing was thrown, and what it says when it is one of the standard library. */
	const EXCEPTION_RECORD& R = *Info->ExceptionRecord;
	if (Code == 0xE06D7363 && R.NumberParameters >= 4 && R.ExceptionInformation[1] && R.ExceptionInformation[2])
	{
		const uint8* Base = reinterpret_cast<const uint8*>(R.ExceptionInformation[3]);
		const int32* Throw = reinterpret_cast<const int32*>(R.ExceptionInformation[2]);
		const int32* Kinds = reinterpret_cast<const int32*>(Base + Throw[3]);
		for (int32 i = 0; i < Kinds[0] && i < 8; i++)
		{
			const int32* Kind = reinterpret_cast<const int32*>(Base + Kinds[1 + i]);
			const char* Name = reinterpret_cast<const char*>(Base + Kind[1]) + 16;
			snprintf(Line, sizeof(Line), "   thrown: %s", Name);
			RvEndMark(Line);
			if (strcmp(Name, ".?AVexception@std@@") == 0)
			{
				const std::exception* What = reinterpret_cast<const std::exception*>(reinterpret_cast<const uint8*>(R.ExceptionInformation[1]) + Kind[2]);
				snprintf(Line, sizeof(Line), "   it says: %s", What->what());
				RvEndMark(Line);
			}
		}
	}
	if (Code == EXCEPTION_STACK_OVERFLOW) return EXCEPTION_CONTINUE_SEARCH;
	uint64 Where[48];
	const uint32 Depth = FPlatformStackWalk::CaptureStackBackTrace(Where, UE_ARRAY_COUNT(Where));
	for (uint32 i = 0; i < Depth; i++)
	{
		ANSICHAR Text[1024];
		Text[0] = 0;
		FPlatformStackWalk::ProgramCounterToHumanReadableString(int32(i), Where[i], Text, sizeof(Text));
		RvEndMark(Text);
	}
	return EXCEPTION_CONTINUE_SEARCH;
}
#endif

void RvBeforeEnd(TFunction<void()> Do) { FCoreDelegates::OnEnginePreExit.AddLambda([Do = MoveTemp(Do)] { if (Do) Do(); }); }

void RvWatchEnd(bool bTest)
{
	static bool bOnce = false;
	if (bOnce) return;
	bOnce = true;
	/* From here on the buffers of the land stay where they are: the graphics card goes away with the program, and nobody can give them back to it later. With -RvFreeAtEnd as before, to compare. */
	const bool bFree = FParse::Param(FCommandLine::Get(), TEXT("RvFreeAtEnd"));
	FCoreDelegates::OnEnginePreExit.AddLambda([bFree] { GRvEngineGoes = !bFree; RvEndMark("the engine begins to close"); });
	if (!bTest) return;
	GEndFile = new std::filesystem::path(*FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Tests/end.txt")));
	std::error_code Ignored;
	std::filesystem::create_directories(GEndFile->parent_path(), Ignored);
	std::filesystem::remove(*GEndFile, Ignored);
	RvEndMark("the game runs");
#if PLATFORM_WINDOWS
	AddVectoredExceptionHandler(1, RvFirstFault);
#endif
	FCoreDelegates::OnPreExit.AddLambda([] { RvEndMark("the engine lets go of its parts"); });
	FCoreDelegates::OnExit.AddLambda([] { RvEndMark("the engine is closed, its objects go"); });
	std::atexit([] { RvEndMark("the program itself ends"); });
	GOldTerminate = std::set_terminate([] { RvEndMark("BROKEN: a thread or an object ended the program"); if (GOldTerminate) GOldTerminate(); std::abort(); });
}

void RvQuit(const TCHAR* Who)
{
	/* Only once: more than one request can break the end of the engine. */
	static bool bAsked = false;
	if (bAsked) return;
	bAsked = true;
	UE_LOG(LogTemp, Display, TEXT("Riverfold closes: %s"), Who);
	RvEndMark("asked to close");
	FGenericPlatformMisc::RequestExit(false, Who);
}

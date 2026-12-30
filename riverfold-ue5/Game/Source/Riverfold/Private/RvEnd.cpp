/* The end of the program. Every way to quit comes through RvQuit. In a test it also writes how far the end came, in Saved/Tests/end.txt: one line for each part, written at once,
 * so the last line tells after what the program broke, also when the log was closed already. See "When the game closes" in Docs/next-build.md. */
#include "RvEvening.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreDelegates.h"
#include "Misc/Paths.h"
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

void RvBeforeEnd(TFunction<void()> Do) { FCoreDelegates::OnEnginePreExit.AddLambda([Do = MoveTemp(Do)] { Do(); }); }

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

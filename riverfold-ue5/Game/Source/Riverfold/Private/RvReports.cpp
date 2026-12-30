/* What happened before the game stopped, in a file on the computer of the player. Nothing is sent. The file itself is plain C++ in Ui/src/black_box.cpp, with a test. See Docs/reports.md. */
#include "RvPlayer.h"
#include "RvOwn.h"
#include "RvWorld.h"
#include "CoreGlobals.h"
#include "DynamicRHI.h"
#include "HAL/PlatformMemory.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformProcess.h"
#include "Misc/CoreDelegates.h"
#include "Misc/Paths.h"
#include "RHIGlobals.h"
#include "rvui/black_box.h"
#include "rvui/game.h"

namespace
{
	std::unique_ptr<rvui::BlackBox> GBox;
	/* For the handler of a crash, which may ask for no memory. */
	std::filesystem::path::value_type GBoxFile[1024];
	char GBoxText[16384];

	void OnBreakdown()
	{
		int32 i = 0;
		for (; i < int32(UE_ARRAY_COUNT(GBoxText)) - 1 && GErrorHist[i]; i++) GBoxText[i] = GErrorHist[i] < 128 ? char(GErrorHist[i]) : '?';
		GBoxText[i] = 0;
		rvui::BlackBox::Crash(GBoxFile, GBoxText);
	}
	std::string Line(const FString& Text) { return TCHAR_TO_UTF8(*Text); }
}

/** What the window Reports shows. */
void RvFillReports()
{
	if (!GBox) return;
	RvShelf().reports = GBox->Reports();
	RvShelf().stopped = !GBox->Stopped().empty();
}

/** At the start of the program. True: the last time did not end well. */
bool RvBeginBox(const std::string& Version, bool bTest)
{
	const FString Folder = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / (bTest ? TEXT("Tests/Reports") : TEXT("Reports")));
	const FPlatformMemoryConstants& Memory = FPlatformMemory::GetConstants();
	GBox = std::make_unique<rvui::BlackBox>(std::filesystem::path(*Folder), std::vector<std::string>{
		"Program: " + Version,
		Line(TEXT("Computer: ") + FPlatformMisc::GetCPUBrand().TrimStartAndEnd() + TEXT(", ") + GRHIAdapterName + TEXT(", driver ") + GRHIAdapterUserDriverVersion),
		Line(FString::Printf(TEXT("Memory: %.0f GB. System: %s"), double(Memory.TotalPhysical) / (1024.0 * 1024 * 1024), *FPlatformMisc::GetOSVersion()))});
	const auto& File = GBox->File().native();
	if (File.size() < UE_ARRAY_COUNT(GBoxFile))
	{
		std::copy(File.begin(), File.end(), GBoxFile);
		GBoxFile[File.size()] = 0;
		FCoreDelegates::OnHandleSystemError.AddStatic(&OnBreakdown);
	}
	RvFillReports();
	return !GBox->Stopped().empty();
}
/** At the very end, when everything is saved. */
void RvEndBox() { if (GBox) GBox->Goodbye(); GBoxFile[0] = 0; }

void RvNote(const FString& What) { if (GBox) GBox->Note(Line(What)); }
void RvNoteDeed(const rv::Command& What) { if (GBox) GBox->Before(What); }
void RvNoteRefused(const std::string& Why) { if (GBox) GBox->Refused(Why); }

/** What the buttons of the window do. A text is what went wrong. */
FString RvDoReports(const rvui::Act& Act)
{
	if (!GBox) return TEXT("There is no folder for reports");
	FString Why;
	if (Act.reports == rvui::Act::Reports::Drop && !GBox->Drop(Act.report)) Why = TEXT("It cannot be thrown away on this computer.");
	if (Act.reports == rvui::Act::Reports::Write && GBox->Report().empty()) Why = TEXT("It cannot be written on this computer.");
	if (Why.IsEmpty() && Act.reports != rvui::Act::Reports::Drop) FPlatformProcess::ExploreFolder(*RvPathText(GBox->Folder()));
	RvFillReports();
	return Why;
}

// Models and sounds that the add-ons of a game bring. The files are read and checked in rvui/own.h, on a worker. See Docs/own-looks.md.
#pragma once
#include "CoreMinimal.h"
#include "RvSim.h"
#include "rv/addon.h"
#include "rvart/street.h"
#include <filesystem>
#include <vector>

/** The number of the piece that shows this thing, for ARvWorld::PieceMeshes. 0: it has no model of its own, or not yet. Works on any thread. */
int32 RvOwnPiece(rv::Good What, int32 Number);
/** Its size in metres, for pieces that are laid along a line. Works on any thread. */
struct FRvOwnSize { double Along = 0, Across = 0, Low = 0, High = 0; };
FRvOwnSize RvOwnSize(int32 Piece);
/** Such a piece at its place. x forwards. */
rv::art::Placement RvOwnAt(int32 Piece, const rv::art::Frame& Frame, const rv::art::V3& Company);
/** A train or road vehicle: its body first, then its wheels, turned as far as it has gone. Travelled: below 0 for one that runs backwards. Only on the thread of the game. */
void RvOwnDrives(int32 Piece, const rv::art::Frame& Frame, const rv::art::V3& Company, double Travelled, std::vector<rv::art::Placement>& Out);

/** The path as text. On Windows its letters are those of Unreal already, elsewhere they are UTF-8. */
inline FString RvPathText(const std::filesystem::path& Path)
{
#if PLATFORM_WINDOWS
	return FString(Path.c_str());
#else
	return FString(UTF8_TO_TCHAR(Path.c_str()));
#endif
}
/** The folders with add-ons on this computer, the one for files from a host among them. */
std::vector<std::filesystem::path> RvAddOnRoots();

/** A sound of an add-on, unpacked. It never changes, and many can play it at once. */
struct FRvOwnTone
{
	int32 Rate = 44100, Channels = 1;
	TArray<int16> Samples;
	double Seconds() const { return double(Samples.Num()) / FMath::Max(1, Channels) / FMath::Max(1, Rate); }
};

/* One world after the other in the same program, without a person and without the mouse: does it break, how long does each one take, and does the memory come back?
 *     -RvTest=worlds -RvWorlds=10 -RvOpen=rich        the saved game Saved/Tests/SaveGames/rich.riverfold; without -RvOpen the world of the command line
 * It saves the first world and loads it again and again. In between it makes two new worlds, goes to the menu first, and stops a loading halfway to begin it again.
 * Scripts/dev.sh version runs it. The report is Saved/Tests/worlds.txt, written after each line, so that it also tells how far a run came that broke.
 * A new world brings a new level and so a new player, so what the test remembers is not a part of the player. */
#include "RvPlayer.h"
#include "RvWorld.h"
#include "RvEvening.h"
#include "Engine/Engine.h"
#include "HAL/PlatformMemory.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

using namespace rv;

namespace
{
	/** What comes next, by the number of the world. */
	enum class ENext : uint8 { Load, New, FromMenu, Stopped };
	struct FManyWorlds
	{
		int32 Want = 0;                      ///< So many after the first. 0: not asked for.
		int32 Round = -1;                    ///< Of the world that is there now. 0: the first.
		uint32 Number = 0;                   ///< GameLoop::Number of it.
		double Time = 0, Asked = 0;          ///< Seconds in this world, and when the next one was asked for.
		int32 Step = 0;
		bool bNew = false;                   ///< This one is a new world, not the saved one.
		int32 Edges = 0, Vehicles = 0;       ///< Of the saved one.
		TArray<double> Used, Took;           ///< Megabytes in the saved world, each time, and seconds until each world was there.
		FString Report;
		int32 Good = 0, Bad = 0;
	};
	FManyWorlds& Many()
	{
		static FManyWorlds W = [] { FManyWorlds Out; FParse::Value(FCommandLine::Get(), TEXT("RvWorlds="), Out.Want); return Out; }();
		return W;
	}
}

/** True: this frame belongs to the test of many worlds. */
bool ARvPlayer::TryWorlds(float Delta)
{
	FManyWorlds& W = Many();
	if (W.Want <= 0) return false;
	rvui::GameLoop& Game = World->Loop();
	const FRvMoment& Now = World->Now();
	const FString File = FPaths::ProjectSavedDir() / TEXT("Tests") / TestName + TEXT(".txt");
	auto Say = [&](const FString& Text) { W.Report += Text + TEXT("\n"); UE_LOG(LogTemp, Display, TEXT("Riverfold worlds: %s"), *Text); FFileHelper::SaveStringToFile(W.Report, *File); };
	auto Check = [&](bool bGood, const FString& Text) { (bGood ? W.Good : W.Bad)++; Say((bGood ? TEXT("ok     ") : TEXT("FAILED ")) + Text); };
	auto End = [&] {
		if (W.Used.Num() > 2)
		{
			/* The first loading fills what is kept for all worlds, so it counts from there. */
			const double More = W.Used.Last() - W.Used[1], Each = More / (W.Used.Num() - 2);
			Check(More < FMath::Max(250.0, W.Used[1] * 0.05), FString::Printf(TEXT("no old world is kept: %.0f MB after the first loading, %.0f MB after the last, %.1f MB more for each"), W.Used[1], W.Used.Last(), Each));
		}
		double Longest = 0, Sum = 0;
		for (const double T : W.Took) { Longest = FMath::Max(Longest, T); Sum += T; }
		if (W.Took.Num()) Say(FString::Printf(TEXT("worlds: %d, mean %.1f s, longest %.1f s"), W.Took.Num(), Sum / W.Took.Num(), Longest));
		Say(FString::Printf(TEXT("%d of %d checks are ok"), W.Good, W.Good + W.Bad));
		W.Want = 0;
		RvQuit(TEXT("the test is done"));
	};
	auto Roads = [&] { int32 N = 0; if (Now.Net) for (const EdgePtr& E : Now.Net->edges) N += E != nullptr; return N; };
	auto Vehicles = [&] { return int32(Now.Trains.size()) + Now.Fleet.Num() + Now.Wheels.Num() + Now.Ships.Num() + Now.Planes.Num(); };

	if (W.Round < 0 || Game.Number() != W.Number)
	{
		/* Another world is there, and its loading picture has gone. */
		W.Number = Game.Number();
		W.Round++;
		W.Time = 0; W.Step = 0;
		if (W.Round > 0)
		{
			W.Took.Add(FPlatformTime::Seconds() - W.Asked);
			Say(FString::Printf(TEXT("world %d, %s: %.1f s"), W.Round, W.bNew ? TEXT("a new one") : TEXT("the saved one"), W.Took.Last()));
		}
	}
	/* Some seconds of low flight, so that all that belongs to a world is made and used. */
	W.Time += Delta;
	const Vec2 Home = World->Home();
	Focus = WantedFocus = FVector(Home.x + 150 * FMath::Sin(W.Time * 0.4), Home.y + 150 * FMath::Cos(W.Time * 0.4), 0);
	FocusHeight = World->Surface(Focus.X, Focus.Y);
	Distance = WantedDistance = 60 + 500 * FMath::Abs(FMath::Sin(W.Time * 0.3));
	Yaw = WantedYaw = W.Time * 15; Pitch = WantedPitch = -25;
	PlaceCamera(0);

	switch (W.Step)
	{
		case 0:
			if (W.Time < 5 || (!World->IsComplete() && W.Time < 30)) break;
			GEngine->ForceGarbageCollection(true);
			W.Step = 1; W.Time = 0;
			break;
		case 1:
		{
			if (W.Time < 3) break;
			const double Megabytes = double(FPlatformMemory::GetStats().UsedPhysical) / (1024 * 1024);
			if (W.Round == 0) { W.Edges = Roads(); W.Vehicles = Vehicles(); }
			if (!W.bNew)
			{
				W.Used.Add(Megabytes);
				/* The time goes on meanwhile: towns build streets, and an old vehicle may be sold. */
				Check(Roads() >= W.Edges * 0.95 && Vehicles() >= W.Vehicles * 0.9, FString::Printf(TEXT("world %d has its roads and vehicles: %d and %d, first %d and %d. %.0f MB"), W.Round, Roads(), Vehicles(), W.Edges, W.Vehicles, Megabytes));
			}
			else Check(Now.Net != nullptr && World->IsComplete(), FString::Printf(TEXT("world %d is new and whole: %d roads. %.0f MB"), W.Round, Roads(), Megabytes));
			if (W.Round == 0) Game.QuickSave();
			W.Step = 2; W.Time = 0;
			break;
		}
		case 2:
		{
			if (W.Round == 0 && (W.Time < 2 || World->Evening->Now.bSaving) && W.Time < 60) break;
			if (W.Round == 0 && World->Evening->Now.bSaving) { Check(false, TEXT("the first world is saved within a minute")); End(); break; }
			if (W.Round >= W.Want) { End(); break; }
			const int32 Next = W.Round + 1;
			const ENext How = Next % 4 == 0 && Next < W.Want ? ENext::New : Next % 4 == 2 ? ENext::FromMenu : Next % 4 == 3 ? ENext::Stopped : ENext::Load; // The last one is always the saved one.
			W.bNew = How == ENext::New;
			W.Asked = FPlatformTime::Seconds();
			W.Step = How == ENext::Stopped ? 3 : 4; W.Time = 0;
			if (How == ENext::FromMenu) Game.ToMenu();
			if (How == ENext::New)
			{
				rvui::NewWorld Fresh;
				Fresh.map.seed = uint32(100 + Next); Fresh.map.width = Fresh.map.depth = 8; Fresh.map.first_year = 1960;
				Game.New(std::move(Fresh));
			}
			else Game.QuickLoad();
			break;
		}
		default: break; // The loading picture comes, and then WatchWorlds.
	}
	return true;
}

/** In each frame of the loading picture: once it stops halfway and begins again, and it doesn't wait for ever. */
void ARvPlayer::WatchWorlds()
{
	FManyWorlds& W = Many();
	if (W.Want <= 0 || W.Step < 3 || !World) return;
	const double Waited = FPlatformTime::Seconds() - W.Asked;
	if (W.Step == 3 && Waited > 0.3)
	{
		World->Loop().Cancel();
		World->Loop().QuickLoad();
		W.Step = 4;
	}
	if (Waited < 180) return;
	W.Report += FString::Printf(TEXT("FAILED world %d comes within three minutes\n"), W.Round + 1);
	FFileHelper::SaveStringToFile(W.Report, *(FPaths::ProjectSavedDir() / TEXT("Tests") / TestName + TEXT(".txt")));
	W.Want = 0;
	RvQuit(TEXT("the test is done"));
}

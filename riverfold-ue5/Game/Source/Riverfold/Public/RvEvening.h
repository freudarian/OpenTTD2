// The whole evening: the main menu, continue, a new game, saving, loading and quitting. It lives as long as the program, and holds the world. See Docs/loop.md.
#pragma once
#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "RvSim.h"
#pragma push_macro("PI")
#pragma push_macro("IN")
#pragma push_macro("OUT")
#undef PI
#undef IN
#undef OUT
#include "rvui/loop.h"
#pragma pop_macro("OUT")
#pragma pop_macro("IN")
#pragma pop_macro("PI")
#include "RvEvening.generated.h"

/** What the picture may ask at any moment, also while the rules work. Look() makes it new. */
struct FRvEveningNow
{
	bool bMenu = false;                    ///< The main menu lies over the world.
	bool bCovers = false;                  ///< There is no world to look at: show only the loading screen.
	bool bSaving = false;
	double Done = -1;                      ///< Of making or loading a world, 0 to 1. Below 0: not known.
	FString Text;                          ///< "Loading the game". Empty: nothing is on its way.
	double Pace = 1;                       ///< How fast the time goes. 0: a pause.
	rvui::GameLoop::Menu Offers;
};
struct FRvSaid { FString Text; bool bGood = true; };

/**
 * One thread at a time may use the loop. Beside a frame that is the thread of the rules: ARvWorld::StartStep.
 * So everybody else asks ARvWorld::Loop(), which waits for that step, or looks at Now, which never waits.
 */
UCLASS()
class URvEvening : public UGameInstance
{
	GENERATED_BODY()
public:
	virtual void Init() override;
	virtual void Shutdown() override;
	static URvEvening* Of(const UObject* Context);

	rvui::GameLoop& Loop() { return *Game; }
	bool Runs() const;                     ///< The next step can be made beside the frame: time goes on, and no other world can come in it.
	void Look();                           ///< Copies what the picture needs. Only while no step is under way.

	FRvEveningNow Now;
	TArray<FRvSaid> Said;                  ///< Sentences for the screen. The player empties it.
	std::vector<rvui::Ask> Windows;        ///< Windows that open by themselves. The player empties it.

	/** What commands have changed since the last time: tiles of the land. Of the thread that has the loop. */
	std::vector<int> TakeTiles() { std::vector<int> Out; Out.swap(Tiles); return Out; }
	bool TakeDone() { const bool bWas = bDone; bDone = false; return bWas; } ///< Any command was carried out since the last time.
	std::function<void()> Leaving;         ///< The world goes in a moment. ARvWorld lets go of it here.

	/** A small picture of the screen for the list of saved games. Then does something, such as saving: at the latest half a second later, also without a picture. */
	void Pose(TFunction<void()> Then);
	bool IsPosing() const { return bPosing; } ///< This frame is without windows.
	void Tick(double Seconds);             ///< In each frame, by ARvWorld.
	bool bTest = false;                    ///< Tests save in a folder of their own.

	/** The picture of a saved game, for a window that was made. The PNG, or nothing. */
	std::vector<uint8_t> SavePicture(uint64 Key);
	void KeepPictures(const rvui::Sheet& Sheet); ///< Only for the thread that has the loop.

private:
	std::unique_ptr<rvui::GameLoop> Game;
	std::vector<int> Tiles;
	bool bDone = false, bPosing = false;
	double PosedAt = 0;
	TFunction<void()> AfterPose;
	FDelegateHandle Shot;
	void Posed(int32 Wide, int32 High, const TArray<FColor>& Pixels);
	FCriticalSection PictureLock;
	std::vector<uint8_t> Picture;          ///< The last small picture of the screen.
	std::map<uint64, std::vector<uint8_t>> SavePictures;
};

// The whole evening: the main menu, continue, a new game, saving, loading and quitting. It lives as long as the program, and holds the world. See Docs/loop.md.
#pragma once
#include "CoreMinimal.h"
#include "Async/Future.h"
#include "Engine/GameInstance.h"
#include "RvSim.h"
#pragma push_macro("PI")
#pragma push_macro("IN")
#pragma push_macro("OUT")
#undef PI
#undef IN
#undef OUT
#include "rvui/loop.h"
#include <atomic>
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
	bool bGuest = false;                   ///< In the world of somebody else: commands go to the host, and what they did comes a moment later.
	bool bOthers = false;                  ///< A host or a guest: there is somebody to talk with.
	int32 Unread = 0;                      ///< Lines of the others since the window Chat was open.
	FString Waits;                         ///< Why the time stands still or runs behind, while playing with others. Mostly empty.
};
/** Who sits here: the company, 0 for somebody who only watches, and the number of the player. Alone both are 1. Any thread may ask. */
extern std::atomic<uint8> GRvCompany, GRvSeat;
inline uint8 RvMe() { return GRvCompany; }
inline uint8 RvSeat() { return GRvSeat; }

/* The end of the program: RvEnd.cpp. */
extern std::atomic<bool> GRvEngineGoes;    ///< The engine closes: nothing may be given back to the graphics card now.
void RvQuit(const TCHAR* Who);             ///< The only way to close the program. Who: for the log.
void RvWatchEnd(bool bTest);               ///< Call once at the start. In a test the parts of the end are written down.
void RvBeforeEnd(TFunction<void()> Do);    ///< Does it while all parts of the engine are still there: for what lives as long as the program and holds something of the engine, such as a TFuture.
void RvEndMark(const char* Text);          ///< One line in Saved/Tests/end.txt. Outside tests it does nothing.

struct FRvSaid { FString Text; bool bGood = true; bool bChat = false; };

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
	static FString Shared(); ///< With -RvSlow: how well the threads of the computer share the making of a world.

	rvui::GameLoop& Loop() { return *Game; }
	bool Runs() const;                     ///< The next step can be made beside the frame: time goes on, and no other world can come in it.
	void Look();                           ///< Copies what the picture needs. Only while no step is under way.

	FRvEveningNow Now;
	/** What became of a command that went to the host. The player empties it. */
	struct FAnswer { uint32 Number = 0; rv::Result Result; };
	std::vector<FAnswer> Answers;
	uint32 Visit = 0;                        ///< Another number each time when the player joins, leaves, or loses the line. Commands are counted from the beginning again then, so an old answer must not reach a new click.
	std::vector<std::string> Answered;       ///< What a server said to what was typed in that console.
	std::vector<rv::online::Chat> Heard;   ///< Lines of the chat for the console of makers, which empties it.
	std::string Program;                   ///< What this program calls itself when it looks for others.
	TArray<FRvSaid> Said;                  ///< Sentences for the screen. The player empties it.
	std::vector<rvui::Ask> Windows;        ///< Windows that open by themselves. The player empties it.

	/** What commands have changed since the last time: tiles of the land. Of the thread that has the loop. */
	std::vector<int> TakeTiles() { std::vector<int> Out; Out.swap(Tiles); return Out; }
	bool TakeDone() { const bool bWas = bDone; bDone = false; return bWas; } ///< Any command was carried out since the last time.
	bool TakeTurned() { const bool bWas = bTurned; bTurned = false; return bWas; } ///< Another copy of the same world is seen since the last time: the show behind the menu began or ended.
	std::function<void()> Leaving;         ///< The world goes in a moment. ARvWorld lets go of it here.
	std::function<void()> Turning;         ///< From now on GameLoop::Seen() is another one. The old one stays for a while.

	/** A small picture of the screen for the list of saved games. Then does something, such as saving: at the latest half a second later, also without a picture. */
	void Pose(TFunction<void()> Then);
	bool IsPosing() const { return bPosing && PosedAt > 0; } ///< This frame is without windows.
	void Tick(double Seconds);             ///< In each frame, by ARvWorld.
	bool bStopped = false;                 ///< The last time did not end well, and the player does not know yet.
	rvui::GameLoop::Busy Noted = rvui::GameLoop::Busy::No; ///< For the report: see RvReports.cpp.
	double NextNote = 0;
	bool bTest = false;                    ///< Tests save in a folder of their own.

	TSharedPtr<struct FStreamableManager> Reader; ///< Reads files of the game beside the frames.
	/** The picture of a saved game, for a window that was made. The PNG, or nothing. */
	std::vector<uint8_t> SavePicture(uint64 Key);
	void KeepPictures(const rvui::Sheet& Sheet); ///< Only for the thread that has the loop.

private:
	/* All models and materials: asked for at once when the program starts, read beside the saved game, and kept while levels come and go.
	 * Without this each new level threw them away and read them again, one after the other. -RvNoEarly: as before. */
	TSharedPtr<struct FStreamableHandle> Early;
	void KeepPlayer(bool bNow);            ///< The name, choices and tickets of the player, in a file of their own.
	FString PlayerFile;
	std::vector<uint8_t> KeptPlayer;
	double SincePlayer = 0;                ///< When it was looked at.
	std::unique_ptr<rvui::GameLoop> Game;
	std::vector<int> Tiles;
	bool bDone = false, bTurned = false, bFiles = false, bPosing = false;
	int32 WasHere = -1;                      ///< Role and end, in the last frame.
public:
	uint32 Files = 0;                        ///< So often a host has given files of an add-on: ARvWorld::UpdateOwn reads them.
private:
	double PosedAt = 0;
	TFunction<void()> AfterPose;
	FDelegateHandle Shot;
	TFuture<std::vector<uint8_t>> Packing; ///< The small picture of now, on its way to a PNG.
	void Posed(int32 Wide, int32 High, const TArray<FColor>& Pixels);
	FCriticalSection PictureLock;
	std::vector<uint8_t> Picture;          ///< The last small picture of the screen.
	std::map<uint64, std::vector<uint8_t>> SavePictures;
};

/** Epic's relay, for playing together where no router lets anybody in. Null: this game was built without the codes for it. RvEpic.cpp. */
std::unique_ptr<rv::online::Bridge> RvRelay();

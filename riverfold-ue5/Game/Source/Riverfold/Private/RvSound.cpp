// What the player hears: the rules say which sounds go on around the camera, and this plays them.
#include "RvWorld.h"
#include "RvOwn.h"
#include "RvNear.h"
#include "RvEvening.h"
#include "Components/AudioComponent.h"
#include "Engine/StreamableManager.h"
#include "Sound/SoundWave.h"
#include "Sound/SoundWaveProcedural.h"
#include "Async/Async.h"
#include "Misc/CoreDelegates.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformProcess.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Paths.h"
#include "rvui/own_music.h"
#include "rvui/music.h"

using namespace rv;

/** How loud each group is, and all together. Later from the settings. */
static const float GROUPS[] = {0.85f, 0.6f, 0.65f, 0.85f, 0.75f};
/** -RvSoundQuiet plays everything so softly that nobody hears it, to test on a computer where somebody works. */
static float AllLoud() { static const float Is = FParse::Param(FCommandLine::Get(), TEXT("RvSoundQuiet")) ? 0.002f : 0.8f; return Is; }
#define ALL AllLoud()
/* What the player chose, from 0 to 10: all sounds first, then each group. Kept in the settings file of the game. */
int32 GRvLoud[6] = {10, 10, 10, 10, 10, 10};
/* The music has a volume of its own, from 0 to 10, a switch, and a wish for the next song. */
rvui::Taste GRvTaste;
rv::Jukebox& RvJukebox()
{
	static rv::Jukebox Box(uint32(FDateTime::Now().GetTicks() / ETimespan::TicksPerSecond));
	return Box;
}
FString GRvSong;

/* The player's own songs: MP3 files in the folder MP3 beside the program. See Docs/atmosphere.md. */
static std::shared_ptr<rvui::OwnMusic> GMine;
static TFuture<void> GLooking;
static bool GIsLooking = false;
std::shared_ptr<rvui::OwnMusic> RvOwnMusic()
{
	if (GMine) return GMine;
	/* Beside the program that the player starts. In the editor there is no such place, and on a Mac the program may write only in its own folder. With -RvMp3= a test names another folder. */
	FString Folder = FPaths::RootDir() / TEXT("MP3");
#if WITH_EDITOR || PLATFORM_MAC
	Folder = FPaths::ProjectSavedDir() / TEXT("MP3");
#endif
	FParse::Value(FCommandLine::Get(), TEXT("RvMp3="), Folder);
	if (!IFileManager::Get().MakeDirectory(*Folder, true)) Folder = FPaths::ProjectSavedDir() / TEXT("MP3"); // Where Windows lets nobody write.
	GMine = std::make_shared<rvui::OwnMusic>(std::filesystem::path(*FPaths::ConvertRelativePathToFull(Folder)));
	UE_LOG(LogTemp, Display, TEXT("Riverfold music: the folder for own songs is %s"), *RvPathText(GMine->Folder()));
	RvBeforeEnd([] { GMine->Stop(); if (GIsLooking) GLooking.Wait(); GLooking = {}; GIsLooking = false; });
	return GMine;
}
/** One own song that plays: a worker reads the file, and the sound takes from it without waiting. */
struct FRvOwnPlay
{
	std::unique_ptr<rvui::Feed> Feed;
	std::atomic<bool> bStop{false}, bFailed{false}, bOpened{false};
	std::atomic<int64> Heard{0}; ///< Frames that the sound took: for the test.
	bool bStarted = false, bTold = false;
};
static TSharedPtr<FRvOwnPlay, ESPMode::ThreadSafe> GOwn;
static double GHush = 0; ///< Seconds that something important sounds: the music goes softer.
static bool GLoudRead = false;
void RvKeepLikes(bool bWrite); // In RvKeys.cpp.

/* The settings go to the disk a moment after the last change, so a volume that is dragged writes one file and not a hundred. A disk can be slow: see "The long frame of a first start" in Docs/next-build.md. */
static double GKeepAt = 0;
void RvKeepNow()
{
	if (GKeepAt <= 0) return;
	GKeepAt = 0;
	const FRvSlow Slow(TEXT("writing of the settings"));
	GConfig->Flush(false, GGameUserSettingsIni);
}
void RvKeepSoon()
{
	static const bool bOnce = [] { RvBeforeEnd([] { RvKeepNow(); }); return true; }();
	(void)bOnce;
	GKeepAt = FPlatformTime::Seconds() + 1.5;
}
void RvKeepWhenQuiet() { if (GKeepAt > 0 && FPlatformTime::Seconds() > GKeepAt) RvKeepNow(); }

void RvKeepLoud(bool bWrite)
{
	for (int32 i = 0; i < 6; i++)
	{
		const FString Key = FString::Printf(TEXT("Loud%d"), i);
		if (bWrite) GConfig->SetInt(TEXT("Riverfold"), *Key, GRvLoud[i], GGameUserSettingsIni);
		else if (int32 Is = 10; GConfig->GetInt(TEXT("Riverfold"), *Key, Is, GGameUserSettingsIni)) GRvLoud[i] = FMath::Clamp(Is, 0, 10);
	}
	if (bWrite) { GConfig->SetInt(TEXT("Riverfold"), TEXT("Music"), GRvTaste.music_loud, GGameUserSettingsIni); GConfig->SetBool(TEXT("Riverfold"), TEXT("MusicOn"), GRvTaste.music, GGameUserSettingsIni); GConfig->SetInt(TEXT("Riverfold"), TEXT("MusicFrom"), int32(GRvTaste.from), GGameUserSettingsIni); }
	else
	{
		if (int32 Is = 5; GConfig->GetInt(TEXT("Riverfold"), TEXT("Music"), Is, GGameUserSettingsIni)) GRvTaste.music_loud = FMath::Clamp(Is, 0, 10);
		GConfig->GetBool(TEXT("Riverfold"), TEXT("MusicOn"), GRvTaste.music, GGameUserSettingsIni);
		if (int32 Is = 0; GConfig->GetInt(TEXT("Riverfold"), TEXT("MusicFrom"), Is, GGameUserSettingsIni)) GRvTaste.from = rvui::MusicFrom(FMath::Clamp(Is, 0, int32(rvui::MusicFrom::COUNT) - 1));
	}
	RvKeepLikes(bWrite);
	GRvTaste.all_loud = GRvLoud[0];
	for (int32 i = 0; i < 5; i++) GRvTaste.loud[i] = GRvLoud[i + 1]; // For the window with all settings.
	if (bWrite) RvKeepSoon();
	GLoudRead = true;
}
static float Chosen(int32 Group) { if (!GLoudRead) RvKeepLoud(false); return GRvLoud[0] * GRvLoud[FMath::Clamp(Group, 0, 4) + 1] * 0.01f; }
/** All volumes together that a sound of this group gets. For RvNature.cpp. */
float RvLoudOf(SoundGroup Group) { return GROUPS[int32(Group)] * ALL * Chosen(int32(Group)); }
static const uint64 BACKDROP = uint64(1) << 63;

USoundWave* ARvWorld::WaveOf(Sound What, const Timbre& Tone)
{
	const SoundSpec& Spec = SpecOf(What);
	for (const std::string& Name : {FileOf(What, Tone), std::string(Spec.name)})
	{
		const FString File = UTF8_TO_TCHAR(Name.c_str());
		if (const TObjectPtr<USoundWave>* Known = Waves.Find(File)) { if (*Known) return *Known; continue; }
		const FRvSlow Slow(TEXT("reading of a sound"));
		USoundWave* Wave = LoadObject<USoundWave>(nullptr, *FString::Printf(TEXT("/Game/Generated/Sound/S_%s.S_%s"), *File, *File), nullptr, LOAD_NoWarn | LOAD_Quiet);
		Waves.Add(File, Wave);
		if (!Wave) continue;
		Wave->bLooping = Spec.goes_on;
		/* A loop that is silent for a moment must go on, or it would begin again at its start. */
		if (Spec.goes_on) Wave->VirtualizationMode = EVirtualizationMode::PlayWhenSilent;
		return Wave;
	}
	return nullptr;
}

float ARvWorld::Hush(UAudioComponent* Player, float& Cut, bool bOwn, bool bTunnel)
{
	const art::Through Is = art::HeardIn(HushedBy, bOwn);
	const float Now = FMath::Min(bTunnel ? 900.f : 20000.f, 20000 * FMath::Pow(float(Is.cut) / 20000, Shut));
	if (FMath::Abs(Now - Cut) > Cut * 0.02f)
	{
		Cut = Now;
		Player->SetLowPassFilterEnabled(Now < 19000);
		Player->SetLowPassFilterFrequency(Now);
	}
	return FMath::Lerp(1.f, float(Is.loud), Shut);
}

FRvSpeaker* ARvWorld::Begin(Sound What, const Timbre& Tone, uint64 Key, bool bOnce, bool bEverywhere, const Vec3& Place)
{
	const TSharedPtr<const FRvOwnTone, ESPMode::ThreadSafe> Own = OwnTone(What, Tone);
	USoundWave* Wave = Own ? nullptr : WaveOf(What, Tone);
	if ((!Wave && !Own) || Speakers.Num() >= 48) return nullptr;
	if (What == Sound::Fanfare || What == Sound::Press) GHush = 4;
	UAudioComponent* Player = nullptr;
	for (UAudioComponent* Free : Players) if (Free && !Speakers.ContainsByPredicate([Free](const FRvSpeaker& S) { return S.Player == Free; })) { Player = Free; break; }
	if (!Player)
	{
		Player = NewObject<UAudioComponent>(this);
		Player->bAutoActivate = false;
		Player->bAutoDestroy = false;
		Player->RegisterComponent();
		Players.Add(Player);
	}
	/* The rules have the distance in the loudness already, so the engine only gives the direction. */
	Player->bAllowSpatialization = !bEverywhere;
	Player->bOverrideAttenuation = true;
	Player->AttenuationOverrides.bAttenuate = false;
	Player->AttenuationOverrides.bSpatialize = true;
	Player->bIsUISound = bEverywhere;
	Player->SetWorldLocation(FVector(Place.x, Place.y, Place.z) * 100);
	if (Own) Wave = OwnWave(Own, SpecOf(What).goes_on, Tone.start);
	Player->SetSound(Wave);
	FRvSpeaker& S = Speakers.AddDefaulted_GetRef();
	S.Key = Key; S.Sound = What; S.Player = Player; S.bOnce = bOnce; S.bSeen = true;
	S.Rate = S.WantedRate = float(Tone.pitch);
	Player->SetPitchMultiplier(S.Rate);
	Player->SetVolumeMultiplier(0.001f);
	if (Own && bOnce) S.Seconds = Own->Seconds() + 0.3; // A sound of ours never says that it is over.
	Player->Play(bOnce || Own ? 0.f : float(Tone.start) * Wave->Duration);
	return &S;
}

/** After a step of the rules: what goes on now, and what has happened. */
void ARvWorld::Hear(const FRvHeard& Heard)
{
	for (const Noted& N : Heard.Noted) if (Later.Num() < 32) Later.Add({N, SoundClock + N.delay});
	if (!Heard.bVoices) return;
	Background = Heard.Back;
	for (FRvSpeaker& S : Speakers) S.bSeen = S.bOnce;
	auto Keep = [&](Sound What, const Timbre& Tone, uint64 Key, bool bEverywhere, const Vec3& Place, float Loud, float Rate, bool bDull) {
		FRvSpeaker* S = Speakers.FindByPredicate([&](const FRvSpeaker& Is) { return !Is.bOnce && Is.Key == Key && Is.Sound == What; });
		if (!S && Loud > 0.01f) S = Begin(What, Tone, Key, false, bEverywhere, Place);
		if (!S) return;
		S->bSeen = true;
		S->Wanted = Loud * GROUPS[int32(SpecOf(What).group)] * ALL * Chosen(int32(SpecOf(What).group));
		S->WantedRate = Rate;
		if (!bEverywhere) S->Player->SetWorldLocation(FVector(Place.x, Place.y, Place.z) * 100);
		S->bTunnel = bDull;
	};
	/* From high above single voices fade, and the shares of the region take over. */
	const float Near = float(1 - Background.high), High = float(Background.high) * 0.7f;
	for (const Voice& V : Heard.Voices) if (SpecOf(V.sound).goes_on) Keep(V.sound, V.timbre, V.key, false, V.p, float(V.loud) * Near, float(RateOf(V)), V.on == Bed::Tunnel);
	const TPair<Sound, double> Shares[] = {{Sound::Market, Background.town}, {Sound::Workshop, Background.work}, {Sound::Traffic, Background.traffic}, {Sound::Animals, Background.farm}, {Sound::Birds, Background.forest},
		{Sound::Jungle, Background.jungle}, {Sound::River, Background.water}, {Sound::HighWind, Background.wind}, {Sound::Rain, Background.rain}};
	for (const TPair<Sound, double>& Share : Shares) Keep(Share.Key, Timbre{}, BACKDROP | uint64(Share.Key), true, Vec3{}, float(Share.Value) * High, 1, false);
	for (FRvSpeaker& S : Speakers) if (!S.bSeen) S.Wanted = 0;
}

/** One song after another, as the jukebox of the rules says. It lives longer than a world, so that the music goes on from the menu into the game. */
void ARvWorld::PlayMusic(float Real)
{
	Jukebox& Box = RvJukebox();
	static rvui::Tracks Tracks;
	static double Seconds = 0;
	static const bool bQuiet = FParse::Param(FCommandLine::Get(), TEXT("RvSoundQuiet"));
	static const bool bSilent = FParse::Param(FCommandLine::Get(), TEXT("nosound"));
	if (!GLoudRead) RvKeepLoud(false);
	Seconds += Real;
	/* The folder is looked at on a worker, again five seconds after the last look ended. */
	const std::shared_ptr<rvui::OwnMusic> Mine = RvOwnMusic();
	static double Looked = -100;
	if (GIsLooking && GLooking.IsReady()) { GIsLooking = false; Looked = Seconds; }
	if (!GIsLooking && Seconds - Looked > 5) { GIsLooking = true; GLooking = Async(EAsyncExecution::ThreadPool, [Mine] { Mine->Look(); }); }
	GRvTaste.mine = Mine->State();
	Tracks.Take(GRvTaste);
	const std::vector<Piece>& Pieces = Tracks.pieces;
	const std::vector<double>& Lengths = Tracks.lengths;
	const int32 Ours = int32(Songs().size());
	GHush = FMath::Max(0.0, GHush - Real);
	/* With -RvMusicTest the log tells when each song begins and ends, while the game is paused for a minute, runs at its top speed, and asks twice for the next song.
	 * With -RvMusicTest=2 it presses every button of the small player in two minutes. */
	static int32 Try = -1;
	if (Try < 0) { Try = FParse::Param(FCommandLine::Get(), TEXT("RvMusicTest")) ? 1 : 0; FParse::Value(FCommandLine::Get(), TEXT("RvMusicTest="), Try); }
	auto At = [&](double When) { return Seconds - Real < When && Seconds >= When; };
	auto Say = [&](const TCHAR* What) { UE_LOG(LogTemp, Display, TEXT("Riverfold music: %.0f s, %s"), Seconds, What); };
	if (Try == 1)
	{
		if (At(200)) { SetPace(0); Say(TEXT("the game is paused")); }
		if (At(260)) { SetPace(4); Say(TEXT("the game runs at its top speed")); }
		if (At(450) || At(480)) { Box.Skip(); Say(TEXT("the next song is asked for")); }
	}
	if (Try == 2)
	{
		if (At(20)) { Box.Skip(); Say(TEXT("NEXT is pressed")); }
		if (At(40)) { Box.Pause(true); Say(TEXT("PAUSE is pressed")); }
		if (At(60)) { Box.Pause(false); Say(TEXT("PLAY is pressed")); }
		if (At(80)) { Box.Back(); Say(TEXT("BACK is pressed once: to the beginning of this song")); }
		if (At(100) || At(101)) { Box.Back(); Say(TEXT("BACK is pressed, twice in a second: to the song before")); }
		if (At(115)) { GRvTaste.mute = true; Say(TEXT("MUTE is pressed")); }
		if (At(125)) { GRvTaste.mute = false; Say(TEXT("MUTE is pressed again")); }
	}
	if (Try == 3)
	{
		/* Own songs: only they play, then the next one, then back to Riverfold's. */
		if (At(8)) { GRvTaste.from = rvui::MusicFrom::Mine; Box.Skip(); Say(*FString::Printf(TEXT("MY MUSIC is chosen, %d songs in the folder, %d files that do not play"), GRvTaste.mine ? GRvTaste.mine->Count() : 0, GRvTaste.mine ? GRvTaste.mine->bad : 0)); }
		if (At(20)) { Box.Skip(); Say(TEXT("NEXT is pressed")); }
		if (At(30)) { Box.Pause(true); Say(TEXT("PAUSE is pressed")); }
		if (At(36)) { Box.Pause(false); Say(TEXT("PLAY is pressed")); }
		if (At(50)) { GRvTaste.from = rvui::MusicFrom::Riverfold; Box.Skip(); Say(TEXT("RIVERFOLD is chosen")); }
	}
	auto NameOf = [&](int32 Song) { const rvui::OwnSong* Own = rvui::OwnOf(GRvTaste, Song); return Own ? FString(UTF8_TO_TCHAR(Own->title.c_str())) : Song >= 0 && Song < Ours ? FString(UTF8_TO_TCHAR(Songs()[Song].file)) : FString(TEXT("silence")); };
	const Jukebox::Now Now = Box.Step(Real, Pieces, Lengths, rvui::WishOf(GRvTaste, Moment ? Moment->Date.year : 1950, false, GHush > 0 ? 1 : 0)); // The seconds since the last picture, not the time of the clock: or every song would be over in a moment.
	rvui::Fill(GRvTaste, Now, Box);
	static int32 Last = -1;
	static double LastAt = 0;
	if (Try && Last != Now.song && Last >= 0) UE_LOG(LogTemp, Display, TEXT("Riverfold music: %.0f s, %s ends after %.0f s of its %.0f s"), Seconds, *NameOf(Last), LastAt, Last < int32(Lengths.size()) ? Lengths[Last] : 0.0);
	if (Try >= 2 && FMath::FloorToInt(Seconds / 5) != FMath::FloorToInt((Seconds - Real) / 5))
		UE_LOG(LogTemp, Display, TEXT("Riverfold music: %.0f s, %s at %.1f s, volume %.2f%s"), Seconds, *NameOf(Now.song), Now.at, Now.loud, Now.paused ? TEXT(", paused") : TEXT(""));
	const double Before = Last == Now.song ? LastAt : 0;
	Last = Now.song; LastAt = Now.at;
	const rvui::OwnSong* Own = rvui::OwnOf(GRvTaste, Now.song);
	if (!Own && GOwn) { GOwn->bStop = true; GOwn.Reset(); if (MusicPlayer) MusicPlayer->Stop(); }
	if (Now.song < 0 || (!Own && Now.song >= Ours)) { if (MusicPlayer && MusicPlayer->IsPlaying()) MusicPlayer->Stop(); return; }
	if (!MusicPlayer)
	{
		MusicPlayer = NewObject<UAudioComponent>(this);
		MusicPlayer->bAutoActivate = false; MusicPlayer->bAutoDestroy = false;
		MusicPlayer->bAllowSpatialization = false; MusicPlayer->bIsUISound = true; // Also while the game is paused.
		MusicPlayer->RegisterComponent();
	}
	if (Own)
	{
		/* A file of the player. It begins again when the song begins, when the player goes back to its beginning, and in a new world, which has a new player for sounds. */
		bool bAgain = Now.begins || !GOwn || Now.at < Before - 2;
		if (!bAgain && GOwn->bStarted && !bSilent && !Now.paused && MusicPlayer->GetSound() == nullptr) { Box.Back(); bAgain = true; }
		if (bAgain)
		{
			if (GOwn) GOwn->bStop = true;
			MusicPlayer->Stop();
			GOwn = MakeShared<FRvOwnPlay, ESPMode::ThreadSafe>();
			static const bool bOnce = [] { RvBeforeEnd([] { if (GOwn) GOwn->bStop = true; }); return true; }(); // Its worker reads until somebody says so.
			(void)bOnce;
			Async(EAsyncExecution::Thread, [Play = GOwn, File = Own->file] {
				Play->Feed = rvui::Feed::Open(File);
				if (!Play->Feed) { Play->bFailed = true; return; }
				Play->bOpened = true;
				while (!Play->bStop && Play->Feed->Pump()) FPlatformProcess::Sleep(0.15f);
			});
			/* Names from a file are a stranger's words: plain text only, as everywhere on this canvas. */
			GRvSong = Own->artist.empty() ? FString(UTF8_TO_TCHAR(Own->title.c_str())) : FString::Printf(TEXT("%s  -  %s"), UTF8_TO_TCHAR(Own->title.c_str()), UTF8_TO_TCHAR(Own->artist.c_str()));
			UE_LOG(LogTemp, Display, TEXT("Riverfold music: %.0f s, own song %d begins, %.0f s long"), Seconds, Now.song - Ours, Own->seconds);
		}
		if (GOwn->bFailed && !GOwn->bTold)
		{
			GOwn->bTold = true;
			UE_LOG(LogTemp, Display, TEXT("Riverfold music: %.0f s, own song %d cannot be played"), Seconds, Now.song - Ours);
			Mine->Broken(Now.song - Ours); Box.Skip();
		}
		if (GOwn->bOpened && !GOwn->bStarted)
		{
			GOwn->bStarted = true;
			USoundWaveProcedural* Wave = NewObject<USoundWaveProcedural>(this);
			const int32 Channels = FMath::Clamp(GOwn->Feed->Channels(), 1, 2);
			Wave->SetSampleRate(GOwn->Feed->Rate());
			Wave->NumChannels = Channels;
			Wave->Duration = INDEFINITELY_LOOPING_DURATION;
			Wave->SoundGroup = SOUNDGROUP_Music;
			Wave->bLooping = false;
			Wave->VirtualizationMode = EVirtualizationMode::PlayWhenSilent;
			Wave->OnSoundWaveProceduralUnderflow.BindLambda([Play = GOwn, Channels](USoundWaveProcedural* To, int32 Samples) {
				if (Play->bStop || Samples <= 0) return;
				TArray<int16> Piece;
				Piece.SetNumUninitialized(Samples);
				Play->Heard += int64(Play->Feed->Take(Piece.GetData(), Samples / Channels)); // What is not there yet is silence: the sound never waits for the disk.
				To->QueueAudio(reinterpret_cast<const uint8*>(Piece.GetData()), Samples * sizeof(int16));
			});
			UE_LOG(LogTemp, Display, TEXT("Riverfold music: %.0f s, own song %d plays, %d Hz, %d channels"), Seconds, Now.song - Ours, GOwn->Feed->Rate(), Channels);
			MusicPlayer->SetSound(Wave);
			MusicPlayer->SetVolumeMultiplier(0.001f);
			MusicPlayer->SetPaused(false);
			MusicPlayer->Play();
		}
		if (MusicPlayer->bIsPaused != Now.paused) MusicPlayer->SetPaused(Now.paused);
		MusicPlayer->SetVolumeMultiplier(FMath::Max(0.001f, float(Now.loud) * (bQuiet ? 0.002f : 1.f)));
		if (Try == 3 && GOwn->bOpened && FMath::FloorToInt(Seconds) != FMath::FloorToInt(Seconds - Real)) UE_LOG(LogTemp, Display, TEXT("Riverfold music: %.0f s, the sound has taken %.1f s of this file"), Seconds, double(GOwn->Heard.load()) / FMath::Max(1, GOwn->Feed->Rate()));
		return;
	}
	const Song& Is = Songs()[Now.song];
	/* A new world has a new player: it goes on where the song was. */
	if (Now.begins || SongRead || (!bSilent && !Now.paused && !MusicPlayer->IsPlaying() && Now.at < Is.seconds - 1))
	{
		const FString File = FString(UTF8_TO_TCHAR(Is.file)).ToLower().Replace(TEXT("-"), TEXT("_"));
		const FRvSlow Slow(TEXT("beginning of a song"));
		static bool bBegins = false; // Until the file is there, a few pictures later.
		bBegins |= Now.begins;
		if (Now.begins || !SongRead) SongRead = Evening->Reader->RequestAsyncLoad(FSoftObjectPath(FString::Printf(TEXT("/Game/Generated/Sound/M_%s.M_%s"), *File, *File)), FStreamableDelegate());
		if (SongRead && !SongRead->HasLoadCompleted()) return;
		USoundWave* Wave = SongRead ? Cast<USoundWave>(SongRead->GetLoadedAsset()) : nullptr;
		SongRead.Reset();
		if (bBegins) UE_LOG(LogTemp, Display, TEXT("Riverfold music: %.0f s, %s begins, %s"), Seconds, *File, Wave ? TEXT("file found") : TEXT("FILE MISSING"));
		if (!Wave) { bBegins = false; return; }
		Wave->bLooping = false;
		Wave->VirtualizationMode = EVirtualizationMode::PlayWhenSilent;
		MusicPlayer->SetSound(Wave);
		MusicPlayer->SetVolumeMultiplier(0.001f);
		MusicPlayer->SetPaused(false);
		MusicPlayer->Play(float(Now.at));
		/* Only the name of the song and who made it. The address of the maker stands in the credits. */
		if (bBegins) GRvSong = FString::Printf(TEXT("%s  -  %s"), UTF8_TO_TCHAR(Is.Name().c_str()), UTF8_TO_TCHAR(Is.Artist().c_str()));
		bBegins = false;
	}
	if (MusicPlayer->bIsPaused != Now.paused) MusicPlayer->SetPaused(Now.paused);
	MusicPlayer->SetVolumeMultiplier(FMath::Max(0.001f, float(Now.loud) * (bQuiet ? 0.002f : 1.f)));
}

void ARvWorld::PlaySounds(float Delta)
{
	if (!Shared) return;
	/* The files are read behind the loading screen, one in a frame. Else the first train, the first hammer and the first rain each hold up the picture. */
	constexpr int32 MOST = 8; // Kinds of one sound: a bus or truck has the most.
	for (bool bOne = false; !bOne && WavesRead < SOUNDS * MOST; WavesRead++)
	{
		const Sound What = Sound(WavesRead / MOST);
		Timbre Tone;
		Tone.kind = uint8(WavesRead % MOST);
		if (Tone.kind && Tone.kind >= SpecOf(What).kinds) continue;
		WaveOf(What, Tone);
		bOne = true;
	}
	/* With -RvSoundLog the log tells every three seconds what plays. */
	static const bool bLog = FParse::Param(FCommandLine::Get(), TEXT("RvSoundLog"));
	if (bLog && FMath::FloorToInt(SoundClock / 3) != FMath::FloorToInt((SoundClock + Delta) / 3))
	{
		FString Text;
		int32 Playing = 0;
		for (const FRvSpeaker& S : Speakers) { Text += FString::Printf(TEXT(" %s %.2f x%.2f"), UTF8_TO_TCHAR(SpecOf(S.Sound).name), S.Loud, S.Rate); Playing += S.Player->IsPlaying(); }
		UE_LOG(LogTemp, Display, TEXT("Riverfold sound: %d speakers, %d play, %d files, high %.2f:%s"), Speakers.Num(), Playing, Waves.Num(), Background.high, *Text);
	}
	SoundClock += Delta;
	static const bool bHush = RvHas(TEXT("Hush"));
	const bool bInside = bHush && Driven.Is && Driven.Seat.cab != art::Cab::None;
	if (bInside) HushedBy = Driven.Seat.cab;
	Shut += ((bInside ? 1 : 0) - Shut) * (1 - FMath::Exp(-Delta / 0.12f));
	if (!bInside && Shut < 0.01f) Shut = 0;
	/* Its number stands in the key of each of its sounds. */
	auto IsOwn = [this](const FRvSpeaker& S) { return Driven.Id && SpecOf(S.Sound).group == SoundGroup::Vehicles && uint32(S.Key >> 16) == Driven.Id; };
	{
		FScopeLock Hold(&Shared->EarLock);
		Shared->Ear.ear = {ViewPoint.X, ViewPoint.Y, ViewPoint.Z};
		Shared->Ear.company = RvMe();
		Shared->Ear.part = FMath::Clamp(SimTime / World::STEP, 0.0, 1.0);
		Shared->bEars = true;
	}
	for (int32 i = Later.Num() - 1; i >= 0; i--)
	{
		if (Later[i].At > SoundClock) continue;
		const Noted N = Later[i].What;
		Later.RemoveAtSwap(i);
		if (N.sound == Sound::COUNT) continue;
		if (FRvSpeaker* S = Begin(N.sound, N.timbre, 0, true, N.everywhere, N.p))
		{
			/* What everybody hears, such as the news, comes from no place outside. */
			const float Through = N.everywhere ? 1.f : Hush(S->Player, S->Cut, Driven.Is && FVector::Dist(FVector(N.p.x, N.p.y, N.p.z), FVector(Driven.Is->o.x, Driven.Is->o.y, Driven.Is->o.z)) < 40, false);
			if (N.everywhere) S->Player->SetLowPassFilterEnabled(false);
			S->Player->SetVolumeMultiplier(Through * FMath::Max(0.0001f, float(N.loud) * GROUPS[int32(SpecOf(N.sound).group)] * ALL * Chosen(int32(SpecOf(N.sound).group))));
			S->Loud = 0;
		}
	}
	/* Loudness and pitch glide, so that nothing clicks. */
	const float Glide = 1 - FMath::Exp(-Delta / 0.15f);
	for (int32 i = Speakers.Num() - 1; i >= 0; i--)
	{
		FRvSpeaker& S = Speakers[i];
		if (S.bOnce)
		{
			S.Loud += Delta; // Here: how long it has played.
			if (S.Seconds > 0 && S.Loud * S.Rate > S.Seconds) S.Player->Stop();
			if (!S.Player->IsPlaying() && S.Loud > 0.2f) Speakers.RemoveAtSwap(i);
			continue;
		}
		S.Loud += (S.Wanted - S.Loud) * Glide;
		S.Rate += (S.WantedRate - S.Rate) * Glide;
		if (S.Wanted <= 0 && S.Loud < 0.004f) { S.Player->Stop(); Speakers.RemoveAtSwap(i); continue; }
		S.Player->SetVolumeMultiplier(FMath::Max(0.001f, S.Loud * Hush(S.Player, S.Cut, IsOwn(S), S.bTunnel)));
		S.Player->SetPitchMultiplier(S.Rate);
	}
}

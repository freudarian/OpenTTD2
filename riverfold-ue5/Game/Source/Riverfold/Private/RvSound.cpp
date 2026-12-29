// What the player hears: the rules say which sounds go on around the camera, and this plays them.
#include "RvWorld.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundWave.h"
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
static double GHush = 0; ///< Seconds that something important sounds: the music goes softer.
static bool GLoudRead = false;
void RvKeepLoud(bool bWrite)
{
	for (int32 i = 0; i < 6; i++)
	{
		const FString Key = FString::Printf(TEXT("Loud%d"), i);
		if (bWrite) GConfig->SetInt(TEXT("Riverfold"), *Key, GRvLoud[i], GGameUserSettingsIni);
		else if (int32 Is = 10; GConfig->GetInt(TEXT("Riverfold"), *Key, Is, GGameUserSettingsIni)) GRvLoud[i] = FMath::Clamp(Is, 0, 10);
	}
	if (bWrite) { GConfig->SetInt(TEXT("Riverfold"), TEXT("Music"), GRvTaste.music_loud, GGameUserSettingsIni); GConfig->SetBool(TEXT("Riverfold"), TEXT("MusicOn"), GRvTaste.music, GGameUserSettingsIni); }
	else
	{
		if (int32 Is = 5; GConfig->GetInt(TEXT("Riverfold"), TEXT("Music"), Is, GGameUserSettingsIni)) GRvTaste.music_loud = FMath::Clamp(Is, 0, 10);
		GConfig->GetBool(TEXT("Riverfold"), TEXT("MusicOn"), GRvTaste.music, GGameUserSettingsIni);
	}
	if (bWrite) GConfig->Flush(false, GGameUserSettingsIni);
	GLoudRead = true;
}
static float Chosen(int32 Group) { if (!GLoudRead) RvKeepLoud(false); return GRvLoud[0] * GRvLoud[FMath::Clamp(Group, 0, 4) + 1] * 0.01f; }
static const uint64 BACKDROP = uint64(1) << 63;

USoundWave* ARvWorld::WaveOf(Sound What, const Timbre& Tone)
{
	const SoundSpec& Spec = SpecOf(What);
	for (const std::string& Name : {FileOf(What, Tone), std::string(Spec.name)})
	{
		const FString File = UTF8_TO_TCHAR(Name.c_str());
		if (const TObjectPtr<USoundWave>* Known = Waves.Find(File)) { if (*Known) return *Known; continue; }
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

FRvSpeaker* ARvWorld::Begin(Sound What, const Timbre& Tone, uint64 Key, bool bOnce, bool bEverywhere, const Vec3& Place)
{
	USoundWave* Wave = WaveOf(What, Tone);
	if (!Wave || Speakers.Num() >= 48) return nullptr;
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
	Player->SetSound(Wave);
	FRvSpeaker& S = Speakers.AddDefaulted_GetRef();
	S.Key = Key; S.Sound = What; S.Player = Player; S.bOnce = bOnce; S.bSeen = true;
	S.Rate = S.WantedRate = float(Tone.pitch);
	Player->SetPitchMultiplier(S.Rate);
	Player->SetVolumeMultiplier(0.001f);
	Player->Play(bOnce ? 0.f : float(Tone.start) * Wave->Duration);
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
		S->Player->SetLowPassFilterEnabled(bDull);
		if (bDull) S->Player->SetLowPassFilterFrequency(900);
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
	static std::vector<Piece> Pieces;
	static std::vector<double> Lengths;
	static double Seconds = 0;
	static const bool bQuiet = FParse::Param(FCommandLine::Get(), TEXT("RvSoundQuiet"));
	static const bool bSilent = FParse::Param(FCommandLine::Get(), TEXT("nosound"));
	if (Pieces.empty()) for (const Song& S : Songs()) { Pieces.push_back(S.Fits()); Lengths.push_back(S.seconds); }
	if (!GLoudRead) RvKeepLoud(false);
	Seconds += Real;
	GHush = FMath::Max(0.0, GHush - Real);
	/* With -RvMusicTest the log tells when each song begins and ends, while the game is paused for a minute, runs at its top speed, and asks twice for the next song.
	 * With -RvMusicTest=2 it presses every button of the small player in two minutes. */
	static int32 Try = -1;
	if (Try < 0) { Try = FParse::Param(FCommandLine::Get(), TEXT("RvMusicTest")) ? 1 : 0; FParse::Value(FCommandLine::Get(), TEXT("RvMusicTest="), Try); }
	auto At = [&](double When) { return Seconds - Real < When && Seconds >= When; };
	auto Say = [&](const TCHAR* What) { UE_LOG(LogTemp, Display, TEXT("Riverfold music: %.0f s, %s"), Seconds, What); };
	if (Try == 1)
	{
		if (At(200)) { Pace = 0; Say(TEXT("the game is paused")); }
		if (At(260)) { Pace = 4; Say(TEXT("the game runs at its top speed")); }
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
	const Jukebox::Now Now = Box.Step(Real, Pieces, Lengths, rvui::WishOf(GRvTaste, Moment ? Moment->Date.year : 1950, false, GHush > 0 ? 1 : 0)); // The seconds since the last picture, not the time of the clock: or every song would be over in a moment.
	rvui::Fill(GRvTaste, Now, Box);
	static int32 Last = -1;
	static double LastAt = 0;
	if (Try && Last != Now.song && Last >= 0) UE_LOG(LogTemp, Display, TEXT("Riverfold music: %.0f s, %s ends after %.0f s of its %.0f s"), Seconds, UTF8_TO_TCHAR(Songs()[Last].file), LastAt, Songs()[Last].seconds);
	if (Try == 2 && FMath::FloorToInt(Seconds / 5) != FMath::FloorToInt((Seconds - Real) / 5))
		UE_LOG(LogTemp, Display, TEXT("Riverfold music: %.0f s, %s at %.1f s, volume %.2f%s"), Seconds, Now.song >= 0 ? UTF8_TO_TCHAR(Songs()[Now.song].file) : TEXT("silence"), Now.at, Now.loud, Now.paused ? TEXT(", paused") : TEXT(""));
	Last = Now.song; LastAt = Now.at;
	if (Now.song < 0 || Now.song >= int32(Songs().size())) { if (MusicPlayer && MusicPlayer->IsPlaying()) MusicPlayer->Stop(); return; }
	const Song& Is = Songs()[Now.song];
	if (!MusicPlayer)
	{
		MusicPlayer = NewObject<UAudioComponent>(this);
		MusicPlayer->bAutoActivate = false; MusicPlayer->bAutoDestroy = false;
		MusicPlayer->bAllowSpatialization = false; MusicPlayer->bIsUISound = true; // Also while the game is paused.
		MusicPlayer->RegisterComponent();
	}
	/* A new world has a new player: it goes on where the song was. */
	if (Now.begins || (!bSilent && !Now.paused && !MusicPlayer->IsPlaying() && Now.at < Is.seconds - 1))
	{
		const FString File = FString(UTF8_TO_TCHAR(Is.file)).ToLower().Replace(TEXT("-"), TEXT("_"));
		USoundWave* Wave = LoadObject<USoundWave>(nullptr, *FString::Printf(TEXT("/Game/Generated/Sound/M_%s.M_%s"), *File, *File), nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (Now.begins) UE_LOG(LogTemp, Display, TEXT("Riverfold music: %.0f s, %s begins, %s"), Seconds, *File, Wave ? TEXT("file found") : TEXT("FILE MISSING"));
		if (!Wave) return;
		Wave->bLooping = false;
		Wave->VirtualizationMode = EVirtualizationMode::PlayWhenSilent;
		MusicPlayer->SetSound(Wave);
		MusicPlayer->SetVolumeMultiplier(0.001f);
		MusicPlayer->SetPaused(false);
		MusicPlayer->Play(float(Now.at));
		/* Only the name of the song and who made it. The address of the maker stands in the credits. */
		if (Now.begins) GRvSong = FString::Printf(TEXT("%s  -  %s"), UTF8_TO_TCHAR(Is.Name().c_str()), UTF8_TO_TCHAR(Is.Artist().c_str()));
	}
	if (MusicPlayer->bIsPaused != Now.paused) MusicPlayer->SetPaused(Now.paused);
	MusicPlayer->SetVolumeMultiplier(FMath::Max(0.001f, float(Now.loud) * (bQuiet ? 0.002f : 1.f)));
}

void ARvWorld::PlaySounds(float Delta)
{
	if (!Shared) return;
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
	{
		FScopeLock Hold(&Shared->EarLock);
		Shared->Ear.ear = {ViewPoint.X, ViewPoint.Y, ViewPoint.Z};
		Shared->Ear.company = 1;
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
			S->Player->SetVolumeMultiplier(FMath::Max(0.0001f, float(N.loud) * GROUPS[int32(SpecOf(N.sound).group)] * ALL * Chosen(int32(SpecOf(N.sound).group))));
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
			if (!S.Player->IsPlaying() && S.Loud > 0.2f) Speakers.RemoveAtSwap(i);
			continue;
		}
		S.Loud += (S.Wanted - S.Loud) * Glide;
		S.Rate += (S.WantedRate - S.Rate) * Glide;
		if (S.Wanted <= 0 && S.Loud < 0.004f) { S.Player->Stop(); Speakers.RemoveAtSwap(i); continue; }
		S.Player->SetVolumeMultiplier(FMath::Max(0.001f, S.Loud));
		S.Player->SetPitchMultiplier(S.Rate);
	}
}

// Animals, small waves and reeds close to the camera, quiet. Recordings: Sound/recorded/near_*.ogg. When who calls: rvart/nature.h.
#include "RvWorld.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundWave.h"

using namespace rv;

float RvLoudOf(SoundGroup Group);

void ARvWorld::PlayNature(float Delta)
{
	static const bool bOff = FParse::Param(FCommandLine::Get(), TEXT("RvNoNature"));
	if (bOff) return;
	if (!Moment || !Moment->Map) { for (UAudioComponent* P : NaturePlayers) if (P->IsPlaying()) P->Stop(); return; }
	static double Clock = 0;
	const double Before = Clock;
	Clock += FMath::Min(Delta, 0.5f);

	auto Wave = [this](const FString& Name, bool bGoesOn) -> USoundWave* {
		if (const TObjectPtr<USoundWave>* Known = Waves.Find(Name)) return *Known;
		USoundWave* W = LoadObject<USoundWave>(nullptr, *FString::Printf(TEXT("/Game/Generated/Sound/S_%s.S_%s"), *Name, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
		Waves.Add(Name, W);
		if (W) { W->bLooping = bGoesOn; if (bGoesOn) W->VirtualizationMode = EVirtualizationMode::PlayWhenSilent; }
		return W;
	};
	/* As all other sounds (PlaySounds): read behind the loading screen, one in a frame, and not when the first cow calls. */
	int32 &Kind = NatureKind, &Which = NatureWhich;
	if (Kind < int32(art::Voices::End))
	{
		const art::VoiceSpec& Spec = art::SpecOf(art::Voices(Kind));
		Wave(FString::Printf(TEXT("near_%s"), UTF8_TO_TCHAR(Spec.file)) + (Which > 0 ? FString::FromInt(Which + 1) : FString()), false);
		if (++Which >= Spec.kinds) { Which = 0; Kind++; }
	}
	else if (Kind < int32(art::Voices::End) + 2) Wave(Kind++ == int32(art::Voices::End) ? TEXT("near_lap") : TEXT("near_reeds"), true);

	constexpr int32 ON = 2, CALLS = 4;
	while (NaturePlayers.Num() < ON + CALLS)
	{
		UAudioComponent* P = NewObject<UAudioComponent>(this);
		P->bAutoActivate = false;
		P->bAutoDestroy = false;
		/* The distance is in the loudness already, so the engine only gives the direction. */
		P->bAllowSpatialization = true;
		P->bOverrideAttenuation = true;
		P->AttenuationOverrides.bAttenuate = false;
		P->AttenuationOverrides.bSpatialize = true;
		P->RegisterComponent();
		NaturePlayers.Add(P);
	}
	const float All = RvLoudOf(SoundGroup::Places);

	/* What goes on: small waves and reeds. It glides, so that nothing clicks when the nearest place changes. */
	static float Is[ON] = {};
	const double Wanted[ON] = {art::LapLoud(LapFar), art::ReedsLoud(ReedsFar, Sky.wind.Length())};
	const FVector Places[ON] = {LapAt, ReedsAt};
	static const TCHAR* Names[ON] = {TEXT("near_lap"), TEXT("near_reeds")};
	for (int32 i = 0; i < ON; i++)
	{
		UAudioComponent* P = NaturePlayers[i];
		Is[i] += (float(Wanted[i]) * All - Is[i]) * (1 - FMath::Exp(-Delta / 0.6f));
		if (Wanted[i] <= 0 && Is[i] < 0.002f) { if (P->IsPlaying()) P->Stop(); continue; }
		const FVector Old = P->GetComponentLocation(), To = Places[i] * 100;
		P->SetWorldLocation(P->IsPlaying() ? FMath::Lerp(Old, To, 1 - FMath::Exp(-Delta / 0.8f)) : To);
		P->SetVolumeMultiplier(FMath::Max(0.001f, Is[i]));
		if (P->IsPlaying()) continue;
		USoundWave* W = Wave(Names[i], true);
		if (!W) continue;
		P->SetSound(W);
		P->Play(FMath::FRand() * W->Duration);
	}

	/* Animals. Those of a farm only while it works, like everything else there. */
	std::vector<art::Caller> Here = Callers;
	if (Moment->Sites) for (const SitePtr& S : *Moment->Sites)
	{
		if (S->kind != Works::Farm) continue;
		const Vec2 M = S->Middle();
		if ((M - Vec2(ViewPoint.X, ViewPoint.Y)).Length() > 230) continue;
		if (!Moment->Life) continue;
		const auto Work = Moment->Life->find(S->id);
		if (Work == Moment->Life->end() || Work->second <= 0) continue;
		const std::vector<art::Caller> Farm = art::FarmCallers({M.x, M.y, Land().Height(M.x, M.y)}, 32, S->id);
		Here.insert(Here.end(), Farm.begin(), Farm.end());
	}
	if (ReedsFar < 80) Here.push_back({art::Voices::Frog, {ReedsAt.X, ReedsAt.Y, ReedsAt.Z}, 5, uint64(FMath::FloorToInt64(ReedsAt.X / 40) * 7919 + FMath::FloorToInt64(ReedsAt.Y / 40))});
	static const bool bLog = FParse::Param(FCommandLine::Get(), TEXT("RvSoundLog"));
	for (const art::Call& C : art::CallsIn(Here, {ViewPoint.X, ViewPoint.Y, ViewPoint.Z}, Before, Clock, Darkness(Light, Sky), Sky.rain))
	{
		UAudioComponent* Free = nullptr;
		for (int32 i = ON; i < ON + CALLS && !Free; i++) if (!NaturePlayers[i]->IsPlaying()) Free = NaturePlayers[i];
		if (!Free) break;
		const FString Name = FString::Printf(TEXT("near_%s"), UTF8_TO_TCHAR(art::SpecOf(C.kind).file)) + (C.which > 0 ? FString::FromInt(C.which + 1) : FString());
		USoundWave* W = Wave(Name, false);
		if (bLog) UE_LOG(LogTemp, Display, TEXT("Riverfold nature: %s %.2f%s"), *Name, C.loud, W ? TEXT("") : TEXT(", FILE MISSING"));
		if (!W) continue;
		Free->SetWorldLocation(FVector(C.at.x, C.at.y, C.at.z) * 100);
		Free->SetSound(W);
		Free->SetPitchMultiplier(float(C.pitch));
		Free->SetVolumeMultiplier(FMath::Max(0.0001f, float(C.loud) * All));
		Free->Play();
	}
}

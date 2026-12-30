#pragma once
#include "RvEngine.h"
#include "Sound/SoundWave.h"
class UAudioComponent : public USceneComponent { public: bool bAutoActivate = false, bAutoDestroy = false, bAllowSpatialization = false, bOverrideAttenuation = false, bIsUISound = false; struct { bool bAttenuate = false, bSpatialize = false; } AttenuationOverrides; bool IsPlaying() const { return false; } void Play(float = 0) {} void Stop() {} void SetSound(USoundWave *) {} void SetPitchMultiplier(float) {} void SetVolumeMultiplier(float) {} FVector GetComponentLocation() const { return {}; } };

/* The place where Unreal gives the letters that the player types, as their own keyboard makes them: with accents, and again while a key is held. */
#pragma once
#include "CoreMinimal.h"
#include "Engine/GameViewportClient.h"
#include "RvViewport.generated.h"

/** Set in DefaultEngine.ini. */
UCLASS()
class URvViewport : public UGameViewportClient
{
	GENERATED_BODY()
public:
	virtual bool InputChar(FViewport* InViewport, int32 ControllerId, TCHAR Character) override;
	static TArray<TCHAR> Typed; ///< Since the last look: ARvPlayer::TypeUi.
};

// Makes all models and materials of Riverfold from rules. Run: UnrealEditor-Cmd Riverfold.uproject -run=RvMakeAssets
#pragma once
#include "Commandlets/Commandlet.h"
#include "RvMakeAssetsCommandlet.generated.h"

UCLASS()
class URvMakeAssetsCommandlet : public UCommandlet
{
	GENERATED_BODY()
public:
	virtual int32 Main(const FString& Params) override;
};

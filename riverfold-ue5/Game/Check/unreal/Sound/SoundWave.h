#pragma once
#include "RvEngine.h"
enum class EVirtualizationMode { PlayWhenSilent };
class USoundWave : public UObject { public: float Duration = 1; bool bLooping = false; EVirtualizationMode VirtualizationMode{}; };

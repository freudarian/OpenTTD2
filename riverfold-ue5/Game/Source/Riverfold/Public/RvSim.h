// The rules, for use in Unreal. Unreal has a macro with the name PI, which must not reach them.
#pragma once
#include "CoreMinimal.h"
#pragma push_macro("PI")
#undef PI
#include "rv/surface.h"
#include "rv/world.h"
#pragma pop_macro("PI")

/* The windows of Ui: plain data, drawn by RvSheets.cpp. */
#include "CoreMinimal.h"
#undef PI
#undef IN
#undef OUT
/* Unreal has a Swap of its own, and this file means the one of the rules. Its headers come first, so that the word only changes in the file itself. */
#include "rvui/vehicles.h"
#include "../../../../Ui/src/garage.h"
#include <algorithm>
#include <map>
#include <set>
#define Swap rv::Swap
#include "../../../../Ui/src/groups.cpp"
#undef Swap

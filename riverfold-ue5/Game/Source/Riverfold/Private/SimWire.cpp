/* Messages over the network, for playing together. It uses the sockets of Windows itself, whose headers need the words IN and OUT. */
#include "CoreMinimal.h"
#include "Windows/AllowWindowsPlatformTypes.h"
#undef PI
#include "../../../../Sim/src/wire.cpp"
#include "Windows/HideWindowsPlatformTypes.h"

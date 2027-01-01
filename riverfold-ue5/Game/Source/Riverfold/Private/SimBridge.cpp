/* A line through a service such as Epic's relay, for playing together over the internet. It uses the sockets of Windows itself, whose headers need the words IN and OUT. */
#include "CoreMinimal.h"
#if PLATFORM_WINDOWS
#include "Windows/AllowWindowsPlatformTypes.h"
#endif
#undef PI
#pragma warning(disable: 4800) // A number used as yes or no: meant so there.
#include "../../../../Sim/src/bridge.cpp"
#if PLATFORM_WINDOWS
#include "Windows/HideWindowsPlatformTypes.h"
#endif

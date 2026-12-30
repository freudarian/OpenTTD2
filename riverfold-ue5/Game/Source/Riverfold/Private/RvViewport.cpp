/* See RvViewport.h. */
#include "RvViewport.h"

TArray<TCHAR> URvViewport::Typed;

bool URvViewport::InputChar(FViewport* InViewport, int32 ControllerId, TCHAR Character)
{
	if (Super::InputChar(InViewport, ControllerId, Character)) return true; // The console of the engine.
	if (Typed.Num() < 256) Typed.Add(Character);
	return true;
}

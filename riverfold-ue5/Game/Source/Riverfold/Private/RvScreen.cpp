/* What the player chose for the screen: whole or in a window, how sharp, how much detail, how many pictures. See "The screen" in Docs/likes.md.
   As long as everything is as usual nothing is set here, so that the numbers of Config/DefaultEngine.ini and of a test count. */
#include "RvPlayer.h"
#include "RvWorld.h"
#include "Engine/Engine.h"
#include "GameFramework/GameUserSettings.h"
#include "HAL/IConsoleManager.h"
#include "Scalability.h"

namespace
{
	rvui::Display GShown; ///< What is set now.
	void Set(const TCHAR* Name, int32 Value) { if (auto* V = IConsoleManager::Get().FindConsoleVariable(Name)) V->Set(Value, ECVF_SetByCode); }
}

/** Unreal keeps this one itself, and the player can change it with Alt and Enter. */
void RvReadScreen()
{
	if (const UGameUserSettings* Own = UGameUserSettings::GetGameUserSettings()) GRvTaste.display.window = Own->GetFullscreenMode() == EWindowMode::Windowed;
	GShown.window = GRvTaste.display.window;
}

void RvShowScreen()
{
	const rvui::Display& Want = GRvTaste.display;
	if (Want == GShown) return;
	/* First the detail, because Unreal sets the sharpness along with it. */
	if (Want.detail != GShown.detail)
	{
		const int32 Level = FMath::Clamp(int32(Want.detail) + 1, 0, 4); // Usual is 3, which Unreal calls epic.
		Scalability::FQualityLevels Q = Scalability::GetQualityLevels();
		Q.ShadowQuality = Q.GlobalIlluminationQuality = Q.ReflectionQuality = Q.EffectsQuality = Q.PostProcessQuality = Q.ShadingQuality = Level;
		Scalability::SetQualityLevels(Q);
	}
	if (Want.sharp != GShown.sharp || Want.detail != GShown.detail) Set(TEXT("r.ScreenPercentage"), Want.sharp);
	if (Want.wait != GShown.wait) Set(TEXT("r.VSync"), Want.wait ? 1 : 0);
	if (Want.most != GShown.most && GEngine) GEngine->SetMaxFPS(float(Want.most));
	if (Want.light != GShown.light) ARvWorld::SetLumen(Want.light);
	if (Want.window != GShown.window) if (UGameUserSettings* Own = UGameUserSettings::GetGameUserSettings())
	{
		const FIntPoint Desk = Own->GetDesktopResolution();
		Own->SetFullscreenMode(Want.window ? EWindowMode::Windowed : EWindowMode::WindowedFullscreen);
		Own->SetScreenResolution(Want.window ? FIntPoint(Desk.X * 3 / 4, Desk.Y * 3 / 4) : Desk);
		Own->ApplyResolutionSettings(false);
		Own->ConfirmVideoMode();
		Own->SaveSettings();
	}
	GShown = Want;
}

/* What the player chose for the screen: whole or in a window, how good the picture is, how many pictures. See "The screen" in Docs/likes.md. What each level means stands in Unreal's own BaseScalability.ini, and what is other here in Config/DefaultScalability.ini.
   As long as everything is as usual nothing is set here, so that the numbers of Config/DefaultEngine.ini and of a test count. */
#include "RvPlayer.h"
#include "RvWorld.h"
#include "rvui/quality.h"
#include "Engine/Engine.h"
#include "GameFramework/GameUserSettings.h"
#include "HAL/IConsoleManager.h"
#include "Scalability.h"

namespace
{
	rvui::Display GShown; ///< What is set now.
	void Set(const TCHAR* Name, auto Value) { if (auto* V = IConsoleManager::Get().FindConsoleVariable(Name)) V->Set(Value, ECVF_SetByCode); }
}

/** Unreal keeps this one itself, and the player can change it with Alt and Enter. */
void RvReadScreen()
{
	if (const UGameUserSettings* Own = UGameUserSettings::GetGameUserSettings()) GRvTaste.display.window = Own->GetFullscreenMode() == EWindowMode::Windowed;
	GShown.window = GRvTaste.display.window;
}

/** For tests: -RvQuality=0 to 3, from Low to Ultra, and -RvChoose. Without that a test never chooses, or it would measure another quality than the one before it. */
void RvAskScreen(bool bTests)
{
	int32 Level = 3;
	const bool bAsked = FParse::Value(FCommandLine::Get(), TEXT("RvQuality="), Level);
	if (bAsked) GRvTaste.display = rvui::OfQuality(GRvTaste.display, rvui::Display::Level(FMath::Clamp(Level, 0, 3)));
	if (FParse::Param(FCommandLine::Get(), TEXT("RvChoose"))) GRvTaste.display.choose = true;
	else if (bAsked || bTests) GRvTaste.display.choose = false;
}

void RvShowScreen()
{
	rvui::Display Want = GRvTaste.display;
	if (Want.choose) { Want.wait = false; Want.most = 0; } // A card that may rest goes slower, and then its time says nothing.
	/* First the levels, because Unreal sets the sharpness along with them. It also keeps them itself and reads them at the start, so ask what it has now. */
	const Scalability::FQualityLevels Has = Scalability::GetQualityLevels();
	Scalability::FQualityLevels Q = Has;
	Q.ShadowQuality = int32(Want.shadows);
	Q.GlobalIlluminationQuality = int32(Want.glow);
	Q.ReflectionQuality = int32(Want.mirrors);
	Q.AntiAliasingQuality = int32(Want.edges);
	Q.EffectsQuality = Q.PostProcessQuality = Q.ShadingQuality = int32(Want.air);
	Q.ViewDistanceQuality = int32(Want.reach);
	const bool bLevels = !(Q == Has);
	if (bLevels) Scalability::SetQualityLevels(Q);
	/* -RvDetail=0.7: how far away small things are seen, beside the usual. For measuring. */
	static const double Asked = [] { float V = 1; FParse::Value(FCommandLine::Get(), TEXT("RvDetail="), V); return FMath::Clamp(double(V), 0.3, 3.0); }();
	ARvWorld::ChosenRichness = FRvRichness::Of(int32(Want.reach), int32(Want.shadows));
	ARvWorld::ChosenRichness.Detail *= Asked;
	/* -RvLooseLit: at every level, as until version 48. To compare. */
	static const bool bLit = FParse::Param(FCommandLine::Get(), TEXT("RvLooseLit"));
	ARvWorld::ChosenRichness.bLooseLit = bLit || Want.glow >= rvui::Display::Level::Ultra;
	if (Want.sharp != GShown.sharp || bLevels) Set(TEXT("r.ScreenPercentage"), Want.sharp);
	/* How exact the shapes are, in pixels. DefaultScalability.ini may not say this one. */
	static constexpr float SHAPES[] = {2, 1.5f, 1, 1};
	if (Want.reach != GShown.reach) Set(TEXT("r.Nanite.MaxPixelsPerEdge"), SHAPES[FMath::Clamp(int32(Want.reach), 0, 3)]);
	/* At Low shadows are half as sharp, so they begin twice as far from the surface: slates and blinds threw rows of dark teeth on themselves (38). 0.5 is Unreal's own. */
	if (Want.shadows != GShown.shadows) Set(TEXT("r.Shadow.Virtual.NormalBias"), int32(Want.shadows) == 0 ? 2.f : 0.5f);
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

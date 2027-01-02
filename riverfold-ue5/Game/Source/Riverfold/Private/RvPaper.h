/* The look of everything that lies over the land: warm paper with clay buttons, or the dark evening version. All colours of the game's own panels are here and nowhere else. See Docs/page.md and Art/PANELS.md. */
#pragma once
#include "CoreMinimal.h"
#include "RvPlayer.h"
#include "rvui/paint.h"
#include <optional>

struct FPostProcessSettings;
void RvFade(FPostProcessSettings& S, int32 How); ///< RvPress.cpp: a photo as it was made in its time.

/** The colours, made from the palette of Art at the start of a frame, when light or dark was chosen. A file gives them its own short names: static const FLinearColor& Dim = GRvInks.Soft; */
struct FRvInks
{
	FLinearColor Ink, Soft, Gold, Good, Bad, Line; ///< Texts on paper.
	FLinearColor OnTip;                            ///< On the small dark notes: names over the land.
	FLinearColor Paper;                            ///< The ground itself.
	FLinearColor Over;                             ///< Thin, over a row below the mouse.
	bool bDark = false, bRolled = false, bPinned = false, bPins = false;
};
extern FRvInks GRvInks;

/** One window as it was drawn last. It is only made again when something in it changed. */
struct FRvDrawn
{
	struct FKey
	{
		const void* Sheet = nullptr;
		double Wide = 0, Tall = 0, Scroll = 0, Scale = 0;
		int32 Hover = -1;
		bool bDown = false, bPulls = false, bAsked = false, bCaret = true, bDark = false, bRolled = false, bPinned = false, bPins = false, bBack = false, bClear = false;
		int64 Number = 0;
		uint32 Tongue = 0;
		std::string Typed, Asked;
		bool operator==(const FKey&) const = default;
	};
	FKey Key;
	TSharedPtr<const rvui::Sheet, ESPMode::ThreadSafe> Sheet; ///< The places for the mouse point into it.
	int32 Slot = 0;
	rvui::Window Of = rvui::Window::None;                     ///< Some windows have pictures of their own.
	rvui::Page Page;
	rvui::Mesh Mesh;
	std::vector<std::optional<ARvPlayer::FUiAct>> Acts;       ///< What each place of Page.hits does.
	TArray<TSharedPtr<class FCanvasTriangleItem>> Items;      ///< One for each stroke of the mesh; none where that is a picture.
	FVector2D At = FVector2D(-1e9, -1e9);                     ///< Where the triangles lie.
	const class FTexture* From = nullptr;
};

/** What stays between two frames. */
struct FRvLook
{
	explicit FRvLook(int32 Side) : Atlas(Side) {}
	rvui::Atlas Atlas;
	TSharedPtr<FRvDrawn> Panes[RV_PANES];
	double Unit = 1;                        ///< Pixels for one unit of the pages: the height of the screen, times the size that the player likes.
	int32 Colours = -1;                     ///< Light or dark: for which GRvInks was made.
	bool bZeroed = false;
};

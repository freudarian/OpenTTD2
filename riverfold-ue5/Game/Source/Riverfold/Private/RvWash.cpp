/* Colours on the land: speed limits, slopes, owners and so on. What gets which colour stands in Ui/src/wash.cpp. The world is read between two steps
 * of the rules, the piece itself is made beside the frame, and the old one stays until the new one is ready. See Docs/windows.md, "Colours on the land". */
#include "RvLines.h"
#include "RvPaper.h"
#include "RvWorld.h"
#include "Tasks/Task.h"
#include "rvui/wash.h"

void ARvWorld::UpdateWash(float Delta)
{
	const rvui::Wash Wants = GRvTaste.wash != rvui::Wash::None ? GRvTaste.wash : WashHand; // What the player chose goes before what the tool in the hand would like.
	TSharedPtr<FRvPreview> Done;
	while (Washings->Dequeue(Done)) { bWashing = false; WashShown = Done; }
	if (Wants == rvui::Wash::None) { WashShown = nullptr; WashIs = Wants; }
	if (WashShown && WashShown->Mesh && !WashShown->bUploaded) { WashShown->Mesh->Upload(); WashShown->bUploaded = true; }
	const TSharedPtr<FRvGpuMesh> Mesh = WashShown ? WashShown->Mesh : nullptr;
	if (WashPart->Mesh != Mesh) WashPart->Show(Mesh, WashShown ? WashShown->Origin : FVector::ZeroVector);
	WashAge += Delta;
	if (Wants == rvui::Wash::None || bWashing || !Moment || !Moment->Map) return;

	const FVector2D At = WashWish;
	const double Half = rvui::WashHalf(WashFar);
	/* Slopes and heights only change when somebody builds or digs. The others a little all the time. */
	const bool bOld = WashIs != Wants || bWashClear != GRvTaste.clear || WashHalf != Half || FVector2D::Distance(At, WashAt) > Half * 0.3 || (WashChanges != Changes && WashAge > 0.5) || (!rvui::OnlyLand(Wants) && WashAge > (Wants == rvui::Wash::Traffic ? 2.0 : Wants == rvui::Wash::Profit ? 20.0 : 6.0));
	if (!bOld) return;
	TSharedPtr<rvui::Washed> Seen = MakeShared<rvui::Washed>();
	const rv::Vec2 Middle{At.X, At.Y};
	if (!rvui::OnlyLand(Wants) && !Glance([&](const rv::World& W) {
		*Seen = rvui::WashLand(W, Wants, Middle, Half, RvMe(), [](const rv::Company& C) {
			const FColor P = RvPaintColour(C.id).ToFColor(false); // As on its vehicles and on the map.
			return uint32(P.R) << 16 | uint32(P.G) << 8 | uint32(P.B);
		});
	}, false)) return;
	bWashing = true;
	WashIs = Wants; WashHalf = Half; WashAt = At; WashAge = 0; WashChanges = Changes; bWashClear = GRvTaste.clear;
	UE::Tasks::Launch(TEXT("RvWash"), [Shared = Shared, Out = Washings, Seen, Wants, Middle, Half, bClear = bWashClear, Trees = Moment->Trees] {
		TSharedPtr<FRvPreview> Look;
		if (const FRvReading May(*Shared); May)
		{
			if (rvui::OnlyLand(Wants)) *Seen = rvui::WashGround(Shared->World->land, Wants, Middle, Half, Trees.get());
			Look = MakeWash(*Seen, Shared->World->land, bClear);
		}
		Out->Enqueue(MoveTemp(Look));
	}, UE::Tasks::ETaskPriority::Normal);
}

bool ARvWorld::WashReady(rvui::Wash Which) const
{
	if (Which == rvui::Wash::None) return !WashShown && !WashPart->Mesh;
	return WashIs == Which && !bWashing && WashShown && WashShown->Mesh && WashPart->Mesh == WashShown->Mesh;
}

/* Colours on the land: speed limits, slopes, owners, jams and served houses. What gets which colour stands in Ui/src/wash.cpp. The world is read between two steps
 * of the rules, the piece itself is made beside the frame, and the old one stays until the new one is ready. See Docs/windows.md, "Colours on the land". */
#include "RvLines.h"
#include "RvPaper.h"
#include "RvWorld.h"
#include "Tasks/Task.h"
#include "rvui/wash.h"

void ARvWorld::UpdateWash(float Delta)
{
	const rvui::Wash Wants = GRvTaste.wash;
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
	/* Slopes only change when somebody builds or digs. The others a little all the time. */
	const bool bOld = WashIs != Wants || WashHalf != Half || FVector2D::Distance(At, WashAt) > Half * 0.3 || (WashChanges != Changes && WashAge > 0.5) || (Wants != rvui::Wash::Slopes && WashAge > (Wants == rvui::Wash::Traffic ? 2.0 : 6.0));
	if (!bOld) return;
	TSharedPtr<rvui::Washed> Seen = MakeShared<rvui::Washed>();
	const rv::Vec2 Middle{At.X, At.Y};
	if (Wants != rvui::Wash::Slopes && !Glance([&](const rv::World& W) {
		*Seen = rvui::WashLand(W, Wants, Middle, Half, RvMe(), [](const rv::Company& C) {
			const FColor P = RvPaintColour(C.id).ToFColor(false); // As on its vehicles and on the map.
			return uint32(P.R) << 16 | uint32(P.G) << 8 | uint32(P.B);
		});
	}, false)) return;
	bWashing = true;
	WashIs = Wants; WashHalf = Half; WashAt = At; WashAge = 0; WashChanges = Changes;
	UE::Tasks::Launch(TEXT("RvWash"), [Shared = Shared, Out = Washings, Seen, Wants, Middle, Half] {
		TSharedPtr<FRvPreview> Look;
		if (const FRvReading May(*Shared); May)
		{
			if (Wants == rvui::Wash::Slopes) *Seen = rvui::WashSlopes(Shared->World->land, Middle, Half);
			Look = MakeWash(*Seen, Shared->World->land);
		}
		Out->Enqueue(MoveTemp(Look));
	}, UE::Tasks::ETaskPriority::Normal);
}

bool ARvWorld::WashReady(rvui::Wash Which) const
{
	if (Which == rvui::Wash::None) return !WashShown && !WashPart->Mesh;
	return WashIs == Which && !bWashing && WashShown && WashShown->Mesh && WashPart->Mesh == WashShown->Mesh;
}

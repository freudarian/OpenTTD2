// Shows the things of RvNear: one set of instances for each piece, one mesh for each wall, and texts on boards.
#include "RvNear.h"
#include "RvWorld.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "HAL/IConsoleManager.h"

using namespace rv;

struct FRvNearShown
{
	TMap<uint64, FRvThingPtr> Things;
	TMap<int32, UInstancedStaticMeshComponent*> Parts;  ///< For each piece. KeptPlants holds them.
	TSet<int32> Changed;                                ///< Pieces whose instances must be put again.
	/* With -RvNearSlots: each instance keeps its place in the list, so only what changed is sent to the graphics card. */
	struct FSlots { TArray<int32> Free; int32 Count = 0; };
	TMap<int32, FSlots> Slots;
	TMap<uint64, TMap<int32, TArray<int32>>> Held;      ///< For each thing and piece, its places.
	TArray<TPair<uint64, FRvThingPtr>> Waiting;         ///< Things to take away (no thing) or to put, in this order.
	TMap<uint64, URvPatchComponent*> Bodies;
	TArray<URvPatchComponent*> SpareBodies;
	TMap<uint64, URvPatchComponent*> Shores;
	TArray<URvPatchComponent*> SpareShores;
	TMap<uint64, URvPatchComponent*> Ditches;
	TArray<URvPatchComponent*> SpareDitches;
	TMap<uint64, TArray<UTextRenderComponent*>> Words;
	TArray<UTextRenderComponent*> SpareWords;
	UE::Tasks::TTask<TSharedPtr<FRvNearFound>> Finding;
	TSharedPtr<FRvNearMemory, ESPMode::ThreadSafe> Memory = MakeShared<FRvNearMemory, ESPMode::ThreadSafe>(); ///< Belongs to the worker while Finding runs.
	double Asked = -1e9;
	double Slowest = 0;
	bool bBare = false;                                 ///< Winter: the trees have no leaves.
	bool bSimple = false;                               ///< The trees are the simpler ones, see FRvRichness.
};

/** Which pieces of a thing must be shown again. */
static void Renew(TSet<int32>& Changed, const FRvThing& T) { for (const auto& [Piece, Where] : T.Where) Changed.Add(Piece); }

void ARvWorld::LeaveNear(bool bHide)
{
	static bool bGone = false;
	if (!NearShown || (!bHide && !bGone)) return;
	bGone = bHide;
	for (auto& [Piece, Part] : NearShown->Parts) if (Part) Part->SetHiddenInGame(bHide);
	for (auto* List : {&NearShown->Bodies, &NearShown->Shores, &NearShown->Ditches}) for (auto& [Key, Part] : *List) if (Part) Part->SetHiddenInGame(bHide);
	for (auto* List : {&NearShown->SpareBodies, &NearShown->SpareShores, &NearShown->SpareDitches}) for (URvPatchComponent* Part : *List) if (Part) Part->SetHiddenInGame(bHide);
}

int32 ARvWorld::ShoresNear(const FVector2D& Place, double Around) const
{
	int32 N = 0;
	if (NearShown) for (const auto& [Key, Strip] : NearShown->Shores) N += Strip && Strip->IsShowing() && FVector2D::Distance(FVector2D(Strip->GetComponentLocation()) / 100, Place) < Around;
	return N;
}
bool ARvWorld::NearThing(const FString& Name, const FVector2D& Place, FVector& Found) const
{
	int32 Most = 0;
	if (NearShown) for (const auto& [Key, T] : NearShown->Things)
	{
		if (Name != RvNearName(T->What) || FVector2D::Distance(FVector2D(T->Middle), Place) > 700) continue;
		int32 N = 0;
		for (const auto& [Piece, Where] : T->Where) N += Where.Num();
		if (N > Most) { Most = N; Found = T->Middle; }
	}
	return Most > 0;
}
void ARvWorld::HideShores(bool bHide) { if (NearShown) for (const auto& [Key, Strip] : NearShown->Shores) if (Strip) Strip->SetVisibility(!bHide); }

void ARvWorld::UpdateNear(float Delta)
{
	static const bool bOff = FParse::Param(FCommandLine::Get(), TEXT("RvNoNear"));
	Shaking = 0;
	if (bOff || !Moment || !Moment->Map || !Moment->More || !Moment->Net) return;
	if (!NearShown) NearShown = MakeShared<FRvNearShown>();
	FRvNearShown& N = *NearShown;
	const bool bNight = Darkness(Light, Sky) > 0.6;
	static const bool bSlots = FParse::Param(FCommandLine::Get(), TEXT("RvNearSlots"));

	/* Take what is ready. */
	if (N.Finding.IsValid() && N.Finding.IsCompleted())
	{
		const TSharedPtr<FRvNearFound> Found = N.Finding.GetResult();
		N.Finding = {};
		if (Found->bMore) N.Asked = -1e9;                 // Go on at once.
		auto Drop = [&](uint64 Key) {
			FRvThingPtr Old;
			if (!N.Things.RemoveAndCopyValue(Key, Old)) return;
			if (bSlots) N.Waiting.Emplace(Key, nullptr); else Renew(N.Changed, *Old);
			URvPatchComponent* Body = nullptr;
			if (N.Bodies.RemoveAndCopyValue(Key, Body)) { Body->Show(nullptr, FVector::ZeroVector); N.SpareBodies.Add(Body); }
			if (N.Shores.RemoveAndCopyValue(Key, Body)) { Body->Show(nullptr, FVector::ZeroVector); N.SpareShores.Add(Body); }
			if (N.Ditches.RemoveAndCopyValue(Key, Body)) { Body->Show(nullptr, FVector::ZeroVector); N.SpareDitches.Add(Body); }
			TArray<UTextRenderComponent*> Words;
			if (N.Words.RemoveAndCopyValue(Key, Words)) for (UTextRenderComponent* W : Words) { W->SetVisibility(false); N.SpareWords.Add(W); }
		};
		for (const uint64 Key : Found->Gone) Drop(Key);
		for (const FRvThingPtr& T : Found->Fresh)
		{
			Drop(T->Key);
			N.Things.Add(T->Key, T);
			if (bSlots) N.Waiting.Emplace(T->Key, T); else Renew(N.Changed, *T);
			if (T->Body)
			{
				T->Body->Upload();
				URvPatchComponent* Body = N.SpareBodies.Num() ? N.SpareBodies.Pop(EAllowShrinking::No) : AddPatch(ArtMaterial, true);
				Body->Show(T->Body, T->Middle * 100);
				N.Bodies.Add(T->Key, Body);
			}
			if (T->Shore && ShoreMaterial)
			{
				T->Shore->Upload();
				URvPatchComponent* Strip = N.SpareShores.Num() ? N.SpareShores.Pop(EAllowShrinking::No) : AddPatch(ShoreMaterial, false);
				Strip->Show(T->Shore, T->Middle * 100);
				N.Shores.Add(T->Key, Strip);
			}
			if (T->Ditch && DitchMaterial)
			{
				T->Ditch->Upload();
				URvPatchComponent* Strip = N.SpareDitches.Num() ? N.SpareDitches.Pop(EAllowShrinking::No) : AddPatch(DitchMaterial, false);
				Strip->Show(T->Ditch, T->Middle * 100);
				N.Ditches.Add(T->Key, Strip);
			}
			for (const FRvWords& W : T->Words)
			{
				UTextRenderComponent* C = N.SpareWords.Num() ? N.SpareWords.Pop(EAllowShrinking::No) : nullptr;
				if (!C)
				{
					C = NewObject<UTextRenderComponent>(this);
					C->SetupAttachment(RootComponent);
					C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
					C->SetHorizontalAlignment(EHTA_Center);
					C->SetVerticalAlignment(EVRTA_TextCenter);
					C->SetTextRenderColor(FColor(38, 33, 28));
					C->SetCastShadow(false);
					C->SetCullDistance(25000);
					C->RegisterComponent();
					KeptWords.Add(C);
				}
				/* Two lines when it is long, and smaller letters until it fits. A letter is about .55 of its height wide. */
				FString Text = W.Text;
				int32 Longest = Text.Len();
				if (Text.Len() > 22)
				{
					int32 Best = INDEX_NONE;
					for (int32 i = 0; i < Text.Len(); i++) if (Text[i] == TEXT(' ') && (Best == INDEX_NONE || FMath::Abs(i - Text.Len() / 2) < FMath::Abs(Best - Text.Len() / 2))) Best = i;
					if (Best != INDEX_NONE) { Longest = FMath::Max(Best, Text.Len() - Best - 1); Text = Text.Left(Best) + TEXT("<br>") + Text.Mid(Best + 1); }
				}
				C->SetText(FText::FromString(Text));
				C->SetWorldSize(float(FMath::Min(W.High, W.Wide / (0.55 * FMath::Max(1, Longest))) * 100));
				C->SetWorldLocationAndRotation(W.At * 100, FRotationMatrix::MakeFromXZ(W.Out, FVector::UpVector).Rotator());
				C->SetVisibility(true);
				N.Words.FindOrAdd(T->Key).Add(C);
			}
		}
	}

	/* Where the nearest edge of the water, the nearest reeds and the nearest machine of road works are, for the ear: twice in a second. */
	if (Frame % 30 == 0)
	{
		double Lap = 1e18, Reeds = 1e18, Dug = 1e18;
		for (const auto& [Key, T] : N.Things)
		{
			if (T->What == ERvNear::Works) for (const art::RoadWorksLook::Machine& M : T->Machines.machines)
			{
				const FVector At(M.at.o.x, M.at.o.y, M.at.o.z + 1);
				const double Far = FVector::DistSquared(At, ViewPoint);
				if (Far < Dug) { Dug = Far; DugAt = At; DugId = T->Seed; }
			}
			if (T->What != ERvNear::Bank || FVector::Dist(T->Middle, ViewPoint) > 220) continue;
			for (const auto& [Piece, Where] : T->Where) for (const FTransform& P : Where)
			{
				const FVector At = P.GetLocation() / 100;
				const double Far = FVector::DistSquared(At, ViewPoint);
				if (Far < Lap) { Lap = Far; LapAt = At; }
				if (Piece == art::piece::REEDS && Far < Reeds) { Reeds = Far; ReedsAt = At; }
			}
		}
		LapFar = FMath::Sqrt(Lap); ReedsFar = FMath::Sqrt(Reeds); DugFar = FMath::Sqrt(Dug);
	}

	/* Look around again, a few times in a second. */
	if (!N.Finding.IsValid() && Seconds - N.Asked > 0.3)
	{
		N.Asked = Seconds;
		FRvNearAsk Ask;
		Ask.Now = Moment;
		Ask.Reach = Showing.Detail;
		Ask.Eye = ViewPoint;
		Ask.bPeople = !bNight && Sky.rain < 0.5 && SkyWhite < 0.5;
		Ask.bNoSlopes = bNoSlopes;
		static const bool bAll = FParse::Param(FCommandLine::Get(), TEXT("RvNearAll"));
		Ask.Memory = N.Memory; Ask.Most = bAll ? 0 : 0.008;
		for (const auto& [Key, T] : N.Things) Ask.Have.Add(Key, {T->State, T->Level});
		N.Finding = UE::Tasks::Launch(TEXT("RvNear"), [Shared = Shared, Ask = MoveTemp(Ask)]() -> TSharedPtr<FRvNearFound> {
			const FRvReading May(*Shared);
			if (!May) return MakeShared<FRvNearFound>();
			return FindNear(Shared->World->land, Ask);
		}, UE::Tasks::ETaskPriority::BackgroundNormal);
	}

	/* In winter the trees beside roads have no leaves. */
	if (const bool bBare = Year.leaves < 0.5, bSimple = Showing.bCalm; bBare != N.bBare || bSimple != N.bSimple)
	{
		N.bBare = bBare; N.bSimple = bSimple;
		for (const auto& [Piece, Part] : N.Parts) if (Part && Part->GetStaticMesh() != TownMesh(Piece, bBare, bSimple)) Part->SetStaticMesh(TownMesh(Piece, bBare, bSimple));
	}
	const auto MeshOf = [&](int32 Piece) { return TownMesh(Piece, N.bBare, N.bSimple); };

	/* Put the instances of what changed, for at most a millisecond. */
	const double Start = FPlatformTime::Seconds();
	for (auto It = N.Changed.CreateIterator(); It && FPlatformTime::Seconds() - Start < 0.001; ++It)
	{
		const int32 k = *It;
		It.RemoveCurrent();
		TArray<FTransform> Where;
		TArray<float> Tint;
		for (const auto& [Key, T] : N.Things) if (const TArray<FTransform>* W = T->Where.Find(k)) { Where.Append(*W); Tint.Append(T->Tint[k]); }
		UInstancedStaticMeshComponent*& Part = N.Parts.FindOrAdd(k);
		if (!Part && Where.IsEmpty()) continue;
		if (!Part) { Part = AddInstances(MeshOf(k), {}); Part->SetNumCustomDataFloats(3); }
		Part->ClearInstances();
		if (Where.IsEmpty()) continue;
		RvCheckPlaces(Part, Where);
		Part->AddInstances(Where, false, true, false);
		Part->SetCustomData(0, Where.Num() - 1, Tint, true);
	}
	int32 Done = 0;
	for (; Done < N.Waiting.Num() && FPlatformTime::Seconds() - Start < 0.001; Done++)
	{
		const auto& [Key, T] = N.Waiting[Done];
		if (!T)
		{
			/* A place that is free waits far below the ground. */
			static const FTransform Hidden(FQuat::Identity, FVector(0, 0, -30000), FVector(0.001));
			TMap<int32, TArray<int32>> Old;
			if (!N.Held.RemoveAndCopyValue(Key, Old)) continue;
			for (const auto& [k, Places] : Old)
			{
				UInstancedStaticMeshComponent* Part = N.Parts.FindRef(k);
				for (int32 i = 0; i < Places.Num(); i++) Part->UpdateInstanceTransform(Places[i], Hidden, false, i == Places.Num() - 1, true);
				N.Slots.FindOrAdd(k).Free.Append(Places);
			}
			continue;
		}
		TMap<int32, TArray<int32>>& Mine = N.Held.FindOrAdd(Key);
		for (const auto& [k, Where] : T->Where)
		{
			UInstancedStaticMeshComponent*& Part = N.Parts.FindOrAdd(k);
			if (!Part) { Part = AddInstances(MeshOf(k), {}); Part->SetNumCustomDataFloats(3); }
			FRvNearShown::FSlots& S = N.Slots.FindOrAdd(k);
			TArray<int32>& Places = Mine.FindOrAdd(k);
			const TArray<float>& Tint = T->Tint[k];
			const int32 Again = FMath::Min(S.Free.Num(), Where.Num());
			for (int32 i = 0; i < Again; i++)
			{
				const int32 Place = S.Free.Pop(EAllowShrinking::No);
				Places.Add(Place);
				for (int32 c = 0; c < 3; c++) Part->SetCustomDataValue(Place, c, Tint[i * 3 + c], false);
				RvCheckPlaces(Part, &Where[i], 1, Place);
				Part->UpdateInstanceTransform(Place, Where[i], false, i == Again - 1, true);
			}
			if (Again == Where.Num()) continue;
			TArray<FTransform> More;
			TArray<float> MoreTint;
			for (int32 i = Again; i < Where.Num(); i++) { More.Add(Where[i]); MoreTint.Append({Tint[i * 3], Tint[i * 3 + 1], Tint[i * 3 + 2]}); Places.Add(S.Count++); }
			RvCheckPlaces(Part, More);
			Part->AddInstances(More, false, true, false);
			Part->SetCustomData(S.Count - More.Num(), S.Count - 1, MoreTint, true);
		}
	}
	N.Waiting.RemoveAt(0, Done);
	if (N.Changed.Num() || N.Waiting.Num()) bComplete = false;

	/* What moves. */
	FRvNearPose Pose;
	Pose.Tick = Moment->Tick;
	Pose.Seconds = Seconds;
	Pose.bNight = bNight;
	Pose.bStorm = Sky.wind.Length() > 14;
	Pose.Wind = FMath::Atan2(Sky.wind.y, Sky.wind.x);
	Pose.View.eye = {ViewPoint.X, ViewPoint.Y, ViewPoint.Z};
	Pose.View.far = 160;
	Pose.View.seconds = Moment->Tick * World::STEP + SimTime;
	Pose.View.rain = Sky.rain;
	Pose.View.year = Moment->Date.year;
	Pose.Whole = WaitersWhole();
	std::vector<art::Placement> Out;
	for (const auto& [Key, T] : N.Things) PoseNear(*T, *Moment, Pose, Out);

	std::vector<art::Mark> Marks;
	PoseTroubles(*Moment, Land(), ViewPoint, FMath::Clamp(SimTime / World::STEP, 0.0, 1.0), Out, Marks, Shaking);
	for (const art::Placement& P : Out) Loose.Add(P);
	for (int32 i = 0; i < int32(Marks.size()); i++)
	{
		using Kind = art::Mark::Kind;
		const art::Mark& M = Marks[i];
		if (M.kind == Kind::Lamp) continue;
		const double Every = M.kind == Kind::Flame ? 0.1 : M.kind == Kind::Dust ? 0.4 : 0.3, Shift = i * 0.037;
		if (FMath::FloorToDouble((Seconds + Shift) / Every) == FMath::FloorToDouble((Seconds - Delta + Shift) / Every)) continue;
		const FVector At(M.at.x, M.at.y, M.at.z);
		const float Size = FMath::Clamp(float(M.size), 0.25f, 5.f);
		if (M.kind == Kind::Flame) Puff(At, FVector(0.2, 0, 2), Size * 0.6f, -Size * 0.3f, 0.7f, FLinearColor(1, 0.36f, 0.05f, 0.75f));
		else if (M.kind == Kind::Dust) Puff(At, FVector(0.4, 0.2, 0.5), Size * 0.6f, 0.6f, 3, FLinearColor(0.45f, 0.38f, 0.28f, 0.22f));
		else if (M.kind == Kind::Steam) Puff(At, FVector(0.3, 0.1, 1.5), Size * 0.6f, 0.8f, 1.8f, FLinearColor(0.92f, 0.95f, 0.97f, 0.35f));
		else Puff(At, FVector(1.1, 0.4, 2.4), Size, 1, 8, FLinearColor(0.08f, 0.075f, 0.07f, 0.34f));
	}

	/* With -RvNearLog: what is there, and what it costs. */
	static const bool bLog = FParse::Param(FCommandLine::Get(), TEXT("RvNearLog"));
	N.Slowest = FMath::Max(N.Slowest, FPlatformTime::Seconds() - Start);
	if (bLog && Frame % 300 == 0)
	{
		int32 Count[int32(ERvNear::COUNT)] = {}, Pieces = 0;
		for (const auto& [Key, T] : N.Things) { Count[int32(T->What)]++; for (const auto& [Piece, Where] : T->Where) Pieces += Where.Num(); }
		FString Text;
		for (int32 i = 0; i < int32(ERvNear::COUNT); i++) if (Count[i]) Text += FString::Printf(TEXT(" %s %d"), RvNearName(ERvNear(i)), Count[i]);
		UE_LOG(LogTemp, Display, TEXT("Riverfold near:%s; %d pieces that stand, %d that move, slowest %.2f ms"), *Text, Pieces, int32(Out.size()), N.Slowest * 1000);
		UE_LOG(LogTemp, Display, TEXT("Riverfold: %.0f things a frame sent again, %.0f spared"), double(Sent) / 300, double(Spared) / 300);
		Sent = Spared = 0;
		N.Slowest = 0;
	}
}

void ARvWorld::NearLamps(std::vector<art::NightLight>& All) const
{
	if (NearShown) for (const auto& [Key, T] : NearShown->Things) All.insert(All.end(), T->Lights.begin(), T->Lights.end());
}

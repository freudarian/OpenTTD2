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
	TMap<uint64, URvPatchComponent*> Bodies;
	TArray<URvPatchComponent*> SpareBodies;
	TMap<uint64, URvPatchComponent*> Shores;
	TArray<URvPatchComponent*> SpareShores;
	TMap<uint64, TArray<UTextRenderComponent*>> Words;
	TArray<UTextRenderComponent*> SpareWords;
	UE::Tasks::TTask<TSharedPtr<FRvNearFound>> Finding;
	TSharedPtr<FRvNearMemory, ESPMode::ThreadSafe> Memory = MakeShared<FRvNearMemory, ESPMode::ThreadSafe>(); ///< Belongs to the worker while Finding runs.
	double Asked = -1e9;
	double Slowest = 0;
};

/** Which pieces of a thing must be shown again. */
static void Renew(TSet<int32>& Changed, const FRvThing& T) { for (const auto& [Piece, Where] : T.Where) Changed.Add(Piece); }

void ARvWorld::UpdateNear(float Delta)
{
	static const bool bOff = FParse::Param(FCommandLine::Get(), TEXT("RvNoNear"));
	Shaking = 0;
	if (bOff || !Moment || !Moment->Map || !Moment->More || !Moment->Net) return;
	if (!NearShown) NearShown = MakeShared<FRvNearShown>();
	FRvNearShown& N = *NearShown;
	const bool bNight = Darkness(Light, Sky) > 0.6;

	/* Take what is ready. */
	if (N.Finding.IsValid() && N.Finding.IsCompleted())
	{
		const TSharedPtr<FRvNearFound> Found = N.Finding.GetResult();
		N.Finding = {};
		if (Found->bMore) N.Asked = -1e9;                 // Go on at once.
		auto Drop = [&](uint64 Key) {
			FRvThingPtr Old;
			if (!N.Things.RemoveAndCopyValue(Key, Old)) return;
			Renew(N.Changed, *Old);
			URvPatchComponent* Body = nullptr;
			if (N.Bodies.RemoveAndCopyValue(Key, Body)) { Body->Show(nullptr, FVector::ZeroVector); N.SpareBodies.Add(Body); }
			if (N.Shores.RemoveAndCopyValue(Key, Body)) { Body->Show(nullptr, FVector::ZeroVector); N.SpareShores.Add(Body); }
			TArray<UTextRenderComponent*> Words;
			if (N.Words.RemoveAndCopyValue(Key, Words)) for (UTextRenderComponent* W : Words) { W->SetVisibility(false); N.SpareWords.Add(W); }
		};
		for (const uint64 Key : Found->Gone) Drop(Key);
		for (const FRvThingPtr& T : Found->Fresh)
		{
			Drop(T->Key);
			N.Things.Add(T->Key, T);
			Renew(N.Changed, *T);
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

	/* Look around again, a few times in a second. */
	if (!N.Finding.IsValid() && Seconds - N.Asked > 0.3)
	{
		N.Asked = Seconds;
		FRvNearAsk Ask;
		Ask.Now = Moment;
		Ask.Eye = ViewPoint;
		Ask.bPeople = !bNight && Sky.rain < 0.5 && SkyWhite < 0.5;
		static const bool bAll = FParse::Param(FCommandLine::Get(), TEXT("RvNearAll"));
		Ask.Memory = N.Memory; Ask.Most = bAll ? 0 : 0.008;
		for (const auto& [Key, T] : N.Things) Ask.Have.Add(Key, {T->State, T->Level});
		N.Finding = UE::Tasks::Launch(TEXT("RvNear"), [Shared = Shared, Ask = MoveTemp(Ask)]() -> TSharedPtr<FRvNearFound> {
			const FRvReading May(*Shared);
			if (!May) return MakeShared<FRvNearFound>();
			return FindNear(Shared->World->land, Ask);
		}, UE::Tasks::ETaskPriority::BackgroundNormal);
	}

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
		if (!Part) { Part = AddInstances(PieceMeshes[k], {}); Part->SetNumCustomDataFloats(3); }
		Part->ClearInstances();
		if (Where.IsEmpty()) continue;
		Part->AddInstances(Where, false, true, false);
		Part->SetCustomData(0, Where.Num() - 1, Tint, true);
	}
	if (N.Changed.Num()) bComplete = false;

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
		N.Slowest = 0;
	}
}

void ARvWorld::NearLamps(std::vector<art::NightLight>& All) const
{
	if (NearShown) for (const auto& [Key, T] : NearShown->Things) All.insert(All.end(), T->Lights.begin(), T->Lights.end());
}

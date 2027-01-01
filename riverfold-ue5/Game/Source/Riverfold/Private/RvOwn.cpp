/* Models and sounds of add-ons in the game. The files come from strangers: Ui/src/own.cpp has checked every size and number before anything here uses them.
   A thing shows the built-in model that it is like until its own one is ready, and also when there is none. */
#include "RvOwn.h"
#include "Interfaces/IAudioFormat.h" // FSoundQualityInfo
#include "RvEvening.h"
#include "RvNear.h"
#include "RvWorld.h"
#include "Async/Async.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "ImageUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include "Sound/SoundWaveProcedural.h"
#include "StaticMeshResources.h"
#include "rvui/own.h"
#include "rvui/ride.h"
#include <atomic>
/* The part of the engine that unpacks .ogg. Without it only .wav plays. */
#if WITH_OGGVORBIS && __has_include("Decoders/VorbisAudioInfo.h")
#include "Decoders/VorbisAudioInfo.h"
#define RV_OGG 1
#else
#define RV_OGG 0
#endif

using namespace rv;

static_assert(RV_PIECES - art::piece::COUNT == rvui::MOST_MODELS);

/* ---------------------------------------------------------------- Which piece shows what */

namespace
{
	constexpr int32 KINDS = int32(Good::COUNT), NUMBERS = 4096;
	std::atomic<int16> GOwn[KINDS][NUMBERS];
	std::atomic<float> GSizes[rvui::MOST_MODELS][4]; ///< In the order of FRvOwnSize. They stand here before GOwn names the piece.
	static_assert(RV_PIECES < 32767);
	struct FWheel { art::V3 At; double Round = 1; int32 Piece = 0; };
	TArray<FWheel> GWheels[rvui::MOST_MODELS]; ///< Of each body. Only for the thread of the game.

	void ForgetPieces() { for (TArray<FWheel>& Is : GWheels) Is.Reset(); for (auto& Kind : GOwn) for (std::atomic<int16>& Is : Kind) Is.store(0, std::memory_order_relaxed); }
}
int32 RvOwnPiece(Good What, int32 Number) { return int32(What) < KINDS && Number >= 0 && Number < NUMBERS ? GOwn[int32(What)][Number].load(std::memory_order_acquire) : 0; }
FRvOwnSize RvOwnSize(int32 Piece)
{
	const int32 i = Piece - art::piece::COUNT;
	if (i < 0 || i >= rvui::MOST_MODELS) return {};
	const auto Of = [i](int32 k) { return double(GSizes[i][k].load(std::memory_order_relaxed)); };
	return {Of(0), Of(1), Of(2), Of(3)};
}
art::Placement RvOwnAt(int32 Piece, const art::Frame& Frame, const art::V3& Company)
{
	art::Placement P;
	P.piece = Piece; P.frame = Frame; P.tint = Company;
	return P;
}

void RvOwnDrives(int32 Piece, const art::Frame& Frame, const art::V3& Company, double Travelled, std::vector<art::Placement>& Out)
{
	Out.push_back(RvOwnAt(Piece, Frame, Company)); // First: who looks for the vehicle itself takes this one.
	if (const int32 i = Piece - art::piece::COUNT; i >= 0 && i < rvui::MOST_MODELS)
		for (const FWheel& W : GWheels[i]) Out.push_back(RvOwnAt(W.Piece, Frame.Moved(W.At).Tipped(FMath::Fmod(Travelled / W.Round, UE_TWO_PI)), Company));
}

/* ---------------------------------------------------------------- On the worker */

/** A model as the graphics card wants it. */
struct FRvOwnShape
{
	struct FPicture { TArray<TArray64<uint8>> Sizes; int32 Wide = 0, High = 0; UMaterialInterface* Made = nullptr; }; ///< Blue, green, red, alpha. Each one half as large as the one before, for far away. Made: on the thread of the game, and the first mesh with it keeps it.
	struct FPart { int32 First = 0, Triangles = 0, Low = 0, High = 0, Picture = -1; };
	TArray<FVector3f> Positions, Normals;
	TArray<FVector2f> Kinds, Uvs;
	TArray<FColor> Colours;
	TArray<uint32> Indices;
	TArray<FPart> Parts;
	TArray<TSharedPtr<FPicture, ESPMode::ThreadSafe>> Pictures; ///< A body and its wheels have the same ones.
	TArray<FWheel> Wheels;                                     ///< Piece: until the meshes are there, the place in Turning.
	TArray<TSharedPtr<FRvOwnShape, ESPMode::ThreadSafe>> Turning;
	int32 Piece = 0;
	FBox3f Box = FBox3f(ForceInit);
	TArray<TPair<Good, int32>> Shows;
};
struct FRvOwnRead
{
	TArray<TSharedPtr<FRvOwnShape, ESPMode::ThreadSafe>> Shapes;
	TArray<TPair<FString, TSharedPtr<const FRvOwnTone, ESPMode::ThreadSafe>>> Tones;
	TMap<int32, TSharedPtr<const TArray64<uint8>, ESPMode::ThreadSafe>> Rides; ///< As ARvWorld::OwnRides.
	TArray<FString> Left;
	std::atomic<bool> bStop{false};
};

static bool Unpack(const rvui::OwnModel::Picture& From, FRvOwnShape::FPicture& To)
{
	FImage Image;
	if (!FImageUtils::DecompressImage(From.bytes.data(), int64(From.bytes.size()), Image)) return false;
	Image.ChangeFormat(ERawImageFormat::BGRA8, EGammaSpace::sRGB);
	if (Image.SizeX != From.wide || Image.SizeY != From.high || Image.RawData.Num() != int64(From.wide) * From.high * 4) return false;
	To.Wide = From.wide; To.High = From.high;
	To.Sizes.Add(MoveTemp(Image.RawData));
	for (int32 W = To.Wide, H = To.High; W > 1 || H > 1;)
	{
		const int32 Nw = FMath::Max(1, W / 2), Nh = FMath::Max(1, H / 2);
		TArray64<uint8> Small;
		Small.SetNumUninitialized(int64(Nw) * Nh * 4);
		const uint8* Large = To.Sizes.Last().GetData();
		uint8* Put = Small.GetData();
		for (int32 y = 0; y < Nh; y++) for (int32 x = 0; x < Nw; x++) for (int32 k = 0; k < 4; k++)
		{
			const int64 X0 = FMath::Min(x * 2, W - 1), X1 = FMath::Min(x * 2 + 1, W - 1), Y0 = FMath::Min(y * 2, H - 1), Y1 = FMath::Min(y * 2 + 1, H - 1);
			*Put++ = uint8((Large[(Y0 * W + X0) * 4 + k] + Large[(Y0 * W + X1) * 4 + k] + Large[(Y1 * W + X0) * 4 + k] + Large[(Y1 * W + X1) * 4 + k] + 2) / 4);
		}
		To.Sizes.Add(MoveTemp(Small));
		W = Nw; H = Nh;
	}
	return true;
}

static void AddParts(const std::vector<rvui::OwnPart>& Parts, FRvOwnShape& Out)
{
	/* The same bytes as in the pieces, see AddShape. */
	auto Byte = [](float V) { return uint8(FMath::Clamp(FMath::Pow(FMath::Clamp(V, 0.f, 1.f), 1 / 2.2f) * 255 + 0.5f, 0.f, 255.f)); };
	for (const rvui::OwnPart& P : Parts)
	{
		if (P.corners.empty()) continue;
		FRvOwnShape::FPart& Part = Out.Parts.AddDefaulted_GetRef();
		Part.First = Out.Indices.Num(); Part.Triangles = int32(P.corners.size() / 3); Part.Low = Out.Positions.Num(); Part.High = Part.Low + int32(P.points.size()) - 1; Part.Picture = P.picture;
		for (const rvui::OwnPart::Point& Q : P.points)
		{
			const FVector3f At(Q.p[0] * 100, Q.p[1] * 100, Q.p[2] * 100);
			Out.Positions.Add(At); Out.Normals.Add(FVector3f(Q.n[0], Q.n[1], Q.n[2])); Out.Box += At;
			Out.Kinds.Add(FVector2f(Q.kind, Q.grain)); Out.Uvs.Add(FVector2f(Q.uv[0], Q.uv[1]));
			Out.Colours.Add(FColor(Byte(Q.rgb[0]), Byte(Q.rgb[1]), Byte(Q.rgb[2]), uint8(FMath::Clamp(Q.rough, 0.f, 1.f) * 255)));
		}
		/* Unreal wants the points the other way around. */
		for (size_t i = 0; i + 2 < P.corners.size(); i += 3) Out.Indices.Append({Part.Low + P.corners[i], Part.Low + P.corners[i + 2], Part.Low + P.corners[i + 1]});
	}
}
static TSharedPtr<FRvOwnShape, ESPMode::ThreadSafe> ShapeOf(const rvui::OwnModel& M)
{
	auto Out = MakeShared<FRvOwnShape, ESPMode::ThreadSafe>();
	for (const rvui::OwnModel::Picture& P : M.pictures) if (!Unpack(P, *Out->Pictures.Add_GetRef(MakeShared<FRvOwnShape::FPicture, ESPMode::ThreadSafe>()))) return nullptr;
	AddParts(M.parts, Out.Get());
	for (const std::vector<rvui::OwnPart>& Parts : M.turning)
	{
		const auto& Wheel = Out->Turning.Add_GetRef(MakeShared<FRvOwnShape, ESPMode::ThreadSafe>());
		Wheel->Pictures = Out->Pictures;
		AddParts(Parts, *Wheel);
	}
	for (const rvui::OwnModel::Wheel& W : M.wheels) Out->Wheels.Add({{W.at[0], W.at[1], W.at[2]}, W.round, W.shape});
	return Out;
}

static TSharedPtr<const FRvOwnTone, ESPMode::ThreadSafe> ToneOf(const rvui::OwnSound& S)
{
	auto Out = MakeShared<FRvOwnTone, ESPMode::ThreadSafe>();
	Out->Rate = S.rate; Out->Channels = S.channels;
	if (!S.samples.empty()) { Out->Samples.Append(S.samples.data(), int32(S.samples.size())); return Out; }
#if RV_OGG
	/* All pages of the file were whole. What the engine says about it must be what we have read ourselves, before it may write into our memory. */
	FVorbisAudioInfo Info;
	FSoundQualityInfo Is = {};
	if (!Info.ReadCompressedInfo(S.ogg.data(), uint32(S.ogg.size()), &Is)) return nullptr;
	if (int32(Is.NumChannels) != S.channels || int32(Is.SampleRate) != S.rate || Is.SampleDataSize == 0 || uint64(Is.SampleDataSize) > S.Weight()) return nullptr;
	Out->Samples.SetNumZeroed(int32((Is.SampleDataSize + 1) / 2));
	Info.ExpandFile(reinterpret_cast<uint8*>(Out->Samples.GetData()), &Is);
	return Out;
#else
	return nullptr;
#endif
}

static int32 RideKey(Good What, int32 Number) { return int32(What) << 16 | Number; }
/** The picture of a vehicle for the shop. As a PNG, because there can be hundreds of them. */
static TSharedPtr<const TArray64<uint8>, ESPMode::ThreadSafe> RideOf(const rvui::OwnModel& M, const FRvOwnShape& Shape, bool bFlies)
{
	std::vector<rvui::Skinned> Skins;
	for (const auto& P : Shape.Pictures) Skins.push_back({P->Sizes[0].GetData(), P->Wide, P->High});
	const std::vector<uint8_t> Layers = rvui::DrawRide(M, Skins, bFlies);
	TArray<FColor> Points;
	Points.SetNumUninitialized(int32(Layers.size() / 4));
	for (int32 i = 0; i < Points.Num(); i++) Points[i] = FColor(Layers[size_t(i) * 4], Layers[size_t(i) * 4 + 1], Layers[size_t(i) * 4 + 2], Layers[size_t(i) * 4 + 3]);
	TArray64<uint8> Png;
	if (Points.IsEmpty() || !FImageUtils::CompressImage(Png, TEXT("png"), FImageView(Points.GetData(), rvui::RIDE_WIDE, Points.Num() / rvui::RIDE_WIDE), 0)) return nullptr;
	return MakeShared<TArray64<uint8>, ESPMode::ThreadSafe>(MoveTemp(Png));
}

static void ReadOwn(FRvOwnRead& Out, const std::vector<std::filesystem::path>& Roots, const Catalog& Goods)
{
	const rvui::OwnThings All = rvui::LoadOwn(Roots, Goods, &Out.bStop);
	for (const std::string& L : All.left) Out.Left.Add(FString(UTF8_TO_TCHAR(L.c_str())));
	static const bool bLooks = RvHas(TEXT("OwnLooks")), bSounds = RvHas(TEXT("OwnSounds"));
	std::map<const rvui::OwnModel*, TSharedPtr<FRvOwnShape, ESPMode::ThreadSafe>> Known;
	std::map<const rvui::OwnModel*, TSharedPtr<const TArray64<uint8>, ESPMode::ThreadSafe>> Seen;
	if (bLooks) for (const rvui::OwnThings::Look& L : All.looks)
	{
		if (Out.bStop) return;
		if (RvOwnPiece(L.kind, L.number)) continue; // It is there already: only some files are new.
		auto At = Known.find(L.model.get());
		if (At == Known.end())
		{
			At = Known.emplace(L.model.get(), ShapeOf(*L.model)).first;
			if (At->second) { Out.Shapes.Append(At->second->Turning); Out.Shapes.Add(At->second); } else Out.Left.Add(TEXT("a picture on a model cannot be unpacked"));
		}
		if (!At->second) continue;
		At->second->Shows.Emplace(L.kind, L.number);
		if (L.kind != Good::Train && L.kind != Good::Road && L.kind != Good::Ship && L.kind != Good::Aircraft) continue;
		auto Drawn = Seen.find(L.model.get());
		if (Drawn == Seen.end()) Drawn = Seen.emplace(L.model.get(), RideOf(*L.model, *At->second, L.kind == Good::Aircraft)).first;
		if (Drawn->second && L.number >= 0 && L.number < NUMBERS) Out.Rides.Add(RideKey(L.kind, L.number), Drawn->second);
	}
	std::map<const rvui::OwnSound*, TSharedPtr<const FRvOwnTone, ESPMode::ThreadSafe>> Heard;
	if (bSounds) for (const rvui::OwnThings::Tone& T : All.tones)
	{
		if (Out.bStop) return;
		auto At = Heard.find(T.sound.get());
		if (At == Heard.end()) At = Heard.emplace(T.sound.get(), ToneOf(*T.sound)).first;
		if (At->second) Out.Tones.Emplace(FString(UTF8_TO_TCHAR(T.name.c_str())), At->second); else Out.Left.Add(FString(UTF8_TO_TCHAR(T.name.c_str())) + TEXT(": this sound cannot be unpacked"));
	}
}

/* ---------------------------------------------------------------- On the thread of the game */

static UTexture2D* TextureOf(const FRvOwnShape::FPicture& P)
{
	UTexture2D* T = UTexture2D::CreateTransient(P.Wide, P.High, PF_B8G8R8A8);
	if (!T) return nullptr;
	T->SRGB = true;
	T->Filter = TF_Trilinear;
	T->AddressX = T->AddressY = TA_Wrap;
	T->NeverStream = true;
	for (int32 i = 0; i < P.Sizes.Num(); i++)
	{
		if (i > 0)
		{
			FTexture2DMipMap* Mip = new FTexture2DMipMap();
			Mip->SizeX = FMath::Max(1, P.Wide >> i); Mip->SizeY = FMath::Max(1, P.High >> i); Mip->SizeZ = 1;
			T->GetPlatformData()->Mips.Add(Mip);
		}
		FTexture2DMipMap& Mip = T->GetPlatformData()->Mips[i];
		void* To = Mip.BulkData.Lock(LOCK_READ_WRITE);
		if (i > 0) To = Mip.BulkData.Realloc(P.Sizes[i].Num());
		if (To) FMemory::Memcpy(To, P.Sizes[i].GetData(), P.Sizes[i].Num());
		Mip.BulkData.Unlock();
	}
	T->UpdateResource();
	return T;
}

/** A mesh from numbers, made while the game runs. BuildFromMeshDescriptions does much of its work only in the editor, so the buffers are filled here, as in FRvGpuMesh. */
static UStaticMesh* MeshOf(UObject* Outer, const FRvOwnShape& S, UMaterialInterface* Plain, UMaterialInterface* Covered)
{
	TArray<UMaterialInterface*> Pictures;
	for (int32 i = 0; i < S.Pictures.Num(); i++)
	{
		FRvOwnShape::FPicture& P = *S.Pictures[i];
		const bool bHere = S.Parts.ContainsByPredicate([i](const FRvOwnShape::FPart& Part) { return Part.Picture == i; });
		if (bHere && !P.Made)
		{
			UMaterialInstanceDynamic* M = Covered ? UMaterialInstanceDynamic::Create(Covered, Outer) : nullptr;
			if (UTexture2D* T = M ? TextureOf(P) : nullptr) M->SetTextureParameterValue(TEXT("Cover"), T);
			P.Made = M;
		}
		Pictures.Add(bHere && P.Made ? P.Made : Plain);
	}
	UStaticMesh* Mesh = NewObject<UStaticMesh>(Outer);
	Mesh->NeverStream = true;
	TUniquePtr<FStaticMeshRenderData> Data = MakeUnique<FStaticMeshRenderData>();
	Data->AllocateLODResources(1);
	FStaticMeshLODResources& L = Data->LODResources[0];
	const int32 Count = S.Positions.Num();
	L.VertexBuffers.PositionVertexBuffer.Init(S.Positions, false);
	FStaticMeshVertexBuffer& T = L.VertexBuffers.StaticMeshVertexBuffer;
	T.SetUseFullPrecisionUVs(true);
	T.Init(Count, 2, false);
	for (int32 i = 0; i < Count; i++)
	{
		const FVector3f N = S.Normals[i], X = (FVector3f(1, 0, 0) - N * N.X).GetSafeNormal(1e-6f, FVector3f(0, 1, 0));
		T.SetVertexTangents(i, X, FVector3f::CrossProduct(N, X), N);
		T.SetVertexUV(i, 0, S.Kinds[i]);
		T.SetVertexUV(i, 1, S.Uvs[i]);
	}
	L.VertexBuffers.ColorVertexBuffer.InitFromColorArray(S.Colours.GetData(), Count, sizeof(FColor), false);
	L.bHasColorVertexData = true;
	L.IndexBuffer.SetIndices(S.Indices, EIndexBufferStride::AutoDetect);
	TArray<FStaticMaterial> Slots;
	for (const FRvOwnShape::FPart& P : S.Parts)
	{
		FStaticMeshSection& Is = L.Sections.AddDefaulted_GetRef();
		Is.MaterialIndex = Slots.Num();
		Is.FirstIndex = P.First; Is.NumTriangles = P.Triangles; Is.MinVertexIndex = P.Low; Is.MaxVertexIndex = P.High;
		Is.bCastShadow = true; Is.bEnableCollision = false;
		Slots.Add(FStaticMaterial(Pictures.IsValidIndex(P.Picture) ? Pictures[P.Picture] : Plain));
	}
	Data->Bounds = FBoxSphereBounds(FBox(S.Box));
	Data->ScreenSize[0].Default = 1;
	Data->NumInlinedLODs = 1;
	Mesh->SetStaticMaterials(Slots);
	Mesh->SetRenderData(MoveTemp(Data));
	Mesh->InitResources();
	Mesh->CalculateExtendedBounds();
	return Mesh;
}

/** In each frame. Reads the files of the add-ons once for each world, and again when a host has given some. Shows at most one new model in a frame. */
void ARvWorld::UpdateOwn()
{
	if (!bOwnBegun) { bOwnBegun = true; ForgetPieces(); OwnFiles = Evening->Files - 1; }
	const Catalog& Now = rv::Goods();
	if (OwnFiles != Evening->Files && !OwnReading.IsValid() && !OwnRead)
	{
		OwnFiles = Evening->Files;
		if (Now.used.empty()) return;
		FModuleManager::Get().LoadModule(TEXT("ImageWrapper")); // Only this thread may load it.
		OwnRead = MakeShared<FRvOwnRead, ESPMode::ThreadSafe>();
		OwnReading = Async(EAsyncExecution::ThreadPool, [Read = OwnRead, Roots = RvAddOnRoots(), &Now] { ReadOwn(*Read, Roots, Now); }); // Goods are never deleted.
	}
	if (!OwnRead || !OwnReading.IsReady()) return;
	if (OwnShown == 0) for (const FString& L : OwnRead->Left) UE_LOG(LogTemp, Warning, TEXT("Riverfold add-ons, not used: %s"), *L);
	if (OwnShown < OwnRead->Shapes.Num())
	{
		const FRvSlow Slow(TEXT("model of an add-on"));
		FRvOwnShape& S = *OwnRead->Shapes[OwnShown++];
		if (PieceMeshes.Num() >= RV_PIECES) return;
		UStaticMesh* Mesh = MeshOf(this, S, ArtMaterial, OwnMaterial ? OwnMaterial.Get() : ArtMaterial.Get());
		const int32 Piece = PieceMeshes.Add(Mesh);
		S.Piece = Piece;
		const FVector3f Size = (S.Box.Max - S.Box.Min) / 100;
		const float Sizes[] = {Size.X, Size.Y, S.Box.Min.Z / 100, S.Box.Max.Z / 100};
		if (const int32 i = Piece - art::piece::COUNT; i >= 0 && i < rvui::MOST_MODELS) for (int32 k = 0; k < 4; k++) GSizes[i][k].store(Sizes[k], std::memory_order_relaxed);
		if (const int32 i = Piece - art::piece::COUNT; i >= 0 && i < rvui::MOST_MODELS) for (FWheel W : S.Wheels) { W.Piece = S.Turning[W.Piece]->Piece; if (W.Piece) GWheels[i].Add(W); }
		for (const TPair<Good, int32>& Is : S.Shows)
		{
			if (int32(Is.Key) >= KINDS || Is.Value < 0 || Is.Value >= NUMBERS) continue;
			GOwn[int32(Is.Key)][Is.Value].store(int16(Piece), std::memory_order_release);
			bOwnStands |= Is.Key == Good::House || Is.Key == Good::Industry || Is.Key == Good::Object || Is.Key == Good::Station || Is.Key == Good::Bridge || Is.Key == Good::Track;
			bOwnLaid |= Is.Key == Good::Track;
		}
		return;
	}
	for (const auto& [Name, Tone] : OwnRead->Tones) OwnTones.Add(Name, Tone);
	OwnRides.Append(OwnRead->Rides);
	UE_LOG(LogTemp, Display, TEXT("Riverfold add-ons: %d models, %d sounds, %d files not used"), OwnRead->Shapes.Num(), OwnRead->Tones.Num(), OwnRead->Left.Num());
	/* What stands there already is put together again. */
	if (bOwnStands) for (auto& [Key, C] : HomeCells) C.Wanted++;
	if (bOwnLaid) for (auto& [Key, C] : LineCells) C.Wanted++; // Without the sleepers of the game.
	bOwnStands = bOwnLaid = false;
	OwnRead.Reset(); OwnReading = {}; OwnShown = 0;
}
void ARvWorld::EndOwn()
{
	if (!OwnRead) return;
	OwnRead->bStop = true;
	if (OwnReading.IsValid()) OwnReading.Wait();
	OwnRead.Reset(); OwnReading = {};
}

TSharedPtr<const TArray64<uint8>, ESPMode::ThreadSafe> ARvWorld::OwnRide(Good What, int32 Number) const { return OwnRides.FindRef(RideKey(What, Number)); }

/* ---------------------------------------------------------------- Sounds */

TSharedPtr<const FRvOwnTone, ESPMode::ThreadSafe> ARvWorld::OwnTone(Sound What, const Timbre& Tone) const
{
	if (OwnTones.IsEmpty()) return nullptr;
	/* An add-on may have fewer files than the game: then its first one for all. */
	for (const std::string& Name : {FileOf(What, Tone), std::string(SpecOf(What).name)}) if (const auto* Is = OwnTones.Find(FString(UTF8_TO_TCHAR(Name.c_str())))) return *Is;
	return nullptr;
}

/** Each place that sounds gets one of its own, because it must know how far it is. */
USoundWave* ARvWorld::OwnWave(const TSharedPtr<const FRvOwnTone, ESPMode::ThreadSafe>& Tone, bool bGoesOn, double Start)
{
	USoundWaveProcedural* Wave = NewObject<USoundWaveProcedural>(this);
	Wave->SetSampleRate(Tone->Rate);
	Wave->NumChannels = Tone->Channels;
	Wave->Duration = INDEFINITELY_LOOPING_DURATION;
	Wave->SoundGroup = SOUNDGROUP_Effects;
	Wave->bLooping = false; // It goes on by itself, below.
	if (bGoesOn) Wave->VirtualizationMode = EVirtualizationMode::PlayWhenSilent;
	const int32 All = Tone->Samples.Num() - Tone->Samples.Num() % Tone->Channels;
	const int32 First = bGoesOn ? FMath::Clamp(int32(Start * All / Tone->Channels) * Tone->Channels, 0, FMath::Max(0, All - Tone->Channels)) : 0;
	/* The thread of the sound calls this. It only reads what never changes. */
	Wave->OnSoundWaveProceduralUnderflow.BindLambda([Tone, All, bGoesOn, At = First](USoundWaveProcedural* To, int32 Samples) mutable {
		if (Samples <= 0 || All <= 0) return;
		TArray<int16> Piece;
		Piece.SetNumZeroed(Samples);
		for (int32 Done = 0; Done < Samples && At < All;)
		{
			const int32 Much = FMath::Min(Samples - Done, All - At);
			FMemory::Memcpy(Piece.GetData() + Done, Tone->Samples.GetData() + At, Much * sizeof(int16));
			Done += Much; At += Much;
			if (At >= All && bGoesOn) At = 0;
		}
		To->QueueAudio(reinterpret_cast<const uint8*>(Piece.GetData()), Samples * sizeof(int16));
	});
	return Wave;
}

#include "RvMakeAssetsCommandlet.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Factories/WorldFactory.h"
#include "Factories/SoundFactory.h"
#include "Sound/SoundWave.h"
#include "HAL/FileManager.h"
#include "Math/Float16.h"
#include "Misc/FileHelper.h"
#include "Materials/MaterialExpressionTextureObject.h"
#include "Materials/MaterialExpressionTime.h"
#include "Materials/MaterialExpressionTextureSampleParameter2D.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionCameraPositionWS.h"
#include "Materials/MaterialExpressionCollectionParameter.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionPerInstanceCustomData.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionVertexNormalWS.h"
#include "Materials/MaterialExpressionCameraVectorWS.h"
#include "Materials/MaterialExpressionPerInstanceRandom.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
#include "Materials/MaterialExpressionVertexColor.h"
#include "Materials/MaterialExpressionVertexNormalWS.h"
#include "Materials/MaterialExpressionWorldPosition.h"
#include "Materials/MaterialExpressionLocalPosition.h"
#include "Materials/MaterialExpressionPreviousFrameSwitch.h"
#include "Materials/MaterialExpressionVertexInterpolator.h"
#include "Materials/MaterialExpressionPixelDepth.h"
#include "Materials/MaterialExpressionSceneDepth.h"
#include "Materials/MaterialExpressionSceneTexture.h"
#include "Materials/MaterialExpressionTransform.h"
#include "Materials/MaterialExpressionTransformPosition.h"
#include "MeshDescription.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "StaticMeshAttributes.h"
#include "UObject/SavePackage.h"
#include "rvart/night.h"
#include "rvart/soft.h"
#include "rvart/street.h"

static int32 Kept = 0, Lost = 0; ///< Files that were saved, and those that were not: their old ones stay.
static void Lose(const FString& What)
{
	Lost++;
	UE_LOG(LogTemp, Error, TEXT("COULD NOT SAVE %s"), *What);
}
/** The last line, and what the program returns. dev.sh shows it. */
static int32 Tell()
{
	if (Lost) { UE_LOG(LogTemp, Error, TEXT("COULD NOT SAVE %d of %d files. If there were old ones, they stay: don't make a package of this."), Lost, Kept + Lost); }
	else UE_LOG(LogTemp, Display, TEXT("SAVED all %d files"), Kept);
	return Lost ? 1 : 0;
}

/** With -RvOnly=NAME+NAME only those assets are written. */
static bool Save(UObject* Asset)
{
	FString Only;
	if (FParse::Value(FCommandLine::Get(), TEXT("RvOnly="), Only) && !Only.Contains(Asset->GetName())) return true;
	UPackage* Package = Asset->GetPackage();
	Package->MarkPackageDirty();
	FAssetRegistryModule::AssetCreated(Asset);
	FSavePackageArgs Args;
	Args.TopLevelFlags = RF_Public | RF_Standalone;
	const FString File = FPackageName::LongPackageNameToFilename(Package->GetName(), Asset->IsA<UWorld>() ? FPackageName::GetMapPackageExtension() : FPackageName::GetAssetPackageExtension());
	const bool bOk = UPackage::SavePackage(Package, Asset, *File, Args);
	if (bOk) { Kept++; UE_LOG(LogTemp, Display, TEXT("Saved %s"), *Package->GetName()); }
	else Lose(Package->GetName());
	return bOk;
}

/* ---------------------------------------------------------------- Materials */

/** Noise and random numbers that the materials share. */
static const TCHAR* Helpers = TEXT(R"(
#ifndef RV_HELPERS
#define RV_HELPERS
float3 RvD(float3 v) { return v; }
float3 RvD(FWSVector3 v) { return WSDemote(v); }
float RvHash(float2 p) { uint2 q = uint2(int2(floor(p))); uint h = q.x * 0x9E3779B1u + q.y * 0x85EBCA77u; h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 13; h *= 0x297A2D39u; h ^= h >> 15; return float(h >> 8) / 16777216.0; }
float RvNoise(float2 p) { float2 i = floor(p), f = p - i; f = f * f * (3 - 2 * f); return lerp(lerp(RvHash(i), RvHash(i + float2(1, 0)), f.x), lerp(RvHash(i + float2(0, 1)), RvHash(i + 1), f.x), f.y); }
/* A lane of sand-coloured stones, each one different. Far away only their mean colour. */
float3 RvLaneStones(float2 P, float away)
{
	float3 col = float3(0.410, 0.315, 0.200) * (0.86 + 0.28 * RvNoise(P * 0.35 + 7));
	float seen = saturate(2 - away / 30);
	[branch] if (seen > 0)
	{
		float2 q = P / 0.33, i = floor(q), best = 0; float a = 9, b = 9;
		for (int y = -1; y <= 1; y++) for (int x = -1; x <= 1; x++)
		{
			float2 c = i + float2(x, y), d = c + 0.5 + 0.38 * (float2(RvHash(c), RvHash(c + float2(311, 77))) * 2 - 1) - q; float l = dot(d, d);
			if (l < a) { b = a; a = l; best = c; } else b = min(b, l);
		}
		float h = RvHash(best + float2(41, 7)), joint = 1 - smoothstep(0.03, 0.16 + away * 0.004, sqrt(b) - sqrt(a));
		float3 stone = col * lerp(0.76, 1.22, h) * lerp(float3(1.03, 1, 0.94), float3(0.97, 1, 1.07), RvHash(best + float2(5, 90))) * (0.93 + 0.14 * RvNoise(P * 17));
		col = lerp(col, lerp(stone, float3(0.205, 0.155, 0.098), joint * 0.75), seen);
	}
	return col;
}
float RvFbm(float2 p) { return RvNoise(p) * 0.5 + RvNoise(p * 2.03 + 17.1) * 0.3 + RvNoise(p * 4.1 + 5.7) * 0.2; }
/* A line of a width in metres that does not flicker far away. */
/* The colour of grass land. Blades of grass use it too, so that they belong to the ground below them. */
/* World: 0 mild, 1 north, 2 south, 3 toys. */
float RvIs(float World, float which) { return step(abs(World - which), 0.5); }
/** `Grass`: 1 in the middle of spring, 0 in summer, down to -1 when it is winter without snow. The world decides how much of it shows. */
/** Each part is only worked out where it shows; All = 1 works out everything, to measure the difference. The colours are the same. */
float3 RvMeadow(float2 P, float dist, float fineness, float World, float Grass, float All, float big, float mid, float near1)
{
	float close = saturate(1 - dist / 260), closer = saturate(1 - dist / 70);
	float3 m = lerp(float3(0.066, 0.121, 0.026), float3(0.116, 0.158, 0.043), saturate(big * 1.3 - 0.15));
	m = lerp(m, float3(0.185, 0.175, 0.062), saturate(mid * 1.7 - 1.0) * 0.6);
	/* Whole regions are drier or greener, so that the land is not the same everywhere from high up. And each world has its own green. */
	float region = smoothstep(0.32, 0.68, RvFbm(P / 2300 + 9));
	m *= lerp(float3(0.88, 0.98, 0.92), float3(1.22, 1.06, 0.92), region);
	m *= RvIs(World, 1) ? float3(0.86, 0.93, 1.35) : RvIs(World, 2) ? lerp(float3(1.12, 1.00, 1.10), float3(1.55, 1.12, 1.45), region) : RvIs(World, 3) ? lerp(float3(0.82, 1.10, 1.55), float3(1.02, 1.12, 1.45), region) : float3(1, 1, 1);
	/* Fresher, as in the chosen pictures: in version 37 the grass of the mild world and the north was too olive. */
	m *= lerp(float3(1, 1, 1), float3(1.12, 1.28, 1.45), RvIs(World, 0) + RvIs(World, 1) * 0.6);
	/* Up close: places where it grows thick and dark, and dry places. */
	float yearly = RvIs(World, 0) + RvIs(World, 1) * 0.8, fresh = saturate(Grass) * yearly, tired = saturate(-Grass) * yearly;
	float lush = 0, dry = 0;
	[branch] if (max(close, All) > 0) lush = smoothstep(0.50, 0.66, RvFbm(P / 6 + 11));
	[branch] if (dist < 150 || max(tired, All) > 0) dry = smoothstep(0.60, 0.74, RvFbm(P / 10 + 40));
	m = lerp(m, m * float3(0.62, 0.80, 0.54), lush * close * 0.85);
	m = lerp(m, float3(0.190, 0.168, 0.068), dry * (1 - lush) * saturate(1 - dist / 150) * 0.5);
	m *= lerp(1, 0.80 + 0.40 * near1, close * 0.6);
	/* The year: fresh and bright in spring; from autumn on dull, with more old straw where the ground is dry, but never without any green. */
	m *= lerp(float3(1, 1, 1), float3(0.90, 1.06, 0.86), fresh);
	m = lerp(m, lerp(float3(0.096, 0.098, 0.040), float3(0.148, 0.126, 0.062), saturate(big * 0.7 + mid * 0.8 - 0.30)) * (0.80 + 0.40 * near1), tired * (0.58 + 0.25 * dry));
	float sharp = saturate(0.2 / max(fwidth(P.x) + fwidth(P.y), 1e-3));
	[branch] if (fineness > 0 && max(closer * sharp, All) > 0)
	{
		/* Fine stripes that look like blades lying in two directions. */
		float fine = RvNoise(float2(P.x * 13 + P.y * 4, P.y * 2.4)) * 0.5 + RvNoise(float2(P.x * 2.9 - P.y * 3, P.y * 12 + 7)) * 0.5;
		m *= lerp(1, 0.70 + 0.60 * fine, closer * 0.8 * sharp * fineness);
	}
	return m;
}
float3 RvMeadow(float2 P, float dist, float fineness, float World, float Grass) { return RvMeadow(P, dist, fineness, World, Grass, 0, RvFbm(P / 420), RvFbm(P / 60 + 3), RvNoise(P * 0.9)); }
float RvLine(float d, float w) { float a = max(fwidth(d), 1e-4); return saturate((w - abs(d)) / a + 0.5) * saturate(2 * w / a + 0.15); }
#endif
)");

/** What the weather and the hour change in all materials at once. The game sets these numbers. */
static UMaterialParameterCollection* SkyValues()
{
	static UMaterialParameterCollection* Made = nullptr;
	if (Made) return Made;
	UPackage* Package = CreatePackage(TEXT("/Game/Generated/MPC_Sky"));
	Package->FullyLoad();
	Made = NewObject<UMaterialParameterCollection>(Package, TEXT("MPC_Sky"), RF_Public | RF_Standalone);
	uint32 Number = 1;
	/* Always the same ids, so that a material made earlier still finds them. */
	for (const TCHAR* Name : {TEXT("Wet"), TEXT("White"), TEXT("Lamps"), TEXT("LampGlow"), TEXT("Windows"), TEXT("WindowGlow"), TEXT("World"), TEXT("Autumn"), TEXT("Bloom"), TEXT("Bare"), TEXT("Grass"), TEXT("FarSea"), TEXT("WindX"), TEXT("WindY"), TEXT("DriftX"), TEXT("DriftY"), TEXT("AllLand"), TEXT("PlainStreets"), TEXT("Grit"), TEXT("Reach"), TEXT("PlainMeadows")})
	{
		FCollectionScalarParameter P;
		P.ParameterName = Name;
		P.DefaultValue = FCString::Strcmp(Name, TEXT("FarSea")) == 0 || FCString::Strcmp(Name, TEXT("Reach")) == 0 ? 1 : 0;
		P.Id = FGuid(0x52760001, Number++, 0, 0);
		Made->ScalarParameters.Add(P);
	}
	Made->PostEditChange();
	Save(Made);
	return Made;
}

/** What can be looked through now: see rvui::Glass. The game sets these numbers in each frame. */
static UMaterialParameterCollection* GlassValues()
{
	static UMaterialParameterCollection* Made = nullptr;
	if (Made) return Made;
	UPackage* Package = CreatePackage(TEXT("/Game/Generated/MPC_Glass"));
	Package->FullyLoad();
	Made = NewObject<UMaterialParameterCollection>(Package, TEXT("MPC_Glass"), RF_Public | RF_Standalone);
	uint32 Number = 1;
	/* ShownA: trees, houses, industries, stations. ShownB: bridges, wires, and what is left right at the mouse. Mouse: a place in centimetres, and how far from it things fade. */
	for (const TCHAR* Name : {TEXT("ShownA"), TEXT("ShownB"), TEXT("Mouse")})
	{
		FCollectionVectorParameter P;
		P.ParameterName = Name;
		P.DefaultValue = Number < 3 ? FLinearColor(1, 1, 1, 1) : FLinearColor(0, 0, 0, 0);
		P.Id = FGuid(0x52760002, Number++, 0, 0);
		Made->VectorParameters.Add(P);
	}
	Made->PostEditChange();
	Save(Made);
	return Made;
}

/** Snow and wet ground for each place of the map. The game writes it while it runs. */
static UTexture2D* WeatherMap()
{
	static UTexture2D* Made = nullptr;
	if (Made) return Made;
	UPackage* Package = CreatePackage(TEXT("/Game/Generated/T_Weather"));
	Package->FullyLoad();
	Made = NewObject<UTexture2D>(Package, TEXT("T_Weather"), RF_Public | RF_Standalone);
	TArray<uint8> Nothing;
	Nothing.SetNumZeroed(128 * 128 * 4);
	for (int32 i = 0; i < 128 * 128; i++) { Nothing[i * 4] = 255; Nothing[i * 4 + 3] = 255; } // Blue 255: no snow line, until the game fills it in.
	Made->Source.Init(128, 128, 1, 1, TSF_BGRA8, Nothing.GetData());
	Made->SRGB = false;
	Made->CompressionSettings = TC_VectorDisplacementmap;
	Made->MipGenSettings = TMGS_NoMipmaps;
	Made->NeverStream = true;
	Made->AddressX = TA_Clamp; Made->AddressY = TA_Clamp;
	Made->Filter = TF_Bilinear;
	Made->PostEditChange();
	Save(Made);
	return Made;
}

/** How soft people move: see SoftTable. Three points for each bone beside each other, and a row for each frame of a clip. */
static UTexture2D* PeopleMap()
{
	static UTexture2D* Made = nullptr;
	if (Made) return Made;
	UPackage* Package = CreatePackage(TEXT("/Game/Generated/T_People"));
	Package->FullyLoad();
	Made = NewObject<UTexture2D>(Package, TEXT("T_People"), RF_Public | RF_Standalone);
	TArray<FFloat16> Half;
	for (int32 k = 0; k < rv::art::piece::BODY_KINDS; k++) for (const float V : rv::art::SoftTable(rv::art::piece::SOFT_GENT + k)) Half.Add(FFloat16(V));
	Made->Source.Init(rv::art::SOFT_BONES * 3, rv::art::SOFT_ROWS * rv::art::piece::BODY_KINDS, 1, 1, TSF_RGBA16F, reinterpret_cast<const uint8*>(Half.GetData()));
	Made->SRGB = false;
	Made->CompressionSettings = TC_HDR; // Half numbers, without loss.
	Made->MipGenSettings = TMGS_NoMipmaps;
	Made->NeverStream = true;
	Made->Filter = TF_Nearest;
	Made->PostEditChange();
	Save(Made);
	return Made;
}

struct FMaterialMaker
{
	UMaterial* M;
	/** Snow (or wet ground) at this place, from 0 to 1. Between snow and grass lies a wide strip with patches. */
	UMaterialExpression* Weather(bool bWet)
	{
		auto* T = Add<UMaterialExpressionTextureObject>();
		T->Texture = WeatherMap();
		T->SamplerType = SAMPLERTYPE_LinearColor;
		return Code(bWet
			? TEXT("float2 P = RvD(WP).xy * 0.01; return Texture2DSampleLevel(Map, MapSampler, P / 32000.0 + 0.5, 0).g;")
			: TEXT("float2 P = RvD(WP).xy * 0.01; float4 m = Texture2DSampleLevel(Map, MapSampler, P / 32000.0 + 0.5, 0); float r = m.r; float n = (RvNoise(P / 70) - 0.5) * 0.6 + (RvNoise(P / 17) - 0.5) * 0.35 + (RvNoise(P / 3.1) - 0.5) * 0.3; float old = smoothstep(-1, 1, (RvD(WP).z * 0.01 - (m.b * 1275 - 200)) / max(m.a * 255, 1)) * step(m.b, 0.995); return max(smoothstep(0.12, 0.88, r + n * saturate(4 * r * (1 - r)) * 1.4), smoothstep(0.12, 0.88, old + n * saturate(4 * old * (1 - old)) * 1.4));"),
			CMOT_Float1, {{"WP", Add<UMaterialExpressionWorldPosition>()}, {"Map", T}});
	}
	UMaterialExpression* Sky(const TCHAR* Name)
	{
		auto* E = Add<UMaterialExpressionCollectionParameter>();
		E->Collection = SkyValues();
		E->ParameterName = Name;
		E->ParameterId = E->Collection->GetParameterId(Name);
		return E;
	}
	UMaterialExpression* Glass(const TCHAR* Name)
	{
		auto* E = Add<UMaterialExpressionCollectionParameter>();
		E->Collection = GlassValues();
		E->ParameterName = Name;
		E->ParameterId = E->Collection->GetParameterId(Name);
		return E;
	}
	FMaterialMaker(const TCHAR* Name)
	{
		UPackage* Package = CreatePackage(*FString::Printf(TEXT("/Game/Generated/%s"), Name));
		Package->FullyLoad();
		M = NewObject<UMaterial>(Package, Name, RF_Public | RF_Standalone);
	}
	template<class T> T* Add() { T* E = NewObject<T>(M); M->GetExpressionCollection().AddExpression(E); return E; }
	UMaterialExpressionCustom* Code(const TCHAR* Text, ECustomMaterialOutputType Type, std::initializer_list<TPair<FName, UMaterialExpression*>> Inputs, std::initializer_list<TPair<FName, ECustomMaterialOutputType>> Outputs = {})
	{
		auto* C = Add<UMaterialExpressionCustom>();
		C->Code = Text;
		C->Preamble = Helpers;
		C->OutputType = Type;
		C->ContainsClipInstruction = CMCI_No;
		C->Inputs.Reset();
		for (auto& I : Inputs) { FCustomInput In; In.InputName = I.Key; In.Input.Expression = I.Value; C->Inputs.Add(In); }
		for (auto& O : Outputs) { FCustomOutput Out; Out.OutputName = O.Key; Out.OutputType = O.Value; C->AdditionalOutputs.Add(Out); }
		C->RebuildOutputs();
		return C;
	}
	/** Moves far surfaces a little towards the camera, so that coarse land never covers them. The picture stays in place, and so do shadows: those are not moved, or the engine could not keep them from frame to frame (see ARvWorld::KeepShadow). bRed: as much as the red of its points says. */
	void PullForward(bool bRed = false)
	{
		/* Measured from the camera, because positions on the map are too coarse far from the middle. */
		auto* P = Add<UMaterialExpressionWorldPosition>();
		P->WorldPositionShaderOffset = WPT_CameraRelativeNoOffsets;
		UMaterialExpression* Much = P;
		if (bRed) Much = Add<UMaterialExpressionVertexColor>();
		auto* C = Code(bRed ? TEXT("\n#if defined(SHADOW_DEPTH_SHADER) && SHADOW_DEPTH_SHADER\nreturn 0;\n#else\nfloat3 d = -RvD(P); float l = length(d); return d / max(l, 1) * clamp((l - 8000) * 0.006, 0, 9000) * Much.r;\n#endif\n")
			: TEXT("\n#if defined(SHADOW_DEPTH_SHADER) && SHADOW_DEPTH_SHADER\nreturn 0;\n#else\nfloat3 d = -RvD(P); float l = length(d); return d / max(l, 1) * clamp((l - 8000) * 0.006, 0, 9000);\n#endif\n"), CMOT_Float3, {{"P", P}, {"Much", Much}});
		M->GetEditorOnlyData()->WorldPositionOffset.Expression = C;
	}
	void Finish(bool bInstances, bool bNanite)
	{
		if (bInstances) M->SetUsageByFlag(MATUSAGE_InstancedStaticMeshes, true);
		if (bNanite) M->SetUsageByFlag(MATUSAGE_Nanite, true);
		M->PreEditChange(nullptr);
		M->PostEditChange();
		Save(M);
	}
};

static void Connect(FExpressionInput& In, UMaterialExpression* E, int32 Output = 0) { In.Expression = E; In.OutputIndex = Output; }

static void MakeMaterials()
{
	{
		FMaterialMaker K(TEXT("M_Land"));
		auto Uv = [&](int32 i) { auto* T = K.Add<UMaterialExpressionTextureCoordinate>(); T->CoordinateIndex = i; return T; };
		K.M->bTangentSpaceNormal = false;
		auto* C = K.Code(TEXT(R"(
float2 P = RvD(WP).xy * 0.01; float H = RvD(WP).z * 0.01;
float dist = length((RvD(Cam) - RvD(WP))) * 0.01;
float forest = VC.r, farm = VC.g, sand = VC.b, town = VC.a;
float jungle = UV0.x, bank = UV0.y, rocky = UV1.x, marsh = UV1.y, snow = UV2.x, desert = UV2.y;
float big = RvFbm(P / 420), mid = RvFbm(P / 60 + 3), near1 = RvNoise(P * 0.9), near2 = 0.5;
[branch] if (max(max(farm, sand), max(desert, All)) > 0) near2 = RvNoise(P * 4.3);
float close = saturate(1 - dist / 260), closer = saturate(1 - dist / 70);

float3 meadow = RvMeadow(P, dist, 1, World, Grass, All, big, mid, near1);

/* Fields: turned blocks of land, each with its own crop, rows and hedge. */
float2 blocks = (P + (float2(RvNoise(P / 430 + 81), RvNoise(P / 430 + 27)) - 0.5) * 420) / 1500, block = floor(blocks), inblock = abs(blocks - block - 0.5); float turn = RvHash(block) * 1.4;
float2 F = float2(P.x * cos(turn) - P.y * sin(turn), P.x * sin(turn) + P.y * cos(turn));
F += (RvNoise(P / 160) - 0.5) * 16;
float2 size = float2(210, 135); float shift = RvHash(float2(floor(F.y / size.y), 7)) * size.x;
float2 id = float2(floor((F.x + shift) / size.x), floor(F.y / size.y));
float2 in2 = float2(F.x + shift, F.y) - id * size;
float edge = min(min(in2.x, size.x - in2.x), min(in2.y, size.y - in2.y));
/* Some fields are divided once more. PaintedField in Art/src/fence.cpp is the same sum: real hedges stand on these edges up to 420 m away, times Reach at the lower levels, and the strip below them is narrow. Change both together. */
float middle = size.x * 0.5, cut = step(RvHash(id + block * 31 + 5), 0.4);
edge = min(lerp(edge, min(edge, abs(in2.x - middle)), cut), (0.5 - max(inblock.x, inblock.y)) * 1500); id.x += 0.5 * cut * step(middle, in2.x);
float hedge = saturate((lerp(1.1, 3.2, smoothstep(260 * Reach, 430 * Reach, dist)) - edge) / max(fwidth(edge), 0.8) + 0.5) * saturate(9 / max(fwidth(edge), 0.01));
float farmed = saturate(farm * 3 - 1.2);
/* Grass from a middle height, where the blades end: soft patches, tufts, and on some pastures the lanes of a mower. Nothing within 70 m, where there are real blades. The film and the haze of the game leave about two thirds of it: measured in look-48-meadow-with and -without. Each part goes before it is smaller than two pixels, so that nothing shimmers. Off: -RvNoMeadows. */
float middle1 = smoothstep(70, 180, dist) * (1 - smoothstep(2200 * Reach, 5000 * Reach, dist)) * (1 - PlainMeadows) * (1 - saturate(desert * 1.4)) * saturate(1.2 - forest * 1.5), lanes = 1; float3 patches = 1;
[branch] if (max(middle1, All) > 0)
{
	float pixel2 = max(fwidth(P.x) + fwidth(P.y), 1e-3);
	float2 L1 = float2(P.x * 0.8 + P.y * 0.6, P.y * 0.8 - P.x * 0.6);
	float clumps = RvNoise(L1 / 7.3 + 13), tuft = RvNoise(float2(P.x * 0.50 + P.y * 0.36, P.y * 0.50 - P.x * 0.36)); /* As long as wide: longer ones looked like a photo that moved. */
	float thick = mid * 0.40 + RvNoise(L1 / 24 + 50) * 0.35 + clumps * 0.25;
	float mown = step(RvHash(id * 3 + block * 11 + 19), 0.45) * saturate(edge * 0.25 - 0.4) * max(farmed, saturate(1.2 - H / 130));
	patches = 1 + middle1 * max(-0.6, lerp(float3(0.43, 0.24, 0.19), float3(-0.48, -0.30, -0.43), saturate(thick * 2.1 - 0.55)) + ((clumps - 0.5) * 0.32 * saturate(1.6 - pixel2 / 3.5) + (tuft - 0.5) * lerp(0.50, 0.67, smoothstep(200, 450, dist)) * saturate(1.5 - pixel2 / 1.2)) * lerp(0.5, 1.2, thick));
	meadow *= patches;
	lanes = 1 + middle1 * mown * 0.135 * clamp(sin((size.x * RvHash(id + 3) > size.y ? F.x : F.y) * 0.42 + mid * 2.5) * 1.6, -1, 1) * saturate(1.6 - pixel2 / 3.0) * (0.45 + 0.55 * smoothstep(0.3, 0.6, mid));
}
float3 crop = 0;
/* From here on each kind of land is only worked out where it shows. With All = 1 (-RvAllLand) everything is, to measure what that saves; the colours are the same. */
[branch] if (max(farmed, All) > 0)
{
float pick = RvHash(id * 2 + block * 31);
crop = pick < 0.24 ? float3(0.29, 0.220, 0.092) : pick < 0.42 ? float3(0.098, 0.148, 0.034) : pick < 0.56 ? float3(0.128, 0.084, 0.050) : pick < 0.66 ? float3(0.27, 0.240, 0.066) : pick < 0.86 ? float3(0.074, 0.128, 0.027) : meadow * lanes;
/* The year on the fields: young corn in spring; after the harvest stubble, and then ploughed land or green winter corn. */
float yearly = RvIs(World, 0) + RvIs(World, 1), spring = saturate(Grass) * yearly, after = saturate(Autumn * 1.6 + Bare) * yearly, winter = Bare * yearly, sown = step(0.55, RvHash(id * 3 + block * 7 + 11));
float3 young = lerp(float3(0.128, 0.084, 0.050), float3(0.094, 0.165, 0.036), 0.72), idle = lerp(lerp(float3(0.225, 0.178, 0.092), float3(0.118, 0.080, 0.050), winter), float3(0.084, 0.118, 0.038), sown * winter);
if (pick < 0.56) crop = lerp(lerp(crop, young, spring * (pick < 0.24 ? 0.95 : pick < 0.42 ? 0.4 : 0.75)), idle, after * (pick < 0.24 ? 1 : 0.85));
else if (pick < 0.66) crop = lerp(lerp(crop, float3(0.38, 0.330, 0.050), spring * 0.5), lerp(float3(0.112, 0.098, 0.052), float3(0.080, 0.105, 0.036), winter), after);
else if (pick < 0.86) crop = lerp(lerp(crop, float3(0.086, 0.158, 0.032), spring), idle, after * 0.9);
float rows = sin((pick > 0.5 ? F.x : F.y) * 4.2);
float pixel1 = max(fwidth(P.x) + fwidth(P.y), 1e-3), nearby = saturate(1 - dist / 220) * saturate(0.55 / pixel1), lines = step(pick, 0.86) * saturate(1.25 - dist / 130) * (0.35 + 0.65 * smoothstep(0.3, 0.7, mid)); /* Grass has none. */
crop *= 1 + 0.05 * rows * lines * (1 - nearby) + 0.16 * (mid - 0.5);
/* Near the camera rows of plants with ragged leaves, and a narrow strip of darker ground between them, in some places more than in others: young corn is as green as grass, and strong rows look like stripes on a meadow. */
[branch] if (max(nearby, All) > 0)
{
	float2 Q = pick > 0.5 ? F.yx : F;
	crop *= lerp(1, 1 + 0.03 * lines - (pick < 0.24 ? 0.13 : 0.18) * lines * (1 - smoothstep(-1.15, -0.25, rows + (RvNoise(float2(Q.x * 2.6, Q.y * 6)) * 0.6 + RvNoise(float2(Q.x * 7, Q.y * 7)) * 0.4 - 0.5) * 1.3)), nearby);
	crop *= lerp(1, 0.65 + 0.7 * RvNoise(float2(P.x * 13 + P.y * 4, P.y * 2.4)), closer * 0.7 * saturate(0.2 / pixel1));
}
crop = lerp(crop, float3(0.045, 0.095, 0.018), hedge * 0.85);
}
meadow = lerp(meadow, float3(0.060, 0.135, 0.022) * (0.8 + 0.4 * near1) * patches, jungle * 0.8);
/* Open grass far from farms: pastures. Up close only their colour differs a little, and from high up a hedge stands between some of them. */
float high = smoothstep(500, 1500, dist), open1 = saturate(1.2 - H / 130) * (1 - marsh) * (1 - RvIs(World, 2) * 0.8);
[branch] if (max(open1, All) > 0)
{
open1 *= smoothstep(0.42, 0.54, RvFbm(P / 1700 + 21));
float3 pasture = meadow * lanes * lerp(float3(0.84, 0.94, 0.88), float3(1.20, 1.07, 1.04), RvHash(id * 2 + block * 17 + 3));
pasture = lerp(pasture, float3(0.050, 0.086, 0.022), hedge * high * 0.6 * step(RvHash(id + block * 13), 0.6));
meadow = lerp(meadow, pasture, open1);
}
/* Up close wet hollows between the reeds. From further away only softer and greener, or it looks like the spots of an army tent. */
float puddle = 0, soft = smoothstep(150, 700, dist);
[branch] if (max(marsh, All) > 0) puddle = smoothstep(lerp(0.52, 0.44, soft), lerp(0.60, 0.70, soft), RvFbm(P / 11));
meadow = lerp(meadow, lerp(float3(0.090, 0.124, 0.040), lerp(float3(0.040, 0.048, 0.030), float3(0.060, 0.090, 0.036), soft), puddle) * (0.8 + 0.4 * near1), marsh * 0.9);
float3 col = lerp(meadow, crop, farmed);
)") TEXT(R"(
/* Woods. The floor shows between the trees near the camera. From higher up it takes the colour of the trees, and where they are too small to draw it is what you see of
 * trees and floor together: measured, so that nothing jumps where the trees end. Groups of one kind have their own colour, as on the land. */
float3 floor3 = lerp(lerp(float3(0.052, 0.094, 0.022), float3(0.074, 0.104, 0.028), near1), float3(0.092, 0.074, 0.034), 0.6 * smoothstep(0.50, 0.66, 0.55 * mid + 0.45 * near1)); /* Moss and grass, with patches of old leaves. */
floor3 = lerp(floor3, lerp(float3(0.150, 0.082, 0.026), float3(0.108, 0.070, 0.036), Bare) * (0.75 + 0.5 * near1), (RvIs(World, 0) * 0.75 + RvIs(World, 1) * 0.4) * max(Autumn * 0.7, Bare * 0.8) * smoothstep(0.25, 0.55, mid * 0.5 + near1 * 0.5)); /* Fallen leaves. */
float wood = saturate(forest * 1.5 - 0.15 + (mid - 0.5) * 0.7 * saturate(forest * 4)), pixel = fwidth(P.x) + fwidth(P.y);
float2 lean = 0;
[branch] if (wood > 0.01 && dist > 600)
{
	float crown = saturate(1.6 - pixel / 4), clump = saturate(1.6 - pixel / 17), away = smoothstep(2500, 3500, dist);
	float stand = RvFbm(P / 210 + 60), tops = RvNoise(P / 5.5), tops2 = RvNoise(P / 26);
	float3 dark = float3(0.034, 0.056, 0.019), light = float3(0.078, 0.092, 0.026);
	if (RvIs(World, 1)) { dark = float3(0.030, 0.054, 0.028); light = float3(0.060, 0.080, 0.028); }
	if (RvIs(World, 2)) { dark = lerp(float3(0.046, 0.058, 0.019), float3(0.026, 0.062, 0.018), jungle); light = lerp(float3(0.096, 0.090, 0.028), float3(0.058, 0.094, 0.024), jungle); }
	float3 crowns = lerp(dark, light, smoothstep(0.36, 0.64, stand));
	if (RvIs(World, 3)) crowns = lerp(crowns, lerp(lerp(float3(0.125, 0.150, 0.095), float3(0.175, 0.150, 0.085), smoothstep(0.40, 0.50, stand)), float3(0.190, 0.118, 0.086), smoothstep(0.50, 0.60, stand)), lerp(0.35, 1, away));
	crowns = lerp(crowns, float3(0.026, 0.056, 0.026), saturate((H - 100) / 120) * 0.7 * (1 - RvIs(World, 3)));
	crowns *= 1 + (tops - 0.5) * 0.9 * crown * away + (tops2 - 0.5) * 0.45 * clump;
	/* The sun falls on one side of the crowns, and on one side of the higher groups. */
	lean = float2(RvNoise((P + float2(2, 0)) / 5.5) - tops, RvNoise((P + float2(0, 2)) / 5.5) - tops) * 1.6 * crown * away + float2(RvNoise((P + float2(9, 0)) / 26) - tops2, RvNoise((P + float2(0, 9)) / 26) - tops2) * 0.9 * clump * smoothstep(900, 2500, dist);
	/* The year, for the share of the trees that lose their leaves: as the trees themselves near the camera. */
	float turns = (RvIs(World, 0) * 0.62 + RvIs(World, 1) * 0.30) * smoothstep(0.30, 0.62, stand + (tops2 - 0.5) * 0.3 * clump);
	crowns = lerp(crowns, lerp(float3(0.098, 0.062, 0.020), float3(0.150, 0.100, 0.024), tops2), turns * Autumn);
	crowns = lerp(crowns, float3(0.066, 0.055, 0.040) * (0.8 + 0.4 * tops2), turns * Bare);
	floor3 = lerp(floor3, crowns, smoothstep(600, 2200, dist));
}
col = lerp(col, floor3, wood);

col = lerp(col, lerp(meadow, lerp(float3(0.075, 0.125, 0.026), float3(0.118, 0.160, 0.040), mid), 0.45), town * 0.85);
/* Towns of the desert stand on trodden sand with gravel, and only a river bank is green. Not in the rainforest: RvDryAt in RvHomes.cpp is the same rule for plants, and UpdateGrass leaves the blades out. */
[branch] if (town > 0.01 && RvIs(World, 2) > 0.5)
{
	float dry = smoothstep(0.05, 0.40, town + (mid - 0.5) * 0.3) * (1 - smoothstep(0.0, 0.12, jungle - desert)) * (1 - smoothstep(0.55, 0.92, bank + (near1 - 0.5) * 0.2)); /* A strip of about 25 m along the water. */
	float3 yard = lerp(float3(0.400, 0.295, 0.178), float3(0.480, 0.368, 0.232), mid) * (0.90 + 0.20 * near1);
	yard = lerp(yard, float3(0.345, 0.298, 0.232), 0.7 * smoothstep(0.50, 0.62, RvFbm(P / 14 + 5)));
	yard = lerp(yard, float3(0.215, 0.190, 0.090), 0.45 * smoothstep(0.58, 0.72, RvFbm(P / 23 + 60)));
	float grain = RvNoise(P * 9) - 0.5; yard *= 1 + closer * (0.28 * grain + 0.35 * smoothstep(0.28, 0.40, grain)); /* Stones in it, up close. */
	col = lerp(col, yard, dry);
}
float steep = 1 - normalize(N).z;
float stony = saturate(smoothstep(0.17, 0.30, steep + (mid - 0.5) * 0.09) + smoothstep(0.35, 0.75, rocky + (mid - 0.5) * 0.5));
float3 rock = 0;
[branch] if (max(stony, All) > 0) rock = lerp(float3(0.115, 0.102, 0.088), float3(0.215, 0.195, 0.168), RvFbm(float2(P.x + P.y, H * 3) / 6)) * (0.82 + 0.36 * near1);
/* The desert: dunes that can be seen from high up, darker hollows and patches of scrub. */
[branch] if (desert > 0.01)
{
	float2 wind = float2(P.x * 0.8 + P.y * 0.6, P.y * 0.8 - P.x * 0.6); wind.x += (big - 0.5) * 260;
	float dune = RvNoise(float2(wind.x / 95, wind.y / 330)) * 0.65 + RvNoise(float2(wind.x / 34 + 5, wind.y / 120)) * 0.35;
	float3 sands = lerp(float3(0.42, 0.29, 0.155), float3(0.54, 0.39, 0.22), mid) * lerp(float3(0.72, 0.70, 0.68), float3(1.10, 1.08, 1.06), smoothstep(0.25, 0.70, dune)) * lerp(float3(1.02, 0.92, 0.84), float3(1, 1.03, 1.08), smoothstep(0.35, 0.65, RvNoise(P / 900 + 70)));
	sands = lerp(sands, float3(0.190, 0.165, 0.070), 0.55 * smoothstep(0.56, 0.72, RvFbm(P / 210 + 33)));
	float ripple = sin(dot(P, float2(1.3, 0.7)) + 4 * RvNoise(P / 9)) * 0.06 * closer;
	col = lerp(col, sands * (0.94 + 0.12 * near2 + ripple), smoothstep(0.25, 0.7, desert + (mid - 0.5) * 0.3));
}
float earth = smoothstep(0.10, 0.17, steep + (near1 - 0.5) * 0.05);
col = lerp(col, float3(0.215, 0.150, 0.088) * (0.8 + 0.4 * near1), earth * 0.55 * saturate(1 - (H - 150) / 150));
col = lerp(col, rock, stony);
col = lerp(col, float3(0.150, 0.150, 0.098) * (0.8 + 0.4 * mid), saturate((H - 300) / 130) * (1 - stony));
col = lerp(col, float3(0.40, 0.32, 0.205) * (0.86 + 0.28 * near2), sand * (1 - stony));
/* The banks of rivers and brooks. Reeds and stones stand there up close; from high up it is a light line that is never thinner than a pixel. */
float beside = smoothstep(0.30, 0.62, bank + (mid - 0.5) * 0.35) * smoothstep(450, 1600, dist) * (1 - town);
col = lerp(col, lerp(float3(0.155, 0.165, 0.066), float3(0.290, 0.245, 0.145), smoothstep(0.72, 0.98, bank)), beside * 0.6 * (1 - stony));
float fallen = White * (1 - 0.3 * wood * smoothstep(1500, 3300, dist));
fallen = max(fallen, 0);
float white = smoothstep(0.35, 0.65, max(snow, fallen) + (mid - 0.5) * 0.35 - 0.25 * smoothstep(0.30, 0.45, steep));
col *= 1 - 0.22 * Wet;
col = lerp(col, float3(0.72, 0.76, 0.82) * (0.93 + 0.07 * near1) * lerp(float3(1, 1, 1), float3(0.86, 0.88, 0.91), wood * smoothstep(2200, 3300, dist)), white); /* Trees under snow throw shadows on it: a little darker, but white. */
col = lerp(col, float3(0.10, 0.095, 0.060), saturate(-H / 3));

/* Small bumps close by. */
float e = 0.12; float amount = 0.10 * closer * (1 - 0.6 * town) + 0.08 * close;
float a = 0, bx = 0, by = 0;
[branch] if (max(amount, All) > 0) { a = RvNoise(P * 2.3); bx = RvNoise((P + float2(e, 0)) * 2.3); by = RvNoise((P + float2(0, e)) * 2.3); }
Bump = normalize(normalize(N) - float3(bx - a, by - a, 0) * amount * 2.6 - float3(lean * wood, 0));
Rough = lerp(lerp(lerp(0.92, 0.80, stony), 0.62, white), 0.35, marsh * puddle * 0.8 * close) - 0.25 * Wet * (1 - white);
return col;
)"), CMOT_Float3, {{"WP", K.Add<UMaterialExpressionWorldPosition>()}, {"Cam", K.Add<UMaterialExpressionCameraPositionWS>()}, {"VC", nullptr}, {"N", K.Add<UMaterialExpressionVertexNormalWS>()}, {"UV0", Uv(0)}, {"UV1", Uv(1)}, {"UV2", Uv(2)}, {"Wet", K.Weather(true)}, {"White", K.Weather(false)}, {"World", K.Sky(TEXT("World"))}, {"All", K.Sky(TEXT("AllLand"))}, {"Grass", K.Sky(TEXT("Grass"))}, {"Reach", K.Sky(TEXT("Reach"))}, {"Autumn", K.Sky(TEXT("Autumn"))}, {"Bare", K.Sky(TEXT("Bare"))}, {"PlainMeadows", K.Sky(TEXT("PlainMeadows"))}}, {{"Bump", CMOT_Float3}, {"Rough", CMOT_Float1}});
		auto* Join = K.Code(TEXT("return float4(RGB, A);"), CMOT_Float4, {{"RGB", nullptr}, {"A", nullptr}});
		auto* V = K.Add<UMaterialExpressionVertexColor>();
		Connect(Join->Inputs[0].Input, V, 0);
		Connect(Join->Inputs[1].Input, V, 4);
		Connect(C->Inputs[2].Input, Join);
		auto* E = K.M->GetEditorOnlyData();
		Connect(E->BaseColor, C, 0);
		Connect(E->Normal, C, 1);
		Connect(E->Roughness, C, 2);
		K.Finish(false, false);
	}
	/* The sea lies below the land everywhere, so only narrow water may move towards the camera. */
	for (bool bRiver : {false, true})
	{
		FMaterialMaker K(bRiver ? TEXT("M_River") : TEXT("M_Water"));
		K.M->bTangentSpaceNormal = false;
		auto* C = K.Code(TEXT(R"(
float2 P = RvD(WP).xy * 0.01; float dist = length(RvD(Cam) - RvD(WP)) * 0.01; float t = View.GameTime;
float2 s = 0, Q = P * 0.42 + float2(t * 0.35, t * 0.11), R = P * 1.15 - float2(t * 0.28, t * 0.42);
/* Far away the sea is smooth, so there are no waves to work out. */
[branch] if (dist < 2500 || All > 0) { float q = RvNoise(Q); s += float2(RvNoise(Q + float2(0.3, 0)) - q, RvNoise(Q + float2(0, 0.3)) - q) * 0.10; }
[branch] if (dist < 400 || All > 0) { float q = RvNoise(R); s += float2(RvNoise(R + float2(0.3, 0)) - q, RvNoise(R + float2(0, 0.3)) - q) * 0.06 * saturate(1 - dist / 400); }
Rough = lerp(0.06, 0.5, saturate(dist / 7000));
Spec = lerp(0.5, 0.06, saturate(dist / 9000));
Bump = normalize(float3(s * saturate(1 - dist / 2500), 1));
float3 water = lerp(float3(0.011, 0.049, 0.057), float3(0.019, 0.073, 0.076), RvFbm(P / 90));
/* Far water mirrors the pale sky above the horizon. Its mirror image is left out there (it would glitter), so its own colour takes that part over, or the sea ends in a dark blue band. From high above it stays deep. */
float lowly = pow(1 - saturate(abs(RvD(Cam).z - RvD(WP).z) * 0.01 / max(dist, 1)), 12) * saturate((dist - 1500) / 9000) * FarSea;
water = lerp(water, float3(0.150, 0.215, 0.240), lowly);
[branch] if (max(White, All) > 0) water = lerp(water, lerp(float3(0.060, 0.098, 0.115), float3(0.100, 0.140, 0.155), RvFbm(P / 45)), 0.8 * saturate(White));
return water; /* Between banks of snow it is grey and lighter: cold water with thin ice. */
)"), CMOT_Float3, {{"WP", K.Add<UMaterialExpressionWorldPosition>()}, {"Cam", K.Add<UMaterialExpressionCameraPositionWS>()}, {"White", K.Weather(false)}, {"All", K.Sky(TEXT("AllLand"))}, {"FarSea", K.Sky(TEXT("FarSea"))}}, {{"Bump", CMOT_Float3}, {"Rough", CMOT_Float1}, {"Spec", CMOT_Float1}});
		auto* E = K.M->GetEditorOnlyData();
		Connect(E->BaseColor, C, 0);
		Connect(E->Normal, C, 1);
		Connect(E->Roughness, C, 2);
		Connect(E->Specular, C, 3);
		if (bRiver) K.PullForward(true);
		K.Finish(false, false);
	}
	{
		/* Wet ground, shallow water, small waves and foam along rivers and beaches, laid over land and water as a mesh decal.
		 * The sum is that of rv::art::ShoreAt (Art/src/shore.cpp): change both together. UV: metres towards the water, and metres above it.
		 * Colour: sand, size of the waves, 1 on a river, 1 where it may show. */
		FMaterialMaker K(TEXT("M_Shore"));
		K.M->MaterialDomain = MD_DeferredDecal;
		K.M->BlendMode = BLEND_Translucent;
		auto* V = K.Add<UMaterialExpressionVertexColor>();
		auto* Join = K.Code(TEXT("return float4(RGB, A);"), CMOT_Float4, {{"RGB", nullptr}, {"A", nullptr}});
		Connect(Join->Inputs[0].Input, V, 0);
		Connect(Join->Inputs[1].Input, V, 4);
		auto* C = K.Code(TEXT(R"(
float dist = length(RvD(Cam) - RvD(WP)) * 0.01, shown = VC.a * saturate((380 - dist) / 80);
float2 P = RvD(WP).xy * 0.01; float t = View.GameTime, u = UV.x, high = UV.y, S = VC.r, W = VC.g;
float n1 = RvNoise(P * 0.35), n2 = RvNoise(P * 1.7), n3 = lerp(0.5, RvNoise(P * 7), saturate(2 - dist / 90)), wide = RvNoise(P / 14);
/* The last wave runs up the ground and back. */
float run = 0.5 + 0.5 * sin(6.2832 * (t / 6.5 + wide * 2)), edge = -lerp(0.10, 1.5, W) * run * (0.5 + n1);
float reach = lerp(0.8, 3.2, W) * (0.6 + 0.8 * n1);
/* Ice grows out from the bank while snow lies, where the water is calm. Open water stays in the middle, for boats and ships. */
float cold = smoothstep(0.45, 1, White) * (1 - 0.85 * smoothstep(0.25, 0.7, W)), shelf = cold * (1.2 + 3.4 * n1 + 1.1 * n2), out1 = u - shelf;
float ice = u >= -0.3 && cold > 0.01 ? 1 - smoothstep(-0.12, 0.12, out1) : 0;
float floe = u >= 0 && out1 > 0 ? smoothstep(0.58, 0.68, n2 * 0.55 + n3 * 0.45) * (1 - smoothstep(0.2, 1.5, out1)) * cold : 0;
float wet = (1 - smoothstep(reach * 0.3, reach, -u)) * (1 - smoothstep(0.10, lerp(0.30, 0.55, W), high)) * step(u, 0) * (1 - 0.7 * White);
float film = u < 0 ? smoothstep(-0.10, 0.06, u - edge) * (1 - smoothstep(0.02, 0.12 + 0.3 * W, high)) : 0;
/* Water that is not deep yet shows its ground. */
float shallow = u >= 0 ? 0.80 * saturate(1 - u / (lerp(1.3, 6.5, S * W) * (0.7 + 0.6 * n1))) : 0;
/* Rows of small waves that come in, broken along their length. */
float row = u / 3.1 + t / 4.2 + wide * 2.4 + n1 * 0.25, crest = frac(row), lace = smoothstep(0.30, 0.62, n3 * 0.55 + n2 * 0.45);
float wave = u >= 0 ? smoothstep(0.80, 0.93, crest) * (1 - smoothstep(0.955, 1, crest)) * smoothstep(0.38, 0.60, RvNoise(P / 3.5 + float2(floor(row) * 7.3, 0))) * (1 - smoothstep(2.5 * W, 9.5 * W + 0.5, u)) * smoothstep(0.1, 0.7, u) * W * lerp(0.45, 1, lace) : 0;
float rim = (1 - smoothstep(0.02, lerp(0.10, 0.28, W), abs(u - edge))) * lerp(0.08, 0.95, W) * lace * (1 - smoothstep(0.1, 0.4, high));
float behind = u > edge ? 0.40 * W * (1 - smoothstep(0.4 * W, 1.8 * W + 0.01, u - 1.2 * W * (n2 - 0.5))) * smoothstep(0.50, 0.72, n3 * 0.6 + n2 * 0.4) : 0;
float3 ground = lerp(float3(0.058, 0.046, 0.028), float3(0.205, 0.150, 0.090), S) * (0.85 + 0.3 * n2), low = lerp(float3(0.036, 0.056, 0.034), float3(0.105, 0.200, 0.170), S * min(1, W * 2));
float3 col = ground; Op = wet * 0.82; Rough = lerp(0.42, 0.22, S);
/* Grey-green ice with old snow blown over it, and a bright broken edge. */
float drift = smoothstep(0.42, 0.66, n1 * 0.5 + n2 * 0.5 + 0.12 * n3) * 0.85, brim = 1 - smoothstep(0, 0.5, abs(out1 + 0.12));
float3 frozen = lerp(lerp(float3(0.30, 0.40, 0.42), float3(0.72, 0.76, 0.82), drift), float3(0.66, 0.74, 0.78), brim * 0.6);
float4 thick = saturate(float4(film * 0.55, shallow, max(max(wave, rim), behind), max(ice * 0.93, floe * 0.85))), dull = float4(0.06, 0.08, 0.65, lerp(0.22, 0.62, drift));
float3 cols[4] = {ground * 0.8, low, float3(0.72, 0.76, 0.76), frozen};
for (int i = 0; i < 4; i++) { float both = thick[i] + Op * (1 - thick[i]), k = thick[i] / max(both, 1e-4); col = lerp(col, cols[i], k); Rough = lerp(Rough, dull[i], k); Op = both; }
Op *= shown;
return col;
)"), CMOT_Float3, {{"WP", K.Add<UMaterialExpressionWorldPosition>()}, {"Cam", K.Add<UMaterialExpressionCameraPositionWS>()}, {"UV", K.Add<UMaterialExpressionTextureCoordinate>()}, {"VC", Join}, {"White", K.Weather(false)}}, {{"Rough", CMOT_Float1}, {"Op", CMOT_Float1}});
		auto* E = K.M->GetEditorOnlyData();
		Connect(E->BaseColor, C, 0);
		Connect(E->Roughness, C, 1);
		Connect(E->Opacity, C, 2);
		/* A little towards the camera, because the land near by is a net of 1 m. On a river as far as the water itself, see PullForward. */
		auto* P = K.Add<UMaterialExpressionWorldPosition>();
		P->WorldPositionShaderOffset = WPT_CameraRelativeNoOffsets;
		E->WorldPositionOffset.Expression = K.Code(TEXT("float3 d = -RvD(P); float l = length(d); return d / max(l, 1) * (min(15 + 0.004 * l, 0.3 * l) + River.b * clamp((l - 8000) * 0.006, 0, 9000));"), CMOT_Float3, {{"P", P}, {"River", V}});
		K.Finish(false, false);
	}
	{
		/* What the player is drawing: always visible, also behind hills. */
		FMaterialMaker K(TEXT("M_Preview"));
		K.M->BlendMode = BLEND_Translucent;
		K.M->SetShadingModel(MSM_Unlit);
		K.M->TwoSided = true;
		K.M->bDisableDepthTest = true;
		auto* V = K.Add<UMaterialExpressionVertexColor>();
		auto* C = K.Code(TEXT("return RGB * RGB * 5000;"), CMOT_Float3, {{"RGB", V}});
		auto* O = K.Code(TEXT("float e = abs(UV.x); return saturate(A * (e > 0.86 ? 1.5 : 0.62 + 0.2 * step(0.5, frac(UV.y / 16))));"), CMOT_Float1, {{"A", nullptr}, {"UV", K.Add<UMaterialExpressionTextureCoordinate>()}});
		Connect(O->Inputs[0].Input, V, 4);
		auto* E = K.M->GetEditorOnlyData();
		Connect(E->EmissiveColor, C);
		Connect(E->Opacity, O);
		K.Finish(false, false);
	}
	{
		/* Colours on the land. They come towards the camera a little, more from far away, so that the land never sticks through; houses and trees stand before them. */
		FMaterialMaker K(TEXT("M_Wash"));
		K.M->BlendMode = BLEND_Translucent;
		K.M->SetShadingModel(MSM_Unlit);
		K.M->TwoSided = true;
		auto* V = K.Add<UMaterialExpressionVertexColor>();
		Connect(K.M->GetEditorOnlyData()->EmissiveColor, K.Code(TEXT("return RGB * RGB * 4000;"), CMOT_Float3, {{"RGB", V}}));
		auto* O = K.Code(TEXT("return saturate(A * (abs(UV.x) > 0.9 ? 1.2 : 1));"), CMOT_Float1, {{"A", nullptr}, {"UV", K.Add<UMaterialExpressionTextureCoordinate>()}});
		Connect(O->Inputs[0].Input, V, 4);
		Connect(K.M->GetEditorOnlyData()->Opacity, O);
		auto* P = K.Add<UMaterialExpressionWorldPosition>();
		P->WorldPositionShaderOffset = WPT_CameraRelativeNoOffsets;
		K.M->GetEditorOnlyData()->WorldPositionOffset.Expression = K.Code(TEXT("float3 d = -RvD(P); float l = length(d); return d / max(l, 1) * min(20 + 0.012 * l, 0.3 * l);"), CMOT_Float3, {{"P", P}});
		K.Finish(false, false);
	}
	{
		/* Smoke, steam and fire: balls with soft edges. Each has a colour, and the fourth number is how thick it is. */
		FMaterialMaker K(TEXT("M_Smoke"));
		K.M->BlendMode = BLEND_Translucent;
		K.M->TranslucencyLightingMode = TLM_VolumetricNonDirectional;
		auto* V = K.Add<UMaterialExpressionPerInstanceCustomData3Vector>();
		V->ConstDefaultValue = FLinearColor::Gray;
		auto* T = K.Add<UMaterialExpressionPerInstanceCustomData>();
		T->DataIndex = 3;
		T->ConstDefaultValue = 0.3f;
		auto* O = K.Code(TEXT("float f = saturate(dot(normalize(N), normalize(C))); return saturate(Thick * f * f * 1.7);"), CMOT_Float1, {{"Thick", T}, {"N", K.Add<UMaterialExpressionVertexNormalWS>()}, {"C", K.Add<UMaterialExpressionCameraVectorWS>()}});
		auto* L = K.Code(TEXT("return RGB * step(0.95, RGB.r) * step(RGB.b, 0.3) * 9000;"), CMOT_Float3, {{"RGB", V}});
		auto* E = K.M->GetEditorOnlyData();
		Connect(E->BaseColor, V);
		Connect(E->EmissiveColor, L);
		Connect(E->Opacity, O);
		K.Finish(true, false);
	}
	{
		/* The beams of a lighthouse: light that is added to what lies behind, with soft edges. */
		FMaterialMaker K(TEXT("M_Beam"));
		K.M->BlendMode = BLEND_Additive;
		K.M->SetShadingModel(MSM_Unlit);
		auto* L = K.Code(TEXT("return VC.rgb * VC.rgb * pow(saturate(abs(dot(normalize(N), normalize(C)))), 2.5) * Lamps * LampGlow * 0.25;"), CMOT_Float3, {{"VC", K.Add<UMaterialExpressionVertexColor>()}, {"N", K.Add<UMaterialExpressionVertexNormalWS>()}, {"C", K.Add<UMaterialExpressionCameraVectorWS>()}, {"Lamps", K.Sky(TEXT("Lamps"))}, {"LampGlow", K.Sky(TEXT("LampGlow"))}});
		auto* Data = K.M->GetEditorOnlyData();
		Connect(Data->EmissiveColor, L);
		K.Finish(true, false);
	}
	/* Light of a lamp on whatever stands behind these shapes: see Art/NIGHT.md. The sum is that of rv::art::PoolAt. M_PoolAhead is for headlights. */
	for (const bool bAhead : {false, true})
	{
		FMaterialMaker K(bAhead ? TEXT("M_PoolAhead") : TEXT("M_Pool"));
		K.M->BlendMode = BLEND_Additive;
		K.M->SetShadingModel(MSM_Unlit);
		K.M->bDisableDepthTest = true;
		auto* Tint = K.Add<UMaterialExpressionPerInstanceCustomData3Vector>();
		Tint->ConstDefaultValue = FLinearColor::White;
		/* The place behind this pixel. */
		auto* Spot = K.Code(TEXT("float3 w = RvD(WP); return w + (w - RvD(Cam)) * (Scene / max(Pixel, 1) - 1);"), CMOT_Float3, {{"WP", K.Add<UMaterialExpressionWorldPosition>()}, {"Cam", K.Add<UMaterialExpressionCameraPositionWS>()}, {"Scene", K.Add<UMaterialExpressionSceneDepth>()}, {"Pixel", K.Add<UMaterialExpressionPixelDepth>()}});
		auto* In = K.Add<UMaterialExpressionTransformPosition>();
		In->TransformSourceType = TRANSFORMPOSSOURCE_World;
		In->TransformType = TRANSFORMPOSSOURCE_Instance;
		In->Input.Expression = Spot;
		auto Look = [&](ESceneTextureId Id) { auto* T = K.Add<UMaterialExpressionSceneTexture>(); T->SceneTextureId = Id; return T; };
		auto* Nor = K.Add<UMaterialExpressionTransform>();
		Nor->TransformSourceType = TRANSFORMSOURCE_World;
		Nor->TransformType = TRANSFORM_Instance;
		Nor->Input.Expression = K.Code(TEXT("return N.xyz;"), CMOT_Float3, {{"N", Look(PPI_WorldNormal)}});
		auto* L = K.Code(bAhead ? TEXT(R"(
float3 p = P * 0.01; float d2 = dot(p, p);
if (d2 >= 1 || p.x <= 0) return 0;
float w = 1 - d2 * d2; w *= w;
float lean = saturate(-dot(normalize(p), normalize(N)));
float2 side = p.yz / p.x / float2(0.24, 0.13);
return Base.rgb * Tint * (220 * w * (0.3 + 0.7 * lean) * exp(-dot(side, side)) / (d2 + 0.02)) / 3.14159;
)") : TEXT(R"(
float3 p = P * 0.01; float d2 = dot(p, p);
if (d2 >= 1) return 0;
float w = 1 - d2 * d2; w *= w;
float lean = saturate(-dot(normalize(p), normalize(N)));
return Base.rgb * Tint * (29 * w * lean * smoothstep(0.5, 0.12, p.z) / (d2 + 0.0008)) / 3.14159;
)"), CMOT_Float3, {{"P", In}, {"N", Nor}, {"Base", Look(PPI_BaseColor)}, {"Tint", Tint}});
		Connect(K.M->GetEditorOnlyData()->EmissiveColor, L);
		K.Finish(true, false);
	}
	auto Ground = [](const TCHAR* Name, const TCHAR* Text) {
		FMaterialMaker K(Name);
		auto* V = K.Add<UMaterialExpressionVertexColor>();
		auto* C = K.Code(Text, CMOT_Float3, {{"WP", K.Add<UMaterialExpressionWorldPosition>()}, {"UV", K.Add<UMaterialExpressionTextureCoordinate>()}, {"Cam", K.Add<UMaterialExpressionCameraPositionWS>()}, {"VC", K.Add<UMaterialExpressionVertexColor>()}, {"Wet", K.Weather(true)}, {"White", K.Weather(false)}, {"World", K.Sky(TEXT("World"))}, {"Grass", K.Sky(TEXT("Grass"))}, {"Plain", K.Sky(TEXT("PlainStreets"))}, {"Grit", K.Sky(TEXT("Grit"))}, {"Id", V}}, {{"Rough", CMOT_Float1}, {"Metal", CMOT_Float1}});
		Connect(C->Inputs.Last().Input, V, 4); // The fourth number of the corner.
		auto* E = K.M->GetEditorOnlyData();
		Connect(E->BaseColor, C, 0);
		Connect(E->Roughness, C, 1);
		Connect(E->Metallic, C, 2);
		K.PullForward();
		K.Finish(false, false);
	};
	Ground(TEXT("M_Road"), TEXT(R"(
float2 P = RvD(WP).xy * 0.01;
float3 col = lerp(float3(0.052, 0.052, 0.056), float3(0.088, 0.085, 0.082), RvFbm(P / 5)) * (0.86 + 0.28 * RvNoise(P * 9) * saturate(0.35 / max(fwidth(P.x) + fwidth(P.y), 0.01)));
float road = step(UV.x, 50);
/* The colour of a corner tells the kind of road: ten times half its width with 128 more for two directions, the number of lanes with 128 more for rails, and the width of a lane. */
float two = step(127.5, VC.r * 255), wide = (VC.r * 255 - two * 128) / 10, code = VC.g * 255, tram = step(127.5, code) * road, n = round((code - step(127.5, code) * 128) / 20), lane = max(VC.b * 5.1, 2.5);
float stones = step(abs(code - 120), 2); n *= 1 - stones; tram *= 1 - stones; // A lane in the desert: RvLines.cpp.
float k = UV.x / lane + n * 0.5, idx = round(k), off = (k - idx) * lane;
float inner = step(0.5, idx) * step(idx, n - 0.5);
float solid = step(abs(idx - n * 0.5), 0.25) * two * step(3.5, n);
float dash = step(frac(UV.y / 7), 0.45);
float rim = n * lane * 0.5 - 0.05 < wide - 0.1 ? n * lane * 0.5 - 0.05 : wide - 0.45;
float paint = road * step(0.5, n) * (inner * lerp(RvLine(off, 0.07) * dash, RvLine(abs(off) - 0.13, 0.055), solid) + RvLine(abs(UV.x) - rim, 0.06));
[branch] if (stones > 0)
{
	float away = length(RvD(Cam) - RvD(WP)) * 0.01, x = abs(UV.x), fine = saturate(0.05 / max(fwidth(UV.x) + fwidth(UV.y), 0.001));
	col = RvLaneStones(P, away) * (1 - 0.16 * road * exp(-x * x * 2.2));
	/* The gutter in the middle: two rows of long stones, a bit lower. */
	float in_gutter = road * step(x, 0.26);
	float2 cell = float2(floor(UV.y / 0.44 + step(0, UV.x) * 0.5), step(0, UV.x));
	float gap = max(step(0.465, abs(frac(UV.y / 0.44 + step(0, UV.x) * 0.5) - 0.5)), step(x, 0.018));
	col = lerp(col, lerp(float3(0.235, 0.185, 0.125) * lerp(0.85, 1.15, RvHash(cell)), float3(0.120, 0.092, 0.060), gap * fine), in_gutter);
	col *= 1 - 0.35 * fine * road * saturate(1 - abs(x - 0.26) / 0.035);
}
/* Only trams: two tracks in the grass. */
col = lerp(col, RvMeadow(P, length(RvD(Cam) - RvD(WP)) * 0.01, 1, World, Grass) * 0.94, tram * step(n, 0.5));
/* Streets and avenues of towns, up to 110 m away: repaired patches, a trench that was filled, cracks with tar, covers of iron and drains at the kerb. The fourth number of the corner is another one for each street, and its last two bits tell whether it is in a village, a town or a city: see RvDustAt. */
float mark = round(Id * 255), away = length(RvD(Cam) - RvD(WP)) * 0.01, city = min(fmod(mark, 4), 2) * 0.25 * (1 - Plain) * step(World, 2.5);
float px = max(fwidth(UV.x) + fwidth(UV.y), 0.001), iron = 0, worn = 0, warm = 0, seen = (1 - Plain) * road * two * saturate(step(3.7, lane) * step(0.5, n) + step(3.5, n)) * saturate(2 - away / 55);
[branch] if (seen > 0)
{
	float id = floor(mark / 4), ax = abs(UV.x), busy = saturate(city * 4); // A village street is quiet: few and pale repairs, no trench, and hardly a crack.
	float2 key = float2(floor(UV.y / 13) * 2 + step(0, UV.x), id);
	float h = RvHash(key + float2(0, 311)), g = RvHash(key + float2(0, 622));
	float2 size = float2(0.45 + 0.8 * h, 0.6 + 2.2 * g);
	float2 mid = float2(lerp(size.x + 0.2, wide - size.x - 0.55, RvHash(key + float2(0, 933))), (floor(UV.y / 13) + 0.5) * 13 + (h - 0.5) * (12.6 - 2 * size.y));
	float rough = (RvNoise(P * 5) - 0.5) * 0.03;
	float edge = max(abs(ax - mid.x) - size.x, abs(UV.y - mid.y) - size.y) + rough;
	float there = step(RvHash(key), 0.12 + 0.38 * busy + 0.2 * city) * seen * (0.3 + 0.7 * busy);
	col *= lerp(1, lerp(0.58, 1.42, g), saturate(0.5 - edge / px) * there);
	col *= 1 - 0.28 * saturate((0.016 - abs(edge)) / px + 0.5) * saturate(0.032 / px) * there; // A seam of tar. Twice as wide and dark it looked drawn with a pen (44).
	key = float2(floor(UV.y / 80), id + 2000);
	h = RvHash(key + float2(0, 311));
	edge = max(abs(UV.x - (h - 0.5) * 2 * (wide - 1.1)) - 0.30, abs(UV.y - (key.x + 0.5) * 80) - (12 + 26 * h)) + rough;
	there = step(RvHash(key), 0.5) * seen * busy;
	col *= lerp(1, 0.70, saturate(0.5 - edge / px) * there);
	col *= 1 - 0.25 * saturate((0.014 - abs(edge)) / px + 0.5) * saturate(0.028 / px) * there;
	float crack = saturate((0.011 - abs(RvFbm(P / 4 + id) + (RvNoise(P * 3.1) - 0.5) * 0.05 - 0.5) * 2.5) / px + 0.5) * saturate(0.022 / px) * smoothstep(0.52 - 0.12 * city, 0.60 - 0.10 * city, RvNoise(P / 9 + 40));
	col = lerp(col, float3(0.022, 0.022, 0.024), crack * (0.15 + 0.6 * busy) * seen);
	/* Covers: round, with a pattern so that nobody slips. */
	key = float2(floor(UV.y / 23), id + 4000);
	h = RvHash(key);
	float2 at = float2(UV.x - (step(0.5, frac(h * 7)) * 2 - 1) * lane * lerp(0.35, 0.62, h), UV.y - (key.x + 0.15 + 0.7 * RvHash(key + float2(0, 311))) * 23);
	float r = length(at), bump = step(0.42, frac(at.x * 11)) * step(0.42, frac(at.y * 11));
	float cover = (1 - tram) * seen;
	col *= 1 - 0.45 * saturate((0.47 - max(abs(at.x), abs(at.y))) / px + 0.5) * cover;
	iron = saturate((0.34 - r) / px + 0.5) * cover;
	warm = iron;
	worn = lerp(0.35, bump, saturate(0.03 / px)) * step(r, 0.28) + step(0.31, r) * 0.8;
	/* Drains: bars across, and dark between them. */
	at = float2(ax - (wide - 0.26), (frac(UV.y / 21) - 0.5) * 21);
	float drain = saturate(0.5 - max(abs(at.x) - 0.19, abs(at.y) - 0.27) / px) * seen;
	worn = lerp(worn, lerp(0.35, step(0.45, frac(at.y / 0.075)) * 1.3 - 0.3, saturate(0.035 / px) * step(max(abs(at.x) / 0.15, abs(at.y) / 0.23), 1)), drain);
	iron = max(iron, drain);
}
/* In towns and cities, not at Low and Medium: dust, dark stains, and from close by the small stones in the asphalt. */
[branch] if (Grit * city > 0 && away < 110)
{
	float close = Grit * city * saturate(2 - away / 55), fine = RvNoise(P * 38);
	float dust = smoothstep(0.45, 0.80, RvNoise(P * 0.35 + float2(3, 60)) * 0.7 + RvNoise(P * 2.3) * 0.3);
	col = lerp(col, float3(0.135, 0.120, 0.098), close * 0.42 * dust);
	col *= 1 - close * 0.24 * smoothstep(0.60, 0.85, RvNoise(P * 0.8 + float2(13, 130)) * 0.7 + RvNoise(P * 4) * 0.3);
	col *= 1 + Grit * city * saturate(2 - away / 20) * saturate(7 / away) * ((fine - RvNoise(P * 38 + float2(0.45, 0.30))) * 0.40 + smoothstep(0.70, 0.85, fine) * 0.30);
	paint *= 1 - close * 0.7 * dust;
}
col = lerp(col, float3(0.62, 0.60, 0.54), saturate(paint) * 0.85);
col = lerp(col, float3(0.030, 0.029, 0.028) + float3(0.105, 0.098, 0.090) * worn, iron);
float rail = RvLine(abs(abs(UV.x) - lane * 0.5) - 0.75, 0.05) * tram;
col = lerp(col, float3(0.21, 0.20, 0.195), rail);
Rough = lerp(lerp(0.78, 0.55, iron), 0.35, rail); Metal = max(rail * 0.8, iron * 0.5);
/* Rain: dark and shining, with pools where the surface is low. Snow: wheels keep two tracks open in each lane. */
float pool = smoothstep(0.45, 0.62, RvFbm(P / 3.5 + 77));
col *= 1 - Wet * lerp(0.35, 0.55, pool);
Rough = lerp(Rough, lerp(0.30, 0.07, pool), Wet);
float kept = road * step(0.5, n) * saturate(1.3 - abs(abs(off) - 0.85) * 1.6);
float snowed = smoothstep(0.25, 0.75, White * 1.15 - max(kept, warm) * 0.75 + (RvNoise(P * 1.7) - 0.5) * 0.3); // Covers are warm from below.
col = lerp(col, float3(0.66, 0.70, 0.76) * (0.9 + 0.1 * RvNoise(P * 6)), snowed);
Rough = lerp(Rough, 0.6, snowed);
return col;
)"));
	Ground(TEXT("M_Shoulder"), TEXT(R"(
float2 P = RvD(WP).xy * 0.01; float dist = length(RvD(Cam) - RvD(WP)) * 0.01;
float3 col = lerp(float3(0.165, 0.145, 0.112), float3(0.27, 0.245, 0.20), RvNoise(P * 13)) * (0.82 + 0.36 * RvFbm(P * 2.3));
col = lerp(col, RvMeadow(P, dist, 1, World, Grass) * 0.9, smoothstep(0.42, 0.72, RvFbm(P * 0.9 + 31)) * 0.85);
Rough = 0.95 - 0.3 * Wet; Metal = 0;
col *= 1 - 0.3 * Wet;
col = lerp(col, float3(0.70, 0.74, 0.80), smoothstep(0.3, 0.7, White + (RvNoise(P * 1.3) - 0.5) * 0.4));
return col;
)"));
	Ground(TEXT("M_Pavement"), TEXT(R"(
float2 P = RvD(WP).xy * 0.01;
float2 cell = float2(floor(UV.y / 0.6), floor(UV.x / 0.6));
float3 col = lerp(float3(0.285, 0.26, 0.22), float3(0.37, 0.34, 0.29), RvHash(cell)) * (0.9 + 0.2 * RvFbm(P)); // Brighter stones are white at noon.
float2 g = abs(frac(float2(UV.y, UV.x) / 0.6) - 0.5) * 0.6;
float joint = saturate((max(g.x, g.y) - 0.285) / max(fwidth(UV.y) + fwidth(UV.x), 0.004)) * saturate(0.05 / max(fwidth(UV.y), 1e-3));
col = lerp(col, float3(0.16, 0.145, 0.12), joint * 0.7);
float stones = step(0.5, VC.b);
/* Up to 140 m away: a few darker slabs, stains, dust that gathers at the houses, and moss between the slabs where few people walk. The first number of the corner is the width, RvLines.cpp. Its second number is 0 in a village, 1 in a town and 2 in a city, where all of it is stronger: see RvDustAt. Not in the toy world. */
float away = length(RvD(Cam) - RvD(WP)) * 0.01, city = round(VC.g * 255) * 0.25, used = (1 - Plain) * step(World, 2.5) * saturate(2 - away / 70) * (1 - stones);
/* The edge of a lane: the same stones as in the middle, and sand that the wind leaves at the walls. */
[branch] if (stones > 0)
{
	float edge = max(VC.r * 10.2 - UV.x, 0), n = RvNoise(P * 1.3) * 0.6 + RvNoise(P * 6) * 0.4;
	col = lerp(RvLaneStones(P, away), float3(0.400, 0.315, 0.205) * (0.9 + 0.2 * RvNoise(P * 9)), saturate(1.25 - edge / (0.10 + 1.1 * n * n)) * 0.85);
}
[branch] if (used > 0)
{
	float3 clean = col;
	float edge = max(VC.r * 10.2 - UV.x, 0), n = RvNoise(P * 1.9) * 0.6 + RvNoise(P * 7) * 0.4;
	float dust = saturate(1 - edge / ((0.25 + 1.7 * n * n) * (1 + 0.5 * city))), moss = smoothstep(0.45, 0.75, RvNoise(P * 0.7 + 20));
	col *= 1 - used * ((0.12 + 0.10 * city) * step(0.90 - 0.08 * city, RvHash(cell + 71)) + (0.16 + 0.20 * city) * smoothstep(0.50 - 0.12 * city, 0.80 - 0.10 * city, RvNoise(P * 0.45 + 9)));
	/* The stone itself, from close by and not at Low and Medium: its grain, small dark spots, and now and then a slab with a crack. */
	float grit = Grit * city * saturate(2 - away / 20);
	[branch] if (grit > 0)
	{
		col *= 1 + grit * saturate(8 / away) * ((RvNoise(P * 31) - RvNoise(P * 31 + float2(0.45, 0.30))) * 0.32 + (RvNoise(P * 11) - 0.5) * 0.26);
		float2 c = floor(P / 0.42);
		float px = max(away * 0.0024, 0.0005), h = RvHash(c + float2(300, 5)), r = length(P - (c + 0.25 + 0.5 * float2(RvHash(c + float2(0, 77)), RvHash(c + float2(77, 0)))) * 0.42);
		col *= 1 - grit * 0.45 * step(0.80, h) * saturate((0.012 + 0.11 * (h - 0.8) - r) / px + 0.5);
		float crack = saturate((0.007 - abs(RvNoise(P * 1.6 + float2(40, 0)) - 0.5 + (RvNoise(P * 7) - 0.5) * 0.12) * 0.45) / px + 0.5) * step(0.86, RvHash(cell + float2(9, 13)));
		col = lerp(col, float3(0.130, 0.115, 0.095), grit * 0.6 * crack);
	}
	col = lerp(col, float3(0.205, 0.168, 0.115) * (0.75 + 0.5 * n), used * dust * (0.75 + 0.12 * city));
	col = lerp(col, float3(0.215, 0.185, 0.140), used * (0.35 + 0.45 * city) * n * saturate(1 - (UV.x - 0.18) / (0.35 + 0.45 * city)));
	col = lerp(col, float3(0.080, 0.115, 0.035), used * joint * moss * (0.25 + 0.75 * saturate(1.3 - edge)));
	col = lerp(col, float3(0.085, 0.120, 0.038) * (0.7 + 0.6 * n), used * moss * smoothstep(0.55, 0.95, dust) * (0.7 - 0.28 * city));
	col = max(lerp(clean, col, 1.4), clean * 0.35); // As strong as on walls: see M_Art.
	/* In towns and cities a dark line of dirt where the wall stands on the pavement, as wide as a broom misses, and a paler one before it. */
	col = lerp(col, float3(0.070, 0.058, 0.043) * (0.7 + 0.6 * n), used * min(city * 2.4, 1) * (0.80 * saturate(1 - edge / (0.06 + 0.30 * n * n)) + 0.34 * saturate(1 - edge / (0.5 + 1.4 * n * n)) * (0.5 + n)));
}
col = lerp(col, float3(0.43, 0.41, 0.375) * (1 - (0.25 + 0.40 * city) * used * RvNoise(P * 2.7)), step(UV.x, 0.18) * (1 - stones));
Rough = 0.85; Metal = 0;
col *= 1 - 0.38 * Wet; Rough = lerp(Rough, 0.22, Wet);
float snowed = smoothstep(0.3, 0.7, White + (RvNoise(P * 1.3) - 0.5) * 0.4);
col = lerp(col, float3(0.70, 0.74, 0.80), snowed); Rough = lerp(Rough, 0.6, snowed);
return col;
)"));
	Ground(TEXT("M_Ballast"), TEXT(R"(
float2 P = RvD(WP).xy * 0.01; float dist = length(RvD(Cam) - RvD(WP)) * 0.01; float a = abs(UV.x);
float sharp = saturate(0.12 / max(fwidth(P.x) + fwidth(P.y), 1e-3));
float stones = lerp(0.5, RvHash(P * 14) * 0.6 + RvNoise(P * 9) * 0.4, sharp);
Rough = 0.95; Metal = 0;
float3 col = lerp(float3(0.050, 0.046, 0.043), float3(0.170, 0.156, 0.140), stones) * (0.74 + 0.52 * RvFbm(P / 3));
/* Rust beside the rails, and a darker middle. */
float rust = exp(-pow((a - 0.75) / 0.24, 2)), middle = exp(-pow(a / 0.5, 2));
col = lerp(col, float3(0.110, 0.058, 0.034) * (0.7 + 0.6 * stones), rust * 0.42);
col *= 1 - 0.20 * middle;
/* The foot of the bank: earth between the stones, and then grass grows over it. The edge is uneven. */
float n = RvFbm(P / 1.3 + 5) * 0.65 + RvNoise(P * 4.1) * 0.35;
float over = smoothstep(2.20, 3.10, a + (n - 0.5) * 1.0);
float3 earth = float3(0.085, 0.060, 0.036) * (0.75 + 0.5 * RvNoise(P * 2.3));
col = lerp(col, earth, saturate(over * 1.7) * (0.55 + 0.45 * (1 - stones * sharp)));
col = lerp(col, RvMeadow(P, dist, 1, World, Grass) * 0.92, smoothstep(0.50, 0.95, over));
col *= 1 - 0.25 * Wet;
col = lerp(col, float3(0.70, 0.74, 0.80), smoothstep(0.35, 0.75, White * (0.55 + 0.6 * saturate(over * 1.5 + middle)) + (stones - 0.5) * 0.5));
return col;
)"));
	{
		/* Fields of a farm, painted over the land. The colour of a point is the crop, UV the metres along and across the rows. */
		FMaterialMaker K(TEXT("M_Field"));
		auto* V = K.Add<UMaterialExpressionVertexColor>();
		auto* C = K.Code(TEXT(R"(
float2 P = RvD(WP).xy * 0.01;
float3 col = pow(max(RGB, 0), 2.2) * (0.82 + 0.36 * RvFbm(P / 14));
float fine = saturate(0.5 / max(fwidth(UV.y), 1e-3));
col *= lerp(1, 1.05 - 0.28 * (1 - smoothstep(-1.15, -0.25, sin(UV.y * 5.2) + (RvNoise(UV * float2(2.6, 6)) * 0.6 + RvNoise(UV * 7) * 0.4 - 0.5) * 1.3)), fine); /* Rows of plants, as in M_Land. */
col *= 0.85 + 0.3 * lerp(0.5, RvNoise(P * 3.1), saturate(0.4 / max(fwidth(P.x) + fwidth(P.y), 1e-3)));
Rough = lerp(0.93, 0.62, White);
return lerp(col, float3(0.72, 0.76, 0.82), White);
)"), CMOT_Float3, {{"WP", K.Add<UMaterialExpressionWorldPosition>()}, {"RGB", V}, {"UV", K.Add<UMaterialExpressionTextureCoordinate>()}, {"White", K.Weather(false)}}, {{"Rough", CMOT_Float1}});
		auto* E = K.M->GetEditorOnlyData();
		Connect(E->BaseColor, C, 0);
		Connect(E->Roughness, C, 1);
		K.PullForward();
		K.Finish(false, false);
	}
	/* Blades of grass and small plants. The red of a point is how high it is on a blade; U = 2 a blade, U = 3 a flower, a stone or dry grass with its own colour; V is the height above the ground in metres.
	 * M_GrassWind is the same and moves. Moving costs time on the graphics card, so the game gives it only to the squares of grass around the camera: see ARvWorld::BlowGrass. */
	for (const bool bWind : {false, true})
	{
		FMaterialMaker K(bWind ? TEXT("M_GrassWind") : TEXT("M_Grass"));
		auto* V = K.Add<UMaterialExpressionVertexColor>();
		auto* C = K.Code(TEXT(R"(
float2 P = RvD(WP).xy * 0.01; float dist = length(RvD(Cam) - RvD(WP)) * 0.01;
Rough = max(A, 0.08);
if (UV.x > 2.5) return lerp(pow(max(RGB, 0), 2.2) * lerp(0.85, 1.15, Random), float3(0.70, 0.74, 0.80), White * 0.8);
float tip = RGB.r;
float3 m = RvMeadow(P, dist, 0, World, Grass);
m = m * lerp(0.50, 1.62, tip) * lerp(0.86, 1.16, Random) + tip * tip * float3(0.020, 0.016, 0.0);
/* Under snow only the tips still show, and from far away it is all white. */
return lerp(m, float3(0.70, 0.74, 0.80), saturate(White * (1.25 - 0.75 * tip * saturate(1 - dist / 60))));
)"), CMOT_Float3, {{"WP", K.Add<UMaterialExpressionWorldPosition>()}, {"Cam", K.Add<UMaterialExpressionCameraPositionWS>()}, {"RGB", nullptr}, {"A", nullptr}, {"Random", K.Add<UMaterialExpressionPerInstanceRandom>()}, {"UV", K.Add<UMaterialExpressionTextureCoordinate>()}, {"White", K.Weather(false)}, {"World", K.Sky(TEXT("World"))}, {"Grass", K.Sky(TEXT("Grass"))}}, {{"Rough", CMOT_Float1}});
		Connect(C->Inputs[2].Input, V, 0);
		Connect(C->Inputs[3].Input, V, 4);
		auto* E = K.M->GetEditorOnlyData();
		Connect(E->BaseColor, C, 0);
		Connect(E->Roughness, C, 1);
		if (bWind)
		{
			auto* Rel = K.Add<UMaterialExpressionWorldPosition>();
			Rel->WorldPositionShaderOffset = WPT_CameraRelativeNoOffsets;
			auto* At = K.Add<UMaterialExpressionWorldPosition>();
			At->WorldPositionShaderOffset = WPT_ExcludeAllShaderOffsets;
			/* Gusts run over the land with the wind, and each blade trembles a little by itself. The foot stays where it is, and beyond 46 m nothing moves, so nobody sees where M_Grass takes over. */
			E->WorldPositionOffset.Expression = K.Code(TEXT(R"(
float h = UV.y, fade = saturate((46 - length(RvD(Rel)) * 0.01) / 14);
if (h <= 0 || fade <= 0) return 0;
float2 p = RvD(WP).xy * 0.01, wind = float2(WindX, WindY);
float gust = RvNoise((p - float2(DriftX, DriftY)) / 6);
float shake = sin(Clock * 5.1 + dot(p, float2(9, 7))) * 0.6 + sin(Clock * 7.9 + dot(p, float2(-6, 11))) * 0.4;
float2 lean = wind * (0.15 + 0.85 * gust + 0.12 * shake) + float2(-wind.y, wind.x) * shake * (0.10 + 0.20 * gust);
float2 off = lean * (0.7 * h * h / (h + 0.15));
return float3(off, -dot(off, off) / (2 * max(h, 0.05))) * 100 * fade;
)"), CMOT_Float3, {{"Rel", Rel}, {"WP", At}, {"UV", K.Add<UMaterialExpressionTextureCoordinate>()}, {"Clock", K.Add<UMaterialExpressionTime>()}, {"WindX", K.Sky(TEXT("WindX"))}, {"WindY", K.Sky(TEXT("WindY"))}, {"DriftX", K.Sky(TEXT("DriftX"))}, {"DriftY", K.Sky(TEXT("DriftY"))}});
		}
		K.M->SetUsageByFlag(MATUSAGE_Voxels, true); // For grass from far away.
		K.Finish(true, true);
	}
	{
		/* The worn strip beside a track or a road: grit and earth that get thinner, so that the grass has no straight edge. U goes from 0 at the line to 1 where it ends. Red: 1 beside a track. */
		FMaterialMaker K(TEXT("M_Verge"));
		K.M->BlendMode = BLEND_Masked;
		auto* V = K.Add<UMaterialExpressionVertexColor>();
		auto* C = K.Code(TEXT(R"(
float2 P = RvD(WP).xy * 0.01; float dist = length(RvD(Cam) - RvD(WP)) * 0.01;
float track = step(0.5, RGB.r);
float n = RvFbm(P / 1.6 + 9) * 0.6 + RvNoise(P * 2.7) * 0.4;
float edge = UV.x + (n - 0.5) * 0.95;
float cover = saturate(1.12 - edge * 1.25) * saturate(1 - dist / 520);
/* Grains of 3 cm near the camera, a soft cloud further away. */
float sharp = saturate(0.035 / max(fwidth(P.x) + fwidth(P.y), 1e-4));
float grain = lerp(0.5, RvHash(P * 33), sharp);
Mask = cover * cover - grain * 0.92 + 0.02;
float stones = lerp(0.5, RvHash(P * 14) * 0.6 + RvNoise(P * 9) * 0.4, saturate(sharp * 3));
float3 gravel = lerp(float3(0.050, 0.046, 0.043), float3(0.170, 0.156, 0.140), stones);
float3 earth = lerp(float3(0.085, 0.060, 0.036), float3(0.120, 0.090, 0.055), track > 0.5 ? 0.0 : 0.6) * (0.72 + 0.56 * RvNoise(P * 2.3));
float3 col = lerp(earth, gravel, track * saturate(1.3 - edge * 2.4) + (1 - track) * 0.25 * step(0.8, stones));
col = lerp(col, RvMeadow(P, dist, 1, World, Grass) * 0.8, saturate(edge * 0.9 - 0.25) * 0.6);
Rough = 0.95;
return lerp(col, float3(0.72, 0.76, 0.82), White);
)"), CMOT_Float3, {{"WP", K.Add<UMaterialExpressionWorldPosition>()}, {"Cam", K.Add<UMaterialExpressionCameraPositionWS>()}, {"RGB", V}, {"UV", K.Add<UMaterialExpressionTextureCoordinate>()}, {"White", K.Weather(false)}, {"World", K.Sky(TEXT("World"))}, {"Grass", K.Sky(TEXT("Grass"))}}, {{"Rough", CMOT_Float1}, {"Mask", CMOT_Float1}});
		auto* E = K.M->GetEditorOnlyData();
		Connect(E->BaseColor, C, 0);
		Connect(E->Roughness, C, 1);
		Connect(E->OpacityMask, C, 2);
		K.M->OpacityMaskClipValue = 0.0f;
		K.PullForward();
		K.Finish(false, false);
	}
	{
		/* Ditches beside tracks and roads: grass on two low banks, and mud or still water between them. U goes from -1 to 1 across, V in metres along. Red is how wet it is, alpha how much of it is there. See BuildDitch in Art. */
		FMaterialMaker K(TEXT("M_Ditch"));
		K.M->BlendMode = BLEND_Masked;
		auto* V = K.Add<UMaterialExpressionVertexColor>();
		auto* Join = K.Code(TEXT("return float4(RGB, A);"), CMOT_Float4, {{"RGB", nullptr}, {"A", nullptr}});
		Connect(Join->Inputs[0].Input, V, 0);
		Connect(Join->Inputs[1].Input, V, 4);
		auto* C = K.Code(TEXT(R"(
float2 P = RvD(WP).xy * 0.01; float dist = length(RvD(Cam) - RvD(WP)) * 0.01;
float n = RvFbm(P / 1.3 + 5) * 0.6 + RvNoise(P * 3.1) * 0.4, side = abs(UV.x);
float sharp = saturate(0.035 / max(fwidth(P.x) + fwidth(P.y), 1e-4));
float grain = lerp(0.5, RvHash(P * 33), sharp);
/* The banks end in the grass without a straight line. */
Mask = saturate(1.60 - side * 1.35 + (n - 0.5) * 0.8) * saturate(VC.a * 1.6) - grain * 0.55 - 0.02;
float low = saturate((0.52 - side + (n - 0.5) * 0.18) / 0.30);
float water = saturate((0.12 + 0.24 * VC.r - side + (n - 0.5) * 0.10) / 0.05) * saturate(VC.r * 3 - 0.3);
float3 grass = RvMeadow(P, dist, 1, World, Grass) * lerp(1.0, 0.80, low);
float3 mud = lerp(float3(0.060, 0.046, 0.030), grass * 0.55, saturate(n * 1.3 - VC.r * 0.5)) * (0.75 + 0.5 * RvNoise(P * 5));
float3 col = lerp(grass, mud, low * low * 0.85);
/* A little duckweed on the water. */
float3 pool = lerp(float3(0.014, 0.018, 0.016), float3(0.060, 0.098, 0.026), smoothstep(0.62, 0.70, RvNoise(P * 1.7 + 30)) * (1 - White));
col = lerp(col, pool, water);
Rough = lerp(lerp(0.95, 0.70, low * VC.r), lerp(lerp(0.10, 0.55, saturate(dist / 160 - 0.25)), 0.55, White), water); /* From further away it would mirror the sky as a row of white planks. */
return lerp(col, float3(0.72, 0.76, 0.82) * (1 - 0.18 * water), White);
)"), CMOT_Float3, {{"WP", K.Add<UMaterialExpressionWorldPosition>()}, {"Cam", K.Add<UMaterialExpressionCameraPositionWS>()}, {"VC", Join}, {"UV", K.Add<UMaterialExpressionTextureCoordinate>()}, {"White", K.Weather(false)}, {"World", K.Sky(TEXT("World"))}, {"Grass", K.Sky(TEXT("Grass"))}}, {{"Rough", CMOT_Float1}, {"Mask", CMOT_Float1}});
		auto* E = K.M->GetEditorOnlyData();
		Connect(E->BaseColor, C, 0);
		Connect(E->Roughness, C, 1);
		Connect(E->OpacityMask, C, 2);
		K.M->OpacityMaskClipValue = 0.0f;
		K.PullForward();
		K.Finish(false, false);
	}
	Ground(TEXT("M_Rail"), TEXT("float top = step(0.5, UV.x); Rough = lerp(0.7, 0.24, top); Metal = lerp(0.2, 1, top); return lerp(float3(0.16, 0.085, 0.05), float3(0.55, 0.54, 0.52), top);"));
	/* Four times: solid, one that can be looked through, one with a picture on it for models of add-ons, and one for soft people. The game uses the last two only where they are needed. Each material more makes the first start of a new player longer. */
	for (const int32 Sort : {0, 1, 2, 3})
	{
		const bool bGlass = Sort == 1, bOwn = Sort == 2, bSoft = Sort == 3;
		/* For the pieces of Art. U = 1 takes the paint of the instance, U = 2 the second colour of a company, U = -1 is a lamp and U = -2 a window, for the night. V = 1 is metal and V = -1 a leaf. From far away these numbers get mixed, so what lies between must make sense. */
		FMaterialMaker K(bGlass ? TEXT("M_ArtGlass") : bOwn ? TEXT("M_ArtOwn") : bSoft ? TEXT("M_ArtSoft") : TEXT("M_Art"));
		/* 1 for people, animals and goods, which keep no snow: ARvWorld::AddInstances. */
		auto* Bare = K.Add<UMaterialExpressionScalarParameter>();
		Bare->ParameterName = TEXT("Bare");
		Bare->bUseCustomPrimitiveData = true;
		Bare->PrimitiveDataIndex = 0;
		auto* V = K.Add<UMaterialExpressionVertexColor>();
		auto* Paint = K.Add<UMaterialExpressionPerInstanceCustomData3Vector>();
		Paint->ConstDefaultValue = FLinearColor::White;
		/* To which kind of things it belongs, and how worn a building is: FBuilder::Add. */
		auto* Kind = K.Add<UMaterialExpressionPerInstanceCustomData>();
		Kind->DataIndex = 3;
		Kind->ConstDefaultValue = 0; // Plants have no numbers of their own: they are trees.
		UMaterialExpression* Normal = K.Add<UMaterialExpressionVertexNormalWS>();
		if (bSoft)
		{
			/* Each corner follows one to three bones. Their frames stand in T_People, and which ones, in the three last numbers of the instance: SoftNumbers in Art/src/soft.cpp. */
			auto Uv = [&](int32 i) { auto* T = K.Add<UMaterialExpressionTextureCoordinate>(); T->CoordinateIndex = i; return T; };
			auto* Table = K.Add<UMaterialExpressionTextureObject>();
			Table->Texture = PeopleMap();
			Table->SamplerType = SAMPLERTYPE_LinearColor;
			auto* Motion = K.Add<UMaterialExpressionPerInstanceCustomData3Vector>();
			Motion->DataIndex = 3;
			Motion->ConstDefaultValue = FLinearColor::Black;
			/* In the piece itself, so that a place far from the middle of the map makes nothing coarse. */
			auto* Rest = K.Add<UMaterialExpressionLocalPosition>();
			Rest->IncludedOffsets = EPositionIncludedOffsets::ExcludeOffsets;
			auto* Inward = K.Add<UMaterialExpressionTransform>();
			Inward->TransformSourceType = TRANSFORMSOURCE_World;
			Inward->TransformType = TRANSFORM_Instance;
			Inward->Input.Expression = Normal;
			/* The engine asks twice: where a corner is, and where it was in the frame before. */
			auto* Back = K.Add<UMaterialExpressionPreviousFrameSwitch>();
			Back->CurrentFrame.Expression = K.Code(TEXT("return 0;"), CMOT_Float1, {});
			Back->PreviousFrame.Expression = K.Code(TEXT("return 1;"), CMOT_Float1, {});
			auto* Bent = K.Code(TEXT(R"(
float3 p = Rest * 0.01; /* Metres. */
float bone[3] = {BonesA.x, BonesA.y, BonesB.x}, weight[3] = {BonesB.y, BonesC.x, 1 - BonesB.y - BonesC.x};
float much = floor(Motion.z) / 255, passed = frac(Motion.z) * 8 * Back;
float4 a = 0, b = 0, c = 0;
for (int clip = 0; clip < 2; clip++)
{
	float all = clip ? 1 - much : much, row = clip ? Motion.y : Motion.x;
	[branch] if (all > 0)
	{
		float start = floor(row / 32) * 32, at = row - start - (clip ? 0 : passed); at -= 32 * floor(at / 32);
		for (int next = 0; next < 2; next++)
		{
			int y = int(start) + (int(at) + next) % 32;
			float part = all * (next ? frac(at) : 1 - frac(at));
			for (int i = 0; i < 3; i++) if (weight[i] > 0.001)
			{
				int x = int(bone[i] + 0.5) * 3; float w = part * weight[i];
				a += w * Map.Load(int3(x, y, 0)); b += w * Map.Load(int3(x + 1, y, 0)); c += w * Map.Load(int3(x + 2, y, 0));
			}
		}
	}
}
Turned = normalize(Inward) + float3(dot(a.xyz, normalize(Inward)), dot(b.xyz, normalize(Inward)), dot(c.xyz, normalize(Inward)));
return float3(dot(a, float4(p, 1)), dot(b, float4(p, 1)), dot(c, float4(p, 1))) * 100;
)"), CMOT_Float3, {{"Rest", Rest}, {"Inward", Inward}, {"BonesA", Uv(1)}, {"BonesB", Uv(2)}, {"BonesC", Uv(3)}, {"Motion", Motion}, {"Back", Back}, {"Map", Table}}, {{"Turned", CMOT_Float3}});
			auto Outward = [&](int32 Output) { auto* T = K.Add<UMaterialExpressionTransform>(); T->TransformSourceType = TRANSFORMSOURCE_Instance; T->TransformType = TRANSFORM_World; Connect(T->Input, Bent, Output); return T; };
			auto* E = K.M->GetEditorOnlyData();
			Connect(E->WorldPositionOffset, Outward(0));
			/* The light needs the direction of the bent cloth: worked out for each corner, and mixed between them. */
			auto* Mixed = K.Add<UMaterialExpressionVertexInterpolator>();
			Connect(Mixed->Input, Outward(1));
			Normal = Mixed;
			K.M->bTangentSpaceNormal = false;
			Connect(E->Normal, Normal);
			K.M->MaxWorldPositionOffsetDisplacement = float(rv::art::SOFT_REACH * 100); // Or parts of people vanish at the edge of the screen and behind others.
		}
		UMaterialExpression* Cover;
		if (bOwn)
		{
			auto* T = K.Add<UMaterialExpressionTextureSampleParameter2D>();
			T->ParameterName = TEXT("Cover");
			T->Texture = LoadObject<UTexture>(nullptr, TEXT("/Engine/EngineResources/WhiteSquareTexture.WhiteSquareTexture"));
			T->AutoSetSampleType();
			auto* Where = K.Add<UMaterialExpressionTextureCoordinate>();
			Where->CoordinateIndex = 1;
			Connect(T->Coordinates, Where);
			Cover = T;
		}
		else Cover = K.Code(TEXT("return float3(1, 1, 1);"), CMOT_Float3, {});
		auto* C = K.Code(TEXT(R"(
float3 col = pow(max(RGB, 0), 2.2) * Cover; /* Bytes hold sRGB. */
/* Trees that change with the year: the sum of SeasonLeaf in Art/src/trees.cpp. What tells their kind is V: -1.125 an oak, and an eighth further for each next one. Each tree has its own days. */
float season = floor(-UV.y * 8 - 7.5);
[branch] if (season > 0.5 && season < 7.5 && Autumn + Bloom > 0.002)
{
	float own = RvNoise(RvD(WP).xy * 0.01 / 6.5) * 0.5, turned = smoothstep(own, own + 0.5, Autumn), fresh = smoothstep(own, own + 0.5, Bloom);
	float shine = dot(col, float3(0.3, 0.6, 0.1));
	float3 gold = season < 1.5 ? float3(0.340, 0.175, 0.038) : season < 2.5 ? float3(0.400, 0.150, 0.030) : season < 3.5 ? float3(0.520, 0.370, 0.042) : season < 4.5 ? float3(0.400, 0.330, 0.060) : season < 5.5 ? float3(0.420, 0.085, 0.026) : season < 6.5 ? float3(0.380, 0.260, 0.045) : float3(0.400, 0.050, 0.024);
	col = lerp(col, gold * (0.45 + 2.6 * shine), saturate(turned * (1.25 + 1.5 * shine) - 0.25));
	col = lerp(col, col * float3(1.14, 1.12, 0.85), fresh);
	if (season > 4.5 && season < 5.5) col = lerp(col, float3(0.74, 0.50, 0.52), saturate(fresh * 1.4 - 0.1) * clamp(shine * 5.5 - 0.25, 0, 0.92));
}
/* Two colours in one number: BothPaints in Art/src/shape.cpp. Without a second one, what takes it stays as it is. */
float3 both = step(2, Tint), times = floor(Tint / 2), root = (times - 1) / 255, second = lerp(1, root * root, both);
Tint = lerp(Tint, Tint - times * 2 - 0.25, both);
col *= lerp(1, lerp(Tint, second, saturate(UV.x - 1)), saturate(UV.x));
col *= lerp(1, lerp(float3(0.78, 0.88, 0.80), float3(1.10, 1.02, 0.92), Random), saturate(-UV.y));
col = lerp(dot(col, float3(0.3, 0.6, 0.1)).xxx, col, 0.84);
Rough = max(A, 0.06);
)") TEXT(R"(
/* Years of weather on the walls of a building, up to 140 m away: FBuilder::Add tells how worn it is, where its foot stands, and whether that is in a village, a town or a city, where all of it is stronger. Not on glass, metal, lamps and leaves. */
int worn = int(Kind + 0.5) / 8;
[branch] if (worn > 0 && UV.x > -0.5 && abs(UV.y) < 0.5)
{
	float away = length(RvD(Cam) - RvD(WP)) * 0.01, near = saturate(2 - away / 70);
	float3 n = normalize(N);
	[branch] if (near > 0 && abs(n.z) < 0.5)
	{
		float3 q = RvD(WP) * 0.01;
		int dust = worn >> 17; bool desert = dust > 2; if (desert) dust -= 3;
		float3 dirt = desert ? float3(0.10, 0.20, 0.36) : float3(1, 1, 1); /* In the desert it is sand: little of it, and yellow. As strong and grey as in the other worlds, white walls looked like old concrete (45). */
		float city = dust * 0.25, wear = lerp((worn & 7) / 7.0, 1, 0.25 * city), up = q.z - (((worn >> 3) & 16383) / 8.0 - 1024), along = dot(q.xy, float2(-n.y, n.x)), painted = saturate(UV.x);
		float2 w = float2(along, q.z);
		float fine = RvNoise(w * 9), coarse = RvNoise(w * float2(1.7, 0.9) + 11);
		float3 clean = col;
		/* Paint that the sun has bleached, in large soft patches, and in old houses a few flakes that are gone. */
		float pale = smoothstep(0.40, 0.75, RvNoise(w * 0.55 + 40) * 0.65 + coarse * 0.35) * wear * painted * near;
		col = lerp(col, lerp(dot(col, float3(0.3, 0.6, 0.1)).xxx, col, 0.62) * 1.12 + 0.02, pale * 0.6);
		float flake = smoothstep(0.72, 0.78, RvNoise(w * 5 + 70) * 0.6 + RvNoise(w * 17) * 0.4) * smoothstep(0.55, 1, wear) * painted * saturate(near * 2 - 1);
		col = lerp(col, float3(0.40, 0.35, 0.28) * (0.8 + 0.4 * fine), flake * 0.35);
		/* Soot and dust in large patches, and thin lines where the rain runs down. */
		col *= 1 - dirt * (0.20 + 0.20 * city) * wear * near * smoothstep(0.35, 0.75, RvNoise(w * float2(0.45, 0.30) + 90)) * (0.7 + 0.6 * fine);
		col *= 1 - dirt * (0.24 + 0.20 * city) * wear * near * smoothstep(0.50 - 0.08 * city, 0.90 - 0.08 * city, RvNoise(float2(along * 5, q.z * 0.35))) * smoothstep(0.3, 0.7, coarse);
		/* The grain of plaster, brick and stone, from close by and not at Low and Medium: two samples side by side look like light on a rough wall. */
		float grit = Grit * city * saturate(2 - away / 20) * saturate(12 / away);
		[branch] if (grit > 0) col *= 1 + grit * (((RvNoise(w * 13) - RvNoise(w * 13 + float2(0.32, 0.36))) * 0.6 + (RvNoise(w * 34) - RvNoise(w * 34 + float2(0.45, 0.50))) * 0.4) * 0.62 + (RvNoise(w * 3.1 + float2(5, 0)) - 0.5) * 0.20);
		/* Dust and splashes at the foot, with an uneven edge, and green where it stays damp. */
		float foot = saturate(1 - max(up, 0) / ((0.22 + 0.75 * RvNoise(float2(along * 1.3, 5)) * (0.5 + 0.5 * wear)) * (1 + 0.4 * city))), damp = smoothstep(0.52, 0.80, RvNoise(float2(along * 0.4, 23)));
		col = lerp(col, desert ? lerp(col * 0.85, float3(0.400, 0.290, 0.170), 0.6) : lerp(col * 0.45, float3(0.150, 0.120, 0.080), 0.5), saturate(foot * near * (0.40 + 0.45 * wear) * (0.65 + 0.7 * fine) * (1 + 1.2 * city)));
		col *= 1 - dirt * 0.5 * min(city * 2.4, 1) * near * foot * foot; // In the sun of noon the brown alone was hardly seen on pale stone.
		col = lerp(col, float3(0.085, 0.115, 0.040), foot * foot * damp * near * wear * (0.35 + 0.5 * fine) * (desert ? 0 : 1));
		/* All of it 1.4 times as strong: the sun of the game is so bright that its film shows half the difference. 1 is as in version 42. */
		col = max(lerp(clean, col, 1.4), clean * (desert ? float3(0.62, 0.49, 0.34) : float3(0.35, 0.35, 0.35)));
		Rough = lerp(Rough, 0.92, near * wear * 0.5);
	}
}
/* From far away a plant is made of small cubes, and the engine keeps the spread of their directions where the roughness was. So plants don't use that. */
Rough = lerp(Rough, lerp(0.88, 0.72, saturate(-UV.y)), step(0.01, -UV.y));
Metal = saturate(UV.y) * step(UV.y, 1.5);
/* Snow lies on what looks up, less on leaves. */
float leaf = saturate(-UV.y), nz = normalize(N).z;
float lying = White * (1 - Bare) * lerp(smoothstep(0.45, 0.8, nz), saturate(0.4 + 0.9 * nz), leaf) * (1 - 0.15 * leaf) * (1 - saturate(-UV.x));
col = lerp(col, float3(0.72, 0.76, 0.82), lying); Rough = lerp(Rough, 0.6, lying);
/* For the night. Lamps go on one after another, and each window has its own people. */
float lamp = saturate(-UV.x) * saturate(2 + UV.x), pane = saturate(-UV.x - 1);
float3 Q = RvD(WP) * 0.01;
Glow = 0;
float marked = saturate(UV.y - 2);
/* Only for lamps, windows and signals, and by day only for signals. */
[branch] if (marked > 0 || (lamp + pane > 0 && Lamps + Windows > 0))
{
float own_window = frac(-UV.x) * pane; /* The panes of one window have one number (ShapeOf): it is lit as a whole. Older pieces and far shapes have none, and there it goes by place. */
float who = own_window > 0.02 ? RvHash(float2(floor(own_window * 128 + 0.5), Random * 91 + 3)) : RvHash(floor(Q.xy / 1.9) + floor(Q.z / 2.7) * 17 + Random * 91);
float3 own = pow(max(RGB, 0), 2.2);
float high = max(own.r, max(own.g, own.b)), low = min(own.r, min(own.g, own.b));
float coloured = step(low * 6, high); /* Red, green and blue lamps keep their colour. */
float always = step(0.001, Lamps);
Glow = lamp * LampGlow * lerp(step(Random * 0.98 + 0.01, Lamps) * float3(1, 0.80, 0.52), always * own / max(high, 0.01), coloured);
Glow += marked * saturate(UV.x) * max(always, 0.4) * LampGlow * own * Tint; /* Signals: also by day. A lens that is off has a dark tint. */
Glow += pane * step(who * 0.98 + 0.01, lerp(Windows, 0.9 * always, marked)) * WindowGlow * lerp(float3(1, 0.66, 0.30), float3(1, 0.84, 0.60), RvHash(float2(who * 57, Random * 13))) * lerp(0.55, 1.15, RvHash(float2(who * 31, Random * 7)));
}
return col;
)"), CMOT_Float3, {{"RGB", nullptr}, {"A", nullptr}, {"Tint", Paint}, {"Random", K.Add<UMaterialExpressionPerInstanceRandom>()}, {"UV", K.Add<UMaterialExpressionTextureCoordinate>()}, {"N", Normal}, {"WP", K.Add<UMaterialExpressionWorldPosition>()}, {"Cover", Cover}, {"Kind", bSoft ? static_cast<UMaterialExpression*>(K.Code(TEXT("return 0;"), CMOT_Float1, {})) : Kind}, {"Cam", K.Add<UMaterialExpressionCameraPositionWS>()}, {"Grit", K.Sky(TEXT("Grit"))}, {"Autumn", K.Sky(TEXT("Autumn"))}, {"Bloom", K.Sky(TEXT("Bloom"))}, {"White", K.Weather(false)}, {"Bare", Bare}, {"Lamps", K.Sky(TEXT("Lamps"))}, {"LampGlow", K.Sky(TEXT("LampGlow"))}, {"Windows", K.Sky(TEXT("Windows"))}, {"WindowGlow", K.Sky(TEXT("WindowGlow"))}}, {{"Rough", CMOT_Float1}, {"Metal", CMOT_Float1}, {"Glow", CMOT_Float3}});
		Connect(C->Inputs[0].Input, V, 0);
		Connect(C->Inputs[1].Input, V, 4);
		auto* E = K.M->GetEditorOnlyData();
		Connect(E->BaseColor, C, 0);
		Connect(E->Roughness, C, 1);
		Connect(E->Metallic, C, 2);
		Connect(E->EmissiveColor, C, 3);
		if (bGlass)
		{
			/* What is left of a kind of things, and less around the mouse. Points are left out in a pattern that changes in each frame, so that the smoothing over time makes an even veil of it. */
			K.M->BlendMode = BLEND_Masked;
			K.M->OpacityMaskClipValue = 0.0f;
			auto* Ghost = K.Add<UMaterialExpressionScalarParameter>(); // What is left of a building that is not there yet: RvGhost.cpp. 0: it is there.
			Ghost->ParameterName = TEXT("Ghost");
			Ghost->bUseCustomPrimitiveData = true;
			Ghost->PrimitiveDataIndex = 1;
			/* It has stripes in the pale colour of the line around it, so that nobody takes it for a building that stands there: its own colours stay between them. */
			UMaterialExpressionScalarParameter* Look[4];
			const TCHAR* const Names[] = {TEXT("GhostRed"), TEXT("GhostGreen"), TEXT("GhostBlue"), TEXT("GhostStripe")};
			for (int32 i = 0; i < 4; i++)
			{
				Look[i] = K.Add<UMaterialExpressionScalarParameter>();
				Look[i]->ParameterName = Names[i];
				Look[i]->bUseCustomPrimitiveData = true;
				Look[i]->PrimitiveDataIndex = uint8(2 + i);
			}
			auto* Stripe = K.Code(TEXT(R"(
if (Ghost <= 0) return 0;
float f = frac(dot(RvD(WP), float3(1, 1, 1)) / max(Wide, 1));
return smoothstep(0, 0.08, f) * smoothstep(0.5, 0.42, f);
)"), CMOT_Float1, {{"Ghost", Ghost}, {"Wide", Look[3]}, {"WP", K.Add<UMaterialExpressionWorldPosition>()}});
			auto* Painted = K.Code(TEXT("return Ghost > 0 ? lerp(Col, float3(Red, Green, Blue), 0.10 + 0.50 * Stripe) : Col;"), CMOT_Float3, {{"Col", nullptr}, {"Ghost", Ghost}, {"Red", Look[0]}, {"Green", Look[1]}, {"Blue", Look[2]}, {"Stripe", Stripe}});
			Connect(Painted->Inputs[0].Input, C, 0);
			Connect(E->BaseColor, Painted);
			auto* Mask = K.Code(TEXT(R"(
if (Ghost > 0) return Ghost + 0.06 * Stripe - InterleavedGradientNoise(Parameters.SvPosition.xy, View.StateFrameIndexMod8) - 0.001;
int kind = int(Kind + 0.5) % 8;
float left = kind < 4 ? A[kind] : kind == 4 ? B.x : kind == 5 ? B.y : 1;
float close = Mouse.w > 0 && kind < 3 ? lerp(B.z, 1, saturate(length(RvD(WP).xy - Mouse.xy) / Mouse.w)) : 1;
return min(left, close) - InterleavedGradientNoise(Parameters.SvPosition.xy, View.StateFrameIndexMod8) - 0.001 + step(0.999, min(left, close));
)"), CMOT_Float1, {{"Kind", Kind}, {"WP", K.Add<UMaterialExpressionWorldPosition>()}, {"A", K.Glass(TEXT("ShownA"))}, {"B", K.Glass(TEXT("ShownB"))}, {"Mouse", K.Glass(TEXT("Mouse"))}, {"Ghost", Ghost}, {"Stripe", Stripe}});
			Connect(E->OpacityMask, Mask);
		}
		K.M->SetUsageByFlag(MATUSAGE_Voxels, true); // For crowns from far away.
		K.Finish(true, true);
	}
}

/* ------------------------------------------------------------------- Models */

struct FColour { FVector3f RGB; float Rough = 0.8f; float Kind = 0; float Grain = 0; };

/** A model made of simple parts. Metres. */
struct FShape
{
	struct FTri { FVector3f P[3], N[3]; FColour C; bool bLoose = false; };
	bool bLoose = false; ///< For leaves: they do not share points, so far away they get wider instead of vanishing.
	TArray<FTri> Tris;
	FMatrix44f At = FMatrix44f::Identity;

	void Tri(FVector3f A, FVector3f B, FVector3f C, const FColour& Col) { const FVector3f N = FVector3f::CrossProduct(B - A, C - A).GetSafeNormal(); Tri(A, B, C, N, N, N, Col); }
	/** The points turn from x to y, seen from the side of the normal. */
	void Tri(FVector3f A, FVector3f B, FVector3f C, FVector3f NA, FVector3f NB, FVector3f NC, const FColour& Col)
	{
		auto P = [&](FVector3f V) { return FVector3f(At.TransformPosition(V)); };
		auto N = [&](FVector3f V) { return FVector3f(At.TransformVector(V)).GetSafeNormal(); };
		if ((P(B) - P(A)).Cross(P(C) - P(A)).SizeSquared() < 1e-14f) return;
		Tris.Add({{P(A), P(B), P(C)}, {N(NA), N(NB), N(NC)}, Col, bLoose});
	}
	void Quad(FVector3f A, FVector3f B, FVector3f C, FVector3f D, const FColour& Col) { Tri(A, B, C, Col); Tri(A, C, D, Col); }
	void Box(FVector3f Lo, FVector3f Hi, const FColour& C)
	{
		const FVector3f a(Lo.X, Lo.Y, Lo.Z), b(Hi.X, Lo.Y, Lo.Z), c(Hi.X, Hi.Y, Lo.Z), d(Lo.X, Hi.Y, Lo.Z), e(Lo.X, Lo.Y, Hi.Z), f(Hi.X, Lo.Y, Hi.Z), g(Hi.X, Hi.Y, Hi.Z), h(Lo.X, Hi.Y, Hi.Z);
		Quad(e, f, g, h, C); Quad(d, c, b, a, C); Quad(a, b, f, e, C); Quad(c, d, h, g, C); Quad(b, c, g, f, C); Quad(d, a, e, h, C);
	}
	/** A round bar from A to B. */
	void Bar(FVector3f A, FVector3f B, float RA, float RB, int32 Sides, const FColour& C, bool bCaps = true)
	{
		const FVector3f D = (B - A).GetSafeNormal(), X = FVector3f::CrossProduct(FMath::Abs(D.Z) < 0.9f ? FVector3f(0, 0, 1) : FVector3f(1, 0, 0), D).GetSafeNormal(), Y = FVector3f::CrossProduct(D, X);
		for (int32 i = 0; i < Sides; i++)
		{
			const float a = i * UE_TWO_PI / Sides, b = (i + 1) * UE_TWO_PI / Sides;
			const FVector3f u = X * FMath::Cos(a) + Y * FMath::Sin(a), v = X * FMath::Cos(b) + Y * FMath::Sin(b);
			Tri(A + u * RA, A + v * RA, B + v * RB, u, v, v, C);
			Tri(A + u * RA, B + v * RB, B + u * RB, u, v, u, C);
			if (bCaps) { Tri(B, B + u * RB, B + v * RB, C); Tri(A, A + v * RA, A + u * RA, C); }
		}
	}
	/** A lump of leaves: a dark heart with many small leaves around it. */
	void Crown(FVector3f Middle, FVector3f Size, int32 Leaves, float Leaf, FVector3f Dark, FVector3f Light, FRandomStream& R)
	{
		constexpr int32 U = 14, V = 8;
		auto Point = [&](int32 u, int32 v) {
			const float a = (u % U) * UE_TWO_PI / U, b = v * UE_PI / V;
			const FVector3f D(FMath::Cos(a) * FMath::Sin(b), FMath::Sin(a) * FMath::Sin(b), FMath::Cos(b));
			return D * (0.84f + 0.08f * FMath::Sin(a * 3 + Middle.X * 5) * FMath::Sin(b * 4));
		};
		for (int32 v = 0; v < V; v++) for (int32 u = 0; u < U; u++)
		{
			const FVector3f A = Point(u, v), B = Point(u, v + 1), C = Point(u + 1, v + 1), D = Point(u + 1, v);
			auto P = [&](FVector3f Q) { return Middle + Q * Size; };
			const FColour Col{Dark, 0.9f, 0, -1};
			Tri(P(A), P(B), P(C), A, B, C, Col);
			Tri(P(A), P(C), P(D), A, C, D, Col);
		}
		bLoose = true;
		for (int32 i = 0; i < Leaves; i++)
		{
			const FVector3f D = FVector3f(R.GetUnitVector());
			if (D.Z < -0.75f) continue;
			const FVector3f C = Middle + D * Size * R.FRandRange(0.82f, 1.05f);
			/* Leaves point outwards and a bit down. */
			FVector3f Side = FVector3f(R.GetUnitVector()); Side = (Side - D * D.Dot(Side)).GetSafeNormal();
			const FVector3f N = (D + FVector3f(R.GetUnitVector()) * 0.55f).GetSafeNormal(), Long = (Side - N * N.Dot(Side)).GetSafeNormal(), Wide = FVector3f::CrossProduct(N, Long);
			const float L = Leaf * R.FRandRange(0.7f, 1.3f), W = L * 0.55f;
			const float T = FMath::Clamp(0.42f + 0.38f * D.Z + R.FRandRange(-0.25f, 0.25f), 0.f, 1.f);
			const FColour Col{FMath::Lerp(Dark, Light, T), 0.72f, 0, -1};
			/* Light falls on leaves as on the whole crown. */
			const FVector3f Shine = (D * 0.8f + N * 0.2f).GetSafeNormal();
			const FVector3f a = C - Long * L, b = C - Wide * W, c = C + Long * L, d = C + Wide * W;
			Tri(a, b, c, Shine, Shine, Shine, Col); Tri(a, c, d, Shine, Shine, Shine, Col);
			Tri(c, b, a, Shine, Shine, Shine, Col); Tri(d, c, a, Shine, Shine, Shine, Col);
		}
		bLoose = false;
	}
};

static FColour Paint(float R, float G, float B, float Rough = 0.8f) { return {FVector3f(R, G, B), Rough, 0}; }

static void MakeMesh(const TCHAR* Name, const FShape& Shape, bool bLeaves = false, const TCHAR* Folder = TEXT(""), const TCHAR* Material = TEXT("M_Art"), float Field = 1.5f, bool bClosed = false, const rv::art::SoftBody* Soft = nullptr)
{
	UPackage* Package = CreatePackage(*FString::Printf(TEXT("/Game/Generated/%s%s"), Folder, Name));
	Package->FullyLoad();
	auto* Mesh = NewObject<UStaticMesh>(Package, Name, RF_Public | RF_Standalone);
	Mesh->SetNumSourceModels(1);
	FMeshDescription* D = Mesh->CreateMeshDescription(0);
	FStaticMeshAttributes A(*D);
	A.Register();
	if (Soft) A.GetVertexInstanceUVs().SetNumChannels(4); // The bones of each corner and their weights, for M_ArtSoft.
	const FPolygonGroupID Group = D->CreatePolygonGroup();
	A.GetPolygonGroupMaterialSlotNames()[Group] = TEXT("Model");
	const bool bGrass = FCString::Strncmp(Name, TEXT("SM_Grass"), 8) == 0; // Its V is a height, for the wind: see M_GrassWind.
	TMap<FIntVector, FVertexID> Points;
	for (const auto& T : Shape.Tris)
	{
		FVertexInstanceID V[3];
		/* Unreal wants the points the other way around. */
		constexpr int32 Order[3] = {0, 2, 1};
		for (int32 k = 0; k < 3; k++)
		{
			const FVector3f P = T.P[Order[k]] * 100;
			const FIntVector Key(FMath::RoundToInt(P.X * 20), FMath::RoundToInt(P.Y * 20), FMath::RoundToInt(P.Z * 20));
			const FVertexID* Old = T.bLoose ? nullptr : Points.Find(Key);
			const FVertexID Id = Old ? *Old : D->CreateVertex();
			if (!Old) { A.GetVertexPositions()[Id] = P; if (!T.bLoose) Points.Add(Key, Id); }
			V[k] = D->CreateVertexInstance(Id);
			A.GetVertexInstanceNormals()[V[k]] = T.N[Order[k]];
			A.GetVertexInstanceUVs().Set(V[k], 0, FVector2f(T.C.Kind, bGrass ? FMath::Max(P.Z * 0.01f, 0.f) : bLeaves && T.C.Grain == 0 ? -0.02f : T.C.Grain)); // -0.02: the wood of a plant, see Rough in M_Art.
			if (Soft)
			{
				const rv::art::SoftCorner& S = Soft->corners[&T - Shape.Tris.GetData()][Order[k]];
				A.GetVertexInstanceUVs().Set(V[k], 1, FVector2f(S.bone[0], S.bone[1]));
				A.GetVertexInstanceUVs().Set(V[k], 2, FVector2f(S.bone[2], float(S.weight[0])));
				A.GetVertexInstanceUVs().Set(V[k], 3, FVector2f(float(S.weight[1]), 0));
			}
			/* The engine stores these as sRGB bytes. */
			const FLinearColor Col(T.C.RGB.X, T.C.RGB.Y, T.C.RGB.Z, T.C.Rough);
			A.GetVertexInstanceColors()[V[k]] = FVector4f(Col);
		}
		if (D->GetVertexInstanceVertex(V[0]) == D->GetVertexInstanceVertex(V[1]) || D->GetVertexInstanceVertex(V[1]) == D->GetVertexInstanceVertex(V[2]) || D->GetVertexInstanceVertex(V[0]) == D->GetVertexInstanceVertex(V[2])) continue;
		D->CreateTriangle(Group, {V[0], V[1], V[2]});
	}
	Mesh->SetStaticMaterials({FStaticMaterial(LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Generated/%s.%s"), Material, Material)), TEXT("Model"), TEXT("Model"))});
	FStaticMeshSourceModel& Model = Mesh->GetSourceModel(0);
	Model.BuildSettings.bRecomputeNormals = false;
	Model.BuildSettings.bRecomputeTangents = true;
	Model.BuildSettings.bGenerateLightmapUVs = false;
	Model.BuildSettings.bUseFullPrecisionUVs = false;
	Model.BuildSettings.DistanceFieldResolutionScale = bLeaves ? 0.6f : Field;
	FMeshNaniteSettings Nanite = Mesh->GetNaniteSettings();
	Nanite.bEnabled = FCString::Strcmp(Material, TEXT("M_Smoke")) != 0 && FCString::Strcmp(Material, TEXT("M_Beam")) != 0 && FCString::Strncmp(Material, TEXT("M_Pool"), 6) != 0;
	/* Or crowns get bare from far away. Not for a small closed body (bClosed): at Low, a bush became one dark triangle as large as all its leaves (39). */
	if (bLeaves && !bClosed) Nanite.ShapePreservation = ENaniteShapePreservation::Voxelize;
	Nanite.bLerpUVs = false; // Our coordinates are numbers of a kind of paint, not places on a picture: a mean of two kinds is a third one.
	Mesh->SetNaniteSettings(Nanite);
	Mesh->CommitMeshDescription(0);
	Mesh->Build(true);
	UE_LOG(LogTemp, Display, TEXT("%s: %d triangles"), Name, Shape.Tris.Num());
	Mesh->PostEditChange();
	Save(Mesh);
}

/** Wheels, frame and bogies that the locomotive and the wagons share. x is forward, z = 0 is the top of the rail. */
static void Running(FShape& S, float Length)
{
	const FColour Iron = Paint(0.045f, 0.045f, 0.05f, 0.5f), Steel = Paint(0.42f, 0.41f, 0.40f, 0.3f);
	for (float b : {-4.5f, 4.5f})
	{
		S.Box({b - 1.6f, -0.98f, 0.38f}, {b + 1.6f, -0.86f, 0.72f}, Iron);
		S.Box({b - 1.6f, 0.86f, 0.38f}, {b + 1.6f, 0.98f, 0.72f}, Iron);
		S.Box({b - 0.3f, -0.98f, 0.5f}, {b + 0.3f, 0.98f, 0.95f}, Iron);
		for (float a : {-1.0f, 1.0f})
		{
			S.Bar({b + a, -0.8f, 0.45f}, {b + a, 0.8f, 0.45f}, 0.07f, 0.07f, 10, Steel);
			for (float y : {-0.75f, 0.75f})
			{
				const float k = y > 0 ? 1.f : -1.f;
				S.Bar({b + a, y - 0.06f, 0.45f}, {b + a, y + 0.06f, 0.45f}, 0.45f, 0.45f, 28, Steel);
				S.Bar({b + a, y - k * 0.09f, 0.45f}, {b + a, y - k * 0.05f, 0.45f}, 0.49f, 0.49f, 28, Steel);
				S.Bar({b + a, y + k * 0.05f, 0.45f}, {b + a, y + k * 0.075f, 0.45f}, 0.34f, 0.3f, 20, Iron);
			}
		}
	}
	S.Box({-Length / 2, -1.25f, 0.95f}, {Length / 2, 1.25f, 1.18f}, Iron);
	for (float x : {-Length / 2, Length / 2})
	{
		const float k = x > 0 ? 1.f : -1.f;
		for (float y : {-0.85f, 0.85f}) { S.Bar({x, y, 1.05f}, {x + k * 0.38f, y, 1.05f}, 0.09f, 0.09f, 10, Steel); S.Bar({x + k * 0.38f, y, 1.05f}, {x + k * 0.44f, y, 1.05f}, 0.24f, 0.24f, 16, Steel); }
		S.Box({FMath::Min(x, x + k * 0.6f), -0.09f, 0.95f}, {FMath::Max(x, x + k * 0.6f), 0.09f, 1.1f}, Iron);
	}
}

static void MakeModels()
{
	{
		FRandomStream R(1);
		FShape T;
		const FColour Bark = Paint(0.105f, 0.066f, 0.038f, 0.95f);
		T.Bar({0, 0, -0.6f}, {0.1f, 0, 3.6f}, 0.34f, 0.2f, 9, Bark);
		const FVector3f Dark(0.032f, 0.075f, 0.012f), Light(0.17f, 0.27f, 0.045f);
		const FVector3f Lumps[] = {{0, 0, 5.6f}, {1.5f, 0.5f, 4.7f}, {-1.4f, 0.8f, 4.9f}, {0.2f, -1.6f, 4.6f}, {-0.5f, 1.4f, 6.2f}, {0.7f, -0.6f, 6.9f}};
		for (FVector3f L : Lumps) { T.Bar({0.1f, 0, 2.6f}, L, 0.14f, 0.05f, 5, Bark, false); T.Crown(L, FVector3f(1.75f, 1.75f, 1.45f), 420, 0.2f, Dark, Light, R); }
		MakeMesh(TEXT("SM_TreeRound"), T, true);
	}
	{
		FRandomStream R(2);
		FShape T;
		T.Bar({0, 0, -0.6f}, {0, 0, 7}, 0.27f, 0.12f, 9, Paint(0.33f, 0.30f, 0.25f, 0.9f));
		for (int32 i = 0; i < 6; i++)
		{
			const float a = i * 2.4f, r = i == 5 ? 0 : 0.55f, z = 3.4f + i * 1.25f;
			T.Crown({FMath::Cos(a) * r, FMath::Sin(a) * r, z}, FVector3f(1.5f - i * 0.12f, 1.5f - i * 0.12f, 1.35f), 340, 0.17f, FVector3f(0.05f, 0.095f, 0.014f), FVector3f(0.25f, 0.31f, 0.055f), R);
		}
		MakeMesh(TEXT("SM_TreeTall"), T, true);
	}
	{
		FRandomStream R(3);
		FShape T;
		T.Bar({0, 0, -0.6f}, {0, 0, 9.6f}, 0.25f, 0.03f, 8, Paint(0.10f, 0.058f, 0.034f, 0.95f));
		/* Branches that hang down, in rings. */
		T.bLoose = true;
		for (int32 Ring = 0; Ring < 17; Ring++)
		{
			const float f = Ring / 16.f, z = 1.5f + f * 7.9f, Long = 2.35f * (1 - f) + 0.22f;
			const int32 Count = 13 - int32(f * 6);
			for (int32 i = 0; i < Count; i++)
			{
				const float a = (i + R.FRandRange(-0.2f, 0.2f)) * UE_TWO_PI / Count + Ring * 0.7f;
				const FVector3f D(FMath::Cos(a), FMath::Sin(a), 0), Side(-D.Y, D.X, 0), From(0, 0, z + 0.25f);
				for (int32 k = 0; k < 7; k++)
				{
					const float t0 = 0.12f + k * 0.126f, t1 = t0 + 0.2f, w = 0.34f * Long * (1 - t0) * 0.6f + 0.1f;
					auto P = [&](float t, float s) { return From + D * (t * Long) + Side * s - FVector3f(0, 0, 0.42f * t * t * Long + FMath::Abs(s) * 0.35f); };
					const FColour C{FMath::Lerp(FVector3f(0.018f, 0.050f, 0.020f), FVector3f(0.062f, 0.125f, 0.042f), FMath::Clamp(t0 * 0.8f + R.FRandRange(-0.1f, 0.25f), 0.f, 1.f)), 0.8f, 0, -1};
					const FVector3f N = (D * 0.7f + FVector3f(0, 0, 0.75f)).GetSafeNormal();
					for (int32 s = -1; s <= 1; s += 2)
					{
						const FVector3f A = P(t0, 0), B = P(t0 + 0.05f, s * w), E = P(t1, 0);
						T.Tri(A, B, E, N, N, N, C); T.Tri(E, B, A, N, N, N, C);
					}
				}
			}
		}
		MakeMesh(TEXT("SM_TreePine"), T, true);
	}
	{
		FRandomStream R(4);
		FShape T;
		T.Crown({0, 0, 0.55f}, {0.95f, 0.85f, 0.75f}, 300, 0.11f, {0.035f, 0.075f, 0.014f}, {0.15f, 0.23f, 0.04f}, R);
		T.Crown({0.75f, 0.35f, 0.4f}, {0.65f, 0.65f, 0.55f}, 180, 0.11f, {0.035f, 0.075f, 0.014f}, {0.17f, 0.25f, 0.045f}, R);
		MakeMesh(TEXT("SM_Bush"), T, true);
	}
	{
		/* Patches of 2 m with blades of grass and small plants. Their red says how high a point is on its blade. */
		auto Blades = [](FShape& T, FRandomStream& R, int32 Count, float Reach, float LowHigh, float TopHigh, float LowWide, float TopWide, const FVector3f* Straw) {
			for (int32 i = 0; i < Count; i++)
			{
				const float a = R.FRandRange(0, UE_TWO_PI), High = R.FRandRange(LowHigh, TopHigh), Lean = High * R.FRandRange(0.15f, 0.75f), w = R.FRandRange(LowWide, TopWide) / 2;
				/* More of them in the middle, so that patches have no square edge. */
				const float Far = Reach * FMath::Sqrt(R.FRand()) , b = R.FRandRange(0, UE_TWO_PI);
				const FVector3f P(FMath::Cos(b) * Far, FMath::Sin(b) * Far, -0.05f), D(FMath::Cos(a), FMath::Sin(a), 0), S(-D.Y * w, D.X * w, 0);
				const FVector3f M = P + D * Lean * 0.3f + FVector3f(0, 0, High * 0.55f + 0.05f), Top = P + D * Lean + FVector3f(0, 0, High + 0.05f), N(0, 0, 1);
				const float Shade = R.FRandRange(-0.12f, 0.12f);
				auto Ink = [&](float Up) { return Straw ? FColour{*Straw * (0.75f + 0.5f * Up), 0.85f, 3} : FColour{FVector3f(FMath::Clamp(Up + Shade, 0.f, 1.f), 0, 0), 0.8f, 2}; };
				for (int32 k = 0; k < 2; k++)
				{
					const FVector3f s = k ? S * -1.f : S;
					T.Tri(P - s, P + s, M + s * 0.7f, N, N, N, Ink(0.12f)); T.Tri(P - s, M + s * 0.7f, M - s * 0.7f, N, N, N, Ink(0.4f)); T.Tri(M - s * 0.7f, M + s * 0.7f, Top, N, N, N, Ink(0.9f));
				}
			}
		};
		/* A stem with a head of four small petals that lie almost flat. */
		auto Flower = [](FShape& T, FRandomStream& R, float Reach, float High, float Size, FVector3f Petal, FVector3f Heart) {
			const float Far = Reach * FMath::Sqrt(R.FRand()), b = R.FRandRange(0, UE_TWO_PI), Turn = R.FRandRange(0, UE_HALF_PI);
			const FVector3f P(FMath::Cos(b) * Far, FMath::Sin(b) * Far, -0.03f), Top = P + FVector3f(R.FRandRange(-0.03f, 0.03f), R.FRandRange(-0.03f, 0.03f), High), N(0, 0, 1);
			const FColour Stem{FVector3f(0.07f, 0.12f, 0.03f), 0.8f, 3}, Leaf{Petal, 0.6f, 3}, Middle{Heart, 0.6f, 3};
			for (int32 k = 0; k < 2; k++) { const FVector3f s(k ? 0.004f : -0.004f, 0, 0); T.Tri(P - s, P + s, Top, N, N, N, Stem); }
			for (int32 k = 0; k < 4; k++)
			{
				const float a = Turn + k * UE_HALF_PI;
				const FVector3f D(FMath::Cos(a), FMath::Sin(a), 0), S(-D.Y, D.X, 0), Tip = Top + D * Size + FVector3f(0, 0, Size * 0.25f);
				T.Tri(Top, Top + (D + S * 0.55f) * Size * 0.6f, Tip, N, N, N, Leaf); T.Tri(Top, Tip, Top + (D - S * 0.55f) * Size * 0.6f, N, N, N, Leaf);
				T.Tri(Top, Tip, Top + (D + S * 0.55f) * Size * 0.6f, N, N, N, Leaf); T.Tri(Top, Top + (D - S * 0.55f) * Size * 0.6f, Tip, N, N, N, Leaf);
			}
			const float h = Size * 0.3f;
			const FVector3f C = Top + FVector3f(0, 0, Size * 0.2f);
			T.Tri(C + FVector3f(-h, -h, 0), C + FVector3f(h, -h, 0), C + FVector3f(0, h, 0), N, N, N, Middle); T.Tri(C + FVector3f(-h, -h, 0), C + FVector3f(0, h, 0), C + FVector3f(h, -h, 0), N, N, N, Middle);
		};
		const FVector3f Straw(0.26f, 0.22f, 0.095f), Seed(0.27f, 0.25f, 0.10f);
		{
			FRandomStream R(5);
			FShape T;
			T.bLoose = true;
			Blades(T, R, 330, 1.25f, 0.07f, 0.24f, 0.022f, 0.045f, nullptr);
			MakeMesh(TEXT("SM_Grass"), T, false, TEXT(""), TEXT("M_Grass"));
		}
		{
			/* Long grass with ears. */
			FRandomStream R(51);
			FShape T;
			T.bLoose = true;
			Blades(T, R, 200, 1.25f, 0.08f, 0.22f, 0.022f, 0.04f, nullptr);
			Blades(T, R, 190, 1.15f, 0.26f, 0.58f, 0.016f, 0.03f, nullptr);
			Blades(T, R, 12, 1.1f, 0.40f, 0.62f, 0.012f, 0.02f, &Seed);
			MakeMesh(TEXT("SM_GrassTall"), T, false, TEXT(""), TEXT("M_Grass"));
		}
		{
			/* Daisies and buttercups. */
			FRandomStream R(52);
			FShape T;
			T.bLoose = true;
			Blades(T, R, 280, 1.25f, 0.07f, 0.22f, 0.022f, 0.045f, nullptr);
			for (int32 i = 0; i < 11; i++) Flower(T, R, 1.1f, R.FRandRange(0.12f, 0.24f), 0.035f, {0.92f, 0.92f, 0.88f}, {0.90f, 0.66f, 0.08f});
			for (int32 i = 0; i < 7; i++) Flower(T, R, 1.1f, R.FRandRange(0.14f, 0.28f), 0.028f, {0.93f, 0.74f, 0.07f}, {0.80f, 0.52f, 0.05f});
			MakeMesh(TEXT("SM_GrassFlowers"), T, false, TEXT(""), TEXT("M_Grass"));
		}
		{
			/* Poppies and cornflowers in long grass. */
			FRandomStream R(53);
			FShape T;
			T.bLoose = true;
			Blades(T, R, 240, 1.25f, 0.08f, 0.26f, 0.022f, 0.04f, nullptr);
			Blades(T, R, 60, 1.1f, 0.25f, 0.45f, 0.016f, 0.028f, nullptr);
			for (int32 i = 0; i < 6; i++) Flower(T, R, 1.0f, R.FRandRange(0.28f, 0.46f), 0.05f, {0.80f, 0.10f, 0.06f}, {0.05f, 0.04f, 0.04f});
			for (int32 i = 0; i < 5; i++) Flower(T, R, 1.0f, R.FRandRange(0.24f, 0.40f), 0.035f, {0.22f, 0.32f, 0.80f}, {0.14f, 0.16f, 0.45f});
			MakeMesh(TEXT("SM_GrassPoppies"), T, false, TEXT(""), TEXT("M_Grass"));
		}
		{
			/* What grows beside a track or a road: thin dry grass, weeds and a few stones. It is only 1.3 m wide. */
			FRandomStream R(54);
			FShape T;
			T.bLoose = true;
			Blades(T, R, 70, 0.65f, 0.05f, 0.16f, 0.02f, 0.04f, nullptr);
			Blades(T, R, 46, 0.6f, 0.10f, 0.34f, 0.014f, 0.026f, &Straw);
			T.bLoose = false;
			for (int32 i = 0; i < 9; i++)
			{
				const float a = R.FRandRange(0, UE_TWO_PI), Far = 0.6f * FMath::Sqrt(R.FRand()), s = R.FRandRange(0.02f, 0.05f), g = R.FRandRange(0.07f, 0.19f);
				const FVector3f P(FMath::Cos(a) * Far, FMath::Sin(a) * Far, -0.01f);
				T.Box(P - FVector3f(s, s * 0.8f, 0.02f), P + FVector3f(s, s * 0.8f, s * 0.7f), FColour{FVector3f(g, g * 0.93f, g * 0.84f), 0.9f, 3});
			}
			MakeMesh(TEXT("SM_GrassVerge"), T, false, TEXT(""), TEXT("M_Grass"));
		}
	}
	{
		FShape S;
		Running(S, 14);
		const FColour Green = Paint(0.028f, 0.12f, 0.085f, 0.3f), Cream = Paint(0.72f, 0.62f, 0.42f, 0.35f), Roof = Paint(0.10f, 0.10f, 0.105f, 0.5f), Glass = Paint(0.02f, 0.03f, 0.04f, 0.08f), Red = Paint(0.5f, 0.05f, 0.03f, 0.4f), Lamp = Paint(0.9f, 0.85f, 0.7f, 0.1f);
		S.Box({-6.9f, -1.38f, 1.18f}, {6.9f, 1.38f, 1.42f}, Red);
		S.Box({-6.2f, -1.02f, 1.42f}, {2.4f, 1.02f, 3.0f}, Green);
		S.Box({-6.22f, -1.04f, 1.95f}, {2.4f, 1.04f, 2.12f}, Cream);
		S.Bar({-6.15f, 0, 2.95f}, {2.4f, 0, 2.95f}, 0.98f, 0.98f, 28, Green);
		for (int32 i = 0; i < 9; i++) S.Box({-5.6f + i * 0.62f, -1.05f, 2.25f}, {-5.22f + i * 0.62f, 1.05f, 2.85f}, Roof);
		for (float x : {-4.6f, -2.4f}) { S.Bar({x, 0, 3.8f}, {x, 0, 4.02f}, 0.48f, 0.48f, 20, Roof); S.Bar({x, 0, 4.02f}, {x, 0, 4.06f}, 0.4f, 0.4f, 20, Paint(0.25f, 0.25f, 0.25f, 0.4f)); }
		S.Box({0.7f, -0.2f, 3.85f}, {1.2f, 0.2f, 4.22f}, Roof);
		/* The cab, with a sloping nose. */
		S.Box({2.4f, -1.38f, 1.42f}, {5.5f, 1.38f, 2.55f}, Green);
		S.Box({2.4f, -1.4f, 1.95f}, {5.52f, 1.4f, 2.12f}, Cream);
		S.Box({2.5f, -1.3f, 2.55f}, {5.3f, 1.3f, 3.6f}, Cream);
		S.Box({2.7f, -1.33f, 2.72f}, {3.75f, 1.33f, 3.42f}, Glass);
		S.Box({3.95f, -1.33f, 2.72f}, {5.0f, 1.33f, 3.42f}, Glass);
		S.Box({5.28f, -1.12f, 2.72f}, {5.34f, -0.08f, 3.42f}, Glass);
		S.Box({5.28f, 0.08f, 2.72f}, {5.34f, 1.12f, 3.42f}, Glass);
		S.Box({2.25f, -1.5f, 3.6f}, {5.6f, 1.5f, 3.74f}, Roof);
		S.Box({5.5f, -1.1f, 1.42f}, {6.75f, 1.1f, 2.45f}, Green);
		S.Box({5.5f, -1.12f, 1.95f}, {6.77f, 1.12f, 2.12f}, Cream);
		for (float y : {-0.8f, 0.8f}) S.Bar({6.7f, y, 1.68f}, {6.85f, y, 1.68f}, 0.15f, 0.15f, 16, Lamp);
		S.Bar({5.32f, 0, 3.9f}, {5.45f, 0, 3.9f}, 0.14f, 0.14f, 16, Lamp);
		for (float y : {-1.33f, 1.33f}) for (float x : {-6.6f, -4.4f, -2.2f, 0.f, 2.1f}) S.Bar({x, y, 1.42f}, {x, y, 2.35f}, 0.022f, 0.022f, 6, Cream);
		for (float y : {-1.33f, 1.33f}) S.Bar({-6.6f, y, 2.35f}, {2.1f, y, 2.35f}, 0.022f, 0.022f, 6, Cream);
		MakeMesh(TEXT("SM_Loco"), S);
	}
	{
		FShape S;
		Running(S, 13.6f);
		const FColour Body = Paint(0.42f, 0.12f, 0.06f, 0.55f), Rib = Paint(0.33f, 0.09f, 0.045f, 0.6f), Pale = Paint(0.70f, 0.64f, 0.52f, 0.6f), Grain = Paint(0.62f, 0.42f, 0.12f, 0.95f);
		S.Box({-6.5f, -1.4f, 1.7f}, {6.5f, 1.4f, 3.35f}, Body);
		for (float k : {-1.f, 1.f}) for (int32 i = 0; i < 3; i++)
		{
			/* Funnels below the body. */
			const float x = -4.2f + i * 4.2f;
			if (k > 0) S.Box({x - 0.5f, -0.5f, 1.05f}, {x + 0.5f, 0.5f, 1.25f}, Rib);
			S.Quad({x - 1.9f, k * 1.35f, 1.7f}, {x - 0.5f, k * 0.5f, 1.2f}, {x + 0.5f, k * 0.5f, 1.2f}, {x + 1.9f, k * 1.35f, 1.7f}, Rib);
			S.Quad({x + 1.9f, k * 1.35f, 1.7f}, {x + 0.5f, k * 0.5f, 1.2f}, {x - 0.5f, k * 0.5f, 1.2f}, {x - 1.9f, k * 1.35f, 1.7f}, Rib);
		}
		for (int32 i = 0; i <= 12; i++) { const float x = -6.45f + i * 1.075f; S.Box({x - 0.05f, -1.48f, 1.7f}, {x + 0.05f, 1.48f, 3.4f}, Rib); }
		S.Box({-6.6f, -1.52f, 3.3f}, {6.6f, -1.3f, 3.45f}, Rib);
		S.Box({-6.6f, 1.3f, 3.3f}, {6.6f, 1.52f, 3.45f}, Rib);
		S.Box({-6.6f, -1.52f, 3.3f}, {-6.38f, 1.52f, 3.45f}, Rib);
		S.Box({6.38f, -1.52f, 3.3f}, {6.6f, 1.52f, 3.45f}, Rib);
		S.Box({-1.5f, -1.425f, 2.2f}, {1.5f, 1.425f, 2.85f}, Pale);
		/* Grain in heaps. */
		auto Heap = [](float x, float y) { return 3.36f + 0.32f * (1 - y * y / 1.7f) * (0.65f + 0.35f * FMath::Cos(x * 1.48f)); };
		for (int32 i = 0; i < 48; i++) for (int32 j = 0; j < 10; j++)
		{
			const float x0 = -6.4f + i * 12.8f / 48, x1 = x0 + 12.8f / 48, y0 = -1.3f + j * 0.26f, y1 = y0 + 0.26f;
			S.Quad({x0, y0, Heap(x0, y0)}, {x1, y0, Heap(x1, y0)}, {x1, y1, Heap(x1, y1)}, {x0, y1, Heap(x0, y1)}, Grain);
		}
		MakeMesh(TEXT("SM_Wagon"), S);
	}
	{
		FShape S;
		S.Box({-0.13f, -1.3f, -0.2f}, {0.13f, 1.3f, -0.015f}, Paint(0.13f, 0.085f, 0.055f, 0.9f));
		for (float y : {-0.75f, 0.75f}) { S.Box({-0.11f, y - 0.17f, -0.015f}, {0.11f, y + 0.17f, 0.012f}, Paint(0.12f, 0.07f, 0.05f, 0.6f)); for (float k : {-0.1f, 0.1f}) S.Bar({0, y + k, 0.012f}, {0, y + k, 0.05f}, 0.025f, 0.02f, 6, Paint(0.12f, 0.07f, 0.05f, 0.6f)); }
		MakeMesh(TEXT("SM_Sleeper"), S);
	}
	{
		/* A ball of 1 m for smoke. */
		FShape S;
		constexpr int32 N = 14, R = 8;
		auto P = [&](int32 i, int32 j) { const float A = i * UE_TWO_PI / N, B = j * UE_PI / R; return FVector3f(FMath::Sin(B) * FMath::Cos(A), FMath::Sin(B) * FMath::Sin(A), FMath::Cos(B)); };
		for (int32 j = 0; j < R; j++) for (int32 i = 0; i < N; i++)
		{
			const FVector3f A = P(i, j), B = P(i, j + 1), C = P(i + 1, j + 1), D = P(i + 1, j);
			if (j < R - 1) S.Tri(A, B, C, A, B, C, Paint(1, 1, 1));
			if (j > 0) S.Tri(A, C, D, A, C, D, Paint(1, 1, 1));
		}
		MakeMesh(TEXT("SM_Puff"), S, false, TEXT(""), TEXT("M_Smoke"));
	}
}

/** A piece of Art. A flat leaf has a second triangle for its back. */
enum class ETree : uint8 { Full, Calm, Winter, WinterLight };
static FShape ShapeOf(int32 i, ETree Tree = ETree::Full)
{
	FShape S;
	auto F = [](rv::art::V3 V) { return FVector3f(V.x, V.y, V.z); };
	const bool bAllNight = rv::art::LitAllNight(i);
	for (const rv::art::Triangle& T : (Tree == ETree::Winter ? rv::art::WinterTree(i) : Tree == ETree::WinterLight ? rv::art::LightWinterTree(i) : Tree == ETree::Calm ? rv::art::CalmTree(i) : rv::art::MakePiece(i)).triangles)
	{
		const FVector3f RGB(FMath::Min(T.paint.rgb.x, 1.0), FMath::Min(T.paint.rgb.y, 1.0), FMath::Min(T.paint.rgb.z, 1.0));
		const FColour C{RGB, float(FMath::Min(T.paint.rough, 1.0)), T.paint.second ? 2.f : T.paint.tinted ? 1.f : T.paint.surface == rv::art::Surface::Lamp ? -1.f : T.paint.surface == rv::art::Surface::Glass ? -2.f : 0.f, (T.paint.tinted && T.paint.surface == rv::art::Surface::Lamp) || (bAllNight && T.paint.surface == rv::art::Surface::Glass) ? 3.f : T.paint.surface == rv::art::Surface::Metal ? 1.f : T.paint.surface == rv::art::Surface::Leaf ? (Tree >= ETree::Winter ? -1.f : -1.f - rv::art::SeasonalOf(i) / 8.f) : 0.f}; // V = 3: a lamp with paint of its own, or a pane that is lit all night.
		/* The body of a calm crown is round: it is closed, and shares its points as a wall does. A leaf is flat. */
		const bool bBody = Tree == ETree::Calm && rv::art::Len(T.n[0] - T.n[1]) > 1e-6;
		S.bLoose = T.paint.surface == rv::art::Surface::Leaf && !bBody;
		S.Tri(F(T.p[0]), F(T.p[1]), F(T.p[2]), F(T.n[0]), F(T.n[1]), F(T.n[2]), C);
		if (S.bLoose) S.Tri(F(T.p[2]), F(T.p[1]), F(T.p[0]), F(T.n[2]), F(T.n[1]), F(T.n[0]), C);
	}
	/* The panes that belong to one window: glass in the same direction, at most a glazing bar apart. */
	TArray<int32> Panes;
	for (int32 k = 0; k < S.Tris.Num(); k++) if (S.Tris[k].C.Kind == -2) Panes.Add(k);
	TArray<int32> Group;
	Group.Init(0, Panes.Num());
	int32 Windows = 0;
	auto BoxOf = [&](int32 a) { FBox3f B(ForceInit); for (const FVector3f& P : S.Tris[Panes[a]].P) B += P; return B; };
	TArray<FBox3f> Boxes;
	for (int32 a = 0; a < Panes.Num(); a++) Boxes.Add(BoxOf(a).ExpandBy(0.11f));
	for (int32 a = 0; a < Panes.Num() && Panes.Num() < 20000; a++)
	{
		if (Group[a]) continue;
		Group[a] = ++Windows;
		TArray<int32> Next{a};
		while (Next.Num())
		{
			const int32 b = Next.Pop();
			for (int32 c = 0; c < Panes.Num(); c++) if (!Group[c] && Boxes[b].Intersect(Boxes[c]) && S.Tris[Panes[b]].N[0].Dot(S.Tris[Panes[c]].N[0]) > 0.8f) { Group[c] = Windows; Next.Add(c); }
		}
	}
	for (int32 a = 0; a < Panes.Num(); a++) if (Group[a]) S.Tris[Panes[a]].C.Kind = -2 - (4 + (Group[a] * 37) % 120) / 128.f;
	return S;
}

/** Houses, gardens and plants, see Art/README.md. With -RvFrom=NAME only that piece and those after it. */
static void MakePieces()
{
	FString First;
	bool bHere = !FParse::Value(FCommandLine::Get(), TEXT("RvFrom="), First);
	const bool bFine = FParse::Param(FCommandLine::Get(), TEXT("RvFineLight")); // The shapes for the soft light as before version 40, to compare.
	for (int32 i = 0; i < rv::art::piece::COUNT; i++)
	{
		const rv::art::Piece Piece = rv::art::PieceAt(i);
		bHere |= First == UTF8_TO_TCHAR(Piece.name.c_str());
		if (!bHere) continue;
		if (rv::art::IsSoft(i))
		{
			const rv::art::SoftBody Body = rv::art::MakeSoft(i);
			MakeMesh(*(TEXT("SM_") + FString(UTF8_TO_TCHAR(Piece.name.c_str()))), ShapeOf(i), false, TEXT("Art/"), TEXT("M_ArtSoft"), 1.5f, false, &Body);
			continue;
		}
		MakeMesh(*(TEXT("SM_") + FString(UTF8_TO_TCHAR(Piece.name.c_str()))), ShapeOf(i), Piece.leaves, TEXT("Art/"), i == rv::art::piece::LIGHT_BEAM || i == rv::art::piece::HEAD_BEAM ? TEXT("M_Beam") : i == rv::art::piece::LIGHT_POOL ? TEXT("M_Pool") : i == rv::art::piece::LIGHT_AHEAD ? TEXT("M_PoolAhead") : TEXT("M_Art"), bFine ? 1.5f : float(rv::art::LightScale(rv::art::MakePiece(i))));
	}
}

/** All that has leaves once more for slower computers: calm, with a soft body as crown, and bare trees with fewer twigs. Docs/near.md. */
static void MakeLightTrees()
{
	for (int32 i = 0; i < rv::art::piece::COUNT; i++)
	{
		const rv::art::Piece Piece = rv::art::PieceAt(i);
		if (!Piece.leaves) continue;
		const FString Name = TEXT("SM_") + FString(UTF8_TO_TCHAR(Piece.name.c_str()));
		MakeMesh(*(Name + TEXT("_Calm")), ShapeOf(i, ETree::Calm), true, TEXT("Art/"), TEXT("M_Art"), 1.5f, i == rv::art::piece::BUSH || i == rv::art::piece::BRAMBLE);
		if (rv::art::SeasonalOf(i) > 0) MakeMesh(*(Name + TEXT("_Winter_Light")), ShapeOf(i, ETree::WinterLight), true, TEXT("Art/"), TEXT("M_Art"));
	}
}

/** Trees and bushes without their leaves, for the winter: SM_..._Winter. */
static void MakeWinterTrees()
{
	for (int32 i = 0; i < rv::art::piece::COUNT; i++) if (rv::art::SeasonalOf(i) > 0) MakeMesh(*(TEXT("SM_") + FString(UTF8_TO_TCHAR(rv::art::PieceAt(i).name.c_str())) + TEXT("_Winter")), ShapeOf(i, ETree::Winter), true, TEXT("Art/"), TEXT("M_Art"));
}

/**
 * The sounds: the recordings of Sound/recorded, and the calculated ones from Sound/calculated or, until they are there, from Game/Saved/SoundPack.
 * A recording goes before a calculated file with the same name. They become /Game/Generated/Sound/S_name.
 */
static void MakeSounds()
{
	const FString Root = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT(".."));
	TSet<FString> Done;
	for (const FString& Folder : {Root / TEXT("Sound/recorded"), Root / TEXT("Sound/calculated"), FPaths::ProjectSavedDir() / TEXT("SoundPack")})
	{
		TArray<FString> Files;
		IFileManager::Get().FindFiles(Files, *(Folder / TEXT("*.ogg")), true, false);
		TArray<FString> Waves;
		IFileManager::Get().FindFiles(Waves, *(Folder / TEXT("*.wav")), true, false);
		Files.Append(Waves);
		for (const FString& File : Files)
		{
			const FString Name = FPaths::GetBaseFilename(File).ToLower();
			if (Done.Contains(Name)) continue;
			Done.Add(Name);
			TArray<uint8> Bytes;
			if (!FFileHelper::LoadFileToArray(Bytes, *(Folder / File))) { Lose(File); continue; }
			const FString Asset = TEXT("S_") + Name;
			UPackage* Package = CreatePackage(*(TEXT("/Game/Generated/Sound/") + Asset));
			Package->FullyLoad(); // Why: a sound that is there already cannot be saved over while it is only half read, and the old one would stay.
			USoundFactory* Factory = NewObject<USoundFactory>();
			Factory->SuppressImportDialogs();
			const uint8* From = Bytes.GetData();
			UObject* Made = Factory->FactoryCreateBinary(USoundWave::StaticClass(), Package, *Asset, RF_Public | RF_Standalone, nullptr, *FPaths::GetExtension(File), From, From + Bytes.Num(), GWarn);
			if (USoundWave* Wave = Cast<USoundWave>(Made)) Save(Wave);
			else Lose(File);
		}
	}
	const int32 Sounds = Kept;
	/* The songs. Their names have dashes, which an asset cannot have. */
	TArray<FString> Songs;
	IFileManager::Get().FindFiles(Songs, *(Root / TEXT("Sound/music/*.ogg")), true, false);
	for (const FString& File : Songs)
	{
		TArray<uint8> Bytes;
		if (!FFileHelper::LoadFileToArray(Bytes, *(Root / TEXT("Sound/music") / File))) { Lose(File); continue; }
		const FString Asset = TEXT("M_") + FPaths::GetBaseFilename(File).ToLower().Replace(TEXT("-"), TEXT("_"));
		UPackage* Package = CreatePackage(*(TEXT("/Game/Generated/Sound/") + Asset));
		Package->FullyLoad(); // As for the sounds above.
		USoundFactory* Factory = NewObject<USoundFactory>();
		Factory->SuppressImportDialogs();
		const uint8* From = Bytes.GetData();
		UObject* Made = Factory->FactoryCreateBinary(USoundWave::StaticClass(), Package, *Asset, RF_Public | RF_Standalone, nullptr, TEXT("ogg"), From, From + Bytes.Num(), GWarn);
		if (USoundWave* Wave = Cast<USoundWave>(Made)) Save(Wave);
		else Lose(File);
	}
	UE_LOG(LogTemp, Display, TEXT("SAVED %d of %d sounds and %d of %d songs"), Sounds, Done.Num(), Kept - Sounds, Songs.Num());
}

int32 URvMakeAssetsCommandlet::Main(const FString& Params)
{
	/* With -RvSounds only the sounds, which take long and seldom change. */
	if (FParse::Param(*Params, TEXT("RvSounds"))) { MakeSounds(); return Tell(); }
	/* With -RvThin only the materials and the other models of the trees. */
	if (FParse::Param(*Params, TEXT("RvThin"))) { MakeMaterials(); MakeLightTrees(); MakeWinterTrees(); return Tell(); }
	const bool bArt = FParse::Param(*Params, TEXT("RvArt")); // Only the pieces and their material.
	MakeMaterials();
	if (!bArt) MakeModels();
	if (!FCString::Strifind(*Params, TEXT("RvOnly=M_"))) { MakePieces(); MakeLightTrees(); MakeWinterTrees(); }
	if (bArt || FPackageName::DoesPackageExist(TEXT("/Game/Maps/Region"))) return Tell();
	UPackage* Package = CreatePackage(TEXT("/Game/Maps/Region"));
	UWorldFactory* Factory = NewObject<UWorldFactory>();
	Factory->WorldType = EWorldType::Inactive;
	UObject* World = Factory->FactoryCreateNew(UWorld::StaticClass(), Package, TEXT("Region"), RF_Public | RF_Standalone, nullptr, GWarn);
	Save(World);
	return Tell();
}

/* Pictures in the windows of the library Ui: faces of managers and the pictures of stories. And the best results of all games, for the window at the end. */
#include "RvPlayer.h"
#include "RvWorld.h"
#include "rvart/face.h"
#include "rvart/icon.h"
#include "rvart/panel.h"
#include "rvui/company.h"
#include "rvui/game.h"
#include "rvui/ride.h"
#include "Async/Async.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include <cstring>
#include <iterator>
#include <map>

/* ---------------------------------------------------------------- Faces */

/** The pixels of a face take about a tenth of a second, so they are made on another thread. */
static std::map<std::string, TFuture<std::vector<uint8_t>>> GFaceMaking;

/** The picture of a face, or null as long as it is being made. Small: for a row in a list. */
UTexture2D* ARvHud::FacePicture(const rvui::Face& Face, bool bSmall, int32 Print)
{
	std::string Name(1, bSmall ? 's' : 'l');
	Name += char('0' + Print);
	for (const uint8_t Part : Face.parts) Name += "," + std::to_string(int(Part));
	for (const uint8_t Colour : Face.colours) Name += ";" + std::to_string(int(Colour));
	const FString Key(UTF8_TO_TCHAR(Name.c_str()));
	if (const TObjectPtr<UTexture2D>* Known = FacePictures.Find(Key)) return *Known;
	const int32 Wide = bSmall ? 64 : 256, High = bSmall ? 80 : 320;
	const auto Making = GFaceMaking.find(Name);
	if (Making == GFaceMaking.end())
	{
		if (GFaceMaking.size() >= 8) return nullptr; // The others first.
		static const bool bOnce = [] { RvBeforeEnd([] { for (auto& [Which, Making] : GFaceMaking) Making.Wait(); GFaceMaking.clear(); }); return true; }();
		(void)bOnce;
		rv::art::FaceArt Art;
		static_assert(sizeof(Art.parts) == sizeof(Face.parts));
		for (size_t i = 0; i < Art.parts.size(); i++) Art.parts[i] = Face.parts[i];
		for (int32 i = 0; i < 2; i++) Art.colours[i] = rv::art::PaintOf(Face.colours[i]);
		Art.width = Wide; Art.height = High;
		GFaceMaking.emplace(Name, Async(EAsyncExecution::ThreadPool, [Art, Print]() -> std::vector<uint8_t> {
			std::vector<uint8_t> Pixels = rv::art::DrawFace(Art);
			if (Print < 2) for (size_t i = 0; i + 3 < Pixels.size(); i += 4)
			{
				/* Grey, and in the oldest papers brown ink on brown paper. */
				const int32 Grey = (Pixels[i] * 77 + Pixels[i + 1] * 150 + Pixels[i + 2] * 29) >> 8;
				Pixels[i] = uint8_t(Print ? Grey : 40 + Grey * 190 / 255); Pixels[i + 1] = uint8_t(Print ? Grey : 30 + Grey * 178 / 255); Pixels[i + 2] = uint8_t(Print ? Grey : 20 + Grey * 146 / 255);
			}
			return Pixels;
		}));
		return nullptr;
	}
	if (!Making->second.IsReady()) return nullptr;
	const std::vector<uint8_t> Pixels = Making->second.Get();
	GFaceMaking.erase(Making);
	if (Pixels.size() != size_t(Wide) * High * 4) { FacePictures.Add(Key, nullptr); return nullptr; }
	/* Making a face gives many new ones. The old ones go when there are too many. */
	if (FacePictures.Num() > 120) FacePictures.Empty();
	UTexture2D* Made = UTexture2D::CreateTransient(Wide, High, PF_R8G8B8A8);
	if (!Made) return nullptr;
	Made->SRGB = true;
	Made->Filter = TF_Bilinear;
	Made->AddressX = Made->AddressY = TA_Clamp;
	FTexture2DMipMap& Mip = Made->GetPlatformData()->Mips[0];
	FMemory::Memcpy(Mip.BulkData.Lock(LOCK_READ_WRITE), Pixels.data(), Pixels.size());
	Mip.BulkData.Unlock();
	Made->UpdateResource();
	FacePictures.Add(Key, Made);
	return Made;
}

/** A face, 4 wide and 5 high. An empty frame while it is being made. */
void ARvHud::DrawFace(const rvui::Face& Face, float X, float Y, float Wide)
{
	const float High = Wide * 1.25f;
	UTexture2D* Picture = FacePicture(Face, Wide < 60);
	if (Picture) DrawTexture(Picture, X, Y, Wide, High, 0, 0, 1, 1, FLinearColor::White, BLEND_Opaque);
	else DrawRect(FLinearColor(1, 1, 1, 0.06f), X, Y, Wide, High);
}

/* ---------------------------------------------------------------- Vehicles in the shop */

static std::map<std::string, TFuture<std::vector<uint8_t>>> GRideMaking;

/** Null as long as it is being made, and when there is none. */
UTexture2D* ARvHud::RidePicture(const ARvWorld& World, const rvui::Ride& Ride, int32 Wide)
{
	const TSharedPtr<const TArray64<uint8>, ESPMode::ThreadSafe> Own = World.OwnRide(Ride.kind, Ride.model);
	const std::string File = Own ? "own" + std::to_string(int(Ride.kind)) + "," + std::to_string(Ride.model) : rvui::RideFile(rv::Goods(), Ride);
	const int32 Step = Wide * 4 <= rvui::RIDE_WIDE ? 2 : Wide * 2 <= rvui::RIDE_WIDE ? 1 : 0;
	const std::string Name = File + ";" + std::to_string(int(Ride.colours[0])) + ";" + std::to_string(int(Ride.colours[1])) + ";" + std::to_string(Step);
	const FString Key(UTF8_TO_TCHAR(Name.c_str()));
	if (const TObjectPtr<UTexture2D>* Known = RidePictures.Find(Key)) return *Known;
	const auto Making = GRideMaking.find(Name);
	if (Making == GRideMaking.end())
	{
		if (GRideMaking.size() >= 8) return nullptr; // The others first.
		FModuleManager::Get().LoadModule(TEXT("ImageWrapper")); // Only this thread may load it.
		static const bool bOnce = [] { RvBeforeEnd([] { for (auto& [Which, Making] : GRideMaking) Making.Wait(); GRideMaking.clear(); }); return true; }();
		(void)bOnce;
		std::array<std::array<float, 3>, 2> Paint;
		for (size_t i = 0; i < 2; i++) { const rv::art::V3 C = i && Ride.colours[1] == Ride.colours[0] ? rv::art::V3{1, 1, 1} : rv::art::PaintOf(Ride.colours[i]); Paint[i] = {float(C.x), float(C.y), float(C.z)}; }
		GRideMaking.emplace(Name, Async(EAsyncExecution::ThreadPool, [Own, Paint, Step, Path = FPaths::ProjectContentDir() / TEXT("Choices") / FString(UTF8_TO_TCHAR(File.c_str())) + TEXT(".png")]() -> std::vector<uint8_t> {
			TArray<uint8> Bytes;
			if (!Own && (!FPaths::FileExists(Path) || !FFileHelper::LoadFileToArray(Bytes, *Path))) return {};
			FImage Image;
			if (!FImageUtils::DecompressImage(Own ? Own->GetData() : Bytes.GetData(), Own ? Own->Num() : int64(Bytes.Num()), Image)) return {};
			Image.ChangeFormat(ERawImageFormat::BGRA8, EGammaSpace::sRGB);
			if (Image.SizeX != rvui::RIDE_WIDE) return {};
			uint8* const All = Image.RawData.GetData();
			for (int64 i = 0; i + 3 < Image.RawData.Num(); i += 4) Swap(All[i], All[i + 2]);
			std::vector<uint8_t> Pixels = rvui::DyeRide(std::span<const uint8_t>(All, size_t(Image.RawData.Num())), Paint);
			rvui::ShrinkRide(Pixels, (rvui::RIDE_WIDE >> Step) / 2 + 1);
			return Pixels;
		}));
		return nullptr;
	}
	if (!Making->second.IsReady()) return nullptr;
	const std::vector<uint8_t> Pixels = Making->second.Get();
	GRideMaking.erase(Making);
	if (RidePictures.Num() > 120) RidePictures.Empty(); // Other colours and long lists give many.
	const int32 W = rvui::RIDE_WIDE >> Step, H = rvui::RIDE_HIGH >> Step;
	UTexture2D* Made = Pixels.size() == size_t(W) * H * 4 ? UTexture2D::CreateTransient(W, H, PF_R8G8B8A8) : nullptr;
	if (Made)
	{
		Made->SRGB = true;
		Made->Filter = TF_Bilinear;
		Made->AddressX = Made->AddressY = TA_Clamp;
		FTexture2DMipMap& Mip = Made->GetPlatformData()->Mips[0];
		FMemory::Memcpy(Mip.BulkData.Lock(LOCK_READ_WRITE), Pixels.data(), Pixels.size());
		Mip.BulkData.Unlock();
		Made->UpdateResource();
	}
	RidePictures.Add(Key, Made);
	return Made;
}

/* ---------------------------------------------------------------- Pictures of stories */

/** A texture from a PNG that may come from a stranger. Kept as long as the bytes are the same; those are looked up twice in a second. Null: none, or it can't be read. */
static UTexture2D* PngPicture(FRvPng& Is, TObjectPtr<UTexture2D>& Texture, uint64 Key, TFunctionRef<std::vector<uint8_t>()> Get)
{
	const double Now = FPlatformTime::Seconds();
	if (Key == Is.Key && Now - Is.At < 0.5) return Texture;
	const std::vector<uint8_t> Bytes = Get();
	uint32 Sum = 2166136261u;
	for (const uint8_t Byte : Bytes) Sum = (Sum ^ Byte) * 16777619u;
	const bool bSame = Key == Is.Key && Sum == Is.Sum;
	Is.Key = Key; Is.At = Now;
	if (bSame) return Texture;
	Is.Sum = Sum;
	Texture = nullptr;
	/* Its size stands in the file at a fixed place: a small file could ask for a very large one. */
	if (Bytes.size() < 33) return nullptr;
	static const uint8_t Start[8] = {0x89, 'P', 'N', 'G', 13, 10, 26, 10};
	if (FMemory::Memcmp(Bytes.data(), Start, 8) != 0) return nullptr; // Only a PNG has its size there.
	auto Number = [&](size_t At) { return uint32(Bytes[At]) << 24 | uint32(Bytes[At + 1]) << 16 | uint32(Bytes[At + 2]) << 8 | uint32(Bytes[At + 3]); };
	if (Number(16) == 0 || Number(20) == 0 || Number(16) > 4096 || Number(20) > 4096) return nullptr;
	TArray<uint8> Buffer;
	Buffer.Append(Bytes.data(), int32(Bytes.size()));
	Texture = FImageUtils::ImportBufferAsTexture2D(Buffer);
	return Texture;
}

/** The picture of a page of the story: a PNG inside the saved game. The rules allow at most 300 kilobytes. */
UTexture2D* ARvHud::StoryPicture(ARvWorld& World, uint32 Page) { return PngPicture(StoryPng, StoryTexture, Page, [&] { return World.StoryPicture(Page); }); }
/** The small picture of the screen in a saved game. */
UTexture2D* ARvHud::SavePicture(ARvWorld& World, uint64 Key) { return PngPicture(SavePng, SaveTexture, Key, [&] { return World.Evening->SavePicture(Key); }); }

/* ---------------------------------------------------------------- The best results of all games */

static FCriticalSection GBestLock;
static bool GBestDue = false, GBestRead = false;
static std::vector<rvui::Best> GBest;
static rvui::Best GBestNow;

/** One line for each game: performance, year, worth, company and manager, with a tab between them. Names can't have a tab. */
static FString BestFile() { return FPaths::ProjectSavedDir() / TEXT("best.txt"); }
static void ReadBest()
{
	GBestRead = true;
	FString Text;
	if (!FFileHelper::LoadFileToString(Text, *BestFile())) return;
	TArray<FString> Lines, Parts;
	Text.ParseIntoArray(Lines, TEXT("\n"));
	for (const FString& Line : Lines)
	{
		Parts.Reset();
		Line.ParseIntoArray(Parts, TEXT("\t"), false);
		if (Parts.Num() < 5 || GBest.size() >= 200) continue;
		rvui::Best One;
		One.rating = FMath::Clamp(FCString::Atoi(*Parts[0]), 0, 1000);
		One.year = FCString::Atoi(*Parts[1]);
		One.worth = FCString::Atoi64(*Parts[2]);
		One.company = TCHAR_TO_UTF8(*Parts[3]);
		One.manager = TCHAR_TO_UTF8(*Parts[4]);
		GBest.push_back(One);
	}
}

/** The game has just ended: the next window with the result adds it to the list. */
void RvBestIsDue() { FScopeLock Lock(&GBestLock); GBestDue = true; }

void RvFillBest()
{
	FScopeLock Lock(&GBestLock);
	if (!GBestRead) ReadBest();
	RvShelf().best = GBest;
	RvShelf().last = GBestNow;
}

/** What a window of the library gets from the game itself. Runs wherever the window is made, while the world stands still. */
void RvAddToSheet(const rv::World& World, const rvui::Ask& Ask, rvui::Sheet& Sheet)
{
	if (Ask.window != rvui::Window::Final) return;
	FScopeLock Lock(&GBestLock);
	if (!GBestRead) ReadBest();
	if (GBestDue)
	{
		GBestDue = false;
		GBestNow = rvui::BestOf(World, Ask.company);
		if (!GBestNow.company.empty())
		{
			GBest.push_back(GBestNow);
			FString Text;
			for (const rvui::Best& One : GBest) Text += FString::Printf(TEXT("%d\t%d\t%lld\t"), One.rating, One.year, (long long)One.worth) + FString(UTF8_TO_TCHAR(One.company.c_str())).Replace(TEXT("\t"), TEXT(" ")) + TEXT("\t") + FString(UTF8_TO_TCHAR(One.manager.c_str())).Replace(TEXT("\t"), TEXT(" ")) + TEXT("\n");
			FFileHelper::SaveStringToFile(Text, *BestFile(), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
		}
	}
	Sheet.parts.push_back(rvui::BestList(GBest, GBestNow));
}

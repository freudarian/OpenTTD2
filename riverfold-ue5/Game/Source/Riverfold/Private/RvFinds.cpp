/* The window "Find more": add-ons, scenarios, land, music and stories from the web. What it does is plain C++ in Ui/src/finds.cpp, with tests; here is only how
   the game reaches the web and what it reads again afterwards. Nothing is asked from the web before the player opens this window. See Docs/finds.md. */
#include "RvPlayer.h"
#include "RvOwn.h"
#include "RvEvening.h"
#include "RvWorld.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformProcess.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Tasks/Task.h"
#include "rv/addon.h"
#include "rv/archive.h"
#include "rvui/finds.h"
#include "rvui/own_music.h"

namespace
{
	/** Where the list stands. Empty: nowhere yet, and then no button leads to the window. -RvFinds= names another address, or a folder on this computer. */
	const TCHAR* const FINDS = TEXT("");

	std::unique_ptr<rvui::Finds> GFinds;
	uint32 GFindsTurn = 0;

	/** A file from the web. Never more bytes than it may have, never without https, and a server that says nothing is given up. */
	void FetchWeb(const std::string& Address, std::shared_ptr<rvui::Download> Into)
	{
		const TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Ask = FHttpModule::Get().CreateRequest();
		Ask->SetVerb(TEXT("GET"));
		Ask->SetURL(UTF8_TO_TCHAR(Address.c_str()));
		Ask->SetHeader(TEXT("User-Agent"), TEXT("Riverfold"));
		Ask->SetTimeout(1800);
		Ask->SetActivityTimeout(20);
		/* On a thread of the web. Fewer bytes taken than there were: the engine ends the request. */
		const bool bStreams = Ask->SetResponseBodyReceiveStreamDelegateV2(FHttpRequestStreamDelegateV2::CreateLambda([Into](void* Data, int64& Length) {
			if (Into->stop || Length < 0 || Into->bytes.size() + uint64(Length) > Into->most) { Length = 0; return; }
			const uint8* From = static_cast<const uint8*>(Data);
			Into->bytes.insert(Into->bytes.end(), From, From + Length);
			Into->have = Into->bytes.size();
		}));
		Ask->OnProcessRequestComplete().BindLambda([Into](FHttpRequestPtr, FHttpResponsePtr Answer, bool bOk) {
			if (!bOk || !Answer.IsValid()) Into->problem = Into->have ? "It did not arrive whole." : "There is no connection.";
			else if (Answer->GetResponseCode() != 200) Into->problem = "It is not there now.";
			else if (!Answer->GetEffectiveURL().StartsWith(TEXT("https://"))) Into->problem = "The address is not safe.";
			Into->over = true;
		});
		if (bStreams && Ask->ProcessRequest()) return;
		Into->problem = "There is no connection.";
		Into->over = true;
	}
	void Fetch(const std::string& Address, std::shared_ptr<rvui::Download> Into)
	{
		if (Address.compare(0, 8, "https://") == 0) { FetchWeb(Address, std::move(Into)); return; }
		UE::Tasks::Launch(TEXT("RvFindFile"), [Address, Into = std::move(Into)] { rvui::FetchFile(Address, *Into); }, UE::Tasks::ETaskPriority::BackgroundNormal);
	}

	/** Windows lets nobody write beside some programs, such as those of a shop. Then add-ons go to the second folder that the shelf reads. */
	std::filesystem::path AddOnPlace()
	{
		const std::vector<std::filesystem::path> Roots = RvAddOnRoots();
		const FString Try = RvAddOnFolder() / TEXT("writing.tmp");
		const bool bMay = FFileHelper::SaveStringToFile(FString(TEXT("?")), *Try);
		if (bMay) IFileManager::Get().Delete(*Try);
		return Roots[bMay || Roots.size() < 2 ? 0 : 1];
	}
	FString AddressOf() { FString Address = FINDS; FParse::Value(FCommandLine::Get(), TEXT("RvFinds="), Address); return Address; }
	rvui::Finds& Open(bool bTest)
	{
		if (GFinds) return *GFinds;
		const FString Address = AddressOf();
		const auto Path = [](const FString& File) { return std::filesystem::path(*FPaths::ConvertRelativePathToFull(File)); };
		const FString Saved = FPaths::ProjectSavedDir() / (bTest ? TEXT("Tests") : TEXT(""));
		rvui::FindPlaces Places;
		Places.addons = AddOnPlace(); Places.shelves = RvAddOnRoots();
		Places.scenarios = Path(Saved / TEXT("SaveGames")); // As in URvEvening::Init.
		Places.files = RvFilesFolder(); Places.music = RvOwnMusic()->Folder();
		Places.record = Path(Saved / TEXT("finds.txt"));
		GFinds = std::make_unique<rvui::Finds>(TCHAR_TO_UTF8(*Address), std::move(Places), Fetch, int32_t(rv::SAVE_VERSION));
		RvBeforeEnd([] { GFinds.reset(); });
		return *GFinds;
	}
}

/** The player opens the window. */
void ARvPlayer::LookForFinds()
{
	rvui::Finds& Finds = Open(World->Evening->bTest);
	Finds.Used(rv::Goods().used);
	Finds.Look();
}

rvui::Sheet RvFindsSheet(const rvui::Ask& Ask) { return GFinds ? GFinds->Make(Ask) : rvui::Sheet(); }

/** In each frame, also while the window is closed: a download goes on. */
void ARvPlayer::WatchFinds()
{
	[[maybe_unused]] static const bool bOnWeb = rvui::finds_on_web = !AddressOf().IsEmpty();
	if (!GFinds) return;
	GFinds->Update();
	for (rvui::Finds::Message Each; GFinds->Take(Each);) Tell(UTF8_TO_TCHAR(Each.text.c_str()), Each.good);
	if (GFinds->Changed(rvui::FindKind::Scenario)) World->Loop().Read();
	if (GFinds->Changed(rvui::FindKind::AddOn))
	{
		World->Loop().together.SeeLacking(false);
		World->Evening->Files++; // Its pictures and sounds can be used at once, also in this game.
		RvReadShelf();
		/* The add-ons of the next game are kept by name: the shelf may have another order now. */
		for (int32 i = 0; i < Panes.Num(); i++) if (Panes[i].bShelf && Panes[i].Ask.window == rvui::Window::AddOns) { ShelfChoice(Panes[i].Ask, false); SendUi(i); }
	}
	if (GFindsTurn == GFinds->Turn()) return;
	GFindsTurn = GFinds->Turn();
	for (int32 i = 0; i < Panes.Num(); i++) if (Panes[i].Ask.window == rvui::Window::Finds) SendUi(i);
}

/** The picture of the thing that the window shows: a small PNG, checked by Finds. */
UTexture2D* ARvHud::FindPicture(uint64 Key)
{
	return PngOf(FindPng, FindTexture, Key, [&] { const std::vector<uint8_t>* Png = GFinds ? GFinds->PictureOf(Key) : nullptr; return Png ? *Png : std::vector<uint8_t>(); });
}

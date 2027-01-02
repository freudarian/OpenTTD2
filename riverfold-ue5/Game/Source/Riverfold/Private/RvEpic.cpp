/* Epic's peer to peer service, for playing together where no router lets anybody in: the Service of rv/bridge.h. It only carries packets that Wire has encrypted already.
   And the public list of games, which are "sessions" at Epic: the Board of rvui/board.h.
   A player needs no account at Epic: this computer gets a name there by itself, a "Device ID". Nothing goes to Epic before the player's yes (Wishes::relay).
   The codes of the game are never in git: Docs/connection.md, "The codes for Epic". Everything here is on the thread of the game: the plugin EOSShared lets the library work each frame. */
#include "RvEvening.h"
#include "rv/bridge.h"
#include "HAL/PlatformProcess.h"
#include "Misc/CommandLine.h"
#include <algorithm>

#if RV_RELAY
#include "epic-relay.gen.h" // Beside the codes, in Secrets: Riverfold.Build.cs writes it.
#include "IEOSSDKManager.h"
#if defined(EOS_PLATFORM_BASE_FILE_NAME)
#include EOS_PLATFORM_BASE_FILE_NAME
#endif
#include "eos_common.h"
#include "eos_connect.h"
#include "eos_p2p.h"
#include "eos_sdk.h"
#include "eos_sessions.h"

namespace
{
	constexpr double AGAIN = 30;               ///< Seconds until it tries once more by itself.
	static_assert(rv::online::Bridge::PACKET <= EOS_P2P_MAX_PACKET_SIZE);

	class FEpic* GEpic = nullptr;              ///< The one that is here. Answers of Epic can come after it has gone.

	class FEpic final : public rvui::Board
	{
	public:
		FEpic()
		{
			GEpic = this;
			Socket.ApiVersion = EOS_P2P_SOCKETID_API_LATEST;
			FMemory::Memcpy(Socket.SocketName, "Riverfold", 10);
		}
		~FEpic() override
		{
			GEpic = nullptr;
			if (!Platform) return;
			if (Me)
			{
				/* A game that ends without this would stay on the list for a while. So the program waits for Epic, half a second at most. */
				if (bMade || bPosting)
				{
					bGone = false;
					EOS_Sessions_DestroySession(Sessions, &Away(), nullptr, &OnGone);
					for (int32 i = 0; i < 50 && !bGone; i++) { EOS_Platform_Tick(*Platform); FPlatformProcess::Sleep(0.01f); }
				}
				EOS_P2P_CloseConnectionsOptions All = {};
				All.ApiVersion = EOS_P2P_CLOSECONNECTIONS_API_LATEST; All.LocalUserId = Me; All.SocketId = &Socket;
				EOS_P2P_CloseConnections(Post, &All);
				EOS_P2P_RemoveNotifyPeerConnectionRequest(Post, Asks);
				EOS_P2P_RemoveNotifyPeerConnectionClosed(Post, Closes);
			}
			EOS_Connect_RemoveNotifyAuthExpiration(Connect, Expires);
			Platform.Reset();
		}

		void Begin() override
		{
			bWanted = true;
			if (bBusy || Alive()) return;
			Trouble.clear();
			SignIn();
		}
		std::string Own() const override { return Alive() ? Name : std::string(); }
		std::string Problem() const override { return Alive() ? std::string() : Trouble; }
		void Hosts(bool bOpen) override { bHosts = bOpen; }

		bool Send(const std::string& To, const uint8_t* Bytes, size_t Count) override
		{
			if (!Me || bBare) return false;
			EOS_P2P_SendPacketOptions Packet = {};
			Packet.ApiVersion = EOS_P2P_SENDPACKET_API_LATEST;
			Packet.LocalUserId = Me;
			Packet.RemoteUserId = EOS_ProductUserId_FromString(To.c_str());
			Packet.SocketId = &Socket;
			Packet.DataLengthBytes = uint32_t(Count);
			Packet.Data = Bytes;
			Packet.bAllowDelayedDelivery = EOS_TRUE; // The first ones wait until both have found each other.
			Packet.Reliability = EOS_EPacketReliability::EOS_PR_ReliableOrdered;
			const EOS_EResult Result = EOS_P2P_SendPacket(Post, &Packet);
			if (Result == EOS_EResult::EOS_Success) return true;
			if (Result == EOS_EResult::EOS_LimitExceeded || Result == EOS_EResult::EOS_InvalidAuth) return false; // Full, or signing in once more.
			UE_LOG(LogTemp, Warning, TEXT("Riverfold: Epic's relay took no packet: %s"), UTF8_TO_TCHAR(EOS_EResult_ToString(Result)));
			Lost.push_back(To);
			return true;
		}
		void Forget(const std::string& Who) override
		{
			if (!Me) return;
			EOS_P2P_CloseConnectionOptions One = {};
			One.ApiVersion = EOS_P2P_CLOSECONNECTION_API_LATEST; One.LocalUserId = Me; One.RemoteUserId = EOS_ProductUserId_FromString(Who.c_str()); One.SocketId = &Socket;
			EOS_P2P_CloseConnection(Post, &One);
		}
		void Update(const rv::SafeFunction<void(const std::string& From, const uint8_t*, size_t)>& Heard, const rv::SafeFunction<void(const std::string& Who)>& Ended) override
		{
			/* Also when this computer has slept longer than the hour that a sign-in is good for. */
			if (bWanted && !bBusy && FPlatformTime::Seconds() > Next && !Alive()) SignIn();
			if (!Me) return;
			if (bChanged && !bPosting && FPlatformTime::Seconds() > NextPost && Alive()) Write();
			EOS_P2P_ReceivePacketOptions Ask = {};
			Ask.ApiVersion = EOS_P2P_RECEIVEPACKET_API_LATEST; Ask.LocalUserId = Me; Ask.MaxDataSizeBytes = EOS_P2P_MAX_PACKET_SIZE;
			uint8_t Bytes[EOS_P2P_MAX_PACKET_SIZE];
			for (int32 i = 0; i < 4000; i++) // About four megabytes in one frame.
			{
				EOS_ProductUserId From = nullptr;
				EOS_P2P_SocketId Which = {};
				uint8_t Channel = 0;
				uint32_t Count = 0;
				if (EOS_P2P_ReceivePacket(Post, &Ask, &From, &Which, &Channel, Bytes, &Count) != EOS_EResult::EOS_Success) break;
				if (Ours(&Which)) Heard(NameOf(From), Bytes, Count);
			}
			std::vector<std::string> Gone;
			Gone.swap(Lost);
			for (const std::string& Who : Gone) Ended(Who);
		}

		/* ---- The public list */
		void Show(const rv::online::Notice* Game) override
		{
			bOnList = bChanged = Game != nullptr;
			if (Game) Card = *Game;
			else { NextPost = 0; bChanged = bMade || bPosting; ListTrouble.clear(); }
		}
		bool Shown() const override { return bMade && bOnList; }
		void Look() override
		{
			if (Search || !Alive()) return;
			EOS_Sessions_CreateSessionSearchOptions Most = {};
			Most.ApiVersion = EOS_SESSIONS_CREATESESSIONSEARCH_API_LATEST; Most.MaxSearchResults = EOS_SESSIONS_MAX_SEARCH_RESULTS;
			EOS_EResult Result = EOS_Sessions_CreateSessionSearch(Sessions, &Most, &Search);
			if (Result != EOS_EResult::EOS_Success) { Search = nullptr; ListFails(TEXT("no search"), Result); return; }
			EOS_Sessions_AttributeData Ours = Text(EOS_SESSIONS_SEARCH_BUCKET_ID, BUCKET);
			EOS_SessionSearch_SetParameterOptions Only = {};
			Only.ApiVersion = EOS_SESSIONSEARCH_SETPARAMETER_API_LATEST; Only.Parameter = &Ours; Only.ComparisonOp = EOS_EOnlineComparisonOp::EOS_CO_EQUAL;
			Result = EOS_SessionSearch_SetParameter(Search, &Only);
			if (Result != EOS_EResult::EOS_Success) { EndSearch(); ListFails(TEXT("no search"), Result); return; }
			EOS_SessionSearch_FindOptions Go = {};
			Go.ApiVersion = EOS_SESSIONSEARCH_FIND_API_LATEST; Go.LocalUserId = Me;
			EOS_SessionSearch_Find(Search, &Go, nullptr, &OnFound);
		}
		bool Looked() const override { return bLooked; }
		const std::vector<rv::online::Notice>& Found() const override { return Games; }
		std::string Fault() const override { return ListTrouble; }
		void Cover(bool bOn) override { bCover = bOn; if (Post) ApplyCover(); }

	private:
		static constexpr const char* BUCKET = "Riverfold"; ///< Epic's word for what every search begins with.
		static constexpr const char* HIDDEN = "relay"; ///< What stands on the list instead of the address of the host.
		static constexpr const char* OWN = "Game"; ///< The name of the own session. Only this computer knows it.
		EOS_HSessions Sessions = nullptr;
		EOS_HSessionSearch Search = nullptr;
		rv::online::Notice Card;
		std::vector<rv::online::Notice> Games;
		std::string ListTrouble;
		double NextPost = 0;
		int64_t Beat = 0;                      ///< Goes up, so that something is new each time.
		bool bBare = false;                    ///< The address of this home should be hidden, and Epic did not do that. Then nothing goes out.
		bool bCover = false, bOnList = false, bChanged = false, bPosting = false, bMade = false, bLooked = false;
		static inline bool bGone = false;

		void ApplyCover()
		{
			EOS_P2P_SetRelayControlOptions How = {};
			How.ApiVersion = EOS_P2P_SETRELAYCONTROL_API_LATEST; How.RelayControl = bCover ? EOS_ERelayControl::EOS_RC_ForceRelays : EOS_ERelayControl::EOS_RC_AllowRelays;
			const EOS_EResult Result = EOS_P2P_SetRelayControl(Post, &How);
			bBare = bCover && Result != EOS_EResult::EOS_Success;
			if (!bBare) return;
			Fail(TEXT("the address could not be hidden"), Result);
			Trouble = "Epic cannot hide your internet address at the moment, so the game does not connect.";
		}
		static EOS_Sessions_AttributeData Text(const char* Key, const char* Value)
		{
			EOS_Sessions_AttributeData Data = {};
			Data.ApiVersion = EOS_SESSIONS_ATTRIBUTEDATA_API_LATEST; Data.Key = Key; Data.Value.AsUtf8 = Value; Data.ValueType = EOS_EAttributeType::EOS_AT_STRING;
			return Data;
		}
		static EOS_Sessions_AttributeData Number(const char* Key, int64_t Value)
		{
			EOS_Sessions_AttributeData Data = {};
			Data.ApiVersion = EOS_SESSIONS_ATTRIBUTEDATA_API_LATEST; Data.Key = Key; Data.Value.AsInt64 = Value; Data.ValueType = EOS_EAttributeType::EOS_AT_INT64;
			return Data;
		}
		static const EOS_Sessions_DestroySessionOptions& Away()
		{
			static EOS_Sessions_DestroySessionOptions Options = {};
			Options.ApiVersion = EOS_SESSIONS_DESTROYSESSION_API_LATEST; Options.SessionName = OWN;
			return Options;
		}
		void ListFails(const TCHAR* Where, EOS_EResult Result)
		{
			UE_LOG(LogTemp, Warning, TEXT("Riverfold: Epic's list of games: %s: %s"), Where, UTF8_TO_TCHAR(EOS_EResult_ToString(Result)));
			ListTrouble = Result == EOS_EResult::EOS_AccessDenied || Result == EOS_EResult::EOS_MissingPermissions || Result == EOS_EResult::EOS_ClientPolicyMissingAction ? "Epic does not let this version of the game use the public list." : "The public list does not work at the moment. The game tries again by itself.";
		}
		/** Puts the own game on the list, changes it there, or takes it off. */
		void Write()
		{
			bChanged = false;
			if (!bOnList) { bPosting = true; EOS_Sessions_DestroySession(Sessions, &Away(), nullptr, &OnGone); return; }
			EOS_HSessionModification Change = nullptr;
			EOS_EResult Result;
			if (bMade)
			{
				EOS_Sessions_UpdateSessionModificationOptions Same = {};
				Same.ApiVersion = EOS_SESSIONS_UPDATESESSIONMODIFICATION_API_LATEST; Same.SessionName = OWN;
				Result = EOS_Sessions_UpdateSessionModification(Sessions, &Same, &Change);
			}
			else
			{
				EOS_Sessions_CreateSessionModificationOptions First = {};
				First.ApiVersion = EOS_SESSIONS_CREATESESSIONMODIFICATION_API_LATEST; First.SessionName = OWN; First.BucketId = BUCKET; First.MaxPlayers = 250; First.LocalUserId = Me;
				Result = EOS_Sessions_CreateSessionModification(Sessions, &First, &Change);
			}
			auto Then = [&Result](auto Next) { if (Result == EOS_EResult::EOS_Success) Result = Next(); };
			/* Without this Epic writes the internet address of this home there, for everybody to read. So nothing goes out when it fails. */
			Then([&] { EOS_SessionModification_SetHostAddressOptions Where = {}; Where.ApiVersion = EOS_SESSIONMODIFICATION_SETHOSTADDRESS_API_LATEST; Where.HostAddress = HIDDEN; return EOS_SessionModification_SetHostAddress(Change, &Where); });
			Then([&] { EOS_SessionModification_SetPermissionLevelOptions Who = {}; Who.ApiVersion = EOS_SESSIONMODIFICATION_SETPERMISSIONLEVEL_API_LATEST; Who.PermissionLevel = EOS_EOnlineSessionPermissionLevel::EOS_OSPF_PublicAdvertised; return EOS_SessionModification_SetPermissionLevel(Change, &Who); });
			for (const EOS_Sessions_AttributeData& Data : {Text("name", Card.name.c_str()), Text("version", Card.version.c_str()), Text("map", Card.map.c_str()), Number("players", Card.players), Number("most", Card.most), Number("password", Card.password), Number("beat", ++Beat)})
				Then([&] { EOS_SessionModification_AddAttributeOptions One = {}; One.ApiVersion = EOS_SESSIONMODIFICATION_ADDATTRIBUTE_API_LATEST; One.SessionAttribute = &Data; One.AdvertisementType = EOS_ESessionAttributeAdvertisementType::EOS_SAAT_Advertise; return EOS_SessionModification_AddAttribute(Change, &One); });
			if (Result == EOS_EResult::EOS_Success)
			{
				EOS_Sessions_UpdateSessionOptions All = {};
				All.ApiVersion = EOS_SESSIONS_UPDATESESSION_API_LATEST; All.SessionModificationHandle = Change;
				bPosting = true;
				EOS_Sessions_UpdateSession(Sessions, &All, nullptr, &OnPosted);
			}
			else { ListFails(TEXT("the own game could not be written"), Result); WriteAgain(); }
			if (Change) EOS_SessionModification_Release(Change);
		}
		void WriteAgain() { NextPost = FPlatformTime::Seconds() + AGAIN; bChanged = true; }
		void EndSearch() { EOS_SessionSearch_Release(Search); Search = nullptr; }
		static rv::online::Notice Read(EOS_HSessionDetails Game)
		{
			rv::online::Notice N;
			auto Of = [Game](const char* Key, EOS_EAttributeType Type, auto Take)
			{
				EOS_SessionDetails_CopySessionAttributeByKeyOptions Which = {};
				Which.ApiVersion = EOS_SESSIONDETAILS_COPYSESSIONATTRIBUTEBYKEY_API_LATEST; Which.AttrKey = Key;
				EOS_SessionDetails_Attribute* One = nullptr;
				if (EOS_SessionDetails_CopySessionAttributeByKey(Game, &Which, &One) != EOS_EResult::EOS_Success || !One) return;
				if (One->Data && One->Data->ValueType == Type) Take(One->Data->Value);
				EOS_SessionDetails_Attribute_Release(One);
			};
			auto Words = [&](const char* Key, std::string& To) { Of(Key, EOS_EAttributeType::EOS_AT_STRING, [&](const auto& V) { if (V.AsUtf8) To = V.AsUtf8; }); };
			auto Count = [&](const char* Key) { int32_t To = 0; Of(Key, EOS_EAttributeType::EOS_AT_INT64, [&](const auto& V) { To = int32_t(FMath::Clamp<int64>(V.AsInt64, 0, 250)); }); return To; };
			Words("name", N.name); Words("version", N.version); Words("map", N.map);
			N.players = Count("players"); N.most = Count("most"); N.password = Count("password") != 0;
			/* Who owns it, as Epic knows, and not what somebody has written there: else one game could pretend to be another. */
			EOS_SessionDetails_CopyInfoOptions About = {};
			About.ApiVersion = EOS_SESSIONDETAILS_COPYINFO_API_LATEST;
			EOS_SessionDetails_Info* Info = nullptr;
			if (EOS_SessionDetails_CopyInfo(Game, &About, &Info) != EOS_EResult::EOS_Success || !Info) return N;
			/* A game with another word than ours there is none of ours, or Epic has put an internet address in its place. Together leaves out what has no address. */
			if (Info->OwnerUserId && Info->HostAddress && FCStringAnsi::Strcmp(Info->HostAddress, HIDDEN) == 0) N.address = "relay:" + NameOf(Info->OwnerUserId);
			EOS_SessionDetails_Info_Release(Info);
			return N;
		}

		IEOSPlatformHandlePtr Platform;
		EOS_HConnect Connect = nullptr;
		EOS_HP2P Post = nullptr;
		EOS_ProductUserId Me = nullptr;        ///< Null: never signed in yet.
		EOS_NotificationId Asks = EOS_INVALID_NOTIFICATIONID, Closes = EOS_INVALID_NOTIFICATIONID, Expires = EOS_INVALID_NOTIFICATIONID;
		EOS_P2P_SocketId Socket = {};
		std::string Name, Trouble;
		std::vector<std::string> Lost;
		double Next = 0;                       ///< Not once more before this.
		bool bWanted = false, bBusy = false, bHosts = false;

		bool Alive() const { return Me && !bBare && EOS_Connect_GetLoginStatus(Connect, Me) == EOS_ELoginStatus::EOS_LS_LoggedIn; }
		bool Ours(const EOS_P2P_SocketId* Which) const { return Which && FCStringAnsi::Strcmp(Which->SocketName, Socket.SocketName) == 0; }
		static std::string NameOf(EOS_ProductUserId Who)
		{
			char Text[EOS_PRODUCTUSERID_MAX_LENGTH + 1] = {};
			int32_t Size = sizeof Text;
			return EOS_ProductUserId_ToString(Who, Text, &Size) == EOS_EResult::EOS_Success ? std::string(Text) : std::string();
		}

		void Fail(const TCHAR* Where, EOS_EResult Result)
		{
			bBusy = false;
			Next = FPlatformTime::Seconds() + AGAIN;
			/* No code and no name of a player goes into the log. */
			UE_LOG(LogTemp, Warning, TEXT("Riverfold: Epic's relay: %s: %s"), Where, UTF8_TO_TCHAR(EOS_EResult_ToString(Result)));
			if (Result == EOS_EResult::EOS_NoConnection || Result == EOS_EResult::EOS_TimedOut) Trouble = "Epic's relay cannot be reached. Is this computer online?";
			else if (Result == EOS_EResult::EOS_InvalidCredentials || Result == EOS_EResult::EOS_AccessDenied) Trouble = "Epic's relay does not know this version of the game.";
			else Trouble = "Epic's relay does not work at the moment.";
		}
		bool MakePlatform()
		{
			if (Platform) return true;
			IEOSSDKManager* Library = IEOSSDKManager::Get();
			/* The plugin starts the library itself when it loads; UE 5.9 has no Initialize to call here. */
			const EOS_EResult Result = Library && Library->IsInitialized() ? EOS_EResult::EOS_Success : EOS_EResult::EOS_NotConfigured;
			if (Result != EOS_EResult::EOS_Success) { Fail(TEXT("the library did not start"), Result); return false; }
			EOS_Platform_Options Game = {};
			Game.ApiVersion = EOS_PLATFORM_OPTIONS_API_LATEST;
			Game.ProductId = RV_EPIC_PRODUCT; Game.SandboxId = RV_EPIC_SANDBOX; Game.DeploymentId = RV_EPIC_DEPLOYMENT;
			Game.ClientCredentials.ClientId = RV_EPIC_CLIENT; Game.ClientCredentials.ClientSecret = RV_EPIC_SECRET;
			Game.Flags = EOS_PF_DISABLE_OVERLAY | EOS_PF_DISABLE_SOCIAL_OVERLAY | (GIsEditor ? EOS_PF_LOADING_IN_EDITOR : 0);
			Platform = Library->CreatePlatform(Game);
			if (!Platform) { Fail(TEXT("the codes were refused"), EOS_EResult::EOS_InvalidParameters); return false; }
			Connect = EOS_Platform_GetConnectInterface(*Platform);
			Post = EOS_Platform_GetP2PInterface(*Platform);
			Sessions = EOS_Platform_GetSessionsInterface(*Platform);
			ApplyCover();
			/* Room for a whole world while this computer is busy loading: what does not fit would be lost. */
			EOS_P2P_SetPacketQueueSizeOptions Room = {};
			Room.ApiVersion = EOS_P2P_SETPACKETQUEUESIZE_API_LATEST; Room.IncomingPacketQueueMaxSizeBytes = 64ull << 20; Room.OutgoingPacketQueueMaxSizeBytes = 4ull << 20;
			EOS_P2P_SetPacketQueueSize(Post, &Room);
			EOS_Connect_AddNotifyAuthExpirationOptions Hour = {};
			Hour.ApiVersion = EOS_CONNECT_ADDNOTIFYAUTHEXPIRATION_API_LATEST;
			Expires = EOS_Connect_AddNotifyAuthExpiration(Connect, &Hour, nullptr, &OnExpires);
			return true;
		}
		/** A name for this computer if it has none, then in with that name. */
		void SignIn()
		{
			if (!MakePlatform()) return;
			if (bBare) { ApplyCover(); if (bBare) return; }
			bBusy = true;
			if (Me) { Login(); return; }
			EOS_Connect_CreateDeviceIdOptions Device = {};
			Device.ApiVersion = EOS_CONNECT_CREATEDEVICEID_API_LATEST; Device.DeviceModel = "PC";
			EOS_Connect_CreateDeviceId(Connect, &Device, nullptr, &OnDevice);
		}
		void Login()
		{
			EOS_Connect_Credentials How = {};
			How.ApiVersion = EOS_CONNECT_CREDENTIALS_API_LATEST; How.Type = EOS_EExternalCredentialType::EOS_ECT_DEVICEID_ACCESS_TOKEN;
			EOS_Connect_UserLoginInfo Who = {};
			Who.ApiVersion = EOS_CONNECT_USERLOGININFO_API_LATEST; Who.DisplayName = "Player"; // Epic wants a name here. Never the real one.
			EOS_Connect_LoginOptions In = {};
			In.ApiVersion = EOS_CONNECT_LOGIN_API_LATEST; In.Credentials = &How; In.UserLoginInfo = &Who;
			EOS_Connect_Login(Connect, &In, nullptr, &OnLogin);
		}
		void Signed(EOS_ProductUserId Id)
		{
			bBusy = false;
			Trouble.clear();
			if (Me) return; // For another hour.
			Me = Id; Name = NameOf(Id);
			EOS_P2P_AddNotifyPeerConnectionRequestOptions Ask = {};
			Ask.ApiVersion = EOS_P2P_ADDNOTIFYPEERCONNECTIONREQUEST_API_LATEST; Ask.LocalUserId = Me; Ask.SocketId = &Socket;
			Asks = EOS_P2P_AddNotifyPeerConnectionRequest(Post, &Ask, nullptr, &OnAsks);
			EOS_P2P_AddNotifyPeerConnectionClosedOptions Close = {};
			Close.ApiVersion = EOS_P2P_ADDNOTIFYPEERCONNECTIONCLOSED_API_LATEST; Close.LocalUserId = Me; Close.SocketId = &Socket;
			Closes = EOS_P2P_AddNotifyPeerConnectionClosed(Post, &Close, nullptr, &OnCloses);
			UE_LOG(LogTemp, Display, TEXT("Riverfold: Epic's relay: signed in, and the name has %d letters"), int32(Name.size()));
		}

		/* What Epic answers. A call that the library tries again by itself is not over yet. */
		static bool Over(EOS_EResult Result) { return GEpic && EOS_EResult_IsOperationComplete(Result) == EOS_TRUE; }
		static void EOS_CALL OnDevice(const EOS_Connect_CreateDeviceIdCallbackInfo* Data)
		{
			if (!Over(Data->ResultCode)) return;
			if (Data->ResultCode == EOS_EResult::EOS_Success || Data->ResultCode == EOS_EResult::EOS_DuplicateNotAllowed) GEpic->Login(); // Or it had a name already.
			else GEpic->Fail(TEXT("no name for this computer"), Data->ResultCode);
		}
		static void EOS_CALL OnLogin(const EOS_Connect_LoginCallbackInfo* Data)
		{
			if (!Over(Data->ResultCode)) return;
			if (Data->ResultCode == EOS_EResult::EOS_Success) { GEpic->Signed(Data->LocalUserId); return; }
			if (Data->ResultCode != EOS_EResult::EOS_InvalidUser || !Data->ContinuanceToken) { GEpic->Fail(TEXT("not signed in"), Data->ResultCode); return; }
			EOS_Connect_CreateUserOptions First = {}; // The first time on this computer.
			First.ApiVersion = EOS_CONNECT_CREATEUSER_API_LATEST; First.ContinuanceToken = Data->ContinuanceToken;
			EOS_Connect_CreateUser(GEpic->Connect, &First, nullptr, &OnUser);
		}
		static void EOS_CALL OnUser(const EOS_Connect_CreateUserCallbackInfo* Data)
		{
			if (!Over(Data->ResultCode)) return;
			if (Data->ResultCode == EOS_EResult::EOS_Success) GEpic->Signed(Data->LocalUserId);
			else GEpic->Fail(TEXT("no player made"), Data->ResultCode);
		}
		static void EOS_CALL OnPosted(const EOS_Sessions_UpdateSessionCallbackInfo* Data)
		{
			if (!Over(Data->ResultCode)) return;
			GEpic->bPosting = false;
			if (Data->ResultCode == EOS_EResult::EOS_Success) { if (!GEpic->bMade) UE_LOG(LogTemp, Display, TEXT("Riverfold: Epic's list of games: the own game is on it")); GEpic->bMade = true; GEpic->ListTrouble.clear(); if (!GEpic->bOnList) GEpic->bChanged = true; return; }
			GEpic->ListFails(TEXT("the own game was not taken"), Data->ResultCode);
			/* Perhaps Epic has forgotten it. From the beginning, then. */
			GEpic->WriteAgain();
			GEpic->bPosting = true;
			EOS_Sessions_DestroySession(GEpic->Sessions, &Away(), nullptr, &OnGone);
		}
		static void EOS_CALL OnGone(const EOS_Sessions_DestroySessionCallbackInfo* Data)
		{
			if (EOS_EResult_IsOperationComplete(Data->ResultCode) != EOS_TRUE) return;
			bGone = true;
			UE_LOG(LogTemp, Display, TEXT("Riverfold: Epic's list of games: the own game is taken off: %s"), UTF8_TO_TCHAR(EOS_EResult_ToString(Data->ResultCode)));
			if (GEpic) { GEpic->bPosting = GEpic->bMade = false; GEpic->bChanged = GEpic->bOnList; }
		}
		static void EOS_CALL OnFound(const EOS_SessionSearch_FindCallbackInfo* Data)
		{
			if (!Over(Data->ResultCode) || !GEpic->Search) return;
			GEpic->bLooked = true;
			if (Data->ResultCode != EOS_EResult::EOS_Success && Data->ResultCode != EOS_EResult::EOS_NotFound) { GEpic->EndSearch(); GEpic->ListFails(TEXT("no answer to the search"), Data->ResultCode); return; }
			if (!GEpic->bOnList) GEpic->ListTrouble.clear();
			GEpic->Games.clear();
			EOS_SessionSearch_GetSearchResultCountOptions Many = {};
			Many.ApiVersion = EOS_SESSIONSEARCH_GETSEARCHRESULTCOUNT_API_LATEST;
			const uint32_t Count = EOS_SessionSearch_GetSearchResultCount(GEpic->Search, &Many);
			for (uint32_t i = 0; i < Count; i++)
			{
				EOS_SessionSearch_CopySearchResultByIndexOptions Which = {};
				Which.ApiVersion = EOS_SESSIONSEARCH_COPYSEARCHRESULTBYINDEX_API_LATEST; Which.SessionIndex = i;
				EOS_HSessionDetails Game = nullptr;
				if (EOS_SessionSearch_CopySearchResultByIndex(GEpic->Search, &Which, &Game) != EOS_EResult::EOS_Success || !Game) continue;
				GEpic->Games.push_back(Read(Game));
				EOS_SessionDetails_Release(Game);
			}
			GEpic->EndSearch();
			static uint32_t Told = UINT32_MAX;
			const int32 Bad = int32(std::count_if(GEpic->Games.begin(), GEpic->Games.end(), [](const rv::online::Notice& N) { return N.address.empty(); }));
			if (Told != Count) UE_LOG(LogTemp, Display, TEXT("Riverfold: Epic's list of games: %d found, %d of them without our word for the address"), int32(Count), Bad);
			Told = Count;
		}
		static void EOS_CALL OnExpires(const EOS_Connect_AuthExpirationCallbackInfo*) { if (GEpic && !GEpic->bBusy) GEpic->SignIn(); }
		static void EOS_CALL OnAsks(const EOS_P2P_OnIncomingConnectionRequestInfo* Data)
		{
			/* Who gets no answer doesn't learn the address of this home. */
			if (!GEpic || GEpic->bBare || !GEpic->bHosts || !GEpic->Ours(Data->SocketId)) return;
			EOS_P2P_AcceptConnectionOptions Yes = {};
			Yes.ApiVersion = EOS_P2P_ACCEPTCONNECTION_API_LATEST; Yes.LocalUserId = Data->LocalUserId; Yes.RemoteUserId = Data->RemoteUserId; Yes.SocketId = Data->SocketId;
			EOS_P2P_AcceptConnection(GEpic->Post, &Yes);
		}
		static void EOS_CALL OnCloses(const EOS_P2P_OnRemoteConnectionClosedInfo* Data)
		{
			if (!GEpic || Data->Reason == EOS_EConnectionClosedReason::EOS_CCR_ClosedByLocalUser) return;
			UE_LOG(LogTemp, Display, TEXT("Riverfold: Epic's relay: a line has ended, reason %d"), int32(Data->Reason)); // The numbers: EOS_EConnectionClosedReason.
			GEpic->Lost.push_back(NameOf(Data->RemoteUserId));
		}
	};
}

void RvRelay(rvui::Together& Together)
{
	Together.board = std::make_shared<FEpic>();
	Together.bridge = std::make_unique<rv::online::Bridge>(std::make_unique<rvui::Doorman>(Together.board));
	if (FParse::Param(FCommandLine::Get(), TEXT("RvTryRelay"))) Together.bridge->Begin(); // For makers: signs in at once. The log says how that went.
}
#else
void RvRelay(rvui::Together&) {} // Built without the codes: the windows say nothing of a relay.
#endif

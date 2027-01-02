/* Epic's peer to peer service, for playing together where no router lets anybody in: the Service of rv/bridge.h. It only carries packets that Wire has encrypted already.
   A player needs no account at Epic: this computer gets a name there by itself, a "Device ID". Nothing goes to Epic before the player's yes (Wishes::relay).
   The codes of the game are never in git: Docs/connection.md, "The codes for Epic". Everything here is on the thread of the game: the plugin EOSShared lets the library work each frame. */
#include "RvEvening.h"
#include "rv/bridge.h"
#include "Misc/CommandLine.h"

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

namespace
{
	constexpr double AGAIN = 30;               ///< Seconds until it tries once more by itself.
	static_assert(rv::online::Bridge::PACKET <= EOS_P2P_MAX_PACKET_SIZE);

	class FEpic* GEpic = nullptr;              ///< The one that is here. Answers of Epic can come after it has gone.

	class FEpic final : public rv::online::Service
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
			if (!Me) return false;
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

	private:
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

		bool Alive() const { return Me && EOS_Connect_GetLoginStatus(Connect, Me) == EOS_ELoginStatus::EOS_LS_LoggedIn; }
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
		static void EOS_CALL OnExpires(const EOS_Connect_AuthExpirationCallbackInfo*) { if (GEpic && !GEpic->bBusy) GEpic->SignIn(); }
		static void EOS_CALL OnAsks(const EOS_P2P_OnIncomingConnectionRequestInfo* Data)
		{
			/* Who gets no answer doesn't learn the address of this home. */
			if (!GEpic || !GEpic->bHosts || !GEpic->Ours(Data->SocketId)) return;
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

std::unique_ptr<rv::online::Bridge> RvRelay()
{
	auto Bridge = std::make_unique<rv::online::Bridge>(std::make_unique<FEpic>());
	if (FParse::Param(FCommandLine::Get(), TEXT("RvTryRelay"))) Bridge->Begin(); // For makers: signs in at once. The log says how that went.
	return Bridge;
}
#else
std::unique_ptr<rv::online::Bridge> RvRelay() { return nullptr; } // Built without the codes: the windows say nothing of a relay.
#endif

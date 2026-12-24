#include "VMLobbyWire.h"
#include "VMLanAddress.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "SocketSubsystem.h"
#include "Sockets.h"

#if PLATFORM_WINDOWS
#include "Windows/AllowWindowsPlatformTypes.h"
THIRD_PARTY_INCLUDES_START
#include <winsock2.h>
#include <iphlpapi.h>
#include <bcrypt.h>
THIRD_PARTY_INCLUDES_END
#include "Windows/HideWindowsPlatformTypes.h"
#endif

namespace VMLobbyProtocol
{
constexpr int32 DiscoveryPort=47837;
constexpr uint32 Local=0x7f000001u;
enum EMessage : uint8 { BrowseRequest=1, Advert, InviteRequest, Challenge, Proof, Admission };

// All fields have byte alignment. Upper byte first for the gameplay port.
// A versioned, fixed-size envelope keeps packet handling bounded. Discovery
// queries contain only a random client nonce. Invite proof is unicast.
struct FNonce
{
    uint8 Bytes[16]={};
    bool operator==(const FNonce& Other) const {return FMemory::Memcmp(Bytes,Other.Bytes,16)==0;}
    FString Text() const {return BytesToHex(Bytes,16);}
    bool Generate()
    {
#if PLATFORM_WINDOWS
        return BCryptGenRandom(nullptr,Bytes,16,BCRYPT_USE_SYSTEM_PREFERRED_RNG)>=0;
#else
        return false;
#endif
    }
};
struct FPacket
{
    // FVMFoe now replicates reaction state. Keep earlier game builds out
    // of both the lobby list and the invite flow.
    uint8 Tag[6]={'V','M','L','A','N',2};
    uint8 Kind=0,Players=0,High=0,Low=0;
    FNonce Client,Host,Lobby,Ticket;
    uint8 Signature[32]={};

    // Windows CNG HMAC-SHA256. Proof and admission have distinct message
    // types. Both bind the two fresh challenges and all payload fields.
    bool Sign(const FString& Code)
    {
#if PLATFORM_WINDOWS
        if(Code.Len()!=8) return false;
        uint8 Key[8];
        for(int I=0;I<8;++I) Key[I]=uint8(Code[I]);
        BCRYPT_ALG_HANDLE Provider=nullptr;
        if(BCryptOpenAlgorithmProvider(&Provider,BCRYPT_SHA256_ALGORITHM,nullptr,BCRYPT_ALG_HANDLE_HMAC_FLAG)<0)
            return false;
        BCRYPT_HASH_HANDLE Hash=nullptr;
        const bool OK=BCryptCreateHash(Provider,&Hash,nullptr,0,Key,sizeof(Key),0)>=0 &&
            BCryptHashData(Hash,reinterpret_cast<uint8*>(this),offsetof(FPacket,Signature),0)>=0 &&
            BCryptFinishHash(Hash,Signature,sizeof(Signature),0)>=0;
        if(Hash) BCryptDestroyHash(Hash);
        BCryptCloseAlgorithmProvider(Provider,0);
        return OK;
#else
        return false;
#endif
    }
    bool Verified(const FString& Code) const
    {
        FPacket Expected=*this;
        if(!Expected.Sign(Code)) return false;
        uint32 Difference=0;
        for(int I=0;I<32;++I) Difference|=Expected.Signature[I]^Signature[I];
        return Difference==0;
    }
};
static_assert(sizeof(FPacket)==106);

FString GenerateCode()
{
    FString Result;
    FNonce Entropy;
    while(Result.Len()<8)
    {
        if(!Entropy.Generate()) return {};
        for(uint8 Digit:Entropy.Bytes)
        {
            if(Digit<250) Result.AppendChar(TCHAR('0'+Digit%10));
            if(Result.Len()==8) break;
        }
    }
    return Result;
}

FString DisplayName(const FNonce& Id)
{
    static constexpr const TCHAR* Callsigns[]={TEXT("Sol"),TEXT("Aurora"),TEXT("Meridian"),TEXT("Horizon"),
        TEXT("Kestrel"),TEXT("Drift"),TEXT("Nova"),TEXT("Eclipse"),TEXT("Vesper"),TEXT("Atlas"),
        TEXT("Orbit"),TEXT("Zenith"),TEXT("Photon"),TEXT("Echo"),TEXT("Helix"),TEXT("Vega")};
    return FString::Printf(TEXT("%s %02X%02X"),Callsigns[Id.Bytes[0]%16],int(Id.Bytes[1]),int(Id.Bytes[2]));
}

// Windows may only send a global broadcast through the preferred interface.
// Use directed broadcasts on each active local prefix, including link-local.
TArray<uint32> Targets(bool bLocal)
{
    TArray<uint32> Result;
    Result.Add(Local);
    if(bLocal) return Result;
#if PLATFORM_WINDOWS
    const ULONG Flags=GAA_FLAG_SKIP_ANYCAST|GAA_FLAG_SKIP_MULTICAST|GAA_FLAG_SKIP_DNS_SERVER|GAA_FLAG_SKIP_FRIENDLY_NAME;
    ULONG Size=0;
    if(GetAdaptersAddresses(AF_INET,Flags,nullptr,nullptr,&Size)==ERROR_BUFFER_OVERFLOW && Size && Size<=1024*1024)
    {
        TArray<uint8> Buffer;
        Buffer.SetNumUninitialized(int32(Size));
        auto* First=reinterpret_cast<PIP_ADAPTER_ADDRESSES>(Buffer.GetData());
        if(GetAdaptersAddresses(AF_INET,Flags,nullptr,First,&Size)==ERROR_SUCCESS)
        {
            for(auto* A=First;A && Result.Num()<32;A=A->Next)
            {
                if(A->OperStatus!=IfOperStatusUp || A->IfType==IF_TYPE_SOFTWARE_LOOPBACK) continue;
                for(auto* U=A->FirstUnicastAddress;U && Result.Num()<32;U=U->Next)
                {
                    const int Bits=U->OnLinkPrefixLength;
                    if(Bits<=0 || Bits>=31 || !U->Address.lpSockaddr || U->Address.lpSockaddr->sa_family!=AF_INET) continue;
                    const auto* P=reinterpret_cast<const sockaddr_in*>(U->Address.lpSockaddr);
                    const uint8* B=reinterpret_cast<const uint8*>(&P->sin_addr);
                    FVMLan Ip;
                    for(int I=0;I<4;++I) Ip.Octets[I]=B[I];
                    if(!Ip.Allowed() || B[0]==127) continue;
                    const uint32 Address=(uint32(B[0])<<24)|(uint32(B[1])<<16)|(uint32(B[2])<<8)|B[3];
                    Result.AddUnique(Address|(0xffffffffu>>Bits));
                }
            }
        }
    }
#endif
    if(Result.Num()==1) Result.Add(0xffffffffu);
    return Result;
}

struct FGrant
{
    FString Address;
    int32 Port=0;
    FNonce Client,Host,Ticket;
    double Expires=0;
    bool Ready=false;
};
}
using namespace VMLobbyProtocol;

struct FVMLobbyWire::FState
{
    ISocketSubsystem* System=nullptr;
    FUniqueSocket Socket;
    bool bServer=false,bLocal=false;
    int32 Port=0,Players=0;
    FString HostCode,Callsign;
    FNonce Id;
    TArray<FGrant> Grants;

    TArray<uint32> Destinations;
    TArray<FVMListing> Rooms;
    FNonce Search,Request;
    double NextSearch=0,NextRequest=0,Timeout=0;
    FString PendingCode,PendingTicket;
    FVMListing Result;

    int32 Channel() const {return DiscoveryPort+int32(bLocal);}
    void Send(const FPacket& Message,const FInternetAddr& Destination)
    {
        int32 Sent=0;
        Socket->SendTo(reinterpret_cast<const uint8*>(&Message),sizeof(Message),Sent,Destination);
    }
    void Query(uint8 Kind,const FNonce& Nonce)
    {
        FPacket Message;
        Message.Kind=Kind;
        Message.Client=Nonce;
        auto Destination=System->CreateInternetAddr(FNetworkProtocolTypes::IPv4);
        for(uint32 Ip:Destinations)
        {
            Destination->SetIp(Ip);
            Destination->SetPort(Channel());
            Send(Message,*Destination);
        }
    }
    void Answer(const FPacket& Message,const FInternetAddr& From,const FString& Address,double Now)
    {
        FPacket Reply;
        Reply.Client=Message.Client;
        if(HostCode.IsEmpty())
        {
            if(Message.Kind!=BrowseRequest) return;
            Reply.Kind=Advert;
        }
        else if(Message.Kind==InviteRequest)
        {
            // No listing or gameplay endpoint is included in this response.
            // A retry uses the same grant, and a consumed one is never reused.
            FGrant* G=Grants.FindByPredicate([&](const FGrant& X){
                return X.Address==Address && X.Port==From.GetPort() && X.Client==Message.Client;
            });
            if(!G)
            {
                if(Grants.Num()>=64) return;
                FNonce HostNonce;
                if(!HostNonce.Generate()) return;
                G=&Grants.AddDefaulted_GetRef();
                G->Address=Address;
                G->Port=From.GetPort();
                G->Client=Message.Client;
                G->Host=HostNonce;
                G->Expires=Now+5.;
            }
            Reply.Kind=Challenge;
            Reply.Host=G->Host;
            Send(Reply,From);
            return;
        }
        else if(Message.Kind==Proof)
        {
            FGrant* G=Grants.FindByPredicate([&](const FGrant& X){
                return X.Address==Address && X.Port==From.GetPort() && X.Client==Message.Client && X.Host==Message.Host;
            });
            if(!G || !Message.Verified(HostCode)) return;
            if(!G->Ready)
            {
                if(!G->Ticket.Generate()) return;
                G->Ready=true;
                G->Expires=Now+30.;
            }
            Reply.Kind=Admission;
            Reply.Host=G->Host;
            Reply.Ticket=G->Ticket;
        }
        else return;
        Reply.Lobby=Id;
        Reply.Players=uint8(Players);
        Reply.High=uint8(Port>>8);
        Reply.Low=uint8(Port&255);
        if(Reply.Kind==Admission && !Reply.Sign(HostCode)) return;
        Send(Reply,From);
    }

    void Receive(const FPacket& Message,const FInternetAddr& From,const FString& Address,double Now)
    {
        if(From.GetPort()!=Channel()) return;
        if(Message.Kind==Advert)
        {
            if(!(Message.Client==Search)) return;
        }
        else
        {
            if(PendingCode.IsEmpty() || !(Message.Client==Request)) return;
            if(Message.Kind==Challenge)
            {
                FPacket Response;
                Response.Kind=Proof;
                Response.Client=Request;
                Response.Host=Message.Host;
                if(Response.Sign(PendingCode)) Send(Response,From);
                return;
            }
            if(Message.Kind!=Admission || !Message.Verified(PendingCode)) return;
        }
        const int32 HostPort=(int32(Message.High)<<8)|Message.Low;
        if(HostPort<1024 || Message.Players<1 || Message.Players>=4) return;
        FVMListing Room;
        Room.Id=Message.Lobby.Text();
        Room.Name=DisplayName(Message.Lobby);
        Room.Address=Address;
        Room.Players=Message.Players;
        Room.Port=HostPort;
        Room.LastSeen=Now;
        if(Message.Kind==Admission)
        {
            PendingTicket=Message.Ticket.Text();
            PendingCode.Reset();
            Result=MoveTemp(Room);
            return;
        }
        // Keep the initial order while the user navigates. One machine may
        // answer via several adapters, including loopback.
        auto* Match=Rooms.FindByPredicate([&](const FVMListing& R){
            return R.Id==Room.Id || (R.Address==Address && R.Port==HostPort);
        });
        if(Match)
        {
            if(Match->Id==Room.Id && Match->Address==TEXT("127.0.0.1")) Room.Address=Match->Address;
            *Match=MoveTemp(Room);
        }
        else if(Rooms.Num()<64) Rooms.Add(MoveTemp(Room));
    }
};

FVMLobbyWire::FVMLobbyWire() : State(MakeUnique<FState>()) {}
FVMLobbyWire::~FVMLobbyWire()=default;

void FVMLobbyWire::Stop()
{
    State=MakeUnique<FState>();
    Failure.Reset();
}

bool FVMLobbyWire::Open(bool bHost)
{
    Stop();
    auto& W=*State;
    W.System=ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
    FString Scenario;
    W.bLocal=FParse::Param(FCommandLine::Get(),TEXT("VMLobbyLoopback")) ||
        FParse::Value(FCommandLine::Get(),TEXT("VMLobbyTest="),Scenario);
    W.bServer=bHost;
    if(W.System) W.Socket=W.System->CreateUniqueSocket(NAME_DGram,TEXT("Voidmarch LAN"),FNetworkProtocolTypes::IPv4);
    if(!W.Socket || !W.Socket->SetNonBlocking(true) || (!bHost && !W.bLocal && !W.Socket->SetBroadcast(true)))
    {
        W.Socket.Reset();
        Failure=TEXT("Could not open a local network socket.");
        return false;
    }
    auto Bind=W.System->CreateInternetAddr(FNetworkProtocolTypes::IPv4);
    Bind->SetIp(W.bLocal?Local:0u);
    Bind->SetPort(bHost?W.Channel():0);
    if(!W.Socket->Bind(*Bind))
    {
        W.Socket.Reset();
        Failure=bHost?FString::Printf(TEXT("LAN discovery needs UDP port %d. Check for another host."),W.Channel()):
            FString(TEXT("Could not start a lobby search."));
        return false;
    }
    return true;
}

bool FVMLobbyWire::Host(int32 Port,bool bPrivate)
{
    if(Port<1024 || Port>65535)
    {
        Failure=TEXT("Game port unavailable.");
        return false;
    }
    FNonce Session;
    FString Secret;
    if(bPrivate) do {Secret=GenerateCode();} while(!Secret.IsEmpty() && Secret==State->HostCode);
    if(!Session.Generate() || (bPrivate && Secret.IsEmpty()))
    {
        Failure=TEXT("Could not create a lobby. Try again.");
        return false;
    }
    if((!State->bServer || !State->Socket) && !Open(true)) return false;
    State->Grants.Reset();
    State->Id=Session;
    State->Callsign=DisplayName(Session);
    State->Port=Port;
    State->HostCode=MoveTemp(Secret);
    Failure.Reset();
    return true;
}

const FString& FVMLobbyWire::Name() const {return State->Callsign;}
const FString& FVMLobbyWire::Code() const {return State->HostCode;}

bool FVMLobbyWire::Consume(const FString& Address,const FString& Ticket)
{
    if(!State->bServer || State->HostCode.IsEmpty() || Ticket.Len()!=32) return false;
    FString Ip=Address;
    Ip.RemoveFromStart(TEXT("["));
    Ip.RemoveFromStart(TEXT("::ffff:"),ESearchCase::IgnoreCase);
    int32 Cut=0;
    if(Ip.FindChar(']',Cut) || Ip.FindChar(':',Cut)) Ip.LeftInline(Cut);
    FVMLan Source;
    if(!VM::ParseAddress(Source,Ip)) return false;
    const double Now=FPlatformTime::Seconds();
    auto& Grants=State->Grants;
    const int32 Index=Grants.IndexOfByPredicate([&](const FGrant& G){
        return G.Ready && G.Expires>Now && G.Address==Ip && G.Ticket.Text()==Ticket;
    });
    if(Index==INDEX_NONE) return false;
    Grants.RemoveAtSwap(Index);
    return true;
}

bool FVMLobbyWire::Browse()
{
    if(!Open(false)) return false;
    Refresh();
    return Failure.IsEmpty();
}

void FVMLobbyWire::Refresh()
{
    auto& W=*State;
    if(!W.Socket || W.bServer) return;
    W.Destinations=Targets(W.bLocal);
    W.PendingCode.Reset();
    W.PendingTicket.Reset();
    W.NextSearch=0;
    Failure.Reset();
    Tick();
}

const TArray<FVMListing>& FVMLobbyWire::Listings() const {return State->Rooms;}
bool FVMLobbyWire::Resolving() const {return !State->PendingCode.IsEmpty();}
bool FVMLobbyWire::Resolve(const FString& Secret)
{
    if((!State->Socket || State->bServer) && !Browse()) return false;
    auto& W=*State;
    W.PendingCode.Reset();
    W.PendingTicket.Reset();
    Failure=TEXT("Enter all eight digits.");
    if(Secret.Len()!=8) return false;
    for(TCHAR Digit:Secret) if(Digit<'0' || Digit>'9') return false;
    if(!W.Request.Generate())
    {
        Failure=TEXT("Could not start an invite search.");
        return false;
    }
    W.PendingCode=Secret;
    W.Timeout=FPlatformTime::Seconds()+4.;
    W.NextRequest=0;
    Failure.Reset();
    Tick();
    return true;
}

bool FVMLobbyWire::TakeInvite(FVMListing& Out,FString& Ticket)
{
    if(State->PendingTicket.IsEmpty()) return false;
    Out=MoveTemp(State->Result);
    Ticket=MoveTemp(State->PendingTicket);
    return true;
}

void FVMLobbyWire::Tick(int32 Players,bool bJoinable)
{
    auto& W=*State;
    if(!W.Socket) return;
    const double Now=FPlatformTime::Seconds();
    const bool OpenRoom=bJoinable && Players>=1 && Players<4;
    if(W.bServer)
    {
        W.Players=Players;
        W.Grants.RemoveAll([&](const FGrant& G){return !OpenRoom || G.Expires<=Now;});
    }
    else
    {
        W.Rooms.RemoveAll([&](const FVMListing& R){return Now-R.LastSeen>=3.5;});
        if(Now>=W.NextSearch)
        {
            if(W.Search.Generate()) W.Query(BrowseRequest,W.Search);
            else Failure=TEXT("Could not refresh lobbies.");
            W.NextSearch=Now+1.;
        }
        if(Resolving())
        {
            if(Now>=W.Timeout)
            {
                W.PendingCode.Reset();
                Failure=TEXT("No open lobby found. Check the code and local network.");
            }
            else if(Now>=W.NextRequest)
            {
                W.Query(InviteRequest,W.Request);
                W.NextRequest=Now+.6;
            }
        }
    }
    const FPacket Version;
    auto From=W.System->CreateInternetAddr(FNetworkProtocolTypes::IPv4);
    for(int I=0;I<24;++I)
    {
        // An extra byte distinguishes an overlong datagram from a valid one.
        uint8 Data[sizeof(FPacket)+1];
        int32 Count=0;
        if(!W.Socket->RecvFrom(Data,sizeof(Data),Count,*From) || Count<=0) break;
        if(Count!=sizeof(FPacket) || FMemory::Memcmp(Data,Version.Tag,sizeof(Version.Tag))!=0) continue;
        if(W.bServer && !OpenRoom) continue;
        const FString Address=From->ToString(false);
        FVMLan Parsed;
        if(!VM::ParseAddress(Parsed,Address) || (W.bLocal && Address!=TEXT("127.0.0.1"))) continue;
        FPacket Message;
        FMemory::Memcpy(&Message,Data,sizeof(Message));
        if(W.bServer) W.Answer(Message,*From,Address,Now);
        else W.Receive(Message,*From,Address,Now);
    }
}

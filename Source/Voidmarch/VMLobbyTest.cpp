#include "VMGame.h"
#if !UE_BUILD_SHIPPING
#include "VMLobbyLayout.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerController.h"
#include "Misc/FileHelper.h"
#include "UnrealClient.h"

// Tools/TestLobbies.ps1 starts a fresh pair of processes for each visibility.
// All successful connections go through the same actions the menus dispatch.
namespace VMLobbyChecks
{
using namespace VMLobbyLayout;

static bool IsCode(const FString& Value)
{
    if(Value.Len()!=8) return false;
    for(TCHAR C:Value) if(C<'0' || C>'9') return false;
    return true;
}

struct FSession
{
    FString Role,Shared,OldCode,NewCode;
    int32 Port=0,Step=0;
    double Since=0;
    bool bHost=false,bPrivate=false,bDone=false,bCapture=false;

    FSession()
    {
        FString Directory,Token,Bind;
        FGuid Id;
        const TCHAR* Args=FCommandLine::Get();
        FParse::Value(Args,TEXT("VMLobbyTest="),Role);
        FParse::Value(Args,TEXT("UserDir="),Directory);
        FParse::Value(Args,TEXT("saveddirsuffix="),Token);
        FParse::Value(Args,TEXT("multihome="),Bind);
        FParse::Value(Args,TEXT("VMHostPort="),Port);
        FPaths::NormalizeDirectoryName(Directory);
        Shared=FPaths::GetPath(Directory);
        bHost=Role.EndsWith(TEXT("-host"));
        bPrivate=Role.StartsWith(TEXT("private-"));
        bCapture=FParse::Param(Args,TEXT("VMPictures"));
        const FString Phase=bPrivate?TEXT("private"):TEXT("public");
        if(!FGuid::ParseExact(Token,EGuidFormats::Digits,Id) || !Id.IsValid() ||
            FPaths::GetCleanFilename(FPaths::GetPath(Shared))!=Token ||
            FPaths::GetCleanFilename(Shared)!=Phase || FPaths::GetCleanFilename(Directory)!=Role ||
            Bind!=TEXT("127.0.0.1") || !FParse::Param(Args,TEXT("VMLobbyLoopback")) ||
            Port<1024 || Port>65535 || (Role!=Phase+TEXT("-host") && Role!=Phase+TEXT("-guest") &&
            Role!=TEXT("private-denied"))) Fail(TEXT("use TestLobbies.ps1 with isolated profiles"));
        Next(0);
    }

    void Next(int32 Stage)
    {
        Step=Stage;
        Since=FPlatformTime::Seconds();
    }

    void Fail(const TCHAR* Why)
    {
        UE_LOG(LogTemp,Error,TEXT("VM LOBBY FAIL %s step=%d %s"),*Role,Step,Why);
        bDone=true;
        FPlatformMisc::RequestExitWithStatus(false,1);
    }

    void Pass()
    {
        UE_LOG(LogTemp,Display,TEXT("VM LOBBY PASS %s"),*Role);
        bDone=true;
        FPlatformMisc::RequestExitWithStatus(false,0);
    }

    void Capture(const TCHAR* Name) const
    {
        if(bCapture) FScreenshotRequest::RequestScreenshot(Shared/Name,false,false);
    }

    // Exercise the on-screen keypad, including leading zeros and clearing.
    static bool Type(AVMPilot& P,const FString& Value)
    {
        P.Choose(Clear);
        for(TCHAR C:Value)
        {
            P.Selected=C=='0'?Key0:Key1+C-'1';
            P.Choose(P.Selected);
        }
        return P.Invite==Value;
    }

    void Host(AVMPilot& P,double Age)
    {
        const auto& Lobby=P.State->Lobby;
        if(!Step)
        {
            if(P.GetNetMode()!=NM_Standalone || Lobby.Mode || !Lobby.Code.IsEmpty() ||
                P.Screen!=VM::Title) return Fail(TEXT("offline default"));
            P.Choose(3);
            if(P.Screen!=VM::HostLobby) return Fail(TEXT("host menu"));
            P.Selected=bPrivate?1:2;
            P.Choose(P.Selected);
            Next(1);
            return;
        }
        if(Step==1 && Age>.5)
        {
            if(P.GetNetMode()!=NM_ListenServer || Lobby.Mode!=(bPrivate?1:2) ||
                Lobby.Name.IsEmpty()) return Fail(TEXT("enable host"));
            if(bPrivate)
            {
                OldCode=Lobby.Code;
                if(!IsCode(OldCode)) return Fail(TEXT("initial invite"));
                Capture(TEXT("Private-host.png"));
            }
            else
            {
                if(!Lobby.Code.IsEmpty()) return Fail(TEXT("public code present"));
                P.Choose(0);
            }
            Next(2);
            return;
        }
        if(Step==2 && Age>.5)
        {
            if(bPrivate)
            {
                P.Choose(Regenerate);
                NewCode=Lobby.Code;
                if(!IsCode(NewCode) || NewCode==OldCode) return Fail(TEXT("invite rotation"));
                // Never put either code in the command line or a log.
                if(!FFileHelper::SaveStringToFile(OldCode+NewCode,*(Shared/TEXT("Invite.tmp")),
                    FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)) return Fail(TEXT("invite fixture"));
            }
            else
            {
                if(P.GetNetMode()!=NM_Standalone || Lobby.Mode || !Lobby.Code.IsEmpty())
                    return Fail(TEXT("offline did not close listener"));
                UE_LOG(LogTemp,Display,TEXT("VM LOBBY offline listener closed"));
                P.Choose(2);
            }
            P.Choose(Continue);
            if(P.Screen!=VM::None || P.GetNetMode()!=NM_ListenServer || Lobby.Mode!=(bPrivate?1:2))
                return Fail(TEXT("return to orbital base"));
            UE_LOG(LogTemp,Display,TEXT("VM LOBBY READY %s"),*Role);
            Next(3);
            return;
        }
        if(Step!=3) return;
        const auto Team=P.State->Team();
        if(Team.Num()>2) return Fail(TEXT("unexpected guest"));
        if(Team.Num()==2 && P.State->Run.Stage==VM::Base)
        {
            for(auto* Other:Team)
                if(Other!=&P && !Other->Participant.IsEmpty())
                {
                    if(!FFileHelper::SaveStringToFile(TEXT("Ready"),*(Shared/TEXT("Identified.tmp"))))
                        return Fail(TEXT("host receipt"));
                    UE_LOG(LogTemp,Display,TEXT("VM LOBBY host identified guest"));
                    Next(4);
                }
        }
    }

    void Guest(AVMPilot& P,double Age)
    {
        const auto& Lobby=P.State->Lobby;
        // PendingNetDriver alone can make a standalone pawn report NM_Client
        // before the server has even received the login. Only the replicated
        // pawn in the new world proves admission.
        if(Step==8)
        {
            if(P.HasAuthority() && P.GetNetMode()==NM_Standalone && P.Screen==VM::Title)
            {
                if(!FFileHelper::SaveStringToFile(TEXT("Left"),*(Shared/TEXT("Left.tmp"))))
                    return Fail(TEXT("leave receipt"));
                UE_LOG(LogTemp,Display,TEXT("VM LOBBY guest returned to title"));
                Pass();
            }
            return;
        }
        if(P.GetNetMode()==NM_Client && !P.HasAuthority())
        {
            if(Step!=6) return Fail(TEXT("unauthorized admission"));
            if(P.State->Run.Stage==VM::Base && P.State->Team().Num()==2 && !P.Participant.IsEmpty() &&
                FPaths::FileExists(Shared/TEXT("Identified.tmp")))
            {
                if(!FFileHelper::SaveStringToFile(TEXT("Joined"),*(Shared/TEXT("Connected.tmp"))))
                    return Fail(TEXT("join receipt"));
                Next(8);
                if(!bPrivate)
                {
                    P.Menu(VM::Pause);
                    P.Choose(VM::ReturnToBase);
                }
            }
            return;
        }
        if(!Step)
        {
            if(P.Screen!=VM::Title) return Fail(TEXT("missing title"));
            if(Role==TEXT("private-denied"))
            {
                // This is the sole direct connection. The real host must
                // reject direct travel even when the guest knows the port.
                auto* PC=Cast<APlayerController>(P.GetController());
                if(!PC || !GEngine) return Fail(TEXT("connection setup"));
                GEngine->OnNetworkFailure().AddLambda([this](UWorld*,UNetDriver*,ENetworkFailure::Type,const FString& Reason)
                {
                    if(bDone) return;
                    if(!Reason.Contains(TEXT("Private lobby requires an invite"))) return Fail(TEXT("unexpected rejection"));
                    Pass();
                });
                PC->ClientTravel(FString::Printf(TEXT("127.0.0.1:%d"),Port),TRAVEL_Absolute);
                Next(7);
                return;
            }
            P.Choose(2);
            if(P.Screen!=VM::JoinLan) return Fail(TEXT("join menu"));
            P.Choose(Refresh);
            Next(1);
            return;
        }
        if(Step>=6) return;
        if(P.Screen!=VM::JoinLan) return Fail(TEXT("browser closed early"));
        if(bPrivate)
        {
            if(!Lobby.Rooms.IsEmpty()) return Fail(TEXT("private host listed"));
            if(Step==1 && Age>1.5)
            {
                FString Fixture;
                if(!FFileHelper::LoadFileToString(Fixture,*(Shared/TEXT("Invite.tmp"))) || Fixture.Len()!=16)
                    return Fail(TEXT("missing invite fixture"));
                OldCode=Fixture.Left(8);
                NewCode=Fixture.Right(8);
                if(!IsCode(OldCode) || !IsCode(NewCode) || !Type(P,OldCode)) return Fail(TEXT("enter retired invite"));
                P.Choose(Join);
                if(!Lobby.Connecting) return Fail(TEXT("retired-code request did not start"));
                Next(2);
            }
            else if(Step==2 && Age>5.0 && !Lobby.Searching)
            {
                if(Lobby.Connecting || Lobby.Status.IsEmpty()) return Fail(TEXT("missing expired-code feedback"));
                UE_LOG(LogTemp,Display,TEXT("VM LOBBY private hidden and rotated invite refused"));
                if(!Type(P,NewCode)) return Fail(TEXT("enter new invite"));
                P.Choose(Join);
                if(!Lobby.Connecting) return Fail(TEXT("valid-code request did not start"));
                Next(6);
            }
            return;
        }
        if(Lobby.Rooms.IsEmpty()) return;
        const auto& Entry=Lobby.Rooms[0];
        if(Lobby.Rooms.Num()!=1 || Entry.Address!=TEXT("127.0.0.1") || Entry.Port!=Port ||
            Entry.Players!=1 || Entry.Name.IsEmpty()) return Fail(TEXT("public listing"));
        if(Step==1 && Age>.65)
        {
            Capture(TEXT("Public-list.png"));
            Next(2);
        }
        else if(Step==2 && Age>.5)
        {
            if(!Type(P,TEXT("0173"))) return Fail(TEXT("keypad"));
            Capture(TEXT("Invite-entry.png"));
            Next(3);
        }
        else if(Step==3 && Age>.5)
        {
            P.Choose(Erase);
            if(P.Invite!=TEXT("017")) return Fail(TEXT("erase digit"));
            P.Choose(Clear);
            if(!P.Invite.IsEmpty()) return Fail(TEXT("clear invite"));
            P.Choose(Room);
            if(!Lobby.Connecting) return Fail(TEXT("public join did not start"));
            Next(6);
        }
    }

    void Run(AVMPilot& P)
    {
        if(bDone) return;
        P.Auto=true;
        const double Age=FPlatformTime::Seconds()-Since;
        if(Age>(bHost?350.:65.)) return Fail(TEXT("timeout"));
        if(!bHost) return Guest(P,Age);
        if(Step==4)
        {
            if(!FPaths::FileExists(Shared/TEXT("Connected.tmp"))) return;
            if(bPrivate)
            {
                P.Menu(VM::Pause);
                P.Choose(VM::LobbySettings);
                if(P.Screen!=VM::HostLobby || P.State->Lobby.Code!=NewCode)
                    return Fail(TEXT("reopen host settings"));
                P.Choose(0);
                if(!P.State->Lobby.Mode || P.State->Lobby.Status.IsEmpty())
                    return Fail(TEXT("offline must confirm guest disconnect"));
                P.Choose(0);
                if(P.State->Lobby.Mode || P.GetWorld()->GetNetDriver())
                    return Fail(TEXT("disconnect did not stop host"));
                UE_LOG(LogTemp,Display,TEXT("VM LOBBY confirmed offline with guest"));
            }
            Next(5);
            return;
        }
        if(Step==5)
        {
            if(FPaths::FileExists(Shared/TEXT("Left.tmp")) && P.State->Team().Num()==1) Pass();
            return;
        }
        Host(P,Age);
    }
};
}

void VMLobbyTest(AVMPilot& P)
{
    static VMLobbyChecks::FSession Check;
    Check.Run(P);
}
#endif

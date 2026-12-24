#include "VMLobby.h"
#include "VMRange.h"
#include "VMGame.h"
#include "VMLanAddress.h"
#include "VMLobbyLayout.h"
#include "VMObjective.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/NetDriver.h"
#include "GameFramework/PlayerController.h"
#include "GenericPlatform/GenericPlatformApplicationMisc.h"
#include "HAL/PlatformApplicationMisc.h"
#include "IPAddress.h"
#include "Kismet/GameplayStatics.h"

namespace
{
bool LocalAddress(FString Ip)
{
    Ip.RemoveFromStart(TEXT("["));
    Ip.RemoveFromStart(TEXT("::ffff:"),ESearchCase::IgnoreCase);
    int32 Cut=0;
    if(Ip.FindChar(']',Cut) || Ip.FindChar(':',Cut)) Ip.LeftInline(Cut);
    FVMLan Address;
    return VM::ParseAddress(Address,Ip);
}
bool ReadInvite(const FString& Text,FString& Out)
{
    FString Digits;
    if(Text.Len()>32) return false;
    for(TCHAR C:Text)
    {
        if(C>='0' && C<='9') Digits.AppendChar(C);
        else if(C!='-' && !FChar::IsWhitespace(C)) return false;
    }
    if(Digits.Len()!=8) return false;
    Out=MoveTemp(Digits);
    return true;
}
}

void FVMLobby::Begin(AVMState& S)
{
    // Explicit ?listen launches (including existing loopback automation)
    // are already hosting before the first pawn is constructed.
    if(S.GetNetMode()==NM_ListenServer || S.GetNetMode()==NM_DedicatedServer) Mode=Public;
    if(!GEngine) return;
    GEngine->OnNetworkFailure().AddWeakLambda(&S,[this,&S](UWorld* World,UNetDriver*,ENetworkFailure::Type,const FString& Reason)
    {
        if(Traveling && (!World || World==S.GetWorld()))
            Failed(Reason.Contains(TEXT("full"))?TEXT("Squad full. Try another lobby."):
                Reason.Contains(TEXT("Private lobby"))?TEXT("This lobby is now private. Enter the host's code."):
                TEXT("Could not join. Check the lobby and game version."));
    });
    GEngine->OnTravelFailure().AddWeakLambda(&S,[this,&S](UWorld* World,ETravelFailure::Type,const FString&)
    {
        if(Traveling && (!World || World==S.GetWorld())) Failed(TEXT("Travel failed. Refresh the list and try again."));
    });
}
void FVMLobby::Stop(AVMState& S)
{
    if(GEngine)
    {
        GEngine->OnNetworkFailure().RemoveAll(&S);
        GEngine->OnTravelFailure().RemoveAll(&S);
    }
    Wire.Stop();
    Granted.Reset();
    Code.Reset();
}
void FVMLobby::HostTick(AVMState& S)
{
    if(!Mode) return;
    const bool Available=S.Run.Stage==VM::Base && !S.GetWorld()->bIsTearingDown;
    const double Now=FPlatformTime::Seconds();
    for(auto It=Granted.CreateIterator();It;++It)
        if(!Available || It.Value()<=Now) It.RemoveCurrent();
    Wire.Tick(S.PlayerArray.Num(),Available);
}
bool FVMLobby::Admit(const FString& Address,const FString& Options,bool Joining)
{
    if(!Mode || !LocalAddress(Address)) return false;
    if(Mode==Public) return true;
    const FString Ticket=UGameplayStatics::ParseOption(Options,TEXT("VMAdmission"));
    if(Ticket.Len()!=32) return false;
    const double Now=FPlatformTime::Seconds();
    const FString Key=Address+TEXT("/")+Ticket;
    if(Joining)
    {
        double Until=0;
        return Granted.RemoveAndCopyValue(Key,Until) && Until>Now;
    }
    if(Granted.Num()>=32 || !Wire.Consume(Address,Ticket)) return false;
    // Unreal may spend time loading the map between PreLogin and Login.
    Granted.Add(Key,Now+90.);
    return true;
}
void FVMLobby::StopHost(AVMPilot& P)
{
    Mode=Offline;
    Granted.Reset();
    Code.Reset();
    Name.Reset();
    Wire.Stop();
    if(auto* Instance=P.GetGameInstance()) Instance->EnableListenServer(false);
    // Removing the Listen URL flag alone leaves the gameplay port open.
    if(GEngine && P.GetWorld()->GetNetDriver()) GEngine->ShutdownWorldNetDriver(P.GetWorld());
}
bool FVMLobby::SetMode(AVMPilot& P,int Requested,bool Rotate)
{
    if(!P.HasAuthority() || !P.IsLocallyControlled() || P.State->Run.Stage!=VM::Base ||
        Requested<Offline || Requested>Public || P.GetNetMode()==NM_DedicatedServer) return false;
    Status.Reset();
    if(Requested!=Offline) Deadline=0;
    if(Requested==Mode && !Rotate && (Mode==Offline || !Name.IsEmpty())) return true;
    if(Requested==Offline)
    {
        if(P.State->PlayerArray.Num()>1 && FPlatformTime::Seconds()>Deadline)
        {
            Status=TEXT("Select Offline again to disconnect all guests.");
            Deadline=FPlatformTime::Seconds()+6.;
            return false;
        }
        Deadline=0;
        StopHost(P);
        return true;
    }
    if(VMObjective::Tour(P.State))
    {
        Status=TEXT("Planet tour is offline. Start the regular game to host.");
        return false;
    }
    int32 Port=7777;
    FParse::Value(FCommandLine::Get(),TEXT("Port="),Port);
    if(Port<1024 || Port>65535) Port=7777;
    auto* Instance=P.GetGameInstance();
    if(!Instance || !Instance->EnableListenServer(true,Port))
    {
        if(!Mode) StopHost(P);
        Status=TEXT("Could not open the game port. Check for another host.");
        return false;
    }
    auto* Driver=P.GetWorld()->GetNetDriver();
    if(Driver)
        if(const auto Local=Driver->GetLocalAddr(); Local.IsValid() && Local->GetPort()>0) Port=Local->GetPort();
    if(!Driver || !Wire.Host(Port,Requested==Private))
    {
        Status=Driver?Wire.Error():FString(TEXT("Host unavailable. Try again."));
        if(!Mode) StopHost(P);
        return false;
    }
    Mode=Requested;
    Granted.Reset();
    Code=Wire.Code();
    Name=Wire.Name();
    if(Rotate) Status=TEXT("New invite ready. The old code has expired.");
    else if(P.State->PlayerArray.Num()>1) Status=TEXT("Current guests stay connected. The new setting applies to arrivals.");
    return true;
}

void FVMLobby::Start(AVMPilot& P)
{
    // Do not reconnect automatically when Unreal returns to the default
    // map after a disconnect or an intentional departure.
    const FURL& URL=P.GetWorld()->URL;
    const bool Lost=URL.HasOption(TEXT("closed")) || URL.HasOption(TEXT("failed"));
    const bool Left=URL.HasOption(TEXT("VMLeft"));
    const bool Launch=!Lost && !Left && !P.State->Test && !VMRange::Enabled(*P.State);
    const bool Shortcut=Launch && FParse::Param(FCommandLine::Get(),TEXT("VMHostLAN"));
    if(Shortcut && SetMode(P,Public)) return;
    P.Menu(VM::Title);
    if(Lost && !Left)
    {
        P.Tell(TEXT("Lost connection to the LAN host"),6);
        P.MessageTime=8.f;
    }
    if(Shortcut) P.Tell(Status,6);
    FString Direct;
    if(Launch && !Shortcut && FParse::Value(FCommandLine::Get(),TEXT("VMJoinLAN="),Direct))
    {
        // Retain the restricted developer launch shortcut for existing
        // shipping checks. A private host still requires a ticket.
        P.Menu(VM::JoinLan);
        FVMLan IP;
        if(!VM::ParseAddress(IP,Direct)){Status=TEXT("Invalid LAN address.");return;}
        FVMListing Game;
        Game.Address=IP.Address(); Game.Port=7777;
        Travel(P,Game,FString());
    }
}
void FVMLobby::Leave(AVMPilot& P)
{
    if(P.HasAuthority() || !P.IsLocallyControlled()) return;
    UGameplayStatics::OpenLevel(&P,TEXT("/Game/Maps/Relay"),true,TEXT("VMLeft"));
}

void FVMLobby::Refresh()
{
    if(Browsing) Wire.Refresh();
    else Browsing=Wire.Browse();
    Status=Wire.Error();
    Searching=Browsing;
    NextScan=FPlatformTime::Seconds()+1.5;
}
void FVMLobby::Menu(AVMPilot& P,int Previous)
{
    using namespace VMLobbyLayout;
    if(Previous==VM::JoinLan && P.Screen!=VM::JoinLan)
    {
        if(Traveling && GEngine) GEngine->CancelPending(P.GetWorld());
        Connecting=Traveling=Searching=Browsing=false;
        Wire.Stop();
        Rooms.Reset();
        P.Invite.Reset();
    }
    if(P.Screen!=VM::HostLobby && P.Screen!=VM::JoinLan) return;
    Horizontal=0;Repeat=0;Deadline=0;
    Status.Reset();
    P.MessageTime=0;
    if(P.Screen==VM::HostLobby)
    {
        P.LobbyOrigin=Previous==VM::Pause?VM::Pause:VM::Title;
        P.Selected=Mode;
        return;
    }
    if(Mode) StopHost(P);
    P.Invite.Reset();
    P.Selected=VMLobbyLayout::Refresh;
    AutoFocus=true;
    if(!P.State->Test) Refresh();
}
void FVMLobby::Back(AVMPilot& P)
{
    if(P.Screen==VM::HostLobby)
    {
        P.Menu(P.LobbyOrigin);
        P.Selected=P.LobbyOrigin==VM::Pause?int(VM::LobbySettings):3;
    }
    else P.Menu(VM::Title);
}
void FVMLobby::Failed(const FString& Why)
{
    Connecting=Traveling=Searching=false;
    Status=Why;
}
void FVMLobby::Travel(AVMPilot& P,const FVMListing& Game,const FString& Ticket)
{
    auto* PC=Cast<APlayerController>(P.GetController());
    FVMLan IP;
    if(!PC || P.Screen!=VM::JoinLan || Mode || !VM::ParseAddress(IP,Game.Address) ||
        Game.Port<1024 || Game.Port>65535 || (!Ticket.IsEmpty() && Ticket.Len()!=32))
    {
        Failed(TEXT("This lobby is no longer available."));
        return;
    }
    FString URL=FString::Printf(TEXT("%s:%d"),*IP.Address(),Game.Port);
    if(!Ticket.IsEmpty())
    {
        for(TCHAR C:Ticket) if(!FChar::IsHexDigit(C)){Failed(TEXT("Invalid invite response."));return;}
        URL+=TEXT("?VMAdmission=")+Ticket;
    }
    P.Invite.Reset();
    Status=TEXT("Connecting to the host...");
    Connecting=Traveling=true;
    Searching=false;
    Deadline=FPlatformTime::Seconds()+25.;
    PC->ClientTravel(URL,TRAVEL_Absolute);
}
void FVMLobby::LocalTick(AVMPilot& P)
{
    using namespace VMLobbyLayout;
    if(P.Screen==VM::HostLobby && Deadline>0 && FPlatformTime::Seconds()>Deadline)
    {
        Deadline=0;
        Status.Reset();
    }
    if(P.Screen!=VM::JoinLan || P.State->Test) return;
    const double Now=FPlatformTime::Seconds();
    if(Traveling)
    {
        if(Now>Deadline)
        {
            if(GEngine) GEngine->CancelPending(P.GetWorld());
            Failed(TEXT("The host did not respond. Check your network and retry."));
        }
        return;
    }
    if(!Browsing) return;
    Wire.Tick();
    if(Connecting)
    {
        FVMListing Result;
        FString Ticket;
        if(Wire.TakeInvite(Result,Ticket)){Travel(P,Result,Ticket);return;}
        if(!Wire.Resolving()) Failed(Wire.Error());
    }
    if(Now>=NextScan || !Wire.Listings().IsEmpty()) Searching=false;
    // Keep the same lobby selected even when another room expires.
    const int Row=P.Selected-Room;
    const auto& List=Wire.Listings();
    if(Rooms.IsValidIndex(Row))
    {
        const FString& Id=Rooms[Row].Id;
        const int Match=List.IndexOfByPredicate([&](const FVMListing& L){return L.Id==Id;});
        P.Selected=Match==INDEX_NONE?VMLobbyLayout::Refresh:Room+Match;
    }
    if(AutoFocus && !List.IsEmpty())
    {
        P.Selected=Room;
        AutoFocus=false;
    }
    Rooms=List;
    P.First=FMath::Clamp(P.First,0,FMath::Max(0,Rooms.Num()-Visible));
}

void FVMLobby::Choose(AVMPilot& P,int Slot)
{
    using namespace VMLobbyLayout;
    if(!P.IsLocallyControlled() || !P.HasAuthority() || P.State->Run.Stage!=VM::Base) return;
    if(P.Screen==VM::HostLobby)
    {
        if(Slot<=2)
        {
            SetMode(P,Slot);
            P.Selected=Deadline>0?Offline:Mode;
        }
        else if(Slot==Continue) P.Menu(VM::None);
        else if(Slot==HostBack) Back(P);
        else if(Mode==Private && Slot==Copy)
        {
            Deadline=0;
            FPlatformApplicationMisc::ClipboardCopy(*Code);
            Status=TEXT("Invite code copied.");
        }
        else if(Mode==Private && Slot==Regenerate) SetMode(P,Private,true);
        return;
    }
    if(Slot==VMLobbyLayout::Back){Back(P);return;}
    if(Connecting) return;
    AutoFocus=false;
    Status.Reset();
    if(Slot==VMLobbyLayout::Refresh)
    {
        if(!P.State->Test) Refresh();
        AutoFocus=true;
        P.Selected=VMLobbyLayout::Refresh;
    }
    else if(Slot==Paste)
    {
        FString Clipboard;
        FPlatformApplicationMisc::ClipboardPaste(Clipboard);
        if(ReadInvite(Clipboard,P.Invite)) P.Selected=Join;
        else Status=TEXT("Copy the eight digits from your host, then paste again.");
    }
    else if(Slot==Clear) P.Invite.Reset();
    else if(Slot==Erase)
    {
        if(!P.Invite.IsEmpty()) P.Invite.LeftChopInline(1);
    }
    else if(Slot==Join)
    {
        if(P.Invite.Len()!=8){Status=TEXT("Enter all eight digits of your invite.");return;}
        if(P.State->Test) return;
        if(!Browsing) Refresh();
        if(!Browsing || !Wire.Resolve(P.Invite)){Failed(Wire.Error());return;}
        Connecting=true;
        Searching=false;
        Status=TEXT("Checking your invite on the local network...");
    }
    else if(Slot>=Room)
    {
        if(Rooms.IsValidIndex(Slot-Room)) Travel(P,Rooms[Slot-Room],FString());
    }
    else if(Slot>=Key1 && Slot<=Key0)
    {
        if(P.Invite.Len()<8)
            P.Invite.AppendChar(TCHAR('0'+(Slot==Key0?0:1+Slot-Key1)));
        if(P.Invite.Len()==8) P.Selected=Join;
    }
}

void FVMLobby::Input(AVMPilot& P,APlayerController& PC,float Dt,float X,float Y,bool Confirm)
{
    using namespace VMLobbyLayout;
    const bool Host=P.Screen==VM::HostLobby;
    const bool HasCode=Mode==Private;
    auto Tap=[&](FKey K){return (!P.WaitNeutral || !K.IsGamepadKey()) && PC.WasInputKeyJustPressed(K);};
    auto Held=[&](FKey K){return !P.WaitNeutral && (PC.IsInputKeyDown(K) || Tap(K));};
    if(!Host && !Connecting)
    {
        const bool Ctrl=PC.IsInputKeyDown(EKeys::LeftControl) || PC.IsInputKeyDown(EKeys::RightControl);
        if(Ctrl && Tap(EKeys::V)){P.Choose(Paste);return;}
        if(Tap(EKeys::R)){P.Choose(VMLobbyLayout::Refresh);return;}
        if(Tap(EKeys::BackSpace) || Tap(EKeys::Gamepad_FaceButton_Left)){P.Choose(Erase);return;}
        if(Tap(EKeys::Delete)){P.Choose(Clear);return;}
        static const FKey Num[]={EKeys::Zero,EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,
            EKeys::Five,EKeys::Six,EKeys::Seven,EKeys::Eight,EKeys::Nine};
        static const FKey Pad[]={EKeys::NumPadZero,EKeys::NumPadOne,EKeys::NumPadTwo,EKeys::NumPadThree,EKeys::NumPadFour,
            EKeys::NumPadFive,EKeys::NumPadSix,EKeys::NumPadSeven,EKeys::NumPadEight,EKeys::NumPadNine};
        for(int I=0;I<10;++I) if(Tap(Num[I]) || Tap(Pad[I]))
        {
            P.PadActive=false;
            P.Choose(I?Key1+I-1:Key0);
            P.Selected=Join;
            return;
        }
    }
    if(Host && Mode==Private && Tap(EKeys::C) &&
        (PC.IsInputKeyDown(EKeys::LeftControl) || PC.IsInputKeyDown(EKeys::RightControl))){P.Choose(Copy);return;}
    const int DX=FVMInputModes::MenuStep(-X,Held(EKeys::Gamepad_DPad_Left) || Tap(EKeys::Left) || Tap(EKeys::A),
        Held(EKeys::Gamepad_DPad_Right) || Tap(EKeys::Right) || Tap(EKeys::D),Dt,Horizontal,Repeat);
    const int DY=FVMInputModes::MenuStep(Y,Held(EKeys::Gamepad_DPad_Up) || Tap(EKeys::Up) || Tap(EKeys::W),
        Held(EKeys::Gamepad_DPad_Down) || Tap(EKeys::Down) || Tap(EKeys::S),Dt,P.StickDirection,P.StickRepeat);
    const int Wheel=Host?0:int(Tap(EKeys::MouseScrollDown))-int(Tap(EKeys::MouseScrollUp));
    if(DX || DY || Wheel)
    {
        AutoFocus=false;
        P.Selected=Move(Host,HasCode,P.Selected,DX,DX?0:DY,P.First,Rooms.Num());
        P.First=Scroll(P.First,P.Selected,Rooms.Num(),Wheel);
        if(!Wheel) P.State->Sound(6,.26f);
    }
    int32 VX=0,VY=0;
    PC.GetViewportSize(VX,VY);
    float MX=0,MY=0;
    const float Scale=FMath::Min(VX/1440.f,VY/810.f);
    if(Scale>0 && PC.GetMousePosition(MX,MY))
    {
        const FVector2D At((MX-VX*.5f)/Scale+720,(MY-VY*.5f)/Scale+405);
        const bool Clicked=Tap(EKeys::LeftMouseButton);
        if(P.MenuPointer.Hover(At,Dt,DX || DY,Clicked,Wheel!=0))
        {
            const int Slot=Hit(Host,HasCode,At,P.First,Rooms.Num());
            if(Slot!=INDEX_NONE)
            {
                P.PadActive=false;
                AutoFocus=false;
                P.Selected=Slot;
                if(Clicked)
                {
                    if(Host || !InviteField.Contains(At)) P.Choose(Slot);
                    return;
                }
            }
        }
    }
    if(Confirm)
    {
        // Wheel scrolling can intentionally leave focus off-screen.
        const int VisibleFirst=Scroll(P.First,P.Selected,Rooms.Num(),0);
        if(!Host && Tap(EKeys::Enter) && P.Invite.Len()==8) P.Choose(Join);
        else if(VisibleFirst!=P.First) P.First=VisibleFirst;
        else P.Choose(P.Selected);
    }
}

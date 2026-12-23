#pragma once
#include "VMGame.h"
#include "VMLobbyLayout.h"

namespace VMLobbyPanel
{
inline const TCHAR* ModeName(int Mode)
{
    return Mode==1?TEXT("Private"):Mode==2?TEXT("Public"):TEXT("Offline");
}

template<class TRect,class TLine,class TLabel,class TMark>
void Draw(const AVMPilot& P,float Width,float Height,float Time,TRect& Rect,TLine& Line,TLabel& Label,TMark& Mark)
{
    using namespace VM;
    using namespace VMLobbyLayout;
    const auto& L=P.State->Lobby;
    const bool Hosting=P.Screen==HostLobby;
    const int Mode=L.Mode,Selected=P.Selected;
    const int Rooms=L.Rooms.Num();
    const float X=(Width-1440)*.5f,Y=(Height-810)*.5f;
    constexpr uint32 SelectedKey=0x214E65,Rule=0x284154,Violet=0xC5ABFF;
    constexpr uint32 Shades[]={0xA0B8CA,Violet,Mint};
    const uint32 Accent=Hosting?Shades[FMath::Clamp(Mode,0,2)]:Violet;

    auto Box=[&](float A,float B,float W,float H,uint32 C,float Alpha=1){Rect(X+A,Y+B,W,H,C,Alpha);};
    auto Stroke=[&](float A,float B,float D,float E,uint32 C,float Thickness=2){Line(X+A,Y+B,X+D,Y+E,C,Thickness);};
    auto Text=[&](const FString& S,float A,float B,float Size,uint32 C=Paper,float Align=0,float Max=0){
        Label(S,X+A,Y+B,Size,C,Align,Max);
    };
    auto Icon=[&](float A,float B,float Radius,uint32 C,float Weight=2){
        for(int I:{-1,1}) for(int J:{-1,1}) Stroke(A+I*Radius,B,A,B+J*Radius,C,Weight);
    };
    auto Panel=[&](float A,float W,uint32 C){
        Box(A,162,W,528,Ink,.965f);
        Box(A,162,W,2,Rule);
        Box(A,162,96,3,C);
    };
    auto Tile=[&](FArea F,int Slot,uint32 C,uint32 Fill=0x162D41){
        const bool On=Slot==Selected;
        if(On)
        {
            Box(F.X,F.Y,F.W,F.H,C);
            Box(F.X+2,F.Y+2,F.W-4,F.H-4,SelectedKey);
        }
        else Box(F.X,F.Y,F.W,F.H,Fill);
    };
    auto Button=[&](int Slot,const FString& Caption,uint32 C=Ice,bool Highlight=false){
        const auto F=Hosting?HostArea(Slot):JoinArea(Slot,P.First);
        Tile(F,Slot,C,Highlight?0x18483F:0x162D41);
        const float Size=Highlight?24:19;
        Text(Caption,F.X+F.W*.5f,F.Y+(F.H-Size*1.19f)*.5f,Size,Selected==Slot?Paper:C,.5f,F.W-18);
    };
    // The same eight places are used on the host and guest. Preserve zeroes.
    auto Digits=[&](const FString& Code,float Top){
        for(int I=0;I<8;++I)
        {
            const float A=904+I*52+(I>=4?34:0);
            const bool Filled=I<Code.Len();
            Box(A,Top,46,61,0x102439);
            Box(A,Top+59,46,2,Filled?Violet:I==Code.Len()?Ice:Rule);
            if(Filled) Text(Code.Mid(I,1),A+23,Top+7,38,Paper,.5f,38);
            else if(I==Code.Len()) Box(A+22,Top+19,2,22,Ice);
        }
        Box(1119,Top+28,14,3,Muted);
    };
    auto Radar=[&](float A,float B,bool Scan){
        auto Polar=[&](float T,float Radius){return FVector2f(A+FMath::Cos(T)*Radius,B+FMath::Sin(T)*Radius);};
        for(int Ring=1;Ring<=3;++Ring)
            for(int Step=0;Step<48;++Step)
            {
                const float T=Step*UE_PI/24;
                const auto U=Polar(T,Ring*22),V=Polar(T+UE_PI/24,Ring*22);
                Stroke(U.X,U.Y,V.X,V.Y,Rule,1.5f);
            }
        for(int D:{-1,1})
        {
            Stroke(A+50*D,B,A+77*D,B,Muted,1.5f);
            Stroke(A,B+50*D,A,B+77*D,Muted,1.5f);
        }
        if(Scan)
        {
            const auto V=Polar(Time*2.15f,65);
            Stroke(A,B,V.X,V.Y,Ice,2.5f);
        }
        Icon(A,B,9,Ice,3);
        Icon(A-30,B-14,4,Mint);
        Icon(A+38,B+26,4,Violet);
    };

    Rect(0,0,Width,Height,Ink,.81f);
    Mark(X+69,Y+50,.84f);
    Text(TEXT("V O I D M A R C H     /     MULTIPLAYER"),102,40,17,Ice);
    Text(Hosting?(P.LobbyOrigin==Title?TEXT("Host game"):TEXT("Lobby settings")):TEXT("Join game"),50,72,53);
    Text(TEXT("LOCAL NETWORK"),1386,48,17,Ice,1);
    Text(Hosting?TEXT("Up to 4 players"):TEXT("Connect to a host on the same network"),1386,82,21,Paper,1,570);
    Panel(52,790,Ice);
    Panel(864,524,Accent);
    if(Hosting)
    {
        const int SquadSize=P.State->Team().Num();
        Text(TEXT("Who can join?"),80,181,29);
        Text(TEXT("Changes apply immediately"),812,190,17,Muted,1,304);
        constexpr const TCHAR* Descriptions[]={
            TEXT("Play solo with the lobby closed."),
            TEXT("Share an invite code with your squad."),
            TEXT("Show this lobby to everyone on your local network.")};
        for(int I=0;I<3;++I)
        {
            const auto F=HostArea(I);
            const bool Active=Mode==I;
            const uint32 Tint=Shades[I];
            Tile(F,I,Ice,Active?0x172F40:0x0F2030);
            Icon(F.X+43,F.Y+53,12,Active?Tint:Muted);
            if(Active) Icon(F.X+43,F.Y+53,5,Tint,5);
            Text(ModeName(I),F.X+82,F.Y+20,26,Active?Tint:Paper);
            Text(I==0 && SquadSize>1?TEXT("Close the lobby and disconnect guests after confirmation."):Descriptions[I],F.X+82,F.Y+59,19,Muted,0,598);
            if(Active) Text(TEXT("ACTIVE"),F.X+F.W-23,F.Y+25,17,Tint,1);
        }
        Box(80,613,734,1,Rule);
        Text(TEXT("New players can join while the squad is in the orbital base."),80,631,19,Muted,0,730);
        Text(Mode==1?TEXT("Your invite code"):Mode==2?TEXT("Public lobby"):TEXT("Solo session"),894,181,29,Paper,0,344);
        Text(FString::Printf(TEXT("%d / 4"),SquadSize),1358,187,21,Accent,1);
        Box(894,240,464,1,Rule);
        if(Mode==1)
        {
            Digits(L.Code,279);
            Text(TEXT("Share this code with players on your network."),1126,355,18,Muted,.5f,458);
            Button(Copy,TEXT("Copy code"),Violet);
            Button(Regenerate,TEXT("New code"),Violet);
            Text(TEXT("A new code makes the previous one expire."),1126,475,18,Muted,.5f,458);
        }
        else
        {
            Radar(1126,351,Mode==2);
            Text(Mode==2?L.Name:FString(TEXT("Offline")),1126,443,30,Accent,.5f,450);
            Text(Mode==2?TEXT("Friends can find this name under Join game."):TEXT("Only you can enter this session."),1126,493,18,Muted,.5f,458);
        }
        Button(Continue,TEXT("Enter orbital base"),Mint,true);
        Button(HostBack,TEXT("Back"));
    }
    else
    {
        Text(TEXT("Public lobbies"),80,181,29);
        if(Rooms) Text(FString::Printf(TEXT("%d available"),Rooms),309,192,17,Ice,0,216);
        Button(Refresh,P.PadActive?TEXT("Refresh"):TEXT("Refresh    R"));
        Box(80,240,734,1,Rule);
        if(Rooms==0)
        {
            Radar(447,371,L.Searching);
            Text(L.Searching?TEXT("Looking for public lobbies..."):TEXT("No public lobbies found"),447,473,29,Paper,.5f,685);
            Text(TEXT("Ask the host to choose Public and stay in the orbital base."),447,525,20,Muted,.5f,680);
            Text(TEXT("For a private game, enter your invite code on the right."),447,560,19,Violet,.5f,680);
        }
        else
        {
            const int Start=FMath::Clamp(P.First,0,FMath::Max(Rooms-Visible,0));
            for(int I=Start;I<FMath::Min(Start+Visible,Rooms);++I)
            {
                const auto& Entry=L.Rooms[I];
                const int Slot=Room+I;
                const auto F=JoinArea(Slot,Start);
                const float Mid=F.Y+F.H*.5f;
                Tile(F,Slot,Ice,0x102436);
                Icon(F.X+33,Mid,9,Mint,2.5f);
                Text(Entry.Name,F.X+64,Mid-14,23,Paper,0,365);
                Text(FString::Printf(TEXT("%d / 4 players"),Entry.Players),F.X+558,Mid-11,18,Muted,1,117);
                Text(TEXT("Join"),F.X+F.W-63,Mid-12,20,Selected==Slot?Paper:Ice,1);
                Stroke(F.X+F.W-43,Mid-7,F.X+F.W-36,Mid,Ice);
                Stroke(F.X+F.W-36,Mid,F.X+F.W-43,Mid+7,Ice);
            }
            if(Rooms>Visible)
            {
                const float PerRow=400.f/Rooms;
                Box(814,254,3,400,Rule);
                Box(814,254+Start*PerRow,3,Visible*PerRow,Ice);
            }
        }
        Text(TEXT("Private invite"),894,181,29);
        Button(Paste,P.PadActive?TEXT("Paste"):TEXT("Paste   Ctrl+V"),Violet);
        Digits(P.Invite,244);
        for(int Slot=Key1;Slot<=Erase;++Slot)
        {
            const auto F=JoinArea(Slot,0);
            Tile(F,Slot,Violet);
            if(Slot==Clear || Slot==Erase)
                Text(Slot==Clear?TEXT("Clear"):TEXT("Delete"),F.X+75,F.Y+17,19,Muted,.5f,120);
            else Text(FString::FromInt(Slot==Key0?0:Slot-Key1+1),F.X+75,F.Y+14,24,Paper,.5f);
        }
        const bool Ready=P.Invite.Len()==8 && !L.Connecting;
        Button(Join,TEXT("Join with code"),Ready?Mint:Muted,Ready);
        Button(Back,TEXT("Back"));
    }
    const FString Note=!L.Status.IsEmpty()?L.Status:L.Connecting?FString(TEXT("Connecting...")):
        P.MessageTime>0?P.Notice:FString();
    if(!Note.IsEmpty()) Text(Note,232,733,19,Gold,0,747);
    else if(!Hosting) Text(P.PadActive?TEXT("Use the number pad to enter your invite code."):
        TEXT("Type or paste an 8-digit invite code and press Enter."),232,733,19,Muted,0,740);
    Text(P.PadActive?TEXT("D-pad    Navigate       A    Select       B    Back"):
        TEXT("Arrows    Navigate       Enter    Select       Esc    Back"),1386,734,17,Ice,1,393);
}
}

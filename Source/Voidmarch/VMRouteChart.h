#pragma once
#include "VMChoiceUI.h"
#include "VMRouteMap.h"
#include "VMCrownPanel.h"
#include "VMEncounter.h"
#include "VMPressure.h"
#include "VMEconomy.h"
#include "VMSurge.h"
#include "VMArena.h"
#include "VMObjective.h"

namespace VMRouteMap
{
inline const TCHAR* Terrain(EVMPlan Plan)
{
    constexpr const TCHAR* Names[]={TEXT("Dock"),TEXT("Canyon"),TEXT("Divide"),TEXT("Foundry"),
        TEXT("Crescent"),TEXT("Redoubt"),TEXT("Pit"),TEXT("Colonnade"),TEXT("Depot")};
    return Names[int32(Plan)];
}

template<class TRect,class TLine,class TText,class TMark>
void Draw(const AVMPilot& Pilot,float Width,float Height,float Time,TRect& Rect,TLine& Line,TText& Label,TMark& Diamond)
{
    using namespace VM;
    const auto& R=Pilot.State->Run;
    const VMChoiceUI::TPaint UI(Rect,Line,Label,Pilot.Shake>0?Time:0.f);
    const int Num=Count(R),Slot=Pilot.Selected;
    if(Pilot.MapSerial!=R.Serial || Pilot.RoutePreviews.Num()!=Num || Slot<0 || Slot>=Num) return;
    const float X=(Width-1440)*.5f,Y=(Height-810)*.5f;
    const auto N=Next(R,Slot);
    const auto& L=Pilot.RoutePreviews[Slot];
    const auto Party=Pilot.State->Team();
    const int Rank=VMPressure::Difficulty(N);
    const uint32 C=PathColors[Rank];
    constexpr uint32 Water[]={0x12629B,0x686899,0xBD4535,0x2673AF,0x854227,0x693488};
    constexpr uint32 Land[]={0x47BF93,0xB1ADCB,0xFF9659,0x73DEFF,0xF8B454,0xD77BFF};
    const int PlaceId=N.Destination();
    const uint32 Sea=PlaceId<6?Water[PlaceId]:VMTravel::Place(PlaceId).Water;
    const uint32 Rock=PlaceId<6?Land[PlaceId]:VMTravel::Place(PlaceId).Land;
    // The chart describes the commitment. Keep the seed's occupants,
    // exact payout and every personal draft private until the room is played.
    const FString Job=N.Hold()?VMObjective::Title(N):N.Cache()?TEXT("Depot raid"):
        N.FinalBoss()?TEXT("Final showdown"):N.Boss()?TEXT("Boss encounter"):TEXT("Break the blockade");
    constexpr const TCHAR* Pressure[]={TEXT("Low pressure"),TEXT("Mixed threats"),TEXT("High pressure")};
    constexpr const TCHAR* Prize[]={TEXT("Standard reward"),TEXT("Enhanced reward available"),TEXT("Elite reward available")};
    constexpr const TCHAR* Risk[]={TEXT("More time to recover between attacks."),TEXT("Specialists fight alongside regular troops."),
        TEXT("Expect coordinated attacks from multiple angles.")};
    constexpr const TCHAR* Income[]={TEXT("Standard salvage and XP"),TEXT("More salvage and XP"),TEXT("Most salvage and XP")};
    auto Box=[&](float A,float B,float W,float H,uint32 Color,float Alpha=1){Rect(X+A,Y+B,W,H,Color,Alpha);};
    // The canvas line pass on DX11 can ignore alpha. Pre-blend thin chart lines.
    auto Stroke=[&](float A,float B,float D,float E,uint32 Color,float Size=2,float Alpha=1)
    {
        if(Alpha<1)
        {
            const FColor Blended=FMath::Lerp(FLinearColor::FromSRGBColor(FColor(14,15,32)),
                FLinearColor::FromSRGBColor(FColor(Color|0xFF000000u)),Alpha*Alpha).ToFColorSRGB();
            Color=Blended.ToPackedARGB()&0xFFFFFF;
        }
        Line(X+A,Y+B,X+D,Y+E,Color,Size);
    };
    auto Print=[&](const FString& Text,float A,float B,float Size,uint32 Color,float Span,float Align=0){
        Label(Text,X+A,Y+B,Size,Color,Align,Span);
    };
    auto Star=[&](float A,float B,float Radius,uint32 Color){Diamond(X+A,Y+B,Radius,Color);};
    auto Path=[&](float A,float B,float D,float E,uint32 Color,bool Live)
    {
        Stroke(A,B,D,E,Color,Live?3:1.7f,Live?.82f:.4f);
        if(Live)
        {
            const float T=Pilot.Shake>0?FMath::Frac(Time*.7f):.55f;
            Star(A+(D-A)*T,B+(E-B)*T,3,Paper);
        }
    };
    Rect(0,0,Width,Height,VMChoiceUI::Deep,.985f);
    FRandomStream Dust(594);
    for(int I=0;I<78;++I)
    {
        const float Spread=I*10;
        Rect(0,Y+375-Spread*.5f,Width,Spread,Sea,.006f);
    }
    for(int I=0;I<280;++I)
    {
        const float A=Dust.FRand()*Width,B=Dust.FRand()*Height;
        const float D=I%13==0?2.7f:1.35f;
        Rect(A,B,D,D,I%3==0?Ice:Paper,.24f+.55f*Dust.FRand());
        if(I%23==0 && A<X+303 && B>Y+143 && B<Y+574) Diamond(A,B,3,Muted);
    }
    for(int I=0;I<6;++I)
    {
        const float Radius=117+I*44;
        for(int J=0;J<88;++J)
        {
            const float A=J*.0714f,B=A+.0714f;
            if(FMath::Abs(Radius*FMath::Sin(A))>214 || 158+Radius*FMath::Cos(A)>328) continue;
            Stroke(158+Radius*FMath::Cos(A),365+Radius*FMath::Sin(A),
                158+Radius*FMath::Cos(B),365+Radius*FMath::Sin(B),Rock,I?1:2,I?.14f:.46f);
        }
    }
    // Inked orbital portrait. The scanlines keep continents inside the lit limb.
    for(int I=-96;I<=96;++I)
    {
        const float H=FMath::Sqrt(float(96*96-I*I)),A=158-H,B=158+H;
        const float Bend=FMath::Sin(I*.056f+PlaceId)*18+FMath::Sin(I*.25f)*5;
        Box(A,365+I,H*2,1.5,Sea);
        const float Coast=158+H*.06f+Bend-I*.37f;
        const float Left=FMath::Clamp(Coast-40+FMath::Sin(I*.13f)*25,A,B);
        const float Right=FMath::Clamp(Coast+14+FMath::Cos(I*.18f)*16,A,B);
        Box(Left,365+I,Right-Left,1.5,Rock);
        if(I<-60 || I>78 || (I+79)%46<4) Box(A,365+I,2*H,1.5,Paper,.44f);
        Box(A,365+I,(.95f+I*.008f)*H,1.5,0x050C26,.71f);
        Box(A,365+I,.26f*H,1.5,Ink,.6f);
        Box(B-H*.07f,365+I,H*.07f,1.5,Paper,.86f);
    }
    auto Crater=[&](float A,float B,float Radius,uint32 Hue)
    {
        for(int I=-int(Radius);I<=int(Radius);++I)
        {
            const float Half=FMath::Sqrt(FMath::Max(0.f,Radius*Radius-I*I));
            Box(A-Half,B+I,Half*2,1.4,Hue,.8f);
        }
    };
    if(PlaceId==1 || PlaceId==4 || PlaceId==6)
    {
        for(int I=0;I<15;++I)
        {
            const float T=I*2.4f,A=158+FMath::Sqrt(float(I))*20*FMath::Cos(T),B=365+FMath::Sqrt(float(I))*20*FMath::Sin(T);
            Crater(A+1,B+2,5+I%4*2,Rock);
            Crater(A,B,5+I%4*2,Ink);
        }
    }
    if(PlaceId==2)
    {
        Crater(202,327,21,0xE67949);
        Crater(199,321,16,0xAE3527);
        Crater(194,316,12,0x96262A);
        Crater(144,299,8,0xBA3C26);
        const FVector2D Canyon[]={{93,369},{126,382},{144,379},{168,388},{176,399},{209,400},{228,413}};
        for(int I=1;I<UE_ARRAY_COUNT(Canyon);++I)
        {
            const auto A=Canyon[I-1],B=Canyon[I];
            Stroke(A.X,A.Y+4,B.X,B.Y+4,0xFFAC63,4);
            Stroke(A.X,A.Y,B.X,B.Y,0x541A2D,5);
        }
    }
    if(PlaceId==3 || PlaceId==6)
    {
        Stroke(144,285,188,337,Paper,3);
        Stroke(188,337,172,362,Paper,3);
        Stroke(188,337,232,342,Paper,2);
        Stroke(172,362,214,419,Paper,3);
    }
    if(PlaceId==7)
    {
        for(int I=0;I<7;++I)
        {
            const float T=I*2.4f,Ux=158+FMath::Sqrt(float(I))*28*FMath::Cos(T),Uy=365+FMath::Sqrt(float(I))*28*FMath::Sin(T);
            Crater(Ux,Uy,10+I%3*4,0xB4311A);
            Crater(Ux+2,Uy-3,6+I%3*3,0xFFF1A2);
        }
    }
    if(PlaceId==9 || PlaceId==8)
    {
        for(int I=-76;I<=76;I+=18)
        {
            const float WidthAt=FMath::Sqrt(88.f*88.f-I*I);
            Stroke(158-WidthAt,365+I+8,158+WidthAt,365+I-8,Rock,7,.77f);
        }
        Crater(192,399,21,Rock);
        Crater(195,397,12,Sea);
    }
    if(PlaceId==3 || PlaceId==4 || PlaceId==5 || PlaceId==8)
    {
        Stroke(34,426,274,309,Paper,3,.82f);
        Stroke(45,431,238,337,Rock,3);
        for(int I=0;I<8;++I) Star(46+I*31,441-15*I,2+I%4,Rock);
    }
    Star(158,365,10,Ink); Star(158,365,6,Paper);
    UI.Tile(X+37,Y+488,242,69,Ink,11,.93f);
    Print(FString(R.PlaceName()).ToUpper(),158,491,28,Paper,232,.5f);
    Print(FString::Printf(TEXT("ROOM %02d CLEARED"),R.Leg),158,528,16,Mint,221,.5f);
    UI.Spark(X+59,Y+42,9,Gold);
    Print(TEXT("EXPEDITION MAP"),80,30,18,Gold,420);
    Print(Num==3?TEXT("Choose a route"):N.Boss()?TEXT("Boss approach"):TEXT("Depot approach"),48,55,47,Paper,488);
    const int Rooms=VMEncounter::Commitment(N);
    UI.Tile(X+549,Y+40,318,70,Ink,10);
    UI.Tile(X+549,Y+40,318,70,Gold,10,.07f);
    // The same commitment drives the counted rooms on the track below.
    Box(574,72,22,18,Gold);
    Stroke(579,71,579,64,Gold,3);
    Stroke(579,64,591,64,Gold,3);
    Stroke(591,64,591,71,Gold,3);
    Stroke(585,77,585,84,Ink,3);
    Print(TEXT("DIFFICULTY LOCK"),615,49,16,Muted,221);
    Print(FString::Printf(TEXT("%d room%s"),Rooms,Rooms==1?TEXT(""):TEXT("s")),614,69,25,Gold,221);
    Stroke(50,127,868,127,Muted,1,.35f);
    for(int I=0;I<Num;++I)
    {
        const auto Room=Next(R,I);
        const int Danger=VMPressure::Difficulty(Room);
        const uint32 Tint=PathColors[Danger];
        const float B=Center(I,Num);
        const bool Active=Slot==I;
        Path(263,365,340,B,Tint,Active);
        Path(819,B,892,365,Tint,Active);
        UI.Frame(X+339,Y+B-59,480,118,Tint,Active);
        Star(340,B,Active?12:7,Tint);
        if(Active) Star(340,B,5,Paper);
        if(!Pilot.PadActive && Num>1)
            UI.Cap(FString::FromInt(I+1),X+358,Y+B-46,31,Tint,Active);
        const float Heading=!Pilot.PadActive && Num>1?402.f:361.f;
        Print(FString(Paths[Danger]).ToUpper(),Heading,B-47,25,Tint,Num>1?118:180);
        Print(Pressure[Danger],795,B-44,21,Paper,246,1);
        Print(Terrain(Pilot.RoutePreviews[I].Plan),361,B-8,18,Muted,114);
        Box(484,B-5,1,16,VMChoiceUI::Edge);
        Print(Room.Boss()?TEXT("Boss encounter"):Room.Cache()?TEXT("Depot raid"):
            Room.Hold()?TEXT("Objective"):TEXT("Assault"),499,B-8,18,Paper,294);
        if(R.ShortVisit())
        {
            Print(Income[Danger],361,B+22,17,Muted,191);
            if(Danger==2) VMCrownPanel::Mark(X+580,Y+B+32,9,Gold,Line);
            Print(Prize[Danger],795,B+21,18,Danger==2?Gold:Danger?Ice:Paper,200,1);
        }
        else Print(TEXT("Reward cache"),361,B+22,17,Gold,228);
    }
    Star(892,365,9,C);
    const bool Locked=Num==1;
    if(Locked)
    {
        Print(TEXT("ROUTE COMMITTED"),580,210,19,C,375,.5f);
        Print(TEXT("Your last difficulty choice still applies."),580,241,21,Paper,459,.5f);
        Print(N.Departure()?TEXT("Collect your reward, then depart."):N.Boss()?TEXT("Next stop is the depot raid."):TEXT("Pick a new route after this room."),
            580,464,19,Muted,448,.5f);
    }
    UI.Tile(X+48,Y+609,819,62,Ink,11,.96f);
    UI.Spark(X+198,Y+640,6,Gold);
    Print(TEXT("ON DEFEAT"),69,628,19,Gold,146);
    Print(R.Stake?FString::Printf(TEXT("Lose this loadout and %d of %d carried bonus points."),(R.Stake+1)/2,R.Stake):
        FString(TEXT("Lose this loadout. Earned points stay banked.")),229,627,19,Paper,614);

    // Tactical inset uses the same generated footprint as the playable room.
    UI.Tile(X+914,Y+35,484,550,VMChoiceUI::Panel,15,.98f);
    Box(914,35,469,4,C);
    Print(N.Boss()?TEXT("BOSS CONTACT"):N.Cache()?TEXT("DEPOT RAID"):N.Hold()?TEXT("PLANETARY OBJECTIVE"):TEXT("ASSAULT"),938,56,17,C,387);
    Print(Job,936,82,33,Paper,440);
    Box(936,138,440,203,VMChoiceUI::Deep);
    for(int I=1;I<15;++I) Stroke(936+I*30,138,936+I*30,341,Ice,1,.12f);
    for(int I=1;I<7;++I) Stroke(936,138+I*30,1376,138+I*30,Ice,1,.12f);
    const float Zoom=FMath::Min(402.f/float(L.Bounds.GetSize().X),174.f/float(L.Bounds.GetSize().Y));
    const auto U=[&](FVector V){return 1156.f+float(V.X-L.Bounds.GetCenter().X)*Zoom;};
    const auto V=[&](FVector Pos){return 240.f+float(Pos.Y-L.Bounds.GetCenter().Y)*Zoom;};
    auto Tile=[&](const FBox& Block,uint32 Color,float Alpha)
    {
        const float A=FMath::Max(937.f,U(Block.Min)),B=FMath::Max(139.f,V(Block.Min));
        const float D=FMath::Min(1375.f,U(Block.Max)),E=FMath::Min(340.f,V(Block.Max));
        if(D>A && E>B) Box(A,B,FMath::Max(1.6f,D-A),FMath::Max(1.6f,E-B),Color,Alpha);
    };
    Tile(L.Bounds,C,.09f);
    // Collision bands extend past the terrain edges. Clip them to the walkable
    // rectangle and show elevation under cover. Reinforcement sites stay hidden.
    for(const auto& Grade:L.Grades)
    {
        const int Axis=Grade.A.X==Grade.B.X?1:0;
        const int Slices=Grade.A.Z==Grade.B.Z?1:8;
        for(int I=0;I<Slices;++I)
        {
            FBox Strip=L.Bounds;
            const auto A=FMath::Lerp(Grade.A,Grade.B,double(I)/Slices);
            const auto B=FMath::Lerp(Grade.A,Grade.B,double(I+1)/Slices);
            Strip.Min[Axis]=FMath::Max(Strip.Min[Axis],A[Axis]);
            Strip.Max[Axis]=FMath::Min(Strip.Max[Axis],B[Axis]);
            const float Opacity=FMath::Clamp(float(A.Z+B.Z)/4400.f,0.f,.18f);
            if(Opacity>.01f) Tile(Strip,Ice,Opacity);
        }
    }
    for(const auto& Block:L.Solids) Tile(Block,0x90ADCB,.73f);
    Star(U(L.Start),V(L.Start),6,Mint);
    Star(U(L.Stations[2]),V(L.Stations[2]),6,Gold);
    Star(946,360,6,Mint);
    Print(TEXT("Entry"),961,350,16,Mint,65);
    Box(1031,355,11,10,0x90ADCB,.73f);
    Print(TEXT("Cover"),1050,350,16,Paper,64);
    Star(1135,360,6,Gold);
    Print(TEXT("Exit"),1150,350,16,Gold,67);
    Print(Terrain(L.Plan),1374,348,19,Paper,127,1);
    Stroke(936,387,1376,387,Muted,1,.38f);
    Print(TEXT("THREAT"),938,401,16,C,420);
    Print(R.ShortVisit()?Risk[Rank]:TEXT("Enemy forces are unknown."),938,424,20,Paper,436);
    Print(TEXT("ROUTE COMMITMENT"),938,471,16,C,420);
    const FString Outlook=N.Departure()?TEXT("Depart after this room."):
        N.Hold() && Rooms==3?TEXT("Objective, boss, then depot raid."):
        N.Boss() && Rooms==2?TEXT("Boss, then depot raid."):
        N.ShortVisit() && N.Leg==5?TEXT("Assault, then the final boss."):
        N.Cache()?TEXT("The fabricator opens after the raid."):TEXT("Choose again at the next gate.");
    Print(Outlook,938,494,21,Paper,436);
    Print(FString::Printf(TEXT("Room %d of %d"),N.Leg,N.RoomCount()),938,543,17,Muted,154);
    Print(Rooms==1?FString(TEXT("Locked for this room")):
        FString::Printf(TEXT("Locked through room %d"),N.Leg+Rooms-1),1375,542,18,Gold,272,1);
    const bool Ready=!Party.ContainsByPredicate([&](const AVMPilot* Member){
        return Member->Kit.HP>0 && FVector::Dist2D(Member->GetActorLocation(),Pilot.State->Level.Stations[2])>520;
    });
    const bool Host=Pilot.HasAuthority();
    if(Host && Ready)
    {
        const FString TravelVerb=Num==3?FString(TEXT("Travel on "))+Paths[Rank]:
            N.Boss()?FString(TEXT("Face the boss")):FString(TEXT("Enter the depot"));
        UI.Button(Pilot.PadActive?TEXT("A"):TEXT("ENTER"),TravelVerb,X+936,Y+609,440,62,C,true);
    }
    else
    {
        UI.Tile(X+936,Y+609,440,62,VMChoiceUI::Well,10);
        Print(!Host?TEXT("The host chooses the route"):TEXT("Gather at the gate"),1156,625,23,Paper,407,.5f);
    }

    Stroke(48,699,1398,699,Muted,1,.38f);
    Print(TEXT("PLANET ROUTE"),49,720,17,Muted,151);
    Print(TEXT("Gold marks a lock"),49,750,16,Gold,146);
    for(int I=1;I<=R.RoomCount();++I)
    {
        const float Gap=R.ShortVisit()?119.f:57.f;
        const float A=217+(I-1)*Gap;
        auto Stop=R;
        Stop.Leg=I;
        if(I>=N.Leg && I<N.Leg+Rooms) Box(A-20,776,40,3,Gold);
        const uint32 Tone=I<=R.Leg?Rock:I==N.Leg?C:0x7489A7;
        if(I>1) Stroke(A-Gap+19,748,A-19,748,Tone,2,I<=N.Leg?.9f:.42f);
        if(I==N.Leg) Star(A,748,20,C);
        else if(Stop.Boss()) Star(A,748,16,Gold);
        if(R.ShortVisit() && Stop.Boss()) Print(TEXT("BOSS"),A,707,15,Gold,70,.5f);
        Print(FString::FromInt(I),A,739,16,I==N.Leg?Paper:Tone,28,.5f);
    }
    if(Num>1) UI.Key(Pilot.PadActive?TEXT("D-pad"):TEXT("1  2  3"),TEXT("Select"),X+914,Y+732,68,176);
    if(Host) UI.Key(Pilot.PadActive?TEXT("A"):TEXT("ENTER"),TEXT("Travel"),X+1091,Y+732,Pilot.PadActive?34:74,171);
    UI.Key(Pilot.PadActive?TEXT("B"):TEXT("ESC"),TEXT("Back"),X+1276,Y+732,Pilot.PadActive?34:52,120);
}
}

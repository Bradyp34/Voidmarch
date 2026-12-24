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
    const int Allies=FMath::Max(0,Party.Num()-1),Rank=VMPressure::Difficulty(N);
    const uint32 C=PathColors[Rank];
    constexpr uint32 Water[]={0x12629B,0x686899,0xBD4535,0x2673AF,0x854227,0x693488};
    constexpr uint32 Land[]={0x47BF93,0xB1ADCB,0xFF9659,0x73DEFF,0xF8B454,0xD77BFF};
    const uint32 Sea=Water[N.World],Rock=Land[N.World];
    const auto Patrol=VMVisit::Patrol(N);
    const int Hunt=VMCrown::Offer(N,N.Leg,N.Route);
    const bool Contract=Patrol!=VMVisit::EPatrol::None;
    const FString Job=N.Hold()?VMObjective::Title(N):N.Cache()?TEXT("Depot raid"):
        N.Boss()?VM::Bosses[VMVisit::BossIndex(N)]:TEXT("Break the blockade");
    auto Intel=[](const FVMRun& Room)
    {
        const auto Kind=VMVisit::Patrol(Room);
        if(Kind!=VMVisit::EPatrol::None) return FString::Printf(TEXT("%s  +%d escorts"),VMVisit::Name(Kind),VMVisit::Escorts);
        if(Room.Boss()) return FString(VMArena::AttackTitle(Room));
        if(Room.Cache()) return FString(TEXT("Fabricator"));
        return FString(Room.Hold()?TEXT("Objective"):TEXT("Assault"));
    };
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
        const float Bend=FMath::Sin(I*.056f+R.World)*18+FMath::Sin(I*.25f)*5;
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
    if(N.World==1 || N.World==4)
    {
        for(int I=0;I<15;++I)
        {
            const float T=I*2.4f,A=158+FMath::Sqrt(float(I))*20*FMath::Cos(T),B=365+FMath::Sqrt(float(I))*20*FMath::Sin(T);
            Crater(A+1,B+2,5+I%4*2,Rock);
            Crater(A,B,5+I%4*2,Ink);
        }
    }
    if(N.World==2)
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
    if(N.World==3)
    {
        Stroke(144,285,188,337,Paper,3);
        Stroke(188,337,172,362,Paper,3);
        Stroke(188,337,232,342,Paper,2);
        Stroke(172,362,214,419,Paper,3);
    }
    if(N.World>=3)
    {
        Stroke(34,426,274,309,Paper,3,.82f);
        Stroke(45,431,238,337,Rock,3);
        for(int I=0;I<8;++I) Star(46+I*31,441-15*I,2+I%4,Rock);
    }
    Star(158,365,10,Ink); Star(158,365,6,Paper);
    UI.Tile(X+37,Y+488,242,69,Ink,11,.93f);
    Print(FString(Worlds[R.World]).ToUpper(),158,491,28,Paper,232,.5f);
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
    auto PreviewPower=[&](const FVMRun& Room){
        return VMSurge::Forecast(Room,Pilot.Kit).Replace(TEXT(" / "),TEXT("   "));
    };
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
        const int Id=VMCrown::Offer(Room,Room.Leg,Room.Route);
        if(Id>=0)
        {
            const auto& Elite=VMCrown::Info(Id);
            VMCrownPanel::Mark(X+531,Y+B-31,10,Elite.Tint,Line);
            Print(Elite.Name,548,B-43,19,Elite.Tint,103);
        }
        Print(Room.Hold()?FString::Printf(TEXT("Waves of up to %d"),VMPressure::ActiveLimit(Room,Allies)):
            FString::Printf(TEXT("%d hostiles"),VMPressure::EnemyCount(Room,Allies)),795,B-44,21,Paper,Id>=0?136:221,1);
        Print(Terrain(Pilot.RoutePreviews[I].Plan),361,B-8,18,Muted,114);
        Box(484,B-5,1,16,VMChoiceUI::Edge);
        Print(Intel(Room),499,B-8,18,Paper,294);
        const FString Power=PreviewPower(Room);
        Print(FString::Printf(TEXT("+%d salvage"),VMEconomy::ClearPay(Room)),361,B+22,18,Gold,122);
        Print(FString::Printf(TEXT("+%d XP"),Room.ClearXP()),492,B+22,18,Ice,79);
        Print(Power.IsEmpty()?TEXT("Reward cache"):Power,795,B+22,17,Power.IsEmpty()?Muted:Mint,213,1);
    }
    Star(892,365,9,C);
    const bool Locked=N.Boss() || N.Cache();
    if(Locked)
    {
        Print(TEXT("ROUTE COMMITTED"),580,210,19,C,375,.5f);
        Print(TEXT("Difficulty set at the objective gate"),580,241,21,Paper,459,.5f);
        Print(N.Boss()?TEXT("Next stop is the depot raid."):N.Leg==12?TEXT("Depart after this room."):TEXT("Pick a new route after this room."),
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
    if(Hunt>=0)
    {
        const auto& Elite=VMCrown::Info(Hunt);
        Print(TEXT("CROWN HUNT"),938,56,17,Elite.Tint,395);
        VMCrownPanel::Mark(X+1347,Y+94,23,Elite.Tint,Line);
        Print(FString(TEXT("Hunt the "))+Elite.Name+TEXT(" elite"),936,82,32,Paper,380);
    }
    else
    {
        Print(N.Boss()?TEXT("BOSS CONTACT"):N.Cache()?TEXT("DEPOT RAID"):N.Hold()?TEXT("PLANETARY OBJECTIVE"):TEXT("ASSAULT"),938,56,17,C,387);
        Print(Job,936,82,33,Paper,440);
    }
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
    if(Hunt>=0)
    {
        const auto& Elite=VMCrown::Info(Hunt);
        Print(Elite.Danger,938,395,21,Paper,437);
        Print(TEXT("Interrupt the cast with an eye shot or melee hit."),938,426,17,Muted,437);
        Print(TEXT("DEFEAT IT TO GIVE YOUR SQUAD ITS POWER"),938,466,16,Elite.Tint,438);
        Print(Elite.Power,938,493,20,Paper,436);
        Print(TEXT("Keep it through the next depot."),938,522,17,Elite.Tint,437);
        const FString Stake=Contract?FString::Printf(TEXT("     +%d patrol pay included"),VMVisit::Bounty):FString();
        Print(TEXT("Difficulty locks for 1 room")+Stake,938,551,17,Gold,437);
    }
    else
    {
        Print(N.Boss()?TEXT("ARENA HAZARD"):N.Cache()?TEXT("AFTER CLEAR"):Contract?TEXT("PATROL BOUNTY"):TEXT("AFTER THIS ROOM"),938,403,16,C,420);
        auto BossRoom=N;
        ++BossRoom.Leg;
        const FString Outlook=N.Hold()?FString::Printf(TEXT("%s uses %s"),Bosses[VMVisit::BossIndex(BossRoom)],VMArena::AttackTitle(BossRoom)):
            N.Boss()?FString(VMArena::AttackTitle(N)):N.Cache()?FString(TEXT("Spend salvage at the fabricator")):
            Contract?FString::Printf(TEXT("%d extra salvage included in pay"),VMVisit::Bounty):VMObjective::Title(BossRoom);
        Print(Outlook,938,427,22,Paper,436);
        Print(Rooms==3?TEXT("Locked for the objective, boss and depot raid."):
            Rooms==2?TEXT("Locked for the boss and depot raid."):
            N.Cache()?TEXT("Locked for the depot raid."):TEXT("Choose again at the next gate."),938,461,18,Gold,436);
        Print(TEXT("YOUR CACHE"),938,505,16,C,430);
        const FString Forecast=PreviewPower(N);
        const FString LootNote=N.Boss() && Pilot.Kit.Rank<3?
            (Pilot.Kit.Path<0?TEXT("Choose your class path"):TEXT("Class path rank available")):
            Forecast.IsEmpty()?FString(TEXT("Choose one of three rewards")):TEXT("Surge offered    ")+Forecast;
        Print(LootNote,938,531,22,Gold,436);
    }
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
    for(int I=1;I<=12;++I)
    {
        const float A=160+I*57;
        if(I>=N.Leg && I<N.Leg+Rooms) Box(A-20,776,40,3,Gold);
        const uint32 Tone=I<=R.Leg?Rock:I==N.Leg?C:0x7489A7;
        if(I>1) Stroke(A-45,748,A-12,748,Tone,2,I<=N.Leg?.9f:.42f);
        if(I==N.Leg) Star(A,748,20,C);
        else if(I%4==3) Star(A,748,16,Gold);
        Print(FString::FromInt(I),A,739,16,I==N.Leg?Paper:Tone,28,.5f);
    }
    if(Num>1) UI.Key(Pilot.PadActive?TEXT("D-pad"):TEXT("1  2  3"),TEXT("Select"),X+914,Y+732,68,176);
    if(Host) UI.Key(Pilot.PadActive?TEXT("A"):TEXT("ENTER"),TEXT("Travel"),X+1091,Y+732,Pilot.PadActive?34:74,171);
    UI.Key(Pilot.PadActive?TEXT("B"):TEXT("ESC"),TEXT("Back"),X+1276,Y+732,Pilot.PadActive?34:52,120);
}
}

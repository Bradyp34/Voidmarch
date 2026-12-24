#pragma once
#include "VMGame.h"
#include "VMWeaponTrait.h"

namespace VMRange
{
bool Enabled(const AVMState& S);
bool Active(const AVMState& S);
void Start(AVMState& S);
void Tick(AVMState& S,float Dt);
bool Input(AVMPilot& P,APlayerController& PC);
bool Select(AVMPilot& P,int32 Gun);
#if !UE_BUILD_SHIPPING
void Test(AVMState& S,AVMPilot& P,APlayerController& PC,int Step,bool Snaps);
#endif

inline FString ToggleLabel(const AVMPilot& P)
{
    if((P.PadActive?P.PadBinds:P.Binds)[VM::PackKey].IsValid())
        return P.Button(VM::PackKey);
    return !P.Binds.Contains(EKeys::T)?FString(TEXT("T")):FString(TEXT("Bind Inventory"));
}

// The sight, weapon, health and ability panels are the same ones used in a run.
// Keep the central lanes clear and leave the regular minimap in the upper right.
template<class TRect,class TLine,class TLabel>
void Panel(const AVMPilot& P,float W,const TRect& Rect,const TLine& Line,const TLabel& Label)
{
    using namespace VM;
    const auto& K=P.Kit;
    if(P.State && VMBlade::Practice(*P.State))
    {
        const auto& C=VMBlade::Info(K.Blade);
        const bool Found=K.BladeRoll.Level>0;
        const int N=UE_ARRAY_COUNT(Blades);
        const uint32 Tint=Found?C.Color:Muted;
        Rect(32,30,398,362,Ink,.94f);
        Rect(32,30,4,362,Tint);
        Label(TEXT("BLADE RANGE"),52,43,17,Tint);
        Label(FString::Printf(TEXT("%02d  /  %02d"),K.Blade+1,N),410,43,17,Muted,1);
        Label(Blades[K.Blade],51,70,28,Paper,0,355);
        for(int I=0;I<N;++I)
            Rect(52+I*358.f/N,115,358.f/N-4,4,I==K.Blade?Tint:0x344D63);
        Label(Found?C.Name:TEXT("Starter gear"),52,132,23,Tint,0,227);
        Label(Found?TEXT("FOUND  /  LV 1"):TEXT("NO ART"),409,138,16,Found?Mint:Muted,1,125);
        const FString Rule=Found?C.Effect:TEXT("Starter blades reflect shots without an art.");
        int Split=0;
        for(int I=1;I<Rule.Len();++I)
            if(Rule[I]==' ' && !FChar::IsDigit(Rule[I-1]) &&
                FMath::Abs(Rule.Len()-2*I)<FMath::Abs(Rule.Len()-2*Split)) Split=I;
        if(Rule.Len()<41 || !Split) Label(Rule,52,177,18,Paper,0,357);
        else
        {
            Label(Rule.Left(Split),52,168,18,Paper,0,357);
            Label(Rule.Mid(Split+1),52,190,18,Paper,0,357);
        }
        Rect(50,223,361,35,0x22374A);
        Label(FString::Printf(TEXT("[%s]   Face a bolt and swing as it arrives"),*P.Button(MeleeKey)),
            61,230,17,Paper,0,337);
        Label(Found?TEXT("Parry or land 3 swings to trigger the art."):TEXT("The caster's practice bolts deal no damage."),
            52,265,17,Found?Tint:Muted,0,359);
        Label(ToggleLabel(P),52,297,17,Ice,0,148);
        Label(Found?TEXT("Try starter gear"):TEXT("Try found gear"),409,297,17,Paper,1,193);
        Label(P.PadActive?TEXT("D-pad left / right"):TEXT("Wheel or arrows"),52,326,17,Ice,0,152);
        Label(TEXT("Switch blade"),409,326,17,Paper,1);
        Label(P.Button(UseKey),52,355,17,Ice,0,148);
        Label(TEXT("Reset range"),409,355,17,Paper,1);
        Rect(W-284,24,257,71,Ink,.92f);
        Label(TEXT("PARRIES"),W-219,32,15,Muted,.5f);
        Label(TEXT("ARTS"),W-93,32,15,Muted,.5f);
        Label(FString::FromInt(P.RangeParries),W-219,52,25,Tint,.5f,105);
        Label(FString::FromInt(P.RangeArts),W-93,52,25,Mint,.5f,108);
        return;
    }
    if(P.State && VMCore::Practice(*P.State))
    {
        const auto& C=VMCore::Info(K.Power);
        const bool Found=K.PowerRoll.Level>0;
        const bool Ready=VMCore::Live(P);
        const int N=UE_ARRAY_COUNT(Powers);
        const uint32 Tint=Found?C.Color:Muted;
        Rect(32,30,398,346,Ink,.94f);
        Rect(32,30,4,346,Tint);
        Label(TEXT("ORDNANCE RANGE"),52,43,17,Tint);
        Label(FString::Printf(TEXT("%02d  /  %02d"),K.Power+1,N),410,43,17,Muted,1);
        Label(Powers[K.Power],51,70,28,Paper,0,355);
        for(int I=0;I<N;++I)
            Rect(52+I*358.f/N,115,358.f/N-4,4,I==K.Power?Tint:0x344D63);
        Label(Found?C.Name:TEXT("Starter gear"),52,132,23,Tint,0,227);
        Label(Found?TEXT("FOUND  /  LV 1"):TEXT("NO CORE"),409,138,16,Found?Mint:Muted,1,125);
        const FString Rule=Found?C.Effect:TEXT("Switch to found gear to try its second effect.");
        int Split=0;
        for(int I=1;I<Rule.Len();++I)
            if(Rule[I]==' ' && !FChar::IsDigit(Rule[I-1]) &&
                FMath::Abs(Rule.Len()-2*I)<FMath::Abs(Rule.Len()-2*Split)) Split=I;
        if(Rule.Len()<41 || !Split) Label(Rule,52,177,18,Paper,0,357);
        else
        {
            Label(Rule.Left(Split),52,168,18,Paper,0,357);
            Label(Rule.Mid(Split+1),52,190,18,Paper,0,357);
        }
        Rect(50,223,361,35,0x22374A);
        FString Help;
        if(P.PendingSpell>=0 || !P.State->Thrown.IsEmpty())
            Help=Found?TEXT("Watch for the core at impact"):TEXT("Watch where it lands");
        else if(Ready && P.Casting()) Help=TEXT("Aim at the floating core");
        else if(Ready) Help=FString::Printf(TEXT("[%s]   Shoot the floating core"),*P.Button(FireKey));
        else if(P.Grenade>0) Help=FString::Printf(TEXT("[%s]   Refill to try again"),*P.Button(UseKey));
        else Help=FString::Printf(TEXT("[%s]   %s"),*P.Button(CastKey),IsGrenade(K.Power)?TEXT("Throw a grenade"):TEXT("Cast a spell"));
        Label(Help,61,230,17,Ready?Tint:Paper,0,337);
        Label(ToggleLabel(P),52,274,17,Ice,0,148);
        Label(Found?TEXT("Try starter gear"):TEXT("Try found gear"),409,274,17,Paper,1,193);
        Label(P.PadActive?TEXT("D-pad left / right"):TEXT("Wheel or arrows"),52,305,17,Ice,0,152);
        Label(TEXT("Switch ordnance"),409,305,17,Paper,1);
        Label(P.Button(UseKey),52,336,17,Ice,0,148);
        Label(TEXT("Reset range"),409,336,17,Paper,1);
        Rect(W-284,24,257,71,Ink,.92f);
        Label(TEXT("CORES SHOT"),W-219,32,15,Muted,.5f);
        Label(TEXT("DAMAGE"),W-93,32,15,Muted,.5f);
        Label(FString::FromInt(P.RangeCores),W-219,52,25,Tint,.5f,105);
        Label(FString::FromInt(K.DamageDone),W-93,52,25,Mint,.5f,108);
        return;
    }
    const auto& Arm=K.Arm();
    const uint32 Tint=Tints[Arm.Element];
    const int Count=UE_ARRAY_COUNT(Guns);
    Rect(32,30,342,299,Ink,.94f);
    Rect(32,30,4,299,Tint);
    Label(TEXT("WEAPON RANGE"),51,41,17,Tint);
    Label(FString::Printf(TEXT("%02d  /  %02d"),K.Gun+1,Count),354,41,17,Paper,1);
    Label(Arm.Name,50,66,27,Paper,0,302);
    Label(FString::Printf(TEXT("%s    /    %d RPM    /    %.2f s reload"),
        Elements[Arm.Element],FMath::RoundToInt(60.f/K.Period()),K.ReloadTime()),51,104,17,Muted,0,303);
    for(int I=0;I<Count;++I)
        Rect(51+I*303.f/Count,136,303.f/Count-3,4,I==K.Gun?Tint:0x3D5266);
    const auto& Trait=VMWeaponTrait::Info(K.Gun);
    const bool ActiveTrait=VMWeaponTrait::Practice(P);
    Label(Trait.Name,51,147,22,ActiveTrait?Trait.Color:Muted,0,211);
    Label(ActiveTrait?TEXT("TRAIT ON"):TEXT("TRAIT OFF"),354,151,16,ActiveTrait?Mint:Gold,1,85);
    // Balance the two lines without separating a value from its unit.
    const FString Rule(Trait.Rule);
    int Split=0;
    for(int I=1;I<Rule.Len();++I)
        if(Rule[I]==' ' && !FChar::IsDigit(Rule[I-1]) &&
            FMath::Abs(Rule.Len()-2*I)<FMath::Abs(Rule.Len()-2*Split)) Split=I;
    if(Split==0) Label(Rule,51,185,17,Paper,0,303);
    else
    {
        Label(Rule.Left(Split),51,175,17,Paper,0,303);
        Label(Rule.Mid(Split+1),51,196,17,Paper,0,303);
    }
    Label(TEXT("Each shot counts once, even with pellets."),51,219,15,Muted,0,303);
    Line(51,243,354,243,0x3D5266,1);
    Label(ToggleLabel(P),51,249,17,Ice,0,166);
    Label(ActiveTrait?TEXT("Disable trait"):TEXT("Enable trait"),354,249,17,Paper,1);
    Label(P.PadActive?TEXT("D-pad left / right"):TEXT("Wheel or arrows"),51,274,17,Ice,0,166);
    Label(TEXT("Switch gun"),354,274,17,Paper,1);
    Label(P.Button(UseKey),51,299,17,Ice,0,166);
    Label(TEXT("Reset range"),354,299,17,Paper,1);
    Rect(W-247,24,222,71,Ink,.92f);
    Line(W-141,37,W-141,83,0x354A5F,1);
    Label(TEXT("SHOTS"),W-193,32,15,Muted,.5f);
    Label(TEXT("DAMAGE"),W-83,32,15,Muted,.5f);
    Label(FString::FromInt(K.Shots),W-193,52,25,Paper,.5f,91);
    Label(FString::FromInt(K.DamageDone),W-83,52,25,Mint,.5f,104);
}
}

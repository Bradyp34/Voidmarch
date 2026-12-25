#include "VMCrown.h"
#include "VMGame.h"
#include "VMPressure.h"
#include "Components/CapsuleComponent.h"

namespace VMCrown
{
namespace
{
constexpr float Recovery=5.5f;
constexpr double TargetRange=2300.;

FVector CrownSource(const FVMFoe& F)
{
    return F.Pos+FVector(0,0,F.Type==0?44:F.Type==1?105:125);
}

// Match the rendered ring on ramps and crate tops. A player standing on
// a different piece of cover above the marked floor can jump clear.
double Surface(const FVMLevel& Level,const FVector& At,double Limit)
{
    double Z=Level.Floor(At);
    for(const FBox& B:Level.Solids)
        if(B.Max.Z>Z && B.Max.Z<=Limit+9 && B.IsInsideXY(At)) Z=B.Max.Z;
    return Z;
}

FVector Footprint(const FVMLevel& Level,const AVMPilot& P)
{
    FVector At=P.GetActorLocation();
    At.Z=Surface(Level,At,At.Z-P.GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
    return At;
}

bool AimCrown(const AVMState& S,const FVMFoe& F,FVector& Mark)
{
    const FVector From=CrownSource(F);
    double Nearest=TargetRange*TargetRange;
    bool Found=false;
    for(const auto* P:S.Team())
    {
        if(P->Kit.HP<=0) continue;
        const FVector At=P->GetActorLocation();
        const double D=FVector::DistSquared(From,At);
        if(D>=Nearest || !S.Clear(From,At,2)) continue;
        const FVector Foot=Footprint(S.Level,*P);
        if(F.Crown<=Rime && !S.Clear(From,Foot+FVector(0,0,14),2)) continue;
        Nearest=D;
        Mark=Foot;
        Found=true;
    }
    return Found;
}

bool CanHelp(const FVMFoe& Target,int32 Kind,bool Self)
{
    if(Target.HP<=0 || Target.MaxHP<=0 || Target.Boss || Target.Arrival<1) return false;
    if(Kind==Briar) return Target.HP<Target.MaxHP;
    if(Kind==Eclipse) return Target.CrownHaste<=0;
    return Target.Shield<Target.MaxHP*(Self?.125f:.25f);
}

bool InReach(const AVMState& S,const FVMFoe& F,const FVMFoe& Ally)
{
    if(&Ally==&F || !CanHelp(Ally,F.Crown,false)) return false;
    const FVector From=CrownSource(F),To=CrownSource(Ally);
    return FVector::DistSquared(From,To)<=FMath::Square(Info(F.Crown).Radius) && S.Clear(From,To,2);
}

void Help(FVMFoe& Target,int32 Kind,float Strength)
{
    switch(Kind)
    {
    case Briar:
        Target.HP=FMath::Min(Target.MaxHP,Target.HP+Target.MaxHP*.25f*Strength);
        break;
    case Eclipse:
        Target.CrownHaste=5.f*Strength;
        break;
    case Bastion:
        // A new pulse can replenish a damaged shield but never stacks capacity.
        Target.Shield=Target.MaxHP*.25f*Strength;
        Target.MaxShield=FMath::Max(Target.MaxShield,Target.Shield);
        break;
    }
}

void SupportPulse(AVMState& S,FVMFoe& F)
{
    bool Helped=false;
    for(auto& Ally:S.Foes)
    {
        if(!InReach(S,F,Ally)) continue;
        Help(Ally,F.Crown,1.f);
        S.FX(CrownSource(F),CrownSource(Ally),Info(F.Crown).Tint,0,-1);
        Helped=true;
    }
    if(!Helped && CanHelp(F,F.Crown,true)) Help(F,F.Crown,.5f);
}

void BlastMark(AVMState& S,const FVMFoe& F)
{
    const auto Team=S.Team();
    const float Pressure=VMPressure::DamageScale(S.Run,FMath::Max(0,Team.Num()-1));
    const float Damage=F.Crown==Ember?26.f:F.Crown==Storm?16.f:18.f;
    const FVector From=CrownSource(F),Center=F.CrownPoint+FVector(0,0,14);
    const float Radius=Info(F.Crown).Radius;
    for(auto* P:Team)
    {
        if(P->Kit.HP<=0 || P->Guard>0) continue;
        const FVector At=P->GetActorLocation();
        auto Hits=[&](FVector Point)
        {
            if(FVector::DistSquared2D(Point,F.CrownPoint)>Radius*Radius) return false;
            const double Height=Point.Z-Surface(S.Level,Point,F.CrownPoint.Z);
            return Height<=190 && Height>=-120 && S.Clear(From,Point) && S.Clear(Center,Point);
        };
        if(!Hits(At))
        {
            if(VMEvade::Armed(*P) && Hits(P->Evade.Start))
                VMEvade::Escaped(*P,S.Foes.IndexOfByPredicate([&](const FVMFoe& X){return &X==&F;}),From);
            continue;
        }
        P->Wound(Damage*Pressure,FVMThreat::Crown(S.Run,F));
        if(F.Crown==Rime && P->Kit.HP>0 && P->DashCooldown<2.f)
        {
            P->DashCooldown=2.f;
            S.CrownFX(F.Crown,Frosted,At,P,S.Run.Serial);
            P->ForceNetUpdate();
        }
    }
}

void Recover(FVMFoe& F)
{
    F.CrownCast=0;
    F.CrownRepeat=false;
    F.CrownRest=Recovery;
    F.Wait=FMath::Max(F.Wait,.65f);
}

bool InFight(const AVMState& S,const FVMFoe& F)
{
    return S.Run.Stage==VM::Fight && S.Run.WaveBand>0 && S.Run.Countdown<=0 &&
        F.Crown>=0 && F.Crown<Count && F.HP>0 && !F.Boss && F.Arrival>=1;
}
}

void Break(AVMState& S,FVMFoe& F,AVMPilot& P)
{
    if(!S.HasAuthority() || !InFight(S,F) || F.CrownCast<=0 ||
       P.State!=&S || P.Kit.HP<=0 || P.Proc) return;
    Recover(F);
    F.Interrupt();
    F.Freeze=FMath::Max(F.Freeze,2.f);
    F.ControlLock=FMath::Max(F.ControlLock,F.Freeze+2.5f);
    P.Tell(TEXT("Attack interrupted. Elite stunned for 2 s."),-1);
    S.CrownFX(F.Crown,Shatter,CrownSource(F),&P,S.Run.Serial);
}

void Tick(AVMState& S,FVMFoe& F,float Dt)
{
    if(!S.HasAuthority() || Dt<=0) return;
    if(!InFight(S,F) || F.Freeze>0)
    {
        if(F.CrownCast>0) Recover(F);
        return;
    }
    const bool Ground=F.Crown<=Rime;
    if(F.CrownCast<=0)
    {
        F.CrownRest=FMath::Max(0.f,F.CrownRest-Dt);
        if(F.CrownRest>0 || F.Attack>0 || F.Vaulting()) return;
        // No target means normal movement and attacks can continue this tick.
        FVector Mark=FVector::ZeroVector;
        if(!AimCrown(S,F,Mark) || (!Ground && !CanHelp(F,F.Crown,true) &&
           !S.Foes.ContainsByPredicate([&](const FVMFoe& Other){return InReach(S,F,Other);})))
        {
            F.CrownRest=.2f;
            return;
        }
        F.CrownRepeat=false;
        F.CrownPoint=Ground?Mark:FVector(F.Pos);
        F.CrownCast=.001f;
        F.Speed=F.PathTime=0;
        F.Yaw=float((Mark-F.Pos).Rotation().Yaw);
        S.CrownFX(F.Crown,Prepare,CrownSource(F),nullptr,S.Run.Serial);
        return;
    }

    if(F.Attack>0 || F.Vaulting()){Recover(F);return;}
    F.CrownCast+=Dt/(F.CrownRepeat?SecondBoltSeconds:CastSeconds);
    if(F.CrownCast<1) return;
    const bool DoubleStrike=F.Crown==Storm && !F.CrownRepeat;
    Recover(F);
    if(!Ground) F.CrownPoint=F.Pos;
    S.CrownFX(F.Crown,Release,F.CrownPoint,nullptr,S.Run.Serial);
    if(Ground) BlastMark(S,F);
    else SupportPulse(S,F);
    // Wound can trigger a retaliatory kill or stun. Never resurrect that cast.
    if(DoubleStrike && F.HP>0 && F.Freeze<=0)
    {
        F.CrownRepeat=true;
        F.CrownCast=.001f;
        S.CrownFX(F.Crown,Prepare,CrownSource(F),nullptr,S.Run.Serial);
    }
}
}

#if !UE_BUILD_SHIPPING
#include "Engine/World.h"

bool VMCrown::TestCombat(AVMPilot& P)
{
    if(!P.State || !P.State->Test || !P.IsLocallyControlled() ||
        P.GetNetMode()!=NM_Standalone || P.State->Team().Num()!=1) return false;
    auto& S=*P.State;
    TGuardValue<FVMRun> Run(S.Run,FVMRun());
    TGuardValue<FVMLevel> Level(S.Level,FVMLevel());
    TGuardValue<TArray<FVMFoe>> Foes(S.Foes,{});
    TGuardValue<TArray<FVMEffect>> Effects(S.Effects,{});
    TGuardValue<TSharedPtr<VMImpact::FPool>> Pool(S.ImpactPool,{});
    TGuardValue<FVMKit> Kit(P.Kit,FVMKit());
    TGuardValue<float> Guard(P.Guard,0),Harm(P.Harm,0),Volume(P.Volume,0),DashTime(P.DashCooldown,0);
    TGuardValue<float> Message(P.MessageTime,0),Flash(P.CrownFlash,0),Until(P.CrownUntil,0);
    TGuardValue<int32> Receipt(P.CrownReceipt,INDEX_NONE),Serial(P.CrownSerial,INDEX_NONE),Bursts(P.CrownBursts,0);
    TGuardValue<FString> Notice(P.Notice,FString());
    TGuardValue<bool> Secondary(P.Proc,false);
    S.Run.World=0;
    S.Run.Leg=5;
    S.Run.Stage=VM::Fight;
    S.Run.WaveBand=3;

    // Give the existing pawn a flat test floor without moving it or changing its camera.
    const FVector At=P.GetActorLocation();
    FVMGrade& Pad=S.Level.Grades.AddDefaulted_GetRef();
    Pad.A=At-FVector(4000,0,P.GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
    Pad.B=Pad.A+FVector(8000,0,0);
    Pad.Width=2*(4000+FMath::Abs(At.Y));
    const FVector Floor=Footprint(S.Level,P);
    constexpr float Life=200;
    auto& Mob=S.Foes;
    Mob.SetNum(4);
    auto& F=Mob[0];
    auto& Ally=Mob[1];
    auto& Behind=Mob[2];
    auto& Far=Mob[3];
    int32 Checks=0,Errors=0;
    auto Check=[&](bool Ok,const TCHAR* What)
    {
        ++Checks;
        if(Ok) return;
        ++Errors;
        UE_LOG(LogTemp,Error,TEXT("VM CROWN COMBAT FAIL id=%d %s"),F.Crown,What);
    };
    auto Reset=[&](int32 Id)
    {
        P.Guard=P.DashCooldown=0;
        P.Kit.HP=Life;
        P.Kit.Op=1;
        for(auto& Target:Mob)
        {
            Target=FVMFoe();
            Target.HP=100;Target.MaxHP=Life;
            Target.Arrival=1;
        }
        F.Crown=Id;
        F.CrownRest=0;
        F.Pos=Floor+FVector(800,0,0);
        Ally.Pos=Floor+FVector(550,0,0);
        Behind.Pos=Floor+FVector(800,300,0);
        Far.Pos=Floor+FVector(2200,0,0);
        S.Level.Solids.Reset();
        S.Level.Solids.Add(FBox(Floor+FVector(200,100,-100),Floor+FVector(1200,130,600)));
    };
    auto Advance=[&](int32 Steps){for(int32 I=0;I<Steps;++I) Tick(S,F,.05f);};
    for(int32 Id=0;Id<Count;++Id)
    {
        Reset(Id);
        Advance(1);
        Check(F.CrownCast>0 && (Id<=Rime?F.CrownPoint.Equals(Floor):F.CrownPoint==F.Pos),TEXT("acquire"));
        Advance(32);
        Check(F.CrownCast>.9f && P.Kit.HP==Life && Ally.HP==100 &&
            !Ally.CrownHaste && !Ally.Shield,TEXT("windup"));
        Advance(1);
        Check(Id==Storm?F.CrownRepeat && F.CrownCast>0:!F.CrownCast && F.CrownRest>0,TEXT("recovery"));
        Check(Behind.HP==100 && !Behind.CrownHaste && !Behind.Shield &&
            Far.HP==100 && !Far.CrownHaste && !Far.Shield,TEXT("cover and range"));
        if(Id<=Rime)
        {
            const float TakenDamage=Life-P.Kit.HP;
            Check(TakenDamage>0 && P.DashCooldown==(Id==Rime?2.f:0.f),TEXT("attack and dash penalty"));
            P.Guard=0;
            Advance(19);
            Check(Life-P.Kit.HP==TakenDamage,TEXT("no damage between strikes"));
            Advance(1);
            Check(!F.CrownRepeat && !F.CrownCast && (Id==Storm?Life-P.Kit.HP>TakenDamage:
                Life-P.Kit.HP==TakenDamage),TEXT("second bolt only"));
            Reset(Id);
            Advance(1);
            S.Level.Solids.Add(FBox(Floor+FVector(400,-100,-10),Floor+FVector(430,100,500)));
            Advance(55);
            Check(P.Kit.HP==Life && !P.DashCooldown,TEXT("cover after mark"));
            Reset(Id);
            P.Guard=2;
            Advance(55);
            Check(P.Kit.HP==Life && !P.DashCooldown,TEXT("guard protects"));
        }
        else
        {
            Check(P.Kit.HP==Life && F.HP==100 && !F.CrownHaste && !F.Shield,TEXT("support excludes self"));
            if(Id==Briar) Check(Ally.HP==150,TEXT("heal"));
            if(Id==Eclipse) Check(Ally.CrownHaste==5,TEXT("haste"));
            if(Id==Bastion) Check(Ally.MaxShield==50 && Ally.Shield==50,TEXT("shield"));
            Reset(Id);
            Ally.HP=0;
            Advance(34);
            Check(!Ally.HP && !Ally.CrownHaste && !Ally.Shield,TEXT("no resurrection"));
            Check(Id==Briar?F.HP==125:Id==Eclipse?F.CrownHaste==2.5f:F.Shield==25,TEXT("solo fallback"));
        }

        Reset(Id);
        Advance(2);
        P.Proc=true;
        Break(S,F,P);
        P.Proc=false;
        Check(F.CrownCast>0,TEXT("secondary hits do not interrupt"));
        Break(S,F,P);
        Check(!F.CrownCast && !F.CrownRepeat && F.Freeze==2 && F.CrownRest>0,TEXT("shattered"));
        Advance(55);
        Check(P.Kit.HP==Life && Ally.HP==100 && !Ally.Shield && !Ally.CrownHaste,TEXT("cancelled payoff"));
        Reset(Id);
        Advance(2);
        F.Freeze=.5f;
        Advance(1);
        Check(!F.CrownCast && F.CrownRest>0,TEXT("cancel on stun"));
    }
    Reset(Storm);
    Advance(34);
    Break(S,F,P);
    Check(!F.CrownCast && !F.CrownRepeat && F.Freeze==2,TEXT("interrupt second bolt"));
    Reset(Bastion);
    Ally.Shield=80;
    Ally.MaxShield=90;
    F.Shield=F.MaxShield=30;
    Advance(40);
    Check(!F.CrownCast && Ally.Shield==80 && Ally.MaxShield==90,TEXT("stronger shield preserved"));
    Reset(Ember);
    F.Attack=.2f;
    Advance(1);
    Check(!F.CrownCast && F.Attack==.2f,TEXT("no overlapping attack"));
    F.Attack=0;
    P.Kit.HP=0;
    Advance(1);
    Check(!F.CrownCast,TEXT("ignore downed"));
    Reset(Ember);
    S.Level.Solids.Add(FBox(Floor+FVector(400,-100,-10),Floor+FVector(430,100,500)));
    Advance(1);
    Check(!F.CrownCast,TEXT("no aim through wall"));
    Reset(Ember);
    Advance(1);
    F.CrownPoint+=FVector(0,-Info(Ember).Radius-1,0);
    Advance(33);
    Check(P.Kit.HP==Life,TEXT("stationary mark misses pilot outside radius"));
    // Two actual pilot capsules. A nearer teammate attracts the mark, but
    // moving away cannot pull it onto the captain or redirect the second hit.
    Reset(Storm);
    FActorSpawnParameters Params;
    Params.ObjectFlags|=RF_Transient;
    Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    const FVector Offset(550,0,0);
    auto* Friend=S.GetWorld()->SpawnActor<AVMPilot>(At+Offset,FRotator::ZeroRotator,Params);
    if(Friend) Friend->SpawnDefaultController();
    const bool Joined=Friend && S.Team().Contains(Friend);
    Check(Joined,TEXT("squad setup"));
    if(Joined)
    {
        Friend->State=&S;
        Friend->Kit=FVMKit();
        Friend->Kit.HP=Life;
        Friend->Guard=Friend->DashCooldown=0;
        Advance(1);
        Check(F.CrownPoint.Equals(Floor+Offset,1.),TEXT("nearest visible pilot"));
        Friend->SetActorLocation(At+FVector(100,0,0),false,nullptr,ETeleportType::TeleportPhysics);
        Advance(53);
        Check(F.CrownPoint.Equals(Floor+Offset,1.) && P.Kit.HP==Life &&
            Friend->Kit.HP==Life,TEXT("both bolts stay on the mark"));

        Reset(Rime);
        Advance(34);
        Check(Friend->Kit.HP<Life && P.Kit.HP<Life && P.DashCooldown==2 &&
            Friend->DashCooldown==2,TEXT("both exposed pilots hit"));
        Reset(Ember);
        Friend->SetActorLocation(At+FVector(800,300,0),false,nullptr,ETeleportType::TeleportPhysics);
        Advance(1);
        Check(F.CrownPoint.Equals(Floor,1.),TEXT("skip nearer pilot behind wall"));
    }
    if(Friend) Friend->Destroy();
    for(auto& FX:S.Effects) if(auto* Actor=FX.Actor.Get()) Actor->Destroy();
    UE_LOG(LogTemp,Display,TEXT("VM CROWN COMBAT types=%d checks=%d errors=%d"),Count,Checks,Errors);
    return !Errors;
}
#endif

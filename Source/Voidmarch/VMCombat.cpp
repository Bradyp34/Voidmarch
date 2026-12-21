#include "VMGame.h"
#include "VMHandling.h"
#include "Camera/CameraComponent.h"

void AVMState::DamageFoe(int32 I,float Amount,int32 Element,AVMPilot* P,bool Critical)
{
    if(!Foes.IsValidIndex(I) || Foes[I].HP<=0 || Run.Stage!=VM::Fight) return;
    FVMFoe& F=Foes[I];
    if(Critical) Amount*=P && P->Kit.Has(9)?2.392f:1.84f;
    if(Element==VM::Heat || Element==VM::Toxic)
    {
        F.Burn=Element==VM::Heat?2.6f:1.5f;
        F.Instigator=P;
        if(P && P->Kit.Op==3 && Element==VM::Heat) Amount*=1.35f;
    }
    if(Element==VM::Cold || Element==VM::Void)
    {
        F.Slow=Element==VM::Cold?(P && P->Kit.Op==7?2.8f:1.45f):.44f;
        if(P && P->Kit.Op==4 && Element==VM::Void) P->Skill=FMath::Max(0.f,P->Skill-.45f);
    }
    if(P && P->FirstShot && P->Kit.Has(3) && !P->Proc)
    {
        F.Freeze=F.Boss?.32f:1.3f;
        P->FirstShot=false;
    }
    if(P && P->Buff>0) Amount*=1.35f;
    float Initial=F.Shield+F.HP;
    if(F.Shield>0)
    {
        float Factor=Element==VM::Shock?(P && P->Kit.Op==6?3.5f:2.1f):Element==VM::Void?1.4f:.83f;
        float Used=FMath::Min(Amount*Factor,F.Shield);
        F.Shield-=Used;
        Amount=FMath::Max(0.f,Amount-Used/Factor);
        if(F.Shield<=0 && P && P->Kit.Has(11)) P->Guard=FMath::Max(2.f,P->Guard);
    }
    if(F.Type==1 && !Critical) Amount*=(Element==VM::Toxic || Element==VM::Cold)?1.33f:.83f;
    if(F.Type==2 && Element==VM::Shock) Amount*=1.46f;
    if(F.Type==0 && Element==VM::Heat) Amount*=1.41f;
    F.HP=FMath::Max(0.f,F.HP-Amount);
    F.Flinch=1;
    FVector Core=F.Pos+FVector(0,0,52*F.Size());
    if(P)
    {
        float Applied=Initial-F.Shield-F.HP;
        P->Confirm(Applied,Critical,F.HP<=0);
        P->Kit.DamageDone+=FMath::RoundToInt(Applied);
        if(Critical) P->Kit.WeakHits++;
    }
    bool Detonate=false;
    if(F.HP<=0)
    {
        if(P)
        {
            auto& K=P->Kit;
            K.Frags++;
            K.Money+=(F.Boss?15:3)+(K.Has(7)?3:0);
            if(K.HP>0)
            {
                if(K.Op==10) K.Heal(3);
                if(K.Has(0)) K.Heal(5);
                if(K.Has(2)) P->Grenade=FMath::Max(0.f,P->Grenade-1.2f);
                if(K.Has(4)) P->Rush=2.5f;
                if(K.Op==8 && Element==VM::Void) P->Guard=FMath::Max(1.8f,P->Guard);
                if(K.Op==12) P->Energy=1;
                if(P->IsMelee && !P->Proc)
                {
                    if(K.Op==9) K.Ammo=K.MaxAmmo();
                    if(K.Has(10)) P->Skill=0;
                }
                Detonate=K.Has(6) && K.Frags%5==0;
            }
        }
        Run.Remaining--;
        Run.Kills++;
        RollDrop(F);
        FX(Core,Core,VM::Tints[Element],F.Size()*79,-1);
    }
    if(!P || P->Proc) return;
    TGuardValue<bool> Chain(P->Proc,true);
    if(Detonate) Burst(Core,465,124,VM::Heat,P);
    if(Critical && P->Kit.Has(1))
    {
        float Radius=780; int32 Target=-1;
        for(int J=0;J<Foes.Num();J++)
        {
            if(I==J || Foes[J].HP<=0) continue;
            float Range=FVector::Dist(F.Pos,Foes[J].Pos);
            if(Range<Radius && Clear(Core,Foes[J].Pos+FVector(0,0,60))) {Target=J;Radius=Range;}
        }
        if(Target!=-1)
        {
            FX(Core,Foes[Target].Pos+FVector(0,0,60),VM::Ice,0,-1);
            DamageFoe(Target,43*P->Kit.Damage,VM::Shock,P);
        }
    }
}
void AVMState::Burst(FVector Point,float Radius,float Damage,int32 Element,AVMPilot* P,bool Pull)
{
    FX(Point,Point,VM::Tints[Element],Radius,11);
    for(int32 I=0;I<Foes.Num();I++)
    {
        auto& F=Foes[I];
        FVector V=F.Pos+FVector(0,0,(F.Type==0?42:100)*F.Size());
        float Dist=FVector::Dist(V,Point);
        if(F.HP<=0 || Dist>Radius+45*F.Size() || !Clear(Point,V)) continue;
        if(Pull)
        {
            FVector Toward=FMath::Lerp(FVector(F.Pos),FVector(Point.X,Point.Y,0),.58);
            if(Clear(F.Pos,Toward,58*F.Size())) F.Pos=Toward;
            F.Slow=2.45f;
        }
        DamageFoe(I,Damage*(1-.35f*FMath::Min(1.f,Dist/Radius)),Element,P);
    }
}
void AVMPilot::Wound(float Damage)
{
    if(Kit.HP<=0 || Guard>0 || State->Run.Stage!=VM::Fight) return;
    if(Kit.Op==0 || Kit.Op==5 || Kit.Op==13) Damage*=.84f;
    if(Kit.Has(8)) Damage*=.85f;
    Kit.DamageTaken+=FMath::RoundToInt(FMath::Min(Kit.HP,Damage));
    if(Kit.HP<=Damage && Kit.Has(5))
    {
        Kit.Relics&=~(1<<5);
        Kit.HP=35; Guard=3;
        Tell(TEXT("Second heart consumed   /   Guard active"),13);
        return;
    }
    Kit.HP=FMath::Max(0.f,Kit.HP-Damage);
    Guard=.35f;
    Tell(Kit.HP>0?FString():FString(TEXT("Downed   /   Signal for help")),8);
    if(Kit.HP<=0) {Rescue.Reset(); Revive=0;}
}
namespace
{
float SphereHit(const FVector& Start,const FVector& D,const FVector& Center,float Radius)
{
    FVector To=Center-Start;
    float Along=To|D;
    float Delta=Radius*Radius-(To^D).SizeSquared();
    if(Delta<0 || Along+FMath::Sqrt(Delta)<0) return BIG_NUMBER;
    return FMath::Max(0.f,Along-FMath::Sqrt(Delta));
}
}
void AVMPilot::Shoot(FVector D)
{
    if(FireTimer>(IsLocallyControlled()?0.f:.03f) || Reload>0 || Swing>0 || Kit.Ammo<=0) return;
    const auto& Arm=Kit.Arm();
    const bool Settled=FireTimer<-.080f || Kit.Ammo==Kit.MaxAmmo();
    const bool Continuous=IsLocallyControlled()?HeldTrigger:!Settled;
    FireTimer=VMHandling::AfterShot(FireTimer,Kit.Period()*(Buff>0?.77f:1),Continuous);
    Kit.Shots++;
    TGuardValue<bool> Fresh(FirstShot,Kit.Ammo==Kit.MaxAmmo());
    Kit.Ammo--;
    const FVector Start=Origin();
    const bool Piercing=Arm.Family==2 || Arm.Family==4;
    const float Strength=Arm.Impact*Kit.Strength();
    float Cone=Arm.Spread/Kit.Stability();
    if(Scoped) Cone*=Arm.Lanes==1?0.f:.72f;
    else Cone*=1.f+float(GetVelocity().Size2D())*.00072f;
    if(Kit.Op==11) Cone*=.72f;
    for(int32 Lane=0;Lane<Arm.Lanes;Lane++)
    {
        FVector Ray=Lane==0 && (Scoped || Arm.Lanes>1 || Settled)?D:FMath::VRandCone(D,FMath::DegreesToRadians(Cone));
        const float Wall=State->Trace(Start,Ray,10000);
        float Limit=Wall;
        int32 Best=INDEX_NONE;
        bool WeakHit=false;
        for(int I=0;I<State->Foes.Num();I++)
        {
            FVMFoe& F=State->Foes[I];
            if(F.HP<=0 || !State->Puppets.IsValidIndex(I) || !State->Puppets[I].Actor.IsValid()) continue;
            auto& Model=State->Puppets[I].Model;
            float Radius=(F.Type==0?42:F.Type==1?64:48)*F.Size();
            FVector Center=Model.Core();
            float Extra=Piercing?6:0;
            float Hit=SphereHit(Start,Ray,Center,Radius+Extra);
            if(F.Type==1) Hit=FMath::Min(Hit,SphereHit(Start,Ray,Center-FVector(0,0,62*F.Size()),36*F.Size()+Extra));
            float Weak=SphereHit(Start,Ray,Model.WeakSpot(),(F.Type==0?14:18)*F.Size()+Extra);
            Hit=FMath::Min(Hit,Weak);
            if(Hit>=Limit) continue;
            if(Piercing) State->DamageFoe(I,Strength,Arm.Element,this,Weak<Wall);
            else {Best=I; Limit=Hit; WeakHit=Weak<Wall;}
        }
        FVector Point=Start+Ray*FMath::Max(0.f,Limit-1.f);
        if(Best!=INDEX_NONE)
        {
            const float Range=Arm.Family==1?FMath::Clamp(1.25f-Limit/3400,.38f,1.f):1;
            State->DamageFoe(Best,Strength*Range*(Arm.Family==5?.42f:1.f),Arm.Element,this,WeakHit);
        }
        if(Lane<3) State->Trail(this,Point,VM::Tints[Arm.Element]);
        if(Arm.Family==5) State->Burst(Point,320,Strength,Arm.Element,this);
        else if(Arm.Family==3 && Lane==0 && Best!=INDEX_NONE) State->Burst(Point,170,Strength*.58f,Arm.Element,this);
    }
}
void AVMPilot::UseSkill(int32 Which,FVector D)
{
    const FVector Here=Origin();
    auto Restore=[&](float N){
        for(auto* P:State->Team())
        {
            if(P->Kit.HP<=0) P->Guard=3;
            P->Kit.Heal(N);
        }
        State->FX(Here,Here,VM::Mint,370,13);
    };
    if(Which==2 && Swing<=0)
    {
        Swing=.52f;
        Reload=0;
        constexpr float Damage[]={97,153,130,121,181};
        constexpr float Size[]={163,244,169,178,154};
        constexpr int32 E[]={VM::Kinetic,VM::Kinetic,VM::Shock,VM::Cold,VM::Void};
        FVector Impact=Here+D*FMath::Min(Kit.Blade==2 || Kit.Blade==3?215.f:129.f,State->Trace(Here,D,240)-3)-FVector(0,0,38);
        TGuardValue<bool> Melee(IsMelee,true);
        State->Burst(Impact,Size[Kit.Blade],Damage[Kit.Blade]*Kit.Damage,E[Kit.Blade],this);
    }
    if(Which==3 && Grenade<=0)
    {
        int I=Kit.Power;
        Reload=0;
        ThrowTime=.55f;
        Grenade=I==7?18:9;
        if(I==7){Restore(56);return;}
        constexpr int32 E[]={VM::Kinetic,VM::Shock,VM::Heat,VM::Cold,VM::Toxic,VM::Void,VM::Void};
        constexpr float Radius[]={428,495,531,520,572,645,736};
        constexpr float Damage[]={204,165,172,136,144,104,85};
        float Range=State->Trace(Here,D,1850);
        for(auto& F:State->Foes) if(F.HP>0)
            Range=FMath::Min(Range,SphereHit(Here,D,F.Pos+FVector(0,0,F.Type==0?47:110),91*F.Size()));
        FVector Point=Here+D*FMath::Max(0.f,Range-9);
        if(I<2)
        {
            FVector Hand=Here+D*42-GetActorRightVector()*15-FVector(0,0,12);
            if(Range<83 || !State->Clear(Here,Hand)) Hand=Here;
            State->Toss(this,Hand,Point,I,State->Run.Serial);
            return;
        }
        State->FX(Here+D*38,Point,VM::Tints[E[I]],0,-1);
        State->Burst(Point,Radius[I]*FMath::Sqrt(Kit.Payload),Damage[I]*Kit.Payload,E[I],this,I==5||I==6);
    }
    if(Which==4 && Skill<=0)
    {
        Skill=19;
        const int I=Kit.Op;
        if(I==1 || I==10) Restore(76);
        else if(I==5 || I==13)
        {
            for(auto* P:State->Team()) P->Guard=6;
            State->FX(Here,Here,VM::Ice,515,13);
        }
        else if(I==2 || I==9 || I==11)
        {
            Kit.Ammo=Kit.MaxAmmo(); Reload=Grenade=0; Energy=1; Buff=7;
            State->FX(Here,Here,VM::Gold,310,13);
        }
        else
        {
            int E=I==3?VM::Heat:I==4||I==8?VM::Void:I==7||I==12?VM::Cold:I==6?VM::Shock:VM::Kinetic;
            State->Burst(Here,I==0?640:860,I==0?225:155,E,this,E==VM::Void);
            Buff=4;
        }
        Tell(VM::Ops[I].Skill,7);
    }
}

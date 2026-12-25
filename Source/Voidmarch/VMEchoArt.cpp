#include "VMEchoArt.h"

#include "VMGame.h"
#include "VMEcho.h"
#include "VMEchoPower.h"
#include "VMesh.h"
#include "Kismet/GameplayStatics.h"

// Mesh lifetimes belong to the existing props and arena actors. The replicated
// state only needs the room number and one unreliable event per activation.
struct FVMVaultView
{
    struct FPulse
    {
        TWeakObjectPtr<UProceduralMeshComponent> Glyph;
        FVector Center=FVector::ZeroVector;
        FQuat Facing=FQuat::Identity;
        bool Self=false;
        int32 Key=INDEX_NONE;
        float Age=0,Duration=0,Radius=0,Spin=0;
    };
    int32 Room=INDEX_NONE;
    TArray<FPulse> Pulses;
};

namespace VMEchoArt
{
using V=FVector;
constexpr uint32 Spark=0xFFFFF2BF;

static FVMVaultView& GetView(AVMState& S)
{
    if(!S.VaultView || S.VaultView->Room!=S.Run.Serial)
    {
        S.VaultView=MakeShared<FVMVaultView>();
        S.VaultView->Room=S.Run.Serial;
    }
    return *S.VaultView;
}

// The local dial faces down -X. Sweep a rectangular strip around the socket,
// leaving gaps for the crown and the inlaid ticks.
static V Radial(double Angle)
{
    const double T=FMath::DegreesToRadians(Angle);
    return V(0,FMath::Cos(T),FMath::Sin(T));
}

static void Arc(FVMesh& M,double Radius,double Width,double Depth,double Start,double Sweep,uint32 Tint)
{
    const int Steps=FMath::Max(2,FMath::CeilToInt(float(Sweep/8.)));
    const V X(Depth*.5,0,0);
    V U=Radial(Start);
    for(int I=1;I<=Steps;++I)
    {
        const V W=Radial(Start+Sweep*I/Steps);
        const V A=U*Radius,B=W*Radius,C=W*(Radius-Width),D=U*(Radius-Width);
        M.Quad(A+X,B+X,C+X,D+X,Tint);
        M.Quad(D-X,C-X,B-X,A-X,Tint);
        M.Quad(A-X,B-X,B+X,A+X,Tint);
        M.Quad(C-X,D-X,D+X,C+X,Tint);
        if(I==1) M.Quad(D-X,A-X,A+X,D+X,Tint);
        if(I==Steps) M.Quad(B-X,C-X,C+X,B+X,Tint);
        U=W;
    }
}

static void Shard(FVMesh& M,V Center,V Axis,float Width,uint32 Base,uint32 Tip)
{
    M.Tube(Center-Axis,Center,0,Width,Base,4);
    M.Tube(Center,Center+Axis,Width,0,Tip,4);
}

static void Inscribe(FVMesh& M,int Id,bool Pickup)
{
    const uint32 Tint=VMEchoPower::Info(Id).Color|0xFF000000u;
    const int Kind=Id/3;
    const int Counts[]={2,4,2,8,7,3};
    const int N=Counts[Kind];
    for(int I=0;I<N;++I)
    {
        const double Angle=360.*I/N;
        const V D=Radial(Angle),T=Radial(Angle+90);
        switch(Kind)
        {
        case VMEchoPower::Dash:
            for(int J=0;J<3;++J)
            {
                const V A=D*(66+15*J);
                for(int Side:{-1,1})
                    M.Tube(A,A-D*17+T*(Side*26),3,0,J==2?Spark:Tint,4);
            }
            break;
        case VMEchoPower::Weak:
            Arc(M,68,3,2,Angle+10,70,Tint);
            Shard(M,D*72,D*29,4,Tint,Spark);
            break;
        case VMEchoPower::Melee:
            for(int J=0;J<6;++J)
                Arc(M,87,8.-1.15*J,2,Angle-47+J*22,22,J==0?Spark:Tint);
            Arc(M,74,2,2,Angle-31,82,Tint);
            break;
        case VMEchoPower::Empty:
            Arc(M,78,5,2,Angle+5,35,Tint);
            M.Tube(D*84,D*96,3,2,I%2?Tint:Spark,5);
            break;
        case VMEchoPower::Ordnance:
            Shard(M,D*76,D*(I%2?28:17),6,Tint,Spark);
            M.Tube(D*70+T*14,D*96+T*20,2,0,Tint,4);
            break;
        case VMEchoPower::Tactical:
            Arc(M,77,3,2,Angle+13,94,Tint);
            M.Tube(D*94,Radial(Angle+120)*94,2,2,Tint,4);
            Shard(M,D*93,T*14,5,Tint,Spark);
            break;
        }
    }
    for(int I=0;I<=Id%3;++I)
    {
        const V D=Radial(90.+(I-Id%3*.5)*12.);
        Shard(M,D*110,D*7,3,Tint,Spark);
    }
    if(Pickup)
    {
        for(int I=0;I<12;++I)
        {
            Arc(M,124,1.8,2,I*30.+2,26,Spark);
            const V D=Radial(I*30.);
            Shard(M,D*134,D*(I%2?7:15),3,Spark,Tint);
        }
    }
}

static void Pose(FVMVaultView::FPulse& Pulse,const AVMPilot* Local,float Motion)
{
    const float T=Pulse.Age/Pulse.Duration;
    const float Ease=1-(1-T)*(1-T);
    // Close effects sit in a ring around the player's view. Re-anchor while
    // dashing so the camera cannot overtake the ring and flash the screen.
    if(Pulse.Self && Local)
    {
        Pulse.Facing=Local->GetControlRotation().Quaternion();
        Pulse.Center=Local->Origin()+Pulse.Facing.GetAxisX()*115;
    }
    const double Size=Pulse.Radius*(.92f+Motion*(.52f*Ease-.44f));
    const FQuat Spin(V::ForwardVector,Pulse.Spin*Ease*Motion);
    Pulse.Glyph->SetWorldTransform(FTransform(Pulse.Facing*Spin,Pulse.Center,V(Size)));
}

static void Emit(AVMState& S,int Id,V At)
{
    if(S.GetNetMode()==NM_DedicatedServer || !FApp::CanEverRender() || !S.Arena.IsValid()) return;
    auto& Pool=GetView(S).Pulses;
    const bool Pickup=S.Run.Stage==VM::Gate || S.Run.Stage==VM::Reward;
    const int Key=Id+(Pickup?VMEchoPower::Count:0);
    // Reuse dormant components. Prefer identical geometry, then a free slot.
    auto* Slot=Pool.FindByPredicate([Key](const auto& A){return A.Duration==0 && A.Key==Key;});
    if(!Slot) Slot=Pool.FindByPredicate([](const auto& A){return A.Duration==0;});
    if(!Slot)
    {
        if(Pool.Num()>=12) return;
        Slot=&Pool.AddDefaulted_GetRef();
    }
    if(Slot->Key!=Key || !Slot->Glyph.IsValid())
    {
        FVMesh Glyph;
        Inscribe(Glyph,Id,Pickup);
        if(Slot->Glyph.IsValid()) Glyph.Apply(Slot->Glyph.Get());
        else Slot->Glyph=Glyph.Attach(S.Arena->GetRootComponent(),false);
        Slot->Key=Key;
    }
    const auto* Local=Cast<AVMPilot>(UGameplayStatics::GetPlayerPawn(&S,0));
    const V Delta=Local?At-Local->Origin():V::ForwardVector;
    Slot->Self=Local && Delta.SizeSquared()<FMath::Square(132.);
    Slot->Facing=Delta.Rotation().Quaternion();
    Slot->Center=At-Slot->Facing.GetAxisX()*(Pickup?45.:25.);
    Slot->Radius=Slot->Self?.68f:Pickup?.87f:FMath::Clamp(float(Delta.Size())*.00098f,.48f,1.15f);
    Slot->Duration=Pickup?.72f:.34f;
    Slot->Age=0;
    constexpr float Twist[]={0,.28f,1.4f,.78f,-.23f,-.83f};
    Slot->Spin=Pickup?1.5f:Twist[Id/3];
    Pose(*Slot,Local,Local?FMath::Clamp(Local->Shake,0.f,1.f):1.f);
    Slot->Glyph->SetVisibility(true);
}

void Tick(AVMState& S,float Dt)
{
    if(!S.VaultView) return;
    if(S.VaultView->Room!=S.Run.Serial)
    {
        S.VaultView.Reset();
        return;
    }
    auto& View=*S.VaultView;
    const auto* Local=Cast<AVMPilot>(UGameplayStatics::GetPlayerPawn(&S,0));
    const float Motion=Local?FMath::Clamp(Local->Shake,0.f,1.f):1.f;
    for(auto& Pulse:View.Pulses)
    {
        if(Pulse.Duration<=0) continue;
        Pulse.Age+=Dt;
        if(!Pulse.Glyph.IsValid() || Pulse.Age>=Pulse.Duration)
        {
            if(Pulse.Glyph.IsValid()) Pulse.Glyph->SetVisibility(false);
            Pulse.Duration=0;
        }
        else Pose(Pulse,Local,Motion);
    }
}
}

void VMEcho::Flash(AVMPilot& P,int Id,FVector At)
{
    if(P.State && P.HasAuthority() && Id>=0 && Id<VMEchoPower::Count)
        P.State->EchoFX(nullptr,Id,At,P.State->Run.Serial);
}

void AVMState::EchoFX_Implementation(AVMPilot* OwnerPilot,int32 Id,FVector_NetQuantize10 At,int32 Serial)
{
    if(Serial!=Run.Serial || Serial!=Seen || Id<0 || Id>=VMEchoPower::Count) return;
    // Everyone sees the world effect. Only the triggering pilot gets the
    // receipt, and accepting or finishing a trial never mimics a combat proc.
    if(IsValid(OwnerPilot) && OwnerPilot->IsLocallyControlled())
    {
        if(OwnerPilot->EchoRoom!=Serial) OwnerPilot->EchoFeedback.Init(0.,VMEchoPower::Count);
        OwnerPilot->EchoRoom=Serial;
        OwnerPilot->EchoFeedback[Id]=GetWorld()->GetTimeSeconds()+1.45;
    }
    VMEchoArt::Emit(*this,Id,At);
}

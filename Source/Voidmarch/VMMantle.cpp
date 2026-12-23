#include "VMMantle.h"
#include "VMGame.h"

namespace VMMantle
{
int32 Support(const FVMLevel& Level,FVector Feet)
{
    for(int32 I=0;I<Level.Solids.Num();++I)
    {
        const FBox& B=Level.Solids[I];
        if(FMath::Abs(B.Max.Z-Feet.Z)<9 && Feet.X>B.Min.X-20 && Feet.X<B.Max.X+20 &&
            Feet.Y>B.Min.Y-20 && Feet.Y<B.Max.Y+20) return I;
    }
    return INDEX_NONE;
}

FVector OnTop(const FBox& Cover,FVector Point,float Clearance)
{
    for(int Axis=0;Axis<2;++Axis)
    {
        const double Pad=FMath::Min(Cover.GetExtent()[Axis],double(Clearance)+3.);
        Point[Axis]=FMath::Clamp(Point[Axis],Cover.Min[Axis]+Pad,Cover.Max[Axis]-Pad);
    }
    Point.Z=Cover.Max.Z;
    return Point;
}

namespace
{
// z(t) = source + dz*t + 4*h*t*(1-t). At t=dz/(4*h) the feet
// clear the lip. Push laterally only above it, reversing on descent.
FVector Position(FVector Start,FVector End,double Rise,double T)
{
    const double DZ=End.Z-Start.Z;
    const double Lip=FMath::Abs(DZ)/(4.*Rise);
    const double Travel=FMath::Clamp((T-(DZ>0?Lip:0.))/(1.-Lip),0.,1.);
    FVector Point=FMath::Lerp(Start,End,Travel);
    Point.Z=Start.Z+DZ*T+4.*Rise*T*(1.-T);
    return Point;
}

bool Safe(const FVMLevel& L,const FVMFoe& F,FVector End,int32 Landing,double Extent,float& Rise)
{
    const FVector Start=F.Pos;
    const double Distance=FVector::Dist2D(Start,End);
    const double DZ=End.Z-Start.Z;
    if(Distance>660. || FMath::Abs(DZ)>460. || !L.Bounds.IsInsideXY(End)) return false;
    Rise=float(77.+Distance*.067+FMath::Abs(DZ)*.49);
    const double ApexTime=.5+DZ/(8.*Rise);
    const double Peak=Position(Start,End,Rise,ApexTime).Z+(F.Type==0?110:222)*F.Size();
    // Sweep the complete footprint, including the landing. Never jump
    // through another piece of cover to get to the chosen one.
    auto Crosses=[&](const FBox& B)
    {
        const FBox Sweep=B.ExpandBy(FVector(Extent-.5,Extent-.5,0));
        const double Z=B.GetCenter().Z;
        const FVector A(Start.X,Start.Y,Z),D(End.X,End.Y,Z);
        return FMath::LineBoxIntersection(Sweep,A,D,D-A);
    };
    for(int32 I=0;I<L.Solids.Num();++I)
        if(I!=F.Perch && I!=Landing && Crosses(L.Solids[I])) return false;
    for(const auto& Roof:L.Roofs)
        if(Peak>=Roof.Min.Z-3. && Crosses(Roof)) return false;
    // Lateral travel stays above the higher lip. Reject a ridge that
    // crosses that plane, even if its peak sits between simulation ticks.
    const double Height=FMath::Max(Start.Z,End.Z)+2.;
    const FVector A(Start.X,Start.Y,Height),B(End.X,End.Y,Height);
    return L.Floor(End)<=End.Z+1. && L.GroundTrace(A,(B-A).GetSafeNormal(),Distance)>=Distance-.01;
}
}

bool Plan(const FVMLevel& L,FVMFoe& F,FVector Feet,int32 SupportIndex,float Clearance)
{
    if(F.Type==2 || F.Attack>0 || F.Vaulting() || F.RootTime>0 || F.Freeze>0 ||
        F.Perch==SupportIndex || F.Arrival<1 || F.Wait>0 || F.JumpRetry>0) return false;
    F.JumpRetry=.22f;
    FVector Destination=FVector::ZeroVector;
    double Best=DBL_MAX;
    int32 Landing=INDEX_NONE;
    float Arc=0;
    auto Try=[&](FVector Spot,int32 Site)
    {
        const double Score=FVector::DistSquared2D(Spot,Feet);
        if(Score>=Best) return;
        float H;
        if(!Safe(L,F,Spot,Site,Clearance,H)) return;
        Best=Score;
        Destination=Spot;
        Landing=Site;
        Arc=H;
    };
    if(L.Solids.IsValidIndex(SupportIndex))
    {
        const auto& B=L.Solids[SupportIndex];
        if(FMath::Min(B.GetExtent().X,B.GetExtent().Y)<Clearance) return false;
        Try(OnTop(B,Feet+(F.Pos-Feet).GetSafeNormal2D()*78,Clearance),SupportIndex);
        // A long bench can be farther across than a single leap.
        Try(OnTop(B,F.Pos,Clearance),SupportIndex);
    }
    if(!Arc && L.Solids.IsValidIndex(F.Perch))
    {
        // If the target moved or a direct jump is blocked, leave via the
        // nearest safe edge and resume ordinary navigation from there.
        const FBox& B=L.Solids[F.Perch];
        for(int Axis=0;Axis<2;++Axis) for(int Side:{-1,1})
        {
            FVector Exit=F.Pos;
            Exit[Axis]=Side<0?B.Min[Axis]-Clearance-70.:B.Max[Axis]+Clearance+70.;
            Exit.Z=L.Floor(Exit);
            Try(Exit,INDEX_NONE);
        }
    }
    if(!Arc) return false;
    F.Source=F.Pos;
    F.Target=Destination;
    F.Landing=Landing;
    F.VaultRise=Arc;
    return true;
}

FVector At(const FVMFoe& F)
{
    const double T=FMath::Clamp((F.Attack-.27)/.48,0.,1.);
    return Position(F.Source,F.Target,F.VaultRise,T);
}
}

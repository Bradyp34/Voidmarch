#include "VMLevel.h"

// A grade runs in increasing X or Y across the whole width of the site.
// The upper envelope of the two profiles forms saddles where a side slope
// crosses the main trail. At a join, either adjoining plane has the same Z.
namespace VMGrade
{
static double Height(const FVMLevel& L,FVector P,FVector* OutNormal)
{
    double Best=0;
    if(OutNormal) *OutNormal=FVector::UpVector;
    for(const auto& G:L.Grades)
    {
        const int I=G.A.X==G.B.X?1:0;
        if(P[I]<G.A[I] || P[I]>G.B[I] || FMath::Abs(P[1-I])>G.Width*.5) continue;
        const double Slope=(G.B.Z-G.A.Z)/(G.B[I]-G.A[I]);
        const double H=G.A.Z+(P[I]-G.A[I])*Slope;
        if(H>Best)
        {
            Best=H;
            if(OutNormal)
            {
                *OutNormal=FVector::UpVector;
                (*OutNormal)[I]=-Slope;
                OutNormal->Normalize();
            }
        }
    }
    return Best;
}
}

double FVMLevel::Floor(FVector P) const
{
    return VMGrade::Height(*this,P,nullptr);
}

FVector FVMLevel::FloorNormal(FVector P) const
{
    FVector N;
    VMGrade::Height(*this,P,&N);
    return N;
}

double FVMLevel::GroundTrace(FVector A,FVector UnitDir,double Limit,FVector* OutNormal) const
{
    double Best=Limit;
    FVector N=FVector::UpVector;
    if(UnitDir.X==0 && UnitDir.Y==0)
    {
        if(UnitDir.Z<0)
        {
            const double T=(VMGrade::Height(*this,A,OutNormal?&N:nullptr)-A.Z)/UnitDir.Z;
            Best=FMath::Clamp(T,0.,Best);
        }
    }
    else
    {
        if(UnitDir.Z<-1.e-9 && A.Z>=0.) Best=FMath::Min(-A.Z/UnitDir.Z,Best);
        for(const auto& G:Grades)
        {
            const int I=G.A.X==G.B.X?1:0;
            const double Slope=(G.B.Z-G.A.Z)/(G.B[I]-G.A[I]);
            const double Closing=UnitDir[I]*Slope-UnitDir.Z;
            if(Closing<=1.e-9) continue;
            const double T=(A.Z-G.A.Z-(A[I]-G.A[I])*Slope)/Closing;
            if(T<0 || T>=Best) continue;
            const FVector P=A+UnitDir*T;
            if(P[I]<G.A[I]-.0001 || P[I]>G.B[I]+.0001 || FMath::Abs(P[1-I])>G.Width*.5) continue;
            Best=T;
            if(OutNormal)
            {
                N=FVector::UpVector;
                N[I]=-Slope;
                N.Normalize();
            }
        }
    }

    // Keep overhead slabs out of the navigation grid while still stopping
    // fire and line of sight on their sides, underside or top.
    for(const FBox& Roof:Roofs)
    {
        double Lo=0,Hi=Best;
        FVector Normal=FVector::ZeroVector;
        for(int I=0;I<3;++I)
        {
            if(FMath::Abs(UnitDir[I])<1.e-9)
            {
                if(A[I]<Roof.Min[I] || A[I]>Roof.Max[I]) {Hi=-1;break;}
                continue;
            }
            double T0=(Roof.Min[I]-A[I])/UnitDir[I],T1=(Roof.Max[I]-A[I])/UnitDir[I];
            if(T0>T1) Swap(T0,T1);
            if(T0>=Lo)
            {
                Lo=T0;
                Normal=FVector::ZeroVector;
                Normal[I]=UnitDir[I]>0?-1:1;
            }
            Hi=FMath::Min(Hi,T1);
            if(Hi<Lo) break;
        }
        if(Hi>=Lo && Hi>1.e-6 && Lo<Best)
        {
            Best=Lo;
            N=Normal;
        }
    }
    if(OutNormal && Best<Limit) *OutNormal=N;
    return Best;
}

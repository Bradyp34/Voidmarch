#include "VMArmory.h"
#include "VMGame.h"
#include "VMArchive.h"

namespace VMArmory
{
namespace
{
constexpr int Sizes[]={UE_ARRAY_COUNT(VM::Guns),UE_ARRAY_COUNT(VM::Blades),UE_ARRAY_COUNT(VM::Powers),2,2};
}

FExtras Extras(const FVMRun& R)
{
    FExtras Result;
    for(int I=0;I<int(UE_ARRAY_COUNT(VM::Augments));++I)
        if(R.PerkMask&(1<<I)) Result.Add(I);
    for(int I=0;I<int(UE_ARRAY_COUNT(VM::Coats));++I)
        if(R.OwnsFinish(I)) Result.Add(I+4);
    return Result;
}

int Worn(const FVMKit& K,int Panel)
{
    switch(Panel)
    {
    case Gun:return K.Gun;
    case Blade:return K.Blade;
    case Ordnance:return K.Power;
    case Active:return K.Alt;
    case Passive:return K.Trait;
    default:return INDEX_NONE;
    }
}

bool Available(const FVMRun& R,const FVMKit& K,int Panel,int Id)
{
    if(Panel<0 || Panel>=Overview || Id<0 || Id>=Sizes[Panel]) return false;
    const auto& Pilot=VM::Ops[K.Op];
    switch(Panel)
    {
    case Gun:return R.GunAllowed(Id) || Pilot.Gun==Id;
    case Blade:return (R.BladeMask&(1<<Id)) || Pilot.Blade==Id;
    case Ordnance:return (R.PowerMask&(1<<Id)) || Pilot.Power==Id;
    case Active:return Id==0 || (R.Tactics&(1<<K.Op));
    case Passive:return Id==0 || (R.Passives&(1<<K.Op));
    default:return false;
    }
}

int Count(const FVMRun& R,const FVMKit& K,int Panel)
{
    if(Panel==Overview) return Overview;
    if(Panel<0 || Panel>=Overview) return 0;
    if(Panel>=Active) return 2;
    int Rows=0;
    for(int I=0;I<Sizes[Panel];++I) if(Available(R,K,Panel,I)) ++Rows;
    return Rows;
}

int Item(const FVMRun& R,const FVMKit& K,int Panel,int Row)
{
    if(Panel<0 || Panel>=Overview || Row<0) return INDEX_NONE;
    for(int I=0;I<Sizes[Panel];++I)
        if((Panel>=Active || Available(R,K,Panel,I)) && Row--==0) return I;
    return INDEX_NONE;
}

void Open(AVMPilot& P,int Slot)
{
    if(!P.State || Slot<0 || Slot>=Overview) return;
    P.Panel=Slot;
    P.Selected=0;
    for(int Row=0;Row<P.Count();++Row)
        if(Item(P.Progress(),P.Kit,Slot,Row)==Worn(P.Kit,Slot)){P.Selected=Row;break;}
    P.First=FMath::Clamp(P.Selected-4,0,FMath::Max(0,P.Count()-9));
    P.MenuPointer=FVMMenuPointer();
    P.State->Sound(6,.28f);
}

bool Back(AVMPilot& P)
{
    if(P.Screen!=VM::Bench || P.Panel==Overview) return false;
    P.Selected=P.Panel;
    P.First=0;
    P.Panel=Overview;
    P.MenuPointer=FVMMenuPointer();
    return true;
}

int Hit(int Panel,FVector2D Pos)
{
    if(Pos.X<48 || Pos.X>643 || Pos.Y<209) return INDEX_NONE;
    const int Gap=Spacing(Panel);
    const int Y=FMath::FloorToInt(Pos.Y-209);
    return Y%Gap>=Gap-(Panel>=Active?10:6)?INDEX_NONE:Y/Gap;
}

#if !UE_BUILD_SHIPPING
bool Test()
{
    FVMRun R;
    FVMKit K;
    if(Extras(R).Num()!=1 || Extras(R)[0]!=4) return false;
    R.PerkMask=2; R.CoatMask=5;
    const auto Extra=Extras(R);
    if(Extra.Num()!=3 || Extra[0]!=1 || Extra[1]!=4 || Extra[2]!=6) return false;
    if(Count(R,K,Overview)!=5 || Count(R,K,Gun)!=2 || Item(R,K,Gun,1)!=3 ||
        Count(R,K,Ordnance)!=2 || Item(R,K,Ordnance,1)!=7 ||
        Count(R,K,Blade)!=2 || Item(R,K,Blade,2)!=INDEX_NONE) return false;
    if(Hit(Overview,{50,210})!=0 || Hit(Overview,{627,620})!=4 ||
        Hit(Overview,{54,300})!=INDEX_NONE || Hit(Passive,{185,362})!=1) return false;
    int Checks=0;
    for(int I=0;I<int(UE_ARRAY_COUNT(VM::Ops));++I)
    {
        K.Op=I;
        K.Gun=VM::Ops[I].Gun; K.Blade=VM::Ops[I].Blade; K.Power=VM::Ops[I].Power;
        for(int Panel=0;Panel<Overview;++Panel)
        {
            int Prev=INDEX_NONE;
            bool Found=false;
            for(int Row=0;Row<Count(R,K,Panel);++Row)
            {
                const int Id=Item(R,K,Panel,Row);
                if(Id<=Prev || (Panel<Active && !Available(R,K,Panel,Id))) return false;
                Found|=Id==Worn(K,Panel);
                Prev=Id;
                ++Checks;
            }
            if(!Found || Item(R,K,Panel,Count(R,K,Panel))!=INDEX_NONE) return false;
        }
    }
    R.Secrets=31;
    if(!VMArchive::Hidden(R,0,6) || !VMArchive::Hidden(R,1,21) || !VMArchive::Hidden(R,2,12) ||
       !VMArchive::Hidden(R,3,3) || VMArchive::Hidden(R,0,0)) return false;
    R.Unlocked|=1<<8; R.GunMask|=1<<23; R.PowerMask|=1<<11; R.PerkMask|=8;
    if(VMArchive::Hidden(R,0,6) || VMArchive::Hidden(R,1,21) || VMArchive::Hidden(R,2,12) ||
       VMArchive::Hidden(R,3,3)) return false;
    UE_LOG(LogTemp,Display,TEXT("VM ARMORY operators=14 mapped=%d hidden=4"),Checks);
    return true;
}
#endif
}

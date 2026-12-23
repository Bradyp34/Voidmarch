#include "VMVisit.h"
#if !UE_BUILD_SHIPPING
#include "VMNav.h"
#include "VMEconomy.h"

bool VMVisitTest()
{
    constexpr int Seeds=256;
    TSet<int32> Openings,Orders;
    int Patrols=0,Guards=0,Relays=0,AltBosses=0;
    FVMRun R;
    FRandomStream Dice;
    for(int I=0;I<Seeds;++I)
    for(R.World=0;R.World<6;++R.World)
    {
        R.Seed=481537+1867*I;
        R.Leg=1; R.Route=1;
        R.VisitVersion=0;
        if(VMVisit::Plan(R)!=EVMPlan::Dock || VMVisit::Alternate(R) || VMVisit::AlternateBoss(R)) return false;
        R.VisitVersion=1;
        int Missions=0,Hazards=0,Contracts=0;
        TSet<EVMPlan> Plans,Arenas;
        if(R.World==0)
        {
            int Order=0,Shooters=0;
            Openings.Add(int32(VMVisit::Plan(R)));
            for(int J=0;J<4;++J)
            {
                const int Role=VMNav::MakeFoe(R,J,0,false,Dice).Type;
                Order=Order*3+Role;
                Shooters+=int(Role==2);
                if((J==1 && Shooters!=1) || (J==3 && Shooters!=2)) return false;
            }
            Orders.Add(Order);
        }
        for(R.Leg=1;R.Leg<=12;++R.Leg)
        {
            R.Route=1;
            if(R.Leg%4==1) Plans.Add(VMVisit::Plan(R));
            if(R.Hold()) Missions+=int(VMVisit::Alternate(R));
            if(R.Boss())
            {
                Arenas.Add(VMVisit::Plan(R));
                Hazards+=int(VMVisit::AlternateBoss(R));
            }
            for(R.Route=0;R.Route<=4;++R.Route)
            {
                const auto Type=VMVisit::Patrol(R);
                if(Type==VMVisit::EPatrol::None) continue;
                if((R.Leg!=5 && R.Leg!=9) || (R.Route!=1 && R.Route!=2)) return false;
                const bool Iron=Type==VMVisit::EPatrol::IronGuard;
                if(VMEconomy::ClearPay(R)!=(R.Route==1?44:55)) return false;
                for(int J=2;J<6;++J)
                    if(VMNav::MakeFoe(R,J,0,false,Dice).Type!=(Iron?1:2)) return false;
                auto Stock=R;
                Stock.VisitVersion=0;
                for(int J=0;J<11;++J)
                {
                    const auto Old=VMNav::MakeFoe(Stock,J,0,false,Dice);
                    const auto New=VMNav::MakeFoe(R,J<2?J:J+4,0,false,Dice);
                    if(Old.Type!=New.Type || Old.Variant!=New.Variant) return false;
                }
                ++Contracts;
                Guards+=int(Iron);
            }
        }
        if(Plans.Num()!=3 || Arenas.Num()!=2 || Missions<1 || Missions>2 ||
            Hazards<1 || Hazards>2 || Contracts>1) return false;
        Relays+=Missions;
        AltBosses+=Hazards;
        Patrols+=Contracts;
    }
    UE_LOG(LogTemp,Display,TEXT("VM VISITS seeds=%d worlds=%d EarthPlans=%d EarthOrders=%d alternateMissions=%d alternateBosses=%d iron=%d spell=%d"),
        Seeds,6*Seeds,Openings.Num(),Orders.Num(),Relays,AltBosses,Guards,Patrols-Guards);
    return Openings.Num()==4 && Orders.Num()==4 && Guards>0 && Patrols>Guards && Patrols<6*Seeds;
}
#endif

#include "VMRuptureShape.h"
#include "VMTravel.h"

namespace VMRupture
{
// Ordered by destination ID and leader index, independent of encounter order.
static constexpr const TCHAR* Signatures[][2]={
    {TEXT("Briar fork"),TEXT("Spore bloom")},
    {TEXT("Moon claws"),TEXT("Umbra spiral")},
    {TEXT("Forge press"),TEXT("Glass scythe")},
    {TEXT("Ice lattice"),TEXT("Split floe")},
    {TEXT("Hammer fall"),TEXT("Switchyard")},
    {TEXT("Broken seal"),TEXT("Dirge")},
    {TEXT("Night wings"),TEXT("Event horizon")},
    {TEXT("Lava fountains"),TEXT("Basalt steps")},
    {TEXT("Black tide"),TEXT("Oil slick")},
    {TEXT("Chain lightning"),TEXT("Cyclone")}
};
static_assert(UE_ARRAY_COUNT(Signatures)==VMTravel::Count);

const TCHAR* Name(int32 Destination,bool Second)
{
    return Destination>=0 && Destination<VMTravel::Count?Signatures[Destination][int(Second)]:TEXT("Rupture");
}

FZones Zones(int32 Destination,bool Second,int32 Phase,FVector Source,FVector Target)
{
    FZones Out;
    if(Destination<0 || Destination>=VMTravel::Count || (Phase!=1 && Phase!=2) ||
        Source.ContainsNaN() || Target.ContainsNaN()) return Out;
    const bool Late=Phase==2;
    FVector Forward=Target-Source;
    Forward.Z=0;
    Forward=Forward.GetSafeNormal(UE_SMALL_NUMBER,FVector::ForwardVector);
    const FVector Right(-Forward.Y,Forward.X,0);

    // Local X points away from the boss. Times in hundredths keep each wave
    // on the same beat. All rings are visible before the first one lands.
    auto Hit=[&](double X,double Y,int Radius,int Beat)
    {
        Out.Add(FZone{Target+Forward*X+Right*Y,float(Radius),Beat*.01f});
    };
    auto Polar=[&](double Degrees,double Reach,int Radius,int Beat)
    {
        const double A=FMath::DegreesToRadians(Degrees);
        Hit(Reach*FMath::Cos(A),Reach*FMath::Sin(A),Radius,Beat);
    };
    switch(2*Destination+int(Second))
    {
    case 0: // Thornback. A taproot splits into two curling runners.
        Hit(0,0,Late?228:196,0);
        for(int I=1;I<=3;++I) Hit(-300*I,0,155,16*I);
        for(int I=1;I<=3;++I)
            for(int S:{-1,1}) Hit(232*I,S*185*I,161,48+23*I);
        if(Late)
            for(int S:{-1,1})
            {
                Hit(968,S*450,178,137);
                Hit(1140,S*185,195,160);
            }
        break;
    case 1: // Spore Matriarch. Five petals bud out from the seed.
        Hit(0,0,Late?235:205,0);
        for(int I=0;I<5;++I) Polar(72*I,475,155,48);
        for(int I=0;I<5;++I) Polar(72*I,814,Late?244:198,98);
        if(Late)
            for(int I=0;I<5;++I) Polar(36+72*I,1070,205,149);
        break;
    case 2: // Eclipse Hound. Three raking claws leave two narrow lanes.
        Hit(0,0,Late?240:210,0);
        for(int I=-2;I<=2;++I)
        {
            if(I) Hit(I*315,0,164,52+18*I);
            for(int S:{-1,1}) Hit(I*315+110,S*(640-17*I*I),164,52+18*I);
        }
        if(Late)
            for(int S:{-1,1}) Hit(950,S*320,243,135);
        break;
    case 3: // Pale Oracle. Cut across the open side of the expanding coil.
        Hit(0,0,Late?272:238,0);
        for(int I=0;I<(Late?14:9);++I) Polar(32*I,382+I*52,155+I*4,20+11*I);
        break;
    case 4: // Iron Caliph. Two anvils strike across the firing line.
        Hit(0,0,Late?265:224,0);
        for(int S:{-1,1})
        {
            Hit(0,S*355,180,28);
            Hit(0,S*710,214,56);
            for(int X:{-1,1}) Hit(X*370,S*710,206,88);
        }
        if(Late)
            for(int S:{-1,1})
                for(int X:{-1,1}) Hit(X*370,S*355,186,131);
        break;
    case 5: // Dune Reaper. The blade sweeps across, then the hilt falls.
        Hit(0,0,Late?231:195,0);
        for(int I=-3;I<=3;++I)
            if(I) Hit(54*I*I,270*I,149+15*FMath::Abs(I),58+15*I);
        if(Late)
            for(int I=-2;I<=2;++I) Hit(-695,I*310,165,141);
        break;
    case 6: // Hoarfrost. Ice fractures along four diagonals.
        Hit(0,0,Late?268:215,0);
        for(int I=1;I<=(Late?4:3);++I)
            for(int S:{-1,1})
                for(int X:{-1,1}) Hit(X*220*I,S*220*I,140+6*I,31*I);
        break;
    case 7: // Glacier Jaw. Saw teeth alternate along the edges of a floe.
        Hit(0,0,Late?247:213,0);
        for(int I=-2;I<=2;++I)
            for(int S:{-1,1}) Hit(325*I,S*(I%2?442:643),202,68+21*I);
        if(Late)
            for(int S:{-1,1}) Hit(S*910,0,273,148);
        break;
    case 8: // Pile Driver. Staggered rows of descending pistons.
        Hit(0,0,Late?282:240,0);
        for(int S:{-1,1}) Hit(0,S*776,260,42);
        for(int S:{-1,1})
            for(int X:{-1,1}) Hit(X*500,S*388,255,85);
        if(Late)
            for(int S:{-1,1})
                for(int I=-1;I<=1;++I) Hit(S*1000,I*776,262,132);
        break;
    case 9: // Rail Marshal. Junction points turn a straight blast sideways.
        Hit(0,0,Late?210:176,0);
        for(int I=1;I<=3;++I)
            for(int S:{-1,1}) Hit(S*286*I,0,150,19*I);
        for(int I=1;I<=(Late?4:2);++I)
            for(int S:{-1,1}) Hit(S*570,S*278*I,150,58+23*I);
        break;
    case 10: // Last Warden. Broken seals leave a gate on either side.
        Hit(0,0,Late?279:238,0);
        for(int I=-2;I<=2;++I)
            for(int S:{0,180}) Polar(S+I*27,538,152,49);
        if(Late)
            for(int I=-2;I<=2;++I)
                for(int S:{0,180}) Polar(S+I*27,816,195,118);
        break;
    case 11: // Choir of Ash. A three-part chord travels down opposing aisles.
        Hit(0,0,Late?238:214,0);
        for(int I=0;I<3;++I)
            for(int J=1;J<=3;++J) Polar(120*I,320*J,177,22+38*I);
        if(Late)
            for(int I=0;I<3;++I) Polar(60+120*I,838,245,150);
        break;
    case 12: // Vesper. Two hooked wings fold across the pilot in sequence.
        Hit(0,0,Late?231:197,0);
        for(int S:{-1,1})
        {
            for(int I=1;I<=3;++I) Hit(-194*I,S*258*I,168,39+S*32+I*12);
            Hit(-308,S*948,185,92+S*32);
            Hit(14,S*905,170,105+S*32);
            if(Late) Hit(303,S*734,221,128+S*32);
        }
        break;
    case 13: // Hollow Moon. The outer rim collapses into an off-centre crescent.
        Hit(0,0,Late?255:220,0);
        for(int I=-3;I<=3;++I) Polar(180+26*I,905,214,38);
        for(int I=-2;I<=2;++I) Polar(180+34*I,527,182,93);
        if(Late)
            for(int S:{-1,1}) Polar(S*62,645,198,142);
        break;
    case 14: // Sulfur Regent. Staggered plumes of ash erupt in pairs.
        Hit(0,0,Late?268:216,0);
        for(int I=0;I<4;++I)
        {
            Polar(I*90,539,173,23+33*I);
            Polar(I*90+17,865,218,23+33*I);
            if(Late) Polar(I*90-18,1005,253,45+33*I);
        }
        break;
    case 15: // Basalt King. Columns rise in a staircase with staggered breaks.
        Hit(0,0,Late?243:200,0);
        for(int I=1;I<=(Late?4:3);++I)
            for(int S:{-1,1})
            {
                Hit(S*315*I,S*315*(I/2),163,34*I-17);
                Hit(S*315*I,S*315*(I/2+1),163,34*I);
            }
        break;
    case 16: // Bog Leviathan. A moving front with clear water at each flank.
        Hit(0,0,Late?265:231,0);
        for(int I=-2;I<=(Late?2:1);++I)
        {
            if(!I) continue;
            for(int J=-1;J<=1;++J) Hit(I*392,J*397,205,83+I*32);
        }
        break;
    case 17: // Drowned Eye. Two irregular pools spread and merge down one side.
        Hit(0,0,Late?238:190,0);
        Hit(425,194,282,25);
        Hit(-434,272,268,47);
        Hit(572,658,252,68);
        Hit(-626,620,231,87);
        Hit(193,844,205,106);
        Hit(-202,734,223,123);
        if(Late)
        {
            Hit(851,-97,265,135);
            Hit(-764,-88,250,148);
            Hit(-111,432,215,161);
        }
        break;
    case 18: // Breaker Ray. A lightning bolt forks off its zigzag spine.
        Hit(0,0,Late?226:196,0);
        for(int I=1;I<=4;++I)
            for(int S:{-1,1}) Hit(S*247*I,S*(I%2?202:0),168,19*I);
        for(int I=1;I<=3;++I)
        {
            Hit(460-95*I,-275*I,150,77+24*I);
            if(Late) Hit(95*I-460,275*I,150,77+24*I);
        }
        break;
    case 19: // Tempest Crown. Two counterpoised arms turn a half orbit.
        Hit(0,0,Late?242:208,0);
        for(int I=0;I<(Late?10:7);++I)
            for(int S:{0,180}) Polar(S+I*20,467+61*I,148+3*I,19+16*I);
        break;
    }
    return Out;
}

#if !UE_BUILD_SHIPPING
bool TestShapes()
{
    const FVector Zero=FVector::ZeroVector,Boss(-1040,0,102),Offset(358,-525,271);
    if(!Zones(-1,false,1,Boss,Zero).IsEmpty() || !Zones(VMTravel::Count,true,1,Boss,Zero).IsEmpty() ||
       !Zones(0,false,0,Boss,Zero).IsEmpty() || !Zones(0,false,3,Boss,Zero).IsEmpty()) return false;
    TSet<FString> Names;
    TArray<TArray<uint8>> Footprints;
    int Peak=0,MinSafe=72;
    for(int D=0;D<VMTravel::Count;++D)
    for(bool Second:{false,true})
    {
        const FString Title(Name(D,Second));
        if(Title.IsEmpty() || Names.Contains(Title)) return false;
        Names.Add(Title);
        int PreviousArea=0;
        for(int Phase:{1,2})
        {
            const auto Field=Zones(D,Second,Phase,Boss,Zero);
            const auto Repeat=Zones(D,Second,Phase,Boss,Zero);
            const auto Melee=Zones(D,Second,Phase,Zero,Zero);
            const auto Turn=Zones(D,Second,Phase,Offset-FVector(0,615,49),Offset);
            if(Field.Num()<2 || Field.Num()>24 || Field.Num()!=Repeat.Num() ||
               Field.Num()!=Melee.Num() || Field.Num()!=Turn.Num() ||
               !Field[0].At.IsZero() || Field[0].Delay!=0) return false;
            Peak=FMath::Max(Peak,Field.Num());
            for(int I=0;I<Field.Num();++I)
            {
                const auto& Z=Field[I];
                const FVector Rotated=Offset+FVector(-Z.At.Y,Z.At.X,0);
                if(Z.At.ContainsNaN() || Z.At.Z!=0 || Z.Radius<125 || Z.Radius>300 ||
                   Z.Delay>1.65f || (I && Z.Delay<=0) || !Turn[I].At.Equals(Rotated,.001) ||
                   Repeat[I].At!=Z.At || Melee[I].At!=Z.At ||
                   Repeat[I].Radius!=Z.Radius || Repeat[I].Delay!=Z.Delay ||
                   Turn[I].Radius!=Z.Radius || Turn[I].Delay!=Z.Delay) return false;
                for(int J=0;J<I;++J)
                    if(FVector::DistSquared2D(Field[J].At,Z.At)<175*175) return false;
            }
            // Compare occupied ground independently of colour, name, array
            // order and timing. The enraged cast must threaten more area.
            auto Threatened=[&](FVector Point,double Margin)
            {
                return Field.ContainsByPredicate([&](const FZone& Z){
                    return FVector::DistSquared2D(Point,Z.At)<=FMath::Square(Z.Radius+Margin);
                });
            };
            int Area=0;
            TArray<uint8> Grid;
            for(int X=-1200;X<=1200;X+=100)
            for(int Y=-1200;Y<=1200;Y+=100)
            {
                const bool Covered=Threatened(FVector(X,Y,0),0);
                Grid.Add(uint8(Covered));
                Area+=int(Covered);
            }
            if(Footprints.Contains(Grid) || Area<=PreviousArea) return false;
            Footprints.Add(MoveTemp(Grid));
            PreviousArea=Area;

            // In clear terrain, a single normal dash must be able to land
            // outside every wave with a 60 cm margin. This includes a
            // continuous 20 degree opening, even for the last boss.
            int Safe=0,Arc=0,Longest=0;
            for(int I=0;I<72+4;++I)
            {
                const double Angle=FMath::DegreesToRadians(5.*(I%72));
                const FVector End(360*FMath::Cos(Angle),360*FMath::Sin(Angle),0);
                const bool Open=!Threatened(End,60);
                if(Open && I<72) ++Safe;
                Arc=Open?Arc+1:0;
                Longest=FMath::Max(Longest,Arc);
            }
            if(Safe<10 || Longest<5)
            {
                UE_LOG(LogTemp,Error,TEXT("VM RUPTURE SHAPES FAIL %s phase=%d safe=%d arc=%d"),*Title,Phase,Safe,Longest);
                return false;
            }
            MinSafe=FMath::Min(MinSafe,Safe);
        }
    }
    UE_LOG(LogTemp,Display,TEXT("VM RUPTURE SHAPES bosses=%d footprints=%d peak_zones=%d min_safe=%d errors=0"),
        Names.Num(),Footprints.Num(),Peak,MinSafe);
    return true;
}
#endif
}

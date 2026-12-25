#include "VMLevel.h"
#include "VMTravel.h"
#include "VMesh.h"

namespace VMRegion
{
using V = FVector;
static constexpr uint32 Ink=0x1a2331, Carbon=0x303f51, Steel=0x627586, Ivory=0xd9e0d8;
static constexpr uint32 Amber=0xff9e35, Lamp=0xfff5983c, White=0xffc6f4ff, Cyan=0xff3bdcef;
struct FScheme
{
    uint32 Soil, Dust, Rock, Face, Paint, Light;
};
static constexpr FScheme Themes[] = {
    {0x526377,0x68788b,0x252937,0x3c4b62,0xececdc,Cyan}, // Observation deck
    {0x437556,0xb1ac55,0x292637,0x706172,0xe5d958,0xff50fabc}, // Earth, slate outcrops
    {0x585887,0xaaa7c3,0x282946,0x615c8b,0xf4f2e8,0xffb588ff}, // Moon
    {0xaa4939,0xe39249,0x55223c,0xbd5035,0xffcf63,Lamp}, // Mars
    {0x4287ae,0xa7e7e8,0x122e5d,0x237da3,0xdef7ff,Cyan}, // Europa
    {0x33354e,0x73616b,0x231b38,0x604358,0xff812b,0xffff742f}, // Belt
    {0x413458,0x94627e,0x241736,0x67426b,0xffc362,0xffff469a}, // Ruins
    {0x473964,0x8f78a7,0x201931,0x704478,0xe6b2d6,0xfff84eee}, // Deimos
    {0x955139,0xf7cd54,0x362238,0x68263b,0xffd754,0xffff6a1e}, // Io
    {0x315455,0x938652,0x1d2933,0x37625e,0xffac36,0xffacfc61}, // Titan
    {0x21477a,0x5f84ad,0x0f193b,0x304395,0xe5e2f5,0xff53e6ff} // Neptune
};
static constexpr int32 LastWorld=UE_ARRAY_COUNT(Themes)-2;
static_assert(LastWorld+1==VMTravel::Count);

static V Z(double H) { return V(0,0,H); }
static V Rad(float A) { return V(FMath::Cos(A),FMath::Sin(A),0); }
static uint32 Mix(uint32 A,uint32 B,float T)
{
    auto Ch=[=](int Shift){return uint32(FMath::Lerp(float((A>>Shift)&255),float((B>>Shift)&255),T))<<Shift;};
    return Ch(16)|Ch(8)|Ch(0);
}
static bool InBox(V P,const FBox& B,double Pad)
{
    return P.X>B.Min.X-Pad && P.X<B.Max.X+Pad && P.Y>B.Min.Y-Pad && P.Y<B.Max.Y+Pad;
}

// Plans encode routes through a room. The seed moves whole wings, changes
// access widths, then fits individual pieces around the reserved spaces.
static EVMPlan ChoosePlan(const FVMLevel& L,FRandomStream& R)
{
    if(L.VisitPlan!=EVMPlan::Dock) return L.VisitPlan;
    if(L.Leg%4==3) return R.FRand()<.5f?EVMPlan::Pit:EVMPlan::Colonnade;
    if(L.Leg%4==2 && L.Route!=0) return EVMPlan::Redoubt;
    if(L.Leg>0 && L.Leg%4==0) return EVMPlan::Depot;
    return EVMPlan(R.RandRange(int(EVMPlan::Canyon),int(EVMPlan::Crescent)));
}

static void SpawnZones(FVMLevel& L,FRandomStream& R,FVector First)
{
    // Leave space for the widest rift in any orientation, and avoid the
    // physical mission equipment. No out-of-bounds fallback spawns.
    TArray<V> Candidates;
    for(int I=int(L.Bounds.Min.X)+290;I<=L.Bounds.Max.X-260;I+=145)
    for(int J=int(L.Bounds.Min.Y)+290;J<=L.Bounds.Max.Y-260;J+=145)
    {
        V P(I,J,0);
        if(V::DistSquared(P,L.Start)<1450*1450) continue;
        bool Free=true;
        for(const FBox& B:L.Solids) if(InBox(P,B,245)) {Free=false;break;}
        if(!Free) continue;
        for(V A:L.Stations) if(V::DistSquared(P,A)<365*365) Free=false;
        if(Free) Candidates.Add(P);
    }
    L.Spawns.Add(First);
    TArray<double> MinDist;
    MinDist.Init(1.e12,Candidates.Num());
    while(L.Spawns.Num()<22 && !Candidates.IsEmpty())
    {
        double Best=-1;
        int ID=0;
        for(int I=0;I<Candidates.Num();++I)
        {
            MinDist[I]=FMath::Min(MinDist[I],V::DistSquared(L.Spawns.Last(),Candidates[I]));
            const double Score=MinDist[I]*(.8+.4*R.FRand());
            if(Score>Best) {Best=Score;ID=I;}
        }
        L.Spawns.Add(Candidates[ID]);
        MinDist.RemoveAtSwap(ID); Candidates.RemoveAtSwap(ID);
    }

    // Keep the opening encounter and six reserve gates flexible. Of the
    // specialist gates, pick flanking ambushers, distant snipers and a
    // second rank of brutes protecting the middle of the formation.
    L.SpawnMasks.Init(7,L.Spawns.Num());
    for(int Mask:{1,4,2}) for(int N=0;N<5;++N)
    {
        int Index=INDEX_NONE;
        double Best=-DBL_MAX;
        for(int I=1;I<L.Spawns.Num();++I)
        {
            if(L.SpawnMasks[I]!=7) continue;
            const V& P=L.Spawns[I];
            const double Score=Mask==1?FMath::Abs(P.Y)-.36*P.X:Mask==4?P.X-.18*FMath::Abs(P.Y):-P.Size();
            if(Score>Best){Best=Score;Index=I;}
        }
        if(Index!=INDEX_NONE) L.SpawnMasks[Index]=Mask;
    }
}

// A profile is continuous, starts at the zero floor and either terminates
// at zero or continues to the boundary. Each top edge spans the site. The
// higher of the longitudinal and lateral profiles is the playable surface.
static void Band(FVMLevel& L,int Axis,double From,double To,double Low,double High)
{
    check(From<To && FMath::Abs(High-Low)<=(To-From)*.48);
    FVMGrade G{};
    G.A=Z(Low); G.A[Axis]=From;
    G.B=Z(High); G.B[Axis]=To;
    G.Width=2*L.Bounds.Max[1-Axis];
    const V Rise=G.B-G.A;
    G.Rotation=Rise.Rotation();
    const V Center=(G.A+G.B)*.5-G.Rotation.RotateVector(Z(55));
    const V Extent(Rise.Size()*.5,G.Width*.5,55);
    G.Box=FBox(Center-Extent,Center+Extent);
    L.Grades.Add(G);
}

// Highest and lowest terrain in a rectangle. Since the two axes are
// independent, the lowest exposed point is the higher of their minima.
static FVector2D Relief(const FVMLevel& L,const FBox& B)
{
    double Bottom[]={DBL_MAX,DBL_MAX},Top=0;
    for(const auto& G:L.Grades)
    {
        const int I=G.B.X==G.A.X?1:0;
        const double A=FMath::Max(B.Min[I],G.A[I]),End=FMath::Min(B.Max[I],G.B[I]);
        if(A>End) continue;
        const double Slope=(G.B.Z-G.A.Z)/(G.B[I]-G.A[I]);
        for(double T:{A,End})
        {
            const double H=G.A.Z+(T-G.A[I])*Slope;
            Bottom[I]=FMath::Min(Bottom[I],H);
            Top=FMath::Max(Top,H);
        }
    }
    for(double& H:Bottom) if(H==DBL_MAX) H=0;
    return FVector2D(FMath::Max(Bottom[0],Bottom[1]),Top);
}

static void Layout(FVMLevel& L,int32 Seed,int Biome)
{
    const bool Hub=Biome<0;
    FRandomStream R(Seed);
    L.Solids.Reset(); L.Stations.Reset(); L.Spawns.Reset(); L.SpawnMasks.Reset();
    L.Grades.Reset(); L.Roofs.Reset();
    L.Plan=Hub?EVMPlan::Dock:ChoosePlan(L,R);
    const bool Boss=L.Plan==EVMPlan::Pit || L.Plan==EVMPlan::Colonnade;
    const bool Hold=L.Plan==EVMPlan::Redoubt;
    const bool Store=L.Plan==EVMPlan::Depot;

    // Half-extents in metres. Two boss layouts alternate between a broad
    // duelling pit and a long nave with cross passages to either side.
    struct FSize {int MinX,MaxX,MinY,MaxY;};
    constexpr FSize Sizes[]={
        {0,0,0,0},{40,46,24,29},{39,46,25,31},{40,45,27,32},
        {40,44,27,31},{37,40,25,30},{34,40,28,32},{37,42,25,29},{28,31,20,26}
    };
    const FSize& Size=Sizes[int(L.Plan)];
    // Keep old checkpoint coordinates and the dock intact. Stretch the two
    // approaches around the protected entry, objective and exit footprints.
    const int Extra=L.LongRoute?(Boss || Store?350:L.Leg%4==2?500:700):0;
    const int X=Hub?1350:R.RandRange(Size.MinX,Size.MaxX)*100+Extra;
    const int Y=Hub?1460:R.RandRange(Size.MinY,Size.MaxY)*100;
    L.Bounds=FBox(V(-X,-Y,0),V(X,Y,0));
    L.Start=V(Hub?-720:-X+360,0,0);
    for(int S : {-1,1})
    {
        V P(S*(X+30),0,640), D(30,Y+60,640);
        L.Solids.Emplace(P-D,P+D);
        P=V(0,S*(Y+30),640); D=V(X+60,30,640);
        L.Solids.Emplace(P-D,P+D);
    }
    if(Hub)
    {
        L.Stations={V(155,-782,0),V(423,-634,0),V(647,-369,0),V(520,0,0),V(460,483,0),V(162,753,0)};
        return;
    }
    const int Mirror=R.FRand()<.5f?1:-1;
    const int ExitY=R.RandRange(-7,7)*90;
    // Defend the relay in the open middle of a redoubt instead of camping
    // at the final gate. A shared reward cache appears on the relay pad.
    L.Stations.Add(Hold?V(R.RandRange(240,660),Mirror*R.RandRange(220,570),0):
        V(X-R.RandRange(760,1010),ExitY+R.RandRange(-150,150),0));
    for(int I=-1;I<=1;++I) L.Stations.Add(V(X-305,ExitY+I*535,0));
    const V First(Boss?R.RandRange(-90,135):-X+R.RandRange(1990,2250),R.RandRange(-56,56),0);

    // Carve the room perimeter first. Touching wall pieces on one bank
    // form a single mass. Opposite banks leave a channel at every section.
    auto Wall=[&](int A,int B,int C,int D,int H)
    {
        check(C>A && D>B);
        L.Solids.Emplace(V(A,B,0),V(C,D,H));
    };
    auto BankEdge=[&](int Side,int A,int B,int Edge,int H)
    {
        if(Side>0) Wall(A,Edge,B,Y,H);
        else Wall(A,-Y,B,-Edge,H);
    };
    auto Passage=[&](int A,int B,int Mid,int Radius,int H)
    {
        for(int S:{-1,1}) BankEdge(S,A,B,Radius+S*Mid,H+R.RandRange(15,215));
    };
    auto Roof=[&](int A,int B,int Mid,int Radius,int Height)
    {
        L.Roofs.Emplace(V(A,Mid-Radius,Height),V(B,Mid+Radius,Height+102));
    };
    auto Grade=[&](int A,int B,int Low,int High){Band(L,0,A,B,Low,High);};
    auto Terrace=[&](int Side,int Inner,int Outer,int H)
    {
        // Keep the apron, roof clearances and every cover footprint fixed.
        // Vary the actual flanking route with the planet. Split only where
        // there's enough room for both ramps at the normal walking grade.
        auto Rise=[&](int A,int B,int Low,int High)
        {
            if(A>=B) return;
            if(Side>0) Band(L,1,A,B,Low,High);
            else Band(L,1,-B,-A,High,Low);
        };
        const int Run=Outer-Inner;
        const int Climb=FMath::Min(Run,FMath::CeilToInt(H/.465));
        if(Biome>=6)
        {
            // The new shores have the same footprint and ceiling clearance,
            // but traverse a different profile on the way to the high lane.
            const int Lip=Outer+FMath::Min(120,(Y-Outer)/4);
            if(Biome==6)
            {
                // A broken ridge with the steeper face towards the outside.
                Rise(Inner,Outer,0,H);
                Rise(Outer,Lip,H,H);
                Rise(Lip,Y,H,H-FMath::Min(H/2,(Y-Lip)*43/100));
            }
            else if(Biome==7)
            {
                // Shelf of cooled lava jutting over a second, lower step.
                Rise(Inner,Inner+Climb,0,H);
                Rise(Inner+Climb,Lip,H,H);
                const int Down=FMath::Min(194,Y-Lip);
                const int Shelf=H-Down*2/5;
                Rise(Lip,Lip+Down,H,Shelf);
                Rise(Lip+Down,Y,Shelf,Shelf);
            }
            else if(Biome==8)
            {
                // A wide, flat floodplain followed by a short embankment.
                Rise(Outer-Climb,Outer,0,H);
                Rise(Outer,Lip,H,H);
                Rise(Lip,Y,H,H-FMath::Min(H,(Y-Lip)/3));
            }
            else
            {
                // Sloping weather decks. One side offers a faster ascent.
                const int Top=Side==Mirror?Inner+Climb:Lip;
                Rise(Inner,Top,0,H);
                Rise(Top,Y,H,H);
            }
            return;
        }
        const int Crest=Biome==3?Outer+FMath::Min(270,(Y-Outer)/2):Outer;
        if((Biome==0 || Biome==2) && Run-Climb>150)
        {
            const int Mid=Biome==0 ? H*2/3 : H/3;
            const int A=Inner+FMath::CeilToInt(Mid/.47);
            const int B=Outer-FMath::CeilToInt((H-Mid)/.47);
            Rise(Inner,A,0,Mid);
            Rise(A,B,Mid,Mid);
            Rise(B,Outer,Mid,H);
        }
        else if(Biome==4) Rise(Outer-Climb,Outer,0,H);
        else Rise(Inner,Crest,0,H);
        if(Biome==1 || (Biome==5 && Side==Mirror))
        {
            // Drop over the lip into a sheltered outer channel.
            const int Lip=Outer+FMath::Min(188,(Y-Outer)/3);
            Rise(Outer,Lip,H,H);
            Rise(Lip,Y,H,H-FMath::Min(H*3/4,(Y-Lip)*4/10));
        }
        else Rise(Crest,Y,H,H);
    };
    // Flat deployment, first rift and exit aprons. Constrict the approach
    // so that the player sees the route and the elevation at the first gate.
    if(!Boss)
    {
        const int Mouth=R.RandRange(1130,1490);
        const int Radius=R.RandRange(544,725);
        Passage(-X,-X+Mouth,0,Radius,Store?614:835);
        if(Store || L.Plan==EVMPlan::Foundry)
            Roof(-X+744,-X+Mouth,0,Radius,527);
    }

    // Keep detached cover well away from the bridge, gate equipment and
    // deployment lane. Side passages between modules are at least 3.2 m.
    auto Put=[&](int A,int B,int Width,int Depth,int H)
    {
        FBox Test(V(A,B,0),V(A+Width,B+Depth,H));
        if(A<-X || B<-Y || Test.Max.X>X || Test.Max.Y>Y) return false;
        if((A>-X && A<-X+320) || (B>-Y && B<-Y+320) ||
           (Test.Max.X<X && Test.Max.X>X-320) || (Test.Max.Y<Y && Test.Max.Y>Y-320)) return false;
        if(Test.Min.X<=First.X+440 && B<430 && Test.Max.Y>-430) return false;
        if(Boss && InBox(First,Test,L.Plan==EVMPlan::Pit?1010:665)) return false;
        if(InBox(L.Stations[0],Test,Hold?473:342)) return false;
        for(int I=1;I<4;I++) if(InBox(L.Stations[I],Test,340)) return false;
        for(const FBox& Cover:L.Roofs)
            if(A<Cover.Max.X+180 && Test.Max.X>Cover.Min.X-180 && B<Cover.Max.Y+180 && Test.Max.Y>Cover.Min.Y-180)
                return false;
        for(int I=4;I<L.Solids.Num();I++)
        {
            const FBox& Other=L.Solids[I];
            if(A<Other.Max.X+320 && Test.Max.X>Other.Min.X-320 && B<Other.Max.Y+320 && Test.Max.Y>Other.Min.Y-320)
                return false;
        }
        L.Solids.Add(Test);
        return true;
    };
    auto Island=[&](int CX,int CY,int W,int D,int H){return Put(CX-W/2,CY-D/2,W,D,H);};
    auto Wing=[&](int S,int CX,int W,int Inset,int H){return Put(CX-W/2,S<0?-Y:Y-Inset,W,Inset,H);};

    if(L.Plan==EVMPlan::Canyon)
    {
        // The central saddle snakes around two cliff faces. The exposed
        // strip between them is a short cross-trail into the side gullies.
        const int Crest=R.RandRange(382,458),Bench=R.RandRange(127,190);
        Grade(-X+2400,-X+3440,0,Crest);
        Grade(-X+3440,486,Crest,Crest);
        Grade(486,1440,Crest,Bench);
        Grade(1440,X,Bench,Bench);
        Terrace(Mirror,1320,2190,321);
        Terrace(-Mirror,1190,2060,226);
        Passage(-X+2550,-415,Mirror*491,R.RandRange(532,660),1028);
        Passage(396,1570,-Mirror*745,R.RandRange(535,734),853);
        BankEdge(Mirror,2080,X,R.RandRange(1570,1710),704);
        BankEdge(-Mirror,X-915,X,1640,538);
        Island(2324,-Mirror*797,247,418,108);
    }
    else if(L.Plan==EVMPlan::Divide)
    {
        // Two courts joined by a rising conduit and an offset service
        // tunnel. The two entrances and exits are independent sightlines.
        const int A=-X+2520,B=R.RandRange(348,790);
        const int Radius=R.RandRange(376,469),Side=R.RandRange(301,357);
        const int Offset=R.RandRange(1490,1660);
        const int Shelf=R.RandRange(355,453);
        Grade(A,A+1060,0,Shelf);
        Grade(A+1060,X,Shelf,Shelf);
        Terrace(Mirror,1035,1975,312);
        Terrace(-Mirror,1155,2035,243);
        BankEdge(-Mirror,A,B,Radius,841);
        BankEdge(Mirror,A,B,Offset+Side,880);
        if(Mirror>0) Wall(A,Radius,B,Offset-Side,735);
        else Wall(A,-Offset+Side,B,-Radius,735);
        Roof(A,B,0,Radius,Shelf+492);
        Roof(A,B,Mirror*Offset,Side,Shelf+443);
        BankEdge(-Mirror,X-1160,X,1790,758);
        BankEdge(Mirror,X-1570,X,1730,694);
        Island(B+947,-Mirror*965,364,966,226);
        Island(B+1050,Mirror*896,510,236,112);
    }
    else if(L.Plan==EVMPlan::Foundry)
    {
        // A solid furnace splits the ascent. One route follows an elevated
        // open-air gallery, the other crosses the lower covered freight bay.
        const int A=-X+2650,B=R.RandRange(506,926);
        const int Core=R.RandRange(625,843),Lane=R.RandRange(832,1078);
        const int H=R.RandRange(384,446);
        Grade(A,A+836,0,246);
        Grade(A+836,B,246,246);
        Grade(B,B+871,246,378);
        Grade(B+871,X,378,378);
        Terrace(Mirror,546,1540,H);
        Terrace(-Mirror,1460,2330,211);
        Wall(A,-Core,B,Core,1140);
        BankEdge(-Mirror,A,B,Core+Lane,916);
        BankEdge(Mirror,A,B,Core+Lane+292,562);
        Roof(A,B,-Mirror*(Core+Lane/2),Lane/2,754);
        BankEdge(Mirror,X-1410,X,1670,655);
        BankEdge(-Mirror,X-875,X,1725,661);
        Island(B+937,Mirror*380,363,735,132);
    }
    else if(L.Plan==EVMPlan::Crescent)
    {
        // The trail swings out to the rim, returns across a high pass
        // and descends into a sheltered basin behind the second ridge.
        const int A=-X+2580,B=R.RandRange(40,278);
        const int Radius=R.RandRange(515,673);
        Grade(A,A+940,0,326);
        Grade(A+940,742,326,326);
        Grade(742,1688,326,0);
        Terrace(-Mirror,1275,2400,476);
        Terrace(Mirror,1315,2285,248);
        Passage(A,B,-Mirror*1440,Radius,763);
        const int ReturnWidth=R.RandRange(655,764);
        Passage(1330,2040,Mirror*393,ReturnWidth,833);
        Roof(1330,2040,Mirror*393,ReturnWidth,714);
        BankEdge(Mirror,X-866,X,1694,569);
        BankEdge(-Mirror,X-896,X,1724,426);
    }
    else if(Hold)
    {
        // The squad holds the crest. Two low courtyards give the attackers
        // cover on the way in, with a narrow shelf above the relay to flank.
        const int H=R.RandRange(309,373);
        Grade(-X+2360,-452,0,H);
        Grade(-452,1270,H,H);
        Grade(1270,2200,H,0);
        Terrace(-Mirror,1300,2340,449);
        Terrace(Mirror,1360,2240,272);
        const V C=L.Stations[0];
        for(int S:{-1,1})
        {
            BankEdge(S,X-1150,X,1740,535);
            BankEdge(S,-1286,1510,Y-R.RandRange(437,705),571);
            Island(int(C.X)+S*331,int(C.Y)+S*707,704,208,110);
            Island(int(C.X)+S*972,int(C.Y)-S*345,234,643,245);
        }
    }
    else if(L.Plan==EVMPlan::Pit)
    {
        // Three stepped approaches rise out of the boss bowl. Open sides
        // leave room to evade and keep the telegraph in view over the rims.
        Grade(1190,2010,0,337);
        Grade(2010,X,337,337);
        for(int S:{-1,1})
        {
            Terrace(S,1230,2220,S==Mirror?442:283);
            for(int K:{-1,1})
            {
                int Width=R.RandRange(1021,1326),Depth=R.RandRange(769,1010);
                BankEdge(K,S<0?-X:X-Width,S<0?-X+Width:X,Y-Depth,R.RandRange(489,761));
                Island(S*1380,K*1220,412,480,K*S==Mirror?117:389);
            }
        }
    }
    else if(L.Plan==EVMPlan::Colonnade)
    {
        const int Step=R.RandRange(1100,1370);
        Grade(1200,2170,0,312);
        Grade(2170,X,312,312);
        for(int S:{-1,1})
        {
            Terrace(S,1190,2175,S==Mirror?372:275);
            Wing(S,0,1420,433,436);
            for(int I=-2;I<=2;I++)
                Island(I*Step,1040*S,372,372,I%2?124:740);
        }
        Roof(-Step*2,Step*2,0,1110,911);
    }
    else
    {
        // Short receiving bay with a low apron and elevated depot.
        const int H=R.RandRange(237,314);
        Grade(-X+2370,892,0,H);
        Grade(892,X,H,H);
        for(int S:{-1,1})
        {
            Terrace(S,1340,1870,194);
            BankEdge(S,X-1182,X,1571,479);
            BankEdge(S,-1010,636,Y-582,420);
            Island(-414,S*742,741,249,174);
        }
    }

    // Use a few seeded pieces to furnish chambers. Cover never narrows
    // a conduit and never intrudes into the marked deployment lane.
    const int Limit=L.Solids.Num()-4+(Store?2:Boss?3:4)+(L.Route==2?2:0)+(Extra>=500?1:0);
    for(int N=L.Solids.Num()-4;N<Limit;N++)
    {
        for(int Retry=0;Retry<43;Retry++)
        {
            bool Long=Retry<9 && (N%4==0);
            int W=Long?R.RandRange(516,781):R.RandRange(184,427);
            int D=R.RandRange(164,Long?329:274);
            if(R.FRand()<.48f) Swap(W,D);
            int A=R.RandRange(-X+518,X-420-W),B=R.RandRange(-Y+365,Y-365-D);
            const int H=Long?R.RandRange(316,486):N%3==0?R.RandRange(74,94):
                N%3==1?R.RandRange(115,136):R.RandRange(212,317);
            if(Put(A,B,W,D,H)) break;
        }
    }
    // Footprints stay at Z=0 for the 2D steering grid. Extend each wall
    // upward by the highest grade beneath it, and anchor gameplay on top.
    for(FBox& B:L.Solids) B.Max.Z+=Relief(L,B).Y;
    SpawnZones(L,R,First);
    for(V& P:L.Stations) P.Z=L.Floor(P);
    for(V& P:L.Spawns) P.Z=L.Floor(P);

    // Cut a two-ended service lane behind one of the entry piers. Carve only
    // after placing the rifts so taking the bypass preserves the same wave.
    L.JunctionPoint=V::ZeroVector;
    if(L.JunctionPath && Biome==0 && L.Leg==2)
    {
        const int Side=(uint32(Seed)&32)?1:-1;
        FBox& Bank=L.Solids[Side>0?5:4];
        const double Radius=Side>0?Bank.Min.Y:-Bank.Max.Y;
        const double End=Bank.Max.X;
        if(Side>0) Bank.Min.Y=1960;
        else Bank.Max.Y=-1960;
        const V A(End-295,Side*Radius,0),B(End,Side*(Radius+160),704);
        L.Solids.Emplace(A.ComponentMin(B),A.ComponentMax(B));
        L.JunctionPoint=V(-X+496,Side*1250,0);
        L.JunctionPoint.Z=L.Floor(L.JunctionPoint);
    }
}

struct FBuild
{
    FVMesh& M;
    FRandomStream R;
    FScheme T;
    int World;
    float X,Y;

    float Rand(float A,float B) { return float(R.FRandRange(A,B)); }

    // A clipped rectangular profile with sloping sides and faceted corners.
    void Slab(V P,V D,uint32 Body,uint32 Top,float Cut=.16f,float Taper=1)
    {
        const double A=D.X*.5,B=D.Y*.5,C=Cut*FMath::Min(A,B);
        const V Edge[]={V(A,B-C,0),V(A-C,B,0),V(-A+C,B,0),V(-A,B-C,0),V(-A,-B+C,0),V(-A+C,-B,0),V(A-C,-B,0),V(A,-B+C,0)};
        V H=P+Z(D.Z);
        for(int I=0;I<8;++I)
        {
            V U=Edge[I],W=Edge[(I+1)%8];
            M.Quad(P+U,P+W,H+W*Taper,H+U*Taper,Body);
            M.Tri(H,H+U*Taper,H+W*Taper,Top);
            if(P.Z>0) M.Tri(P,P+W,P+U,Ink);
        }
    }

    void Stripe(V A,V B,double W,uint32 C)
    {
        V D=V::CrossProduct(Z(1),(B-A).GetSafeNormal())*(W*.5);
        M.Quad(A-D,B-D,B+D,A+D,C);
    }

    void Ring(V P,double Radius,float W,uint32 C,int Steps=40,float Gap=.035f)
    {
        for(int I=0;I<Steps;I++)
        {
            V A=Rad((I+Gap)*2*UE_PI/Steps), B=Rad((I+1-Gap)*2*UE_PI/Steps);
            M.Quad(P+A*(Radius-W),P+A*Radius,P+B*Radius,P+B*(Radius-W),C);
        }
    }

    void Deck()
    {
        M.Box(Z(-11),V(2*X,2*Y,20),Carbon);
        const int Pitch=World<0?160:221;
        const int Nx=FMath::RoundToInt(X/Pitch),Ny=FMath::RoundToInt(Y/Pitch);
        const float Wx=X/Nx,Wy=Y/Ny;
        for(int I=-Nx;I<Nx;++I)
        for(int J=-Ny;J<Ny;++J)
        {
            V P((I+.5)*Wx,(J+.5)*Wy,-1.5);
            uint32 C=Mix(T.Soil,T.Dust,R.FRand());
            if(World<0 && (J==-1 || J==0)) C=Mix(Carbon,C,.35f);
            Slab(P,V(Wx-1.6,Wy-1.6,1.5),Carbon,C,.07);
            for(int S : {-1,1})
            {
                V A=P+V(Wx*.4,S*Wy*.44,1.8);
                Stripe(A-V(18,0,0),A,3,Carbon);
            }
        }
    }

    // The art uses the actual oriented top faces, including where the side
    // slope cuts across a ramp. A piece of ground never bridges two grades.
    void Surface(const FVMLevel& L,V A,V B,double Width)
    {
        const V Side=(Z(1)^(B-A)).GetSafeNormal();
        const bool Plated=World==4 || World==5 || World==9;
        const double Pitch=Plated?220.:167.;
        const int Nx=FMath::Max(1,FMath::RoundToInt((B-A).Size()/Pitch));
        const int Ny=FMath::Max(1,FMath::RoundToInt(Width/Pitch));
        const V U=(B-A)/Nx,V0=Side*(Width/Ny),P=A-Side*(Width*.5);
        const float Slope=FMath::Abs((B-A).GetSafeNormal().Z);
        for(int I=0;I<Nx;I++)
        for(int J=0;J<Ny;J++)
        {
            const V P0=P+U*I+V0*J,Mid=P0+(U+V0)*.5;
            // Hidden base tiles and buried slopes can cost more triangles
            // than visible ones. Cull only if the whole tile (including the
            // furthest painted stroke) is below the other terrain profile.
            const V Far=P0+U+V0;
            const FBox Cell(P0.ComponentMin(Far),P0.ComponentMax(Far));
            if(Relief(L,Cell).X>Cell.Max.Z+1.) continue;
            // Keep the ground under a passage worn and dry. On open
            // approaches the dirt gives way to patches of grass or frost.
            // The distance field is sampled on all grades in world space.
            double EdgeDistance=680;
            bool Hidden=false;
            for(const FBox& Wall:L.Solids)
            {
                if(InBox(Cell.Min,Wall,-26) && InBox(Cell.Max,Wall,-26))
                {
                    Hidden=true;
                    break;
                }
                const double DX=FMath::Max3(Wall.Min.X-Mid.X,0.,Mid.X-Wall.Max.X);
                const double DY=FMath::Max3(Wall.Min.Y-Mid.Y,0.,Mid.Y-Wall.Max.Y);
                EdgeDistance=FMath::Min(EdgeDistance,DX+DY);
            }
            if(Hidden) continue;
            const float Hue=.49f+.28f*FMath::Sin(Mid.X*.0036+Mid.Y*.0022)+.22f*FMath::Sin(Mid.Y*.0049+Mid.Z*.02);
            uint32 Color=Mix(T.Soil,T.Dust,FMath::Clamp(Hue+Rand(-.072,.076)+Slope*.17f,0.f,1.f));
            const float Open=float(FMath::SmoothStep(25.,443.,EdgeDistance));
            const bool Under=L.Roofs.ContainsByPredicate([&](const FBox& Roof){return InBox(Mid,Roof,36);});
            if(World==0)
            {
                const double Worn=FMath::Abs(Mid.Y-221.*FMath::Sin(.0012*Mid.X));
                const float Dirt=float(1.-FMath::SmoothStep(156.,548.,Worn));
                const float Trail=FMath::Clamp(.18f+.38f*Open+.32f*Dirt+.29f*Slope-.27f*Hue,0.f,.83f);
                Color=Mix(Color,0xc6935a,Under?.76f:Trail);
            }
            if(Under) Color=Mix(Color,Carbon,.39f);
            Color=Mix(Color,T.Rock,(1-Open)*(Plated?.14f:.30f));
            if(Plated)
            {
                M.Quad(P0,P0+U,P0+U+V0,P0+V0,Color);
                const V A0=P0+Z(.08);
                M.Quad(A0,A0+U,A0+U+V0*.018,A0+V0*.018,Ink);
                M.Quad(A0,A0+U*.018,A0+U*.018+V0,A0+V0,Ink);
                if(World==9)
                {
                    // Conductor panels with paired luminous contacts.
                    const V D=Mid+Z(.19);
                    for(int Sign:{-1,1})
                    {
                        const V Pad=D+V0*(.41*Sign);
                        M.Quad(Pad-U*.29,Pad+U*.29,Pad+U*.25+V0*.033,Pad-U*.25+V0*.033,Ink);
                        if(J%4==1)
                            M.Quad(Pad-U*.15+Z(.03),Pad+U*.15+Z(.03),Pad+U*.15+V0*.023+Z(.03),Pad-U*.15+V0*.023+Z(.03),T.Light);
                    }
                }
                else if(World==5)
                {
                    V D=Mid+Z(.18);
                    // Gilt inlays, with a larger four-pointed jewel every
                    // third tile. All the marks bend with the sloped slab.
                    for(int S:{-1,1})
                    {
                        const V C=D+U*.44*S,E=D+V0*.44*S;
                        M.Quad(C,E,E-V0*.022*S,C-U*.022*S,Mix(Color,T.Paint,.52f));
                        M.Quad(E,D-U*.44*S,D-U*.418*S,E-V0*.022*S,Mix(Color,Ink,.67f));
                    }
                    if((I+J)%3==0)
                    {
                        M.Quad(D-U*.24,D-V0*.15,D+U*.24,D+V0*.15,T.Rock);
                        M.Quad(D-U*.15+Z(.05),D-V0*.06+Z(.05),D+U*.15+Z(.05),D+V0*.06+Z(.05),T.Paint);
                    }
                }
                else
                {
                    for(int S:{0,1})
                    {
                        const V Corner=P0+U*.067+V0*(S?.92:.067)+Z(.12);
                        M.Quad(Corner,Corner+U*.124,Corner+U*.124+V0*.012,Corner+V0*.012,Steel);
                    }
                    if(J%5==2)
                    {
                        const V C=A0+U*.02+V0*.021+Z(.1);
                        M.Quad(C,C+U*.98,C+U*.98+V0*.13,C+V0*.13,Ink);
                        for(int K=0;K<4;K++)
                        {
                            V H=C+U*(K*.24)+Z(.05);
                            M.Quad(H,H+U*.11,H+U*.22+V0*.13,H+U*.11+V0*.13,T.Paint);
                        }
                    }
                }
            }
            else
            {
                const V Center=P0+U*Rand(.19,.81)+V0*Rand(.19,.81);
                const V Edge[]={P0,P0+U,P0+U+V0,P0+V0,P0};
                for(int K=0;K<4;++K)
                    M.Tri(Edge[K],Edge[K+1],Center,Mix(Color,K%2?T.Rock:T.Dust,Rand(0,.094)));
                const V Dash=Mid+Z(.18);
                if((World==6 || World==7) && (I+3*J)%7==2)
                {
                    // A cracked crust. Keep light in thin seams, leaving
                    // saturated, full-width warnings for combat.
                    const V A1=Dash-U*.48+V0*.22,B1=Dash-U*.2-V0*.087,C1=Dash+U*.18+V0*.092,D1=Dash+U*.48-V0*.35;
                    M.Quad(A1,B1,B1+V0*.08,A1+V0*.012,T.Rock);
                    M.Quad(B1,C1,C1+V0*.06,B1+V0*.08,T.Rock);
                    M.Tri(C1,D1,C1+V0*.06,T.Rock);
                    M.Tri(B1,B1+V0*.047,B1-U*.063-V0*.31,T.Rock);
                    M.Tri(B1+V0*.027+Z(.04),C1+V0*.018+Z(.04),C1+V0*.043+Z(.04),World==6?0xd883e7:0xff9a2d);
                }
                else if(World==8 && !Under && Hue<.52f)
                {
                    for(int K=0;K<3;++K)
                    {
                        const V Wake=Dash+U*(K*.26-.25)+V0*Rand(-.11,.11);
                        M.Tri(Wake-V0*.27,Wake+U*.021,Wake+V0*.36,K==0?0xb9bd60:0x5e9388);
                    }
                }
                else if(World==3 && (I+J*3)%5==1)
                {
                    V A1=Dash-U*.5-V0*.41,B1=Dash-U*.21+V0*.18,C1=Dash+U*.20+V0*.08,D1=Dash+U*.5+V0*.41;
                    M.Tri(A1,B1,B1-U*.06,T.Rock);
                    M.Quad(B1,C1,C1+V0*.028,B1+V0*.045,0x6be5e2);
                    M.Tri(C1+U*.044,D1,C1,T.Rock);
                    M.Tri(B1,B1+U*.051,Dash-U*.073+V0*.41,T.Paint);
                }
                else if(World==1 && Rand(0,1)<.12f)
                {
                    const double Radius=Rand(.09,.36);
                    auto At=[&](int K){return Dash+(U*FMath::Cos(K*UE_TWO_PI/8)+V0*FMath::Sin(K*UE_TWO_PI/8))*Radius;};
                    for(int K=0;K<8;K++)
                    {
                        const V C=At(K),E=At(K+1);
                        M.Tri(Dash,C,E,Mix(Color,T.Face,.62f));
                        M.Quad(C,C+(C-Dash)*.14,E+(E-Dash)*.14,E,K<4?T.Dust:T.Rock);
                    }
                }
                else if(World==2 && Rand(0,1)<.64f)
                {
                    for(int K=0;K<3;K++)
                    {
                        V H=Dash+V0*(.11*K-.11);
                        M.Tri(H-U*.41,H+U*(.46-.09*K)+V0*.19,H+V0*.14,Mix(Color,T.Rock,.29f));
                    }
                }
                else for(int K=0;K<2;++K)
                {
                    const V Q=P0+U*Rand(.21,.79)+V0*Rand(.17,.83)+Z(.2);
                    const V D=U*Rand(.022,.20);
                    M.Tri(Q-D,Q+D,Q+V0*Rand(.015,.069),Mix(Color,T.Rock,Rand(.18,.57)));
                    if(World==0 && !Under && Rand(0,1)<.22f)
                        M.Tri(Q-D,Q-V0*.034,Q+D,R.FRand()<.37f?0xef5528:0xb3ce37);
                }
            }
        }
    }

    void Ground(const FVMLevel& L)
    {
        Surface(L,V(-X,0,0),V(X,0,0),2*Y);
        for(const auto& G:L.Grades) Surface(L,G.A,G.B,G.Width);
    }

    void Pine(V P,float Size)
    {
        V Lean=Rad(Rand(0,UE_TWO_PI))*Rand(.018,.092)*Size;
        V Stem=Z(Size)+Lean;
        M.Tube(P,P+Stem*.88,Size*.046,Size*.014,0x443432,6);
        const float Fan=Rand(.154,.235)*Size;
        const uint32 Tips=R.FRand()<.67f?0x749750:0xb8ad53;
        for(int I=0;I<5;++I)
        {
            const V Q=P+Stem*(.21+I*.138);
            V Peak=Q+Stem*.298;
            float Radius=Fan*(1-I*.141f);
            V Leaves[9];
            for(int K=0;K<9;K++)
            {
                V D=Rad(K*UE_TWO_PI/9+I*.77f);
                Leaves[K]=Q+D*Radius*Rand(.75,1.18)-Z(Rand(.0,.087)*Size);
            }
            for(int K=0;K<9;K++)
            {
                uint32 C=Mix(0x133638,Tips,Rand(.05,.26)+.16f*I);
                M.Tri(Leaves[K],Leaves[(K+1)%9],Peak,C);
                M.Tri(Leaves[(K+1)%9],Leaves[K],Q+Z(.03*Size),0x183e32);
            }
        }
    }

    void Crystal(V P,float H,float W)
    {
        V D=Rad(Rand(0,6.28))*Rand(.05,.29)*H+Z(H);
        M.Tube(P,P+D*.76,W,.78*W,T.Face,5);
        M.Tube(P+D*.76,P+D,.78*W,0,T.Paint,5);
    }

    void Sprig(V P,float Size)
    {
        for(int I=0;I<8;++I)
        {
            V A=Rad(I*.785f+Rand(-.35,.35)), D=V(-A.Y,A.X,0)*Rand(.06,.14)*Size;
            V H=P+A*Size*.24+Z(Size*.5), Tip=P+A*Size*Rand(.26,.75)+Z(Rand(.56,1.2)*Size);
            uint32 C=Mix(0x357646,0xd5d647,R.FRand());
            M.Tri(P,H+D,Tip,C); M.Tri(Tip,H-D,P,C);
            M.Tri(P,H-D,Tip,C); M.Tri(Tip,H+D,P,C);
        }
    }

    // Latitude bands, cloud banks and a lit atmospheric rim on the
    // near hemisphere. Its light comes from camera right like the terrain.
    void Planet(V P,float Radius,uint32 Shade,uint32 Lit,bool Ocean,bool Rings)
    {
        V N=P.GetSafeNormal(), A=V::CrossProduct(Z(1),N).GetSafeNormal();
        V B=V::CrossProduct(N,A);
        auto Map=[&](float U,float W,float Depth){
            return P+Radius*(A*(.955*U-.296*W)+B*(.296*U+.955*W)+N*Depth);
        };
        constexpr int Nx=48,Ny=38;
        auto Globe=[&](int I,int J){
            float Lat=UE_PI*(J/float(Ny)-.5f), Lon=UE_PI*(I/float(Nx)-.5f)*1.18f;
            float Rho=FMath::Cos(Lat);
            return Map(Rho*FMath::Sin(Lon),FMath::Sin(Lat),-Rho*FMath::Cos(Lon));
        };
        TArray<float> StripeTone;
        for(int J=0;J<Ny;J++) StripeTone.Add(Rand(-.12,.13));
        for(int J=0;J<Ny;++J)
        for(int I=0;I<Nx;++I)
        {
            float U=(I+.5f)/Nx,W=(J+.5f)/Ny;
            float Angle=(U-.5f)*UE_PI*1.18f,Lat=(W-.5f)*UE_PI;
            float Rim=FMath::Cos(Angle)*FMath::Cos(Lat);
            float Day=FMath::Clamp(.25f+FMath::Sin(Angle)*FMath::Cos(Lat)*.74f+FMath::Sin(Lat)*.51f,0.f,1.f);
            float Hue=FMath::Clamp(.09f+Day*(.8f+StripeTone[J]),0.f,1.f);
            uint32 C=Mix(Shade,Lit,Hue);
            if(Ocean)
            {
                float Swirl=FMath::Sin(7*U+3*FMath::Sin(16*W+2*FMath::Sin(9*U)));
                float Climate=Swirl+FMath::Cos(19*W+4*FMath::Cos(18*U))+Rand(-.36,.36);
                if(Climate>1.1f) C=Mix(C,0x60a585,Day*.69f);
                if(FMath::Sin(44*W+Swirl*1.7f+8*U)+Rand(-.5,.5)>1.f || FMath::Abs(W-.5f)>.399f)
                    C=Mix(C,0xbde0f1,Day*.82f);
            }
            else if(World==7)
            {
                // Color the gas giant's moving bands around an oval storm.
                float X0=(U-.61f)*11.f,Y0=(W-.414f)*22.f;
                const float Dist=FMath::Sqrt(X0*X0+Y0*Y0);
                const float Band=FMath::Sin(74.f*W+.67f*FMath::Cos(U*19.f)+1.62f*FMath::Exp(-Dist));
                C=Mix(C,Band>0?0xffedc1:0x9f3633,FMath::Abs(Band)*.58f*Day);
                if(Dist<1.27f) C=Mix(C,Dist<.86f?0xb62e22:0xffcf98,.84f*Day);
            }
            C=Mix(C,Ocean?0x8bd5ff:Lit,FMath::Clamp((.38f-Rim)*2.9f,0.f,1.f)*(.21f+.72f*Day));
            C|=0xff000000u;
            if(J==0) M.Tri(Globe(I,J),Globe(I,J+1),Globe(I+1,J+1),C);
            else if(J==Ny-1) M.Tri(Globe(I,J),Globe(I,J+1),Globe(I+1,J),C);
            else M.Quad(Globe(I,J),Globe(I,J+1),Globe(I+1,J+1),Globe(I+1,J),C);
        }
        if(Rings)
        {
            for(int J=0;J<7;J++)
            {
                float Inner=1.24f+J*.121f,Outer=Inner+Rand(.01,.116);
                uint32 C=Mix(Shade,Lit,Rand(.23,.82))|0xff000000u;
                auto Point=[&](float L,float Angle){
                    return Map(FMath::Cos(Angle)*L,FMath::Sin(Angle)*L*.21f,FMath::Sin(Angle)*L*.98f);
                };
                for(int I=0;I<96;I++)
                {
                    float U=I*2*UE_PI/96,W=(I+1)*2*UE_PI/96;
                    M.Quad(Point(Inner,U),Point(Inner,W),Point(Outer,W),Point(Outer,U),C);
                }
            }
        }
    }

    void Above()
    {
        if(World!=0 && World!=2 && World!=8 && World!=9)
        {
            for(int I=0;I<1240;I++)
            {
                V D=Rad(Rand(0,6.283)),A=V(-D.Y,D.X,0);
                V N=(D+Z(Rand(-.15,2.7))).GetSafeNormal();
                V B=V::CrossProduct(N,A), P=N*Rand(18000,21600);
                float W=Rand(3.8,14);
                uint32 C=Mix(0x67779c,0xe7f9ff,R.FRand())|0xff000000u;
                M.Quad(P+B*W,P+A*W,P-B*W,P-A*W,C);
                if(I%42==0) M.Quad(P+B*W*3,P+A*W*.41,P-B*W*3,P-A*W*.41,C);
            }
        }
        switch(World)
        {
        case -1: Planet(V(11200,850,2160),2530,0x0b142f,0x2d8edf,true,true); break;
        case 0: Planet(V(12200,-3900,4750),850,0x485270,0xdaaf96,false,false); break;
        case 1: Planet(V(11100,-2900,2800),2810,0x111438,0x206fc0,true,false); break;
        case 2: Planet(V(10200,3200,2810),1210,0x774442,0xe3a785,false,false); break;
        case 3: Planet(V(12800,-3800,3300),3860,0x261836,0xc0895c,false,false); break;
        case 4: Planet(V(12500,3400,3050),2530,0x231633,0xad6974,false,true); break;
        case 6: Planet(V(13700,-4400,4450),3370,0x3a1443,0xff9767,false,false); break;
        case 7: Planet(V(14200,-4300,4730),4530,0x571730,0xffcc83,false,false); break;
        case 8: Planet(V(13200,-4400,4040),2700,0x502948,0xffcb86,false,true); break;
        case 9: Planet(V(13800,5250,5220),1620,0x2a2762,0x99daff,false,false); break;
        default: Planet(V(12100,-2600,3750),2050,0x190f22,0xbe426d,false,true); break;
        }
    }

    void Antenna(V P,float H)
    {
        M.Tube(P,P+Z(H),20,5,T.Paint,6);
        M.Tube(P+Z(H-41),P+Z(H),8,8,Lamp,6);
        for(int I=0;I<3;I++)
        {
            V Q=P+Z(H*(.67+.067*I));
            M.Box(Q,V(26,112-27*I,11),Steel);
        }
    }

    void Obelisk(V P,float S)
    {
        Slab(P,V(S*.22,S*.24,S),T.Rock,T.Paint,.41,.55);
        for(int Sgn : {-1,1})
        {
            M.Tube(P+V(S*.092*Sgn,0,S*.4),P+V(S*.061*Sgn,0,S*.99),S*.008,S*.008,T.Light,5);
            M.Tube(P+V(0,S*.098*Sgn,S*.4),P+V(0,S*.066*Sgn,S*.99),S*.008,S*.008,T.Light,5);
        }
        V Q=P+Z(S*1.07);
        M.Tube(Q,Q+Z(S*.106),S*.089,0,T.Paint,4);
        M.Tube(Q,Q-Z(S*.057),S*.089,0,T.Face,4);
    }

    void Gantry(V P,float H)
    {
        Slab(P,V(320,320,H*.83),Carbon,Steel,.26,.66);
        Slab(P+Z(H*.83),V(270,206,H*.18),T.Paint,Steel,.2,.94);
        for(int S:{-1,1})
        {
            M.Box(P+V(0,S*160,H*.32),V(88,42,H*.64),T.Paint);
            M.Box(P+V(0,S*185,H*.4),V(14,16,H*.23),T.Light);
        }
        Antenna(P+Z(H),H*.32);
        if(World==1)
        {
            FRotator Tilt(0,0,28);
            for(int S:{-1,1})
            {
                V Q=P+V(0,0,.91*H);
                for(int J=0;J<4;J++)
                {
                    V D=Q+Tilt.RotateVector(V(0,S*(240+188*J),0));
                    M.Box(D,V(354,180,20),Steel,Tilt);
                    M.Box(D+Tilt.RotateVector(Z(11)),V(343,168,5),0x263060,Tilt);
                }
            }
        }
        if(World==2)
        {
            const float Twist=Rand(0,2.1);
            for(int I=0;I<3;I++)
            {
                float A=Twist+I*2*UE_PI/3;
                V B=P+V(-118,0,H*.89), D=V(0,FMath::Sin(A),FMath::Cos(A))*H*.43;
                M.Tube(B,B+D,43,11,I==0?Amber:Ivory,5);
            }
        }
    }

    // The distant weather is made of brush-shaped planes. All the planes
    // face into the arena, and stay well outside the playable rectangle.
    void Weather()
    {
        if(World==0 || World==2)
        {
            const bool Dust=World==2;
            const V Sun=V(-.735,.785,.59).GetSafeNormal()*20100;
            const V Across=V(-Sun.Y,Sun.X,0).GetSafeNormal();
            const V Up=(Sun^Across).GetSafeNormal();
            auto Point=[&](float A){ return Sun+(Across*FMath::Cos(A)+Up*FMath::Sin(A))*(Dust?1980:1440); };
            for(int J=0;J<40;J++)
                M.Tri(Sun,Point((J+1)*UE_TWO_PI/40),Point(J*UE_TWO_PI/40),Dust?0xffffdfa2:0xfffffddd);
            for(int J=0;J<26;J++)
            {
                const V N=Rad((J+Rand(-.4,.4))*UE_TWO_PI/26), D(-N.Y,N.X,0);
                const V P=N*Rand(12800,16200)+Z(Rand(1710,6620)),W=D*Rand(1550,4600);
                const double H=Rand(440,1120);
                const uint32 Shadow=Dust?0xffce5f42:0xff8fcac4;
                const uint32 Lit=Dust?0xffffae52:0xfffeecd0;
                V Last=P-W;
                for(int K=1;K<=10;K++)
                {
                    const double U=K*.2-1;
                    const V Base=P+W*U;
                    const V Crown=Base+Z((1-U*U)*H*Rand(.48,1.13));
                    if(K==1) M.Tri(Last,Crown,Base,Shadow);
                    else if(K==10) M.Tri(Last,Base,P+W*(U-.2),Shadow);
                    else M.Quad(Last,Crown,Base,P+W*(U-.2),Shadow);
                    M.Tri(Last-N*5,Crown-N*5,Crown-W*.14-Z(H*.21)-N*5,Lit);
                    Last=Crown;
                }
                M.Tri(P-W*1.22,P+W*.91,P-W*.46-Z(H*.17),Lit);
                M.Tri(P-W*.86-Z(H*.22),P+W*.21-Z(H*.18),P-W*.61-Z(H*.27),Shadow);
            }
        }
        else if(World==1 || World==4 || World==5)
        {
            for(int J=0;J<14;J++)
            {
                V N=Rad(Rand(0,UE_TWO_PI)),D(-N.Y,N.X,0);
                V P=N*Rand(14000,17000)+Z(Rand(2570,8340));
                V Tail=P+D*Rand(1150,3460)+Z(Rand(720,1840));
                M.Tri(P,Tail,P-Z(35),T.Light);
                M.Tri(P-N*6-D*82,P-N*6+Z(43),P-N*6+D*94,White);
            }
        }
    }

    // Fanned clumps with a dark underside and a rim of orange tips. The
    // branch forks deliberately show through the gaps in the canopy.
    void SunTree(V P,double H)
    {
        const V Bend=P+V(.07,-.07,.34)*H, Fork=P+V(-.059,.047,.63)*H;
        M.Tube(P,Bend,H*.11,H*.073,0x2a1d30,7);
        M.Tube(Bend,Fork,H*.077,H*.056,0x493038,7);
        for(int K=0;K<7;K++)
        {
            const V D=Rad(K*2.4f), S(-D.Y,D.X,0);
            V Base=K<3?Bend:Fork;
            V Bough=Base+(D*Rand(.15,.27)+Z(.12))*H;
            V End=Bough+Z(H*Rand(.073,.19))+D*H*.04;
            M.Tube(Base,Bough,H*.046,H*.025,0x322032,5);
            M.Tube(Bough,End,H*.026,H*.011,0x49243a,5);
            const double W=H*Rand(.19,.32);
            for(int J=0;J<9;J++)
            {
                auto At=[&](int I){return End+(Rad(I*UE_TWO_PI/9)+Z((I%9)%2?.125:0))*W;};
                V A=At(J),B=At(J+1);
                M.Tri(End-Z(W*.31),B,A,0x632139);
                M.Tri(A,B,End+Z(W*.49),J%3?0xe84331:0xff8532);
                V Edge=(A+B)*.5+(A-End)*.115;
                M.Tri(A,Edge,B,0xffb02c);
                M.Tri(B,Edge,A,0xff752c);
            }
            for(int J=0;J<3;J++)
            {
                V Tip=End+D*W*.74+S*W*(J-1)*.36;
                M.Tri(Tip,Tip+S*W*.22,Tip-Z(W*Rand(.32,.81)),0xba2632);
                M.Tri(Tip,Tip-S*W*.22,Tip-Z(W*.4),0xef4929);
            }
        }
    }

    void Receiver(V P,float H,float Angle)
    {
        const V F=Rad(Angle),Right(-F.Y,F.X,0);
        const V Aim=(F+Z(.67)).GetSafeNormal(),Up=Aim^Right;
        const V Dish=P+Z(H*.7);
        M.Tube(P,Dish,H*.16,H*.095,Ink,8);
        for(int S:{-1,1})
        {
            V Foot=P+Right*(H*.14*S);
            M.Tube(Foot,Dish+Right*(H*.09*S),H*.043,H*.026,T.Paint,5);
        }
        const V Focus=Dish+Aim*H*.41;
        auto Rim=[&](int K){return (Right*FMath::Cos(K*UE_TWO_PI/20)+Up*FMath::Sin(K*UE_TWO_PI/20))*H*.35;};
        for(int J=0;J<20;J++)
        {
            V A=Rim(J),B=Rim(J+1);
            const V Inner=Dish+Aim*H*.035,Edge=Dish+Aim*H*.135;
            V C=Inner+A*.53,D=Inner+B*.53,E=Edge+A,G=Edge+B;
            M.Tri(Dish,C,D,Steel);
            M.Quad(C,E,G,D,J%4==0?0x8c8cca:Ivory);
            M.Tri(Dish,G,E,J%4?Carbon:T.Face);
            M.Tube(E,G,H*.009,H*.009,Ink,5);
            if(J%5==0) M.Tube(E,Focus,H*.007,H*.005,Ink,4);
        }
        M.Tube(Dish,Focus,H*.018,H*.01,Ink,6);
        M.Tube(Focus,Focus+Aim*H*.05,H*.033,H*.023,T.Light,6);
    }

    // Signed distance along the horizontal axis is measured along D.
    // A heavy outer edge, a single highlight and a cut at each keystone
    // make these arches legible even when seen from the far end of a room.
    void Halo(V P,V D,double Radius,double Width,float Start,float Arc,int Segments,bool Broken)
    {
        const V N(-D.Y,D.X,0),Depth=N*Width*.59;
        for(int J=0;J<Segments;J++)
        {
            if(Broken && (J%9==4 || J==12)) continue;
            auto Radial=[&](float U)
            {
                float A=Start+Arc*U/Segments;
                return D*FMath::Cos(A)+Z(FMath::Sin(A));
            };
            V A=Radial(J),B=Radial(J+(Broken?.91f:1.f));
            V C=P+A*Radius,E=P+B*Radius,F=C+A*Width,G=E+B*Width;
            M.Quad(C-Depth,E-Depth,E+Depth,C+Depth,Ink);
            M.Quad(F-Depth,F+Depth,G+Depth,G-Depth,J%3?T.Face:T.Paint);
            M.Quad(C-Depth,C+Depth,F+Depth,F-Depth,Ink);
            M.Quad(E-Depth,G-Depth,G+Depth,E+Depth,T.Rock);
            for(int S:{-1,1})
            {
                const V Offset=Depth*S;
                auto Panel=[&](V I,V K,V L,V Q,uint32 Color)
                {
                    if(S<0) M.Quad(I+Offset,K+Offset,L+Offset,Q+Offset,Color);
                    else M.Quad(Q+Offset,L+Offset,K+Offset,I+Offset,Color);
                };
                Panel(C,F,G,E,J%3?T.Rock:T.Face);
                const V Trim=Offset*.03;
                Panel(C+Trim,C+A*Width*.085+Trim,E+B*Width*.085+Trim,E+Trim,Broken?T.Light:Ink);
                Panel(F-A*Width*.18+Trim,F+Trim,G+Trim,G-B*Width*.18+Trim,T.Paint);
            }
        }
    }

    void FoundryCrane(V P,V D,double Scale)
    {
        const V N(-D.Y,D.X,0);
        auto At=[&](double A,double B,double H){return P+(D*A+N*B+Z(H))*Scale;};
        auto Girder=[&](V A,V B,float W,uint32 Color)
        {
            M.Box((A+B)*.5,V((B-A).Size()+3,W*Scale,W*Scale),Color,(B-A).Rotation());
        };
        for(int S:{-1,1})
        {
            Girder(At(S*405,0,-280),At(S*131,0,3420),181,Ink);
            Girder(At(S*417,0,-220),At(S*154,0,3350),174,T.Paint);
            Girder(At(-1110,S*150,2810),At(2180,S*150,2810),124,Ink);
            Girder(At(-1110,S*150,3050),At(2180,S*150,3050),93,T.Paint);
            M.Tube(At(0,S*116,3620),At(S>0?1930:-960,S*116,3050),19*Scale,19*Scale,Carbon,5);
            for(int J=0;J<11;J++)
            {
                const int K=J*298-1110;
                Girder(At(K,S*150,2810+(J%2)*240),At(K+298,S*150,3050-(J%2)*240),63,Steel);
            }
            for(int J=0;J<8;J++)
                Girder(At((-286+J*19)*S,0,J*340),At((265-J*19)*S,0,J*340+340),55,Steel);
            M.Tube(At(1680+S*67,0,2810),At(1680+S*67,0,1650),18*Scale,18*Scale,Ink,5);
        }
        Girder(At(0,0,3230),At(0,0,3630),363,Ink);
        Girder(At(0,0,3610),At(0,0,3670),263,Lamp);
        Girder(At(-968,0,2310),At(-968,0,2970),550,T.Rock);
        Girder(At(-968,0,2430),At(-968,0,2490),566,T.Paint);
        Girder(At(1680,0,1470),At(1680,0,1690),475,Ink);
        Girder(At(1680,0,1520),At(1680,0,1580),503,T.Light);
        for(int S:{-1,1})
        {
            Girder(At(1680+S*169,0,1530),At(1680+S*491,0,1150),128,T.Paint);
            Girder(At(1680+S*491,0,1150),At(1680+S*181,0,771),116,Ink);
        }
        M.Oval(At(1680,0,1090),V(337,319,328)*Scale,T.Face,D.Rotation(),7,4);
    }

    // The main landmark is beyond the exit and two smaller structures
    // mark the flanks, so the player can orient even from a side path.
    // Fragments on Deimos hang in orbit around the split core. The middle
    // seam continues all the way around, including its shadowed back face.
    void Fragment(V P,V Axis,double Radius)
    {
        const V D=Axis.GetSafeNormal()*Radius;
        M.Tube(P-D*1.34,P-D*.22,0,Radius*.86,T.Rock,5);
        M.Tube(P-D*.22,P+D*.18,Radius*.86,Radius,T.Face,5);
        M.Tube(P+D*.18,P+D*.26,Radius,Radius*.96,T.Light,5);
        M.Tube(P+D*.26,P+D*.61,Radius*.96,Radius*.62,T.Rock,5);
        M.Tube(P+D*.61,P+D*1.7,Radius*.62,0,T.Face,5);
    }

    // Soft reeds give the still, dark tidal flats a line of gold and green.
    void BladderReed(V P,V D,double Scale)
    {
        for(int J=-2;J<=2;++J)
        {
            const V N=V(-D.Y,D.X,0)*(J%2?.21:-.21);
            const V Root=P+D*(Scale*J*.17);
            const V Stem=Root+(D*(J*.18)+N+Z(1.3-.19*FMath::Abs(J)))*Scale;
            const V Tip=Stem+(D*(J*.16)-N+Z(.31))*Scale;
            M.Tube(Root-Z(Scale*.18),Stem,Scale*.114,Scale*.061,0x253d37,5);
            M.Tube(Stem,Tip,Scale*.064,Scale*.044,0x75a951,5);
            M.Oval(Tip,V(.133,.133,.134)*Scale,J%2?T.Light:T.Paint,FRotator::ZeroRotator,6,4);
            M.Tube(Tip+Z(.063*Scale),Tip+Z(.23*Scale),.141*Scale,0,0xffb443,5);
        }
    }

    // Small silhouettes echo the destination landmark at wall and roof
    // scale. These are all outside play or above inaccessible roof decks.
    void ShoreProp(V P,V D,double Radius,int Index)
    {
        if(World==6)
        {
            M.Tube(P-Z(.17*Radius),P+Z(.27*Radius),Radius,Radius*.65,T.Rock,6);
            M.Tube(P+Z(.27*Radius),P+Z(.34*Radius),Radius*.64,Radius*.46,T.Light,6);
            Fragment(P+Z(Radius*1.46),Z(1)+D*(Index%2?.4:-.4),Radius*.51);
            if(Index%3==0) Fragment(P+Z(Radius*2.14)+D*(Radius*.7),Z(1)-D*.63,Radius*.211);
        }
        else if(World==7)
        {
            for(int J=-1;J<=1;++J)
            {
                const double H=Radius*Rand(.69,2.48);
                const V Base=P+D*(J*.57*Radius)-Z(.12*Radius);
                const V Top=Base+Z(H);
                M.Tube(Base,Top,Radius*.36,Radius*.29,T.Rock,6);
                M.Tube(Top,Top+Z(Radius*.11),Radius*.29,Radius*.282,T.Paint,6);
                M.Tube(Top+Z(Radius*.11),Top+Z(Radius*.31),Radius*.282,Radius*.246,T.Face,6);
                M.Tube(Top+Z(Radius*.31),Top+Z(Radius*.32),Radius*.175,Radius*.175,T.Light,6);
            }
        }
        else if(World==8)
        {
            // Vessels and feeder pipes among the shallow tidal beds.
            if(Index%3==0)
            {
                const V Top=P+Z(Radius*1.15);
                M.Tube(P,Top,Radius*.84,Radius*.84,T.Face,12);
                M.Oval(Top,V(.83,.83,.54)*Radius,0xdc8236,FRotator::ZeroRotator,12,6);
                M.Tube(Top,Top+Z(.085*Radius),Radius*.88,Radius*.88,Ink,12);
                M.Tube(P+Z(.52*Radius),P+Z(.61*Radius),Radius*.861,Radius*.861,T.Light,12);
                M.Tube(Top,Top+Z(.83*Radius),Radius*.17,Radius*.17,Ink,8);
            }
            else BladderReed(P,D,Radius);
        }
        else
        {
            // Turbine vanes and copper windings.
            const V Head=P+Z(Radius*1.44);
            M.Tube(P-Z(Radius*.2),Head,Radius*.41,Radius*.14,Steel,7);
            for(int J=0;J<3;++J)
            {
                const V Rim=Head-Z(Radius*(J*.19+.094));
                M.Tube(Rim,Rim+Z(Radius*.091),Radius*.32,Radius*.32,J==1?T.Light:T.Paint,9);
            }
            for(int S:{-1,1})
            {
                const V Tip=Head+D*(Radius*.78*S)+Z(Radius*.67);
                M.Tube(Head,Tip,Radius*.19,Radius*.094,T.Face,4);
                M.Tube(Tip,Tip+Z(Radius*.29),Radius*.10,Radius*.03,T.Light,5);
            }
        }
    }

    // The crater spills into a ring of black basalt. Ejecta trace tapered
    // ballistic arcs overhead, with the brightest lava at the throat.
    void Caldera(V P,double Scale)
    {
        const V Mouth=P+Z(Scale*1720);
        M.Tube(P-Z(1020),Mouth,2570*Scale,714*Scale,T.Rock,11);
        M.Tube(Mouth-Z(206*Scale),Mouth,912*Scale,761*Scale,0xf4621e,11);
        M.Tube(Mouth-Z(61*Scale),Mouth+Z(126*Scale),828*Scale,727*Scale,T.Face,11);
        M.Tube(Mouth+Z(126*Scale),Mouth+Z(146*Scale),731*Scale,702*Scale,T.Light,11);
        for(int K=0;K<11;K++)
        {
            V D=Rad(K*UE_TWO_PI/11);
            V Vein=Mouth+D*827*Scale;
            const double High=Rand(640,2430),Range=Rand(970,2090);
            for(int I=1;I<=7;++I)
            {
                const V E=Mouth+(D*(815+149*I)+V(-D.Y,D.X,0)*Rand(-108,108)-Z(I*194))*Scale;
                M.Tube(Vein,E,Scale*(62-5*I),Scale*(58-5*I),I%3?0xff5e13:T.Light,5);
                Vein=E;
            }
            auto Arc=[&](double U)
            {
                return Mouth+(D*(Range*U)+Z(142+4*High*U*(1-U)))*Scale;
            };
            for(int J=0;J<11;J++)
            {
                if(J>5 && J%3==1) continue;
                M.Tube(Arc(J/11.),Arc((J+1)/11.),(41-J*3)*Scale,(38-J*3)*Scale,J<6?T.Light:0xe15222,4);
            }
            M.Oval(Arc(.42),V(61,61,88)*Scale,0xffffdf6b,FRotator::ZeroRotator,5,3);
            if(K%2==0)
                M.Oval(Mouth+(D*651+Z(Rand(117,623)))*Scale,V(517,419,417)*Scale,0x833139,FRotator::ZeroRotator,8,5);
        }
    }

    void ShoreLandmark(V P,V D,double Scale)
    {
        const V Out=(D^Z(1)).GetSafeNormal();
        if(World==6)
        {
            const V Core=P+Z(2640*Scale);
            M.Oval(Core,V(578)*Scale,T.Light,FRotator::ZeroRotator,14,8);
            M.Oval(Core-Out*Scale*116,V(556)*Scale,0x170f28,FRotator::ZeroRotator,14,8);
            for(int J=0;J<18;J++)
            {
                const double A=J*UE_TWO_PI/18;
                const V Axis=D*FMath::Cos(A)+Z(FMath::Sin(A));
                const V Chunk=Core+(Axis*Rand(1150,1620)+Out*Rand(-401,389))*Scale;
                Fragment(Chunk,Axis+D*.19,Scale*Rand(125,307));
                for(int K=0;K<4;K++)
                {
                    const double U=A+K*.08;
                    const V Stone=Core+Scale*((D*FMath::Cos(U)+Z(FMath::Sin(U)))*Rand(783,938)+Out*Rand(-50,42));
                    M.Oval(Stone,V(Rand(24,71))*Scale,K==0?T.Light:T.Face,FRotator::ZeroRotator,5,3);
                }
            }
        }
        else if(World==7) Caldera(P+Out*(1600*Scale),Scale);
        else if(World==8)
        {
            // Tide collectors rise above a lagoon on raked, braced stilts.
            const V DeckP=P+Z(1740*Scale);
            M.Tube(DeckP-Z(216*Scale),DeckP,1180*Scale,1280*Scale,T.Rock,12);
            M.Tube(DeckP,DeckP+Z(58*Scale),1280*Scale,1280*Scale,T.Paint,12);
            for(int I=0;I<6;I++)
            {
                const V North=Rad(I*UE_TWO_PI/6);
                const V Foot=P+North*(1370*Scale)-Z(370);
                const V Top=DeckP+North*(930*Scale);
                M.Tube(Foot,Top,Scale*132,Scale*88,T.Face,7);
                M.Tube(Foot,Top+V(-North.Y,North.X,0)*(805*Scale),39*Scale,39*Scale,T.Paint,5);
                for(int K=0;K<3;K++)
                {
                    const V RingP=FMath::Lerp(Foot,Top,.68+.075*K);
                    M.Tube(RingP,RingP+Z(43*Scale),142*Scale,142*Scale,K==2?T.Light:T.Paint,8);
                }
            }
            ShoreProp(DeckP+Z(58*Scale),D,1030*Scale,0);
            BladderReed(P+D*1910*Scale,D,1230*Scale);
        }
        else
        {
            // Grounding towers intercept the forks in the storm ceiling.
            const V Head=P+Z(2360*Scale);
            M.Tube(P-Z(860),Head,893*Scale,327*Scale,T.Face,8);
            for(int J=0;J<5;J++)
            {
                const V Coil=Head-Z((458-J*96)*Scale);
                M.Tube(Coil,Coil+Z(57*Scale),566*Scale,566*Scale,J%2?T.Light:T.Paint,10);
            }
            for(int Sign:{-1,1})
            {
                V Tip=Head+D*(Sign*964*Scale)+Z(925*Scale);
                M.Tube(Head,Tip,282*Scale,121*Scale,T.Paint,5);
                M.Tube(Tip,Tip+Z(307*Scale),131*Scale,13*Scale,T.Light,6);
                V A=Tip+Z(307*Scale);
                for(int I=1;I<=11;I++)
                {
                    V B=A+(D*Rand(-391,433)+Z(Rand(212,459)))*Scale;
                    M.Tube(A,B,18*Scale,13*Scale,T.Light,4);
                    if(I%3==2) M.Tube(A,A+(D*(Sign*423)+Z(334))*Scale,11*Scale,1,White,4);
                    A=B;
                }
            }
        }
    }

    void Landmarks()
    {
        Weather();
        for(int SiteIndex=0;SiteIndex<3;SiteIndex++)
        {
            const int S=SiteIndex==1?-1:1;
            const V D=SiteIndex==0?V(0,1,0):V(S,0,0);
            const V P=SiteIndex==0?V(X+1540,World==2||World==4?-1200:1260,0):V(-1220*S,S*(Y+1650),0);
            const double Scale=SiteIndex==0?1.:Rand(.52,.79);
            if(World>=6)
            {
                ShoreLandmark(P,SiteIndex==0?D:-D,Scale);
                continue;
            }
            switch(World)
            {
            case 0:
            {
                // Giant copperwood growing above the cut bank.
                V Top=P+Z(1420*Scale);
                M.Tube(P-Z(1100),Top,1190*Scale,707*Scale,T.Rock,8);
                M.Tube(Top-Z(214*Scale),Top,868*Scale,731*Scale,T.Face,8);
                M.Tube(Top,Top+Z(79*Scale),758*Scale,681*Scale,0xb8bf3a,8);
                SunTree(Top,Scale*2670);
                for(int J=0;J<9;J++)
                {
                    V A=Top+D*((J-4)*139*Scale)+V(-552*Scale,0,0);
                    V B=A-Z(Rand(385,1121)*Scale)+D*Rand(-172,172);
                    M.Tube(A,B,42*Scale,5*Scale,0x52944a,5);
                }
                break;
            }
            case 1:
                Receiver(P,Scale*3860,SiteIndex==0?2.42f:-S*1.14f);
                Receiver(P-D*2110,Scale*1940,SiteIndex==0?3.66f:-S*1.8f);
                break;
            case 2:
            {
                // Sandstone bridge with jagged, wind-carved pillars.
                V Spring=P+Z(1260*Scale);
                Halo(Spring,D,1460*Scale,550*Scale,0,UE_PI,15,false);
                for(int K:{-1,1})
                {
                    V A=P+D*(1720*Scale*K);
                    M.Tube(A-Z(1180),A+Z(1650*Scale),856*Scale,445*Scale,T.Face,7);
                    M.Tube(A+Z(1310*Scale),A+Z(1530*Scale),533*Scale,487*Scale,0xe06a33,7);
                    M.Tube(A+Z(1530*Scale),A+Z(1680*Scale),516*Scale,485*Scale,T.Dust,7);
                    M.Tube(A+Z(1630*Scale),A+Z(2050*Scale),201*Scale,129*Scale,T.Rock,5);
                }
                break;
            }
            case 3:
            {
                // A blue, serrated comb grows around a glacial split.
                for(int K=-4;K<=4;K++)
                {
                    if(!K) continue;
                    V Foot=P+D*(K*425*Scale)-Z(480);
                    V Tip=Foot+Z((4870-675*FMath::Abs(K))*Scale)+D*(FMath::Sign(K)*758*Scale);
                    V Neck=FMath::Lerp(Foot,Tip,.74);
                    M.Tube(Foot,Neck,690*Scale,260*Scale,K%2?T.Face:T.Rock,5);
                    M.Tube(Neck,Tip,261*Scale,7*Scale,K%2?0x6fdaca:T.Paint,5);
                    V Ridge=Neck+V(-260,0,0)*Scale;
                    M.Tri(Ridge,Tip,Ridge+D*(167*Scale),T.Light);
                }
                break;
            }
            case 4:
                FoundryCrane(P,D,Scale);
                break;
            case 5:
            {
                // Two fragments of a colossal, tilted astrolabe.
                V Center=P+Z(2340*Scale);
                Halo(Center,D,1510*Scale,267*Scale,.34f,UE_TWO_PI,33,true);
                Halo(Center,D.RotateAngleAxis(40,Z(1)),1090*Scale,110*Scale,-.82f,UE_TWO_PI,31,true);
                for(int K:{-1,1})
                {
                    M.Tube(Center,Center+Z(753*Scale*K),296*Scale,4,T.Paint,5);
                    M.Tube(Center,Center+Z(149*Scale*K),307*Scale,249*Scale,T.Light,5);
                    Obelisk(P+D*1860*Scale*K,2415*Scale);
                }
                break;
            }
            }
        }
    }

    void Skyline()
    {
        Above();
        if(World>=0) Landmarks();
        // Long rooms can extend into the near silhouettes of the old
        // circular skyline. Keep each feature outside the rectangle by
        // its own radius, including along oblique lines at the corners.
        auto Beyond=[&](V Direction,float Clearance)
        {
            return FMath::Min((X+Clearance)/FMath::Max(.001f,FMath::Abs(float(Direction.X))),
                              (Y+Clearance)/FMath::Max(.001f,FMath::Abs(float(Direction.Y))));
        };
        if(World>=6)
        {
            // Separate the far silhouette from the playable edge. In the
            // landing view leave a clear saddle either side of the landmark.
            for(int I=0;I<66;++I)
            {
                const V D=Rad((I+.5f)*UE_TWO_PI/66);
                const float W=Rand(490,1530);
                const V Q=D*(Beyond(D,W+663)+Rand(260,2490))-Z(1240);
                const double H=Rand(1820,4530)*(D.X>.75?.53:1.);
                const uint32 C=Mix(T.Face,T.Rock,R.FRand());
                if(World==6)
                {
                    M.Tube(Q,Q+Z(H*.72),W,W*.17,C,5);
                    Fragment(Q+Z(H+Rand(181,930)),D*Rand(-.41,.41)+Z(1),Rand(126,364));
                }
                if(World==7)
                {
                    M.Tube(Q,Q+Z(H*.78),W,W*.39,C,6);
                    M.Tube(Q+Z(H*.78),Q+Z(H*.80),W*.39,W*.37,T.Paint,6);
                    M.Tube(Q+Z(H*.80),Q+Z(H*.89),W*.37,W*.24,T.Face,6);
                }
                if(World==8)
                {
                    if(I%3) M.Oval(Q,V(W*1.42,W,H*.67),C,FRotator::ZeroRotator,8,4);
                    else BladderReed(Q+Z(935),V(-D.Y,D.X,0),H*.39);
                }
                if(World==9)
                {
                    // Two cloud decks, one seen beneath the hanging grid.
                    M.Oval(Q+Z(754),V(W*1.28,W,627),C,FRotator::ZeroRotator,8,4);
                    M.Oval(Q+Z(5540+H*.26),V(W*2,W*2,H*.36),I%3?T.Face:0x406ea5,FRotator::ZeroRotator,8,4);
                }
            }
            if(World==8)
            {
                // A continuous reflecting basin below the rim, with little
                // broken ribbons of the orange horizon reflected beyond it.
                M.Quad(V(-12900,-12900,-85),V(12900,-12900,-85),V(12900,12900,-85),V(-12900,12900,-85),0x175753);
                for(int J=0;J<140;++J)
                {
                    const V D=Rad(Rand(0,UE_TWO_PI)),N(-D.Y,D.X,0);
                    const V Q=D*(Beyond(D,733)+Rand(0,2850))-Z(82);
                    M.Tri(Q-N*Rand(90,451),Q+N*Rand(50,587),Q-D*Rand(5,22),J%3?0x648c78:T.Paint);
                }
            }
            return;
        }
        if(World==-1 || World==4)
        {
            for(int I=0;I<(World==4?66:94);I++)
            {
                V Q=Rad(Rand(0,2*UE_PI))*Rand(4900,9800)+Z(Rand(-840,4020));
                const float H=Rand(50,330);
                if(World==4)
                {
                    const V Direction=Q.GetSafeNormal2D();
                    const double Outside=Beyond(Direction,H*1.68f+82.f);
                    if(Q.Size2D()<Outside) Q=Direction*Outside+Z(Q.Z);
                    M.Oval(Q,V(H*1.26,H,H*.77),T.Face,FRotator(Rand(0,90),Rand(0,90),0),6,4);
                    M.Oval(Q+V(-H*.54,H*.7,-H*.36),V(H*.67,H*.76,H*.5),T.Rock,FRotator::ZeroRotator,6,3);
                }
                else if(I<16 && FMath::Abs(Q.Y)>2600)
                {
                    M.Box(Q,V(460,H*2,160),Carbon);
                    M.Box(Q+Z(78),V(560,155,78),Ivory);
                    M.Box(Q+V(-231,0,8),V(10,H*1.54,20),Cyan);
                    Antenna(Q,H*1.65);
                }
            }
            if(World<0) return;
        }
        // Two layers of terrain. Keep a low saddle behind the destination.
        for(int I=0;I<85;I++)
        {
            float Angle=I*2*UE_PI/85;
            V D=Rad(Angle);
            float Distance=Rand(6750,9030);
            float H=Rand(1450,4370);
            if(D.X>.72) H*=.59f;
            if(World==4) H*=.42f;
            float W=Rand(910,2070);
            V Q=D*FMath::Max(Distance,Beyond(D,W+60))-Z(1370);
            uint32 C=Mix(T.Face,T.Rock,R.FRand());
            if(World==2)
            {
                M.Tube(Q,Q+Z(H*.8),W*.91,W*.61,C,7);
                M.Tube(Q+Z(H*.8),Q+Z(H*.85),W*.62,W*.6,T.Soil,7);
                M.Tube(Q+Z(H*.85),Q+Z(H),W*.6,W*.53,T.Face,7);
            }
            else
            {
                V A=Q+Z(H);
                M.Tube(Q,A,W,48,C,6);
                if((World==0 && H>3000) || World==3)
                    M.Tube(Q+Z(H*.764),A+Z(36),W*.247+44,38,0xdce5dd,6);
            }
        }
        for(int I=0;I<32;I++)
        {
            V D=Rad((I+.5f)*2*UE_PI/32);
            V P=D*Beyond(D,Rand(635,1360));
            float H=Rand(530,1430);
            if(D.X>.8f) H*=.5f;
            if(World==0)
            {
                Pine(P,H);
                Pine(P+V(177,-127,0),H*.68);
            }
            else if(World==3) Crystal(P,H,Rand(99,286));
            else if(World==5){if(I%2==0) Obelisk(P,H*1.41);}
            else if(I%5==2) Gantry(P,H);
        }
    }

    void Boundary(V C,V D,float Length)
    {
        V N(-D.Y,D.X,0); // points into the playable space
        const FRotator Turn=D.Rotation();
        auto Panel=[&](V P,V Size,uint32 Color){M.Box(P,Size,Color,Turn);};
        Panel(C-N*30+Z(41),V(Length+26,60,82),Carbon);
        Panel(C-N*25+Z(85),V(Length+33,49,12),T.Paint);
        Panel(C+Z(30),V(Length,4,12),Ink);
        int Count=FMath::RoundToInt(Length/504);
        const float W=Length/Count;
        for(int I=0;I<Count;I++)
        {
            V P=C+D*((I+.5)*W-.5*Length);
            Panel(P+N*2+Z(59),V(W-12,7,18),Steel);
            for(int K=0;K<3;++K)
                Panel(P+D*(K*18-W*.41)+N*6+Z(59),V(9,3,15),K==0?T.Light:Ink);
            V Q=P-D*(W*.5)-N*18;
            Panel(Q+Z(72),V(29,46,144),Ink);
            Panel(Q+Z(135),V(23,49,10),T.Light);
            Panel(P-N*18+Z(114),V(W,8,8),Steel);
            if(World<0) continue;

            if(I%3==1)
            {
                float H=Rand(220,445);
                Panel(Q+Z(H*.5),V(40,44,H),Steel);
                Panel(Q+Z(H-.5),V(46,51,29),Ink);
                for(int K=0;K<3;K++)
                    Panel(Q+Z(H-37-12*K),V(42,49,7),K?T.Paint:T.Light);
                if(I%2) Antenna(Q+Z(H),120);
            }
            V R0=P-N*397-Z(115);
            M.Oval(R0,V(322,311,Rand(213,447)),T.Rock,Turn,7,4);
            if(World==0)
            {
                Pine(P-N*257,Rand(321,801));
                for(int K=0;K<4;K++)
                    Sprig(P-N*58+D*Rand(-W*.5,W*.5)+Z(71),Rand(41,127));
            }
            if(World==3)
                for(int K=0;K<3;K++)
                    Crystal(P-N*209+D*Rand(-140,140),Rand(166,466),Rand(36,94));
            if(World==2 || World==1 || World==5)
                M.Oval(P-N*189,V(190,160,Rand(97,274)),T.Face,Turn,6,3);
        }
    }


    // Barrier ribs and replaceable faceplates run along the long axis of
    // the collision box. The short ends carry the same colour and vent key.
    void Relay(V P,V Size,int Mark)
    {
        const double H=Size.Z;
        Slab(P,Size*V(1,1,.97),Ink,Steel,.14);
        Slab(P+Z(H*.95),Size*V(1,1,.05),Steel,Carbon,.16,.94f);
        for(int Side=0;Side<4;Side++)
        {
            V N=Rad(Side*.5*UE_PI),D(-N.Y,N.X,0);
            const double W=Side%2?Size.X:Size.Y;
            const double Deep=Side%2?Size.Y:Size.X;
            const int Count=FMath::Max(1,FMath::RoundToInt(W/188.));
            const double Step=(W-FMath::Min(W,Deep)*.16)/Count;
            V Origin=P+N*(Deep*.5);
            auto Panel=[&](V A,V Extent,uint32 Color){M.Box(A,Extent,Color,N.Rotation());};
            for(int I=0;I<Count;++I)
            {
                V C=Origin+D*((I+.5-Count*.5)*Step);
                uint32 Color=(I+Mark)%3==1?T.Paint:Steel;
                Panel(C+Z(H*.484),V(5,Step-8,H*.75),Color);
                Panel(C+Z(H*.872),V(8,Step-2,H*.055),Carbon);
                Panel(C+N*4+Z(H*.23),V(6,Step*.87,H*.13),Carbon);
                if(H>170)
                {
                    for(int K=0;K<5;K++)
                        Panel(C+N*3+D*(Step*.062*(K-2))+Z(H*.71),V(3,Step*.041,19),Ink);
                    Panel(C+N*3+Z(H*.596),V(3,Step*.27,4),I==0?T.Light:Ink);
                    Panel(C+N*4+Z(H*.409),V(4,Step*.88,H*.11),Mix(Color,Ink,.3f));
                }
                else Panel(C+N*3+Z(H*.63),V(3,Step*.73,5),I==0?T.Light:Carbon);
                for(int S:{-1,1})
                {
                    V Q=C+N*5+D*(Step*.409*S);
                    Panel(Q+Z(H*.5),V(8,9,H*.85),Ink);
                    Panel(Q+N*2+Z(H*.5),V(7,7,H*.45),Carbon);
                    Panel(Q+N*2+Z(H*.13),V(8,10,7),Amber);
                }
            }
        }
        if(World==0)
        {
            for(int J=0;J<7;J++)
                Sprig(P+V(Size.X*Rand(-.4,.4),Size.Y*Rand(-.4,.4),H-2),Rand(6,H>166?37:12));
        }
    }

    // Broken escarpments. Each perimeter vertex keeps its horizontal
    // position through the strata, but the shelves drift and split in Z.
    void Strata(const FVMLevel& L,V P,V Size)
    {
        const double H=Size.Z;
        const bool Frost=World==3;
        const bool Moss=World==0;
        const double Bevel=FMath::Min(22.,.078*FMath::Min(Size.X,Size.Y));
        // Sandstone beds are long and shallow. The steeper slate and
        // glacial seams are split by short, irregular joints. Keep the
        // green surface on the upward-facing cap, never the cliff face.
        const int Bands=FMath::Clamp(FMath::RoundToInt(H/(World==2?119.:213.)),2,8);
        const uint32 Cap=Frost?0xc5f6ff:Moss?0x869954:T.Dust;
        const uint32 Seam=Frost?0x73ccea:Moss?0xa98368:World==2?0xff9e48:T.Face;
        const float Fall=Rand(-.38,.38);
        TArray<V> Rim;
        for(int J=0;J<4;J++)
        {
            V N=Rad(J*UE_PI*.5),D(-N.Y,N.X,0);
            const double W=J%2?Size.X:Size.Y,Depth=J%2?Size.Y:Size.X;
            int Steps=FMath::Clamp(int(W/(World==2?281:146)),2,16);
            for(int I=0;I<=Steps;++I)
            {
                double T0=double(I)/Steps;
                if(I>0 && I<Steps) T0+=Rand(-.28,.28)/Steps;
                V Q=N*(Depth*.5)+D*((W-2*Bevel)*(T0-.5));
                Rim.Add(Q-N*Rand(-3,5));
            }
        }
        TArray<V> Previous,Current;
        Previous.Reserve(Rim.Num()); Current.Reserve(Rim.Num());
        for(int B=0;B<=Bands;B++)
        {
            for(int I=0;I<Rim.Num();I++)
            {
                const double T0=B==0?0:B==Bands?1:(B+Rand(-.17,.17)+Fall*FMath::Sin(I*.43+.16*B))/Bands;
                const V Q=Rim[I];
                double Inset=B==Bands?Rand(0,6):B==0?0:Rand(-10,8);
                Current.Add(P+Q-Q.GetSafeNormal()*Inset+Z(H*T0));
            }
            for(int I=0;I<Rim.Num();I++)
            {
                int J=(I+1)%Rim.Num();
                if(B>0)
                {
                    const float Tone=.14f+.53f*float(B)/Bands+.16f*FMath::Sin(I*.74f)+.11f*FMath::Cos((B+I)*.82f);
                    const uint32 Base=Mix(T.Rock,T.Face,FMath::Clamp(Tone,.06f,1.f));
                    uint32 C=Mix(Base,Seam,Rand(.01,.17));
                    const V U=Previous[J]-Previous[I],W=Current[I]-Previous[I];
                    const V Lift=(U^W).GetSafeNormal()*.6;
                    const V Origin=Previous[I]+Lift;
                    M.Tri(Previous[I],Previous[J],Current[I],C);
                    M.Tri(Current[I],Previous[J],Current[J],Mix(C,T.Rock,Rand(.11,.44)));
                    // Ink tracks the actual broken edges, not planes hovering
                    // in front of the rock. Every mark stays on its triangle.
                    const uint32 Stain=Mix(C,0x0c0921,Frost?.69f:.82f);
                    if((B+I)%4)
                        M.Tri(Origin,Origin+U*.96,Origin+W*(B%2?.085:.026),Stain);
                    if((I+3*B)%4==0)
                    {
                        M.Tri(Origin,Origin+U*.067,Origin+W*.89,Frost?0x80eefb:Stain);
                        for(int K=0;K<3;K++)
                        {
                            const V Tip=Origin+U*.07+W*(.15+K*.079);
                            M.Tri(Tip,Tip+U*(.39-K*.086)+W*.11,Tip+W*.032,Stain);
                        }
                    }
                    if((B*3+I)%5==1)
                    {
                        V Corner=Current[J];
                        V Left=Current[I]-Corner,Down=Previous[J]-Corner;
                        Corner+=(Left^Down).GetSafeNormal()*.72;
                        M.Tri(Corner,Corner+Left*.93,Corner+Down*.071,Frost?Ivory:Mix(Seam,C,.33f));
                        M.Tri(Corner+Down*.14,Corner+Down*.116+Left*.54,Corner+Down*.2,Stain);
                    }
                    if(B%3==2 && I%3==1)
                    {
                        V D=Current[J]-Current[I];
                        V N=V(D.Y,-D.X,0).GetSafeNormal()*6;
                        V A=Current[I]+N,E=Current[J]+N;
                        M.Quad(A-Z(4),E-Z(9),E,A,Frost?Ivory:Mix(C,Seam,.41f));
                    }
                }
                if(B==Bands)
                {
                    M.Tri(Current[I],Current[J],P+Z(H),Mix(Cap,T.Face,Rand(.01,.18)));
                    if(Moss && H>183 && I%4==1)
                    {
                        V Edge=(Current[J]-Current[I]).GetSafeNormal();
                        V Normal(Edge.Y,-Edge.X,0);
                        V Vines=Current[I]+Normal*15;
                        M.Tube(Current[I]-Z(3),Vines,6,3,0x4a6a2a,5);
                        Ivy(Vines,Normal,Edge,Rand(63,174));
                    }
                }
            }
            Swap(Current,Previous);
            Current.Reset();
        }
        int Count=FMath::Min(24,int((Size.X+Size.Y)/57));
        for(int J=0;J<Count;J++)
        {
            V N=Rad((J%4)*UE_PI*.5);
            V D(-N.Y,N.X,0);
            V Q=P+Size*(N*.5+D*Rand(-.43,.43));
            Q.Z=L.Floor(Q)-3;
            float W=Rand(12,29);
            M.Oval(Q,V(W,W*.8,W*Rand(.58,1.33)),J%2?T.Rock:T.Face,FRotator::ZeroRotator,6,3);
            if(Moss) Sprig(Q+N*14,Rand(18,47));
            if(Frost) Crystal(Q-N*6,Rand(.13,.32)*FMath::Min(H,206.),W*.61f);
        }
        if(H>490 && Size.Z+P.Z-Relief(L,FBox(P-Size*.5,P+Size*.5)).Y>460)
        {
            if(Moss) for(int J=0;J<11;J++)
                Sprig(P+V(Size.X*Rand(-.4,.4),Size.Y*Rand(-.4,.4),H-2),Rand(18,68));
            if(Frost) for(int J=0;J<6;J++)
                Crystal(P+V(Size.X*Rand(-.31,.31),Size.Y*Rand(-.31,.31),H-22),Rand(43,137),Rand(14,33));
        }
    }

    // Braced coolant banks break up industrial combat lanes. Their yellow
    // fins are visible from the flanks through the dark outer structure.
    void Bank(V P,V Size)
    {
        const bool Flip=Size.X<Size.Y;
        V D=Flip?V(0,1,0):V(1,0,0),N(-D.Y,D.X,0);
        const float W=FMath::Max(Size.X,Size.Y),L=FMath::Min(Size.X,Size.Y),H=Size.Z;
        int Count=FMath::Clamp(int(W/L+.65f),1,5);
        float Step=W/Count,Radius=FMath::Min(L,Step)*.425f;
        Slab(P,V(Size.X,Size.Y,H*.14),Ink,Steel,.21);
        Slab(P+Z(H*.87),V(Size.X,Size.Y,H*.13),Steel,Carbon,.22,.92);
        M.Box(P+Z(H*.5),V(W-29,L*.76,H*.78),Carbon,D.Rotation());
        for(int I=0;I<Count;++I)
        {
            V Q=P+D*((I+.5-Count*.5)*Step);
            M.Tube(Q+Z(H*.135),Q+Z(H*.89),Radius,Radius,T.Paint,12);
            for(float Height:{.18f,.77f})
            {
                V A=Q+Z(H*Height);
                M.Tube(A,A+Z(H*.065),Radius+6,Radius+6,Ink,12);
                M.Tube(A+Z(H*.01),A+Z(H*.044),Radius+7,Radius+7,T.Light,12);
            }
        }
        for(int S:{-1,1})
        {
            V Face=P+N*(S*L*.47);
            M.Box(Face+Z(H*.32),V(W-16,11,19),Steel,D.Rotation());
            for(int J=0;J<=Count;J++)
            {
                V Q=Face+D*((W-28)*(double(J)/Count-.5));
                M.Box(Q+Z(H*.5),V(19,12,H*.88),Ink,D.Rotation());
                M.Box(Q+Z(H*.5),V(13,15,H*.7),Steel,D.Rotation());
                if(J<Count) M.Tube(Q+Z(H*.27),Q+Z(H*.74)+D*(Step-18),7,7,Carbon,5);
            }
            for(int K:{-1,1})
            {
                V Q=P+D*((W*.5-16)*S)+N*(L*.34*K);
                M.Tube(Q+Z(4),Q+Z(H-4),16,16,Ink,6);
                M.Tube(Q+Z(H*.59),Q+Z(H*.74),17,17,Amber,6);
            }
        }
    }

    // Large, squared-off footprints are inhabited structures. Each bay has
    // a load-bearing frame and a recessed layer drawn in the plane of its
    // wall. Only the pilasters and eaves need to project into the room.
    struct FFacade
    {
        FVMesh& Mesh;
        V Center,Normal,Right;
        double Width,Height;

        V At(double U,double H,double Out) const
        {
            return Center+Right*(U*Width)+Z(H*Height)+Normal*Out;
        }
        void Fill(double A,double Bottom,double B,double Top,double Out,uint32 Color) const
        {
            Mesh.Quad(At(A,Bottom,Out),At(B,Bottom,Out),At(B,Top,Out),At(A,Top,Out),Color);
        }
        void Slope(double A,double Low,double B,double High,double Thickness,double Out,uint32 Color) const
        {
            const V Start=At(A,Low,Out),End=At(B,High,Out);
            const V Raise=Z(Thickness*Height);
            Mesh.Quad(Start,End,End+Raise,Start+Raise,Color);
        }
        void Frame(double U,double Bottom,double Top,double Radius,double Depth,uint32 Color) const
        {
            Mesh.Box(At(U,(Bottom+Top)*.5,Depth*.5-.4),V(Depth,2*Radius*Width,(Top-Bottom)*Height),Color,Normal.Rotation());
        }
        void Lancet(double Radius,double Bottom,double Crown,double Tip,double Out,uint32 Color) const
        {
            Fill(-Radius,Bottom,Radius,Crown,Out,Color);
            Mesh.Tri(At(-Radius,Crown,Out),At(Radius,Crown,Out),At(0,Tip,Out),Color);
        }
    };

    void Ivy(V Base,V N,V D,double Length)
    {
        V A=Base;
        const int Count=FMath::Clamp(int(Length/21),3,15);
        for(int J=0;J<Count;++J)
        {
            V B=A-Z(Length/Count)+D*Rand(-10,10);
            M.Quad(B-D*2,B+D*2,A+D*2,A-D*2,0x264336);
            const int Sign=J%2?1:-1;
            const double Spread=Rand(16,42)*(1.-.56*J/Count);
            const V Mid=A+D*(Spread*.63*Sign)+N*7;
            const V Tip=A+D*(Spread*Sign)-Z(34);
            const V Top=Mid+Z(5),Bottom=Mid-Z(22);
            // Two-tone leaves fold along the spine.
            const uint32 Leaf=Mix(0x407746,0xe1c741,Rand(.12,.82));
            if(Sign>0){M.Tri(A,Tip,Top,Leaf);M.Tri(A,Bottom,Tip,0x306047);}
            else {M.Tri(A,Top,Tip,Leaf);M.Tri(A,Tip,Bottom,0x306047);}
            if(J%5==2)
            {
                V C=Mid+N*3-Z(17);
                M.Quad(C-D*8,C-Z(14),C+D*8,C+Z(9),0xff6432);
            }
            A=B;
        }
    }

    void BuildingBay(const FFacade& F,int Index)
    {
        constexpr uint32 Frame[]={0x48283a,0x313253,0x562334,0x0e385b,0x311c32,0x250f32};
        constexpr uint32 Skin[]={0xb2734b,0xc3c6db,0xd66536,0xd4edfa,0x485066,0x753c62};
        const uint32 Dark=World>=6?T.Rock:Frame[World],Trim=World>=6?T.Face:Skin[World];
        constexpr uint32 Black=0x101529;
        const bool Special=Index%3==1;
        F.Fill(-.47,.05,.47,.9,1,Dark);
        F.Fill(-.455,.08,.455,.885,2,Trim);
        if(World==6)
        {
            // Hover clamps cradle a luminous shard inside each stabilizer.
            F.Fill(-.355,.135,.355,.82,3,Black);
            for(int Sign:{-1,1})
            {
                const double Base=.478+Sign*.34;
                F.Fill(-.289,Base-.02,.289,Base+.02,4,T.Paint);
                F.Slope(-.28,Base,0,Base-Sign*.125,.024,5,T.Paint);
                F.Slope(0,Base-Sign*.125,.28,Base,.024,5,T.Paint);
                F.Fill(.392*Sign-.008,.18,.392*Sign+.008,.818,5,T.Light);
            }
            F.Lancet(.061,.392,.546,.631,6,Special?T.Light:0xcb60c6);
            M.Tri(F.At(-.061,.392,6),F.At(0,.29,6),F.At(.061,.392,6),Special?T.Light:T.Paint);
            F.Slope(-.061,.392,.044,.532,.031,7,0x6e3071);
        }
        else if(World==7)
        {
            // Heat exchangers. Light escapes between the fins and smoke
            // baffles of the kiln rather than covering the entire wall.
            F.Fill(-.36,.18,.36,.757,4,Black);
            for(int J=0;J<8;J++)
            {
                const double H=.191+J*.07;
                F.Fill(-.318,H,.318,H+.056,5,Special?T.Light:0xd34a22);
                F.Fill(-.34,H+.016,.34,H+.051,6,0x5f2432);
                F.Fill(-.34,H+.034,.34,H+.053,7,0xa64128);
            }
            for(int Sign:{-1,1})
            {
                F.Frame(Sign*.248,.13,.83,.029,13,Ink);
                F.Fill(Sign*.248-.018,.14,Sign*.248+.018,.819,14,T.Paint);
                F.Slope(Sign<0?-.38:0,Sign<0?.799:.747,Sign<0?0:.38,Sign<0?.747:.799,.037,15,T.Paint);
            }
        }
        else if(World==8)
        {
            // Amber boathouses with curved portholes and tide gauges.
            F.Fill(-.444,.318,.444,.793,3,0x182a30);
            F.Fill(-.444,.729,.444,.788,4,T.Paint);
            F.Fill(-.444,.326,.444,.352,4,T.Paint);
            for(int J=-1;J<=1;J++)
            {
                const V Center=F.At(J*.247,.536,5);
                const double Radius=FMath::Min(.113*F.Width,.134*F.Height);
                M.Tube(Center,Center+F.Normal*7,Radius,Radius,0xb78b56,10);
                M.Tube(Center+F.Normal*7,Center+F.Normal*8,Radius*.73,Radius*.73,Special?0x70cdaa:0x39837e,10);
                F.Fill(J*.247-.009,.377,J*.247+.009,.717,14,Ink);
            }
            for(int J=0;J<7;J++)
            {
                const double H=.388+.044*J;
                F.Fill(-.434,H,J%2?-.403:-.373,H+.009,5,T.Light);
            }
        }
        else if(World==9)
        {
            // Windbreaks around a blue turbine throat, white chevrons
            // carry its profile across the entire bank of generators.
            F.Fill(-.401,.152,.401,.788,3,0x12284c);
            for(int J=0;J<5;J++)
            {
                const double H=.204+.104*J;
                const uint32 C=Special && J==2?T.Light:J==4?T.Paint:0x438bc5;
                F.Slope(-.36,H-.023,0,H+.084,.037,5,C);
                F.Slope(0,H+.084,.36,H-.023,.037,5,C);
                F.Slope(-.36,H-.039,0,H+.068,.016,5,0x22205e);
                F.Slope(0,H+.068,.36,H-.039,.016,5,0x22205e);
            }
            for(int Sign:{-1,1})
            {
                F.Frame(Sign*.373,.13,.827,.022,12,0x9eaed6);
                F.Fill(Sign*.373-.01,.17,Sign*.373+.01,.79,13,T.Light);
            }
        }
        else if(World==0)
        {
            // Conservatory. Copper transoms, sky reflected through a
            // timber lattice, ochre masonry footing with staggered joints.
            for(int Row=0;Row<4;++Row)
            {
                const double Low=.064+Row*.091;
                const double Cut=Row%2?.16:-.12;
                F.Fill(-.45,Low,Cut-.008,Low+.084,3,Mix(0x553839,0xc18351,Rand(.15,.68)));
                F.Fill(Cut+.007,Low,.45,Low+.084,3,Mix(0x553839,0xc18351,Rand(.14,.64)));
                F.Fill(-.45,Low+.079,.45,Low+.084,4,0xe4a65e);
            }
            F.Fill(-.46,.393,.46,.89,5,Black);
            for(int I=0;I<3;++I)
            {
                const double A=-.41+.28*I,B=A+.26;
                F.Fill(A,.43,B,.859,6,Special?0x315664:0x24505c);
                F.Fill(A,.63,B,.846,7,Special?0x79bfab:0x408b8c);
                F.Slope(A,.639,B,.75,.08,8,Special?0xbae2b6:0x79c7af);
                F.Fill(A,.43,B,.45,8,0xe69847);
            }
            F.Fill(-.45,.6,.45,.628,9,Dark);
            F.Slope(-.45,.66,0,.84,.033,10,Dark);
            F.Slope(0,.84,.45,.66,.033,10,Dark);
            F.Fill(-.46,.383,.46,.414,10,0xe5994a);
            if(Special)
            {
                for(int S:{-1,1})
                    Ivy(F.At(.35*S,.91,15),F.Normal,F.Right,Rand(108,291));
            }
        }
        else if(World==1)
        {
            // Luna survey station. Alternating pressure hatches and
            // observation windows under a continuous strip of violet glass.
            F.Fill(-.445,.63,.445,.858,3,Black);
            F.Fill(-.414,.65,.414,.825,4,0x434082);
            F.Slope(-.414,.679,.414,.752,.061,5,0x999bde);
            for(int J=-1;J<=1;++J) F.Fill(.21*J-.009,.63,.21*J+.009,.84,6,Dark);
            F.Fill(-.44,.617,.44,.64,7,0x847aa6);
            F.Fill(-.42,.566,.42,.579,6,Dark);
            if(Special)
            {
                F.Fill(-.35,.105,.35,.49,3,Dark);
                F.Fill(-.31,.138,.31,.453,4,0x736794);
                for(int S:{-1,1})
                {
                    const V A=F.At(.153*S,.306,4);
                    const float Radius=float(FMath::Min(F.Width*.126,F.Height*.117));
                    M.Tube(A,A+F.Normal*7,Radius,Radius,Black,10);
                    M.Tube(A+F.Normal*7,A+F.Normal*9,Radius*.81,Radius*.79,T.Light,10);
                    M.Tube(A+F.Normal*9,A+F.Normal*11,Radius*.66,Radius*.66,Dark,10);
                }
                F.Fill(-.007,.138,.007,.462,5,Black);
            }
            else
            {
                F.Fill(-.36,.201,.36,.37,3,0x655a86);
                for(int J=0;J<6;++J)
                    F.Fill(-.34+J*.116,.219,-.241+J*.116,.354,4,Black);
                F.Fill(-.28,.412,.28,.437,4,Dark);
                F.Fill(-.26,.414,-.03,.435,5,T.Light);
            }
        }
        else if(World==2)
        {
            // Kiln buttresses with flared feet, vaulted firing chambers,
            // and small slits following a wind-scoured terracotta frieze.
            F.Lancet(.373,.1,.505,.72,3,0xffbd62);
            F.Lancet(.333,.1,.495,.672,4,Dark);
            F.Lancet(.27,.13,.467,.61,5,Black);
            F.Lancet(.244,.142,.46,.583,6,Special?0xb73c21:0x813131);
            for(int J=-2;J<=2;++J)
            {
                F.Fill(.096*J-.026,.21,.096*J+.026,.44-.053*FMath::Abs(J),7,Special?Lamp:0xf98937);
                F.Fill(.134*J-.036,.767,.134*J+.036,.838,4,Dark);
            }
            F.Slope(-.39,.49,0,.721,.022,8,0x872d2c);
            F.Slope(0,.721,.39,.49,.022,8,0x872d2c);
            F.Fill(-.39,.163,.39,.195,8,Dark);
        }
        else if(World==3)
        {
            // Cold storage ribs and insulated louvers, frost around the sill.
            F.Fill(-.37,.17,.37,.788,3,Dark);
            F.Fill(-.318,.239,.318,.748,4,Black);
            for(int J=0;J<6;++J)
            {
                const double Low=.244+J*.081;
                F.Fill(-.297,Low,.297,Low+.068,5,J%2?0x207090:0x284e83);
                F.Fill(-.297,Low,.297,Low+.011,6,Special?T.Light:0x72cfe4);
            }
            F.Slope(-.425,.282,-.04,.789,.061,7,Trim);
            F.Slope(.04,.789,.425,.282,.061,7,Trim);
            F.Fill(-.29,.096,.29,.122,4,0x007492);
            for(int J=0;J<5;++J)
            {
                V A=F.At(Rand(-.35,.35),.803,9);
                V Tip=A-Z(Rand(.032,.199)*F.Height);
                M.Tri(A-F.Right*12,Tip,A+F.Right*12,0xa6e4ee);
                M.Tri(A-F.Right*12+F.Normal,Tip+F.Normal,A+F.Normal,0xf2ffff);
            }
        }
        else if(World==4)
        {
            // Furnace and extraction vents set between braced steel bays.
            F.Fill(-.403,.193,.403,.795,3,Black);
            for(int J=0;J<8;++J)
            {
                const double Low=.218+J*.069;
                F.Fill(-.349,Low,.349,Low+.055,4,Special?0xa0351c:0x333949);
                F.Fill(-.349,Low+.033,.349,Low+.048,5,Special?Lamp:0x6c7a90);
            }
            F.Slope(-.392,.178,.392,.745,.054,6,Black);
            F.Slope(-.372,.202,.379,.751,.024,7,T.Paint);
            F.Fill(-.38,.807,.38,.86,3,Black);
            for(int J=0;J<7;++J) F.Slope(-.36+.1*J,.812,-.315+.1*J,.838,.021,5,T.Paint);
            for(int J=0;J<2;++J)
            {
                const V A=F.At(-.5,.087+J*.063,6);
                const V B=A+F.Right*F.Width;
                M.Tube(A,B,11,11,J?0xc04328:0x197fb7,6);
                M.Tube(B-F.Right*19,B,13,13,Black,6);
            }
        }
        else
        {
            // Temple lancets with leaded panes and a faceted central jewel.
            F.Lancet(.389,.094,.579,.848,3,T.Paint);
            F.Lancet(.351,.094,.563,.813,4,Dark);
            F.Lancet(.282,.138,.537,.748,5,Special?0x822459:0x552363);
            for(int J:{-1,1})
            {
                F.Slope(-.266,.362+J*.036,0,.488+J*.036,.01,6,0xc16c87);
                F.Slope(0,.488+J*.036,.266,.362+J*.036,.01,6,0xc16c87);
                F.Fill(.223*J-.009,.145,.223*J+.009,.587,7,T.Paint);
            }
            auto Jewel=[&](double Radius,double Half,double Out,uint32 Color)
            {
                M.Quad(F.At(-Radius,.459,Out),F.At(0,.459-Half,Out),F.At(Radius,.459,Out),F.At(0,.459+Half,Out),Color);
            };
            Jewel(.205,.247,8,T.Paint);
            Jewel(.171,.209,9,Black);
            Jewel(.097,.136,10,Special?T.Light:0xcc7185);
            F.Fill(-.27,.171,.27,.196,11,T.Paint);
        }
        F.Frame(-.474,.018,.926,.026,13,Black);
        F.Fill(-.491,.192,-.461,.827,14,World==5?T.Paint:Trim);
        F.Fill(-.491,.216,-.461,.32,15,T.Light);
    }

    // Build a skyline from roof equipment. Give every roof that can
    // actually be reached a solid, level parapet inset flush with its cap.
    void Crown(V P,V Size,int Index)
    {
        const bool AlongX=Size.X>Size.Y;
        const V D=AlongX?V(1,0,0):V(0,1,0);
        const V N(-D.Y,D.X,0);
        const FRotator Turn=D.Rotation();
        const double Width=FMath::Max(Size.X,Size.Y),Depth=FMath::Min(Size.X,Size.Y);
        const V Cap=P+Z(Size.Z);
        const int Units=FMath::Clamp(int(Width/693),1,4);
        const double Step=Width/Units;
        const float Radius=float(FMath::Min3(Depth*.4,Step*.423,331.));
        if(World==0)
        {
            // A ventilated copper ridge runs behind the greenhouse glass.
            const double Eave=FMath::Min(Depth*.43,437.);
            const V Peak=Cap+Z(Eave*.52);
            for(int Side:{-1,1})
            {
                V A=Cap+N*(Side*Eave);
                V U=D*Side;
                M.Quad(A+U*(Width*.5),A-U*(Width*.5),Peak-U*(Width*.5),Peak+U*(Width*.5),0x25807e);
                V Q=Cap+U*(Width*.5);
                M.Tri(Q-N*(Eave*Side),Q+N*(Eave*Side),Q+Z(Eave*.52),0x49323a);
                for(int J=0;J<=Units*4;J++)
                {
                    V Offset=U*(Width*(double(J)/(Units*4)-.5));
                    M.Tube(A+Offset,Peak+Offset,11,8,J%2?0xb88245:Ink,4);
                }
            }
            M.Box(Peak,V(Width+16,63,38),0x502c30,Turn);
            M.Box(Peak+Z(21),V(Width+20,34,9),0xeea749,Turn);
            for(int J=0;J<Units;++J)
            {
                V Base=Cap+D*((J+.5-Units*.5)*Step);
                if(Depth>910 && (J+Index)%2==0) SunTree(Base-N*(Depth*.36)-Z(12),Rand(516,879));
                else if((J+Index)%2)
                {
                    V A=Base+N*(Depth*.23);
                    M.Tube(A,A+Z(Eave*.78),42,36,0x5c3630,8);
                    M.Tube(A+Z(Eave*.77),A+Z(Eave*.85),48,45,0xc88143,8);
                }
            }
            return;
        }
        for(int J=0;J<Units;++J)
        {
            const V Q=Cap+D*((J+.5-Units*.5)*Step);
            const double H=Radius*Rand(.83,1.45);
            if(World>=6)
            {
                ShoreProp(Q,D,Radius,Index+J);
            }
            else if(World==1)
            {
                if((J+Index)%3==1 && Radius>180){Receiver(Q,Radius*1.71,Rand(-2.6,2.6));continue;}
                // Glass observatory with white meridians and a lit collar.
                M.Tube(Q,Q+Z(58),Radius,Radius*.97,Ink,12);
                M.Tube(Q+Z(32),Q+Z(42),Radius+1,Radius+1,T.Light,12);
                const V Pole=Q+Z(51);
                M.Oval(Pole,V(Radius*.93,Radius*.93,Radius*.92),0x514394,FRotator::ZeroRotator,12,8);
                for(int K=0;K<8;K++)
                {
                    const V Axis=Rad(UE_TWO_PI*K/8);
                    V A=Pole+Axis*Radius*.95;
                    for(int Lobe=1;Lobe<=4;Lobe++)
                    {
                        const double Angle=UE_HALF_PI*Lobe/4;
                        V B=Pole+(Axis*FMath::Cos(Angle)+Z(FMath::Sin(Angle)))*Radius*.95;
                        M.Tube(A,B,8,6,T.Paint,4);
                        A=B;
                    }
                }
                M.Tube(Pole+Z(Radius*.87),Pole+Z(Radius*.99),Radius*.27,Radius*.24,T.Paint,8);
            }
            else if(World==2)
            {
                // Sand-fired windcatchers rise above the crenellations.
                for(int K:{-1,1})
                {
                    V A=Q+D*(K*.24*Step);
                    double Tall=K==1?H:H*.55;
                    M.Tube(A,A+Z(Tall),Radius*.48,Radius*.37,0xab3f2a,8);
                    M.Tube(A+Z(Tall*.74),A+Z(Tall*.9),Radius*.396,Radius*.39,0x532039,8);
                    M.Tube(A+Z(Tall),A+Z(Tall+18),Radius*.46,Radius*.45,T.Paint,8);
                }
            }
            else if(World==3)
            {
                for(int K=-1;K<=1;K++)
                {
                    V Q0=Q+D*(K*Step*.27);
                    Crystal(Q0,Radius*Rand(.88,1.74),Radius*.31);
                    M.Oval(Q0,V(Radius*.29,Radius*.38,Radius*.24),0xbcecff,Turn,7,3);
                }
            }
            else if(World==4)
            {
                V A=Q+Z(H);
                M.Tube(Q,A,Radius*.65,Radius*.46,Carbon,10);
                M.Tube(A,A+Z(62),Radius*.45,Radius*.51,Ink,10);
                for(int K=0;K<3;++K)
                {
                    V Base=A+Z(K*22);
                    M.Tube(Base,Base+Z(9),Radius*.53,Radius*.53,K==1?Lamp:T.Paint,10);
                }
                if((J+Index)%2) Antenna(A+Z(62),H*.84);
            }
            else
            {
                for(int K:{-1,1})
                {
                    const V Foot=Q+D*(K*Step*.32);
                    Obelisk(Foot,H*.74);
                }
                const V A=Q+Z(Radius*.73);
                M.Tube(Q,A,Radius*.72,Radius*.4,T.Rock,4);
                M.Tube(A,A+Z(Radius*.24),Radius*.4,0,T.Paint,4);
                Halo(A,D,Radius*.57,Radius*.078,0,UE_PI,11,(J+Index)%2==0);
            }
        }
    }

    void District(const FVMLevel& L,V P,V Size,int Index,bool Reachable)
    {
        const double H=Size.Z;
        constexpr uint32 Trim[]={0xcf8043,0xf1e5fa,0xf29b42,0xc4f2ff,0xfe8838,0xedaa51};
        const uint32 Lip=World>=6?T.Paint:Trim[World];
        // Retain sharp corners at the actual collision footprint. On slopes
        // the footing continues into the hillside under the upper floors.
        M.Box(P+Z(H*.5),Size,Ink);
        M.Box(P+Z(H*.922),V(Size.X+12,Size.Y+12,.058*H),World==0?0x3a232e:T.Rock);
        M.Box(P+Z(H*.955),V(Size.X+20,Size.Y+20,.02*H),Lip);
        M.Box(P+Z(H*.983),V(Size.X+8,Size.Y+8,.034*H),Carbon);
        const V Axes[]={V(1,0,0),V(0,1,0),V(-1,0,0),V(0,-1,0)};
        for(int Side=0;Side<4;++Side)
        {
            V N=Axes[Side],D(-N.Y,N.X,0);
            const double W=Side%2?Size.X:Size.Y,Depth=Side%2?Size.Y:Size.X;
            V Base=P+N*(Depth*.5);
            // Skip the back faces of structures that form the exterior rim.
            if(!InBox(Base+N,L.Bounds,0)) continue;
            FFacade Face{M,Base,N,D,W,H};
            const int Bays=FMath::Clamp(FMath::RoundToInt(W/(World==1?370.:478.)),1,10);
            const double Step=(W-36)/Bays;
            for(int J=0;J<Bays;++J)
            {
                const V B=Base+D*(Step*(J+.5-Bays*.5));
                BuildingBay({M,B,N,D,Step,H},Index+J+Side);
            }
            Face.Fill(-.49,.901,.49,.917,8,T.Paint);
            Face.Fill(-.49,.941,.49,.948,8,0x111128);
            for(int S:{-1,1})
            {
                const double U=S*(.5-11./W);
                Face.Frame(U,0,.965,11./W,17,Ink);
                Face.Fill(U-6./W,.233,U+6./W,.874,18,Lip);
                Face.Fill(U-5./W,.798,U+5./W,.837,19,T.Light);
                if(World==0)
                    Ivy(Face.At(U,.956,20),N,D,Rand(.19,.53)*H);
            }
            // Add a layer of low, irregular detail where each bay actually
            // meets the floor, even if a ramp buries most of the foundation.
            for(int J=0;J<Bays;++J)
            {
                V A=Base+D*(Step*(J+.5-Bays*.5))+N*12;
                A.Z=L.Floor(A);
                if(World==0)
                {
                    for(int K:{-1,1})
                    {
                        V Root=A+D*Step*(.39*K)+N*17;
                        Root.Z=L.Floor(Root);
                        Sprig(Root,Rand(29,66));
                    }
                }
                if(World==3)
                    M.Oval(A-N*16,V(Step*.38,32,Rand(22,68)),0xaee3ed,D.Rotation(),6,3);
            }
        }
        if(Reachable)
        {
            Ring(P+Z(H+.18),FMath::Min(Size.X,Size.Y)*.27,9,Lip,12,.11f);
            return;
        }
        Crown(P,Size,Index);
    }

    void Bastion(V P,V Size)
    {
        double H=Size.Z;
        const bool Habitat=World==1;
        const bool Refinery=World==4;
        Slab(P,Size*V(1,1,.23),Carbon,Ink,.13,.98);
        Slab(P+Z(.21*H),Size*V(.97,.97,.62),Steel,Ink,.15);
        Slab(P+Z(.83*H),Size*V(1,1,.17),Habitat?0xc5bfd2:Carbon,Steel,.13);
        for(int S=0;S<4;S++)
        {
            V N=Rad(S*UE_PI*.5),D(-N.Y,N.X,0);
            double W=S%2?Size.X:Size.Y,L=S%2?Size.Y:Size.X;
            V Face=P+N*(L*.5);
            auto Plate=[&](V Q,V Extent,uint32 C){ M.Box(Q,Extent,C,N.Rotation()); };
            Plate(Face+Z(H*.741),V(9,W*.79,H*.13),Ink);
            Plate(Face+Z(H*.27),V(11,W*.8,H*.064),T.Paint);
            int Steps=FMath::Max(3,int(W/115));
            double Pitch=W*.75/Steps;
            for(int J=0;J<Steps;J++)
            {
                V Q=Face+D*((J+.5-Steps*.5)*Pitch);
                Plate(Q+N*5+Z(H*.748),V(6,Pitch*.87,H*.088),0x1a3d52);
                Plate(Q+N*9+Z(H*.718),V(2,Pitch*.83,H*.018),J%3==0?T.Light:Steel);
                Plate(Q+Z(H*.47),V(14,Pitch-6,H*.3),Habitat?(J%4?T.Paint:T.Face):J%4?Carbon:T.Paint);
                if(Habitat && J%4)
                {
                    Plate(Q+N*8+Z(H*.5),V(5,Pitch*.73,H*.14),0x1c1741);
                    Plate(Q+N*11+Z(H*.514),V(4,Pitch*.56,H*.091),0x585a98);
                    Plate(Q+N*14+Z(H*.54),V(2,Pitch*.53,H*.013),0xab95ea);
                    Plate(Q+N*8+Z(H*.37),V(5,Pitch*.31,H*.023),Ink);
                }
                else if(J%4) for(int K=0;K<4;K++)
                    Plate(Q+N*11+Z(H*(.401+.047*K)),V(12,Pitch*.74,8),Ink);
            }
            if(Refinery && W>435)
            {
                // Recessed hot and cold return pipes along the plinth.
                for(int J=0;J<2;J++)
                {
                    const V C=Face+Z(H*(.128+.058*J));
                    const double Radius=FMath::Min(17.,H*.021);
                    M.Tube(C-D*W*.352,C+D*W*.352,Radius,Radius,J?0xaf3422:0x2888a2,6);
                    for(int K:{-1,0,1})
                    {
                        V Coupling=C+D*(K*W*.26);
                        M.Tube(Coupling-D*11,Coupling+D*11,Radius+4,Radius+4,Ink,6);
                        M.Tube(Coupling-D*4,Coupling+D*4,Radius+5,Radius+5,J?T.Light:0x33b5cc,6);
                    }
                }
            }
            for(int K:{-1,1})
            {
                V Q=Face+D*(W*.394*K);
                Plate(Q+Z(H*.52),V(31,32,H*.91),Ink);
                Plate(Q+N*8+Z(H*.52),V(27,23,H*.81),T.Paint);
                Plate(Q+N*20+Z(H*.76),V(9,11,H*.25),T.Light);
            }
        }
        for(int S:{-1,1})
        {
            V Q=P+V(Size.X*.29*S,0,H);
            M.Tube(Q,Q+Z(95),59,56,Ink,8);
            M.Tube(Q+Z(77),Q+Z(86),59,59,T.Light,8);
            M.Tube(Q+Z(94),Q+Z(127),61,49,Steel,8);
        }
        Antenna(P+Z(H),Rand(238,454));
    }

    void Shrine(V P,V Size)
    {
        // Broken plinths, twin pylons and low altar stones share the same
        // gilded relief. Leave jumpable caps free of projecting ornament.
        if(Size.Z>428)
        {
            for(int Sign:{-1,1})
            {
                V Q=P+V(Size.X*.254*Sign,0,Size.Z);
                Obelisk(Q,Rand(183,443));
            }
        }
        Slab(P,Size*V(1,1,.16),T.Rock,T.Paint,.27,.97);
        Slab(P+Z(Size.Z*.16),Size*V(.91,.91,.72),T.Face,T.Rock,.27);
        Slab(P+Z(Size.Z*.88),Size*V(1,1,.12),T.Rock,T.Paint,.27,.92);
        for(int J=0;J<4;J++)
        {
            V N=Rad(J*UE_PI*.5),D(-N.Y,N.X,0);
            V Q=P+Size*N*.46+Z(Size.Z*.5);
            double W=J%2?Size.X:Size.Y;
            M.Box(Q,V(8,W*.52,Size.Z*.72),T.Rock,N.Rotation());
            for(int S:{-1,1})
            {
                V C=Q+N*4+D*(S*W*.21);
                M.Box(C,V(6,8,Size.Z*.72),T.Paint,N.Rotation());
                for(int K=0;K<3;K++)
                    M.Box(C-D*S*16+Z(K*16-16),V(6,9,9),T.Light,N.Rotation());
                if(Size.Z<=140)
                {
                    M.Box(Q+N*6+D*W*.075*S,V(4,W*.099,6),T.Paint,N.Rotation());
                    continue;
                }
                if(Size.Z>390)
                {
                    for(int A=0;A<3;A++)
                    {
                        V Apex=Q+N*7+Z((A-1)*Size.Z*.151+29);
                        M.Tube(Apex,Apex-Z(48)+D*FMath::Min(55.,W*.11)*S,6,6,A==1?T.Light:T.Paint,5);
                    }
                }
                else
                {
                    V Apex=Q+N*6+D*FMath::Min(Size.Z*.09,W*.13)*S;
                    for(int A:{-1,1})
                        M.Tube(Apex,Q+N*6+Z(Size.Z*.22*A),3,3,T.Paint,4);
                }
            }
        }
    }

    // Intermediate spans sit over opposing supports. These are overhead art,
    // above jump height, leaving both the floor and the firing lanes open.
    void Span(V A,V B)
    {
        const double Height=FMath::Max(A.Z,B.Z)+116;
        const V Axis=(B-A).GetSafeNormal2D();
        const V Side(-Axis.Y,Axis.X,0);
        const FRotator Turn=Axis.Rotation();
        for(V Q:{A,B}) M.Tube(Q-Z(12),V(Q.X,Q.Y,Height),82,60,Carbon,8);
        A.Z=B.Z=Height;
        V C=(A+B)*.5;
        const double Width=(A-B).Size();
        M.Box(C,V(Width+150,166,59),Ink,Turn);
        M.Box(C+Z(32),V(Width+142,194,22),World==5?T.Paint:Steel,Turn);
        M.Box(C-Z(27),V(Width*.77,93,18),Carbon,Turn);
        int Steps=FMath::Max(4,int(Width/182));
        for(int S:{-1,1})
        {
            V U=A+Side*(82*S), W=B+Side*(82*S);
            M.Tube(U+Z(149),W+Z(149),11,11,T.Paint,5);
            M.Tube(U+Z(94),W+Z(94),6,6,Steel,5);
            for(int J=0;J<=Steps;J++)
            {
                V Q=FMath::Lerp(U,W,double(J)/Steps);
                M.Tube(Q+Z(20),Q+Z(147),8,8,Carbon,5);
                if(J==Steps) continue;
                V Next=FMath::Lerp(U,W,double(J+1)/Steps);
                M.Tube(Q+Z(J%2?43:142),Next+Z(J%2?142:43),9,9,Steel,6);
                M.Box((Q+Next)*.5,V(Width/Steps-7,16,43),J%4?Carbon:T.Paint,Turn);
                M.Box((Q+Next)*.5-Z(32),V(Width/Steps-24,7,8),J%3?Steel:T.Light,Turn);
            }
            V CableStart=U+Side*(S*42);
            for(int J=1;J<=14;J++)
            {
                double Alpha=J/14.;
                V Q=FMath::Lerp(U,W,Alpha)+Side*(S*42)-Z(104*FMath::Sin(Alpha*UE_PI));
                M.Tube(CableStart,Q,4,4,Ink,5);
                CableStart=Q;
            }
        }
    }

    void Dressing(const FVMLevel& L)
    {
        // Continuous bands join either side of the relay and runway. The
        // floor remains physically flush when approaching from a flank.
        const bool Boss=L.Plan==EVMPlan::Pit || L.Plan==EVMPlan::Colonnade;
        if(Boss || L.Plan==EVMPlan::Redoubt)
        {
            const V Center=Boss?L.Spawns[0]:L.Stations[0];
            const float Radius=L.Plan==EVMPlan::Pit?928:Boss?618:391;
            Ring(Center+Z(.55),Radius,35,Ink,40,.01);
            Ring(Center+Z(.62),Radius-4,4,T.Paint,40,.05);
            Ring(Center+Z(.64),Radius-24,6,Boss?Lamp:T.Light,40,.19);
            Ring(Center+Z(.52),Radius-49,4,Steel,40,.01);
            for(int I=0;I<40;I++)
            {
                V D=Rad(I*UE_TWO_PI/40);
                Stripe(Center+D*(Radius-57)+Z(.53),Center+D*(Radius-(I%5?80:127))+Z(.53),I%5?4:11,T.Paint);
            }
        }
        for(int S:{-1,1})
        {
            V P=L.Stations[2]+V(-37,S*797,.42);
            if(FMath::Abs(P.Z-L.Floor(P)-.42)>.1) continue;
            Stripe(P,P-V(907,0,0),34,Ink);
            Stripe(P+Z(.05),P+Z(.05)-V(907,0,0),9,T.Paint);
            for(int I=0;I<17;I++)
            {
                V A=P+V(-54*I,0,.11);
                Stripe(A+V(12,14,0),A-V(7,14,0),9,T.Paint);
            }
        }

        for(int I=4;I<L.Solids.Num();I++)
        {
            const FBox& B=L.Solids[I];
            const V Size=B.GetSize();
            V P=B.GetCenter()*V(1,1,0);
            if(Size.Z-Relief(L,B).Y>=485 && L.Roofs.IsEmpty() && L.Plan!=EVMPlan::Canyon)
            {
                for(int J=I+1;J<L.Solids.Num();J++)
                {
                    const FBox& Other=L.Solids[J];
                    if(Other.Max.Z-Relief(L,Other).Y<484) continue;
                    V Q=Other.GetCenter();
                    if(FMath::Abs(Q.X-P.X)>41 || P.Y*Q.Y>0 || FMath::Abs(Q.Y-P.Y)>2750) continue;
                    Span(P+Z(Size.Z),V(Q.X,Q.Y,Other.Max.Z));
                    break;
                }
            }

            // Scraped aprons anchor every module in the terrain.
            for(int S=0;S<4;S++)
            {
                V N=Rad(S*UE_HALF_PI),D(-N.Y,N.X,0);
                double W=S%2?Size.X:Size.Y,Depth=S%2?Size.Y:Size.X;
                V F=P+N*(Depth*.5)+Z(.34);
                const V Edge=D*(W*.53);
                const FBox Apron((F-Edge).ComponentMin(F+Edge+N*33),(F-Edge).ComponentMax(F+Edge+N*33));
                const FVector2D Range=Relief(L,Apron);
                if(Range.Y-Range.X>.1) continue;
                F.Z+=Range.X;
                M.Quad(F-D*W*.48,F+N*27-D*W*.53,F+N*27+D*W*.53,F+D*W*.48,Mix(T.Soil,Ink,.45f));
                int Count=FMath::Clamp(int(W/56.),4,18);
                for(int J=0;J<Count;J++)
                {
                    V A=F+D*Rand(-.47,.47)*W+N*Rand(26,53)+Z(.02);
                    uint32 Color=Mix(T.Soil,T.Rock,Rand(.24,.84));
                    M.Tri(A+D*19,A-D*Rand(23,55),A+N*Rand(10,38),Color);
                    if(World==0 && J%2==1) Sprig(A,Rand(9,26));
                }
            }
        }
    }

    // Clusters of shelf fungi. Grow radially out of the rock instead of
    // sticking flat quads in the path. Each cap has a dark gill line.
    void Shelf(V P,V N,double Radius)
    {
        const V D(-N.Y,N.X,0);
        V Center=P-N*6;
        // The face of a rock can recede behind its collision plane. Embed
        // a short stem into that face so the cap is always attached.
        M.Tube(Center-N*32,Center+N*13,Radius*.22,Radius*.13,0x582032,6);
        for(int K=0;K<9;K++)
        {
            auto Edge=[&](int J)
            {
                const float A=(J/9.f-.5f)*3.37f;
                return Center+(N*FMath::Cos(A)*.53+D*FMath::Sin(A)+Z(.05*(J%2)))*Radius;
            };
            V A=Edge(K),B=Edge(K+1),Lip=Z(Radius*.068);
            M.Tri(Center+Z(Radius*.26),A,B,K%3?0xde4023:0xff7638);
            M.Quad(A-Lip,B-Lip,B,A,0xffce56);
            M.Tri(Center-Z(Radius*.21),B-Lip,A-Lip,0x481736);
        }
    }

    void Approach(const FVMLevel& L)
    {
        if(L.Plan==EVMPlan::Pit || L.Plan==EVMPlan::Colonnade) return;
        const FBox& BankBox=L.Solids[4];
        const double W=FMath::Min(-BankBox.Max.Y,L.Solids[5].Min.Y);
        const double End=BankBox.Max.X-95;
        const V Anchor(End,0,0);
        auto Edge=[&](int Sign,double Offset)
        {
            // A junction carves away one bank and leaves the narrow pier
            // only at the mouth. Grow foliage on the remaining rock face.
            const double Face=Sign>0?L.Solids[5].Min.Y:BankBox.Max.Y;
            V Q=Anchor+V(Offset,Face-Sign*8,0);
            Q.Z=L.Floor(Q);
            return Q;
        };
        // The portal is set before the first rift. All hanging geometry
        // stays above the jump and sightline clearance of the first lane.
        if(World>=6)
        {
            // Each destination has a distinctive mouth viewed from spawn.
            // Dressing hugs the existing solid banks or clears the roof.
            for(int S:{-1,1})
            {
                const V Face=Edge(S,-82);
                const V N(0,-S,0);
                const double H=FMath::Min(503.,L.Solids[S>0?5:4].Max.Z-Face.Z-17.);
                const V Axis(1,0,0);
                for(int J=0;J<3;++J)
                {
                    const V Q=Face-Axis*(170+J*257)+N*12;
                    if(World==6)
                    {
                        const V Root=Q+Z(H*.45);
                        M.Tube(Root-Z(82),Root+Z(82),17,17,T.Rock,4);
                        for(int Sign:{-1,1})
                        {
                            V Mouth=Root+Z(Sign*82);
                            M.Tube(Mouth,Mouth+Z(Sign*129),17,0,T.Light,4);
                        }
                        const V Wedge=Q+Z(H*.83);
                        M.Tube(Wedge-Axis*122,Wedge+Axis*122,18,18,T.Face,4);
                    }
                    else if(World==7)
                    {
                        for(int K=0;K<6;++K)
                        {
                            V Vent=Q+Z(43+K*44);
                            M.Box(Vent,V(173,18,38),Ink);
                            M.Box(Vent+N*10,V(146,3,12),K<4?T.Light:0xb53b27);
                        }
                        M.Box(Q+Z(362),V(190,24,28),T.Paint);
                    }
                    else if(World==8)
                    {
                        M.Tube(Q-Axis*113+Z(129),Q+Axis*113+Z(129),26,26,Ink,8);
                        M.Tube(Q-Axis*35+Z(129),Q+Axis*35+Z(129),28,28,T.Paint,8);
                        BladderReed(Q+N*8,Axis,Rand(61,109));
                    }
                    else
                    {
                        for(int K=0;K<3;++K)
                        {
                            const V Start=Q+Z(251+K*56);
                            M.Tube(Start-Axis*85,Start+Z(46),8,8,K==0?T.Light:T.Paint,4);
                            M.Tube(Start+Z(46),Start+Axis*85,8,8,K==0?T.Light:T.Paint,4);
                        }
                        M.Box(Q+Z(102),V(123,22,18),T.Light);
                    }
                }
            }
            return;
        }
        if(World==0 || World==2 || World==4)
        {
            const bool Cables=World==4;
            // The short pier still supports the bunting. Sink both ends
            // into masonry, even on the lowest depot roof.
            const double Crown=FMath::Min3(BankBox.Max.Z,L.Solids[5].Max.Z,704.)-(Cables?63.:24.);
            auto Cable=[&](double U)
            {
                return Anchor+V(0,(W+22)*U,526+(Crown-526)*U*U);
            };
            for(int J=0;J<20;J++)
            {
                V A=Cable(J*.1-1),B=Cable((J+1)*.1-1);
                M.Tube(A,B,Cables?8:4,Cables?8:4,Ink,5);
                if(Cables)
                {
                    M.Tube(A+Z(42),B+Z(42),11,11,T.Paint,5);
                    if(J%4==1)
                    {
                        M.Box(A-Z(28),V(34,45,57),Ink);
                        M.Box(A-Z(42),V(35,48,18),Lamp);
                    }
                }
                else if(J%3!=1)
                {
                    V Bottom=(A+B)*.5+V(Rand(12,47),Rand(-6,23),Rand(-107,-53));
                    V Left=FMath::Lerp(A,B,.1),Right=FMath::Lerp(A,B,.9);
                    uint32 Paint=J%2?T.Paint:World==0?0xff5134:0x23878e;
                    M.Tri(Left,Right,Bottom,Paint);
                    M.Tri(Right,Left,Bottom,Paint);
                    V Center=(Left+Right+Bottom)/3.;
                    V Cross=(Right-Left)*.17;
                    M.Tri(Center-Cross-V(2,0,0),Center+Cross-V(2,0,0),Center-Z(21)-V(2,0,0),Ink);
                }
            }
        }
        if(World==5)
        {
            V C=Anchor+Z(324);
            Halo(C,V(0,1,0),W*.84,113,0,UE_PI,17,true);
        }
        for(int Sign:{-1,1})
        {
            const V N(0,-Sign,0);
            const V Base=Edge(Sign,-33);
            const double Floor=Base.Z;
            if(World==0)
            {
                for(int K=0;K<4;K++)
                {
                    V Q=Edge(Sign,-42-K*214);
                    double Height=Rand(130,394);
                    Shelf(Q+Z(Height),N,117);
                    Shelf(Q+Z(Height-49)+V(-62,0,0),N,73);
                    Shelf(Q+Z(Height-69)+V(37,0,0),N,51);
                    Sprig(Q+N*7,Rand(59,96));
                }
                SunTree(Base-N*132+Z(L.Solids[Sign>0?5:4].Max.Z-Floor-97),Rand(535,791));
            }
            if(World==1 || World==4)
            {
                // Striped airlock cheeks are set into the facing wall,
                // with a narrow illuminated inner edge to mark the mouth.
                V Plate=Base+N*13+Z(278);
                M.Box(Plate,V(186,22,523),Ink);
                M.Box(Plate+N*12,V(162,12,489),T.Paint);
                M.Box(Plate+N*19+V(42,0,0),V(33,4,477),T.Rock);
                M.Box(Plate+N*21+V(42,0,27),V(11,4,351),T.Light);
                for(int J=0;J<8;J++)
                {
                    V A=Plate+N*19+V(-27,0,206-J*59);
                    M.Box(A,V(97,4,25),J==0?T.Light:Ink,FRotator(26,0,0));
                }
                if(World==1)
                {
                    V Q=Base+V(-252,0,241);
                    // The dish is on the roof. The circular ports here
                    // stay shallow so the player's shoulder clears them.
                    for(int K=0;K<3;K++)
                    {
                        V Face=Q-V(198*K,0,0);
                        M.Tube(Face,Face+N*34,98,88,Ink,12);
                        M.Tube(Face+N*34,Face+N*36,78,77,T.Paint,12);
                        M.Tube(Face+N*36,Face+N*39,62,62,T.Rock,12);
                        M.Tube(Face+N*39,Face+N*40,58,58,T.Light,12);
                        M.Tube(Face+N*40,Face+N*42,51,51,0x172147,12);
                        M.Box(Face+N*42+Z(27),V(66,3,7),0x8464bc);
                    }
                    V Cap=Base-N*397+Z(L.Solids[Sign>0?5:4].Max.Z-Floor);
                    Receiver(Cap,824,Sign>0?-2.08f:2.08f);
                }
            }
            if(World==2)
            {
                // Cross-sections of horned fossil ribs, emerging from
                // the strata. Only the tips extend over the walkway.
                for(int K=0;K<4;K++)
                {
                    V A=Edge(Sign,-52-K*207);
                    V B=A+Z(363-K*11)+V(31,0,0);
                    V C=B+N*(86-K*7)+Z(121);
                    V Tip=C+N*(184-K*21)+Z(38)+V(42,0,0);
                    M.Tube(A-N*32,B-N*29,54,49,T.Rock,6);
                    M.Tube(B-N*29,C,49,31,0xe8ae69,6);
                    M.Tube(C,Tip,31,2,0xffe6a8,6);
                    M.Tube(C-N*15,C,35,34,T.Rock,6);
                }
            }
            if(World==3)
            {
                for(int K=0;K<9;K++)
                {
                    V A=Edge(Sign,-66-K*81);
                    V Q=A+Z(Rand(471,572));
                    V Tip=Q-Z(Rand(98,257))+N*17;
                    M.Tube(Q,Tip,39,1,K%2?0x7cdded:T.Paint,5);
                    M.Tube(Q+N*25,Tip+N*2,10,1,T.Light,4);
                    M.Tube(A-N*3,A+Z(Rand(51,117))+V(33,0,0),28,3,0x5bd5d5,5);
                }
            }
            if(World==5)
            {
                Obelisk(Base-N*74,637);
                for(int K=0;K<5;K++)
                {
                    V A=Edge(Sign,-165-K*148)+Z(227);
                    V Diamond=A+N*14;
                    for(int S:{-1,1})
                    {
                        M.Tube(Diamond,Diamond+Z(S*97),23,1,T.Paint,4);
                        M.Tube(Diamond,Diamond+Z(S*41),27,1,T.Light,4);
                    }
                }
            }
        }
    }

    // A landmark for the first choice of lanes, visible even in the
    // roofed entry rooms. The emblems are screen-printed on split fabric.
    // Coordinates are in banner space, positive Y up, viewed from -X.
    void Pennant(const FVMLevel& L)
    {
        if(L.Plan==EVMPlan::Pit || L.Plan==EVMPlan::Colonnade) return;
        const FBox* Wall=nullptr;
        for(int I=6;I<L.Solids.Num();I++)
        {
            const FBox& B=L.Solids[I];
            if(B.Min.X<L.Start.X+1150 || B.Min.X>0 || B.Max.Z<640 || B.GetSize().Y<541) continue;
            if(B.Min.Y>250 || B.Max.Y< -250) continue;
            if(!Wall || B.Min.X<Wall->Min.X) Wall=&B;
        }
        if(!Wall) return;
        const FVector Size=Wall->GetSize();
        const double Y0=FMath::Clamp(0.,Wall->Min.Y+Size.Y*.28,Wall->Max.Y-Size.Y*.28);
        const V Face(Wall->Min.X,Y0,0);
        const double Base=L.Floor(Face);
        const double H=Size.Z-Base;
        const double R0=FMath::Min(268.,FMath::Min(Size.Y*.195,H*.242));
        if(R0<84) return;
        const V Origin=Face+V(-26,0,Base+FMath::Min(592.,H*.53));
        const V Normal(-1,0,0);
        const double W=R0*.01;
        constexpr uint32 Cloth[]={0x112e32,0x2a1b52,0x152633,0x192364,0x1b172c,0x281039};
        constexpr uint32 Highlight[]={0xff6031,0xbd91ff,0xff542e,0x56e8e7,0xff6f23,0xf83b81};
        constexpr uint32 Trim[]={0xffca41,0xf1efe4,0xffc149,0xcafaff,0xffcb54,0xf9c079};
        const uint32 BaseColor=World>=6?T.Rock:Cloth[World],Hot=World>=6?T.Light:Highlight[World];
        const uint32 Light=World>=6?T.Paint:Trim[World],Black=0x0b0919;
        double Depth=0;
        auto At=[&](double U,double V0){return Origin+V(-Depth,U*W,V0*W);};
        auto Mark=[&](V A,V B,V C,uint32 Color)
        {
            if(((B-A)^(C-A)).X<0) M.Tri(A,B,C,Color);
            else M.Tri(C,B,A,Color);
        };
        auto Triangle=[&](double A,double B,double C,double D,double E,double F,uint32 Color)
        {
            Mark(At(A,B),At(C,D),At(E,F),Color);
        };
        auto Bar=[&](double A,double B,double C,double D,double Width,uint32 Color)
        {
            const V Start=At(A,B),End=At(C,D);
            const V Side=((End-Start)^Normal).GetSafeNormal()*(Width*W*.5);
            Mark(Start-Side,Start+Side,End+Side,Color);
            Mark(Start-Side,End+Side,End-Side,Color);
        };
        auto Gem=[&](double U,double V0,double Across,double Tall,uint32 Color)
        {
            Triangle(U-Across,V0,U,V0+Tall,U+Across,V0,Color);
            Triangle(U-Across,V0,U,V0-Tall,U+Across,V0,Color);
        };
        auto Disk=[&](double U,double V0,double Radius,uint32 Color)
        {
            V Center=At(U,V0);
            auto Edge=[&](int J)
            {
                float Angle=J*(UE_TWO_PI/24);
                return At(U+Radius*FMath::Cos(Angle),V0+Radius*FMath::Sin(Angle));
            };
            for(int J=0;J<24;J++) Mark(Center,Edge(J),Edge(J+1),Color);
        };
        M.Tube(At(-121,109),At(121,109),W*5,W*5,Black,7);
        for(int Sign:{-1,1})
        {
            const V Tie=At(Sign*101,109);
            M.Tube(Tie,Tie-Normal*FMath::Max(84.,Size.X*.09),10,10,Carbon,6);
            M.Tube(At(Sign*110,109),At(Sign*117,109),W*7,W*7,Light,7);
            Triangle(0,110,Sign*95,110,Sign*95,-83,BaseColor);
            Triangle(0,110,Sign*95,-83,0,-131,BaseColor);
        }
        Depth=.54;
        for(int Sign:{-1,1})
        {
            Bar(91*Sign,106,91*Sign,-82,5,Hot);
            Bar(94*Sign,-80,0,-127,5,Hot);
            Bar(82*Sign,80,82*Sign,-71,1.6,Light);
            Bar(81*Sign,-71,21*Sign,-101,2,Light);
            Triangle(0,110,48*Sign,110,79*Sign,81,Hot);
            Triangle(Sign*61,110,Sign*77,110,Sign*61,94,Light);
            Triangle(Sign*64,-77,0,-118,0,-99,Hot);
        }
        Depth=1;
        Gem(0,-95,11,16,Light);
        Gem(0,73,7,15,Light);
        switch(World)
        {
        case 6: // Broken moon
            Disk(0,-6,56,Light);
            Depth=1.5;
            Disk(21,6,45,BaseColor);
            Depth=2;
            Bar(-19,-60,4,55,12,BaseColor);
            Gem(22,2,16,42,Hot);
            Gem(48,33,7,15,Light);
            break;
        case 7: // Caldera
            for(int S:{-1,1})
            {
                Triangle(0,11,68*S,-45,0,-45,Light);
                Bar(17*S,12,48*S,43,9,Hot);
                Gem(61*S,18,9,12,Hot);
            }
            Depth=2;
            Gem(0,34,10,27,Hot);
            Triangle(-12,-12,12,-12,0,17,Hot);
            Bar(-63,-59,63,-59,7,Hot);
            break;
        case 8: // Tides
            Disk(0,13,35,Light);
            Depth=2;
            for(int J=0;J<3;++J)
                for(int K=-2;K<2;++K)
                {
                    const double Tide=-10.-J*23.;
                    Bar(K*32,Tide+(K%2?7:-7),(K+1)*32,Tide+(K%2?-7:7),9,J==0?BaseColor:Hot);
                }
            break;
        case 9: // Split bolt
            for(int S:{-1,1})
            {
                Triangle(-37*S,-7*S,17*S,58*S,11*S,-7*S,S>0?Light:Hot);
                Bar(37*S,-12*S,63*S,18*S,8,Light);
            }
            break;
        case 0: // Sunbird
            Disk(0,14,43,Hot);
            Depth=1.4;
            for(int S:{-1,1})
            {
                Triangle(0,-19,76*S,46,55*S,-14,Light);
                Triangle(0,-42,59*S,1,41*S,-31,Light);
                Triangle(0,-66,43*S,-23,28*S,-54,Light);
            }
            Depth=1.9;
            Gem(0,-26,19,53,BaseColor);
            for(int S:{-1,1})
                Triangle(7*S,-30,47*S,15,17*S,-24,BaseColor);
            Depth=2.4;
            Gem(0,-19,8,34,0x89ef9d);
            break;
        case 1: // Lunar signal
            Disk(-6,-5,58,Light);
            Depth=1.6;
            Disk(15,10,49,BaseColor);
            Depth=2;
            Gem(9,0,14,37,Hot);
            Gem(9,0,31,7,Hot);
            Gem(51,37,7,15,Light);
            Gem(-13,38,4,8,Light);
            Depth=2.5;
            Gem(9,0,6,14,White);
            Bar(-73,-49,75,13,4,Hot);
            break;
        case 2: // Horned fossil
            Disk(0,7,50,Hot);
            Depth=1.6;
            for(int S:{-1,1})
            {
                Triangle(18*S,-12,72*S,47,58*S,-6,Light);
                Triangle(15*S,-34,58*S,-6,18*S,9,Light);
                Triangle(0,24,38*S,14,0,-72,Light);
                Triangle(0,-69,20*S,-25,14*S,-58,Light);
            }
            Depth=2;
            for(int S:{-1,1}) Triangle(5*S,-14,29*S,-6,16*S,-28,Black);
            Gem(0,-49,4,13,Black);
            Gem(0,11,6,14,0xed5a27);
            break;
        case 3: // Polar crystal
            for(int S:{-1,1})
            {
                Bar(-57*S,34,57*S,-43,7,Hot);
                for(int J:{-1,1})
                {
                    Bar(41*S,J*28-5,36*S,J*54-5,5,Hot);
                    Bar(41*S,J*28-5,67*S,J*24-5,5,Hot);
                }
            }
            Depth=1.7;
            Gem(0,-6,32,66,Light);
            Depth=2.1;
            Gem(0,-6,21,48,BaseColor);
            Depth=2.5;
            Gem(0,-6,11,31,T.Light);
            break;
        case 4: // Mining wheel
            for(int J=0;J<12;J++)
            {
                float A=J*UE_TWO_PI/12;
                double U=FMath::Cos(A),D=FMath::Sin(A);
                Bar(U*45,D*45-5,U*62,D*62-5,16,Hot);
            }
            Depth=1.6;
            Disk(0,-5,54,Hot);
            Depth=2;
            Disk(0,-5,43,BaseColor);
            Depth=2.4;
            Triangle(-18,28,17,28,-32,-14,Light);
            Triangle(-32,-14,17,28,3,-14,Light);
            Triangle(30,5,-4,5,-16,-47,Light);
            break;
        case 5: // Watcher's eye
            Gem(0,-5,72,43,Light);
            for(int S:{-1,1})
            {
                Triangle(0,S*51-5,S*44,S*37-5,0,S*72-5,Hot);
                Triangle(S*42,27,S*73,41,S*52,19,Hot);
            }
            Depth=1.5;
            Gem(0,-5,56,31,Black);
            Depth=2;
            Disk(0,-5,25,Hot);
            Depth=2.5;
            Gem(0,-5,9,25,Black);
            Depth=3;
            Gem(7,6,5,6,White);
            break;
        }
    }

    void Site(const FVMLevel& L)
    {
        Dressing(L);
        for(int I=4;I<L.Solids.Num();I++)
        {
            const FBox& B=L.Solids[I];
            V P=B.GetCenter()*V(1,1,0), Size=B.GetSize();
            const FVector2D GroundRange=Relief(L,B);
            P.Z=GroundRange.X;
            Size.Z-=P.Z;
            const bool Natural=World==0 || World==2 || World==3 || World==6 || World==7 || World==8;
            const bool Fort=L.Plan==EVMPlan::Foundry || L.Plan==EVMPlan::Divide || L.Plan==EVMPlan::Colonnade;
            const double LowSide=B.Max.Z-GroundRange.Y;
            const bool Reachable=LowSide<=460;
            // Wide, flat faces on either side of the route, banner walls
            // and the abutments of a tunnel read as a single settlement.
            // Geological pieces occupy the flanks and free-standing cover.
            const bool Entry=I<6 && L.Plan!=EVMPlan::Pit && L.Plan!=EVMPlan::Colonnade;
            const bool Front=B.Min.X>L.Start.X+1150 && B.Min.X<=0 && B.Min.Y<250 && B.Max.Y> -250;
            const bool Support=L.Roofs.ContainsByPredicate([&](const FBox& Roof)
            {
                return B.Min.X<Roof.Max.X && B.Max.X>Roof.Min.X &&
                    B.Min.Y<=Roof.Max.Y+2 && B.Max.Y>=Roof.Min.Y-2;
            });
            if(LowSide>=410 && (Front || Support || (!Entry && (Fort || !Natural || I%3==1))))
                District(L,P,Size,I,Reachable);
            else if(Natural && !Reachable) Ridge(L,P,Size);
            else if(World==5 && !Reachable) Shrine(P,Size);
            else if(!Reachable) Bastion(P,Size);
            else if(Size.Z>375 || (Natural && I%4!=0) || (World==1 && I%4==0) || (World==4 && I%6==0))
                Strata(L,P,Size);
            else if(World==5) Shrine(P,Size);
            else if(I%3!=0 && Size.Z>141) Bank(P,Size);
            else Relay(P,Size,I);
        }

        Approach(L);
        Pennant(L);

        // Give each generated destination a visible address from the ground.
        V Gate=V(X+70,L.Stations[2].Y,L.Stations[2].Z);
        for(int S:{-1,1})
        {
            V A=Gate+V(0,S*834,0);
            Slab(A,V(112,182,571),Carbon,Steel);
            M.Box(A+V(-59,0,376),V(16,111,366),T.Paint);
            M.Box(A+V(-64,S*70,310),V(16,12,318),T.Light);
            for(int J=0;J<4;J++)
                M.Box(A+V(-69,0,241+J*21),V(6,106,10),Ink);
            M.Tube(A+Z(482),A+V(0,-S*242,683),49,42,Steel,6);
            M.Tube(A+Z(531),A+V(0,-S*242,732),12,12,T.Light,5);
            M.Tube(A+Z(459),A+V(0,-S*242,660),14,14,Ink,5);
            Antenna(A+Z(571),Rand(160,333));
            M.Box(Gate+V(0,S*334,681),V(65,545,41),Steel);
            M.Box(Gate+V(-17,S*334,655),V(49,521,13),T.Light);
        }
        M.Box(Gate+Z(675),V(91,244,132),Ink);
        M.Box(Gate+V(-46,0,675),V(6,217,114),Carbon);
        // Seven-segment stencil, viewed from the entry side.
        const int Digits[]={0x3f,0x06,0x5b,0x4f,0x66,0x6d,0x7d,0x07,0x7f,0x6f};
        const V Offset[]={V(0,0,41),V(0,21,20),V(0,21,-20),V(0,0,-41),V(0,-21,-20),V(0,-21,20),V::ZeroVector};
        for(int I=0;I<2;I++) for(int J=0;J<7;J++)
        {
            if((Digits[I?(World+1)%10:(World+1)/10]&(1<<J))==0) continue;
            bool Vertical=J!=0 && J!=3 && J!=6;
            M.Box(Gate+V(-50,I?35:-35,675)+Offset[J],Vertical?V(5,10,35):V(5,38,10),White);
        }

        V P=L.Start;
        Ring(P+Z(.5),214,14,Ink,24);
        Ring(P+Z(.56),195,3,T.Light,24);
        for(int S:{-1,1})
        {
            V Q=P+V(0,239*S,.68);
            Stripe(Q-V(281,0,0),Q+V(561,0,0),18,T.Paint);
            for(int I=0;I<6;I++) Stripe(Q+V(70*I,18*S,0),Q+V(70*I+26,18*S,0),9,Carbon);
            for(int J=0;J<3;J++)
                Stripe(P+V(261+J*46,S*42,.55),P+V(284+J*46,0,.55),14,Ivory);
        }
        Ring(L.Stations[2]+Z(.52),131,12,T.Paint,24,.035f);
        Ring(L.Stations[2]+Z(.55),118,5,Ink,24,.035f);
        if(World==0 || World==3)
        {
            for(int I=0;I<140;I++)
            {
                V A=V(Rand(-X,X),Rand(-Y,Y),0);
                A.Z=L.Floor(A);
                if(World==0) Sprig(A,Rand(4,18));
                else
                {
                    V D=Rad(Rand(0,2*UE_PI));
                    V B=A+D*Rand(52,194);
                    B.Z=L.Floor(B);
                    M.Tri(A+Z(.38),B+Z(.38),A+V(-D.Y,D.X,0)*5+Z(.38),0xe9fdfc);
                }
            }
        }
    }

    void Dock(const FVMLevel& L)
    {
        // A panoramic pressure hoop frames the planet. All machinery sits
        // outside the launch deck so the central sight lines stay unobstructed.
        M.Box(V(X+125,0,1090),V(366,2230,165),Ink);
        M.Box(V(X+127,0,1006),V(360,2080,41),Ivory);
        M.Box(V(X+97,0,982),V(96,1750,17),White);
        for(int S:{-1,1})
        {
            V A(X+95,1434*S,0);
            Slab(A,V(198,262,610),Carbon,Ivory,.22);
            M.Box(A+V(-94,0,361),V(25,174,479),Ivory);
            M.Box(A+V(-96,0,390),V(28,147,149),Ink);
            M.Box(A+V(-96,0,390),V(30,21,149),Lamp);
            V B=A+V(0,-S*428,1080);
            M.Tube(A+Z(532),B,121,98,Ink,8);
            M.Tube(A+V(0,-89*S,553),B+V(0,-89*S,1),54,54,Ivory,8);
            M.Tube(A+V(0,-142*S,553),B+V(0,-142*S,1),12,12,Cyan,5);

            // Service towers and padded handrails on either side.
            for(int J=0;J<4;J++)
            {
                V C=V(X-363-J*682,S*(Y+121),0);
                Slab(C,V(318,229,1189),Carbon,Ink,.16);
                Slab(C,V(344,236,282),Steel,Ivory,.16,.88);
                M.Box(C+V(0,-109*S,642),V(191,33,896),Ivory);
                M.Box(C+V(0,-122*S,591),V(120,35,589),Ink);
                for(int K=0;K<3;K++)
                    M.Box(C+V(0,-140*S,318+K*62),V(105,6,29),K?Amber:Lamp);
                M.Box(C+V(0,-141*S,696),V(18,6,306),White);
                M.Box(C+V(327,0,780),V(516,48,123),Steel);
                M.Box(C+V(327,0,736),V(483,72,13),Cyan);
                M.Box(C+V(327,0,218),V(501,48,97),Ink);
                for(int K=0;K<5;K++)
                    M.Box(C+V(175+K*79,-26*S,218),V(46,11,57),K%2?Steel:Carbon);
                if(J==0) continue;
                V E=C+V(0,-481*S,1127);
                M.Tube(C+Z(818),E,67,67,Ink,6);
                M.Tube(C+V(1,-85*S,811),E+V(0,-85*S,-5),18,18,White,5);
            }
            // Paired side hangars fall away into the background.
            for(int K=0;K<4;K++)
            {
                V P(2380+K*516,S*(2110+K*428),-738);
                Slab(P,V(493,395,1512),Carbon,Steel,.24);
                M.Box(P+V(-210,0,1292),V(83,231,440),Ivory);
                M.Box(P+V(-252,0,1275),V(16,208,132),Ink);
                for(int J=0;J<3;J++) M.Box(P+V(-262,0,1237+38*J),V(6,163,18),Cyan);
                Antenna(P+Z(1512),Rand(283,860));
            }

            // Edge rails and amber tread markings meet the launch pad.
            for(int I=0;I<10;I++)
            {
                V Q=V(-1250+I*265,S*1298,.6);
                Stripe(Q,Q+V(251,0,0),27,Carbon);
                Stripe(Q+V(0,22*S,0),Q+V(251,22*S,0),5,Ivory);
                Stripe(Q+Z(.1),Q+V(62,0,.1),7,White);
            }
            for(int I=0;I<18;I++)
            {
                V Q=V(-1170+I*77,158*S,.5);
                Stripe(Q,Q+V(64,0,0),26,Ink);
                Stripe(Q+Z(.1),Q+V(64,0,.1),6,I==17?Lamp:Amber);
            }
            for(int J=0;J<3;J++)
            {
                V Q=L.Start+V(412+J*73,64*S,.69);
                Stripe(Q,Q+V(34,-64*S,0),14,J==2?Lamp:Amber);
            }
        }
        M.Box(V(-X-97,0,578),V(180,2*Y,1192),Carbon);
        M.Box(V(-X-8,0,301),V(17,631,602),Ink);
        for(int S:{-1,1})
        {
            M.Box(V(-X+1,137*S,244),V(12,254,488),Steel);
            M.Box(V(-X+7,137*S,298),V(7,221,198),Carbon);
            M.Box(V(-X+7,137*S,152),V(7,221,27),Amber);
            M.Box(V(-X+8,32*S,244),V(7,12,141),Cyan);
            M.Box(V(-X+6,302*S,333),V(36,34,571),Ivory);
            for(int K=0;K<6;K++)
            {
                V P(-X-2,S*(421+180*K),0);
                M.Box(P+Z(304),V(36,168,608),Steel);
                M.Box(P+Z(255),V(49,146,412),Ink);
                for(int J=0;J<7;J++) M.Box(P+Z(112+45*J),V(54,112,25),Carbon);
                M.Box(P+Z(539),V(53,111,12),K%2?Cyan:Ivory);
            }
        }
        M.Box(V(-X+12,0,567),V(119,596,122),Ivory);
        M.Box(V(-X+29,0,506),V(122,463,23),White);
        M.Box(V(-475,0,1137),V(1968,3150,132),Carbon);
        for(int I=0;I<8;I++)
        {
            V Q(-1392+I*246,0,1063);
            M.Box(Q,V(227,2940,76),Steel);
            M.Box(Q-Z(37),V(128,1940,21),Ink);
            M.Box(Q-Z(48),V(42,1688,16),I%2?White:Carbon);
        }

        const uint32 Colors[]={0xff70ecff,0xffffcc67,0xff79f8be,0xffff9045,0xffb1aaff,0xffb9e3ff};
        for(int I=0;I<L.Stations.Num();I++)
        {
            V P=L.Stations[I];
            float R0=I==3?161:106;
            M.Tube(P+Z(.1),P+Z(.8),R0,R0,Ink,36);
            Ring(P+Z(.96),R0-3,8,Colors[I],16,.07);
            Ring(P+Z(.98),R0-15,3,Steel,32,.02);
            Ring(P+Z(.95),R0*.72,11,Carbon,18);
            Ring(P+Z(.97),R0*.58,3,Colors[I],24,.03);
            if(I!=3) continue;
            Ring(P+Z(.6),R0+22,16,Amber,18,.086);
            Ring(P+Z(.6),R0+31,4,Ink,18,.086);
        }
    }

    // Continue each bank down to a second, irregular contour beyond the
    // playable edge. Vegetation and industrial detail sit on this lip,
    // leaving the centre clear at the departure gate.
    void Outskirts(V P,V D,V N,int Index)
    {
        const FRotator Turn=D.Rotation();
        const bool Exit=P.X>X-10 && FMath::Abs(P.Y)<1410;
        const V Q=P-N*Rand(439,504)-Z(67);
        const float H=Exit?91:Rand(191,391);
        M.Oval(Q-Z(186),V(484,413,H+186),T.Rock,Turn,7,4);
        if(Exit) return;
        if(World>=6)
        {
            ShoreProp(Q+Z(H*.56),D,Rand(152,354),Index);
            return;
        }
        switch(World)
        {
        case 0:
        {
            // A dense lower canopy stands in front of the distant pines.
            V Root=Q+Z(H*.57);
            if(Index%5==1) SunTree(Root,Rand(544,836));
            else Pine(Root,Rand(349,739));
            for(int J=0;J<4;++J)
            {
                V Start=Q+N*(274+J*12)+D*(J*123-199);
                const float Height=Rand(156,259);
                M.Oval(Start+Z(44),V(127,85,Height),J%2?0x274636:0x486736,Turn,6,3);
                Sprig(Start+Z(Height*.98),Rand(49,119));
                if(J%3==2) Shelf(Start+N*68+Z(75),N,84);
            }
            break;
        }
        case 1:
        {
            // A heliostat field on the regolith. Dark outer faces and a
            // thin violet rim separate each hinged row from the horizon.
            V Base=Q+Z(H*.52),Top=Base+Z(238);
            M.Tube(Base,Top,28,20,Ink,6);
            M.Tube(Top-D*221,Top+D*221,10,10,T.Paint,5);
            const V Fold=Z(134)+N*(Index%2?84:52);
            for(int J=0;J<4;++J)
            {
                const V Axis=Top+D*(J*108-162);
                M.Box(Axis,V(106,15,Fold.Size()*2),Steel,FRotator(0,Turn.Yaw,Index%2?32:21));
                const V Face=Axis+N*17;
                for(int K=-2;K<2;++K)
                {
                    V A=Face+Fold*(.5*K)+Z(3),B=A+Fold*.46;
                    M.Quad(A-D*50,A+D*50,B+D*50,B-D*50,K%2?0x333968:0x6254aa);
                }
            }
            break;
        }
        case 2:
        {
            // Offset sandstone stacks with a projecting ironstone cap.
            for(int J=0;J<2;++J)
            {
                const V Foot=Q+D*(J?166:-153)-Z(22);
                const double Rise=H*Rand(1.25,2.2);
                const V Tip=Foot+Z(Rise)+D*Rand(-31,31);
                M.Tube(Foot,Tip,207,134,T.Rock,7);
                M.Tube(Tip,Tip+Z(68),139,116,T.Face,7);
                M.Tube(Tip+Z(65),Tip+Z(97),164,172,0xde713e,7);
                M.Tube(Tip+Z(95),Tip+Z(122),173,149,T.Dust,7);
            }
            break;
        }
        case 3:
            for(int J=-1;J<=1;++J)
            {
                V Base=Q+D*(J*161)+Z(H*.56);
                Crystal(Base,Rand(161,559),Rand(73,123));
                M.Oval(Base,V(146,137,H*.56),0x8aceec,Turn,6,3);
            }
            break;
        case 4:
        {
            const V Foot=P-N*327-Z(238);
            const V CraneTop=Foot+Z(538);
            M.Box(Foot+Z(267),V(97,124,562),Carbon,Turn);
            M.Box(CraneTop,V(117,142,77),Ink,Turn);
            M.Box(CraneTop+Z(35),V(125,149,12),Lamp,Turn);
            for(int J=0;J<2;++J)
            {
                const V Anchor=CraneTop-Z(127+143*J);
                M.Tube(Anchor-D*243,Anchor+D*243,57,57,J?0x197992:0x9e3937,8);
                M.Tube(Anchor-D*73,Anchor+D*73,68,68,Ink,8);
                M.Tube(Anchor-D*59,Anchor+D*59,70,70,T.Paint,8);
            }
            break;
        }
        default:
        {
            V Base=Q+Z(H*.55);
            Obelisk(Base,Rand(402,871));
            for(int S:{-1,1})
            {
                const V A=Base+D*(S*175);
                M.Tube(A-Z(55),A+Z(168),101,62,T.Face,4);
                M.Tube(A+Z(168),A+Z(188),67,67,T.Paint,4);
                M.Tube(A+Z(283),A+Z(339),29,0,T.Light,4);
                M.Tube(A+Z(283),A+Z(227),29,0,T.Light,4);
            }
            break;
        }
        }
    }

    // Follow the height of the trail at the outer edge. Cliffs that fill
    // part of the old rectangular footprint conceal the rail on that side.
    void SiteRim(const FVMLevel& L,V C,V D,double Length)
    {
        const V N(-D.Y,D.X,0);
        const int Count=FMath::CeilToInt(Length/239.);
        const double Step=Length/Count;
        const FRotator Turn=D.Rotation();
        auto At=[&](int I)
        {
            V P=C+D*(Step*I-Length*.5);
            P.Z=L.Floor(P);
            return P;
        };
        for(int I=0;I<Count;++I)
        {
            V A=At(I), B=At(I+1), P=(A+B)*.5;
            bool Filled=false;
            for(int J=4;J<L.Solids.Num();J++) if(InBox(A+N*20,L.Solids[J],-12) && InBox(B+N*20,L.Solids[J],-12))
            {
                Filled=true;
                break;
            }
            // Close the ground all the way to the valley under the rail.
            // Adjacent sections share their endpoints at every change of
            // slope, even on the steep side of a bank.
            V SkirtA=A-N*33,SkirtB=B-N*33;
            M.Quad(SkirtA-Z(681),SkirtB-Z(681),SkirtB,SkirtA,T.Rock);
            if(Filled) continue;
            const FRotator Pitch=(B-A).Rotation();
            const double W=(B-A).Size()+5;
            M.Box(P-N*26+Z(18),V(W,52,109),Carbon,Pitch);
            M.Box(P-N*24+Z(66),V(W,51,13),T.Paint,Pitch);
            M.Box(P-N*24+Z(118),V(W,13,12),Steel,Pitch);
            M.Box(P+Z(48),V(W-16,8,8),Ink,Pitch);
            M.Box(P-D*74+Z(48),V(45,9,7),T.Light,Pitch);
            M.Box(A-N*17+Z(64),V(26,43,155),Ink,Turn);
            M.Box(A-N*17+Z(126),V(27,46,7),T.Light,Turn);
            if(I%5==1)
            {
                const float H=Rand(205,461);
                M.Box(A-N*28+Z(H*.5),V(33,49,H),Steel,Turn);
                M.Box(A-N*28+Z(H),V(47,56,31),Ink,Turn);
                M.Box(A-N*28+Z(H-24),V(42,54,16),T.Light,Turn);
            }
            if(I%2==0) Outskirts(P,D,N,I/2);
        }
    }

    // Each covered section has a traceable ceiling and a row of recessed
    // service lights. Only end portals get a deep lintel and number bars.
    void Tunnel(const FVMLevel& L,const FBox& B,int Index)
    {
        const V Size=B.GetSize(),C=B.GetCenter();
        const double Radius=Size.Y*.5,H=B.Min.Z;
        const bool Hall=L.Plan==EVMPlan::Colonnade;
        const uint32 Glow=Index%2?Lamp:T.Light;
        M.Box(C,V(Size.X,Size.Y+62,Size.Z),Carbon);
        M.Box(C+Z(Size.Z*.5),V(Size.X+15,Size.Y+98,12),Steel);
        const int Sections=FMath::Max(2,FMath::RoundToInt(Size.X/313.));
        const double Spacing=Size.X/Sections;
        for(int I=0;I<=Sections;I++)
        {
            const bool Portal=I==0 || I==Sections;
            const V A(B.Min.X+I*Spacing,C.Y,H);
            M.Box(A-Z(8),V(Portal?76:32,Size.Y+92,17),Ink);
            if(!Portal)
            {
                M.Box(A-Z(18),V(24,Size.Y*.66,6),Steel);
                M.Box(A-Z(20),V(19,Size.Y*.52,5),I%3?White:Glow);
            }
            else
            {
                const V Face=A+Z(57);
                M.Box(Face,V(82,Size.Y+54,134),Ink);
                M.Box(Face+Z(36),V(86,Size.Y+61,27),Steel);
                M.Box(Face-Z(47),V(88,Size.Y*.87,11),Glow);
                M.Box(Face,V(92,218,98),Carbon);
                for(int K=0;K<Index+1;K++)
                    M.Box(Face+V(0,(K-Index*.5)*38,2),V(96,17,48),Glow,FRotator(0,0,-24));
            }
            for(int S:{-1,1})
            {
                const V Point=A+V(0,S*Radius,0);
                const V FloorPoint=Point-Z(H-L.Floor(Point));
                if(!Hall)
                {
                    const V Post=(Point+FloorPoint)*.5;
                    const double Height=H-FloorPoint.Z;
                    const double Width=Portal?78:39;
                    M.Box(Post,V(Width,38,Height+18),Carbon);
                    M.Box(Post-V(0,S*18,0),V(Width*.62,8,Height*.83),Steel);
                    M.Box(Post-V(0,S*22,0),V(Width*.22,6,Height*.67),Glow);
                    for(int K:{-1,1}) M.Box(Post+Z(K*Height*.396),V(Width+6,44,17),T.Paint);
                    if(Portal)
                    {
                        const V Tip=Point-V(0,S*104,24);
                        M.Tube(Point-Z(126),Tip,16,16,Steel,6);
                        M.Tube(Point-Z(94),Tip+Z(18),7,7,Glow,6);
                    }
                }
                if(I==Sections) continue;
                const V Q=A+V(Spacing*.5,S*Radius*.71,-5);
                M.Box(Q,V(Spacing,51,17),Ink);
                M.Box(Q-Z(10),V(Spacing-48,24,9),I%3==2?Glow:White);
                if(Hall) continue;
                // Painted guide marks follow the grade inside the tube.
                for(int K=0;K<6;K++)
                {
                    auto Path=[&](double Fraction)
                    {
                        V P=A+V(Spacing*Fraction,S*(Radius-74),0);
                        P.Z=L.Floor(P)+1.1;
                        return P;
                    };
                    const V Start=Path(K/6.),End=Path((K+.87)/6.);
                    Stripe(Start,End,19,Ink);
                    Stripe(Start+Z(.16),End+Z(.16),K==0?12:6,K==0?Glow:T.Paint);
                }
            }
        }
    }

    // Exposed rock caps and tapered growth break up the cliff skyline.
    void Ridge(const FVMLevel& L,V P,V Size)
    {
        Strata(L,P,Size);
        const double W=Size.X*.42,D=Size.Y*.42;
        const int Count=FMath::Clamp(int((Size.X+Size.Y)/372),3,12);
        for(int I=0;I<Count;I++)
        {
            const float Radius=FMath::Min(float(FMath::Min(W,D)*.43),Rand(103,285));
            const double EdgeX=FMath::Max(0.,Size.X*.5-Radius-12.);
            const double EdgeY=FMath::Max(0.,Size.Y*.5-Radius-12.);
            const V Base=P+V(Rand(-EdgeX,EdgeX),Rand(-EdgeY,EdgeY),Size.Z-12);
            const float H=Rand(26,183);
            M.Oval(Base,V(Radius,Radius*.92,H),T.Face,FRotator::ZeroRotator,7,4);
            if(World==0)
            {
                if(I==0 && FMath::Min(W,D)>220) SunTree(Base+Z(H*.59),Rand(471,852));
                else if(I%3==0) Pine(Base+Z(H*.78),Rand(276,672));
                else Sprig(Base+Z(H*.96),Rand(37,77));
            }
            if(World==3) Crystal(Base,Rand(119,471),Radius*.37);
            if(World>=6 && I%2==0) ShoreProp(Base+Z(H*.57),V(0,1,0),Radius*.67f,I);
        }
    }

    void Render(const FVMLevel& L)
    {
        if(World==-1)
        {
            Deck();
            Boundary(V(0,-Y,0),V(1,0,0),2*X);
            Boundary(V(X,0,0),V(0,1,0),2*Y);
            Boundary(V(0,Y,0),V(-1,0,0),2*X);
            Boundary(V(-X,0,0),V(0,-1,0),2*Y);
            Dock(L);
        }
        else
        {
            Ground(L);
            SiteRim(L,V(0,-Y,0),V(1,0,0),2*X);
            SiteRim(L,V(X,0,0),V(0,1,0),2*Y);
            SiteRim(L,V(0,Y,0),V(-1,0,0),2*X);
            SiteRim(L,V(-X,0,0),V(0,-1,0),2*Y);
            Site(L);
            for(int I=0;I<L.Roofs.Num();I++) Tunnel(L,L.Roofs[I],I);
        }
        Skyline();
    }
};
}

void FVMLevel::Generate(int32 Seed,int32 WorldIndex,FVMesh* Art)
{
    const int32 Biome=FMath::Clamp(WorldIndex,-1,VMRegion::LastWorld);
    VMRegion::Layout(*this,Seed,Biome);
    if(Art) BuildArt(Seed,Biome,*Art);
}

void FVMLevel::BuildArt(int32 Seed,int32 WorldIndex,FVMesh& Art) const
{
    const int32 Biome=FMath::Clamp(WorldIndex,-1,VMRegion::LastWorld);
    VMRegion::FBuild Build{Art,FRandomStream(Seed^0x7321a55b),VMRegion::Themes[Biome+1],Biome,float(Bounds.Max.X),float(Bounds.Max.Y)};
    Build.Render(*this);
}

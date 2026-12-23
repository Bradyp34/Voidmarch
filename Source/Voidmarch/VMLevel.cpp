#include "VMLevel.h"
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
    {0x718060,0x899260,0x31454a,0x627466,0xcede78,0xff50fabc}, // Earth
    {0x89879a,0x9d9cad,0x48455b,0x716c84,0xf3ede0,0xffa489ff}, // Moon
    {0xa85538,0xcb7342,0x6e3330,0x9e4936,0xfbc164,Lamp}, // Mars
    {0x86b7c6,0xaadddf,0x215472,0x42879e,0xdef7ff,Cyan}, // Europa
    {0x4c4556,0x645a67,0x322c40,0x514256,0xff9933,0xffff742f}, // Belt
    {0x5c495f,0x755c72,0x39283f,0x52425d,0xffcf86,0xffff469a} // Ruins
};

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

static void Layout(FVMLevel& L,int32 Seed,bool Hub)
{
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
    const int X=Hub?1350:R.RandRange(Size.MinX,Size.MaxX)*100;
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
        if(Side>0)
        {
            Band(L,1,Inner,Outer,0,H);
            Band(L,1,Outer,Y,H,H);
        }
        else
        {
            Band(L,1,-Y,-Outer,H,H);
            Band(L,1,-Outer,-Inner,H,0);
        }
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
    const int Limit=L.Solids.Num()-4+(Store?2:Boss?3:4)+(L.Route==2?2:0);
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
        const bool Plated=World>=4;
        const double Pitch=Plated?220.:167.;
        const int Nx=FMath::Max(1,FMath::RoundToInt((B-A).Size()/Pitch));
        const int Ny=FMath::Max(1,FMath::RoundToInt(Width/Pitch));
        const V U=(B-A)/Nx,V0=Side*(Width/Ny),P=A-Side*(Width*.5);
        const float Slope=FMath::Abs((B-A).GetSafeNormal().Z);
        for(int I=0;I<Nx;I++)
        for(int J=0;J<Ny;J++)
        {
            const V P0=P+U*I+V0*J,Mid=P0+(U+V0)*.5;
            const float Hue=.46f+.21f*FMath::Sin(Mid.X*.0036+Mid.Y*.0022)+.16f*FMath::Sin(Mid.Y*.0049+Mid.Z*.02);
            uint32 Color=Mix(T.Soil,T.Dust,FMath::Clamp(Hue+Rand(-.093,.107)+Slope*.17f,0.f,1.f));
            for(const FBox& Roof:L.Roofs) if(InBox(Mid,Roof,0)) Color=Mix(Color,Carbon,.44f);
            if(Plated)
            {
                M.Quad(P0,P0+U,P0+U+V0,P0+V0,Color);
                const V A0=P0+Z(.08);
                M.Quad(A0,A0+U,A0+U+V0*.013,A0+V0*.013,Carbon);
                M.Quad(A0,A0+U*.013,A0+U*.013+V0,A0+V0,Carbon);
                for(int S:{0,1})
                {
                    const V Corner=P0+U*.067+V0*(S?.92:.067)+Z(.12);
                    M.Quad(Corner,Corner+U*.124,Corner+U*.124+V0*.012,Corner+V0*.012,Steel);
                }
            }
            else
            {
                const V Center=P0+U*Rand(.19,.81)+V0*Rand(.19,.81);
                const V Edge[]={P0,P0+U,P0+U+V0,P0+V0,P0};
                for(int K=0;K<4;++K)
                    M.Tri(Edge[K],Edge[K+1],Center,Mix(Color,K%2?T.Rock:T.Dust,Rand(0,.094)));
                for(int K=0;K<2;++K)
                {
                    const V Q=P0+U*Rand(.21,.85)+V0*Rand(.17,.83)+Z(.2);
                    const V D=U*Rand(.022,.159);
                    M.Tri(Q-D,Q+D,Q+V0*Rand(.015,.069),Mix(Color,T.Rock,Rand(.13,.43)));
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
        if(World!=0 && World!=2)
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

    void Skyline()
    {
        Above();
        if(World==-1 || World==4)
        {
            for(int I=0;I<94;I++)
            {
                V Q=Rad(Rand(0,2*UE_PI))*Rand(4900,9800)+Z(Rand(-840,4020));
                const float H=Rand(50,330);
                if(World==4)
                {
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
            V Q=D*Distance-Z(1370);
            float W=Rand(910,2070);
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
            V P=D*(FMath::Min(X/(FMath::Abs(float(D.X))+.001f),Y/(FMath::Abs(float(D.Y))+.001f))+Rand(540,1360));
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
    void Strata(V P,V Size)
    {
        const double H=Size.Z;
        const bool Frost=World==3;
        const bool Moss=World==0;
        const double Bevel=FMath::Min(53.,.163*FMath::Min(Size.X,Size.Y));
        const int Bands=H>356?7:4;
        const uint32 Cap=Frost?0xc5f6ff:Moss?0x7c9d47:T.Dust;
        TArray<V> Rim;
        for(int J=0;J<4;J++)
        {
            V N=Rad(J*UE_PI*.5),D(-N.Y,N.X,0);
            const double W=J%2?Size.X:Size.Y,L=J%2?Size.Y:Size.X;
            int Steps=FMath::Clamp(int(W/122),2,14);
            for(int I=0;I<=Steps;++I)
            {
                double T0=double(I)/Steps;
                if(I>0 && I<Steps) T0+=Rand(-.28,.28)/Steps;
                V Q=N*(L*.5)+D*((W-2*Bevel)*(T0-.5));
                Rim.Add(Q-N*Rand(0,13));
            }
        }
        TArray<V> Previous,Current;
        Previous.Reserve(Rim.Num()); Current.Reserve(Rim.Num());
        for(int B=0;B<=Bands;B++)
        {
            for(int I=0;I<Rim.Num();I++)
            {
                const double T0=B==0?0:B==Bands?1:(B+Rand(-.25,.25)+.17*FMath::Sin(I*.78))/Bands;
                const V Q=Rim[I];
                double Inset=B==Bands?Rand(8,18):B==0?0:Rand(-8,13);
                Current.Add(P+Q-Q.GetSafeNormal()*Inset+Z(H*T0));
            }
            for(int I=0;I<Rim.Num();I++)
            {
                int J=(I+1)%Rim.Num();
                if(B>0)
                {
                    const uint32 Base=B==Bands?Mix(Cap,T.Face,.36f):B%3==1?T.Rock:T.Face;
                    uint32 C=Mix(Base,Cap,Rand(.02,.19));
                    M.Tri(Previous[I],Previous[J],Current[I],C);
                    M.Tri(Current[I],Previous[J],Current[J],Mix(C,T.Rock,Rand(.04,.33)));
                    if(B%3==2 && I%3==1)
                    {
                        V D=Current[J]-Current[I];
                        V N=V(D.Y,-D.X,0).GetSafeNormal()*6;
                        V A=Current[I]+N,E=Current[J]+N;
                        M.Quad(A-Z(4),E-Z(9),E,A,Frost?Ivory:Mix(C,Cap,.41f));
                    }
                }
                if(B==Bands)
                {
                    M.Tri(Current[I],Current[J],P+Z(H),Mix(Cap,T.Face,Rand(.01,.18)));
                    if(Moss && H>183 && I%3==1)
                    {
                        V Edge=(Current[J]-Current[I]).GetSafeNormal();
                        V Vines=Current[I]+V(Edge.Y,-Edge.X,0)*30;
                        M.Tube(Current[I]-Z(3),Vines,7,4,0x4a6a2a,5);
                        int Count=R.RandRange(4,10);
                        for(int K=0;K<Count;K++)
                        {
                            V End=Vines+Edge*Rand(-5,5)-Z(14);
                            M.Tube(Vines,End,2,2,0x425d26,4);
                            V Tip=Vines+Edge*((K%2?1:-1)*Rand(11,29))-Z(23);
                            uint32 Leaf=Mix(0x466922,0xb7d54d,R.FRand());
                            M.Tri(Vines,End,Tip,Leaf); M.Tri(End,Vines,Tip,Leaf);
                            Vines=End;
                        }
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
            V Q=P+Size*(N*.47+D*Rand(-.43,.43));
            float W=Rand(12,29);
            M.Oval(Q,V(W,W*.8,W*Rand(.58,1.33)),J%2?T.Rock:T.Face,FRotator::ZeroRotator,6,3);
            if(Moss) Sprig(Q+N*14,Rand(18,47));
            if(Frost) Crystal(Q-N*18,Rand(.22,.51)*FMath::Min(H,224.),W*.61f);
        }
        if(H>224)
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

    void Bastion(V P,V Size)
    {
        double H=Size.Z;
        Slab(P,Size*V(1,1,.23),Carbon,Ink,.13,.98);
        Slab(P+Z(.21*H),Size*V(.97,.97,.62),Steel,Ink,.15);
        Slab(P+Z(.83*H),Size*V(1,1,.17),Carbon,Steel,.13);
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
                Plate(Q+Z(H*.47),V(14,Pitch-6,H*.3),J%4?Carbon:T.Paint);
                if(J%4) for(int K=0;K<4;K++)
                    Plate(Q+N*11+Z(H*(.401+.047*K)),V(12,Pitch*.74,8),Ink);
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
            if(Size.Z>=485 && L.Roofs.IsEmpty() && L.Plan!=EVMPlan::Canyon)
            {
                for(int J=I+1;J<L.Solids.Num();J++)
                {
                    const FBox& Other=L.Solids[J];
                    if(Other.Max.Z<484) continue;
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

    void Site(const FVMLevel& L)
    {
        Dressing(L);
        for(int I=4;I<L.Solids.Num();I++)
        {
            const FBox& B=L.Solids[I];
            V P=B.GetCenter()*V(1,1,0), Size=B.GetSize();
            P.Z=Relief(L,B).X;
            Size.Z-=P.Z;
            const bool Natural=World==0 || World==2 || World==3;
            const bool Fort=L.Plan==EVMPlan::Foundry || L.Plan==EVMPlan::Divide || L.Plan==EVMPlan::Colonnade;
            if(Natural && !Fort && Size.Z>530) Ridge(P,Size);
            else if(World==5 && (I%5!=2 || Size.Z>430)) Shrine(P,Size);
            else if(Size.Z>424 && (Fort || !Natural || I%4==0)) Bastion(P,Size);
            else if((Natural && I%4!=0) || (World==1 && I%4==0) || (World==4 && I%6==0))
                Strata(P,Size);
            else if(I%3!=0 && Size.Z>141) Bank(P,Size);
            else Relay(P,Size,I);
        }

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
        const int Digits[]={0x3f,0x06,0x5b,0x4f,0x66,0x6d,0x7d};
        const V Offset[]={V(0,0,41),V(0,21,20),V(0,21,-20),V(0,0,-41),V(0,-21,-20),V(0,-21,20),V::ZeroVector};
        for(int I=0;I<2;I++) for(int J=0;J<7;J++)
        {
            if((Digits[I?World+1:0]&(1<<J))==0) continue;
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
        for(int I=1;I<4;I++)
        {
            Ring(L.Stations[I]+Z(.52),131,12,T.Paint,24,.035f);
            Ring(L.Stations[I]+Z(.55),118,5,Ink,24,.035f);
        }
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
            for(int J=4;J<L.Solids.Num();J++) if(InBox(P+N*10,L.Solids[J],-12))
            {
                Filled=true;
                break;
            }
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
            if(I%2==0)
            {
                const float H=Rand(157,410);
                M.Oval(P-N*422-Z(87),V(360,332,H),T.Rock,Turn,7,5);
                if(World==0) Pine(P-N*321,Rand(362,873));
                if(World==3) Crystal(P-N*233,Rand(188,503),104);
                if(World==5) Obelisk(P-N*368,Rand(402,776));
            }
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
    void Ridge(V P,V Size)
    {
        Strata(P,Size);
        const double W=Size.X*.42,D=Size.Y*.42;
        const int Count=FMath::Clamp(int((Size.X+Size.Y)/372),3,12);
        for(int I=0;I<Count;I++)
        {
            const V Base=P+V(Rand(-W,W),Rand(-D,D),Size.Z-12);
            const float Radius=FMath::Min(float(FMath::Min(W,D)*.43),Rand(103,285));
            const float H=Rand(26,183);
            M.Oval(Base,V(Radius,Radius*.92,H),T.Face,FRotator::ZeroRotator,7,4);
            if(World==0)
            {
                if(I%3==0) Pine(Base+Z(H*.78),Rand(276,672));
                else Sprig(Base+Z(H*.96),Rand(37,77));
            }
            if(World==3) Crystal(Base,Rand(119,471),Radius*.37);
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
    const int32 Biome=FMath::Clamp(WorldIndex,-1,5);
    VMRegion::Layout(*this,Seed,Biome<0);
    if(Art) BuildArt(Seed,Biome,*Art);
}

void FVMLevel::BuildArt(int32 Seed,int32 WorldIndex,FVMesh& Art) const
{
    const int32 Biome=FMath::Clamp(WorldIndex,-1,5);
    VMRegion::FBuild Build{Art,FRandomStream(Seed^0x7321a55b),VMRegion::Themes[Biome+1],Biome,float(Bounds.Max.X),float(Bounds.Max.Y)};
    Build.Render(*this);
}

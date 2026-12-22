#include "VMGun.h"
#include "VMAbilityPose.h"
#include "VMAbility.h"
#include "VMWeaponPose.h"
#include "VMesh.h"
#include "VMExtras.h"

namespace VMArmory
{
using V = FVector;
using R = FRotator;
constexpr uint32 Black = 0x19202A, Rubber = 0x2C3441, Alloy = 0x495A69, Steel = 0x7E909C;
constexpr uint32 White = 0xE1E0D4, Brass = 0xC68A45;

// Chamfered hard-surface plate. Bevel strips and corner triangles have their own normals.
void Plate(FVMesh& M, V C, V Size, uint32 Color, double Bevel = .18, R Rotation = R::ZeroRotator)
{
    V H = Size * .5;
    const FQuat Q = Rotation.Quaternion();
    const double B = FMath::Min(Bevel, H.GetMin() * .9);
    auto Point = [&](int A, int I, int J, int K)
    {
        V P = H - V(B);
        P[A] += B;
        return C + Q.RotateVector(P * V(I,J,K));
    };
    for (int I : {-1,1}) for (int J : {-1,1}) for (int K : {-1,1})
    {
        const int D = I * J * K;
        V X = Point(0,I,J,K), Y = Point(1,I,J,K), Z = Point(2,I,J,K);
        if (D > 0) M.Tri(X,Y,Z,Color); else M.Tri(Z,Y,X,Color);
        if (D < 0) continue;
        // One endpoint per edge, alternating with corner parity.
        M.Quad(Y,X,Point(0,I,J,-K),Point(1,I,J,-K),Color);
        M.Quad(Z,Y,Point(1,-I,J,K),Point(2,-I,J,K),Color);
        M.Quad(X,Z,Point(2,I,-J,K),Point(0,I,-J,K),Color);
        if (K == 1) M.Quad(X,Point(0,I,-J,K),Point(0,I,-J,-K),Point(0,I,J,-K),Color);
        if (I == 1) M.Quad(Y,Point(1,I,J,-K),Point(1,-I,J,-K),Point(1,-I,J,K),Color);
        if (J == 1) M.Quad(Z,Point(2,-I,J,K),Point(2,-I,-J,K),Point(2,I,-J,K),Color);
    }
}

void Rail(FVMesh& M, float From, float To, float Z)
{
    Plate(M,{(From+To)/2,0,Z-.25},{To-From,2.7,.5},Black,.08);
    for (float X = From+.45f; X<To-.2f; X+=1.18f)
        Plate(M,{X,0,Z+.12},{.76,3.2,.39},Alloy,.095);
}

void Ring(FVMesh& M, double X, double Radius, double Width, double Depth, uint32 Color)
{
    constexpr int N = 48;
    for (int I=0; I<N; ++I)
    {
        const double A = UE_DOUBLE_TWO_PI * I / N, B = UE_DOUBLE_TWO_PI * (I+1) / N;
        V U(0,FMath::Cos(A),FMath::Sin(A)), W(0,FMath::Cos(B),FMath::Sin(B));
        V L(X-Depth*.5,0,0), H(X+Depth*.5,0,0);
        const double Outer = Radius+Width;
        M.Quad(L+U*Outer,L+W*Outer,H+W*Outer,H+U*Outer,Color);
        M.Quad(L+U*Radius,H+U*Radius,H+W*Radius,L+W*Radius,Color);
        M.Quad(L+U*Radius,L+W*Radius,L+W*Outer,L+U*Outer,Color);
        M.Quad(H+U*Radius,H+U*Outer,H+W*Outer,H+W*Radius,Color);
    }
}

// Keep the alignment probes on the modeled rings, including the longer rail optic.
constexpr double RearRingX(int Frame) { return Frame==2 ? -2.17 : -.31; }
constexpr double FrontRingX(int Frame) { return Frame==2 ? 3.3 : 1.5; }

void Optic(FVMesh& M, FVMesh& Dot, int Frame, uint32 Tint)
{
    const double Rear=RearRingX(Frame), Front=FrontRingX(Frame);
    const uint32 Glow=(Tint & 0xFFFFFFu) | 0x48000000u;
    Plate(M,{.4,0,-4.66},{7.4,5.35,1.18},Black,.32);
    Plate(M,{.1,0,-4.16},{5.4,4.84,.72},Alloy);
    Plate(M,{-3.36,0,-4.59},{.06,1.93,.21},Glow,.02);

    // Cross sections in the sight plane, wound counterclockwise from the rear.
    // The aperture stays open. Each lip, outer bezel and light baffle follows
    // the same profile from the rear probe to the front probe.
    TArray<V,TInlineAllocator<24>> Profile;
    switch(Frame)
    {
    case 0: // Ceramic, clipped-corner reflex window
        Profile={{0,4.28,-2.6},{0,4.28,2.5},{0,3.24,3.54},{0,-3.24,3.54},
                 {0,-4.28,2.5},{0,-4.28,-2.6},{0,-3.28,-3.6},{0,3.28,-3.6}};
        break;
    case 1: // Wide, low sight over a pair of barrels
        Profile={{0,5.37,.15},{0,3.58,3.16},{0,-3.58,3.16},
                 {0,-5.37,.15},{0,-3.25,-3.55},{0,3.25,-3.55}};
        break;
    case 3: // High crown above a flared base
        Profile={{0,4.82,-1.49},{0,2.14,3.36},{0,.94,4.03},{0,-.94,4.03},
                 {0,-2.14,3.36},{0,-4.82,-1.49},{0,-4.56,-2.66},{0,-3.22,-3.59},
                 {0,3.22,-3.59},{0,4.56,-2.66}};
        break;
    case 4: // Diamond with truncated tips
        Profile={{0,4.81,-.62},{0,4.81,.62},{0,.89,4.25},{0,-.89,4.25},
                 {0,-4.81,.62},{0,-4.81,-.62},{0,-1.56,-3.57},{0,1.56,-3.57}};
        break;
    case 5: // Reinforced arch
        for(int I=0;I<=16;++I)
        {
            const double A=I*UE_DOUBLE_PI/16.;
            Profile.Add(V(0,4.1*FMath::Cos(A),3.86*FMath::Sin(A)));
        }
        Profile.Add(V(0,-4.1,-3.58)); Profile.Add(V(0,4.1,-3.58));
        break;
    }

    if(Frame==2)
    {
        Ring(M,(Front+Rear)*.5,3.77,.45,Front-Rear,Black);
        Ring(M,.47,4.17,.25,4.15,Alloy);
        Ring(M,Rear,3.77,.39,.14,Steel);
        Ring(M,Rear-.04,3.70,.28,.13,Rubber);
        Ring(M,Rear-.12,3.83,.028,.04,Brass);
        Ring(M,Front,3.69,.46,.14,Rubber);
        // Low turrets and quarter marks on the long-range instrument.
        M.Tube({.4,0,4.01},{.4,0,4.87},.94,.94,Black,16);
        M.Tube({.4,0,4.74},{.4,0,4.85},1,1,Brass,16);
        for(int I=0;I<24;++I)
        {
            const R Turn(0,0,15.*I);
            M.Box(Turn.RotateVector({Rear-.16,3.76,0}),{.05,I%6?.14:.45,.049},I%6?Steel:White,Turn);
        }
    }
    else
    {
        auto Bezel=[&](double X,double Depth,double Outer,double Inner,uint32 Color)
        {
            V A(X-.5*Depth,0,0), B(X+.5*Depth,0,0);
            V P=Profile.Last();
            for(V Q:Profile)
            {
                M.Quad(A+P*Outer,A+Q*Outer,B+Q*Outer,B+P*Outer,Color);
                M.Quad(A+P*Inner,B+P*Inner,B+Q*Inner,A+Q*Inner,Color);
                M.Quad(A+P*Inner,A+Q*Inner,A+Q*Outer,A+P*Outer,Color);
                M.Quad(B+P*Inner,B+P*Outer,B+Q*Outer,B+Q*Inner,Color);
                P=Q;
            }
        };
        constexpr uint32 Trim[]={White,0xCD703A,Steel,0x85A952,0x916FBD,0xCE913A};
        Bezel((Front+Rear)*.5,Front-Rear,1.132,1.013,Black);
        Bezel(Front,.15,1.16,1.,Rubber);
        Bezel(Rear,.22,Frame==5?1.23:1.16,1.,Frame==5?Alloy:Black);
        Bezel(Rear-.127,.066,1.126,1.087,Trim[Frame]);
        Bezel(Rear-.129,.071,1.047,1.002,Alloy);
    }

    for(int S : {-1,1})
    {
        switch(Frame)
        {
        case 0:
            Plate(M,{.45,4.88*S,-1.45},{3.06,.89,2.94},White,.29);
            Plate(M,{-1.08,4.86*S,-1.48},{.14,.53,1.83},Black,.055);
            M.Box({-1.17,4.87*S,-1.08},{.07,.21,.67},Glow);
            break;
        case 1:
            Plate(M,{.58,4.57*S,-2.45},{3.24,1.36,3.93},Rubber,.28,R(0,0,29*S));
            for(int I=0;I<2;++I)
                M.Tube({-1.11,(4.31+.53*I)*S,-3.01+.95*I},{-.9,(4.31+.53*I)*S,-3.01+.95*I},.32,.32,Brass,10);
            break;
        case 2:
            M.Tube({.4,4.07*S,0},{.4,5.06*S,0},.98,.98,Rubber,16);
            M.Tube({.4,4.83*S,0},{.4,4.95*S,0},1,1,Steel,16);
            break;
        case 3:
            M.Tube({-.81,4.75*S,-2.86},{1.8,4.75*S,-2.86},.82,.68,Black,12);
            M.Tube({-.91,4.75*S,-2.86},{-.79,4.75*S,-2.86},.47,.47,Glow,12);
            Plate(M,{.5,3.51*S,-3.93},{2.32,2.98,1.04},Alloy,.27);
            break;
        case 4:
            Plate(M,{.41,5.46*S,0},{2.58,1.07,1.85},Rubber,.29);
            M.Box({-.92,5.49*S,0},{.11,.21,1.13},Glow);
            Plate(M,{.38,3.83*S,-2.79},{2.84,.65,4.64},Steel,.19,R(0,0,47*S));
            break;
        case 5:
            Plate(M,{.41,4.79*S,-1.73},{3.35,1.25,4.62},Black,.3);
            for(int I=0; I<3; ++I) M.Box({-1.29,4.79*S,-.72-.62*I},{.08,.84,.24},Brass,R(0,0,22*S));
            Plate(M,{.2,3.08*S,-4.12},{3.25,4.08,1.09},Alloy,.18);
            break;
        }
    }

    // Black-backed luminous strokes stay readable against sky and dark cover.
    // A common centered pin remains unobstructed inside every pattern.
    constexpr uint32 Ink[]={0xFFFF4D27,0xFFFF8035,0xFFFF6333,0xFFAAFF57,0xFF7CF0FF,0xFFFF672B};
    Dot.Tube({.04,0,0},{.06,0,0},.122,.122,Black,16);
    Dot.Tube({0,0,0},{.015,0,0},.080,.080,Ink[Frame],16);
    auto Stroke=[&](double Y1,double Z1,double Y2,double Z2,double Width=.065)
    {
        V A(0,Y1,Z1), B(0,Y2,Z2);
        const V N=(V::ForwardVector^(B-A)).GetSafeNormal();
        const V Back(.03,0,0), Edge=N*(Width*.5+.023), Core=N*(Width*.5);
        Dot.Quad(A+Back-Edge,A+Back+Edge,B+Back+Edge,B+Back-Edge,Black);
        Dot.Quad(A-Core,A+Core,B+Core,B-Core,Ink[Frame]);
    };
    for(int S:{-1,1})
    {
        if(Frame==0) Stroke(.34*S,0,.79*S,0);
        if(Frame==1) for(int Z:{-1,1}) Stroke(1.06*S,.56*Z,1.41*S,0,.084);
        if(Frame==2)
        {
            Stroke(.26*S,0,1.18*S,0,.044);
            Stroke(0,.25*S,0,.72*S,.041);
        }
        if(Frame==3) Stroke(.27*S,-.23,.66*S,-.53);
        if(Frame==4) for(int Z:{-1,1}) Stroke(.17*S,.54*Z,.54*S,.17*Z,.056);
        if(Frame==5) Stroke(.32*S,0,.98*S,0,.08);
    }
    if(Frame==0) Stroke(0,-.33,0,-.57);
    if(Frame==2) for(int I=0;I<3;++I) Stroke(-.19+.04*I,-.9-.31*I,.19-.04*I,-.9-.31*I,.04);
    if(Frame==3) Stroke(0,.35,0,.77);
    if(Frame==5) for(int I=0;I<3;++I) Stroke(-.48+.12*I,-.52-.39*I,.48-.12*I,-.52-.39*I);
}

void Chassis(FVMesh& M,FVMesh& Bolt,FVMesh& Cell,int Frame,uint32 Paint,uint32 Tint)
{
    constexpr uint32 Accent[]={White,0xC0633B,0x85AFC2,0xAFC76A,0xAB8CD1,0xEBAD3A};
    const uint32 Mark=Accent[Frame], Glow=(Tint & 0xFFFFFFu) | 0x69000000u;
    const bool SideLoad=Frame==2 || Frame==3;
    // A common action and trigger datum leave the support side open for the
    // rail cartridge and the needle clip. The face of the bolt travels aft.
    Plate(M,{-5.1,0,-10},{10.8,6.57,7.84},Rubber,.77);
    Plate(M,{8.2,SideLoad?.84:0.,-10},{16.8,SideLoad?6.18:7.79,8.11},Alloy,.73);
    Plate(M,{-2.32,0,-7.91},{17.32,7.3,4.29},Paint,.74);
    Plate(M,{11.14,.03,-6.96},{10.1,7.64,2.58},Paint,.43);
    if(Frame==0 || Frame==2 || Frame==5) Rail(M,-9.3,15.5,-5.54);
    else
    {
        Plate(M,{2.2,0,-5.52},{25.4,3.48,.72},Rubber,.18);
        for(int S:{-1,1}) M.Box({1,1.33*S,-5.14},{21.99,.17,.1},Glow);
    }
    // Grip tang, textured backstrap and trigger guard.
    Plate(M,{-4.4,0,-17.95},{4.7,4.22,11.25},Black,.77,R(-13,0,0));
    Plate(M,{2.6,0,-18.89},{8.45,1.6,1.08},Alloy,.32);
    M.Tube({3.1,0,-13.6},{2.23,0,-17.2},.57,.48,Brass,8);
    Plate(M,{-5.43,0,-23.16},{5.44,4.51,1.36},Frame%2?Mark:Alloy,.31,R(-13,0,0));
    for(int S:{-1,1})
    {
        Plate(M,{-4.7,2.11*S,-18.37},{3.77,.33,7.49},Frame==1?0x784637:Rubber,.15,R(-13,0,0));
        for(int I=0;I<3+Frame%3;++I)
            M.Box({-4.21-.23*I,2.31*S,-16.92-1.01*I},{2.56,.1,.35},I==0?Mark:Black,R(Frame%2?-18:11,0,0));
        Plate(M,{-3.74,S*3.54,-8.52},{12.36,.62,3.34},Rubber,.25);
        Plate(M,{-3.82,S*3.86,-8.36},{11.67,.32,2.18},Black,.13);
        Plate(Bolt,{-2.05,S*4.05,-8.39},{7.19,.32,1.51},Steel,.12);
        Plate(Bolt,{.96,S*4.26,-8.39},{1.14,.55,1.29},Frame%2?Brass:Mark,.18);
        for(int I=0;I<2+Frame%3;++I)
            M.Box({-4.86+I*1.08,4.23*S,-8.39},{.51,.12,1.08},I==0?Tint:Black,R(-19,0,0));
        Plate(M,{-6,S*3.3,-11.31},{8,.74,1.84},Black,.18);
        for(int I=0;I<5;++I)
            M.Box({-8.4+1.07*I,S*3.704,-11.36},{.43,.14,1.22},I<=Frame?Mark:Steel,R(-25,0,0));
        for(double X:{-9.42,1.85})
        {
            M.Tube({X,3.51*S,-7.85},{X,4.05*S,-7.85},.44,.44,Black,12);
            M.Tube({X,4.05*S,-7.85},{X,4.14*S,-7.85},.26,.26,Steel,6);
        }
    }
    // Shoulder profiles and rear-facing status panels read from above the grip.
    if(Frame==0 || Frame==1 || Frame==5)
    {
        const bool Heavy=Frame==5;
        Plate(M,{-17,0,-10.9},{15,Heavy?7.3:5.4,Heavy?8.4:6.83},Rubber,.93);
        Plate(M,{-23.54,0,-11.71},{2.32,Heavy?7.8:6.21,10.39},Black,.62);
        Plate(M,{-16.4,0,-8.23},{12.74,Heavy?7.64:5.97,3.09},Frame==1?0x794435:Paint,.62);
        for(int S:{-1,1})
        {
            Plate(M,{-13.05,S*(Heavy?4.02:3.16),-9.59},{6,.92,4.23},Black,.34,R(-17,0,0));
            for(int I=0;I<3;++I)
                M.Box({-14.58+I*1.48,S*(Heavy?4.51:3.65),-9.56},{.7,.12,2.42},I==1?Mark:Steel,R(-24,0,0));
        }
    }
    else
    {
        // Open, twin-strut or telescoping stock.
        for(int S:{-1,1})
            M.Tube({-22.5,1.78*S,-12.8},{-8.6,2.38*S,-10.5},.88,1.27,Alloy,10);
        Plate(M,{-22.11,0,-11.88},{2.64,5.86,9.96},Black,.57,R(-9,0,0));
        Plate(M,{-15.1,0,-8.04},{13.04,4.81,2.49},Paint,.62);
        Plate(M,{-14.35,0,-8.96},{2.26,4.2,5.89},Rubber,.44,R(23,0,0));
    }
    Plate(M,{-10.7,0,-6.82},{2.15,6.15,2.51},Black,.38);
    Plate(M,{-11.83,0,-6.31},{.18,4.63,.91},Alloy,.07);
    const int Lights=Frame==1?2:Frame==3?3:Frame==4?1:5;
    for(int I=0;I<Lights;++I)
        M.Box({-11.97,4.*((I+.5)/Lights-.5),-6.29},{.09,3.21/Lights,.39},I==4?Steel:Glow);

    // Each magazine's local origin is its load socket, shared with the hand
    // animation. Only the fixed jaws live on the receiver.
    switch(Frame)
    {
    case 0: // Curved stack, polymer shoe and capacity witness slots
        Plate(M,{10,0,-14.27},{8.36,6.21,2.22},Black,.42);
        Plate(Cell,{0,0,3},{6.78,4.76,7.2},Alloy,.51);
        // The exposed spine faces the player as the magazine tilts out.
        Plate(Cell,{-3.4,0,3.06},{.32,3.2,5.4},Rubber,.14);
        for(int I=0;I<3;++I)
            Cell.Box({-3.58,0,1.64+I*1.32},{.12,1.85,.55},I==2?Tint:Steel);
        for(int S:{-1,1})
            Cell.Tube({-2.94,1.14*S,6.28},{2.92,1.14*S,6.28},.82,.75,Brass,10);
        Plate(Cell,{.63,0,-2.8},{6.72,4.74,6.28},Rubber,.48,R(11,0,0));
        Plate(Cell,{1.49,0,-6.88},{7.23,5.16,3.42},Paint,.38,R(14,0,0));
        Plate(Cell,{1.94,0,-8.49},{7.58,5.41,.91},Black,.22,R(14,0,0));
        for(int S:{-1,1})
        {
            Plate(Cell,{.29,2.38*S,-1.78},{1.51,.28,7.39},Black,.12,R(8,0,0));
            for(int I=0;I<5;++I) Cell.Box({-.04+.16*I,2.56*S,.48-1.12*I},{.76,.13,.42},I<3?Glow:Steel);
        }
        break;
    case 1: // Brass pair carried together on a transverse saddle
        Plate(M,{11,0,-14.41},{10.32,8.44,2.38},Black,.42);
        // The pump and the supporting palm share the entire 4.8 cm stroke.
        // At full travel its rear edge clears the carrier and retaining jaws.
        Plate(Bolt,{26.72,0,-13},{12.18,8.92,4.1},Black,.62);
        Plate(Cell,{0,0,-1.66},{8.95,8.21,1.38},Alloy,.32);
        Plate(Cell,{0,0,-2.48},{5.82,7.46,.94},Paint,.29);
        for(int S:{-1,1})
        {
            const double Y=2.01*S;
            Plate(M,{11,4.13*S,-14.96},{7.52,.73,2.55},Paint,.26);
            for(int I=0;I<6;++I)
                Plate(Bolt,{21.76+1.97*I,S*4.37,-12.8},{1.38,.96,3.6},I==4?Paint:0x784637,.34);
            Cell.Tube({-4.5,Y,0},{4.5,Y,0},1.85,1.85,Brass,20);
            Cell.Tube({-2.07,Y,0},{3.76,Y,0},1.88,1.88,0xA53B24,20);
            Cell.Tube({-4.62,Y,0},{-4.06,Y,0},1.98,1.98,Brass,20);
            Cell.Tube({-4.74,Y,0},{-4.62,Y,0},.83,.83,Black,12);
            Cell.Tube({-4.81,Y,0},{-4.74,Y,0},.54,.54,Steel,12);
        }
        break;
    case 2: // Conductive sabot in a forked lateral cradle
        for(int S:{-1,1})
            Plate(M,{10,-3.39,-10.5+2.32*S},{14.92,3.26,.82},Rubber,.24);
        Cell.Tube({-7,0,0},{7,0,0},1.86,1.86,Steel,16);
        Cell.Tube({-4.99,0,0},{5.1,0,0},1.9,1.9,Black,16);
        for(double X:{-6.8,-5.48,4.55,5.88})
            Cell.Tube({X,0,0},{X+.68,0,0},2,2,Brass,16);
        for(int S:{-1,1}) Cell.Box({0,-1.78,.72*S},{8.61,.28,.34},Glow);
        Cell.Tube({-7.07,0,0},{-7,0,0},1.04,1.04,Tint,12);
        break;
    case 3: // Luminous ampoules, dark ferrules and a common retaining clip
        Plate(M,{11,-3.53,-7.72},{10.73,4.13,1.77},Rubber,.4);
        Plate(Cell,{0,0,-3.86},{10.13,3.48,1.29},Paint,.31);
        Plate(Cell,{0,.98,.07},{9.83,1.11,7.83},Alloy,.29);
        for(int I=-1;I<=1;++I)
        {
            const double X=3.31*I;
            Cell.Tube({X,0,-3.52},{X,0,3.61},1.35,1.35,(Tint&0xFFFFFFu)|0x22000000u,16);
            Cell.Tube({X,0,3.31},{X,0,4.5},1.54,1.54,Brass,16);
            Cell.Tube({X,0,-3.58},{X,0,-2.84},1.55,1.55,Black,16);
            Cell.Box({X-.33,-1.31,.37},{.23,.13,5.06},Tint);
        }
        Cell.Box({0,-1.49,-1.66},{9.72,.48,.63},Black);
        break;
    case 4: // Bayonet-lock power coupler and segmented emitter
        M.Tube({10,0,-14.59},{10,0,-12.41},4.19,4.22,Rubber,20);
        Cell.Tube({0,0,-5},{0,0,5},3.23,3.23,Glow,24);
        Cell.Tube({0,0,-5},{0,0,-3.39},3.7,3.7,Paint,24);
        Cell.Tube({0,0,2.47},{0,0,4.16},3.63,3.63,Steel,24);
        for(int I=0;I<6;++I)
        {
            const R Turn(0,60.*I,0);
            Plate(Cell,Turn.RotateVector({3.26,0,-.51}),{.79,1.52,6.44},Black,.24,Turn);
            Cell.Box(Turn.RotateVector({3.68,0,-1.71}),{.13,.56,1.88},Tint,Turn);
        }
        break;
    case 5: // Indexed drum with a brass timing mark on its end cap
        Plate(M,{11,0,-14.28},{11.83,8.52,2.75},Black,.57);
        Cell.Tube({0,-4.51,0},{0,4.51,0},6.2,6.2,Rubber,24);
        for(int S:{-1,1})
        {
            Cell.Tube({0,4.5*S,0},{0,5.01*S,0},5.74,5.74,Paint,24);
            Cell.Tube({0,5.01*S,0},{0,5.22*S,0},4.54,4.54,Black,24);
            Cell.Tube({0,5.22*S,0},{0,5.59*S,0},1.57,1.57,Steel,12);
            Cell.Tube({0,5.22*S,3.14},{0,5.51*S,3.14},.91,.91,Brass,12);
            for(int I=0;I<4;++I)
                Cell.Box(R(90.*I,0,0).RotateVector({5.11,S*5.08,0}),{.64,.18,.72},Glow,R(90.*I,0,0));
        }
        break;
    }
}

V ForeEnd(FVMesh& M, int Frame, uint32 Paint, uint32 Tint)
{
    constexpr double Length[] = {49,42,62,43,48,45};
    const double L = Length[Frame];
    const V Axis(0,0,-9.7);
    auto Sleeve = [&](double Start,double Stop,double Radius,uint32 Material)
    {
        M.Tube(Axis+V(Start,0,0),Axis+V(Stop,0,0),Radius,Radius,Material,20);
    };
    // Stagger the handguard's rear edge to clear lateral reloads.
    const double StartX=Frame==2?17.18:Frame==3?16.19:14.95;
    Plate(M,{(StartX+32.25)*.5,0,-10.4},{32.25-StartX,6.24,6.8},Rubber,.91);
    const uint32 Port=0x080D14;
    const uint32 Glow=(Tint&0xFFFFFFu)|0x52000000u;
    if(Frame==0)
    {
        // Long vented ceramic handguard, exposed gas block and stepped brake.
        Plate(M,{25.8,0,-9.15},{21.6,6.8,6.15},Paint,.95);
        Rail(M,15.8,36.5,-5.72);
        for(int S : {-1,1})
        {
            Plate(M,{25.13,S*3.42,-9.15},{17.95,.31,3.77},Black,.12);
            for(int I=0;I<7;++I)
                Plate(M,{17.88+2.41*I,S*3.6,-9.15},{1.2,.4,3.75},Alloy,.19,R(-24,0,0));
            M.Box({25.3,S*3.64,-10.38},{17.5,.2,.18},Tint);
        }
        Sleeve(34,47,1.48,Steel);
        Sleeve(36,39.15,2.82,Black);
        Sleeve(39.15,39.73,2.73,Tint);
        Sleeve(39.73,40.49,2.73,Alloy);
        Sleeve(44,L-.06,2.22,Black);
        Sleeve(L-.06,L,1.42,Port);
        for(int S:{-1,1}) M.Box({31.69,2.31*S,-6.03},{5.36,.41,.15},Black);
        for(int I=0;I<3;++I) Sleeve(44.16+I*1.3,44.89+I*1.3,2.48,Alloy);
    }
    if(Frame==1)
    {
        for(int S : {-1,1})
        {
            V P(0,S*2.55,-8.53);
            M.Tube(P+V(15.1,0,0),P+V(L,0,0),2.51,2.38,Alloy,20);
            M.Tube(P+V(16,0,0),P+V(24,0,0),2.7,2.62,Paint,20);
            M.Tube(P+V(38,0,0),P+V(38.89,0,0),2.58,2.58,Tint,20);
            M.Tube(P+V(39,0,0),P+V(L-.06,0,0),2.67,2.67,Black,20);
            M.Tube(P+V(L-.06,0,0),P+V(L,0,0),1.93,1.93,Port,20);
            Plate(M,{26.62,S*2.55,-6.11},{11.83,1.31,.71},Rubber,.19);
            for(int I=0;I<3;++I) M.Box({22.88+1.42*I,S*2.55,-5.69},{.72,1.06,.15},I==0?Glow:Brass);
        }
    }
    if(Frame==2)
    {
        Sleeve(18,L,1.12,Tint);
        for(int S : {-1,1})
        {
            Plate(M,{38.6,S*2.6,-9.74},{42.6,2.48,4.39},Alloy,.51);
            Plate(M,{37.5,S*2.6,-7.47},{40.4,2.44,.84},Paint,.32);
            Plate(M,{39.4,S*3.8,-9.61},{33,.38,1.02},Black,.18);
            Plate(M,{24.41,2.66*S,-6.77},{11.94,1.31,.84},Black,.16);
            M.Box({24.48,2.66*S,-6.29},{10.21,.36,.17},Glow);
            for(int I=0;I<7;++I)
                Plate(M,{32.68+3.74*I,S*2.65,-9.7},{1.85,3,6.59},I==6?Tint:Black,.45);
        }
        Sleeve(57,L-.06,3.21,Black);
        Sleeve(L-.06,L,1.21,Port);
        Sleeve(59,60,3.36,Steel);
    }
    if(Frame==3)
    {
        // Three luminous reservoirs lead to three slender injector tubes.
        for(int I=0;I<3;++I)
        {
            V P(0,(I-1)*3.3,I==1?-7.21:-9.63);
            M.Tube(P+V(16.19,0,0),P+V(33,0,0),1.66,1.66,Glow,16);
            M.Tube(P+V(29,0,0),P+V(35,0,0),2.19,1.64,Paint,16);
            M.Tube(P+V(35,0,0),P+V(L-.06,0,0),1.54,.67,Steel,16);
            M.Tube(P+V(L-.06,0,0),P+V(L,0,0),.46,.46,Tint,12);
            M.Tube(P+V(34,0,0),P+V(35.61,0,0),1.77,1.63,Brass,16);
            for(int J=0;J<4;++J)
                M.Tube(P+V(16.3+J*3.3,0,0),P+V(17.91+J*3.3,0,0),1.97,1.97,Black,16);
        }
    }
    if(Frame==4)
    {
        Sleeve(15,41,3.19,Glow);
        for(int I=0;I<6;++I) Sleeve(15.3+4.3*I,18+4.3*I,4.33,Black);
        for(int S : {-1,1})
        {
            Plate(M,{30,S*4.38,-9.66},{28,1.41,4.14},Paint,.62);
            Plate(M,{39,S*4.29,-9.66},{18,2.03,2.1},Steel,.58);
            Plate(M,{43,S*4.3,-9.66},{10.1,1.37,3.8},Black,.58);
            Plate(M,{44,S*4.26,-9.65},{7.89,2.27,1.48},Glow,.43);
            Plate(M,{29.33,S*4.46,-6.82},{20.1,1.42,1.91},Black,.38,R(0,0,-23*S));
            M.Box({29.56,4.22*S,-5.95},{15.74,.57,.16},Glow,R(0,0,-23*S));
        }
    }
    if(Frame==5)
    {
        Sleeve(15,L,4.92,Alloy);
        Sleeve(19,34,5.46,Paint);
        for(int I=0;I<6;++I) Sleeve(20+I*2.4,21.5+I*2.4,5.88,Black);
        Sleeve(37,39.7,5.88,Black);
        Sleeve(39.7,40.28,5.67,Tint);
        Sleeve(40.28,L-.06,5.84,Rubber);
        Sleeve(L-.06,L,4.52,Port);
        for(int S:{-1,1})
        {
            Plate(M,{26.5,4.04*S,-5.94},{18.8,1.26,2.18},Paint,.31,R(0,0,-42*S));
            for(int I=0;I<4;++I)
                M.Box({29.2+1.57*I,4.52*S,-5.51},{.81,.11,1.52},Black,R(0,0,-42*S));
        }
    }
    return {L,0,-9.7};
}

void Glove(FVMesh& M, bool Left, uint32 Paint)
{
    constexpr uint32 Hide = 0x393E48, Pads = 0x5E6872;
    if(Left)
    {
        // Local origin at center of support grip.
        M.Oval({-1.25,-3.62,-1.78},{5.65,2.72,4.06},Hide,R(17,0,0));
        M.Oval({-4.07,-4.88,-3.81},{3.57,3.69,3.58},Rubber);
        Plate(M,{-1.91,-5.88,-1.48},{6.3,1.47,4.13},Pads,.56,R(13,0,6));
        Plate(M,{-1.98,-6.61,-1.49},{4.4,.51,1.19},Black,.24,R(13,0,6));
        Plate(M,{-2.35,-6.91,-1.57},{2.11,.14,.51},Paint,.07,R(13,0,6));
        // Thumb braces the near side of the fore-end above the fingers.
        M.Oval({-2.9,-4.13,1.1},{3.86,1.71,1.74},Hide,R(40,0,0));
        M.Oval({.52,-4.41,3.34},{3.35,1.45,1.4},Rubber,R(11,0,0));
        Plate(M,{.68,-5.73,3.37},{2.91,.54,1.43},Pads,.21,R(11,0,0));
        for(int I=0;I<4;++I)
        {
            const double X = 3.34-I*2.2, Z = I==3?-.53:0;
            M.Oval({X,-1.23,-3.95},{1.19,3.09,1.48},Hide,R(0,-5,8));
            M.Oval({X,2.64,-3.48+Z},{1.12,2.53,1.3},Rubber,R(0,0,-31));
            M.Oval({X-.23,4,-1.24+Z},{1.1,1.12,2.13},Hide,R(6,0,3));
            Plate(M,{X,4.92,-1.43+Z},{1.6,.42,1.41},Black,.19);
        }
    }
    else
    {
        M.Oval({-4,3.14,-18.47},{5.88,2.83,5.68},Hide);
        M.Oval({-7.3,3.82,-20.31},{4.77,3.84,3.95},Rubber);
        M.Oval({-4,-2.49,-15.5},{4.26,1.53,1.45},Hide,R(16,0,0));
        M.Oval({1.1,1.28,-15.28},{2.34,2.36,1.13},Rubber);
        for(int I=0;I<3;++I)
        {
            M.Oval({-1.14-I*.41,-.12,-17.28-I*2.16},{1.41,3.42,1.21},Rubber);
            M.Oval({-2.57-I*.41,-2.93,-17.28-I*2.16},{2.07,1.16,1.09},Hide);
        }
    }
}

void SleeveMesh(FVMesh& M, uint32 Paint,uint32 Tint)
{
    auto Cuff = [&](double X,double End,float A,float B,uint32 C)
    {
        M.Tube({X,0,0},{End,0,0},A,B,C,16);
    };
    Cuff(0,30,6.76,3.72,Rubber);
    Cuff(4.5,18.7,6.9,5.66,Alloy);
    Cuff(18.7,19.85,5.63,5.51,Paint);
    Cuff(19.85,21.2,5.5,5.26,Black);
    for(int I=0;I<4;++I) Cuff(21.46+I*1.48,22.41+I*1.48,5.18f-.17f*I,5.08f-.17f*I,Black);
    Cuff(27,28.25,4.37,4.39,Steel);
    Cuff(28.25,28.67,4.39,4.39,Tint);
    Cuff(28.67,29.65,4.39,4.22,Black);
    for(int S : {-1,1})
    {
        Plate(M,{12.3,0,5.66*S},{14.26,7.1,1.92},Paint,.76,R(-5.2*S,0,0));
        Plate(M,{12.6,0,6.56*S},{8.16,3.38,.72},Black,.3,R(-5.2*S,0,0));
        for(int I=0;I<3;++I)
            Plate(M,{10.81+1.93*I,0,(7.06-.16*I)*S},{1.04,1.92,.19},Tint,.06,R(-5.2*S,0,0));
    }
}

// Each model has distinct enamel and exposed equipment, including a visible
// barrel profile. Extensions also advance the physical muzzle transform.
uint32 Enamel(int32 Index)
{
    constexpr uint32 Colors[]={
        White,0xDE663B,0x668DA3,0xA8CA6D,0xAD8EDD,0xDBAD48,
        0xE1AF2C,0xD2EBEE,0x529CBA,0x684E86,0x5FB6B6,0x647B42,
        0x656591,0xE6CE9C,0x3168A1,0x7E5DB2,0x8C8894,0x8AE2C8,
        0x867D60,0xC2CE5D,0x4F9678,0xB84130,0x926343,0xFFBE3C
    };
    return Colors[Index%UE_ARRAY_COUNT(Colors)];
}

V Attachment(FVMesh& M, int Index, uint32 Tint)
{
    const int Frame=VM::Guns[Index].Family;
    const uint32 Paint=Enamel(Index);
    V End=ForeEnd(M,Frame,Paint,Tint);
    const V Forward=V::ForwardVector;
    auto Collar=[&](float Length, float Radius, uint32 Surface)
    {
        M.Tube(End-Forward*.25,End+Forward*Length,Radius,Radius,Surface,16);
        End+=Forward*Length;
    };
    auto Coils=[&](int Count,float Radius,uint32 Surface)
    {
        for(int I=0;I<Count;++I)
        {
            Collar(.6f,Radius-.5f,Tint);
            Collar(1.41f,Radius,I%2?Surface:Rubber);
        }
    };
    auto Shroud=[&](int Count, double Gap,double Offset,uint32 Surface)
    {
        for(int S:{-1,1}) for(int I=0;I<Count;++I)
            Plate(M,End+V(-1.-I*Gap,S*Offset,-.24),V(Gap*.68,1.55,6.24),I?Surface:Tint,.31,R(-20,0,0));
    };
    switch(Index)
    {
    case 6:  Shroud(5,2.31,4.71,Paint); break;
    case 7:  Collar(9,1.71f,Alloy); Coils(2,2.24f,White); break;
    case 8:  Shroud(3,3.5,4.43,Steel); break;
    case 9:  Coils(5,3.39f,Paint); break;
    case 10: Shroud(3,4.42,4.52,White); Collar(3.3f,4.55f,Steel); break;
    case 11: Collar(2,4.61f,Alloy); Coils(2,4.18f,Paint); break;
    case 12: Shroud(5,2.81,3.59,Paint); break;
    case 13: Collar(8,1.84f,Steel); Collar(10,2.76f,Black); Collar(1.5f,2.8f,Brass); break;
    case 14: Coils(4,2.93f,Paint); break;
    case 15: Shroud(3,4,3.51,Black); Collar(6,3.69f,Paint); break;
    case 16: Coils(2,5.67f,Steel); break;
    case 17: Shroud(4,3.78,3.4,White); Coils(2,2.7f,Steel); break;
    case 18: Collar(11,3.5f,Steel); Shroud(6,3.7,3.84,Black); break;
    case 19: Collar(2.4f,3.58f,Paint); Collar(1,3.4f,Tint); break;
    case 20: Collar(8.1f,2.93f,Paint); Shroud(3,4.25,3.1,White); break;
    case 21: Coils(3,3.62f,Brass); Shroud(5,2.2,3.8,Black); break;
    case 22: Collar(4,5.68f,Brass); Collar(6,5.49f,Black); break;
    case 23: Shroud(6,2.9,4.02,Paint); Collar(6.1f,2.36f,Steel); break;
    default: break;
    }
    if(Index>=6)
    {
        // Keep the magazine door and the lateral pull path unobstructed.
        for(int S : {-1,1})
        {
            if(S<0 && (Frame==2 || Frame==3)) continue;
            const int Group=Index%3;
            Plate(M,{10.72,4.18*S,-10.63},{7.51,1.42,3.61},Black,.54);
            for(int J=0;J<=Group;++J)
                Plate(M,{8.64+J*2.02,4.92*S,-10.58},{1.41,.55,2.56},J?Paint:Tint,.21,R(-12,0,0));
            if(Index==18 || Index==14 || Index==16)
                Plate(M,{18.52,4.06*S,-8.57},{8.53,2.3,6.1},Paint,.57);
        }
    }
    return End;
}

void GripModel(FVMesh& M,bool Left,uint32 Paint)
{
    Glove(M,Left,Paint);
}

V WorldGun(FVMesh& M,int32 Index,FVMesh* LooseCell,FVMesh* LooseBolt)
{
    const auto& Arm=VM::Guns[Index];
    const uint32 Tint=VM::Tints[Arm.Element]|0xff000000u;
    FVMesh Cell,Bolt,UnusedDot;
    Chassis(M,Bolt,Cell,Arm.Family,Enamel(Index),Tint);
    Optic(M,UnusedDot,Arm.Family,Tint);
    if(LooseCell) *LooseCell=MoveTemp(Cell);
    else M.Append(Cell,SampleWeapon(Arm.Family,0).Cell);
    if(LooseBolt) *LooseBolt=MoveTemp(Bolt);
    else M.Append(Bolt);
    return Attachment(M,Index,Tint);
}

void BladeModel(FVMesh& M,int32 Index)
{
    constexpr uint32 Glow[]={0xFF74D7FF,0xFFFFA84A,0xFFFFEA65,0xFF7BE8FF,0xFFE690FF};
    uint32 Tint=Glow[Index];
    M.Tube({-11,0,0},{15,0,0},2.16,2.16,Rubber,12);
    for(int J=-3;J<=3;++J)
        M.Tube({J*2.7,0,0},{J*2.7+1.46,0,0},2.54,2.54,Black,12);
    M.Tube({-12,0,0},{-9,0,0},2.94,3.26,Alloy,10);
    M.Tube({9,0,0},{10.3,0,0},3.35,3.35,Tint,10);
    M.Tube({10.3,0,0},{13,0,0},3.67,3.25,Steel,10);
    if(Index==0)
    {
        Plate(M,{13.52,0,0},{3.66,5.31,15.33},Black,.84);
        Plate(M,{31,0,0},{35,4.1,8.4},Alloy,.72);
        M.Tube({47,-2,0},{47,2,0},4.2,4.2,Alloy,14);
        for(int S : {-1,1})
        {
            Plate(M,{29,2.16*S,-.21},{28,.6,5.41},Black,.28);
            Plate(M,{30,2.47*S,-.32},{25,.22,1.14},Tint,.08);
            M.Tube({46,2.*S,0},{46,2.51*S,0},2.57,2.57,Brass,8);
            for(int J=0;J<11;++J)
                Plate(M,{17+J*2.95,0,S*4.34},{1.81,2.9,2.56},J%3?White:Tint,.24,R(-27*S,0,0));
        }
    }
    else if(Index==1)
    {
        M.Tube({12,0,0},{36,0,0},2.19,3.72,Steel,10);
        Plate(M,{36,0,0},{12,9,22},Alloy,1.56);
        for(int S : {-1,1})
        {
            Plate(M,{36,0,10.73*S},{13.5,12,4},Tint,.54);
            Plate(M,{36,0,14.53*S},{15,14,5.46},Black,1.04);
            Plate(M,{36,0,17.41*S},{13,12,1.52},Steel,.72);
            M.Tube({36,4.2*S,0},{36,5.6*S,0},4,4,Brass,8);
            M.Tube({36,5.5*S,0},{36,6.*S,0},2.91,2.91,Tint,8);
        }
    }
    else if(Index==2 || Index==3)
    {
        M.Tube({-24,0,0},{-10,0,0},1.75,2,Steel,10);
        M.Tube({13,0,0},{53,0,0},1.8,2.25,Steel,10);
        for(int J=0;J<5;++J)
            M.Tube({35+3.62*J,0,0},{37+3.62*J,0,0},2.55,2.55,J%2?Tint:Black,10);
        M.Tube({50,0,0},{73,0,0},4,0,Tint,5);
        for(int S:{-1,1})
        {
            V Root(49,0,0), Fork(55,0,(Index==2?6.:4.)*S);
            V Tip(Index==2?68.:61.,0,(Index==2?5.:8.)*S);
            M.Tube(Root,Fork,3,2,Index==2?Brass:White,5);
            M.Tube(Fork,Tip,2.1,0,Tint,5);
            if(Index==3) M.Tube({48,0,0},{59,6.*S,2.*S},2.21,0,White,5);
        }
    }
    else
    {
        Plate(M,{14,0,0},{3.5,6,16},Black,.69);
        Plate(M,{27,0,-3},{24,4.8,15},Alloy,.86);
        Plate(M,{30,0,2},{26,4,7},Rubber,.58,R(7,0,0));
        for(int S:{-1,1})
        {
            Plate(M,{28,2.56*S,-1},{17,.82,7.5},Black,.29,R(12,0,0));
            Plate(M,{28,3.*S,-1},{11,.47,1.81},Tint,.22,R(12,0,0));
        }
        M.Tube({16,0,-9},{37,0,-12},1.81,2.1,Tint,6);
        M.Tube({37,0,-12},{43,0,4},2.1,.66,Tint,6);
        M.Tube({38,0,-2},{43,0,4},4.41,0,White,4);
    }
}

void PowerModel(FVMesh& M,int32 Index)
{
    const uint32 Tint=VMAbility::Color(Index)|0xFF000000u;
    if(Index==0 || Index==1)
    {
        M.Oval(V::ZeroVector,V(4.47,4.47,5.26),Tint);
        for(int J=0;J<8;++J)
        {
            const R Turn(0,45*J,0);
            V P=Turn.RotateVector(V(4.14,0,0));
            for(int K=-1;K<=1;++K)
                Plate(M,P+V(0,0,2.83*K),V(1.52,2.81,2.33),Index==0?Alloy:Rubber,.36,Turn);
            // Leave the band visible above the fingers in both perspectives.
            if(Index==0)
                M.Box(Turn.RotateVector(V(4.91,0,2.83)),V(.15,1.74,.62),Tint,Turn);
            else
                M.Tube(Turn.RotateVector(V(4.85,0,.65)),Turn.RotateVector(V(4.85,0,3.68)),.23,.23,Tint,6);
        }
        M.Tube({0,0,3.55},{0,0,5.88},3.53,2.67,Black);
        Plate(M,{0,.83,6.09},{2.15,6.4,1.46},Steel);
        Plate(M,{0,4.74,3.6},{2.15,1.31,6.8},Steel,.3,R(0,0,9));
        if(Index==1)
            for(int S:{-1,1}) M.Tube({2.*S,0,4.47},{2.34*S,0,8.01},.82,.51,Tint,6);
    }
    if(Index==2 || Index==7)
    {
        Ring(M,0,6.68,.6,.98,Tint);
        Ring(M,0,5.85,.28,.48,White);
        for(int N=0;N<8;++N)
        {
            R Spin(0,0,N*45);
            Plate(M,Spin.RotateVector(V(0,0,7.87)),V(.58,1,2.66),N%2?Tint:Brass,.16,Spin);
        }
        if(Index==7)
        {
            M.Box(V::ZeroVector,{1.4,9,2.9},Tint);
            M.Box(V::ZeroVector,{1.4,2.9,9},Tint);
        }
        else
        {
            M.Tube({0,0,-2.5},{0,0,4.74},3.82,0,Tint,4);
            M.Tube({0,0,-2.5},{0,0,-5.12},3.82,0,Brass,4);
        }
    }
    if(Index==3)
    {
        M.Tube({0,0,-5},{0,0,2},0,4.31,White,5);
        M.Tube({0,0,2},{0,0,10.2},4.31,0,Tint,5);
        for(int S:{-1,1}) M.Tube({0,0,-2.11},{0,S*6.,5.36},2.4,0,Tint,5);
    }
    if(Index==4)
    {
        M.Tube({0,0,-5.14},{0,0,4.55},3.61,3.2,Tint,9);
        M.Tube({0,0,4.54},{0,0,7.29},3.46,2.42,Black,9);
        M.Tube({0,0,-5.98},{0,0,-3.66},3.91,3.91,Steel,9);
        for(int S:{-1,1}) M.Oval({0,S*3.37,2.4},{1.72,1.39,2.9},0x7F9843,R(0,0,26*S));
    }
    if(Index==5 || Index==6)
    {
        M.Oval(V::ZeroVector,V(4.18),Index==5?0x160E2E:Tint);
        Ring(M,0,4.63,.77,.59,Tint);
        for(int S:{-1,1})
        {
            M.Tube({0,S*4.,-3},{0,S*7.,2},1,1,Index==5?Tint:Black,6);
            if(Index==6) M.Tube({0,S*7.,2},{0,S*4.,7},1.5,0,White,5);
        }
        if(Index==6) M.Tube({0,0,0},{0,0,9},2,.53,Steel,6);
    }
}


// Keep progressing between replicated timer samples. A new action or explicit
// cancellation snaps the clock, so the old grip never affects subsequent ADS.
float AnimateProgress(float Phase,float& Clock,float Dt,float Duration)
{
    if(Phase<=0 || Phase>=1) Clock=0;
    else if(Clock<=0 || Phase+.45f<Clock) Clock=Phase;
    else
    {
        const float Predicted=Clock+Dt/Duration;
        const float Corrected=FMath::Lerp(Predicted,Phase,1.f-FMath::Exp(-12.f*Dt));
        Clock=FMath::Clamp(Corrected,Clock,1.f);
    }
    return Clock;
}

} // namespace VMArmory

void FVMGun::Ground(FVMesh& M,int32 Gun)
{
    VMArmory::WorldGun(M,Gun);
}

void FVMGun::Build(USceneComponent* Camera, int32 Gun, int32 Blade, int32 Power, int32 Coat)
{
    using namespace VMArmory;
    for (FPart Part : {Cell,LeftHand,LeftSleeve,RightSleeve,Flash,Dot,Bolt,Receiver,Tool,Payload,Bracer})
        if(Part.IsValid()) Part->DestroyComponent();
    *this = FVMGun();
    if(!Camera) return;
    Frame = VM::Guns[Gun].Family;
    BladeId = Blade;
    PowerId = Power;

    const uint32 Paint = Coat>0?VM::Paint[Coat]:Enamel(Gun);
    const uint32 Tint = VM::Tints[VM::Guns[Gun].Element] | 0xFF000000u;
    FVMesh Body, Action, Mag, Reticle, Grip, Arm, Burst, BladeShape, Spell;
    BladeModel(BladeShape,Blade);
    AbilityModel(Spell,Power,false);
    Chassis(Body,Action,Mag,Frame,Paint,Tint);
    Optic(Body,Reticle,Frame,Tint);
    BarrelEnd = Attachment(Body,Gun,Tint);
    Glove(Body,false,Paint);
    Glove(Grip,true,Paint);
    SleeveMesh(Arm,Paint,Tint);

    // Vary the jet profile and number of tongues. Keep all of them inside
    // the tested 19 cm flash envelope at full recoil and at the wall.
    constexpr int32 Rays[]={6,10,4,3,0,8};
    constexpr double Length[]={13,9,16,11,16,12}, Radius[]={2.16,3.16,1.4,1.5,1.18,3.25};
    const double Size=Radius[Frame], Jet=Length[Frame];
    Burst.Tube({0,0,0},{Jet,0,0},Size,Frame==4?.62:0,Tint,10);
    Burst.Tube({-.8,0,0},{Jet*.66,0,0},Size*1.09,0,0xFFFFF2CB,8);
    for(int I=0;I<Rays[Frame];++I)
    {
        double Angle=I*UE_DOUBLE_TWO_PI/Rays[Frame];
        V Direction(0,FMath::Cos(Angle),FMath::Sin(Angle));
        Burst.Tube(Direction*(Size*.6),Direction*(Size*(I%2?1.95:1.52))+V(Jet*(I%2?.68:.47),0,0),Size*.34,0,Tint,5);
    }
    auto Attach = [](const FVMesh& Shape, USceneComponent* Parent)
    {
        auto* Piece = Shape.Attach(Parent,false);
        Piece->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson);
        Piece->SetOnlyOwnerSee(true);
        return Piece;
    };
    Receiver = Attach(Body,Camera);
    Dot = Attach(Reticle,Receiver.Get());
    Cell = Attach(Mag,Receiver.Get());
    Bolt = Attach(Action,Receiver.Get());
    LeftHand = Attach(Grip,Camera);
    Tool = Attach(BladeShape,Camera);
    Payload = Attach(Spell,Camera);
    Bracer = Attach(FVMesh(),Camera);
    LeftSleeve = Attach(Arm,Camera);
    RightSleeve = Attach(Arm,Camera);
    Flash = Attach(Burst,Receiver.Get());
    Flash->SetRelativeLocation(BarrelEnd);
    Animate(0,0,0,0,0,0,0,0,0,0,0);
}

void FVMGun::Animate(float Dt,float Aim,float Move01,float StrafeSigned,float Sprint01,
                     float LookYaw,float LookPitch,float Kick01,float Reload01,
                     float Melee01,float LandSigned,float Cast01,float MotionScale,float ReloadSeconds,float GaitPhase,
                     int32 OperatorId,float Tactical01)
{
    using namespace VMArmory;
    if(!Receiver.IsValid()) return;
    Time += Dt;

    auto Ease = [](float Start,float Stop,float Alpha)
    {
        return FMath::SmoothStep(Start,Stop,Alpha);
    };
    constexpr float KickWeight[] = {1,1.75f,1.68f,.86f,.48f,2};
    const float Motion = FMath::Clamp(MotionScale,0.f,1.f);

    // Exact critically damped step for a held angular rate. Avoid delaying the
    // camera, or giving a rapid diagonal flick twice the travel of a pure yaw.
    const FVector2D TargetLag = (FVector2D(LookYaw,LookPitch)/225.).GetClampedToMaxSize(1.);
    const double Omega = 46. - 6.*KickWeight[Frame];
    const double Decay = FMath::Exp(-Omega*Dt);
    const FVector2D Offset = LookLag-TargetLag;
    const FVector2D Rate = LookVelocity+Offset*Omega;
    LookLag = TargetLag+(Offset+Rate*Dt)*Decay;
    LookVelocity = (LookVelocity-Rate*(Omega*Dt))*Decay;
    const double YawLag = LookLag.X*Motion, PitchLag = LookLag.Y*Motion;

    // The pilot owns gait and sprint blending. Following those weights directly
    // keeps the weapon from trailing the run-to-fire transition.
    const float Walk = FMath::Clamp(Move01,0.f,1.f);
    const float Side = FMath::Clamp(StrafeSigned,-1.f,1.f)*Motion;
    const float Sway = FMath::Sin(GaitPhase)*Walk*Motion;
    const float Bounce = FMath::Cos(GaitPhase*2.f)*Walk*Motion;
    const float Breath = FMath::Sin(Time*1.82f)*Motion;
    const float Kick = FMath::Clamp(Kick01,0.f,1.f);
    if(ReloadSeconds>0)
        Reload01=AnimateProgress(Reload01,ReloadClock,Dt,ReloadSeconds);
    const FWeaponPose Handling=SampleWeapon(Frame,Reload01,Kick);
    const float Change=Handling.Raise;
    Melee01=AnimateProgress(Melee01,SwingClock,Dt,.52f);
    Cast01=AnimateProgress(Cast01,CastClock,Dt,.55f);
    Tactical01=AnimateProgress(Tactical01,TacticalClock,Dt,.65f);
    const float Draw = Ease(0,.24f,Melee01)*(1-Ease(.62f,1,Melee01));
    const float Run = Sprint01*(1-Change)*(1-Draw);
    const float Impulse = Kick*KickWeight[Frame]*Motion;

    // Only axial translation survives at full aim. Recoil rotates both sight and shot.
    V Hip(32,13.5,-7.35);
    const float Land = LandSigned*Motion;
    Hip += V(.25*Bounce-1.35*Impulse, .14*Breath+.53*Sway-.52*Side-.74*YawLag,
             .15*Breath-.28*Bounce-.65*PitchLag-1.08*Land);
    R Rest(3.6+.22*Bounce-1.2*PitchLag+Impulse*2.04-.9*Land,
           -7.9-1.68*YawLag+.41*Sway, -3.8+2.9*Side+1.05*Sway+1.55*YawLag);
    Hip += V(-2.9,-1.4+.53*Sway,-2.65-.44*Bounce)*Run;
    Rest += R(-11.8,-16,17.2+2.4*Sway)*Run;
    // Heavy launchers ride low. Lighter tools tuck in toward the eye.
    constexpr float Cradle[]={0,-.7f,-.4f,1.25f,.8f,-1.25f};
    Hip+=V(Cradle[Frame],-.62*Cradle[Frame],Cradle[Frame])+Handling.Offset;
    Rest+=R(Cradle[Frame]*.7,Cradle[Frame]*.48,Cradle[Frame]*(1.8+Run*2.)+Impulse*.72)+Handling.Rotation;
    Hip += V(-3.72,6.51,-11.22)*Draw;
    Rest += R(-26,7,-36)*Draw;
    const float A = FMath::Clamp(Aim*(1-Change)*(1-Draw),0.f,1.f);
    const V EyeRelief((Frame==2?26.7:24.7)-.87*Impulse,0,0);
    const V Center = FMath::Lerp(Hip,EyeRelief,double(A));
    const R Pose = Rest*(1.-A)+R(.62,0,2.85)*(Motion*4.*A*(1.-A));
    Receiver->SetRelativeLocationAndRotation(Center,Pose);
    Dot->SetVisibility(A>=1.f);

    Cell->SetRelativeTransform(Handling.Cell);
    Bolt->SetRelativeTransform(Handling.Bolt);
    Support=Handling.Support;
    V Left = Center+Pose.RotateVector(Support.GetTranslation());
    FQuat Rotation=Pose.Quaternion()*Support.GetRotation();
    const bool Melee = Melee01>0 && Melee01<1;
    const bool Tactical=Tactical01>0 && Tactical01<1;
    const float T=Melee?Melee01:Tactical?Tactical01:Cast01;
    Tool->SetVisibility(Melee && T>.109f && T<.794f);
    if(Tactical && RuneOp!=OperatorId)
    {
        RuneOp=OperatorId;
        FVMesh Mark;
        AbilityModel(Mark,RuneOp,true);
        Mark.Apply(Bracer.Get());
    }
    const auto Ability=SampleAbility(Tactical?OperatorId:PowerId,Tactical,Melee?0.f:T,Motion);
    Payload->SetVisibility(!Tactical && Ability.Scale>0);
    Bracer->SetVisibility(Tactical && Ability.Scale>0);
    if(Ability.Reach>0)
    {
        FTransform Grip(Rotation,Left);
        const FTransform Symbol=Ability.Apply(Grip,FTransform::Identity);
        if(Ability.Scale>0) (Tactical?Bracer:Payload)->SetRelativeTransform(Symbol);
        Left=Grip.GetLocation();
        Rotation=Grip.GetRotation();
    }
    else if(Melee)
    {
        // Leave and re-grip the fore-end below the bottom of frame. Changing
        // weapon type selects a thrust, vertical slam or diagonal backhand.
        const float Lift=Ease(.1f,.29f,T)*(1-Ease(.54f,.8f,T));
        const float Transfer=Ease(0,.114f,T)*(1-Ease(.79f,1,T));
        const float Through=Ease(.27f,.55f,T);
        V Target(29,-32,-48);
        V Start,Finish;
        R Wind,Follow;
        if(BladeId==2 || BladeId==3)
        {
            Start={25,-21,-12};
            Finish={58,-8,-7};
            Wind=R(13,12,13);
            Follow=R(5,7,4);
        }
        else if(BladeId==1)
        {
            Start={29,-18,-6};
            Finish={54,-4,-16};
            Wind=R(26,10,-18);
            Follow=R(-11,6,-7);
        }
        else
        {
            Start={28,-27,-11};
            Finish={45,9,-14};
            Wind=R(25,8,-39);
            Follow=R(-16,45,-67);
        }
        const V Path=FMath::Lerp(Start,Finish,double(Through))+V(8,0,5)*FMath::Sin(UE_PI*Through);
        Target=FMath::Lerp(Target,Path,double(Lift));
        FQuat Direction=FQuat::Slerp(Wind.Quaternion(),Follow.Quaternion(),Through);
        Direction=FQuat::Slerp(R(-43,0,0).Quaternion(),Direction,Lift);
        Left=FMath::Lerp(Left,Target,double(Transfer));
        Rotation=FQuat::Slerp(Rotation,Direction,Transfer);
        Tool->SetRelativeLocationAndRotation(Left,Rotation);
    }
    HoldingCell=T<=0 && Reload01>=ReloadBeat(Frame,0) && Reload01<=ReloadBeat(Frame,2);
    if(T>0 && T<1)
        Support=FTransform(Rotation,Left).GetRelativeTransform(Receiver->GetRelativeTransform());
    LeftHand->SetRelativeLocationAndRotation(Left,Rotation);
    auto Sleeve = [&](FPart& Part,V Elbow,V Wrist)
    {
        const V Reach = Wrist - Elbow;
        Part->SetRelativeLocationAndRotation(Elbow,Reach.Rotation());
        Part->SetRelativeScale3D(V(Reach.Size()/30.,1,1));
    };
    Sleeve(LeftSleeve,V(12,-25,-29)+V(-5,-6,3)*Change,Left+Rotation.RotateVector(V(-4.07,-4.88,-3.81)));
    Sleeve(RightSleeve,V(4,30,-29),Center+Pose.RotateVector(V(-7.3,3.82,-20.31)));


    if(Kick>PreviousKick+.025f || (Frame==4 && Kick>.56f)) Flare=1;
    else Flare = FMath::Max(0.f,Flare-Dt*18.f);
    PreviousKick=Kick;
    Flash->SetVisibility(Flare>.01f);
    if(Flare>.01f)
    {
        Flash->SetRelativeRotation(R(0,0,Time*2913));
        Flash->SetRelativeScale3D(V(Flare*(1.05+.11*FMath::Sin(Time*400)),Flare,Flare));
    }
}

double FVMGun::ContactError() const
{
    if(!Receiver.IsValid() || !LeftHand.IsValid() || !LeftSleeve.IsValid() || !RightSleeve.IsValid()) return BIG_NUMBER;
    const auto& Gun=Receiver->GetComponentTransform();
    const auto& Hand=LeftHand->GetComponentTransform();
    const FVector Cuff(-4.07,-4.88,-3.81), End(30,0,0);
    FTransform Expected=Support*Gun;
    if(HoldingCell)
    {
        if(!Cell.IsValid()) return BIG_NUMBER;
        const auto Catch=VMArmory::SampleWeapon(Frame,VMArmory::ReloadBeat(Frame,0));
        Expected=Catch.Support.GetRelativeTransform(Catch.Cell)*Cell->GetComponentTransform();
    }
    const double Gap=FMath::Max(FVector::Dist(Expected.GetLocation(),Hand.GetLocation()),
        FVector::Dist(Expected.TransformPosition(Cuff),Hand.TransformPosition(Cuff)));
    return FMath::Max3(Gap,
        FVector::Dist(Hand.TransformPosition(Cuff),LeftSleeve->GetComponentTransform().TransformPosition(End)),
        FVector::Dist(Gun.TransformPosition(FVector(-7.3,3.82,-20.31)),RightSleeve->GetComponentTransform().TransformPosition(End)));
}

FVector FVMGun::Muzzle() const
{
    return Receiver.IsValid()?Receiver->GetComponentTransform().TransformPosition(BarrelEnd):FVector::ZeroVector;
}
bool FVMGun::SightVisible() const
{
    return Dot.IsValid() && Dot->IsVisible();
}
FVector FVMGun::Sight() const
{
    return Receiver.IsValid()?Receiver->GetComponentTransform().TransformPosition(FVector(VMArmory::RearRingX(Frame),0,0)):FVector::ZeroVector;
}
FVector FVMGun::SightFront() const
{
    return Receiver.IsValid()?Receiver->GetComponentTransform().TransformPosition(FVector(VMArmory::FrontRingX(Frame),0,0)):FVector::ZeroVector;
}

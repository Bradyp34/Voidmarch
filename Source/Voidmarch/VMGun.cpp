#include "VMGun.h"
#include "VMMelee.h"
#include "VMAbilityPose.h"
#include "VMAbility.h"
#include "VMWeaponPose.h"
#include "VMesh.h"
#include "VMInk.h"
#include "VMExtras.h"
#include "VMSpeciesArt.h"

namespace VMArmory
{
using V = FVector;
using R = FRotator;
constexpr uint32 Black = 0x19172A, Rubber = 0x34374E, Alloy = 0x455974, Steel = 0x89A8BC;
constexpr uint32 White = 0xFFECCA, Brass = 0xE49737;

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
    // Broken brush highlights across long enamel edges. Restrict chips to
    // large surfaces so rails, optic parts and moving latches stay legible.
    if(H.X>3.9 && H.Z>1.19 && H.Y>.78 && Color!=Black && !(Color>>24))
    {
        for(double S:{-1.,1.})
        {
            const V Start=C+Q.RotateVector({-H.X+B,S*(H.Y+.014),H.Z-B});
            auto Mark=[&](double X,double Z){return Start+Q.RotateVector({X,0,-Z});};
            auto Stroke=[&](V A,V D,V E,uint32 Shade){
                if(S>0) M.Tri(A,D,E,Shade); else M.Tri(A,E,D,Shade);
            };
            Stroke(Start,Mark(H.X*1.15,0),Mark(.1,.19),0xACFFEAC4);
            Stroke(Mark(H.X*.45,.2),Mark(H.X*.57,.11),Mark(H.X*.31,.91),0x15142A);
            Stroke(Mark(H.X*.57,.11),Mark(H.X*.63,.13),Mark(H.X*.31,.96),0x6AB8D8E8);
            Stroke(Mark(H.X*1.41,.05),Mark(H.X*1.63,.02),Mark(H.X*1.34,.34),0x69FADFA7);
        }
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
    // Factory livery on the upper receiver, above the lateral mag well.
    // Thin contrasting pinstripes carry the paint around the action.
    for(double S:{-1.,1.})
    {
        const V A(11.1,S*3.87,-6.86);
        M.Box(A,{9.22,.13,1.28},Black);
        M.Box(A+V(.1,S*.076,.48),{9.05,.04,.12},Brass);
        M.Box(A+V(1.82,S*.09,-.09),{4.22,.09,.45},Glow);
        for(int I=0;I<3;++I)
            M.Box(A+V(-3.59+I*1.24,S*.1,-.07),{.69,.12,1.14},I==1?Brass:Mark,R(-26,0,0));
        if(!SideLoad)
        {
            // Broad enamel panel below the rail. Recessed black vents
            // interrupt the side silhouette without covering the bolt.
            Plate(M,{10.76,4.02*S,-10.11},{10.36,.53,4.48},Paint,.25);
            Plate(M,{10.74,4.32*S,-10.1},{9.44,.29,3.62},Black,.13);
            for(int J=0;J<3;++J)
                Plate(M,{7.5+1.37*J,4.53*S,-10.11},{.73,.3,2.81},J==0?Mark:Alloy,.1,R(21,0,0));
            Plate(M,{12.96,4.47*S,-10.03},{3.79,.34,2.47},Paint,.12);
            for(double Arm:{-1.,1.})
                M.Box({12.97+.71*Arm,4.68*S,-10.13},{1.87,.11,.45},Glow,R(37*Arm,0,0));
            M.Box({11.,4.32*S,-12.17},{7.8,.25,.24},Brass);
        }
        if(Frame==0 || Frame==2 || Frame==5)
        {
            M.Box({2.85,S*2.5,-5.68},{24.41,.39,.21},Rubber);
            M.Box({6.27,S*2.5,-5.55},{12.1,.21,.1},Mark);
            M.Box({-7.47,S*2.5,-5.5},{2.43,.3,.15},Glow);
            for(int J=0;J<3;++J)
                M.Box({-4.73+J*1.15,S*2.5,-5.53},{.49,.39,.13},J==2?Brass:Steel,R(0,-27*S,0));
        }
    }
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
            // Broken hazard band across the forward shroud.
            for(int J=0;J<3;++J)
                M.Box({17.21+1.41*J,S*2.17,-6.004},{.94,1.59,.14},
                    J==0?Brass:Black,R(0,28*S,0));
            M.Box({26.52,2.16*S,-6.008},{8.9,.22,.16},0x25253C);
            M.Box({23.48,2.16*S,-5.92},{2.74,.18,.07},Glow);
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

constexpr uint32 GloveLining[]={
    0x34364A,0x215665,0x65383A,0x571F29,0x273253,0x373331,0x364559,
    0x314679,0x45172F,0x18454A,0x6A3830,0x673226,0x173854,0x3B384E
};
static_assert(UE_ARRAY_COUNT(GloveLining)==UE_ARRAY_COUNT(VMSpecies::Palette));

void Glove(FVMesh& M, bool Left, uint32 Paint, int32 Op, FVMesh* Knuckles=nullptr)
{
    const uint32 Hide=GloveLining[Op],Pads=0x708294;
    const auto& Species=VMSpecies::Palette[Op];
    const uint32 Glow=Species.Glow|0x9C000000u;
    if(Left)
    {
        // Local origin at center of support grip.
        M.Oval({-1.25,-3.62,-1.78},{5.65,2.72,4.06},Hide,R(17,0,0));
        M.Oval({-4.07,-4.88,-3.81},{3.57,3.69,3.58},Rubber);
        Plate(M,{-1.91,-5.88,-1.48},{6.3,1.47,4.13},Paint,.56,R(13,0,6));
        Plate(M,{-1.98,-6.61,-1.49},{4.4,.51,1.19},Black,.24,R(13,0,6));
        Plate(M,{-2.35,-6.91,-1.57},{2.11,.14,.51},Glow,.07,R(13,0,6));
        for(int K=0;K<5;++K)
            M.Tube({-4.1+K,-6.58,-.51+.23*K},{-3.62+K,-6.58,-.39+.23*K},.073,.073,White,5);
        // Thumb braces the near side of the fore-end above the fingers.
        M.Oval({-2.9,-4.13,1.1},{3.86,1.71,1.74},Hide,R(40,0,0));
        M.Oval({.52,-4.41,3.34},{3.35,1.45,1.4},Species.Skin,R(11,0,0));
        Plate(M,{.68,-5.73,3.37},{2.91,.54,1.43},Species.Trim,.21,R(11,0,0));
        Plate(M,{.68,-6.02,3.37},{1.81,.09,.37},Glow,.04,R(11,0,0));
        M.Tube({-1.64,-4.32,2.81},{-1.19,-4.35,2.92},1.56,1.53,Black,10);
        M.Tube({-1.22,-4.35,2.92},{-1.03,-4.36,3.01},1.55,1.51,Brass,10);
        Plate(M,{.63,-4.41,4.55},{2.7,1.62,.44},Paint,.18,R(11,0,0));
        M.Tube({1.81,-4.36,4.59},{3.76,-4.36,4.08},.57,.18,White,6);
        M.Tube({-.75,-4.71,4.69},{.78,-4.71,4.97},.1,.18,Species.Trim,5);
        FVMesh& F=Knuckles?*Knuckles:M;
        for(int I=0;I<4;++I)
        {
            const double X = 3.34-I*2.2, Z = I==3?-.53:0;
            F.Oval({X,-1.23,-3.95},{1.19,3.09,1.48},Hide,R(0,-5,8));
            F.Oval({X,2.64,-3.48+Z},{1.12,2.53,1.3},Rubber,R(0,0,-31));
            F.Oval({X-.23,4,-1.24+Z},{1.1,1.12,2.13},Species.Skin,R(6,0,3));
            Plate(F,{X,4.92,-1.43+Z},{1.6,.42,1.41},I==0?Species.Trim:Paint,.19);
            F.Tube({X,2.99,-2.06+Z},{X,4.73,-2.06+Z},1.15,1.01,Black,9);
            F.Tube({X,3.16,-2.03+Z},{X,4.81,-2.03+Z},1.12,.88,Species.Trim,9);
            Plate(F,{X,-2.44,-5.14},{1.64,2.21,.66},I==0?Paint:Pads,.3,R(0,-5,8));
        }
    }
    else
    {
        M.Oval({-4,3.14,-18.47},{5.88,2.83,5.68},Hide);
        M.Oval({-7.3,3.82,-20.31},{4.77,3.84,3.95},Rubber);
        M.Oval({-4,-2.49,-15.5},{4.26,1.53,1.45},Species.Skin,R(16,0,0));
        Plate(M,{-4,-3.91,-15.5},{3.46,.64,1.41},Paint,.23,R(16,0,0));
        Plate(M,{-4,-4.24,-15.5},{1.92,.12,.35},Glow,.04,R(16,0,0));
        M.Oval({1.1,1.28,-15.28},{2.34,2.36,1.13},Rubber);
        for(int I=0;I<3;++I)
        {
            M.Oval({-1.14-I*.41,-.12,-17.28-I*2.16},{1.41,3.42,1.21},Rubber);
            M.Oval({-2.57-I*.41,-2.93,-17.28-I*2.16},{2.07,1.16,1.09},I?Species.Skin:Pads);
        }
    }
}

void SleeveMesh(FVMesh& M, uint32 Paint,int32 Op)
{
    const auto& Species=VMSpecies::Palette[Op];
    const uint32 Tint=Species.Glow|0x9C000000u, Trim=Species.Trim, Skin=Species.Skin;
    auto Cuff = [&](double X,double End,float A,float B,uint32 C)
    {
        M.Tube({X,0,0},{End,0,0},A,B,C,16);
    };
    // The underlayer is visible in every reload. Match the suit's natural
    // materials and sleeve cut, preserving the wrist socket and path mounts.
    const uint32 Lining=GloveLining[Op];
    Cuff(0,30,6.76,3.72,Lining);
    switch(Op)
    {
    case 0: case 6: case 13: // Hard plates, exposed mechanical joints
        Cuff(4.5,18.7,6.9,5.66,Op==13?Skin:Alloy);
        Cuff(1.4,3.1,7.25,7.1,Trim);
        Cuff(3.1,3.6,7.1,7.,Black);
        break;
    case 1: case 12: // Puffy pressure seals or striped athletic knit
        Cuff(1.1,7.8,7.13,6.71,Paint);
        Cuff(7.8,15.9,6.71,6.02,Op==1?Trim:0xEE3B70);
        Cuff(15.9,18.7,6.,5.66,Paint);
        Cuff(3.3,4.6,7.14,7.,Op==1?Trim:White);
        break;
    case 2: case 5: case 11: // Woven wraps, lacquer or leather with brass piping
        for(int I=0;I<4;++I)
        {
            const float Radius=7.12f-.33f*I;
            Cuff(1.7+I*4.25,5.6+I*4.25,Radius,Radius-.39f,
                Op==2?(I%2?White:0xC8824F):Op==5?Paint:Lining);
            Cuff(5.38+I*4.25,5.93+I*4.25,Radius-.17f,Radius-.22f,Op==2?Lining:Trim);
        }
        break;
    case 3: case 9: case 10: // Overlapping chitin or bark
        for(int I=0;I<3;++I)
        {
            const float Radius=7.4f-.43f*I;
            Cuff(2.+I*5.5,7.5+I*5.5,Radius,Radius-.86f,I==1?Paint:Skin);
            Cuff(2.+I*5.5,2.53+I*5.5,Radius+.03f,Radius,Op==3?Tint:Trim);
        }
        break;
    default: // Flared cuffs edged in contrasting silk
        Cuff(2.2,15,7.,5.84,Paint);
        Cuff(14.7,18.7,6.4,5.6,Op==8?0xA32748:Trim);
        Cuff(2.1,2.96,7.1,7.,Op==7?White:Trim);
        break;
    }
    Cuff(18.7,19.85,5.63,5.51,Trim);
    Cuff(19.85,21.2,5.5,5.26,Black);
    for(int I=0;I<4;++I) Cuff(21.46+I*1.48,22.41+I*1.48,5.18f-.17f*I,5.08f-.17f*I,I%2?Black:Lining);
    // A stamped field badge on the cuff, just inside the player's view.
    const R Tilt(-6.4,0,0);
    auto Stamp=[&](V Offset,V Size,uint32 Dye,double Angle=0.)
    {
        const R Rot=(Tilt.Quaternion()*R(0,Angle,0).Quaternion()).Rotator();
        Plate(M,V(23.6,0,4.92)+Tilt.RotateVector(Offset),Size,Dye,.09,Rot);
    };
    Stamp({0,0,0},{6.46,5.57,.57},Black);
    Stamp({0,0,.29},{5.84,4.97,.23},Paint);
    Stamp({0,0,.43},{5.15,4.31,.17},0x231D35);
    // Small heraldry stays in view even when the forearm leaves the frame.
    switch(Op)
    {
    case 0: // Wall
        for(int I=-1;I<=1;++I) Stamp({.1,I*1.12,.55},{I?2.3:3.4,.79,.19},I?Trim:Tint);
        break;
    case 1: // Shield
        for(double S:{-1.,1.})
        {
            Stamp({-.52,.98*S,.55},{2.08,.56,.19},Tint,-5*S);
            Stamp({.89,.56*S,.55},{1.7,.56,.19},Tint,-43*S);
        }
        Stamp({-1.34,0,.55},{.52,2.51,.19},Tint);
        break;
    case 2: case 12: // Arrows or a relay bolt
        if(Op==12)
        {
            Stamp({0,0,.55},{.67,2.23,.19},Tint);
            for(double S:{-1.,1.}) Stamp({.88*S,.17*S,.55},{2.29,.61,.19},Tint,-34);
        }
        else
            for(int I=0;I<2;++I) for(double S:{-1.,1.})
                Stamp({-1.04+I*1.9,S*.76,.55},{.69,2.05,.17},I?Tint:Trim,36*S);
        break;
    case 3: case 10: // Flame or sprout
        Stamp({-.13,0,.55},{3.37,.68,.19},Tint);
        for(double S:{-1.,1.}) Stamp({Op==3?.33:-.3,S*.94,.55},{2.01,.77,.19},Trim,(Op==3?38:-38)*S);
        break;
    case 6: // Lens
        Stamp({0,0,.55},{3.46,2.72,.19},Trim);
        Stamp({0,0,.66},{2.83,2.21,.17},Black);
        Stamp({0,0,.76},{1.18,1.18,.17},Tint,45);
        break;
    case 7: case 11: // Snowflake or compass
        for(int I=0;I<3;++I) Stamp({0,0,.55},{3.84,.53,.19},Op==7?Tint:Trim,60*I);
        if(Op==11) Stamp({0,0,.65},{3.21,.78,.17},Tint,-27);
        break;
    case 8: case 9: // Wings or paired blades
        for(double S:{-1.,1.})
            Stamp({0,1.02*S,.55},{3.41,.82,.19},Tint,(Op==8?-25:22)*S);
        break;
    default:
        Stamp({0,0,.55},{2.69,2.69,.17},Trim,45);
        Stamp({0,0,.66},{1.51,1.51,.17},Tint,45);
        break;
    }
    for(double S:{-1.,1.})
    {
        M.Tube({21,2.18*S,5.68},{21,2.18*S,5.88},.23,.21,Brass,7);
        Plate(M,{23.31,3.96*S,2.6},{5.27,1.25,2.46},Trim,.24,R(-5.2,-5*S,29*S));
        M.Tube({21.76,4.58*S,3.11},{21.76,4.95*S,3.46},.32,.31,Black,7);
        M.Tube({21.76,4.96*S,3.47},{21.76,5.02*S,3.53},.19,.18,Brass,6);
        M.Tube({22.66,4.64*S,2.84},{25.44,4.36*S,2.62},.18,.15,Black,5);
        for(int I=0;I<4;++I)
            M.Tube({21.3+I*1.24,S*(3.71-I*.13),3.74},{21.87+I*1.24,S*(3.67-I*.13),3.71},
                .115,.104,White,5);
    }
    Cuff(27,28.25,4.37,4.39,Trim);
    Cuff(28.25,28.67,4.39,4.39,Tint);
    Cuff(28.67,29.65,4.39,4.22,Black);
    // The palm rolls independently of the forearm. Mount the silhouette on
    // the dorsal plate so the insignia stays legible during the reach.
    Plate(M,{12.3,0,5.66},{14.26,7.1,1.92},Paint,.76,R(-5.2,0,0));
    Plate(M,{14.6,0,6.32},{9,4.3,.72},Black,.3,R(-5.2,0,0));
    for(int S:{-1,1})
    {
        Plate(M,{12.3,5.1*S,2.65},{12.4,2.24,4.18},Paint,.48,R(-3,-4*S,28*S));
        Plate(M,{13.5,5.98*S,2.94},{7.3,.41,1.23},Trim,.16,R(-3,-4*S,28*S));
        Plate(M,{16.9,5.92*S,2.94},{1.42,.54,.61},Tint,.12,R(-3,-4*S,28*S));
    }
    auto Stud=[&](double X,double Y,double Z,float Radius,uint32 Color)
    {
        M.Tube({X,Y,Z-.81},{X,Y,Z},Radius,Radius*.91f,Color,8);
    };
    switch(Op)
    {
    case 0: // Reinforced horn and two locking lugs
        M.Tube({16,0,6.1},{11,0,9.4},2.06,.24,Trim,6);
        for(int S:{-1,1}) Stud(17,2.2*S,6.65,.83f,Tint);
        break;
    case 1: // Axolotl gill fans
        for(int S:{-1,1}) for(int I=0;I<3;++I)
        {
            V Tip(7+I*3.5,S*(5.-I*.52),8.6-I*.3);
            M.Tube({11+I*3.5,1.2*S,6.45},Tip,1.02,.46,Skin,7);
            M.Oval(Tip,V(.63),Tint,R::ZeroRotator,7,4);
        }
        break;
    case 2: // Jackal ears framing a gold spear point
        for(int S:{-1,1}) M.Tube({15,2.*S,6.46},{8,3.24*S,9.18},1.67,0,Trim,4);
        M.Tube({11,0,6.98},{18,0,6.43},.84,0,Tint,4);
        break;
    case 3: // Overlapping red scales with hot seams
        for(int I=0;I<3;++I)
        {
            Plate(M,{9.6+I*3.76,0,7.1-I*.33},{4.21,6.64-I*.5,1.56},Skin,.61,R(-24,0,0));
            M.Tube({9.4+I*3.76,0,7.46-I*.33},{6.8+I*3.76,0,10.-I*.44},1.01,0,I==0?Tint:Trim,5);
        }
        break;
    case 4: // Tentacle and sucker beads
        for(int I=0;I<5;++I)
        {
            const double Y=1.41*FMath::Sin(I*1.32), Z=7.13-I*.18;
            M.Oval({9+I*2.6,Y,Z},{2.52,1.48,1.04},Skin,R::ZeroRotator,9,5);
            Stud(9+I*2.6,Y,Z+1.13,.78f,Trim);
            Stud(9+I*2.6,Y,Z+1.2,.46f,Tint);
        }
        break;
    case 5:
        for(int I=0;I<2;++I) for(int S:{-1,1})
            M.Tube({10+I*5.,2.45*S,5.61},{10+I*5.,2.45*S,7.73-I*.46},2.7,2.18,I?Skin:Trim,6);
        M.Tube({17.5,0,6.2},{17.5,0,7.4},2.47,1.68,Paint,6);
        Stud(17.5,0,7.6,1.1f,Tint);
        break;
    case 6:
        Stud(14,0,7.3,3.21f,Trim);
        Stud(14,0,7.63,2.46f,Black);
        M.Oval({14,0,7.73},{1.77,1.77,.86},Tint);
        break;
    case 7: case 11: // Broad white primaries and swept copper flight feathers
        for(int I=-2;I<=2;++I)
        {
            const double X=Op==7?10.+FMath::Abs(I):9.+2*FMath::Abs(I);
            M.Oval({X,I*1.97,7.23},{Op==7?6.2:5.,1.36,.68},I?Skin:Trim,R(-11,-I*7,0),8,5);
            M.Tube({X-4,I*2.43,8.55},{X+3,I*1.61,7.13},.05,.27,I?Paint:Tint,5);
        }
        break;
    case 8:
        for(int S:{-1,1}) for(int I=0;I<3;++I)
        {
            V Point(8.+I*3.1,(6.-I*.71)*S,8.21-I*.29);
            M.Tube({17,1.1*S,6.6},Point,1.03,0,I?Trim:Skin,4);
        }
        Stud(16,0,7.2,1.16f,Tint);
        break;
    case 9:
        for(int S:{-1,1})
        {
            M.Tube({10,2.8*S,7.1},{20,.88*S,6.8},1.94,0,Skin,4);
            for(int I=0;I<3;++I) M.Tube({11+I*2.,2.*S,7.2},{13+I*2.,4.32*S,8.8},.77,0,Trim,4);
        }
        Stud(13,0,7.2,.84f,Tint);
        break;
    case 10:
        M.Tube({7,0,7},{18,0,6.78},.82,.34,Skin,6);
        for(int S:{-1,1}) for(int I=0;I<2;++I)
            M.Oval({10+I*4.8,S*2.28,7.24},{3.47,1.36,.67},I?Trim:Paint,R(-18,-34*S,0),7,4);
        Stud(18,0,7.49,1.08f,Tint);
        break;
    case 12:
        for(int S:{-1,1})
        {
            M.Oval({12,2.2*S,7.1},{6.39,1.51,1.09},Skin,R(-13,-9*S,0));
            M.Oval({12,2.2*S,7.95},{4.21,.78,.37},Trim,R(-13,-9*S,0));
        }
        Stud(18,0,6.83,.87f,Tint);
        break;
    case 13:
        Plate(M,{13,0,6.84},{9.88,5.66,1.11},Tint,.51,R(-5,0,0));
        for(int I=0;I<3;++I) for(int S:{-1,1})
            Plate(M,{9.6+I*3.6,1.63*S,7.31-I*.26},{3.37,3.21,2.61},I==1?Trim:Skin,.78,R(-13,10*S,7*S));
        break;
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

// Work on the rear shoulder of the receiver where the player can see the
// mechanism. The sliding pieces share the action in both camera rigs.
void Instrument(FVMesh& M,FVMesh& Bolt,int32 Index,uint32 Tint)
{
    const uint32 Paint=Enamel(Index), Glow=(Tint&0xffffffu)|0x9b000000u;
    for(int S:{-1,1})
    {
        const double Side=double(S);
        auto Cap=[&](double Y,double Z,float Radius,uint32 Shell)
        {
            V Tip(-3.66,Y*Side,Z);
            Bolt.Tube(Tip,Tip+V(3.74,0,0),Radius,Radius,Shell,10);
            Bolt.Tube(Tip-V(.11,0,0),Tip,Radius*.8f,Radius*.8f,Black,10);
            Bolt.Tube(Tip-V(.2,0,0),Tip,Radius*.47f,Radius*.47f,Glow,10);
        };
        auto Vanes=[&](int Count,double Height,double Angle,uint32 Edge)
        {
            for(int I=0;I<Count;++I)
            {
                V Base(2.15*I-3.61,4.67*Side,-6.32);
                R Sweep(Angle,0,14*Side);
                Plate(Bolt,Base+Sweep.RotateVector({0,0,Height*.5}),{1.58,1.64,Height},Paint,.33,Sweep);
                Plate(Bolt,Base+Sweep.RotateVector({0,0,Height}),{1.54,1.55,.42},Edge,.15,Sweep);
            }
        };
        auto Cable=[&](V A,V B,V C,uint32 Surface)
        {
            A.Y*=Side; B.Y*=Side; C.Y*=Side;
            M.Tube(A,B,.41,.44,Surface,7);
            M.Tube(B,C,.44,.46,Surface,7);
            M.Oval(B,V(.48),Steel,R::ZeroRotator,7,4);
        };
        // A narrow illuminated slot under the sliding handle reveals the
        // travel even when firing down sights.
        Plate(M,{-3.4,3.79*Side,-5.98},{9.8,1.28,1.48},Black,.36);
        M.Box({-4.22,4.46*Side,-5.93},{6.74,.14,.34},Glow);
        Plate(Bolt,{-1.21,4.54*Side,-5.93},{5.14,1.78,1.84},Paint,.42);
        switch(Index)
        {
        case 0: // Pulse rifle, slotted white carrier
            for(int I=0;I<3;++I)
                M.Box({-2.61+I*1.26,3.76*Side,-4.34},{.64,1.87,.71},Alloy,R(-17,0,0));
            Cap(4.51,-5.67,.72f,Steel);
            break;
        case 1: // Paired brass shell indicators
            Cap(4.86,-4.95,1.21f,Brass);
            Cap(6.19,-6.82,.97f,Black);
            break;
        case 2:
            Cable({1,4.49,0},{6,5.86,-3.4},{9,3.46,-5.8},Brass);
            Vanes(3,2.4,-24,Glow);
            break;
        case 3:
            for(int I=0;I<3;++I)
                Bolt.Oval({-2.45+I*1.82,4.93*Side,-4.87},{1.07,.99,1.69},I==1?Glow:Paint,R(-23,0,0),8,5);
            break;
        case 4:
            Bolt.Tube({-1.72,4.74*Side,-5.96},{.83,7.38*Side,2.11},1.08,0,Paint,4);
            Bolt.Tube({-2.2,4.97*Side,-5.54},{.4,7.14*Side,1.4},.47,0,Glow,4);
            break;
        case 5:
            Vanes(2,3.78,21,Brass);
            Cap(5.64,-6.41,1.4f,Black);
            break;
        case 6:
            Cable({1,5.17,-1.3},{3.77,7.13,.51},{11,3.6,-5.8},Glow);
            Cap(5.3,-5.04,1.29f,Paint);
            break;
        case 7:
            for(int I=0;I<2;++I)
                Bolt.Tube({-2.41+I*2.1,4.84*Side,-5.4},{1.77+I*3.,6.64*Side,.67+I*1.65},1.12,0,I?Glow:White,5);
            break;
        case 8:
            Vanes(4,3.43,-31,White);
            break;
        case 9:
            if(S<0) Ring(M,2.57,4.19,.48,.67,Paint);
            Cap(4.91,-4.27,1.24f,Steel);
            Cable({0,4.41,0},{-1.31,6.07,-1.8},{0,3.72,-6.14},Glow);
            break;
        case 10:
            Cap(5.66,-4.31,1.19f,White);
            Cap(5.41,-6.77,1.41f,Paint);
            break;
        case 11:
            Bolt.Oval({-.89,5.49*Side,-4.32},{2.06,1.77,2.03},Glow);
            for(int I=0;I<3;++I)
                Plate(Bolt,{-2.34+I*1.39,6.57*Side,-4.21},{.69,1.23,3.73},Paint,.25,R(-16,0,0));
            break;
        case 12: // Split prisms
            Plate(Bolt,{-.52,5.89*Side,-3.11},{2.47,.86,6.74},Paint,.34,R(-19,0,17*Side));
            Plate(Bolt,{-1.74,5.89*Side,-2.8},{.22,.49,5.47},Glow,.1,R(-19,0,17*Side));
            break;
        case 13:
            if(S<0)
            {
                M.Tube({.41,0,3.85},{.41,0,4.79},1.61,1.36,Black,12);
                M.Tube({.41,0,4.72},{.41,0,4.98},1.41,1.41,Brass,12);
                Cap(5.71,-5.51,1.32f,Brass);
            }
            break;
        case 14:
            Vanes(3,2.62,16,Glow);
            Cable({2,4.42,-1.45},{8,5.41,-2.7},{12,3.31,-6.02},Brass);
            break;
        case 15:
            Bolt.Tube({-2.12,5.01*Side,-5.41},{-2.12,6.39*Side,.45},1.17,.85,Black,8);
            Bolt.Oval({-2.12,6.39*Side,.45},V(.94),Glow,R::ZeroRotator,8,5);
            break;
        case 16:
            Cap(5.45,-5.66,1.84f,Black);
            Cable({-.38,4.41,-.74},{1,6.97,1.47},{6,4.42,-6.8},Glow);
            break;
        case 17:
            for(int I=0;I<3;++I)
                Bolt.Tube({-2.4+I*2.17,4.89*Side,-5.43},{1.96+I*2.17,(6.58-I*.46)*Side,-.32-I*.81},.98,0,I==1?Glow:Paint,4);
            break;
        case 18: // Exposed belt links
            Vanes(4,2.46,24,Black);
            if(S<0) for(int I=0;I<4;++I)
                M.Tube({-3.32+I*2.12,-6.37,-10.64},{-3.32+I*2.12,-4.77,-6.46},.91,.76,Brass,8);
            break;
        case 19:
            Cap(5.31,-4.7,.92f,Paint);
            Cable({-1,4.43,-2.65},{-5.1,5.37,-2.89},{-6.7,3.85,-5.69},Glow);
            break;
        case 20:
            Cable({3,4.41,-1.49},{8,6.27,-3.7},{12,3.5,-5.8},Paint);
            Bolt.Oval({-1.66,5.33*Side,-4.69},{2.78,1.16,1.57},Glow,R(29,0,0),8,6);
            break;
        case 21:
            Vanes(3,3.64,31,Brass);
            Cap(5.71,-5.47,.83f,Black);
            break;
        case 22:
            Cap(5.84,-5.31,1.76f,Brass);
            Vanes(3,2.07,-21,Steel);
            break;
        case 23:
            Vanes(4,3.36,19,Glow);
            Cable({0,4.02,0},{2.91,6.41,2.46},{6.51,5.36,-4.81},Paint);
            break;
        }
    }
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

void RankPreview(FVMesh& M,uint32 Paint,int32 OperatorId,int32 Insignia)
{
    SleeveMesh(M,Paint,OperatorId);
    VMSpecies::PathMarks(M,OperatorId,Insignia,true);
    FVMInk::Finish(M,.092);
}

void GripModel(FVMesh& M,bool Left,uint32 Paint,int32 OperatorId)
{
    Glove(M,Left,Paint,FMath::Clamp(OperatorId,0,int32(UE_ARRAY_COUNT(VMSpecies::Palette))-1));
    FVMInk::Finish(M,.18);
}

V WorldGun(FVMesh& M,int32 Index,FVMesh* LooseCell,FVMesh* LooseBolt)
{
    const auto& Arm=VM::Guns[Index];
    const uint32 Tint=VM::Tints[Arm.Element]|0xff000000u;
    FVMesh Cell,Bolt,UnusedDot;
    Chassis(M,Bolt,Cell,Arm.Family,Enamel(Index),Tint);
    Instrument(M,Bolt,Index,Tint);
    const V End=Attachment(M,Index,Tint);
    FVMInk::Finish(M,.13);
    FVMInk::Finish(Cell,.14);
    FVMInk::Finish(Bolt,.11);
    Optic(M,UnusedDot,Arm.Family,Tint);
    if(LooseCell) *LooseCell=MoveTemp(Cell);
    else M.Append(Cell,SampleWeapon(Arm.Family,0).Cell);
    if(LooseBolt) *LooseBolt=MoveTemp(Bolt);
    else M.Append(Bolt);
    return End;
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
    FVMInk::Finish(M,.14);
}

void PowerModel(FVMesh& M,int32 Index)
{
    const uint32 Tint=VMAbility::Color(VMAbility::PowerId(Index))|0xFF000000u;
    if(Index==0)
    {
        // Shatter. Dark segmented casing, live orange fuse, spoon and pin.
        M.Oval(V::ZeroVector,V(4.41,4.41,5.14),Tint);
        for(int J=0;J<8;++J)
        {
            const R Turn(0,45*J,0);
            const V P=Turn.RotateVector(V(4.14,0,0));
            for(int K=-1;K<=1;++K)
                Plate(M,P+V(0,0,2.83*K),V(1.52,2.97,2.38),K==1?0xDE6836:K?Alloy:Rubber,.36,Turn);
            for(int S:{-1,1})
                M.Box(Turn.RotateVector(V(4.91,.42*S,2.83)),V(.15,1.07,.34),Tint,(Turn.Quaternion()*R(0,0,S*36.).Quaternion()).Rotator());
        }
        M.Tube({0,0,3.55},{0,0,5.88},3.53,2.67,Black);
        M.Tube({0,0,4.91},{0,0,5.37},3.29,3.13,Tint);
        Plate(M,{0,.83,6.09},{2.15,6.4,1.46},Steel);
        Plate(M,{0,4.74,3.6},{2.15,1.31,6.8},Steel,.3,R(0,0,9));
        M.Tube({-2.16,-1.38,6.19},{2.16,-1.38,6.19},.53,.53,Brass,8);
        for(int I=0;I<12;++I)
        {
            const V Center(-2.1,-2.64,6.71), Radius(0,1.31,0);
            M.Tube(Center+R(0,0,30*I).RotateVector(Radius),Center+R(0,0,30*(I+1)).RotateVector(Radius),.21,.21,Brass,6);
        }
    }
    if(Index==1)
    {
        // Arc. A caged induction cell with a live gap between the terminals.
        M.Tube({0,0,-5.63},{0,0,5.01},2.25,2.25,Tint,12);
        for(int S:{-1,1})
        {
            M.Tube({0,0,3.38*S},{0,0,4.88*S},4.68,4.07,0x335F9F,8);
            M.Tube({0,0,4.87*S},{0,0,5.39*S},3.71,3.33,Black,8);
            M.Tube({0,0,5.39*S},{0,0,5.59*S},3.31,3.11,Tint,8);
            M.Tube({0,1.92*S,5.57},{0,2.33*S,7.52},.88,.51,Brass,7);
            M.Oval({0,2.33*S,7.52},V(.68),Tint,R::ZeroRotator,8,4);
        }
        for(int I=-2;I<=2;++I)
            M.Tube({0,0,I*1.26-.28},{0,0,I*1.26+.28},3.47,3.47,Brass,12);
        for(int I=0;I<4;++I)
        {
            const R Twist(0,45.+90*I,0);
            Plate(M,Twist.RotateVector({4.19,0,0}),{1.27,1.76,7.42},Rubber,.33,Twist);
            M.Box(Twist.RotateVector({4.85,0,0}),{.15,.58,5.27},Tint,Twist);
        }
        M.Tube({0,-2.33,7.52},{0,.31,8.24},.26,.15,Tint,5);
        M.Tube({0,.31,8.24},{0,-.39,6.86},.15,.29,0xFFFFFFFF,5);
        M.Tube({0,-.39,6.86},{0,2.33,7.52},.29,.22,Tint,5);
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
    if(Index==8)
    {
        // A hexagonal cryogenic flask held between two pressure collars.
        M.Tube({0,0,-4.6},{0,0,4.6},3.47,3.47,Tint,6);
        for(int S:{-1,1})
        {
            M.Tube({0,0,3.6*S},{0,0,5.1*S},4.4,4.4,Alloy,6);
            M.Tube({0,0,5.1*S},{0,0,6.8*S},4.,1.68,White,6);
            M.Tube({0,0,6.8*S},{0,0,7.28*S},1.63,1.63,Tint,6);
        }
        for(int I=0;I<6;++I)
        {
            const R Turn(0,60.*I,0);
            const V At=Turn.RotateVector({3.92,0,0});
            Plate(M,At,{1.2,1.6,7.6},0x305A89,.2,Turn);
            M.Tube(At+V(0,0,2.63),At*1.43+V(0,0,-2.66),.91,0,0xFFE4FAFF,4);
        }
    }
    if(Index==9)
    {
        // A dark core suspended in two tilted gyroscopes.
        M.Oval(V::ZeroVector,V(3.77),0x100D21);
        for(int S:{-1,1})
        {
            const R Cross(39.*S,0,0);
            auto Orbit=[&](int I){return Cross.RotateVector(R(0,0,20.*I).RotateVector({0,0,5.46+.48*S}));};
            for(int I=0;I<18;++I) M.Tube(Orbit(I),Orbit(I+1),.65,.65,I%3?Tint:Brass,6);
            M.Tube({0,3.2*S,0},{0,6.32*S,0},1.32,.82,Alloy,6);
            M.Oval({0,6.37*S,0},V(.84),Tint,R::ZeroRotator,6,4);
        }
    }
    if(Index==10)
    {
        // Three jagged strokes form the lightning lance.
        M.Tube({0,1.31,7.1},{0,-3.36,.21},.17,1.22,Tint,4);
        M.Tube({0,-3.36,.21},{0,3.36,-.21},1.22,1.22,0xFFFFFECC,4);
        M.Tube({0,3.36,-.21},{0,-1.31,-7.1},1.22,.17,Tint,4);
        for(int S:{-1,1})
            M.Tube({0,5.3*S,1.4*S},{0,2.7*S,5.54*S},.76,.1,Brass,5);
    }
    if(Index==11)
    {
        M.Oval(V::ZeroVector,V(2.37,3.54,3.54),0xFFFFBD32,R::ZeroRotator,10,5);
        for(int I=0;I<10;++I)
        {
            const R Spin(0,0,I*36.);
            M.Tube(Spin.RotateVector({0,0,3.9}),Spin.RotateVector({0,1.62,I%2?6.2:8.1}),
                1.19,.04,Tint,4);
        }
    }
    FVMInk::Finish(M,.11);
}


// Discharge geometry is built once per weapon change. The hot core contracts
// along the barrel while the second component expands and clears the bore.
void Discharge(FVMesh& Core,FVMesh& Wake,int32 Family,uint32 Tint)
{
    constexpr uint32 Hot=0xFFFFF4D8;
    auto Jet=[&](V Port,V End,float Width)
    {
        Core.Tube(Port,End,Width,0,Tint,8);
        Core.Tube(Port-V(.25,0,0),Port+(End-Port)*.61,Width*1.11f,0,Hot,8);
    };
    switch(Family)
    {
    case 0:
        Jet(V::ZeroVector,{14,0,0},2.04f);
        for(int S:{-1,1})
            Core.Tube({0,1.61*S,0},{7,5.36*S,1.41},.84,0,Tint,5);
        break;
    case 1:
        for(int S:{-1,1})
        {
            V Port(0,2.55*S,1.17);
            Jet(Port,Port+V(11,2.21*S,0),2.34f);
            for(int I:{-1,1})
                Core.Tube(Port,Port+V(8,1.7*S,4.72*I),1.41,0,Tint,6);
        }
        break;
    case 2:
        Jet(V::ZeroVector,{17,0,0},1.37f);
        for(int S:{-1,1})
        {
            V Bend(6,3.48*S,1.64*S);
            Core.Tube({0,1.61*S,0},Bend,.32,.18,Tint,5);
            Core.Tube(Bend,{15,0,0},.28,.16,Hot,5);
        }
        Ring(Wake,1.62,4.23,.38,.64,Tint);
        break;
    case 3:
        for(int I=-1;I<=1;++I)
        {
            V Port(0,I*3.3,I?.07:2.49);
            Jet(Port,Port+V(I?10.:13.,I*1.64,I?-1.:.88),1.f);
        }
        break;
    case 4:
        Core.Tube({0,0,0},{17,0,0},1.18,.67,Hot,8);
        for(int S:{-1,1}) for(int I=0;I<8;++I)
        {
            auto Spiral=[&](int J){return R(0,0,45.*J).RotateVector({J*2.,S*(3.67-.33*J),0});};
            Core.Tube(Spiral(I),Spiral(I+1),.44,.31,Tint,6);
        }
        Ring(Wake,.87,3.92,.54,.66,Tint);
        break;
    case 5:
        Jet(V::ZeroVector,{13,0,0},3.96f);
        Ring(Wake,1.16,5.69,.83,.94,Tint);
        break;
    }
    constexpr int Count[]={6,12,5,7,4,9};
    for(int I=0;I<Count[Family];++I)
    {
        const R Spin(0,0,I*360./Count[Family]);
        V Start(2.31*FMath::Cos(I*1.41),3.48+I%3,0);
        Wake.Tube(Spin.RotateVector(Start),Spin.RotateVector(Start+V(3.21,1.45,0)),I%2?.31:.22,0,I%2?Tint:Hot,4);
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

void FVMGun::Build(USceneComponent* Camera, int32 Gun, int32 Blade, int32 Power, int32 Coat, int32 OperatorId, int32 Insignia)
{
    using namespace VMArmory;
    for (FPart Part : {Cell,Fingers,LeftHand,LeftSleeve,RightSleeve,Flash,Echo,Dot,Bolt,Receiver,Tool,Payload,Bracer})
        if(Part.IsValid()) Part->DestroyComponent();
    *this = FVMGun();
    if(!Camera) return;
    Frame = VM::Guns[Gun].Family;
    BladeId = Blade;
    PowerId = Power;

    const uint32 Paint = Coat>0?VM::Paint[Coat]:Enamel(Gun);
    const uint32 Tint = VM::Tints[VM::Guns[Gun].Element] | 0xFF000000u;
    FVMesh Body, Action, Mag, Reticle, Grip, Knuckles, Arm, Burst, Wake, BladeShape, Spell;
    BladeModel(BladeShape,Blade);
    AbilityModel(Spell,Power,false);
    Chassis(Body,Action,Mag,Frame,Paint,Tint);
    Instrument(Body,Action,Gun,Tint);
    BarrelEnd = Attachment(Body,Gun,Tint);
    const int32 Op=FMath::Clamp(OperatorId,0,int32(UE_ARRAY_COUNT(VMSpecies::Palette))-1);
    const uint32 Armor=Coat>0?VM::Paint[Coat]:VMSpecies::Palette[Op].Armor;
    Glove(Body,false,Armor,Op);
    Glove(Grip,true,Armor,Op,&Knuckles);
    RankPreview(Arm,Armor,Op,Insignia);
    FVMInk::Finish(Body,.082);
    FVMInk::Finish(Action,.068);
    FVMInk::Finish(Mag,.105);
    FVMInk::Finish(Grip,.091);
    FVMInk::Finish(Knuckles,.078);
    // Leave the physical aperture, sight probes and floating dot untouched.
    Optic(Body,Reticle,Frame,Tint);
    Discharge(Burst,Wake,Frame,Tint);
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
    Fingers = Attach(Knuckles,LeftHand.Get());
    Tool = Attach(BladeShape,Camera);
    Payload = Attach(Spell,Camera);
    Bracer = Attach(FVMesh(),Camera);
    LeftSleeve = Attach(Arm,Camera);
    RightSleeve = Attach(Arm,Camera);
    Flash = Attach(Burst,Receiver.Get());
    Echo = Attach(Wake,Receiver.Get());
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
    Melee01=AnimateProgress(Melee01,SwingClock,Dt,VMMelee::Stats[BladeId].Interval);
    Cast01=AnimateProgress(Cast01,CastClock,Dt,.55f);
    Tactical01=AnimateProgress(Tactical01,TacticalClock,Dt,.65f);
    const float Draw = Ease(0,.24f,Melee01)*(1-Ease(.62f,1,Melee01));
    const float Run = Sprint01*(1-Change)*(1-Draw);
    // Cycle the action and flash at hip level without throwing the weapon
    // upward. Ease the small axial movement into and out of the aimed pose.
    const float Impulse = Kick*(1-Kick)*.6f*KickWeight[Frame]*Motion*Aim;

    // Only axial translation survives at full aim. Recoil rotates both sight and shot.
    V Hip(32,13.5,-7.35);
    const float Land = LandSigned*Motion;
    Hip += V(.25*Bounce-2.1*Impulse, .14*Breath+.53*Sway-.52*Side-.74*YawLag,
             .15*Breath-.28*Bounce-.65*PitchLag-1.08*Land);
    R Rest(3.6+.22*Bounce-1.2*PitchLag+Impulse*2.8-.9*Land,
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
    const V EyeRelief((Frame==2?26.7:24.7)-1.55*Impulse,0,0);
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
    // Uncurl around the heel of the palm as the grenade leaves the hand.
    // The wrist and forearm stay on the shared pose through the follow-through.
    const V Hinge(0,-2.2,-3.9);
    const float Release=!Tactical && VM::IsGrenade(PowerId)?Ease(.411f,.513f,T):Ease(.14f,.35f,T);
    const FQuat Open=R(0,0,66.*Ability.Reach*Release).Quaternion();
    Fingers->SetRelativeLocationAndRotation(Hinge-Open.RotateVector(Hinge),Open);
    auto Sleeve = [&](FPart& Part,V Elbow,V Wrist)
    {
        const V Reach = Wrist - Elbow;
        Part->SetRelativeLocationAndRotation(Elbow,Reach.Rotation());
        Part->SetRelativeScale3D(V(Reach.Size()/30.,1,1));
    };
    Sleeve(LeftSleeve,V(12,-25,-29)+V(-5,-6,3)*Change,Left+Rotation.RotateVector(V(-4.07,-4.88,-3.81)));
    Sleeve(RightSleeve,V(4,30,-29),Center+Pose.RotateVector(V(-7.3,3.82,-20.31)));


    if(Kick>PreviousKick+.025f) Flare=1;
    else Flare = FMath::Max(0.f,Flare-Dt*8.5f);
    PreviousKick=Kick;
    const double Hot=Ease(Frame==4?.21f:.48f,1,Flare);
    Flash->SetVisibility(Hot>.02);
    Echo->SetVisibility(Flare>.03f && Motion>.01f);
    if(Hot>.02)
    {
        // Never rotate twin or triple ports off the actual bore centers.
        if(Frame==4) Flash->SetRelativeRotation(R(0,0,Time*1320*Motion));
        const double Width=Frame==1 || Frame==3?1.:(.43+.57*Motion)*FMath::Sqrt(Hot);
        Flash->SetRelativeScale3D(V(Hot*(.49+.51*Motion),Width,Width));
    }
    if(Flare>.03f && Motion>.01f)
    {
        const double Age=1.-Flare, Radius=(.31+.69*Age)*Motion;
        Echo->SetRelativeLocationAndRotation(BarrelEnd+V(2.76+11.33*Age,0,0),R(0,0,Age*66*Motion));
        Echo->SetRelativeScale3D(V(Flare,Radius,Radius));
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

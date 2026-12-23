#include "VMSpeciesArt.h"
#include "VMesh.h"
#include "VMInk.h"
#include "VMData.h"

namespace VMSpecies
{
namespace
{
using V=FVector;
using R=FRotator;
constexpr uint32 Ink=0x131929,Metal=0x425269,Silk=0x253247,Bone=0xFFE3AD,White=0xFFF1DD;
static_assert(UE_ARRAY_COUNT(Palette)==UE_ARRAY_COUNT(VM::Ops));

// A faceted, tapered shape with a high central ridge. Width follows the
// supplied direction, projected onto the plane perpendicular to the spine.
void Spur(FVMesh& M,V A,V B,V Across,double Width,double Depth,uint32 Base,uint32 Edge)
{
    const V Axis=(B-A).GetSafeNormal();
    const V Side=(Axis^Across).GetSafeNormal();
    const V X=(Side^Axis)*Width,Y=Side*Depth;
    const V H=FMath::Lerp(A,B,.34);
    const V F[]={H+X,H+Y,H-X,H-Y};
    for(int I=0;I<4;++I)
    {
        const V Next=F[(I+1)%4];
        M.Tri(F[I],Next,B,I<2?Edge:Base);
        M.Tri(Next,F[I],A,Base);
    }
}

void Bud(FVMesh& M,V At,V Radii,uint32 Color,R Rot=R::ZeroRotator)
{
    M.Oval(At,Radii,Color,Rot,8,5);
}

// Ocular parts have their own pivot at eye height. Sockets, lids and
// brows remain on the skull as the eye blinks underneath.
void Eye(FRig G,V P,double Angle,double Size,uint32 Color,double Slit=.54)
{
    const R Face(0,Angle,0);
    const V F=Face.Vector();
    auto At=[&](V Offset){return P+Face.RotateVector(Offset*Size);};
    auto Part=[&](double D,V Shape,uint32 Shade,V Offset=V::ZeroVector){
        Bud(G.Eyes,At(V(D,0,0)+Offset),Shape*Size,Shade,Face);
    };
    const double S=Angle>0?1.:-1.;
    const bool Gentle=Slit>=.7;
    Bud(G.Head,P-F*(.12*Size),V(.63,1.36,1.21)*Size,Ink,Face);
    Part(.14,{.57,1.17,1.01},Gentle?White:0xFFD8AA);
    Part(.41,{.42,.99,.95},Color,{0,-.09*S,0});
    Part(.68,{.24,Slit,.79},Ink,{0,-.15*S,.04});
    Part(.92,{.10,.24,.23},0xFFFFFFFF,{0,-.24,.36});
    Part(.88,{.09,.12,.1},0xFFFFF2CF,{0,.24,-.29});
    // Taper the upper lid into a long ink flick on the outside of each eye.
    const V Inner=At({.44,-1.08*S,Gentle?.45:.05});
    const V Peak=At({.57,.22*S,Gentle?1.07:.84});
    const V Tail=At({-.12,1.87*S,Gentle?.69:1.27});
    G.Head.Tube(Inner,Peak,Size*.08,Size*.23,Ink,5);
    G.Head.Tube(Peak,Tail,Size*.25,0,Ink,5);
    G.Head.Tube(At({.18,.62*S,-.99}),At({-.15,1.62*S,-.64}),Size*.13,0,Bone,5);
}

void Ear(FVMesh& M,double S,V Tip,double Spread,uint32 Fur,uint32 Inner)
{
    const V Root(-3,9*S,6);
    const V Rib(0,1,0);
    Spur(M,Root,Tip,Rib,Spread,4.2,Fur,Fur);
    Spur(M,Root+V(2.4,0,2),FMath::Lerp(Root,Tip,.87)+V(1.9,0,0),
        Rib,Spread*.66,2.8,Inner,Inner);
}

void Rhino(FRig G,FPalette C)
{
    auto& M=G.Head;
    const uint32 Hide=C.Skin;
    M.Oval({0,0,0},{17,18,16},Hide);
    M.Oval({13,0,-4},{14,13,10},0x92A9B9);
    M.Oval({20,0,-6},{10,13,6.8},0x495C75);
    M.Oval({16,0,-11},{9,11,4},Hide);
    M.Tube({25,-8,-9},{25,8,-9},.85,.85,Ink,6);
    for(double S:{-1.,1.})
    {
        Bud(M,{27,6.7*S,-4},{2.3,3,2.2},Ink);
        Eye(G,{13.5,13.7*S,0},36*S,3.63,0xFFFFB639,.40);
        Spur(M,{10,13.6*S,-5},{4,19*S,-9},{0,0,1},2.,1.9,C.Trim,Bone);
        Bud(M,{26,6*S,-2.6},{2,3,1.3},0x9FB5C3);
        M.Tube({17,9*S,2.5},{6,17*S,7},2.1,3,C.Trim,6);
        Ear(M,S,{-12,24*S,16},6,Hide,0x454A60);
        M.Box({-5,16.8*S,-1},{16,4.1,14},C.Armor,R(-12,0,0));
        M.Box({-4,19*S,-1},{9,1,2.4},C.Glow);
        for(int I=0;I<3;++I)
            M.Box({4.5+I*2.2,15*S,-6},{1.3,2,6},Metal,R(24,0,0));
    }
    M.Tube({18,0,1},{22,0,12},6,3.4,Bone,8);
    M.Tube({22,0,11},{19,0,22},3.65,0,White,8);
    M.Tube({19.3,0,4},{20.1,0,6},5.65,5.1,C.Trim,8);
    M.Tube({20,0,6},{20.4,0,7},5.1,4.89,Ink,8);
    M.Tube({15,6,9},{9,9,-5},.96,.55,0xF2B286,6);
    M.Tube({9,0,10},{7,0,18},4.5,0,Bone,8);
    M.Box({-8,0,10},{14,25,8},C.Armor,R(11,0,0));
    M.Box({-8,0,14.1},{14,8,1},C.Trim,R(11,0,0));
}

void Axolotl(FRig G,FPalette C)
{
    auto& M=G.Head;
    M.Oval({0,0,0},{15,19,14},C.Skin);
    M.Oval({7,0,-5},{11,16,8},0xFFD1BB);
    for(double S:{-1.,1.})
    {
        Eye(G,{12,11.7*S,0},28*S,4.05,0xFF4DDBC2,.76);
        Bud(M,{14.8,10*S,-5.4},{1.65,3.7,1.9},0xE85767,R(0,28*S,0));
        for(int I=0;I<3;++I)
            Bud(M,{16.58-.68*I,(8.8+1.32*I)*S,-5.3+.46*(I%2)},{.51,.51,.51},White);
        M.Tube({13.7,6*S,6.4},{11,10*S,6.9},.86,.72,0xAD4350,6);
        Bud(M,{15,3*S,2},{.8,.65,.7},0x933E53);
        M.Tube({18.25,0,-5.42},{17.6,5*S,-4.52},.59,.67,0x7E3543,6);
        M.Tube({17.6,5*S,-4.52},{17.05,6*S,-3.01},.67,.26,0x7E3543,6);
        // External gills branch from each cheek, bright at the edges.
        for(int I=-1;I<=1;++I)
        {
            const V A(-5,13*S,2+I*4.);
            const V B(-10+I*4.,(34-4*FMath::Abs(I))*S,4+I*17.);
            M.Tube(A,B,2.7,1.55,0xD5416C,8);
            Bud(M,B,{1.8,2.1,2.1},0xFFA6A3);
            const V Normal(0,-I*.72*S,.89);
            for(int J=1;J<=4;++J)
            {
                const V T=FMath::Lerp(A,B,.19*J);
                Spur(M,T,T+Normal*(7.-.65*J)+V(0,4*S,0),V(1,0,0),1.1,1.6,0xFF737F,0xFF9B91);
            }
        }
        M.Tube({-5,14*S,0},{-5,19*S,0},6,5,C.Trim,10);
        M.Tube({-5,19*S,0},{-5,20*S,0},3.5,3.5,C.Glow,10);
    }
    M.Box({-1,0,12},{15,14,6},C.Armor,R(-9,0,0));
    M.Box({9.,0,12.1},{3.4,8,2.4},C.Trim);
    M.Box({9.1,0,12.1},{3.5,2.4,7.2},C.Trim);
    M.Box({1,0,15},{10,10,2},C.Trim,R(-9,0,0));
    M.Box({2,0,16.2},{7.5,2.3,1},White,R(-9,0,0));
    M.Box({2,0,16.3},{2.3,7.5,1},White,R(-9,0,0));
}

void Jackal(FRig G,FPalette C)
{
    auto& M=G.Head;
    M.Oval({0,0,1},{14,14.5,14},C.Skin);
    M.Oval({12,0,-4},{14,7,5.6},0xB98358,R(-9,0,0));
    Bud(M,{14,0,-8},{10,6.1,3.5},Bone,R(-7,0,0));
    Bud(M,{24,0,-4.5},{4.2,5.3,3.4},Ink);
    for(double S:{-1.,1.})
    {
        Ear(M,S,{-10,17*S,35},7.9,C.Skin,0xCB704D);
        M.Tube({-5,10.6*S,11},{-5.5,11*S,13},6.6,6.8,C.Trim,8);
        Spur(M,{8,8*S,-3},{-6,21*S,-10},{0,0,1},5.2,4.8,C.Skin,0x586786);
        for(int J=0;J<3;++J)
            Spur(M,{12,7*S,-3.-J},{-1.-3*J,(19.-J)*S,-3.-5*J},{0,0,1},3.3,3.7,C.Trim,J?Bone:White);
        M.Tube({20,5*S,-7},{19,5*S,-10},1,0,Bone,5);
        Eye(G,{11,8.7*S,0},29*S,2.85,C.Glow);
        M.Tube({15,6*S,1.65},{6,13*S,5.5},1.38,2,C.Trim,6);
        Spur(M,{6,13*S,3},{-14,18*S,5},{0,0,1},2.1,3,C.Trim,Bone);
        M.Tube({21,3.8*S,-8},{10,6.7*S,-7},.5,.65,Ink,5);
        M.Tube({12,6*S,-6},{8,11*S,-4},1.3,1.8,Bone,7);
    }
    Spur(M,{15,0,-1},{2,0,16},{0,1,0},2.4,2.6,C.Trim,Bone);
}

void Drake(FRig G,FPalette C)
{
    auto& M=G.Head;
    M.Oval({-1,0,0},{16,15,15.4},C.Skin);
    M.Oval({14,0,-3},{13,10,7.6},0xE97037);
    M.Oval({11,0,-9},{12,10.2,5},0x852C34);
    for(double S:{-1.,1.})
    {
        Bud(M,{22,6*S,.2},{2.6,1.6,1.6},Ink);
        Spur(M,{20,6*S,1},{16,4*S,7},{0,1,0},2.6,1.6,C.Skin,C.Trim);
        for(int J=0;J<3;++J)
            M.Tube({9.-J*3,13*S,-4},{7.-J*3,14*S,-9},1.2,0,C.Trim,5);
        M.Tube({25,2*S,-6},{12,10*S,-6},1.35,1.15,0x692836,6);
        for(double J:{0.,1.})
            M.Tube({16+J*4,9*S-J*1.25*S,-4},{17+J*4,9*S-J*1.25*S,-9+J},1.4,0,Bone,6);
        Eye(G,{13,11.7*S,0},34*S,3.66,0xFFFFCE53,.27);
        M.Tube({15,6.5*S,1},{5,15*S,7},2,3.8,C.Skin,6);
        M.Tube({1,9*S,9},{-9,16*S,16},5.2,3.3,Ink,8);
        M.Tube({-9,16*S,16},{-19,15*S,25},3.3,.15,0xEFC286,8);
        M.Tube({-5,13*S,13},{-6.1,14*S,14},4.85,4.55,C.Trim,8);
        for(int I=0;I<3;++I)
        {
            const V A(5.,9*S,I*4.-8);
            const V B(-12-I*3.,20*S,I*9.-8);
            Spur(M,A,B,{0,0,1},5.1,4.2,C.Skin,0xDA6737);
            Spur(M,FMath::Lerp(A,B,.65),B+V(-4,1.4*S,1),{0,0,1},1.7,1.8,C.Trim,C.Glow);
        }
    }
    for(int J=0;J<3;++J)
        Spur(M,{10.-7*J,0,6},{4.-11*J,0,19.+2*J},{0,1,0},4,4.9,C.Trim,C.Glow);
}

void Cephalopod(FRig G,FPalette C)
{
    auto& M=G.Head;
    M.Oval({-4,0,6},{17,16,19},0x44859B,R(-18,0,0));
    M.Oval({3,0,5},{13.8,15.3,16},C.Skin,R(-16,0,0));
    Spur(M,{17,0,4},{12,0,20},{0,1,0},4.4,4.1,C.Armor,C.Trim);
    Spur(M,{18.1,0,6},{14.5,0,18},{0,1,0},2.6,3.9,C.Glow,C.Glow);
    for(double S:{-1.,1.})
    {
        Eye(G,{12,10.4*S,0},35*S,4.45,0xFFFFAD51,.28);
        for(int J=0;J<3;++J)
        {
            const V Start(14.-J*.72,(5.+J*2.4)*S,6.);
            Spur(M,Start,Start+V(-6,2*S,13.-J*2.4),{0,1,0},1.5,2.2,0x246880,C.Trim);
        }
        Spur(M,{-8,8*S,11},{-14,25*S,19},{0,0,1},5.6,3.5,0x8B57BF,C.Trim);
        for(int J=0;J<4;++J)
            Bud(M,{4.-J*4,13.4*S,10.+2*J},{1.5,1.4,1.4},C.Glow);
        for(int I=0;I<3;++I)
        {
            const V A(11.-6*I,(3+5.*I)*S,-5.);
            const V B(18.-5*I,(4+7.*I)*S,-12.-1.5*I);
            const V D(19.-5*I,(9+5.*I)*S,-22.+I);
            const V Tip(21.-5*I,(10+6.*I)*S,-17.+I);
            M.Tube(A,B,4.4,3.4,C.Skin,8);
            M.Tube(B,D,3.5,2.12,0x468C9E,8);
            M.Tube(D,Tip,2.2,.6,C.Trim,8);
            M.Tube(B,FMath::Lerp(B,D,.2),3.6,3.2,C.Glow,8);
        }
    }
}

void Tortoise(FRig G,FPalette C)
{
    auto& M=G.Head;
    M.Oval({4,0,0},{17,17,14.4},C.Skin);
    M.Oval({12,0,-7},{11,14,6.7},0xD7D183);
    Bud(M,{18,0,-3},{7,11,4.3},0xB89952);
    for(double S:{-1.,1.})
    {
        Eye(G,{17.3,12.1*S,0},30*S,4.05,0xFF66E5BF,.58);
        M.Tube({18,8*S,3.9},{7,16*S,6.1},1.5,2.1,0x718C53,7);
        Bud(M,{23,4*S,-2},{1.7,1.1,1.4},Ink);
        M.Tube({23,0,-6},{19,9*S,-6},.9,.79,Ink,6);
        M.Tube({21,5*S,1},{15,7*S,7},.84,.5,0x547849,5);
        Spur(M,{17,10*S,-4},{11,19*S,-8},{0,0,1},2.3,2.8,0x547849,C.Trim);
        Spur(M,{13,8*S,-9},{10,12*S,-17},{0,1,0},3,3,0x628450,Bone);
        for(int I=0;I<3;++I)
            M.Tube({5.-I*5.,15*S,0},{5.-I*5.,17*S,0},3.5,3.-I*.5,0x628450,6);
    }
    M.Tube({0,0,7},{-2,0,14},17,13,C.Armor,10);
    M.Tube({-2,0,14},{-3,0,17},13,6,Metal,10);
    M.Tube({0,0,6},{0,0,8},18.2,17.4,C.Trim,10);
}

void Cyclops(FRig G,FPalette C)
{
    auto& M=G.Head;
    M.Box({-1,0,1},{26,29,23},Metal);
    M.Box({-3,0,12},{23,34,7},C.Armor,R(7,0,0));
    M.Box({-4,0,-11},{17,20,7},Ink);
    for(double S:{-1.,1.})
    {
        M.Box({4,13*S,-3},{14,8,24},C.Armor,R(12,0,0));
        M.Box({2,15*S,8},{16,6,5},C.Trim,R(12,0,0));
        M.Tube({-6,16*S,4},{-12,18*S,20},2.7,2,Metal,6);
        M.Tube({-12,18*S,19},{-12.5,18*S,21},2.1,2,C.Glow,6);
        for(int J=-1;J<=1;++J)
            M.Box({13,13*S,-4.+J*3},{2,4,1.7},J==0?C.Glow:Ink);
    }
    auto Lens=[&](FVMesh& Target,double A,double B,float Radius,uint32 Shade){
        Target.Tube({A,0,0},{B,0,0},Radius,Radius,Shade,14);
    };
    Lens(M,4,15,12,Ink);
    Lens(M,14,16,10.3,C.Trim);
    Lens(M,16,18,9.1,Metal);
    Lens(M,18,18.6,8.3,Ink);
    Lens(G.Eyes,18.6,19,7.1,C.Glow);
    Lens(G.Eyes,19,19.4,5.3,0x184264);
    Lens(G.Eyes,19.4,19.9,3.4,0xFFFFFFFF);
    Bud(G.Eyes,{20,-3.8,3.9},{.6,1.8,1.8},0xFFFFFFFF);
    M.Box({8,0,13},{17,34,3},C.Trim,R(8,0,0));
    for(int J=-2;J<=2;++J) M.Box({5,4.*J,16},{10,2,1.3},Ink,R(7,0,0));
}

void Raptor(FRig G,FPalette C,bool Owl)
{
    auto& M=G.Head;
    const uint32 Bib=Owl?0xCAD8EA:0xEED3A6;
    const uint32 Mask=Owl?C.Trim:0x3C2D35;
    M.Oval({-1,0,1},{16,Owl?18.:15.,Owl?16.:14.},C.Skin);
    for(double S:{-1.,1.})
    {
        if(Owl)
        {
            M.Oval({10,8.6*S,0},{6,10.7,11},Bib,R(0,22*S,0));
            M.Oval({11,8.9*S,0},{6.25,9,9.8},White,R(0,22*S,0));
            Spur(M,{4,10*S,6},{-9,23*S,21},{0,1,0},6.7,5,Bib,White);
            Eye(G,{16,10.2*S,0},16*S,5.5,0xFFFFBF43,.66);
            M.Tube({18,S*3.,5.5},{8,S*17.,11},1.6,3.2,C.Trim,6);
        }
        else
        {
            Spur(M,{14,7*S,4},{-11,17*S,13},{1,0,0},4.3,6.5,Bib,White);
            Spur(M,{14,7*S,-1},{2,10*S,-15},{0,1,0},6,7,Mask,Mask);
            Eye(G,{12,9.1*S,0},27*S,3.4,0xFFFFD64F);
            M.Tube({15,5*S,1.4},{8,13*S,5},1.5,2.7,Mask,7);
        }
        for(int J=0;J<3;++J)
            Spur(M,{3,(8+J*1.8)*S,0.},{-6-J*4.,(17.-J*1.5)*S,-17.+J*5},{0,1,0},5.1,5.,Bib,C.Skin);
        for(int J=0;J<3;++J)
            Spur(M,{13,(8.+J*2)*S,-4},{7.-J*2,(13.+J*3)*S,-15.+J*3},{0,1,0},2.6,2.8,Bib,J?C.Trim:White);
    }
    if(Owl)
        Spur(M,{12,0,3},{21,0,-10},{0,1,0},4.6,4,Ink,0x51597A);
    else
    {
        M.Oval({16,0,-4},{9,7,5.5},0xEE9E35);
        M.Tube({21,0,-3},{26,0,-6},5.4,3.8,0xFCCA4C,8);
        M.Tube({26,0,-6},{23,0,-14},3.84,0,Ink,8);
        Bud(M,{15,0,-9},{7,6,2},0x79453B);
    }
}

void Bat(FRig G,FPalette C)
{
    auto& M=G.Head;
    M.Oval({0,0,1},{14,17,14},C.Skin);
    M.Oval({6,0,-7},{12,11,7.5},0x9E7997);
    for(double S:{-1.,1.})
    {
        Ear(M,S,{-11,33*S,27},11.8,C.Skin,C.Trim);
        Spur(M,{9,9*S,-4},{-1,22*S,-8},{0,0,1},4,3.5,0xAE729B,0xF895AE);
        Spur(M,{8,8*S,-6},{-4,20*S,-14},{0,0,1},3,4,0xAE729B,C.Skin);
        Spur(M,{1,13*S,8},{-17,31*S,4},{0,0,1},5,5,C.Armor,C.Skin);
        Eye(G,{11.8,10*S,0},29*S,3.8,0xFFFF81B5);
        M.Tube({16,7*S,2},{7,14*S,6},1.8,2.8,Ink,6);
        M.Tube({17,0,-8},{14,8*S,-6},1.,1.1,Ink,6);
        M.Tube({16,6*S,-7},{17,5*S,-13},1.66,.12,White,7);
        Bud(M,{17,2.6*S,-2.2},{4.4,3,3.4},C.Trim);
        Bud(M,{20.6,3*S,-2.1},{1.3,1.3,1.8},Ink);
    }
    Spur(M,{15,0,-7},{19,0,5},{0,1,0},3.2,2,C.Trim,0xFF92AD);
}

void Mantis(FRig G,FPalette C)
{
    auto& M=G.Head;
    M.Tube({0,0,-12},{-2,0,8},7,17,C.Skin,7);
    M.Tube({-2,0,8},{-5,0,15},17,7,C.Armor,7);
    Spur(M,{3,0,11},{17,0,-10},{0,1,0},8,7,C.Skin,C.Armor);
    for(double S:{-1.,1.})
    {
        // Faceted compound eyes and long, forward-leaning feelers.
        const R Face(18,36*S,0);
        M.Oval({6,13*S,0},{8,7.7,11.3},Ink,Face,9,5);
        G.Eyes.Oval({8,15*S,0},{7.7,7,10.4},0xFFEF9F31,Face,9,5);
        Bud(G.Eyes,{14.4,15*S,.3},{2.5,2.7,5.4},0x462132,Face);
        Bud(G.Eyes,{16,15*S,3},{1.1,1.8,2},0xFFFFFFCD,Face);
        M.Tube({11,8*S,7},{4,23*S,11},2.3,.1,C.Trim,6);
        M.Tube({4,6*S,8},{2,9*S,25},1.75,1.2,Ink,6);
        M.Tube({2,9*S,25},{14,17*S,31},1.3,.45,Ink,6);
        Bud(M,{14,17*S,31},{1.3,1.3,2.3},C.Glow);
        M.Tube({11,6*S,-7},{15,5*S,-13},3.15,1.8,C.Trim,6);
        M.Tube({15,5*S,-13},{17,1*S,-10},1.9,.1,Bone,6);
    }
}

void Treant(FRig G,FPalette C)
{
    auto& M=G.Head;
    M.Tube({6,0,-13},{-1,0,13},8,16,C.Skin,8);
    M.Tube({3,0,-6},{1,0,5},14,15,Ink,8);
    for(double S:{-1.,1.})
    {
        const V A(0,9*S,6),B(-5,18*S,21),D(-9,28*S,27);
        M.Tube(A,B,4.6,3.3,C.Skin,7);
        M.Tube(B,D,3.3,1.9,C.Skin,6);
        M.Tube(D,{-8,32*S,35},2.,0,Bone,6);
        M.Tube(B,{-3,18*S,33},2.5,0,Bone,6);
        M.Tube({-3,14*S,16},{4,10*S,26},2.4,0,Bone,6);
        Spur(M,D,{-10,37*S,26},{0,0,1},3.5,1.5,C.Armor,C.Trim);
        Spur(M,{0,7*S,-4},{-7,29*S,13},{0,0,1},7,4,C.Armor,C.Trim);
        Spur(M,{18,0,2},{1,17*S,15},{0,0,1},5.3,6.2,C.Skin,0xD58C51);
        Spur(M,{9,10*S,3},{12,6*S,-21},{1,0,0},4.2,4.3,C.Armor,C.Trim);
        Spur(M,{10,10*S,-2},{9,14*S,-16},{1,0,0},3.1,4,C.Trim,0xF8BC44);
        Spur(M,{14,5*S,-6},{18,1*S,-24},{0,1,0},3.5,4,C.Skin,Bone);
        Eye(G,{12.5,7*S,0},26*S,3.5,C.Glow,.25);
    }
    Spur(M,{10,0,11},{17,0,-13},{0,1,0},4.1,5,C.Skin,0xD58C51);
    Spur(M,{7,0,9},{2,0,23},{0,1,0},6.2,5,C.Armor,C.Trim);
}

void Hare(FRig G,FPalette C)
{
    auto& M=G.Head;
    M.Oval({0,0,1},{15,16,15},C.Skin);
    for(double S:{-1.,1.})
    {
        Ear(M,S,S>0?V(-16,24,31):V(-10,-14,40),6.8,C.Skin,0xF5989D);
        Spur(M,{7,10*S,-4},{1,21*S,-12},{0,0,1},4,3,C.Skin,White);
        M.Tube({13,4*S,5.8},{9,11*S,7},1.1,.61,0x71465F,6);
        M.Tube({-3,10*S,10},{-4.8,11*S,14},6.2,6,C.Armor,8);
        M.Tube({-5,11.4*S,15},{-5.8,11.9*S,17},6,6,C.Trim,8);
        Eye(G,{13.6,9.2*S,0},32*S,3.85,0xFF56D7DF,.75);
        Bud(M,{12,5*S,-6},{7.8,7,6},0xFFF7E1);
        Bud(M,{0,15*S,0},{7,4,7},C.Armor);
        M.Tube({-1,16*S,0},{-1,21*S,0},4,3.3,C.Trim,8);
        M.Tube({19,0,-4},{19.4,3*S,-7},.45,.4,0x71465F,5);
        M.Tube({19.4,3*S,-7},{18.8,6*S,-6},.42,.3,0x71465F,5);
        M.Tube({15,7*S,-5},{16,20*S,-3},.5,.24,Metal,5);
        M.Tube({15,7*S,-6},{15,20*S,-7},.5,.24,Metal,5);
    }
    Bud(M,{18,0,-3},{2.8,3.4,2.1},C.Trim);
    M.Box({16,0,-11},{3,5,4},White,R(12,0,0));
}

void Golem(FRig G,FPalette C)
{
    auto& M=G.Head;
    M.Tube({0,0,-12},{-2,0,12},14,17,Metal,7);
    M.Box({10,0,0},{12,24,10},Ink);
    M.Box({12,0,-8},{13,23,9},C.Skin,R(-11,0,0));
    M.Box({-3,0,12},{24,25,10},C.Skin,R(13,0,0));
    for(double S:{-1.,1.})
    {
        M.Box({10,8*S,8},{17,19,11},0x776B68,R(-8,11*S,-14*S));
        M.Box({2,15*S,-3},{18,7,21},C.Skin,R(-14,3*S,17*S));
        M.Box({13,11*S,-8},{15,7,10},C.Armor,R(-11,9*S,19*S));
        M.Box({19,8*S,-8},{2,4,3},C.Glow);
        G.Eyes.Box({16.7,7*S,0},{2,9,3.2},C.Glow,R(0,0,-12*S));
        G.Eyes.Box({17.9,7*S,0},{.55,2.3,3.7},0xFFFFFFFF);
        M.Tube({19,8*S,5},{17,12*S,10},.72,1,C.Glow,4);
        M.Tube({17,12*S,10},{16,9*S,14},1,.15,C.Glow,4);
        Spur(M,{-6,8*S,11},{-9,18*S,25},{1,0,0},7,5,C.Skin,0x998B85);
    }
    Spur(M,{12,0,14},{20,0,-6},{0,1,0},4.3,5,C.Armor,C.Trim);
}

// A tapered elliptical ring keeps the contours of a collar, tunic or belt
// independent of the limb lengths used by the two-link solver.
void Band(FVMesh& M,double Z,double Top,double A,double B,double Width,uint32 Shade)
{
    constexpr int N=12;
    auto Edge=[&](int I,double R0,double H){
        return V(R0*FMath::Cos(UE_TWO_PI*I/N),R0*Width*FMath::Sin(UE_TWO_PI*I/N),H);
    };
    for(int I=0;I<N;++I)
    {
        const V X=Edge(I,A,Z),Y=Edge(I+1,A,Z),U=Edge(I+1,B,Top),W=Edge(I,B,Top);
        M.Quad(X,Y,U,W,Shade);
        M.Tri({0,0,Z},Y,X,Shade);
        M.Tri({0,0,Top},W,U,Shade);
    }
}

void Uniform(FVMesh& M,int Op,FPalette C,double W)
{
    const bool Heavy=W>1.09;
    const bool Cape=Op==4 || Op==7 || Op==8 || Op==10;
    const double D=15*W;
    const double Chest=21*W;
    Band(M,1,34,12*W,13*W,1.34,Silk);
    Band(M,25,47,12.5*W,D,1.48,C.Armor);
    Band(M,47,55,D,D*.75,1.48,C.Armor);
    Band(M,51,64,9,7,1,Op==4?C.Glow:Ink);
    if(Cape)
    {
        Band(M,-19,15,18.5*W,12*W,1.52,C.Armor);
        Band(M,-19,-16,19*W,18.5*W,1.52,C.Trim);
        Band(M,44,50,D*1.14,D*1.09,1.53,Op==4?C.Trim:Silk);
        Band(M,50,52,D*1.10,D*1.04,1.53,C.Glow);
    }
    else
    {
        Band(M,10,16,D*.89,D*.84,1.42,Ink);
        for(int I=0;I<3;++I)
            Band(M,15+I*4,18+I*4,D*.82,D*.87,1.36,I==2?C.Trim:Metal);
        Band(M,52,56,12.5*W,14*W,1.45,Heavy?C.Trim:Metal);
    }
    M.Oval({0,0,3},{D,18*W,11},Cape?C.Armor:Ink);
    Band(M,3,9,D+1,D,1.35,Ink);
    M.Box({D+1,0,6},{3,11,6.6},C.Trim);
    M.Box({D+2.5,0,6},{1,6,2.5},C.Glow);
    M.Box({D,0,40},{4,16,13},Ink,R(-6,0,0));

    for(double S:{-1.,1.})
    {
        M.Box({6,18*W*S,6},{10,8,11},Cape?Metal:C.Armor,R(0,-22*S,0));
        M.Box({8,20*W*S,9},{9,6,4},C.Trim,R(0,-22*S,0));
        M.Tube({D,5*S,37},{D*.6,18*W*S,47},3.1,4.,C.Trim,6);
        if(Heavy)
        {
            M.Box({11,14*W*S,35},{10,13,16},Metal,R(0,12*S,-12*S));
            M.Box({15,13*W*S,36},{6,10,12},C.Armor,R(-7,12*S,-12*S));
        }
    }

    if(Op==5)
    {
        // Plated carapace extends beyond both shoulders.
        M.Oval({-14,0,35},{16,32,34},C.Trim);
        M.Oval({-18,0,35},{16,30,32},Ink);
        for(int I=-1;I<=1;++I)
        {
            M.Tube({-20,0,35.+I*18},{-36.+4*FMath::Abs(I),0,35.+I*18},10,10,C.Armor,6);
            for(double S:{-1.,1.})
                M.Tube({-18,14*S,35.+I*15},{-29,19*S,35.+I*15},10,9,C.Armor,6);
        }
    }
    else if(Op==4)
    {
        // Suspended pieces form an interrupted halo behind the mantle.
        for(int J=-5;J<=5;++J)
        {
            auto Arc=[](double T){return V(-20,35*FMath::Sin(T),66+35*FMath::Cos(T));};
            M.Tube(Arc(.4*J-.16),Arc(.4*J+.16),1.25,1.25,C.Glow,6);
            Spur(M,Arc(.4*J),Arc(.4*J)+V(0,9*FMath::Sin(.4*J),9*FMath::Cos(.4*J)),{1,0,0},3,3,C.Armor,C.Trim);
        }
    }
    else if(Op==2 || Op==12)
    {
        const uint32 Scarf=Op==2?C.Trim:0xE44853;
        Band(M,46,51,16,17,1.31,Scarf);
        Band(M,51,54,17,14,1.32,Scarf);
        Spur(M,{-9,-12,52},{-36,-25,17},{0,1,0},7.5,3,Scarf,Scarf);
        Spur(M,{-10,-10,51},{-46,-11,36},{0,0,1},6,2,Scarf,Scarf);
    }
    else
    {
        M.Box({-15,0,34},{11,26,31},Ink);
        M.Box({-21,0,34},{5,21,21},C.Armor);
        for(int J=0;J<3;++J) M.Box({-24,0,31.+4*J},{2,13,2},J?Metal:C.Glow);
    }

    for(double S:{-1.,1.})
    {
        switch(Op)
        {
        case 0:
            M.Box({0,Chest*S,49},{25,16,17},Metal,R(0,0,-15*S));
            M.Box({1,Chest*S,53},{27,17,12},C.Armor,R(0,0,-15*S));
            M.Box({15,Chest*S,53},{1.6,15,5},C.Trim,R(0,0,-15*S));
            break;
        case 1:
            M.Tube({-16,17*S,24},{-16,17*S,56},6,6,C.Trim,10);
            M.Tube({-16,17*S,42},{-16,17*S,54},6.25,6.25,C.Glow,10);
            M.Tube({-16,17*S,55},{-16,17*S,61},6.4,4,C.Armor,10);
            break;
        case 3:
        case 10:
            for(int I=0;I<4;++I)
            {
                const V End(-23-I*3.,S*(32.+2*I),68.-I*11);
                Spur(M,{-6,16*S,49.-I*5},End,{0,0,1},7,6,C.Armor,C.Trim);
                if(Op==3) Spur(M,End,End+V(-6,6*S,2),{0,0,1},2.3,2,C.Trim,C.Glow);
                else Bud(M,End,{3.1,3.1,4},C.Glow);
            }
            break;
        case 6:
            M.Box({-13,24*S,51},{18,12,30},C.Armor,R(12,0,0));
            for(int I=0;I<3;++I)
                M.Box({-3,24*S,55.+I*3},{5,9,1.3},C.Glow);
            break;
        case 7:
        case 11:
            for(int I=0;I<6;++I)
            {
                const V End(-32-I*2.,S*(21+3.*I),-4.+I*10);
                Spur(M,{-5,13*S,49},End,{0,1,0},10,7,C.Skin,I%2?C.Trim:C.Armor);
            }
            break;
        case 8:
            Spur(M,{-10,9*S,44},{-24,26*S,-11},{0,1,0},15,5,Ink,C.Trim);
            M.Tube({-18,16*S,15},{-14,38*S,63},3.6,1.5,C.Armor,7);
            M.Tube({-14,38*S,63},{-26,27*S,-13},1.6,.2,C.Trim,7);
            Spur(M,{-12,34*S,60},{-24,27*S,-9},{0,1,0},9,4,C.Armor,C.Trim);
            break;
        case 9:
            M.Tube({-11,12*S,43},{-16,26*S,65},3.5,2,C.Trim,7);
            Spur(M,{-16,26*S,65},{-12,36*S,17},{0,1,0},6,3,C.Armor,C.Glow);
            break;
        case 12:
            M.Tube({-11,12*S,25},{-28,18*S,44},5.3,4.5,C.Armor,8);
            M.Tube({-11,12*S,25},{-10,11*S,22},5,5,C.Glow,8);
            break;
        case 13:
            for(int I=0;I<3;++I)
            {
                const V At(-12.+I*8,26*S,52.+I*3);
                M.Box(At,{12,21,17},I==2?C.Armor:C.Skin,R(0,0,12*S));
                M.Box(At+V(0,0,9),{9,15,2},C.Glow,R(0,0,12*S));
            }
            break;
        }
    }

    // Different identifiers remain legible when every pilot wears the same finish.
    if(Op==1 || Op==10)
    {
        M.Box({D+2,0,40},{2,11,3.7},C.Glow);
        M.Box({D+2.1,0,40},{2,3.7,11},C.Glow);
    }
    else if(Cape || Op==9)
        Spur(M,{D+2,0,32},{D+2,0,48},{0,1,0},5,3,C.Glow,C.Glow);
    else
        for(int I=-1;I<=1;++I) M.Box({D+2,I*4.,40},{2,2,9.-3*FMath::Abs(I)},C.Glow);
}

// Folded cloth and lamellar panels. The raised middle crease catches light
// across the pose and the contrasting hem wraps around to the back.
void Panel(FVMesh& M,V A,V B,V Across,double Start,double End,uint32 Fabric,uint32 Hem)
{
    const V Normal=((B-A)^Across).GetSafeNormal();
    const V X=(Normal^(B-A)).GetSafeNormal();
    const V Stop=FMath::Lerp(A,B,.87);
    auto Fold=[&](V Top,V Bottom,double W0,double W1,uint32 Cloth)
    {
        for(double S:{-1.,1.})
        {
            const V U=Top+X*W0*S,V0=Bottom+X*W1*S;
            const V D=Top+Normal*2.4,E=Bottom+Normal*2.4;
            // A tiny fabric sheen also keeps these double-sided folds out
            // of the reverse shell, their ink is the piping along the edge.
            M.Quad(U,V0,E,D,Cloth|0x04000000u);
            M.Quad(D,E,V0,U,Cloth|0x04000000u);
            M.Tube(U,V0,.7,.65,Ink,4);
        }
    };
    Fold(A,Stop,Start,FMath::Lerp(Start,End,.87),Fabric);
    Fold(Stop,B,FMath::Lerp(Start,End,.87),End,Hem);
    if((A-B).Size()>30 && Start>=7)
    {
        // Paint an elongated lozenge across the crease on each face. The
        // band runs around the hem, short broken accents catch one edge.
        for(double Face:{-1.,1.})
        {
            const V N=Normal*(Face>0?2.98:1.67);
            const V Mid=FMath::Lerp(A,B,.65)+N;
            const V High=FMath::Lerp(A,B,.43)+N,Low=FMath::Lerp(A,B,.81)+N;
            for(double S:{-1.,1.})
            {
                const V P=Mid+X*(End*.42*S)-Normal*.96;
                const V Q=Mid+X*(End*.19*S)-Normal*.46;
                if(S*Face<0) M.Quad(High,P,Low,Q,Hem|0x12000000u);
                else M.Quad(High,Q,Low,P,Hem|0x12000000u);
            }
        }
    }
}

void Costume(FVMesh& M,int Op,FPalette C,double W)
{
    constexpr uint32 Saffron=0xFFA935,Cherry=0xCC3546,Indigo=0x292344;
    const double D=15*W;
    const V Y(0,1,0),Z(0,0,1);
    // Asymmetry in the large masses reads even when viewed from a distance.
    switch(Op)
    {
    case 0: // gunner's cartridge sling and reinforced side apron
        Panel(M,{13,16,9},{16,28,-25},Y,9,6,C.Trim,Bone);
        for(int I=0;I<4;++I)
        {
            const V A(16.,-15.-I*4.4,41.+I*2.2);
            M.Tube(A,A+Z*10,2.28,2.1,0xB45B32,7);
            M.Tube(A+Z*9,A+Z*13,2.2,.18,Bone,7);
        }
        break;
    case 1: // med bag with a raised enamel cross
        M.Box({8,20,-5},{13,13,19},C.Trim,R(0,8,0));
        M.Box({15,20,-5},{2,9,3},White);
        M.Box({15.2,20,-5},{2,3,10},White);
        break;
    case 2: // striped desert sash
        Panel(M,{-9,-11,51},{-27,-55,42},Z,6,9,Saffron,Bone);
        Panel(M,{-10,-9,49},{-41,-42,30},Z,7,3,Cherry,Saffron);
        Panel(M,{12,-9,7},{19,-32,-36},Y,7,4,Saffron,Cherry);
        break;
    case 3: // copper ring and a torn pennant
        Panel(M,{16,7,7},{22,10,-32},Y,10,2,Cherry,Saffron);
        M.Tube({14,7,5},{19,7,5},5.4,5.3,Saffron,10);
        M.Tube({19,7,5},{20,7,5},3.3,3.3,Indigo,10);
        break;
    case 4: // pearl chain on the high collar
        for(int I=-3;I<=3;++I)
            Bud(M,{17.-.55*I*I,6.*I,49.+I*I*.68},V(I?2.27:3.85),I?Bone:C.Glow);
        break;
    case 5: // lacquered tassets
        Panel(M,{18,0,7},{22,0,-31},Y,10,6,C.Armor,Saffron);
        for(int I=0;I<3;++I)
            M.Tube({21.+I,-8.+I,-3.-I*7},{21.+I,8.-I,-3.-I*7},.96,.96,C.Trim,5);
        break;
    case 6: // asymmetric survey mast and radar vanes
        M.Tube({-12,25,59},{-12,25,86},1.8,1.2,Ink,6);
        for(int I=0;I<3;++I)
            M.Box({-11,27,76.+I*5},{4,13.-I*2,2.7},I==2?C.Glow:C.Trim,R(0,0,13));
        break;
    case 7: // frost quills
        for(int I=-2;I<=2;++I)
            Spur(M,{16,5.*I,-8},{22,8.*I,-42.+FMath::Abs(I)*7},Y,5,3.3,C.Trim,White);
        break;
    case 8: // split crimson train
        Panel(M,{-6,18,23},{-46,56,-50},Y,7,14,Indigo,Cherry);
        Panel(M,{-8,-18,23},{-35,-38,-45},Y,7,11,Indigo,C.Trim);
        break;
    case 9: // blade-shaped forewings
        for(double S:{-1.,1.})
            Spur(M,{-7,12*S,14},{-38,39*S,-47},Y,12,4.5,C.Trim,C.Armor);
        break;
    case 10: // layered autumn leaves
        for(int I=-3;I<=3;++I)
            Spur(M,{15,6.*I,3},{19,11.*I,-42.+5*FMath::Abs(I)},Y,7,3.5,C.Armor,I%2?C.Trim:0xDEA142);
        break;
    case 11: // red flight scarf
        Band(M,50,57,15,16,1.4,Cherry);
        Panel(M,{-8,10,55},{-42,43,31},Z,6,9,Cherry,Bone);
        break;
    case 12: // twin racing streamers
        Panel(M,{-5,10,53},{-41,42,55},Z,6,6,Cherry,White);
        Panel(M,{-6,13,52},{-33,48,42},Z,5,3,C.Trim,White);
        break;
    case 13: // glowing fissures in the pauldrons
        for(double S:{-1.,1.})
        {
            Spur(M,{3,29*S,55},{-4,43*S,71},Y,7,9,C.Skin,C.Armor);
            Spur(M,{2,34*S,58},{-3,47*S,63},Z,6,6,C.Armor,C.Trim);
            Spur(M,{9,33*S,55},{-3,43*S,67},Y,1.4,1.5,C.Glow,C.Glow);
        }
        break;
    }
    for(double S:{-1.,1.})
    {
        if(Op==1 || Op==4 || Op==7 || Op==8 || Op==10 || Op==11)
        {
            // Split coat skirts flare behind the thighs, clear of the knees.
            const uint32 Cloth=Op==8?Indigo:Op==7?White:Op==11?0x6D3740:C.Armor;
            Panel(M,{-7,12*S,20},{-24,(Op==4?39.:31.)*S,Op==4?-61.:-42.},Y,10,13,Cloth,C.Trim);
            Panel(M,{-11,5*S,20},{-28,11*S,Op==4?-57.:-34.},Y,9,12,Cloth,C.Trim);
        }
        if(Op==0 || Op==5 || Op==6 || Op==13)
        {
            // Three overlapping tiers of plate armor at each hip.
            for(int I=0;I<3;++I)
            {
                const V A(4.,(17.*W+I*3)*S,5.-I*8);
                M.Box(A,{19.-I*2,8,11},I==1?Metal:C.Armor,R(0,15*S,-19*S));
                M.Box(A+V(0,1.5*S,-4),{20.-I*2,9,2},C.Trim,R(0,15*S,-19*S));
            }
        }
        // Brass collar clasps with recessed studs.
        M.Tube({D*.5,15*S,46},{D+.6,15*S,46},3.3,3.2,Ink,7);
        M.Tube({D+.6,15*S,46},{D+1,15*S,46},2.2,2.1,Op==6?White:Bone,7);
    }
}

void Limbs(FRig G,int Op,FPalette C,double W)
{
    // The same lengths must match PoseArm and Link. The ends stay put even
    // on the lightest runner or the heaviest armor.
    const bool Heavy=W>1.09;
    const bool Bird=Op==7 || Op==11;
    const bool Runner=Op==2 || Op==9 || Op==12;
    const bool Organic=Op==3 || Op==9 || Op==10 || Op==13;
    auto& T=G.Thigh;
    auto& S=G.Shin;
    auto& B=G.Boot;
    auto& A=G.Upper;
    auto& F=G.Lower;
    T.Tube({0,0,0},{40,0,0},11*W,7.4*W,Silk,10);
    Bud(T,{4,0,0},V(11,11,11)*W,Silk);
    T.Tube({8,0,0},{13,0,0},11*W,11*W,Ink,10);
    T.Tube({14,0,0},{29,0,0},10.6*W,9.7*W,Heavy?C.Armor:Metal,10);
    if(Runner || Op==11)
    {
        // Runner's chevrons and the flight suit's double gold stripe.
        for(int I=0;I<2;++I) for(double Side:{-1.,1.})
            T.Tube({18.+I*5,6.8*W*Side,7.3*W},{23.+I*5,0,10*W},
                1.13,1.32,I?C.Trim:C.Armor,5);
    }
    else if(Heavy)
    {
        T.Box({21,0,9*W},{12,13*W,4*W},C.Armor,R(-5,0,0));
        for(double Side:{-1.,1.})
            T.Tube({19,Side*4*W,10*W},{19,Side*4*W,11.7*W},1.2,1.,Ink,6);
    }
    T.Tube({30,0,0},{32,0,0},9.8*W,9.7*W,C.Trim,10);
    S.Tube({0,0,0},{40,0,0},8.4*W,5.9*W,Ink,10);
    // Shin shield folds over a soft joint, with a distinct ridge and knee.
    Spur(S,{-6,0,7*W},{29,0,6.8*W},{0,1,0},(Heavy?10.:7.8)*W,5.*W,Ink,C.Armor);
    if(Heavy)
    {
        S.Box({5,0,10*W},{12,13*W,4.7*W},C.Armor,R(7,0,0));
        S.Box({3,0,12.4*W},{3.6,11*W,1.3*W},C.Trim,R(7,0,0));
        S.Box({7,0,12.5*W},{1.54,6*W,1.2*W},C.Glow,R(7,0,0));
    }
    else if(Bird || Op==10)
    {
        for(double Side:{-1.,1.})
            Spur(S,{8,0,9*W},{-4,10*W*Side,9*W},{0,1,0},4,4,C.Trim,Op==10?C.Armor:White);
    }
    else
        Spur(S,{-4,0,9*W},{23,0,9*W},{0,1,0},5.6*W,4.*W,C.Armor,C.Trim);
    if(Runner || Bird)
        for(double Side:{-1.,1.})
            Spur(S,{14,6*W*Side,1},{-6,13*W*Side,-8},{0,0,1},4.5,3,C.Armor,C.Trim);
    if(Heavy)
    {
        Bud(S,{2,0,0},V(11,10,10)*W,Metal);
        S.Box({19,0,0},V(16,14,14)*W,Op==13?C.Skin:Metal);
    }
    else
        Bud(S,{0,0,0},V(9,9,9)*W,C.Trim);
    S.Tube({8,0,0},{24,0,0},9.2*W,7.3*W,Organic?C.Skin:C.Armor,9);
    S.Tube({24,0,0},{26,0,0},7.6*W,7.4*W,C.Glow,9);
    S.Tube({27,0,0},{31,0,0},7.4*W,7.1*W,C.Trim,9);
    Bud(B,{1,0,-1},V(10,8,9)*W,Metal);
    B.Box({5,0,-6},{29*W,15*W,9},Ink);
    B.Box({5,0,-10},{30*W,16*W,4},C.Trim);
    for(int I=0;I<4;++I)
        B.Box({(18.-I*8)*W,0,-10.4},{5*W,16.5*W,3.3},Ink);
    B.Box({7,0,1.5},{4.5*W,17*W,4},C.Trim,R(-14,0,0));
    Bud(B,{13,0,-4},V(8,8,6)*W,C.Armor);
    if(Bird || Organic || Op==0 || Op==5)
        for(int J=-1;J<=1;++J)
            B.Tube({15.,6.*J,-5},{24.-FMath::Abs(J)*2.,8.*J,-10},3.5,Op==0||Op==5?2.5:0.,Bird?0xE9AB44:Bone,7);
    if(Runner)
        Spur(B,{-4,0,-2},{-20,0,9},{0,1,0},5,5,C.Trim,C.Armor);

    A.Tube({0,0,0},{31,0,0},9.*W,6.4*W,Organic?C.Skin:Silk,10);
    Bud(A,{4,0,0},V(12,11,11)*W,C.Armor);
    A.Tube({9,0,0},{13,0,0},10.5*W,9.6*W,Ink,9);
    A.Tube({14,0,0},{16,0,0},9.4*W,9.1*W,C.Trim,9);
    A.Tube({16,0,0},{17,0,0},9.2*W,9.1*W,C.Glow,9);
    F.Tube({0,0,0},{29,0,0},7.*W,4.5,Ink,9);
    Bud(F,{0,0,0},V(7.8,7.8,7.8)*W,Metal);
    F.Tube({4,0,0},{19,0,0},8.6*W,6.4*W,C.Armor,9);
    F.Tube({19,0,0},{22,0,0},6.6*W,6.1*W,C.Trim,9);
    F.Tube({25,0,0},{27,0,0},5.35,5.2,C.Glow,9);
    if(Op==3 || Op==10 || Bird)
    {
        for(double D:{-1.,1.})
            Spur(A,{13,6*D,0},{-12,15*D,0},{0,0,1},6,5,Bird?C.Skin:C.Trim,C.Armor);
    }
    if(Heavy)
        F.Box({10,0,0},{13,15*W,14*W},Op==13?C.Skin:Metal);
}
}

double Width(int32 Op)
{
    constexpr double Sizes[]={1.18, .93, .88, 1.04, .95, 1.13, 1.11, .96, .90, .87, 1.05, .91, .86, 1.25};
    return Sizes[Op];
}

double Crown(int32 Op)
{
    constexpr double Heights[]={22,21,35,25,36,17,22,21,27,33,35,15,40,25};
    return Heights[Op];
}

void PathMarks(FVMesh& M,int32 Op,int32 Insignia,bool FirstPerson)
{
    if(Insignia<1 || Insignia>6) return;
    const int32 Count=1+(Insignia-1)%3;
    const bool Crystal=Insignia>3;
    const uint32 Glow=Palette[Op].Glow|0xFF000000u;
    const uint32 Accent=Crystal?0xAB6DFC:0xF78D30;
    // Seat the runes on the visible upper seam of the forearm. This space
    // moves with the two-link wrist pose and is independent of sight depth.
    const double Scale=FirstPerson?1.:1.43;
    for(int I=0;I<Count;++I)
    {
        const double X=FirstPerson?26.5-I*3.26:18.5-I*4.84;
        const double Radius=FirstPerson?4.86+.1*(26.5-X):Width(Op)*(6.87+.14*(18.5-X));
        const V Normal(0,.93,.368);
        const V A=V(X,0,0)+V(0,.63,.777)*Radius;
        auto At=[&](double Along,double Up){return A+(V(Along,0,0)+Normal*Up)*Scale;};
        const V Side(0,.368,-.93);
        M.Tube(At(0,-1.3),At(0,.55),1.62*Scale,1.56*Scale,Ink,6);
        M.Tube(At(0,.54),At(0,.94),1.56*Scale,1.38*Scale,Palette[Op].Trim,6);
        if(Crystal)
        {
            // A short ferrule and a faceted violet crystal with a bright core.
            M.Tube(At(0,.94),At(0,1.3),1.32*Scale,.89*Scale,Glow,6);
            Spur(M,At(0,1.18),At(.83,5.96),Side,1.96*Scale,1.41*Scale,0x533684,Accent);
            Spur(M,At(0,2),At(.83,6.14),Side,2.02*Scale,.58*Scale,Glow,Glow);
        }
        else
        {
            // Swept, paired serrations with a line of operator-colored enamel.
            Spur(M,At(.65,.37),At(-3.54,4.25),Side,1.97*Scale,1.21*Scale,0x9B431F,Accent);
            Spur(M,At(1,.94),At(-3.47,4.29),Side,2.1*Scale,.49*Scale,Glow,Glow);
            Spur(M,At(0,1.3),At(-2.02,5.28),Side,.81*Scale,.54*Scale,Accent,Bone);
        }
    }
}

void Build(FRig Mesh,int32 Op,uint32 Paint,int32 Insignia)
{
    FPalette C=Palette[Op];
    C.Armor=Paint;
    C.Glow|=0xFF000000;
    switch(Op)
    {
    case 0: Rhino(Mesh,C); break;
    case 1: Axolotl(Mesh,C); break;
    case 2: Jackal(Mesh,C); break;
    case 3: Drake(Mesh,C); break;
    case 4: Cephalopod(Mesh,C); break;
    case 5: Tortoise(Mesh,C); break;
    case 6: Cyclops(Mesh,C); break;
    case 7: Raptor(Mesh,C,true); break;
    case 8: Bat(Mesh,C); break;
    case 9: Mantis(Mesh,C); break;
    case 10: Treant(Mesh,C); break;
    case 11: Raptor(Mesh,C,false); break;
    case 12: Hare(Mesh,C); break;
    case 13: Golem(Mesh,C); break;
    }
    Uniform(Mesh.Torso,Op,C,Width(Op));
    Costume(Mesh.Torso,Op,C,Width(Op));
    Limbs(Mesh,Op,C,Width(Op));
    PathMarks(Mesh.Lower,Op,Insignia,false);
    FVMInk::Finish(Mesh.Head,.52);
    FVMInk::Finish(Mesh.Torso,.58);
    FVMInk::Finish(Mesh.Thigh,.48);
    FVMInk::Finish(Mesh.Shin,.58);
    FVMInk::Finish(Mesh.Boot,.51);
    FVMInk::Finish(Mesh.Upper,.48);
    FVMInk::Finish(Mesh.Lower,.42);
}

FTransform HeadPose(int32 Op,double Time,float Motion)
{
    const double Clock=Time*(1.65/Width(Op))+.65*Op;
    const double Breathe=FMath::Sin(Clock)*Motion;
    const double Turn=FMath::Sin(.57*Clock)*Motion;
    const double Tilt=Op==7?11.:Op==2||Op==12?7.:3.;
    // A quick look aside, a pause, then a slower return. Brisk head cocks
    // for the flyers and runners, deliberate nods for armored operators.
    const bool Alert=Op==1 || Op==2 || Op==7 || Op==9 || Op==11 || Op==12;
    const double T=FMath::Fmod(Time+Op*.47,Alert?5.8:7.7);
    const double Glance=Motion*(FMath::SmoothStep(2.,Alert?2.21:2.53,T)-FMath::SmoothStep(2.91,3.61,T));
    const double Side=Op%2?1.:-1.;
    const R Pose(Breathe*2.+Glance*(Alert?4.:-6.),Turn*(Op==7?14.:5.)+Side*Glance*(Alert?16.:8.),
        Tilt*Turn+Side*Glance*(Alert?9.:2.));
    return FTransform(Pose,V(0,0,Op==4?3.4+Breathe*2.:.7*Breathe));
}

float EyeOpen(int32 Op,double Time,float Motion)
{
    const double Phase=FMath::Fmod(Time+1.21*Op,3.9+.19*(Op%4))-2.34;
    double Blink=FMath::Abs(Phase);
    if(Op==1 || Op==7 || Op==12) Blink=FMath::Min(Blink,FMath::Abs(Phase-.28));
    if(Op==6 || Op==13) return 1.f-.18f*Motion*float(FMath::SmoothStep(0.,1.,1.-Blink/.42));
    return 1.f-.94f*Motion*float(FMath::SmoothStep(0.,1.,1.-Blink/.105));
}
}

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

// The grip rig is the one shared constraint. Everything around it is a
// different cut, with the natural materials left intact under paint changes.
void Totem(FVMesh& M,V P,double Radius,uint32 Rim,uint32 Luminous)
{
    M.Tube(P-V(2,0,0),P+V(2,0,0),Radius,Radius*.95,Ink,8);
    M.Tube(P+V(2,0,0),P+V(3,0,0),Radius*.84,Radius*.8,Rim,8);
    M.Tube(P+V(3,0,0),P+V(4,0,0),Radius*.48,Radius*.42,Luminous,4);
}

// A double sided membrane with contrasting radial panels. Unlike a flat
// silhouette card the finger bones bend separately around the leading edge.
void Web(FVMesh& M,V Shoulder,V Elbow,V Wrist,V Tip,V Lower,uint32 Cloth,uint32 Rib,uint32 Edge)
{
    M.Tube(Shoulder,Elbow,6,4.5,Rib,7);
    M.Tube(Elbow,Wrist,4.8,3.6,Rib,7);
    M.Tube(Wrist,Tip,3.5,1.1,Rib,7);
    Spur(M,Elbow,Elbow+(Elbow-Shoulder).GetSafeNormal()*17,V::ForwardVector,4,4,Rib,Edge);
    auto Sail=[&](V A,V B,V D,uint32 Pigment){
        M.Tri(A,B,D,Pigment|0x05000000u);
        M.Tri(D,B,A,Pigment|0x05000000u);
    };
    Sail(Elbow,Shoulder,Lower,Cloth);
    Sail(Elbow,Wrist,Tip,Cloth);
    V A=Lower;
    for(int I=1;I<=3;++I)
    {
        const V B=FMath::Lerp(Lower,Tip,I/3.)-V(0,0,I==3?0.:12.);
        const V Fold=FMath::Lerp((A+B)*.5,Elbow,.29)+V(-5,0,0);
        Sail(Elbow,A,Fold,Cloth);
        Sail(Elbow,Fold,B,Edge);
        M.Tube(A,Fold,.9,1.2,Ink,4);
        M.Tube(Fold,B,1.2,.9,Ink,4);
        M.Tube(Elbow,B,2.1,.55,Rib,5);
        A=B;
    }
}

// Sweep a tapered tube down a quadratic curl. Shared ring edges keep the
// bend continuous and the ink pass only traces the outside silhouette.
void Tendril(FVMesh& M,V Root,V Bend,V Tip,FPalette C)
{
    constexpr int Steps=9,Sides=7;
    const V Handle=Bend*2.-(Root+Tip)*.5;
    const V Plane=((Handle-Root)^(Tip-Handle)).GetSafeNormal();
    V Rings[2][Sides];
    for(int I=0;I<=Steps;++I)
    {
        const double T=double(I)/Steps,U=1.-T;
        const V Center=Root*(U*U)+Handle*(2.*T*U)+Tip*(T*T);
        const V Tangent=((Handle-Root)*U+(Tip-Handle)*T).GetSafeNormal();
        const V Edge=Tangent^Plane;
        const double Radius=.42+4.32*U;
        V* Now=Rings[I%2];
        V* Last=Rings[1-I%2];
        for(int J=0;J<Sides;++J)
        {
            const double Angle=J*UE_TWO_PI/Sides;
            Now[J]=Center+(Plane*FMath::Cos(Angle)+Edge*FMath::Sin(Angle))*Radius;
        }
        for(int J=0;J<Sides;++J)
        {
            const int Next=(J+1)%Sides;
            if(I==0) M.Tri(Center,Now[Next],Now[J],C.Armor);
            else M.Quad(Last[J],Last[Next],Now[Next],Now[J],I==1?C.Glow:I<6?C.Armor:C.Trim);
            if(I==Steps) M.Tri(Center,Now[J],Now[Next],C.Trim);
        }
    }
}

void Wardrobe(FRig G,int Op,FPalette C)
{
    auto& M=G.Torso;
    auto& H=G.Head;
    const V Up=V::UpVector,Across=V::RightVector,Front=V::ForwardVector;
    constexpr uint32 Gold=0xF7BD58,Leather=0x703D33,SilkRed=0xB52745;
    M.Tube({1,0,41},{4,0,66},12,10,Ink,9);
    auto Sides=[&](auto Sculpt){
        Sculpt(G.Mantle[0],-1.);
        Sculpt(G.Mantle[1],1.);
    };
    switch(Op)
    {
    case 0: // Vanguard. Breach suit with a blast shield and sprung shell racks.
        Band(M,-9,40,16,22,1.36,Silk);
        Band(M,18,49,16,21,1.46,C.Armor);
        Band(M,48,56,22,16,1.36,C.Trim);
        for(int J=0;J<3;++J)
            M.Box({16.+J,0,7.+J*6},{4,28.+J*3,5.2},J?Metal:Ink);
        M.Box({17,0,1},{7,14,7},C.Trim);
        Totem(M,{20,0,39},9,Metal,C.Glow);
        Sides([&](FVMesh& D,double S){
            M.Box({-18,12*S,34},{18,18,44},Metal,R(7,0,0));
            M.Box({-28,12*S,35},{5,15,34},C.Armor);
            M.Box({-31,12*S,46},{2,10,3},C.Glow);
            for(int J=0;J<3;++J)
            {
                const V P(-21,(14.+7*J)*S,54.-2*J);
                D.Tube(P-V(0,0,11),P+V(0,0,12),4.5,4.5,Ink,7);
                D.Tube(P+V(0,0,10),P+V(0,0,17),4.8,4.6,C.Trim,7);
                D.Tube(P+V(0,0,17),P+V(0,0,20),4.,2.8,Gold,7);
            }
            M.Box({0,22*S,0},{21,9,19},Metal,R(0,0,-9*S));
            M.Box({5,26*S,3},{14,5,13},C.Armor);
            M.Box({-1,34*S,50},{28,21,19},C.Armor,R(0,0,16*S));
            if(S<0) return;
            M.Box({2,43,43},{32,9,27},Ink,R(0,0,18));
            M.Box({2,45,44},{31,8,25},C.Trim,R(0,0,18));
            for(int I=-1;I<=1;++I)
                M.Box({I*8.,50,45},{3,3,13},Bone,R(22,0,18));
        });
        break;
    case 1: // Mender. Inflatable diving suit and two hovering barrier buoys.
        M.Oval({-2,0,21},{23,27,36},C.Armor);
        Band(M,12,21,23,24,1.18,C.Trim);
        Band(M,44,54,21,23,1.24,0x266575);
        Band(M,51,56,24,24,1.24,C.Trim);
        Band(M,52,53,24.6,24.6,1.24,C.Glow);
        M.Box({-21,0,28},{24,36,36},C.Trim);
        Bud(M,{-34,0,28},{5,16,16},0x204256);
        for(double Roll:{-32.,32.})
            M.Box({-39,Roll*.13,28},{2,3,15},C.Glow,R(0,0,Roll));
        Totem(M,{21,0,30},9,C.Trim,C.Glow);
        Sides([&](FVMesh& D,double S){
            Bud(M,{-2,21*S,2},{13,9,11},0x266575);
            Bud(M,{3,24*S,2},{10,8,9},C.Trim);
            const V P(-11,46*S,49);
            D.Tube(P-V(0,0,11),P+V(0,0,9),6.4,9.,C.Trim,8);
            Bud(D,P+V(0,0,7),{9,10,9},C.Armor);
            D.Tube(P-V(0,0,5),P+V(0,0,2),8.7,9.8,Ink,9);
            Bud(D,P+V(9,0,-1),{1.5,4,2},C.Glow);
            D.Tube(P-V(0,0,15),P-V(0,0,10),1.4,5.,C.Glow,7);
            Spur(D,P+V(0,6*S,7),P+V(0,16*S,19),Front,3,3,0xE05171,C.Skin);
            Bud(D,P+V(0,11*S,8),{3,5,3},C.Skin);
        });
        break;
    case 2: // Strider. Cinched desert wraps, split veil and curved scabbard.
        Band(M,-6,14,14,10,1.38,Silk);
        Band(M,13,51,10,16,1.47,C.Armor);
        M.Box({15,0,32},{4,9,47},Leather,R(-6,0,-36));
        Band(M,0,12,15,13,1.45,Leather);
        Band(M,7,11,15,14,1.48,C.Trim);
        Band(M,42,55,15,22,1.28,C.Trim);
        Band(M,52,61,22,19,1.25,0xFFE084);
        M.Tube({-13,21,51},{-25,-37,-42},4.2,3.,Ink,7);
        M.Tube({-12,23,53},{-8,36,74},3,3,Leather,7);
        M.Tube({-13,21,51},{-12,23,53},9,9,Gold,7);
        M.Tube({-8,35,72},{-8,37,75},4,4,Gold,7);
        Sides([&](FVMesh& D,double S){
            Panel(M,{2,15*S,3},{-20,28*S,S>0?-38.:-53.},Front,10,6,C.Armor,C.Trim);
            Panel(D,{-7,13*S,54},{-44,42*S,37},Up,7,8,C.Trim,0xFFF2BB);
            Panel(D,{-44,42*S,37},{-51,58*S,S>0?-8.:13.},Across,8,5,C.Trim,0xAD382F);
            M.Box({5,18*S,2},{10,7,9},Leather);
            Totem(M,{10,18*S,2},3,Gold,C.Glow);
        });
        break;
    case 3: // Pyre. A charcoal cuirass with hot seams, swept wings and a barbed tail.
        Band(M,-7,49,14,21,1.26,C.Skin);
        Band(M,6,53,16,21,1.39,C.Armor);
        for(int J=0;J<5;++J)
        {
            const V P(16+J*1.3,0,7.+J*9);
            Spur(M,P+V(0,0,9),P-V(0,0,8),Across,10+J,4,0x9B3E29,C.Trim);
        }
        M.Tube({-6,0,8},{-36,0,-29},13,8,C.Skin,9);
        M.Tube({-36,0,-29},{-57,10,-52},8,4,C.Skin,9);
        Spur(M,{-54,9,-49},{-76,18,-46},Up,9,4,C.Trim,C.Glow);
        Sides([&](FVMesh& D,double S){
            Web(D,{-11,12*S,39},{-26,39*S,75},{-38,65*S,59},{-39,77*S,21},{-27,15*S,-5},0xAC242D,0x482237,0xF06127);
            for(int I=0;I<3;++I)
                Spur(M,{0,19*S,39.+3*I},{-14,(29.+7*I)*S,69.-7*I},Front,8,7,Ink,C.Trim);
            Panel(M,{0,15*S,4},{-9,26*S,-26},Front,11,3,0x9F252D,C.Trim);
        });
        break;
    case 4: // Catalyst. A floating deep-sea oracle with six curling arms below the bell.
        Band(M,3,33,12,12,1.1,0x244669);
        Band(M,26,53,11,22,1.23,C.Armor);
        Band(M,48,56,22,26,1.26,C.Trim);
        Band(M,-9,15,25,11,1.24,C.Armor);
        Band(M,-12,-8,26,25,1.24,C.Trim);
        Band(M,-14,-12,26,26,1.24,C.Glow);
        Band(M,10,15,15,14,1.17,Gold);
        Totem(M,{14,0,14},6,C.Trim,C.Glow);
        Sides([&](FVMesh& D,double S){
            for(int I=0;I<3;++I)
            {
                const double Y=(6.+I*7)*S;
                const V A(11.-I*11,Y,-5);
                const V B(13.-I*14,Y*1.63,-26.-4*I);
                const V E(5.-I*11,Y*1.48,-46.-I*4);
                const V Curl(-3.+I*8,Y*2.53,-70.+6*I);
                const V Tip(6.+I*4,(20.+16*I)*S,-62.+9*I);
                D.Tube(A,B,9,7.4,C.Skin,8);
                D.Tube(B,E,7.5,4.6,0x378C9B,8);
                Bud(D,E,{4.7,4.7,4.7},C.Armor);
                Tendril(D,E,Curl,Tip,C);
                for(int K=0;K<3;++K)
                {
                    const V Spot=FMath::Lerp(B,E,K*.29);
                    D.Tube(Spot+V(4,0,0),Spot+V(8.-K,0,0),2.4,1.8,K?C.Trim:C.Glow,6);
                }
                Spur(M,{-14,18*S,46},{-27,(26.+9*I)*S,88.-I*15},Front,9,6,C.Armor,C.Trim);
            }
            Spur(D,{-8,48*S,21},{-8,48*S,45},Front,5,5,Gold,C.Glow);
            Spur(D,{-12,48*S,14},{-12,48*S,21},Front,2.6,3,C.Trim,C.Glow);
        });
        break;
    case 5: // Aegis. A broad conical hat, layered lamellar skirt and tortoise shell.
        H.Tube({0,0,9},{0,0,21},30,7.,0x864D2B,16);
        H.Tube({0,0,7.5},{0,0,9},30.5,30,Gold,16);
        H.Tube({0,0,20},{0,0,23},8,3,C.Armor,10);
        for(int I=0;I<12;++I)
        {
            const double T=I*UE_TWO_PI/12;
            H.Tube({5*FMath::Cos(T),5*FMath::Sin(T),22},{29*FMath::Cos(T),29*FMath::Sin(T),10},.7,.5,C.Trim,4);
        }
        M.Oval({0,0,24},{24,30,35},C.Armor);
        M.Oval({-17,0,27},{21,38,43},0x302E39);
        M.Oval({-21,0,27},{21,36,40},C.Trim);
        M.Oval({-24,0,27},{21,34,37},0x214B4D);
        M.Tube({-36,0,27},{-47,0,27},19,16,C.Armor,6);
        M.Tube({-47,0,27},{-48,0,27},11,11,Gold,6);
        Band(M,1,13,21,23,1.39,SilkRed);
        Band(M,6,9,22.6,23,1.41,Gold);
        Totem(M,{22,0,6},8,Gold,C.Glow);
        Sides([&](FVMesh& D,double S){
            M.Tube({17,18*S,48},{24,-8*S,14},4,4,Gold,9);
            for(int I=0;I<3;++I)
            {
                const V P(4,31*S,52.-I*9);
                M.Box(P,{25,15,11},C.Armor,R(0,0,17*S));
                M.Box(P-V(0,0,4),{26,16,2.4},Gold,R(0,0,17*S));
                M.Box({2,25*S+I*5*S,-3.-I*8},{35,9,10},C.Armor,R(0,0,-26*S));
                M.Box({2,27*S+I*5*S,-6.-I*8},{36,10,2},C.Trim,R(0,0,-26*S));
            }
            Panel(D,{16,8*S,3},{21,12*S,-31},Across,7,10,C.Armor,Gold);
            Panel(D,{-27,16*S,12},{-36,18*S,-49},Across,8,9,SilkRed,Gold);
        });
        break;
    case 6: // Sentinel. Split police chassis, antennae, mechanics exposed under the hull.
        Band(M,-7,44,11,19,1.28,Ink);
        M.Box({-5,0,38},{37,48,34},C.Armor,R(-8,0,0));
        M.Box({-25,0,36},{9,42,26},Metal);
        M.Box({-30,0,41},{2,31,4},C.Glow);
        M.Box({12,0,34},{10,40,18},C.Trim,R(-8,0,0));
        Totem(M,{18,0,34},11,C.Armor,C.Glow);
        Band(M,-19,9,6,15,1.15,Metal);
        Band(M,-22,-18,5,7,1.15,C.Glow);
        Sides([&](FVMesh& D,double S){
            M.Box({-15,24*S,54},{12,9,29},C.Trim,R(0,0,-8*S));
            M.Tube({-15,26*S,66},{-14,29*S,84},1.8,.9,Metal,6);
            Bud(M,{-14,29*S,84},{2,2,2},C.Glow);
            M.Tube({0,11*S,16},{-3,24*S,3},8,7,Metal,8);
            D.Tube({-3,22*S,9},{-3,22*S,-27},11,13,Ink,9);
            D.Tube({-3,22*S,-1},{-3,22*S,-22},15,16,C.Armor,9);
            D.Tube({-3,22*S,-18},{-3,22*S,-14},16.5,16.5,C.Trim,9);
            D.Tube({-3,22*S,-29},{-3,22*S,-26},13,13,C.Glow,10);
            D.Tube({-3,22*S,-38},{-3,22*S,-29},8,12,Metal,9);
            D.Tube({-3,22*S,-60},{-3,22*S,-36},.6,7,C.Glow,7);
            D.Tube({-3,22*S,-73},{-3,22*S,-63},.3,2.4,0x8669CDFFu,5);
            D.Box({-11,36*S,-5},{24,6,35},C.Trim,R(-32,0,-12*S));
            D.Box({-10,39*S,-3},{15,2,21},C.Armor,R(-32,0,-12*S));
        });
        break;
    case 7: // Rime. Snow owl in a sweeping midnight gown and frozen feather stole.
        Band(M,-5,48,13,15,1.4,C.Trim);
        Band(M,4,11,14,14,1.51,0xE6F0FF);
        Band(M,6,9,15,15,1.52,C.Glow);
        Band(M,34,45,15,19,1.44,C.Armor);
        Band(M,44,46,19,19,1.44,White);
        Totem(M,{15,0,10},6,C.Trim,C.Glow);
        Sides([&](FVMesh& D,double S){
            Panel(D,{-10,8*S,8},{-32,21*S,-74},Across,9,22,C.Trim,C.Glow);
            Panel(D,{0,14*S,7},{-13,42*S,-66},Front,11,24,C.Armor,White);
            Panel(D,{9,9*S,6},{16,23*S,-52},Across,8,10,White,C.Trim);
            for(int I=0;I<5;++I)
            {
                const V P(-13,(12.+I*3.4)*S,52.-I*3);
                Spur(M,P,{-30,(25.+I*8)*S,85.-I*13},Front,7,8,C.Trim,C.Armor);
                Spur(M,P+V(17,0,0),{14,(15.+I*6)*S,26.-I*4},Across,8,6,C.Armor,White);
                Spur(D,{-19,(16.+I*4)*S,43.-I*6},{-29,(41.+I*4)*S,-56.+I*13},Across,8,5,C.Armor,White);
            }
            for(int K=0;K<2;++K)
                Spur(H,{0,(6.+K*5)*S,12},{-7,(9.+K*9)*S,32.-6*K},Across,4,4,C.Trim,C.Glow);
        });
        break;
    case 8: // Vesper. Cathedral wings, velvet coat tails and a high ruby collar.
        Band(M,-8,15,15,10,1.23,Ink);
        Band(M,14,53,10,17,1.37,C.Armor);
        Band(M,2,19,15,12,1.28,0x421834);
        Band(M,14,16,14,14,1.3,C.Trim);
        Spur(M,{17,0,54},{12,0,12},Across,10,5,C.Trim,White);
        Totem(M,{20,0,46},6,Gold,C.Glow);
        Sides([&](FVMesh& D,double S){
            Web(D,{-11,9*S,37},{-26,44*S,65},{-35,70*S,53},{-40,73*S,-22},{-28,12*S,-47},0x4E1538,Ink,0x9C2451);
            Panel(D,{-7,11*S,14},{-30,23*S,-72},Across,10,17,0x291B36,SilkRed);
            Spur(M,{-4,11*S,37},{-19,33*S,83},Front,12,6,Ink,SilkRed);
            Spur(M,{14,6*S,13},{19,17*S,53},Across,5,3,Ink,C.Trim);
            for(int K=0;K<4;++K)
                Bud(M,{15.-K,6*S,5.+K*4},{1.4,1.4,1.4},Gold);
        });
        break;
    case 9: // Vector. Wasp waist, a pair of raptorial claws over the gun arms.
        Band(M,-9,7,14,8,1.23,C.Skin);
        Band(M,2,38,8,10,1.18,C.Trim);
        Band(M,30,54,10,18,1.44,C.Armor);
        for(int I=0;I<4;++I)
            Band(M,3.+I*7,8.+I*7,11,9,1.18,I%2?C.Armor:C.Skin);
        Bud(M,{-22,0,-3},{25,13,15},C.Trim,R(34,0,0));
        Bud(M,{-26,0,-4},{23,15,12},C.Armor,R(34,0,0));
        Spur(M,{-40,0,-12},{-59,0,-31},Across,6,6,Ink,C.Glow);
        Sides([&](FVMesh& D,double S){
            const V Base(-11,13*S,36),Elbow(-25,35*S,78),Hook(-4,58*S,38);
            D.Tube(Base,Elbow,6,4,C.Skin,7);
            Bud(D,Elbow,{6,7,7},C.Trim);
            Spur(D,Elbow,Hook,Front,10,7,C.Skin,C.Armor);
            Spur(D,Hook+V(-6,-2*S,8),{19,49*S,9},Front,6,4,C.Trim,C.Glow);
            for(int I=0;I<3;++I)
            {
                const V P=FMath::Lerp(Elbow,Hook,.37+I*.16);
                Spur(D,P,P+V(15,-6*S,-3),Up,3,2,C.Trim,C.Glow);
            }
            Spur(M,{-9,8*S,46},{-55,32*S,-25},Across,12,4,C.Trim,C.Skin);
            Spur(M,{-12,9*S,50},{-61,23*S,-32},Across,13,3,C.Skin,C.Armor);
        });
        break;
    case 10: // Warden. Gnarled living trunk, pink blossoms over a leafy crown.
        Band(M,-8,41,13,18,1.32,C.Skin);
        Band(M,37,55,18,13,1.39,0x663C35);
        Totem(M,{16,0,26},9,C.Trim,C.Glow);
        Sides([&](FVMesh& D,double S){
            for(int J=0;J<3;++J)
                Spur(M,{4.-J*6,11*S,-9},{16.-J*9,(12.+J*4)*S,54},Front,8,6,0x62322C,C.Skin);
            V Root(-9,14*S,32),Knot(-18,(S>0?43:34)*S,54);
            M.Tube(Root,Knot,13,7,C.Skin,7);
            M.Tube(Knot,Knot+V(3,3*S,25),7,3,0x724134,7);
            M.Tube(Knot,Knot+V(-9,16*S,14),5,2,C.Skin,7);
            for(int I=0;I<6;++I)
            {
                const V P=Knot+V(0,I%2?12*S:1.*S,I%2?14.:22.);
                const V Q=P+V(I*6.-14,S*(I*7.-13),15.-I*3);
                Spur(D,P,Q,Front,6,6,C.Armor,C.Trim);
                if(I==1 || I==4)
                {
                    const V BudAt=FMath::Lerp(P,Q,.53)+V(5.,0.,2.);
                    for(int K=0;K<5;++K)
                    {
                        const double T=K*UE_TWO_PI/5;
                        Spur(D,BudAt,BudAt+V(1,7*FMath::Cos(T),7*FMath::Sin(T)),Front,1.5,3,SilkRed,0xFF9392);
                    }
                    Bud(D,BudAt+V(1,0,0),{2,2,2},Gold);
                }
                Spur(M,{-5,14*S,51},{5.-I*5,(30.+I*4)*S,14.+I*5},Front,10,7,C.Armor,I%2?0x398A64:C.Trim);
                Spur(M,{-12,10*S,13},{12.-I*7,(21.+I*2)*S,-24.-I*3},Front,7,6,C.Armor,I%2?0x398A64:C.Trim);
            }
        });
        break;
    case 11: // Harrier. Sky corsair. Cocked hat, brass buttons, tail fan and red sash.
        H.Tube({-2,0,11},{-5,0,22},19,15,Ink,10);
        H.Tube({-2,0,13},{-4,0,16},20,20,SilkRed,10);
        H.Tube({-2,0,11},{-3,0,13},28,28,Leather,10);
        H.Tube({-3,0,13},{-3,0,14},28.5,28.,Gold,10);
        Spur(H,{-12,-15,16},{-29,-32,40},Across,6,4,SilkRed,0xFF6D3D);
        Band(M,-9,49,13,17,1.47,C.Armor);
        Band(M,4,14,16,16,1.43,SilkRed);
        Band(M,2,7,16,16,1.51,Leather);
        Band(M,47,55,18,21,1.22,SilkRed);
        M.Box({17,0,6},{4,10,9},Gold);
        M.Box({19,0,6},{2,7,6},Leather);
        Sides([&](FVMesh& D,double S){
            H.Tube({22,0,15},{-14,23*S,22},3,5,Ink,7);
            H.Tube({22,0,18},{-14,23*S,26},1,1.7,Gold,5);
            Spur(M,{9,18*S,52},{16,-4*S,18},Across,7,5,Leather,C.Trim);
            for(int I=0;I<4;++I)
            {
                Bud(M,{14.+I,9*S,17.+I*7},{2,2,2},Gold);
                Spur(D,{-13,12*S,7},{-57.+I*5,(7.+I*9)*S,-58.+I*8},Across,8,4,C.Skin,I%2?C.Armor:C.Trim);
                Spur(M,{-7,19*S,52},{-8,(28.+I*4)*S,17.+I*8},Front,7,5,C.Trim,Bone);
            }
            Panel(D,{-6,15*S,8},{-27,28*S,-37},Front,10,17,C.Armor,Gold);
            Panel(D,{-8,10*S,51},{-52,31*S,38},Up,6,4,SilkRed,C.Trim);
        });
        break;
    case 12: // Relay. Cropped neon puffer, headphones, running shorts and turbine skates.
        Band(M,-7,21,15,11,1.35,Ink);
        Band(M,0,6,15,15,1.36,0xEE3B70);
        for(int I=0;I<3;++I)
            M.Oval({-2,0,24.+I*11},{19.+I,23.+I,12},I==1?0x214864:C.Armor);
        M.Box({18,0,33},{3,2,39},White);
        Band(M,45,54,21,22,1.25,0xEE3B70);
        M.Box({20,0,45},{2,4,6},C.Glow);
        Sides([&](FVMesh& D,double S){
            H.Tube({-2,13*S,2},{-2,20*S,2},10,10,Ink,10);
            H.Tube({-2,20*S,2},{-2,23*S,2},9,8,C.Armor,10);
            H.Tube({-2,23*S,2},{-2,24*S,2},6,5,0xEE3B70,10);
            H.Tube({-2,24*S,2},{-2,25*S,2},3,3,C.Glow,8);
            M.Box({-18,8*S,38},{13,14,21},C.Trim,R(-20,0,0));
            M.Tube({10,11*S,53},{18,9*S,28},1,1,Ink,6);
            M.Tube({18,9*S,28},{18,9*S,24},1.5,1.5,C.Glow,6);
            Panel(D,{-10,16*S,4},{-21,36*S,-23},Across,6,4,0xEE3B70,White);
            Panel(D,{-9,15*S,47},{-31,44*S,39},Up,7,6,C.Trim,White);
            Panel(D,{-31,44*S,39},{-43,53*S,S>0?1.:15.},Across,7,6,0xEE3B70,C.Glow);
        });
        break;
    case 13: // Bastion. A broken monument, suspended over a bright fault line.
        Band(M,-8,42,14,13,1.21,0x234881);
        Band(M,4,34,11,17,1.26,C.Glow);
        M.Box({0,0,-1},{31,49,17},C.Skin);
        Band(M,-4,2,19,19,1.48,C.Armor);
        M.Box({-7,0,37},{32,54,32},C.Skin,R(10,0,0));
        Totem(M,{13,0,37},14,C.Trim,C.Glow);
        Sides([&](FVMesh& D,double S){
            M.Box({11,21*S,38},{14,19,39},C.Armor,R(8,0,-25*S));
            M.Box({19,21*S,38},{3,16,30},C.Trim,R(8,0,-25*S));
            M.Box({21,21*S,38},{2,10,22},C.Skin,R(8,0,-25*S));
            for(int J=0;J<3;++J)
            {
                const V P(-6.-J*2,(31.+7*J)*S,50.-J*5);
                D.Box(P,{32,13,35.-4*J},J==1?C.Armor:C.Skin,R(-8,4*S,-24*S));
                D.Box(P+V(0,5*S,13),{34,13,5},J==1?C.Trim:C.Armor,R(-8,4*S,-24*S));
                D.Box(P+V(16,1*S,4),{4,3,13},C.Glow,R(-8,4*S,-24*S));
            }
            Spur(D,{-4,45*S,59},{-6,48*S,76},Front,6,6,C.Trim,C.Glow);
            Spur(D,{-11,58*S,49},{-9,65*S,60},Front,5,5,C.Skin,C.Armor);
            M.Box({0,24*S,-2},{24,12,21},C.Armor,R(0,0,13*S));
        });
        break;
    }
}

void Limbs(FRig G,int Op,FPalette C,double W)
{
    // Bone-local +X always runs from the joint to the next link. Leg +Z
    // faces forward through the entire stride. Keep the last 5 cm of every
    // sleeve tapered to the same diameter for the glove cuff.
    FVMesh &T=G.Thigh,&S=G.Shin,&B=G.Boot,&A=G.Upper,&F=G.Lower;
    const V X(1,0,0),Y(0,1,0),Z(0,0,1);
    constexpr uint32 Teal=0x205469,Plum=0x452039,Gold=0xF7BD58,Brown=0x633734;
    auto Ring=[&](FVMesh& M,double At,double L,double R0,double R1,uint32 Paint,int Sides=9){
        M.Tube(X*At,X*(At+L),R0*W,R1*W,Paint,Sides);
    };
    const bool Natural=Op==3||Op==5||Op==9||Op==10;
    const bool Feather=Op==7||Op==11;
    Ring(A,0,31,8.3,5.5,Natural?C.Skin:Silk);
    Ring(F,0,26,6.7,5.4,Natural?C.Skin:Ink);
    F.Tube({24,0,0},{29,0,0},5.55*W,4.5,Ink,9);
    Bud(F,{0,0,0},V(7.4)*W,Natural?C.Skin:Metal);
    switch(Op)
    {
    case 0:
    case 6:
        Bud(A,{2,0,0},V(12)*W,C.Armor);
        A.Box({13,0,0},V(15,16,16)*W,Op?C.Trim:Metal);
        Ring(A,18,4,9,9,C.Trim);
        F.Box({10,0,0},V(19,16,16)*W,C.Armor);
        F.Box({10,0,8.*W},{12,6,2},Ink);
        F.Box({10,0,9.*W},{9,3,2},C.Glow);
        Ring(F,19,4,8.7,6.8,C.Trim);
        break;
    case 1:
    case 12:
        Bud(A,{8,0,0},{17,13,13},C.Armor);
        Bud(A,{19,0,0},{10,11,11},Op==1?C.Armor:Teal);
        Ring(A,22,6,11,8,C.Trim);
        Ring(F,1,15,10,9,C.Armor);
        Ring(F,15,4,10,9,C.Trim);
        Ring(F,19,3,9,8,C.Glow);
        if(Op==1)
        {
            F.Box({8,0,9.5},{3,10,2},Teal);
            F.Box({8,0,9.5},{10,3,2},Teal);
        }
        else
            for(double D:{-1.,1.})
                F.Box({9,6.7*D,4},{13,5,3},Teal,R(0,23*D,35*D));
        break;
    case 2:
        Bud(A,{4,0,0},{12,11,11},C.Armor);
        Ring(A,10,6,11,10,Brown);
        for(int I=0;I<5;++I)
        {
            const double P=9.-I*.57;
            Ring(F,1.+I*4,4.4,P,P-.23,I%2?Bone:0xDA944C);
        }
        Ring(F,21,3,7,7,Brown);
        break;
    case 4:
    case 7:
    case 8:
        Bud(A,{4,0,0},{12,11,11},C.Armor);
        Ring(A,6,15,10,7,C.Armor);
        Ring(A,18,4,8,8,C.Trim);
        Ring(F,-1,17,6,9,C.Armor);
        Ring(F,15,5,10,8,Op==8?Plum:C.Trim);
        Ring(F,20,2,8,7,Op==8?Gold:C.Glow);
        for(double D:{-1.,1.})
            Spur(F,{16,6*D,0},{-10,12*D,0},Z,5,3,C.Armor,Op==7?White:C.Trim);
        break;
    case 3:
    case 5:
    case 9:
    case 10:
    case 11:
        Bud(A,{4,0,0},V(11)*W,Op==11?Brown:C.Skin);
        for(int I=0;I<3;++I)
        {
            const double D=11.-I*.9;
            Ring(A,6.+I*5,5,D,D-.4,I==1?C.Trim:C.Armor,7);
            Ring(F,3.+I*5,6,D-.7,D-1,C.Armor,7);
        }
        Ring(F,18,4,8.2,7,C.Trim);
        if(Op!=5)
            for(double D:{-1.,1.})
                Spur(F,{13,5*D,0},{-12,14*D,0},Z,5,4,C.Trim,Op==11?Bone:C.Armor);
        break;
    case 13:
        A.Box({8,0,0},{23,22,22},C.Skin);
        Ring(A,20,7,8,7,C.Glow);
        F.Box({10,0,0},{19,22,22},C.Skin);
        F.Box({5,0,0},{6,24,24},C.Armor);
        F.Box({20,0,0},{4,18,18},C.Trim);
        break;
    }
    // Catalyst's tentacles and Sentinel's independent engines replace the
    // walking rig. No hidden boots in the idle, crouch or incapacitated pose.
    if(Hovers(Op)) return;
    const uint32 Under=Natural?C.Skin:Op==13?C.Glow:Ink;
    Ring(T,0,40,9.1,6.6,Under);
    Ring(S,0,40,7,5.5,Under);
    Bud(T,{3,0,0},V(10)*W,Under);
    Bud(S,{0,0,0},V(8)*W,Under);
    auto Talons=[&](uint32 Tone,bool Blunt){
        for(int J=-1;J<=1;++J)
            B.Tube({11.,5.*J,-4},{25.-FMath::Abs(J)*3.,10.*J,-10},4.2,Blunt?3.:.25,Tone,7);
    };
    auto Sole=[&](uint32 Tone,double Breadth){
        B.Box({4,0,-9},{30,Breadth,6},Tone);
        Bud(B,{0,0,0},{12,Breadth*.5,10},Ink);
    };
    if(Feather)
    {
        Bud(T,{12,0,0},V(19,12,12)*W,Op==7?White:Brown);
        Ring(T,23,6,11,10,C.Armor);
        for(double D:{-1.,1.})
            Spur(T,{8,5*D,0},{35,16*D,0},Z,6,6,C.Skin,Op==7?White:C.Trim);
        Ring(S,2,33,6.8,6.2,0xB76532);
        for(int I=0;I<4;++I)
            Ring(S,8.+I*7,3,7.6,7.1,Op==7?C.Armor:C.Trim);
        Spur(S,{-4,0,6},{23,0,6},Y,7,6,C.Trim,C.Armor);
        Bud(B,{3,0,-3},{11,9,8},0xB76532);
        Talons(Gold,false);
        Spur(B,{-2,0,0},{-16,0,-8},Y,4,4,Brown,Gold);
        return;
    }
    switch(Op)
    {
    case 0:
        Ring(T,3,26,12,11,Metal);
        Ring(T,18,6,12,12,C.Trim);
        S.Box({14,0,0},{32,23,22},Metal);
        S.Box({4,0,12},{19,20,9},C.Armor,R(-7,0,0));
        S.Box({5,0,16},{4,15,4},C.Trim,R(-7,0,0));
        Ring(S,28,6,11,10,C.Armor);
        Sole(Ink,23);
        B.Box({6,0,-2},{27,22,13},C.Armor);
        Talons(Metal,true);
        break;
    case 1:
        Bud(T,{17,0,0},{22,13,13},C.Armor);
        Ring(T,19,8,13,12,C.Trim);
        Bud(S,{17,0,0},{20,11,11},Teal);
        Ring(S,15,9,12,12,C.Armor);
        Sole(Teal,21);
        Bud(B,{10,0,-2},{15,12,10},C.Trim);
        Bud(B,{1,0,5},{12,11,7},C.Armor);
        break;
    case 2:
        Ring(T,3,27,12,9,C.Armor);
        Ring(T,19,4,12,11,Brown);
        Ring(T,24,3,11,11,C.Trim);
        Ring(S,0,15,9,8,Silk);
        for(int I=0;I<5;++I)
            Ring(S,12.+I*5,5.1,9.-.46*I,8.6-.46*I,I%2?Bone:0xC48758);
        Bud(B,{5,0,-3},{15,8,8},C.Skin);
        Talons(Bone,false);
        Spur(B,{-4,0,-3},{-16,0,11},Y,4,5,C.Trim,Brown);
        break;
    case 3:
        Ring(T,4,21,12,10,C.Armor,7);
        for(int I=0;I<3;++I)
        {
            Ring(S,6.+I*8,7,11.-I,8.-I*.7,C.Armor,7);
            Ring(S,13.+I*8,2,8.5-I*.7,8.5-I*.7,C.Glow,7);
        }
        Spur(S,{15,0,7},{-14,0,14},Y,8,5,C.Trim,C.Armor);
        Bud(B,{3,0,-3},{14,11,10},C.Skin);
        Talons(Bone,false);
        break;
    case 5:
        Ring(T,1,26,12,11,0x384842,8);
        Ring(T,23,6,12,12,C.Trim);
        Ring(S,5,18,11,10,C.Armor,8);
        for(int I=0;I<3;++I)
            Ring(S,8.+I*6,2,11,11,C.Trim,8);
        Sole(Brown,22);
        Bud(B,{5,0,1},{14,11,10},C.Skin);
        Talons(Bone,true);
        break;
    case 8:
        Ring(T,8,25,10,7,Plum);
        Ring(T,15,4,10,10,C.Trim);
        Ring(S,-4,33,9,6,0x261E33);
        Ring(S,3,4,9.7,9.7,Gold);
        Spur(S,{14,0,7},{-10,0,13},Y,6,4,C.Armor,C.Trim);
        Bud(B,{3,0,0},{12,7,8},Ink,R(-26,0,0));
        B.Box({-5,0,-5},{7,9,14},Plum);
        B.Tube({9,0,-5},{25,0,-9},6.7,2.,C.Armor,7);
        break;
    case 9:
        Bud(T,{17,0,0},{19,10,10},C.Armor);
        Ring(T,25,5,10,9,Ink);
        Ring(S,0,32,8,5,C.Trim,6);
        Spur(S,{24,0,4},{-9,0,13},Y,6,5,C.Skin,C.Armor);
        Spur(S,{25,0,-4},{-12,0,-21},Y,5,6,C.Armor,C.Glow);
        for(double D:{-1.,1.})
            Spur(B,{-6,0,5},{23,9*D,-12},Y,5.5,7,C.Trim,C.Armor);
        Spur(B,{3,0,4},{-17,0,-10},Y,4,5,C.Trim,C.Armor);
        break;
    case 10:
        for(double D:{-1.,1.})
        {
            T.Tube({1,6*D,0},{36,5*D,0},8,5,Brown,7);
            S.Tube({-2,4*D,0},{40,6*D,0},6,7,C.Skin,6);
            Spur(S,{14,5*D,0},{-9,12*D,9},Y,6,6,C.Armor,C.Trim);
            for(int I=-1;I<=1;++I)
                B.Tube({1,5*D,1},{4.+I*19,(14.-4*FMath::Abs(I))*D,-10},7,2.3,C.Skin,6);
        }
        Spur(S,{37,0,7},{-6,0,11},Y,9,6,Brown,C.Skin);
        break;
    case 12:
        Ring(T,2,22,12,11,Teal);
        Ring(T,19,5,12,12,C.Trim);
        for(int I=0;I<3;++I)
            Ring(S,7.+I*7,5,9.,8.,I?White:C.Armor);
        Bud(S,{2,0,6},{8,7,6},C.Trim);
        Bud(B,{7,0,1},{15,10,8},White);
        B.Box({5,0,-4},{30,16,5},C.Armor);
        Spur(B,{-2,0,1},{-21,0,13},Y,5,5,C.Trim,White);
        for(double P:{-4.,14.})
        {
            B.Tube({P,-11,-5},{P,11,-5},7,7,Ink,10);
            B.Tube({P,-12,-5},{P,12,-5},4.8,4.8,C.Glow,10);
            B.Tube({P,-13,-5},{P,13,-5},2.5,2.5,C.Trim,10);
        }
        break;
    case 13:
        T.Box({15,0,0},{27,25,24},C.Skin);
        T.Box({28,0,0},{4,26,25},C.Armor);
        S.Box({8,0,0},{21,24,23},C.Skin);
        S.Box({28,0,0},{14,28,28},C.Skin);
        S.Box({14,0,0},{8,27,26},C.Armor);
        S.Box({5,0,13},{14,15,7},C.Trim,R(0,0,45));
        B.Box({4,0,-4},{36,28,15},C.Skin);
        B.Box({4,0,2},{33,29,6},C.Armor);
        break;
    }
}
}

FTransform MantlePose(int32 Op,int32 Side,double Time,float Motion,float Pace,float Crouch)
{
    // Rotate around the attachment itself, never around the mesh centre. All
    // offsets are visual only. Long soft silhouettes gather when crouching.
    const double S=Side==0?-1.:1.;
    const double Phase=Time*(1.85+.14*(Op%4))+.39*Op;
    const double Wave=Motion*FMath::Sin(Phase+.45*S);
    const double Flutter=Motion*FMath::Sin(Phase*1.79+.93*S);
    const double Run=Pace*Motion;
    const double Fold=FMath::Clamp(double(Crouch),0.,1.);
    double Height=1.;
    V Pivot(-11,12*S,42),Offset(0);
    R Turn=R::ZeroRotator;
    switch(Op)
    {
    case 0: Offset.Z=.65*Flutter+Run; break;
    case 1:
        Offset={3*Wave,S*(1.7*Flutter-2*Run),5*Flutter+6*Run};
        Pivot={-11,46*S,49};
        Turn={-7*Run+3*Wave,9*Wave,6*Flutter};
        break;
    case 2:
    case 12:
        Turn={-5*Wave-17*Run,6*Flutter,S*(4*Wave+7*Run)};
        break;
    case 3:
    case 8:
        Turn={-4*Wave,(-6*Wave+14*Run)*S,(3*Wave-9*Run)*S};
        break;
    case 4:
        Pivot={0,9*S,-7};
        Turn={-5*Wave-18*Run,8*Flutter,S*(6*Wave-3*Run)};
        Height=1.-.63*Fold;
        break;
    case 5:
    case 7:
    case 11:
        Pivot={0,10*S,3};
        Turn={-2*Wave-10*Run,3*Flutter,S*(2*Wave+5*Run)};
        Height=1.-.57*Fold;
        break;
    case 6:
        Pivot={-3,22*S,5};
        Turn={3*Wave-20*Run,0,4*Flutter};
        Offset.Z=2.*Flutter;
        Height=1.-.65*Fold;
        break;
    case 9: Turn={-4*Flutter+6*Run,-7*S*Wave,-5*S*Flutter}; break;
    case 10:
        Pivot={-18,36*S,60};
        Turn={-5*Wave,6*Flutter,4*Wave*S};
        break;
    case 13:
        Offset={Wave,1.8*Flutter*S,3*Wave};
        Turn={0,4*Flutter,4*Wave*S};
        break;
    }
    const V Stretch(1,1,Height);
    const auto Q=Turn.Quaternion();
    return FTransform(Q,Pivot-Q.RotateVector(Pivot*Stretch)+Offset,Stretch);
}

double Width(int32 Op)
{
    constexpr double Sizes[]={1.18, .93, .88, 1.04, .95, 1.13, 1.11, .96, .90, .87, 1.05, .91, .86, 1.25};
    return Sizes[Op];
}

double Crown(int32 Op)
{
    constexpr double Heights[]={21,17,40,32,39,23,22,38,32,39,42,45,39,22};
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
    Wardrobe(Mesh,Op,C);
    for(FVMesh& Piece:Mesh.Mantle) FVMInk::Finish(Piece,.48);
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

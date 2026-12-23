#include "VMSpeciesArt.h"
#include "VMesh.h"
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
    auto Part=[&](double D,V Shape,uint32 Shade,V Offset=V::ZeroVector){
        Bud(G.Eyes,P+F*(D*Size)+Offset*Size,Shape*Size,Shade,Face);
    };
    Bud(G.Head,P-F*(.23*Size),V(.58,1.32,1.19)*Size,Ink,Face);
    Part(.08,{.58,1.09,.98},Color);
    Part(.55,{.24,Slit,.73},Ink);
    Part(.78,{.12,.20,.20},0xFFFFFFFF,{0,-.19,.33});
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
        Eye(G,{11,13.4*S,0},43*S,2.8,0xFFFFB639);
        M.Tube({16,9*S,2},{6,17*S,6},2.5,3,C.Trim,6);
        Ear(M,S,{-12,24*S,16},6,Hide,0x454A60);
        M.Box({-5,16.8*S,-1},{16,4.1,14},C.Armor,R(-12,0,0));
        M.Box({-4,19*S,-1},{9,1,2.4},C.Glow);
        for(int I=0;I<3;++I)
            M.Box({4.5+I*2.2,15*S,-6},{1.3,2,6},Metal,R(24,0,0));
    }
    M.Tube({18,0,1},{22,0,12},6,3.4,Bone,8);
    M.Tube({22,0,11},{19,0,22},3.65,0,White,8);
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
        Bud(M,{14,11*S,-5},{1.3,3,1.6},0xEB6674,R(0,28*S,0));
        Bud(M,{15,3*S,2},{.8,.65,.7},0x933E53);
        M.Tube({18,0,-4.4},{16.8,6*S,-3.3},.56,.35,0x7E3543,6);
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
    M.Box({6.8,0,11},{1.6,8,2.1},C.Trim);
    M.Box({6.84,0,11},{1.65,2.1,7.2},C.Trim);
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
        M.Tube({25,2*S,-6},{12,10*S,-6},1.35,1.15,0x692836,6);
        for(double J:{0.,1.})
            M.Tube({16+J*4,9*S-J*1.25*S,-4},{17+J*4,9*S-J*1.25*S,-9+J},1.4,0,Bone,6);
        Eye(G,{11.5,10.5*S,0},38*S,3.4,0xFFFFCE53,.23);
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
    Bud(M,{11,0,10},{3.4,3.9,5.1},C.Armor,R(26,0,0));
    Bud(M,{13,0,11},{2.2,2.6,3.5},C.Glow,R(27,0,0));
    for(double S:{-1.,1.})
    {
        Eye(G,{12,10.4*S,0},35*S,4.45,0xFFFFAD51,.28);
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
        Eye(G,{13.8,12.5*S,0},43*S,3.45,0xFFA1E5E3);
        M.Tube({16,8*S,2},{7,16*S,5},1.9,2.8,0x718C53,7);
        Bud(M,{23,4*S,-2},{1.7,1.1,1.4},Ink);
        M.Tube({23,0,-6},{19,9*S,-6},.9,.79,Ink,6);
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
        Bud(G.Eyes,{14,18*S,3},{2,2.7,3.1},0xFFFFFFCD,Face);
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
        Ear(M,S,{-13,16*S,40},6.8,C.Skin,0xF5989D);
        M.Tube({-3,10*S,10},{-4.8,11*S,14},6.2,6,C.Armor,8);
        M.Tube({-5,11.4*S,15},{-5.8,11.9*S,17},6,6,C.Trim,8);
        Eye(G,{12.2,9.2*S,0},34*S,3.6,0xFF56D7DF,.75);
        Bud(M,{12,5*S,-6},{7.8,7,6},0xFFF7E1);
        Bud(M,{0,15*S,0},{7,4,7},C.Armor);
        M.Tube({-1,16*S,0},{-1,21*S,0},4,3.3,C.Trim,8);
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
        Band(M,48,60,D*1.19,D*1.26,1.52,Op==4?C.Trim:Silk);
        Band(M,59,61,D*1.27,D*1.32,1.52,C.Glow);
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
        Band(M,49,56,17,19,1.31,Scarf);
        Band(M,55,59,18,16,1.32,Scarf);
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
    T.Tube({30,0,0},{32,0,0},9.8*W,9.7*W,C.Trim,10);
    S.Tube({0,0,0},{40,0,0},8.4*W,5.9*W,Ink,10);
    if(Heavy)
    {
        S.Box({2,0,0},V(16,17,17)*W,C.Armor);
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

void Build(FRig Mesh,int32 Op,uint32 Paint)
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
    Limbs(Mesh,Op,C,Width(Op));
}

FTransform HeadPose(int32 Op,double Time,float Motion)
{
    const double Clock=Time*(1.65/Width(Op))+.65*Op;
    const double Breathe=FMath::Sin(Clock)*Motion;
    const double Turn=FMath::Sin(.57*Clock)*Motion;
    const double Tilt=Op==7?11.:Op==2||Op==12?7.:3.;
    const R Pose(Breathe*2.,Turn*(Op==7?14.:5.),Tilt*Turn);
    return FTransform(Pose,V(0,0,Op==4?3.4+Breathe*2.:.7*Breathe));
}

float EyeOpen(int32 Op,double Time,float Motion)
{
    const double Blink=FMath::Abs(FMath::Fmod(Time+1.21*Op,3.9+.19*(Op%4))-2.34);
    return 1.f-.94f*Motion*float(FMath::SmoothStep(0.,1.,1.-Blink/.105));
}
}

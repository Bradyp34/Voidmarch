#include "VMObjective.h"
#include "VMGame.h"
#include "VMVisit.h"
#include "VMesh.h"
#include "VMInk.h"
#include "Kismet/GameplayStatics.h"

namespace VMObjective
{
namespace Art
{
using V=FVector;
constexpr uint32 Hull=0x162438,Alloy=0x5A718B,Ceramic=0xDCE5DA,White=0xFFE7FFFF;

V Up(double H){return V(0,0,H);}
V Radial(double Degrees,double Radius,double H=0)
{
    const double A=FMath::DegreesToRadians(Degrees);
    return V(Radius*FMath::Cos(A),Radius*FMath::Sin(A),H);
}

// A ribbed seed vault with a living shoot inside. Each of its twenty
// foundation segments lights as the crew secures the perimeter.
void Nursery(FVMesh& M,uint32 C,int Lit)
{
    M.Tube(Up(-4),Up(17),85,71,Hull,10);
    M.Tube(Up(17),Up(23),70,74,Alloy,10);
    M.Tube(Up(23),Up(27),58,51,0x48362B,10);
    for(int I=0;I<20;I++)
        M.Tube(Radial(I*18,78,13),Radial(I*18+14,78,13),3,3,I<Lit?White:Alloy,5);
    for(int I=0;I<6;I++)
    {
        V Base=Radial(I*60,68,22),Knee=Base+Up(74),Rim=Radial(I*60,42,150);
        M.Tube(Base,Knee,5,4,Ceramic,6);
        M.Tube(Knee,Rim,4,3,Ceramic,6);
        M.Tube(Rim,Up(171),3,4,C,6);
        M.Tube(Knee,Radial((I+1)*60,68,96),2,2,C,5);
    }
    // The defence charge is visible in the plant itself. Grow from the
    // same twenty discrete steps as the segmented ground indicator.
    const double Growth=FMath::Clamp(Lit/20.,0.,1.);
    const double Height=54+78*Growth;
    M.Tube(Up(25),Up(Height),7,2,0x40CD76,8);
    for(int I=0;I<2+int(Growth*5);I++)
    {
        const V Base=Up(32+I*13);
        const V Tip=Base+Radial(I*133,32+21*Growth-I*3,24);
        const V Mid=(Base+Tip)*.5;
        M.Tube(Base,Mid,1,14-I,0x60CE71,5);
        M.Tube(Mid,Tip,14-I,0,I%2?C:0xBEF876,5);
        M.Tube(Base+Up(4),Tip+Up(1),2,1,C,4);
    }
    const double Open=FMath::Clamp((Growth-.66)*3,0.,1.);
    for(int I=0;I<7;++I)
    {
        const V Base=Up(Height-4),Fold=Base+Radial(I*360./7,9+12*Open,12);
        const V Petal=Base+Radial(I*360./7,6+31*Open,29-9*Open);
        M.Tube(Base,Fold,3,8,0xD52C32,4);
        M.Tube(Fold,Petal,8,1,I%2?0xFF7832:0xFFB429,4);
    }
    if(Open>.65) M.Oval(Up(Height+17),V(11,11,9),0xFFFFD55A,FRotator::ZeroRotator,7,4);
}

void Dish(FVMesh& M,V Center,float Radius,uint32 C)
{
    M.Tube(Up(-4),Up(16),56,32,Hull,8);
    const V Hub=Center+V(Radius*.91,0,0);
    M.Tube(Up(16),Hub,12,7,Alloy,8);
    for(int Sign:{-1,1}) M.Tube(V(0,Sign*41,8),Hub-Up(52),6,4,Ceramic,6);
    // The emitter rests on the same sphere the weapon trace tests.
    M.Oval(Center,V(Radius),C);
    for(int I=0;I<16;++I)
    {
        auto Petal=[&](double J){const V D=Radial(J*22.5,Radius);return V(0,D.X,D.Y);};
        const V A=Petal(I),B=Petal(I+.92);
        const V Rim=Center+V(.28*Radius,0,0);
        M.Quad(Hub+A*.5,Hub+B*.5,Rim+B*1.45,Rim+A*1.45,I%2?Ceramic:Alloy);
        M.Tube(Rim+A*1.45,Rim+B*1.45,3,3,Hull,6);
        M.Tube(Center+A*1.16,Center+B*1.16,2.5,2.5,White,5);
        if(I%4==0) M.Tube(Hub,Rim+A*1.45,4,3,Hull,6);
    }
}

void Coolant(FVMesh& M,uint32 C)
{
    M.Tube(Up(-3),Up(12),54,47,Hull,8);
    M.Tube(Up(12),Up(17),46,45,C,8);
    M.Tube(Up(31),Up(95),22,22,C,12);
    for(int H:{26,95})
    {
        M.Tube(Up(H),Up(H+8),29,29,Alloy,8);
        M.Tube(Up(H+8),Up(H+11),27,27,Hull,8);
    }
    for(int I=0;I<4;I++) M.Tube(Radial(I*90,24,32),Radial(I*90,24,95),4,4,Ceramic,6);
    M.Tube(Up(106),Up(113),13,10,Hull,8);
    M.Box(Up(117),V(12,37,8),0xFF8039);
}

// One lit collar for sink A, two for B. The spokes fan out when a
// corresponding cell is travelling, leaving the centre open for delivery.
void Radiator(FVMesh& M,uint32 C,int Collars,bool Open)
{
    M.Tube(Up(-5),Up(25),83,76,Hull,10);
    M.Tube(Up(25),Up(91),55,40,Alloy,10);
    for(int I=0;I<Collars;++I)
        M.Tube(Up(35+I*25),Up(46+I*25),62,60,C,10);
    for(int I=0;I<8;++I)
    {
        const double Angle=I*45;
        const V Base=Radial(Angle,72,25);
        const V Tip=Radial(Angle,Open?104:52,Open?126:147);
        M.Tube(Base,Tip,11,6,Ceramic,5);
        M.Tube(Tip,Tip+Up(13),7,7,C,5);
    }
    M.Tube(Up(91),Up(100),49,52,Hull,10);
    M.Tube(Up(100),Up(103),37,37,C,10);
}

void Furnace(FVMesh& M,uint32 C,int Loaded)
{
    M.Tube(Up(-5),Up(25),95,74,Hull,10);
    M.Tube(Up(25),Up(102),70,55,0xFFFF6124,10);
    M.Tube(Up(102),Up(129),68,75,Hull,10);
    M.Tube(Up(129),Up(137),74,74,C,10);
    M.Tube(Up(137),Up(162),72,46,Alloy,10);
    for(int I=0;I<10;I++)
    {
        M.Tube(Radial(I*36,75,20),Radial(I*36,60,115),13,9,0x834434,6);
        M.Tube(Radial(I*36,58,152),Radial(I*36,69,184),7,10,Hull,5);
    }
    for(int I=0;I<2;I++)
    {
        const V P(-68,I?35:-35,63);
        M.Box(P,V(29,34,75),Hull);
        M.Box(P-V(16,0,0),V(7,22,60),I<Loaded?0xFF75F9FF:Alloy);
    }
}

void Anchor(FVMesh& M,V Center,float Radius,uint32 C)
{
    for(int I=0;I<7;I++)
    {
        const V Knee=Radial(I*360./7,Radius*.7,26);
        const V Tip=Radial(I*360./7,Radius*1.35,55+I%3*23);
        M.Tube(Up(0),Knee,12,17,0x356F9C,4);
        M.Tube(Knee,Tip,17,0,I%2?0x7ACFFC:0xC7F0FF,4);
    }
    M.Tube(Up(11),Center,13,Radius*.83,0x507CC6,5);
    M.Tube(Center,Center+Up(Radius*1.3),Radius*.83,0,C,5);
    for(int I=0;I<5;I++)
    {
        V Knee=Center+Radial(72*I,Radius*.84);
        M.Tube(Knee,Center+Up(Radius*1.3),3,1,White,5);
        M.Tube(Knee,Center+Radial(72*I+72,Radius*.84),5,5,Hull,5);
    }
}

// Build a folded strip around the gate axis. Only the ends need caps.
// A thick outer rim remains visible even when approached edge-on.
void GateBand(FVMesh& M,double Height,double Begin,double End,double Inner,double Outer,
              double HalfDepth,int Segments,uint32 C)
{
    auto At=[&](double A,double R,double X)
    {
        const V D=Radial(A,R);
        return V(X,D.X,D.Y+Height);
    };
    for(int I=0;I<Segments;++I)
    {
        const double A=FMath::Lerp(Begin,End,double(I)/Segments);
        const double B=FMath::Lerp(Begin,End,double(I+1)/Segments);
        const V P=At(A,Inner,-HalfDepth),Q=At(A,Outer,-HalfDepth);
        const V U=At(B,Inner,-HalfDepth),W=At(B,Outer,-HalfDepth);
        const V X(2*HalfDepth,0,0);
        M.Quad(P,U,W,Q,C);
        M.Quad(P+X,Q+X,W+X,U+X,C);
        M.Quad(Q,W,W+X,Q+X,C);
        M.Quad(P,P+X,U+X,U,C);
        if(!I) M.Quad(P,Q,Q+X,P+X,C);
        if(I+1==Segments) M.Quad(U,U+X,W+X,W,C);
    }
}

void Hoop(FVMesh& M,float Radius,uint32 C,int Number,bool Live,bool Ore)
{
    const double R=FMath::Max(121.f,Radius);
    const uint32 Paint=Live?(Ore?0xDE6334:0xF79830):0x485475;
    // Powder-coated pylons, racing stripes and a clear, full-width lane.
    for(int Side:{-1,1})
    {
        const V Foot(0,Side*(R-6),0);
        M.Box(Foot+Up(9),V(92,44,27),Hull);
        M.Box(Foot+Up(24),V(76,39,9),Alloy);
        const V A=Foot+Up(28),B=A+V(0,Side*26,65),D=Foot+Up(R);
        M.Tube(A,B,21,16,Paint,6);
        M.Tube(B,D,16,12,Hull,6);
        for(int I=0;I<Number;++I)
        {
            const V Mark=FMath::Lerp(A,B,.25+.2*I);
            M.Tube(Mark,Mark+(B-A)*.094,22,22,Live?White:C,6);
        }
        // Split vanes catch the eye from the side. Their points face the
        // playable opening on both approach and return.
        if(Live) for(int Face:{-1,1})
        {
            const V Nose=D+V(Face*22,-Side*17,0);
            for(int Dir:{-1,1})
            {
                const V Fin=Nose+V(Face*18,Side*44,Dir*37);
                M.Tube(Fin,Nose,9,7,Hull,4);
                M.Tube(Fin+V(Face*7,0,0),Nose+V(Face*7,0,0),7,4,C,4);
            }
        }
    }
    for(int I=0;I<12;++I)
    {
        const int A=I*30;
        GateBand(M,R,A+1,A+29,R-8,R+9,14,3,I%3?Hull:Paint);
        if(!Live) continue;
        GateBand(M,R,A+1,A+29,R-14,R-8,15,3,C);
        if(I<6)
        {
            GateBand(M,R,A+4,A+15,R+9,R+16,15,2,Ceramic);
            GateBand(M,R,A+17,A+23,R+9,R+16,15,1,Paint);
        }
    }
    if(!Live) return;
    // Tall bars on the crest mirror the gate number printed on each leg.
    for(int I=0;I<Number;++I)
    {
        const double Angle=90.+(I-(Number-1)*.5)*8;
        GateBand(M,R,Angle-3,Angle+3,R+16,R+42,13,1,Hull);
        GateBand(M,R,Angle-2,Angle+2,R+22,R+39,14,1,C);
    }
}

void Glyph(FVMesh& M,V Center,float Radius,uint32 C,int Id)
{
    M.Tube(Up(-4),Up(16),66,52,0x322341,5);
    for(int Sign:{-1,1})
    {
        V Edge(0,Sign*73,91);
        M.Tube(V(0,Sign*37,10),Edge,17,10,0x473652,4);
        M.Tube(Edge,Edge+V(0,Sign*8,66),10,0,0xCC9674,4);
    }
    M.Oval(Center,V(Radius),0x1A102F,FRotator::ZeroRotator,10,5);
    for(int Side:{-1,1})
    {
        const V Mid=Center+V(Side*Radius,0,0);
        auto Arc=[Mid](double A,double Scale){V D=Radial(A,Scale);return Mid+V(0,D.X,D.Y);};
        for(int I=0;I<16;I++)
        {
            M.Tube(Arc(I*22.5,54),Arc(I*22.5+19,54),2.5,2.5,C,5);
            if(Id==0)
            {
                M.Tube(Arc(I*22.5,19),Arc((I+1)*22.5,19),3,3,C,5);
                if(I%2==0) M.Tube(Arc(I*22.5,27),Arc(I*22.5,43),4,2,C,5);
            }
            else if(Id==1)
            {
                auto Lid=[Mid](double T){return Mid+V(0,42*FMath::Cos(T),21*FMath::Sin(T));};
                M.Tube(Lid(I*UE_PI/8),Lid((I+1)*UE_PI/8),3,3,C,5);
            }
            else
            {
                auto Moon=[&](double T){return Arc(55+250*T,37);};
                const double T=I/16.;
                M.Tube(Moon(T),Moon(T+1./16),12*FMath::Sin(T*UE_PI),12*FMath::Sin((T+1./16)*UE_PI),C,6);
            }
        }
        if(Id==1) M.Oval(Mid,V(6,11,14),C);
    }
}

// An open launch column keeps the space over the jumping pilot clear.
void GravityWell(FVMesh& M,uint32 C)
{
    M.Tube(Up(-6),Up(5),78,98,Hull,10);
    M.Tube(Up(5),Up(9),78,68,C,10);
    M.Tube(Up(10),Up(12),52,47,0x1F142D,10);
    for(int I=0;I<10;++I)
    {
        const double A=36.*I;
        const V Base=Radial(A,146,8),Spire=Radial(A+8,168,102+22*(I%2));
        M.Tube(Base,Spire,15,3,0x624F82,5);
        M.Tube(Spire,Spire+Up(18),8,1,C,4);
        for(int J=0;J<2;++J)
        {
            const V Peak=Radial(A,129,87+50*J);
            for(int Side:{-1,1}) M.Tube(Radial(A+8*Side,129,64+50*J),Peak,3,6,C,5);
        }
        M.Tube(Radial(A,128,177),Radial(A+32,128,177),4,4,C,5);
    }
}

void Vent(FVMesh& M,uint32 C,bool Primed)
{
    M.Tube(Up(-8),Up(14),94,77,0x3F2E39,9);
    M.Tube(Up(14),Up(21),68,59,C,9);
    for(int I=0;I<9;++I)
    {
        const double A=40.*I;
        const V Jaw=Radial(A,Primed?87:48,40+6*(I%3));
        M.Tube(Radial(A,80,3),Jaw,22,13,0x673F38,4);
        M.Tube(Jaw,Jaw+Up(8),13,10,Primed?White:0xD08F35,4);
        M.Tube(Radial(A,48,9),Radial(A+36,48,9),5,3,C,5);
        if(Primed)
        {
            M.Tube(Radial(A,34,19),Radial(A+5,45,98+28*(I%3)),10,1,C,4);
            const V Tip=Radial(A,165,16);
            for(int S:{-1,1}) M.Tube(Radial(A+9*S,120,16),Tip,4,4,White,5);
        }
    }
}

void Condenser(FVMesh& M,uint32 C,bool Purifier,int Samples)
{
    M.Tube(Up(-5),Up(10),65,58,Hull,8);
    M.Tube(Up(10),Up(14),57,53,C,8);
    const int Count=Purifier?3:1;
    for(int I=0;I<Count;++I)
    {
        const V Offset=Radial(I*120,Purifier?49:0,16);
        const uint32 Tone=!Purifier || Samples>I?C:Alloy;
        M.Tube(Offset,Offset+Up(90),24,19,0x263337,9);
        for(int J=0;J<4;++J)
            M.Tube(Offset+Up(9+20*J),Offset+Up(24+20*J),27-J,26-J,Tone,8);
        M.Tube(Offset+Up(90),Offset+Up(99),26,24,Ceramic,8);
        M.Tube(Offset+Up(99),Offset+Up(108),17,12,Hull,8);
        if(Purifier) M.Tube(Offset+Up(105),Up(150),5,6,Tone,6);
        else
        {
            M.Tube(Up(124),Up(138),5,15,Tone,7);
            M.Tube(Up(138),Up(169),15,0,Tone,7);
        }
    }
    if(Purifier)
    {
        M.Oval(Up(152),V(16),C);
        for(int I=0;I<12;++I) M.Tube(Radial(I*30,92,55),Radial(I*30+27,92,55),3,3,C,6);
    }
}

void StormRod(FVMesh& M,V Mid,float Radius,uint32 C,int Number,bool Live)
{
    // A lightning bottle suspended above a three-prong induction coil.
    // Keep even the raised jaws below the centre of the real hit sphere.
    const uint32 Copper=Live?0xE88644:0x685662;
    const uint32 Insulator=Live?Ceramic:Alloy;
    M.Tube(Up(-7),Up(17),67,56,Hull,9);
    M.Tube(Up(17),Up(23),56,56,C,9);
    M.Tube(Up(23),Up(36),56,28,Alloy,9);
    M.Tube(Up(36),Up(108),20,14,Hull,8);
    for(int I=0;I<3;++I)
    {
        const double H=42+18*I;
        M.Tube(Up(H),Up(H+11),29,23,Copper,9);
        M.Tube(Up(H+11),Up(H+16),22,20,I<Number?C:Hull,9);
    }
    M.Tube(Up(100),Up(114),20,34,Insulator,9);
    M.Tube(Up(114),Up(120),34,30,C,9);
    for(int I=0;I<3;++I)
    {
        const double A=120*I;
        const V Knee=Radial(A,85,78);
        const V Claw=Radial(A,Live?92:59,Live?150:129);
        M.Tube(Radial(A,38,20),Knee,17,11,Hull,6);
        M.Tube(Knee,Claw,14,10,Insulator,5);
        M.Tube(Claw,Claw+Up(8),12,11,Copper,6);
        M.Tube(Claw+Up(8),Claw+Up(22),9,3,C,6);
        if(Live)
        {
            const V Tip=Claw+Up(22),Bend=Radial(A+5,71,191),Arc=Radial(A-5,71,182);
            M.Tube(Tip,Bend,2,3,C,4);
            M.Tube(Bend,Arc,3,2,White,4);
            M.Tube(Arc,Mid+Radial(A,Radius-6,15),2,4,C,4);
        }
    }
    M.Oval(Mid,V(Radius),Live?C:0x303755,FRotator::ZeroRotator,14,8);
    if(!Live)
    {
        // Locked rods keep their collision silhouette, with a dark shutter
        // and matte horizontal bands instead of a bright shootable badge.
        M.Tube(Mid-Up(8),Mid+Up(8),Radius+1,Radius+1,C,12);
        for(int Side:{-1,1})
            M.Tube(Mid+Up(Side*30),Mid+Up(Side*38),Radius*.86f,Radius*.72f,Alloy,12);
    }
}

// Faces the viewer from the near pole of the sphere. The bright margin
// still belongs to the target, so hitting the symbol or its rim counts.
void Bolt(FVMesh& M,double Radius,uint32 Tint)
{
    const V Front(-Radius,0,0);
    M.Tube(Front+V(7,0,0),Front-V(1,0,0),Radius*.74,Radius*.67,0x1C4077,12);
    M.Tube(Front-V(1,0,0),Front-V(2,0,0),Radius*.61,Radius*.61,Hull,12);
    const V Center=Front-V(4,0,0);
    const V A=Center+V(0,12,27),B=Center+V(0,-12,0);
    const V D=Center+V(0,12,0),E=Center+V(0,-12,-27);
    M.Tube(A,B,1,7,White,5);
    M.Tube(B,D,5,5,White,5);
    M.Tube(D,E,7,1,White,5);
    for(int J=0;J<4;++J)
    {
        const V P=Radial(J*90,Radius+7);
        for(int Side:{-1,1})
        {
            const V Q=Radial(J*90+Side*13,Radius+23);
            M.Tube(V(0,Q.X,Q.Y),V(0,P.X,P.Y),2,5,Tint,4);
        }
    }
}

void Secured(FVMesh& M,uint32 C)
{
    // The raised assembly retracts into a low beacon after the last hit.
    // Four check marks stay readable from the next approach.
    M.Tube(Up(-6),Up(9),53,47,Hull,12);
    M.Tube(Up(9),Up(13),47,43,C,12);
    M.Tube(Up(13),Up(16),41,39,Alloy,12);
    M.Tube(Up(16),Up(18),36,34,Hull,12);
    for(int I=0;I<4;++I)
    {
        const V Out=Radial(I*90,1),Side=Radial(I*90+90,1);
        const V Tip=Out*27+Up(19)-Side*2;
        M.Tube(Tip,Tip-Out*6-Side*6,2,2,C,4);
        M.Tube(Tip,Tip-Out*13+Side*13,2,2,C,4);
    }
    M.Tube(Up(18),Up(21),8,6,C,8);
}

void Footprint(FVMesh& M,const FVMLevel& Level,const FNode& Node)
{
    // Ground the full interaction boundary, including on sloping terrain.
    auto Surface=[&](double A)
    {
        V Value=Node.Pos+Radial(A,Node.Halo>0?Node.Halo:Node.Radius);
        Value.Z=Level.Floor(Value)+4;
        return Value-Node.Pos;
    };
    const uint32 C=Node.Tint|0xFF000000u;
    for(int I=0;I<48;I++)
    {
        const V A=Surface(I*7.5),B=Surface(I*7.5+6.5);
        M.Tube(A,B,3,3,C,5);
        if(I%4==0) M.Tube(A,A+Up(20),4,1,C,5);
    }
}
}

struct FVisual
{
    struct FPart
    {
        TWeakObjectPtr<UProceduralMeshComponent> Body,Compass;
        int32 Appearance=-1;
    };
    TArray<FPart> Parts;
    float Age=0;
};

void Clear(AVMState* S)
{
    if(!S->ObjectiveView) return;
    for(auto& Part:S->ObjectiveView->Parts)
    {
        if(Part.Body.IsValid()) Part.Body->DestroyComponent();
        if(Part.Compass.IsValid()) Part.Compass->DestroyComponent();
    }
    S->ObjectiveView.Reset();
}

void Render(AVMState* S,float Dt)
{
    using namespace Art;
    const auto& R=S->Run;
    if(R.Stage!=VM::Fight || !R.Hold() || !S->Arena.IsValid() || S->GetNetMode()==NM_DedicatedServer)
    {
        Clear(S);
        return;
    }
    const auto Markers=Nodes(S);
    if(S->ObjectiveView && Markers.Num()!=S->ObjectiveView->Parts.Num()) Clear(S);
    if(!S->ObjectiveView)
    {
        S->ObjectiveView=MakeShared<FVisual>();
        S->ObjectiveView->Parts.SetNum(Markers.Num());
    }
    FVisual& View=*S->ObjectiveView;
    View.Age+=Dt;
    const bool Alt=VMVisit::Alternate(R);
    const bool HasTarget=Shootable(R) || R.Destination()==3;
    const auto* Viewer=HasTarget?Cast<AVMPilot>(UGameplayStatics::GetPlayerPawn(S,0)):nullptr;
    const V Eye=Viewer?Viewer->Origin():S->Level.Start;
    for(int I=0;I<Markers.Num();I++)
    {
        const auto& Node=Markers[I];
        auto& Part=View.Parts[I];
        const V Target=Center(R,Node)-Node.Pos;
        const bool Live=Node.Active && !Node.Complete;
        const float Progress=Alt?FMath::Clamp(R.Charge*3-Node.Id,0.f,1.f):R.Charge;
        const int Units=R.Destination()==0?FMath::FloorToInt(Progress*20):R.ObjectiveStep;
        // Advancing a gate or rod changes only the previous and next props.
        // Avoid uploading the remaining untouched geometry on every hit.
        const int Phase=R.Destination()==4 || R.Destination()==9?0:Units;
        const int Key=Phase*32+int(Node.Tint==VM::Red)*16+Node.Id*4+int(Node.Complete)*2+int(Live);
        if(Part.Appearance!=Key || !Part.Body.IsValid())
        {
            Part.Appearance=Key;
            auto* Root=S->Arena->GetRootComponent();
            if(Part.Compass.IsValid()) Part.Compass->DestroyComponent();
            Part.Compass.Reset();
            const uint32 Tint=Live?(Node.Tint|0xFF000000u):Node.Complete?0xFF74EFC0:0x73758F;
            FVMesh Model;
            if(Node.Complete && R.Destination()!=0 && !(R.Destination()==2 && Node.Id>=2))
            {
                // Leave a low confirmation plate, never an intact false target.
                Secured(Model,Tint);
            }
            else switch(R.Destination())
            {
                case 0: Nursery(Model,Tint,Units); break;
                case 1: Dish(Model,Target,Node.Radius,Tint); break;
                case 2:
                    if(Node.Id<2) Coolant(Model,Tint);
                    else if(Alt) Radiator(Model,Tint,Node.Id-1,Live);
                    else Furnace(Model,Tint,Units);
                    break;
                case 3:
                    Anchor(Model,Target,Node.Radius,Tint);
                    if(Alt) for(int J=0;J<=I;++J)
                    {
                        const V Gem=Target+V(0,24*J-12*I,108);
                        Model.Tube(Gem-Up(13),Gem,0,9,Tint,4);
                        Model.Tube(Gem,Gem+Up(13),9,0,Tint,4);
                    }
                    break;
                case 4:
                    Hoop(Model,Node.Radius,Tint,I+1,Live,Alt);
                    if(Alt) for(int J=-1;J<=1;++J)
                    {
                        const V Vein(0,48*J,Node.Radius-29*FMath::Abs(J));
                        Model.Tube(Vein-Up(48),Vein,0,21,0xD78138,5);
                        Model.Tube(Vein,Vein+Up(58),21,0,0xFFFFDB6A,5);
                    }
                    break;
                case 5:
                    Glyph(Model,Target,Node.Radius,Tint,Node.Id);
                    if(Alt && R.ObjectiveStep>=3)
                        for(int J=0;J<12;++J)
                        {
                            const V A=Radial(J*30,94),B=Radial(J*30+23,94);
                            Model.Tube(Target+V(0,A.X,A.Y),Target+V(0,B.X,B.Y),4,1,Tint,5);
                        }
                    break;
                case 6: GravityWell(Model,Tint); break;
                case 7: Vent(Model,Tint,Node.Tint==VM::Red); break;
                case 8: Condenser(Model,Tint,Node.Id==3,Units); break;
                case 9: StormRod(Model,Target,Node.Radius,Tint,I+1,Live); break;
            }
            // Only run when a model changes. The thin, moving compass and
            // the ground marks are separate meshes with no reverse shell.
            FVMInk::Finish(Model,.68);
            if(Part.Body.IsValid()) Model.Apply(Part.Body.Get());
            else Part.Body=Model.Attach(Root);
            const V From=R.Destination()==4 && I>0?Markers[I-1].Pos:S->Level.Start;
            const FRotator Facing(0,(Node.Pos-From).Rotation().Yaw,0);
            Part.Body->SetRelativeLocationAndRotation(Node.Pos,Facing);
            if(Live)
            {
                FVMesh Cue;
                if(!HasTarget || Node.Halo>0)
                    Footprint(Cue,S->Level,Node);
                else if(R.Destination()==9) Bolt(Cue,Node.Radius,Tint);
                else
                {
                    // Four bright inward brackets leave the hit sphere clear.
                    for(int J=0;J<4;J++)
                    {
                        const V A=Radial(J*90,Node.Radius+28);
                        const V B=Radial(J*90,Node.Radius+6);
                        Cue.Tube(V(0,A.X,A.Y),V(0,B.X,B.Y),6,0,Tint,4);
                    }
                }
                Part.Compass=Cue.Attach(Root,false);
                Part.Compass->SetRelativeLocation(Node.Pos);
            }
        }
        if(Part.Compass.IsValid() && Node.Halo<=0 && HasTarget)
        {
            const V Direction=Node.Pos+Target-Eye;
            const bool Visible=Direction.SizeSquared()>FMath::Square(Node.Radius+15.f);
            if(Part.Compass->IsVisible()!=Visible) Part.Compass->SetVisibility(Visible);
            if(!Visible) continue;
            FRotator Spin=Direction.Rotation();
            if(R.Destination()!=9 && (!Viewer || Viewer->Shake>0)) Spin.Roll=View.Age*32;
            Part.Compass->SetRelativeLocationAndRotation(Node.Pos+Target,Spin);
        }
    }
}
}

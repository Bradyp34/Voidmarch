#include "VMCreature.h"
#include "VMesh.h"
#include "VMInk.h"

namespace VMCritter
{
    using V = FVector;
    using R = FRotator;
    using M = FVMesh;

    struct FPigment
    {
        uint32 Hide, Shell, Rim, Bone, Glow;
    };

    constexpr FPigment Palette[] =
    {
        {0x3A1B37, 0x963249, 0xEF6641, 0xFFDB8B, 0xFFFF9B29}, // Earth
        {0x271B41, 0x654F9C, 0x998BD2, 0xD8F3FF, 0xFFFF2761}, // Moon
        {0x14293F, 0x166A80, 0x46BAAE, 0xF0EDAC, 0xFF21FFE4}, // Mars
        {0x30173C, 0x8B3678, 0xD66893, 0xFFBDAB, 0xFFFF5525}, // Europa
        {0x331C2D, 0x863F29, 0xED9E34, 0xFFF1BA, 0xFFB3FF22}, // Belt
        {0x131D42, 0x27488B, 0x429FCE, 0xB7F6FF, 0xFFFF43BD}  // Ruins
    };

    // Tapered carapace plate. A dark underside and a pale leading bevel wrap
    // around a peaked ridge. The same primitive works as armor or as a barb.
    void Scute(M& Mesh, const FPigment& P, V Base, V Tip, V Up, float W, float D, bool bIvory = false)
    {
        const V Axis = Tip-Base;
        const V Side = (Up ^ Axis).GetSafeNormal();
        const V Normal = (Axis ^ Side).GetSafeNormal();
        const V Mid = Base + Axis*0.41 + Normal*(0.35*D);
        V A[] = {Base + Side*W*.52, Base + Normal*D*.50, Base - Side*W*.52, Base - Normal*D*.70};
        V B[] = {Mid + Side*W, Mid + Normal*D, Mid - Side*W, Mid - Normal*D};
        Mesh.Quad(A[3],A[2],A[1],A[0],P.Hide);
        for (int32 I = 0; I < 4; ++I)
        {
            const int32 J = (I+1)%4;
            Mesh.Quad(A[I], A[J], B[J], B[I], I < 2 ? (bIvory ? P.Rim : P.Shell) : P.Hide);
            Mesh.Tri(B[I], B[J], Tip, I < 2 ? (bIvory ? P.Bone : P.Rim) : P.Shell);
        }
        // Split, tapered streaks follow the actual planes of the carapace.
        if(W>8)
        {
            const V Offset=Normal*.14;
            const V Ridge=B[1]+Offset;
            Mesh.Tri(B[0]+Offset,FMath::Lerp(B[0],B[1],.28)+Offset,
                FMath::Lerp(B[0],Tip,.86)+Offset,0x161025);
            Mesh.Tri(Ridge,FMath::Lerp(B[1],B[2],.19)+Offset,
                FMath::Lerp(B[1],Tip,.89)+Offset,bIvory?0x50FFF0D3:P.Bone);
            Mesh.Tri(FMath::Lerp(B[1],B[2],.31)+Offset,FMath::Lerp(B[1],B[2],.48)+Offset,
                FMath::Lerp(FMath::Lerp(B[1],B[2],.27),Tip,.33)+Offset,0x01161025);
        }
    }

    void Organ(M& Mesh, const FPigment& P, V A, V B, float Radius)
    {
        const V H = FMath::Lerp(A,B,.70);
        Mesh.Tube(A,H,Radius,Radius*.64f,P.Hide,7);
        Mesh.Tube(H,B,Radius*.68f,Radius*.25f,P.Glow,7);
    }

    // Six crown arrangements times three colorways per planet. Crown
    // landmarks stay above/behind the eye so the weak point is always open.
    void Crown(M& Mesh, const FPigment& P, V Root, float K, int32 WorldIndex, int32 Variant, bool bBoss)
    {
        const int32 Family = Variant % 6;
        const float Length = (bBoss ? 1.6f : 1.f)*K;
        const int32 Count = bBoss ? 4 : 1 + Family%3;
        for (const int S : {-1,1})
        {
            for (int32 I=0; I<Count; ++I)
            {
                const V A = Root+V(-10*I, S*(12+4*I), -1-I*3)*K;
                const V Tip = A + V(-8-5*Family-8*I, S*(10+6*I), 13+3*Family-3*I)*Length;
                Scute(Mesh, P, A, Tip, V(0,S,1), 8*K, 6*K, bBoss || I==0);
                switch (WorldIndex)
                {
                    case 0: // forked antler
                        Scute(Mesh,P,(A+Tip)*.5, Tip+V(8,S*4,4)*Length, V(0,S,1),3*K,3*K,true);
                        break;
                    case 1: // calcified forks
                        Mesh.Tube(A+V(0,0,-5)*K,Tip+V(-7,-S*3,-6)*K,4*K,.3f,P.Bone,5);
                        break;
                    case 2: // luminous oil glands
                        Mesh.Oval(A+V(1,S*6,6)*K,V(6,6,6)*K,P.Rim,R::ZeroRotator,6,3);
                        Mesh.Oval(A+V(2,S*8,8)*K,V(4.5,4.5,4.5)*K,P.Glow,R::ZeroRotator,6,3);
                        break;
                    case 3: // needle clusters
                        Organ(Mesh,P,A,Tip+V(8,S*2,2)*K,3*K);
                        Organ(Mesh,P,A,Tip+V(-7,S*1,2)*K,2*K);
                        break;
                    case 4: // mineral inclusions
                        Scute(Mesh,P,A,Tip+V(3,S*6,-5)*K,V(1,S,1),6*K,4*K);
                        Mesh.Tube((A+Tip)*.5, Tip, 2*K,.2f,P.Glow,4);
                        break;
                    default: // orbiting shards
                        Scute(Mesh,P,Tip+V(0,0,4)*K,Tip+V(-5,0,14)*K,V(1,S,0),3*K,3*K,true);
                        break;
                }
            }
            // Give each biome a distant silhouette, independent of tint.
            const V N(0,S,1);
            const V Base=Root+V(-11,S*14,-8)*K;
            switch(WorldIndex)
            {
            case 0: // Flaring, barbed frill
                for(int I=0;I<3;++I)
                    Scute(Mesh,P,Base,Base+V(-21-I*4,S*(19+I*6),27-I*14)*Length,N,10*K,5*K,I==1);
                break;
            case 1: // Wrapped crescent horns
            {
                const V Hook=Base+V(-7,32*S,11)*Length;
                Mesh.Tube(Base,Hook,10*K,7*K,P.Shell,7);
                Mesh.Tube(Hook,Hook+V(11,-9*S,29)*Length,7.5*K,0,P.Bone,7);
                Mesh.Tube(Hook,Hook+V(2,-2*S,6)*Length,8*K,7*K,P.Glow,7);
                break;
            }
            case 2: // Lure stalks
            {
                const V H=Base+V(7,25*S,27)*Length;
                const V Lure=H+V(14,8*S,-12)*Length;
                Mesh.Tube(Base,H,4*K,2*K,P.Rim,5);
                Mesh.Tube(H,Lure,2*K,3*K,P.Bone,5);
                Mesh.Oval(Lure,V(5,5,9)*K,P.Glow,R::ZeroRotator,6,3);
                break;
            }
            case 3: // Swept spines
                for(int I=0;I<4;++I)
                    Scute(Mesh,P,Base,Base+V(-42,34*S,44-I*16)*Length,N,5*K,6*K,I%2==0);
                break;
            case 4: // Fused crystal clusters
                for(int I=0;I<2;++I)
                    Scute(Mesh,P,Base,Base+V(-11,24*S,37-I*22)*Length,N,14*K,12*K,I==1);
                break;
            default: // Floating runestones
                for(int I=0;I<3;++I)
                {
                    const V A=Base+V(1,(27-I*7)*S,8+I*16)*Length;
                    Scute(Mesh,P,A,A+V(2,-2*S,12)*K,N,6*K,5*K,true);
                    Mesh.Tube(A,A+V(0,0,3)*K,2*K,3*K,P.Glow,4);
                }
            }
        }
        if (bBoss)
        {
            Scute(Mesh,P,Root,Root+V(-17,0,43)*K,V(0,0,1),11*K,11*K,true);
            Organ(Mesh,P,Root+V(6,0,0)*K,Root+V(3,0,37)*K,4*K);
        }
    }

    // Concentric lenses embedded in the face. The entire luminous inner
    // aperture dilates on the wind-up and shrinks on impact.
    void Eye(M& Skull, M& Pupil, const FPigment& P, V Center, float Radius,int32 Kind)
    {
        auto X = [=](double K) { return Center+V(K*Radius,0,0); };
        Skull.Tube(X(-1),X(-.25),1.5f*Radius,1.29f*Radius,P.Shell,12);
        Skull.Tube(X(-.28),X(-.10),1.30f*Radius,1.24f*Radius,P.Bone,12);
        Skull.Tube(X(-.105),X(0),1.24f*Radius,1.13f*Radius,P.Hide,12);
        Pupil.Oval(V::ZeroVector,V(.63,1,1)*Radius,P.Glow,R::ZeroRotator,12,6);
        for(double S:{-1.,1.})
        {
            const V Inner=Center+V(.22,.12*S,1.02)*Radius;
            const V Outer=Center+V(-.41,1.95*S,Kind==1?1.65:.78)*Radius;
            Scute(Skull,P,Inner,Outer,V(1,0,1),Radius*.36f,Radius*.32f,true);
            Skull.Tube(Inner,Outer,.13f*Radius,.06f*Radius,0x170E27,5);
        }
        Pupil.Oval(V(.49,0,0)*Radius,V(.18,.69,.71)*Radius,0x98FFE9AC,R::ZeroRotator,10,5);
        if(Kind==2)
        {
            Pupil.Tube(V(.59,0,0)*Radius,V(.74,0,0)*Radius,.57f*Radius,.55f*Radius,0x230D23,4);
            Pupil.Tube(V(.74,0,0)*Radius,V(.77,0,0)*Radius,.23f*Radius,.22f*Radius,P.Glow,4);
        }
        else
            Pupil.Oval(V(.59,0,0)*Radius,V(.16,Kind==0?.23:.54,Kind==0?.72:.31)*Radius,0x230D23,R::ZeroRotator,8,4);
        Pupil.Oval(V(.69,-.26,.33)*Radius,V(.12,.18,.17)*Radius,0xFFFFFADE,R::ZeroRotator,6,4);
    }

    // Alternating tripod gait. Separate mandibles open as this creature
    // compresses its body for a leap.
    void Skitter(M& Main, M* Parts, V* Anchors, const FPigment& P, int32 WorldIndex, int32 Variant, bool bBoss)
    {
        Main.Oval(V(-16,0,1),V(34,26,23),P.Hide,R(-8,0,0),10,6);
        Main.Oval(V(10,0,0),V(24,24,21),P.Shell,R::ZeroRotator,10,5);
        Crown(Main,P,V(6,0,15),.79f,WorldIndex,Variant,bBoss);
        for (int32 J=0; J<2; ++J)
        {
            const int32 S=2*J-1;
            const V Out(0,S,0);
            // Wing cases, overlapping like the bands of a pill bug.
            for (int32 I=0; I<3; ++I)
            {
                const V A(7-I*13, S*(9+I*2), 11);
                Scute(Main,P,A,A+V(-36,4*S,5-I*4),V(0,S,2),16,11,I==2 && bBoss);
                Organ(Main,P,A+V(0,S*13,-7), A+V(-16,S*15,-6),3);
                Main.Tube(V(21,12*S+S*I*4,11-I*3),V(28,S*(13+3*I),12-I*3),3,2,P.Glow,6);
            }
            // Cheek crest and recurved jaws.
            Scute(Main,P,V(6,9*S,-9),V(39,17*S,-5),V(0,S,1),10,8,true);
            Anchors[6+J]=V(19,S*13,-10);
            M& Jaw=Parts[6+J];
            const V Joint(15,9*S,-5);
            Jaw.Tube(V::ZeroVector,Joint,8,6,P.Shell,6);
            Scute(Jaw,P,Joint,V(31,-10*S,3),Out,6,5,true);
            Scute(Jaw,P,Joint,V(23,-4*S,-1),Out,4,4,true);

            for (int32 I=0; I<3; ++I)
            {
                const int32 Index=2*I+J;
                M& L=Parts[Index];
                Anchors[Index]=V(14-18*I,S*16,-6);
                const V A(5-6*I,16*S,-3), Knee(12-13*I,S*(25+6*(I==1)),15-4*I);
                const V Heel((1-I)*23,S*(35+6*(I==1)),-23);
                const V Toe((1-I)*28,S*(39+6*(I==1)),-38);
                L.Tube(V::ZeroVector,A,7,6,P.Hide,6);
                L.Tube(A,Knee,6,5,P.Shell,6);
                Scute(L,P,A,Knee+V(2-I*2,S*6,9),V(1,S,1),7,5,I==0);
                L.Tube(Knee,Heel,5,2.5f,P.Hide,6);
                L.Tube(Knee,(Knee+Heel)*.5,5.3f,4.8f,P.Rim,6);
                L.Tube((Knee+Heel)*.5,FMath::Lerp(Knee,Heel,.59),4.6f,4.2f,P.Glow,6);
                Scute(L,P,Heel,Toe,V(0,S,.5),4,3,true);
                if (bBoss || I==0)
                    Scute(L,P,Knee,Knee+V(16-15*I,9*S,4),Out,5,4,true);
            }
        }
    }

    // A top-heavy biped. Outer vambraces frame the chest; the arms pivot
    // above the head during the wind-up and strike below it.
    void Bulwark(M& Main, M* Parts, V* Anchors, const FPigment& P, int32 WorldIndex, int32 Variant, bool bBoss)
    {
        Main.Oval(V(-6,0,6),V(45,55,54),P.Hide,R(10,0,0),12,7);
        Main.Oval(V(-7,0,-28),V(32,36,26),P.Shell,R::ZeroRotator,10,5);
        Main.Oval(V(18,0,33),V(26,30,24),P.Shell,R(-14,0,0),10,5);
        Scute(Main,P,V(11,0,-37),V(40,0,15),V(1,0,0),26,11,true);
        Crown(Main,P,V(11,0,50),1.24f,WorldIndex,Variant,bBoss);
        for (int32 J=0; J<2; ++J)
        {
            const int32 S=J*2-1;
            const V Out(0,S,0);
            for (int32 I=0; I<4; ++I)
            {
                const V A(23-I,S*7,14-I*12);
                Scute(Main,P,A,A+V(-12,S*(50-3*I),25),V(1,0,0),12,14,I==0);
                Organ(Main,P,A+V(12,S*3,3),A+V(8,S*15,10),3);
                Scute(Main,P,V(-32,6*S,26-I*15),V(-48,S*(44-I*2),42-I*15),V(-1,0,1),16,12);
            }
            Scute(Main,P,V(28,S*17,7),V(51,S*27,41),V(1,S,0),10,9,true);
            Scute(Main,P,V(19,S*23,29),V(33,S*39,67),V(1,S,0),13,10);

            Anchors[J]=V(-4,48*S,21);
            M& Arm=Parts[J];
            const V Elbow(2,15*S,-35), Fist(44,10*S,-78);
            Arm.Oval(V::ZeroVector,V(27,26,29),P.Shell,R::ZeroRotator,10,5);
            Arm.Tube(V::ZeroVector,Elbow,21,15,P.Hide,8);
            for (int32 I=0; I<3; ++I)
            {
                const V A(16-15*I,-12*S,2);
                Scute(Arm,P,A,A+V(-3,37*S,33-3*I),V(1,S,2),17,19,I==1);
            }
            Arm.Tube(Elbow,Fist,17,24,P.Hide,8);
            Arm.Oval(Fist,V(23,23,22),P.Shell,R::ZeroRotator,9,5);
            for (int32 I=0; I<3; ++I)
            {
                const V A=FMath::Lerp(Elbow,Fist,(I+1)*.25);
                Scute(Arm,P,A+V(4,0,-6),A+V(8,S*15,34),V(1,S,0),22,18,I==2);
                const V B=Fist+V(11,S*(I-1)*11,4);
                Scute(Arm,P,B,B+V(16,0,-23),V(1,0,0),7,7,true);
                Organ(Arm,P,B+V(7,0,4),B+V(14,0,-4),3);
            }
            if (bBoss)
                Scute(Arm,P,Elbow,Fist+V(20,36*S,-18),Out,16,11,true);

            Anchors[2+J]=V(-9,S*19,-30);
            M& Leg=Parts[2+J];
            const V Knee(19,9*S,-27), Heel(-5,10*S,-61);
            Leg.Tube(V::ZeroVector,Knee,17,15,P.Hide,8);
            Leg.Tube(Knee,Heel,14,12,P.Hide,8);
            Leg.Oval(Knee,V(16,16,18),P.Shell,R::ZeroRotator,8,4);
            Scute(Leg,P,Knee+V(0,0,-7),Knee+V(19,5*S,22),V(1,0,0),15,14,true);
            Scute(Leg,P,Heel,Knee+V(14,0,-1),V(1,S,0),17,16);
            Leg.Oval(Heel+V(6,0,-4),V(23,17,12),P.Shell,R::ZeroRotator,8,4);
            for (int32 I=-1; I<=1; ++I)
                Scute(Leg,P,Heel+V(10,I*7,-6),Heel+V(34,I*10,-15),V(0,0,1),7,7,true);
        }
    }

    // Floating seedpod surrounded by an opening calyx. Four tendrils
    // trail the body in motion and reach out during a cast.
    void Caster(M& Main, M* Parts, V* Anchors, const FPigment& P, int32 WorldIndex, int32 Variant, bool bBoss)
    {
        Main.Oval(V(-6,0,0),V(37,32,42),P.Hide,R::ZeroRotator,12,7);
        Main.Oval(V(-8,0,15),V(35,36,31),P.Shell,R::ZeroRotator,10,6);
        Crown(Main,P,V(1,0,38),1.03f,WorldIndex,Variant,bBoss);
        for (int32 J=0; J<2; ++J)
        {
            const int32 S=2*J-1;
            for (int32 I=0; I<4; ++I)
            {
                const V A(17-I*8,S*(19+I*2),21-I*10);
                Scute(Main,P,A,A+V(-44,S*12,-8),V(0,S,1),15,13,I==0);
                Main.Oval(A+V(7,S*7,4),V(5,6,6),P.Glow,R::ZeroRotator,6,4);
            }
            for (int32 I=0; I<2; ++I)
            {
                const int32 Index=I*2+J;
                const int32 H=1-2*I;
                Anchors[Index]=V(3,24*S,12*H);
                M& Wing=Parts[Index];
                const V Tip(43,10*S,42*H);
                const V Outer(0,S,H);
                Scute(Wing,P,V::ZeroVector,Tip,Outer,20,13,true);
                Scute(Wing,P,V(-5,0,0),Tip+V(-26,22*S,-10*H),Outer,17,9);
                Scute(Wing,P,V(-7,0,0),Tip+V(-19,-12*S,7*H),Outer,16,9);
                Organ(Wing,P,V(10,3*S,6*H),Tip+V(7,0,-6*H),6);
                Wing.Oval(Tip+V(4,0,-7*H),V(5,5,6),P.Glow,R::ZeroRotator,7,4);

                M& Vine=Parts[Index+4];
                Anchors[Index+4]=V(H*14,S*10,-28);
                V Last=V::ZeroVector;
                for (int32 K=0; K<7; ++K)
                {
                    const float Radius=7-K*.79f;
                    const V Next=Last+V(4*FMath::Sin(float(K+I)),S*(5*FMath::Cos(K*.8f)+2+I),-12+I*3);
                    Vine.Tube(Last,Next,Radius,Radius*.9f,K%3 == 1 ? P.Rim : P.Shell,6);
                    Last=Next;
                }
                Vine.Oval(Last,V(5,5,8),P.Glow,R::ZeroRotator,7,4);
                Scute(Vine,P,Last+V(-3,0,8),Last+V(-7,S*4,-9),V(-1,0,0),5,4,true);
            }
            if (bBoss)
            {
                for (int32 I=0; I<4; ++I)
                {
                    const V Tip(-18,S*(75-I*5),46-I*25);
                    Scute(Main,P,V(-15,S*16,8),Tip,V(1,0,1),15,14,true);
                    Main.Oval(Tip,V(5,5,5),P.Glow,R::ZeroRotator,6,4);
                }
            }
        }
    }

    // The boss family can be read before the first attack: plated mantle,
    // suspended arcs, venom sacs or thrusting crystal vanes.
    void Mantle(M& Main,const FPigment& P,int32 Kind,int32 Family)
    {
        const float K=Kind==0?.72f:Kind==2?.9f:1.f;
        for(int32 S:{-1,1})
        {
            for(int32 I=0;I<5;++I)
            {
                const float Angle=(I-1)*.34f;
                const V Ray=V(0,S*FMath::Cos(Angle),FMath::Sin(Angle));
                const V Anchor=(V(-22,0,13)+Ray*24)*K;
                if(Family==0)
                {
                    Scute(Main,P,Anchor,Anchor+(Ray*65+V(-17,0,21))*K,V(1,0,0),18*K,16*K,true);
                    Organ(Main,P,Anchor+V(13,0,0)*K,Anchor+(Ray*52+V(12,0,13))*K,5*K);
                }
                else if(Family==1)
                {
                    const V Next=V(0,S*FMath::Cos(Angle+.30f),FMath::Sin(Angle+.30f));
                    const V A=V(-25,0,14)*K;
                    Main.Tube(A+Ray*(89*K),A+Next*(89*K),7*K,5*K,P.Rim,6);
                    Main.Tube(A+Ray*(81*K),A+Next*(81*K),2*K,2*K,P.Glow,6);
                    Scute(Main,P,A+Ray*(92*K),A+Ray*(111*K),V(1,0,0),7*K,5*K,true);
                }
                else if(Family==2)
                {
                    const V Pod=Anchor+(Ray*(47-4*(I%2))+V(-9,0,16))*K;
                    Main.Tube(Anchor,Pod,12*K,7*K,P.Shell,7);
                    Main.Oval(Pod,V(13,12,13)*K,P.Rim,R::ZeroRotator,7,4);
                    Main.Oval(Pod+V(9,0,0)*K,V(9,8,8)*K,P.Glow,R::ZeroRotator,7,4);
                }
                else
                {
                    const V Tip=Anchor+(Ray*(I%2?48:77)+V(-8,0,25))*K;
                    Scute(Main,P,Anchor,Tip,V(1,0,0),14*K,11*K,true);
                    Main.Tube(Anchor+V(11,0,0)*K,Tip+V(3,0,0)*K,4*K,.2f,0xFF64EFFF,5);
                }
            }
        }
    }

    constexpr float Height[] = {44.f, 105.f, 125.f};
    constexpr float EyeRadius[] = {10.f, 14.f, 15.f};
    const V Focus[] = {V(34,0,6),V(43,0,31),V(36,0,0)};
    constexpr float Cadence[] = {17.f, 7.f, 4.f};
}

void FVMCreature::Build(USceneComponent* Root, int32 Type, int32 WorldIndex, int32 Variant, bool bBoss)
{
    using namespace VMCritter;
    for (auto& Part : Limb)
        if (Part.IsValid()) Part->DestroyComponent();
    if (Iris.IsValid()) Iris->DestroyComponent();
    if (Body.IsValid()) Body->DestroyComponent();
    if (!Root) return;

    Kind = FMath::Clamp(Type,0,2);
    WorldIndex = FMath::Clamp(WorldIndex,0,5);
    Variant = FMath::Clamp(Variant,0,17);
    SizeFactor = bBoss ? .80f : 1.f;
    Phase = FMath::Fmod((Variant+1)*2.3941f + Root->GetUniqueID()*.173f, UE_TWO_PI);
    Stride = Phase;
    Pace = 0;

    M Main, Pupil, Parts[8];
    FPigment P = Palette[WorldIndex];
    if (Variant >= 12) { P.Shell=P.Rim; P.Rim=P.Bone; }
    else if (Variant >= 6) { P.Shell=P.Hide; P.Rim=Palette[WorldIndex].Shell; }
    if (bBoss) { P.Bone=0xFFF5C1; P.Rim=0xE79D39; P.Glow=0xFFFF3515; }
    switch (Kind)
    {
        case 0: Skitter(Main,Parts,Pivots,P,WorldIndex,Variant,bBoss); break;
        case 1: Bulwark(Main,Parts,Pivots,P,WorldIndex,Variant,bBoss); break;
        default: Caster(Main,Parts,Pivots,P,WorldIndex,Variant,bBoss); break;
    }

    if (bBoss) Mantle(Main,P,Kind,Variant%4);
    Eye(Main,Pupil,P,Focus[Kind],EyeRadius[Kind],Kind);
    FVMInk::Finish(Main,Kind==0?.94:1.33);
    Body = Main.Attach(Root);
    Iris = Pupil.Attach(Body.Get(),false);
    Iris->SetRelativeLocation(Focus[Kind]);
    for (int32 I=0; I<(Kind==1 ? 4 : 8); ++I)
    {
        // Reserve full limb shells for the boss. Common packs share the
        // stepped palette but keep their original limb triangle counts.
        FVMInk::Finish(Parts[I],bBoss?.95:0.);
        Limb[I]=Parts[I].Attach(Body.Get());
        Limb[I]->SetRelativeLocation(Pivots[I]);
    }
    Animate(0,0,0,0,0);
}

FVector FVMCreature::Core() const
{
    return Body.IsValid() ? Body->GetComponentLocation() : FVector::ZeroVector;
}

FVector FVMCreature::WeakSpot() const
{
    return Iris.IsValid() ? Iris->GetComponentLocation() : Core();
}

void FVMCreature::Animate(float Dt, float Move01, float Attack01, float Flinch01, float Time)
{
    using namespace VMCritter;
    if (!Body.IsValid() || !Iris.IsValid()) return;

    // Charge into a held pose, snap to the impact frame at 75%, then
    // return. The motion is sampled from the same clock as the damage.
    const float Load = FMath::SmoothStep(.0f,.50f,Attack01);
    const float Snap = FMath::SmoothStep(.55f,.75f,Attack01);
    const float Recover = FMath::SmoothStep(.75f,1.f,Attack01);
    const float Windup = Load*(1-Snap);
    const float Hit = Snap*(1-Recover);
    const float Flinch = FMath::Clamp(Flinch01,0.f,1.f);
    Pace = FMath::Lerp(Pace, FMath::Clamp(Move01,0.f,1.f), 1.f-FMath::Exp(-14.f*Dt));
    Stride = FMath::Fmod(Stride+Dt*Cadence[Kind]*SizeFactor*Pace,UE_TWO_PI);
    const float Run = Pace*(1-.74f*(Windup+Hit));
    const float Idle = FMath::Sin(Time*2.7f*SizeFactor + Phase);
    const float Swing = Run*FMath::Sin(Stride);
    const float Bob = Run*FMath::Cos(2*Stride);
    const float Dilation = 1.f + .03f*Idle + .52f*Windup - .18f*Hit;
    Iris->SetRelativeScale3D(V(Dilation, Dilation, Dilation*(1-.46f*Flinch)));
    Iris->SetRelativeRotation(R(0,0,(Kind==2?48:12)*Windup+Idle*3));

    V Center(0,0,Height[Kind]);
    R Angles = R::ZeroRotator;
    switch (Kind)
    {
        case 0:
            Center += V(23*Hit-8*Windup,0,1.3f*Idle+2*Bob-9*Windup+8*Hit);
            Angles = R(12*Windup+9*Hit-Bob*2, 3*Swing, 4*Swing);
            break;
        case 1:
            Center += V(-8*Windup+14*Hit,2*Swing,2*Idle+3*Bob+5*Windup-24*Hit);
            Angles = R(11*Windup-11*Hit-3*Run, 5*Swing, 3*Swing);
            break;
        default:
            Center += V(5*Windup-12*Hit,4*FMath::Cos(Phase+Time*1.7f),7*Idle+14*Windup-9*Hit);
            Angles = R(-10*Run-5*Windup+13*Hit, 3*Idle, 5*FMath::Cos(Phase+Time*2.1f));
            break;
    }
    Center.X -= 7*Flinch;
    Angles.Pitch += 11*Flinch;
    Angles.Roll += 7*Flinch*FMath::Cos(Phase);
    Body->SetRelativeLocationAndRotation(Center,Angles);

    const FQuat BodyRotation=Angles.Quaternion();
    for (int32 I=0; I<(Kind==1 ? 4 : 8); ++I)
    {
        if (!Limb[I].IsValid()) continue;
        const int32 Side = I%2 == 0 ? -1 : 1;
        const int32 Pair = I/2;
        V Location=Pivots[I];
        R Pose=R::ZeroRotator;
        if (Kind==0 && I<6)
        {
            const float Sign = Pair==1 ? -Side : Side;
            Pose.Yaw = -Side*Sign*Swing*22 + Side*(1-Pair)*(Windup*14-12*Hit);
            Pose.Pitch = (1-Pair)*Hit*20;
            // Lift the returning tripod and keep the other feet planted
            // through breathing and roll. Limit extension in the jump.
            const float Lift=FMath::Max(0.f,Sign*FMath::Cos(Stride))*Run*12;
            const V Toe((1-Pair)*28,Side*(39+6*(Pair==1)),-38);
            const double FootZ=Center.Z+BodyRotation.RotateVector(Location+Pose.RotateVector(Toe)).Z;
            Location.Z += FMath::Clamp(Lift-FootZ, -5.0, 10.0);
        }
        else if (Kind==0)
        {
            Pose.Yaw = Side*(3*Idle+41*Windup-10*Hit);
            Pose.Pitch = 14*Hit-12*Windup;
        }
        else if (Kind==1 && I<2)
        {
            Pose.Pitch = 2*Idle-11*Side*Swing+105*Windup+13*Hit+8*Flinch;
            Pose.Yaw = Side*(5*Windup+7*Hit);
            Pose.Roll = -Side*(5+Windup*16);
        }
        else if (Kind==1)
        {
            Pose.Pitch = Side*Swing*17-29*Hit;
            Pose.Roll = -Side*(3*Windup+15*Hit);
            const float Lift = Run*FMath::Max(0.f,Side*FMath::Cos(Stride))*12;
            const double FootZ=Center.Z+BodyRotation.RotateVector(Location+Pose.RotateVector(V(1,10*Side,-76))).Z;
            Location.Z += FMath::Clamp(Lift-FootZ, -8.0, 20.0);
        }
        else if (I<4)
        {
            const float Half = I<2 ? 1.f : -1.f;
            const float Fan = 3*Idle+32*Windup-12*Hit;
            Pose.Yaw = Side*Fan;
            Pose.Pitch = Half*Fan;
            Pose.Roll = Half*Side*FMath::Sin(Time*2+Phase)*6;
        }
        else
        {
            const float Sway = FMath::Sin(Phase+Time*3.6f+I*1.7f);
            Pose.Pitch = -34*Run+8*Sway+Windup*26-23*Hit;
            Pose.Roll = -Side*(7*Sway+5+Windup*13);
        }
        Limb[I]->SetRelativeLocationAndRotation(Location,Pose);
    }
}

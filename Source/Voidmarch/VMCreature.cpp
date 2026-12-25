#include "VMCreature.h"
#include "VMesh.h"
#include "VMInk.h"
#include "VMBeast.h"
#include "VMFamily.h"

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
        if(WorldIndex<0) return; // The branched roster supplies its own dorsal crest.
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
    void Skitter(M& Main, M* Parts, V* Anchors, const FPigment& P, int32 WorldIndex, int32 Variant, bool bBoss, uint8 Breed)
    {
        Main.Oval(V(-16,0,1),V(34,26,23),P.Hide,R(-8,0,0),10,6);
        Main.Oval(V(10,0,0),V(24,24,21),P.Shell,R::ZeroRotator,10,5);
        if(!Breed) Crown(Main,P,V(6,0,15),.79f,WorldIndex,Variant,bBoss);
        if(Breed==VMBeast::Stinger)
        {
            // Hooked venom lance. The stinger bends over the rear shell.
            V At(-30,0,6);
            for(int I=0;I<7;++I)
            {
                const float Angle=I*.51f-1.44f;
                const V Next=At+V(17*FMath::Sin(Angle),0,16*FMath::Cos(Angle));
                const V Collar=FMath::Lerp(At,Next,.77);
                Main.Tube(At,Collar,11-I*.66f,12-I*.66f,P.Shell,8);
                Main.Tube(Collar,Next,10-I*.66f,6-I*.48f,P.Glow,8);
                At=Next;
            }
            Main.Oval(At,V(14,11,11),P.Rim,R::ZeroRotator,7,5);
            Main.Tube(At,At+V(37,0,-10),9,0,P.Bone,6);
            Main.Tube(At+V(9,0,-3),At+V(16,0,-5),8,6,P.Glow,6);
        }
        if(Breed==VMBeast::Firepod)
        {
            Main.Oval(V(-24,0,25),V(45,39,40),P.Shell,R::ZeroRotator,10,6);
            Main.Oval(V(-23,0,33),V(39,35,38),P.Glow,R::ZeroRotator,10,6);
            for(int I=0;I<7;++I)
            {
                const V Out=V::ForwardVector.RotateAngleAxis(360.f*I/7,V::UpVector);
                const V Lip=V(-23,0,34)+Out*37;
                Scute(Main,P,Lip-V(0,0,27),Lip-Out*5+V(0,0,38),Out,15,8,I%2==0);
            }
            Main.Tube(V(-23,0,63),V(-23,0,76),20,17,P.Hide,8);
            Main.Tube(V(-23,0,76),V(-23,0,78),13,12,P.Glow,8);
        }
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
            if(Breed==VMBeast::Hookjaw)
            {
                // The two outsized shears open independently with the jaws.
                const V Knuckle(7,39*S,12);
                Jaw.Tube(V::ZeroVector,Knuckle,9,13,P.Hide,8);
                Jaw.Oval(Knuckle,V(17,14,16),P.Shell,R::ZeroRotator,8,5);
                Jaw.Tube(Knuckle+V(13,0,0),Knuckle+V(18,0,0),9,6,P.Glow,7);
                Scute(Jaw,P,Knuckle,V(36,40*S,58),Out,15,9,true);
                Scute(Jaw,P,Knuckle,V(46,21*S,30),V(0,S,-1),11,6,true);
                Scute(Main,P,V(-21,S*9,16),V(-53,S*36,47),V(1,S,1),14,8);
            }
            else if(Breed==VMBeast::Razorwing)
            {
                // Elongated, split vanes fan out on the existing jaw pivots.
                for(int I=0;I<3;++I)
                {
                    const V A(-12-I*14,6*S,19);
                    const V B(-33-I*21,(86-I*14)*S,50-I*16);
                    Scute(Jaw,P,A,B,V(0,-S,2),17,6,I==0);
                    Jaw.Tube(A+V(0,0,5),B+V(0,0,1),4,.5f,P.Glow,5);
                }
                Scute(Main,P,V(7,7*S,6),V(2,20*S,39),V(1,S,0),8,6,true);
            }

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
    void Bulwark(M& Main, M* Parts, V* Anchors, const FPigment& P, int32 WorldIndex, int32 Variant, bool bBoss,uint8 Breed)
    {
        Main.Oval(V(-6,0,6),V(45,55,54),P.Hide,R(10,0,0),12,7);
        Main.Oval(V(-7,0,-28),V(32,36,26),P.Shell,R::ZeroRotator,10,5);
        Main.Oval(V(18,0,33),V(26,30,24),P.Shell,R(-14,0,0),10,5);
        Scute(Main,P,V(11,0,-37),V(40,0,15),V(1,0,0),26,11,true);
        if(!Breed) Crown(Main,P,V(11,0,50),1.24f,WorldIndex,Variant,bBoss);
        if(Breed==VMBeast::Ironhorn)
        {
            Scute(Main,P,V(24,0,51),V(97,0,87),V(0,0,1),17,14,true);
            Organ(Main,P,V(33,0,66),V(75,0,80),5);
        }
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
            if(Breed==VMBeast::Borer)
            {
                const V Shaft=V(.65,0,-.76).GetSafeNormal();
                // Cascading carbide teeth. Both hands become drills.
                for(int I=0;I<4;++I)
                {
                    const V Start=Fist+Shaft*(I*10-17);
                    Arm.Tube(Start,Start+Shaft*12,31-5*I,22-5*I,I%2?P.Bone:P.Rim,9);
                    Arm.Tube(Start,Start+Shaft*3,32-5*I,31-5*I,P.Glow,9);
                }
                Arm.Tube(Fist+Shaft*23,Fist+Shaft*41,10,.2f,P.Bone,7);
                for(int I=0;I<3;++I)
                    Scute(Main,P,V(-27,18*S,36-I*14),V(-39,(29+I*7)*S,92-I*17),V(1,S,0),15,12);
            }
            else if(Breed==VMBeast::Bellmaw)
            {
                const V Base(-19,29*S,29),Mouth(16,63*S,74);
                const V Normal=(Mouth-Base).GetSafeNormal();
                Main.Tube(Base,Mouth,12,31,P.Shell,10);
                Main.Tube(Mouth,Mouth+Normal*5,33,33,P.Bone,10);
                Main.Tube(Mouth+Normal*5,Mouth+Normal*6,27,27,P.Hide,10);
                Main.Tube(Mouth+Normal*6,Mouth+Normal*7,19,17,P.Glow,10);
                Main.Tube(Mouth+Normal*7,Mouth+Normal*9,13,10,P.Hide,10);
                for(int I=0;I<5;++I)
                {
                    const V Spur=V(-1,S,0).GetSafeNormal().RotateAngleAxis(I*72,Normal);
                    Scute(Main,P,Mouth+Spur*29,Mouth+Spur*42+Normal*16,Normal,7,5,true);
                }
            }
            else if(Breed==VMBeast::Ironhorn)
            {
                const V Root(18,S*24,37),Bend(43,S*58,45);
                Main.Tube(Root,Bend,18,12,P.Bone,8);
                Main.Tube(Bend,Bend+V(31,S*5,35),13,0,P.Bone,8);
                Main.Tube(Bend,Bend+V(5,S,6),14,13,P.Glow,8);
                Scute(Arm,P,V(0,0,-27),V(48,25*S,39),V(1,S,0),27,17);
            }
            else if(Breed==VMBeast::Kilnback)
            {
                for(int I=0;I<2;++I)
                {
                    const V Base(-38+I*16,(17+I*28)*S,26);
                    const V Mouth=Base+V(5,S*(11+I*8),79-22*I);
                    Main.Tube(Base,Mouth,25,19,P.Hide,9);
                    for(int N=1;N<=3;++N)
                    {
                        const V Rib=FMath::Lerp(Base,Mouth,N*.25);
                        Main.Tube(Rib,Rib+V(0,0,7),25,24,P.Shell,9);
                        Main.Tube(Rib,Rib+V(0,0,2),26,26,P.Glow,9);
                    }
                    Main.Tube(Mouth,Mouth+V(1,0,6),20,22,P.Rim,9);
                    Main.Tube(Mouth+V(1,0,6),Mouth+V(1,0,8),17,16,P.Glow,9);
                }
            }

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
    void Caster(M& Main, M* Parts, V* Anchors, const FPigment& P, int32 WorldIndex, int32 Variant, bool bBoss,uint8 Breed)
    {
        Main.Oval(V(-6,0,0),V(37,32,42),P.Hide,R::ZeroRotator,12,7);
        Main.Oval(V(-8,0,15),V(35,36,31),P.Shell,R::ZeroRotator,10,6);
        if(!Breed) Crown(Main,P,V(1,0,38),1.03f,WorldIndex,Variant,bBoss);
        if(Breed==VMBeast::Lifebloom)
        {
            // Healing halo with an illuminated cross floating above the iris.
            for(int I=0;I<16;++I)
            {
                const V Base(-5,0,6);
                const V Radial=V(0,0,1).RotateAngleAxis(I*22.5f,V::ForwardVector);
                const V Next=V(0,0,1).RotateAngleAxis((I+1)*22.5f,V::ForwardVector);
                Main.Tube(Base+Radial*73,Base+Next*73,5,6,P.Bone,6);
                Main.Tube(Base+Radial*68,Base+Next*68,2,2,P.Glow,5);
                if(I%2==0)
                    Scute(Main,P,Base+Radial*71,Base+Radial*94,V::ForwardVector,8,4,true);
            }
            Main.Box(V(16,0,73),V(7,33,9),P.Glow);
            Main.Box(V(16,0,73),V(8,9,33),P.Glow);
        }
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
                const V Tip=Breed==VMBeast::Glassray?V(0,64*S,11*H):
                    Breed==VMBeast::Loom?V(25,45*S,53*H):V(43,10*S,42*H);
                const V Outer(0,S,H);
                Scute(Wing,P,V::ZeroVector,Tip,Outer,20,13,true);
                Scute(Wing,P,V(-5,0,0),Tip+V(-26,22*S,-10*H),Outer,17,9);
                Scute(Wing,P,V(-7,0,0),Tip+V(-19,-12*S,7*H),Outer,16,9);
                Organ(Wing,P,V(10,3*S,6*H),Tip+V(7,0,-6*H),6);
                Wing.Oval(Tip+V(4,0,-7*H),V(5,5,6),P.Glow,R::ZeroRotator,7,4);
                if(Breed==VMBeast::Glassray)
                {
                    const V Edge(70,S*8,H*4);
                    Scute(Wing,P,V(-12,0,-5*H),Edge,V(0,S,H),11,8,true);
                    Wing.Tube(V(9,5*S,H*6),Edge,4,1,P.Glow,6);
                    Scute(Wing,P,Tip,Tip+V(-60,30*S,H*14),V(0,0,H),11,5,true);
                }
                else if(Breed==VMBeast::Seedmother)
                {
                    for(int K=0;K<3;++K)
                    {
                        const V Pod(-19-K*8,(38-K*7)*S,(16+K*20)*H);
                        Wing.Oval(Pod,V(24,19,21),P.Shell,R::ZeroRotator,7,4);
                        Wing.Oval(Pod+V(14,S*3,0),V(13,14,15),P.Glow,R::ZeroRotator,7,4);
                        Scute(Wing,P,Pod+V(0,S*8,0),Pod+V(12,S*27,H*16),V(1,0,H),9,8,true);
                    }
                }
                else if(Breed==VMBeast::Loom)
                {
                    const V Hub(0,0,12*H);
                    Wing.Tube(Hub,Tip,6,2,P.Hide,6);
                    Wing.Tube(Hub+V(8,0,0),Tip+V(4,0,0),1,2,P.Glow,5);
                    Wing.Tube(Tip,Tip+V(10,-9*S,23*H),8,0,P.Bone,6);
                    Wing.Tube(Tip,Tip+V(10,19*S,-7*H),8,0,P.Bone,6);
                }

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

    // Each colony has a paired dorsal organ. Its shape is inherited by
    // every local chassis. Leaders have larger, separately articulated
    // organs and a distinct variation on the same anatomy.
    void Regalia(M& Wing,const FPigment& P,int32 Region,int32 S,bool Leader,bool Second)
    {
        const auto Point=[S](float X,float Y,float Z){return V(X,S*Y,Z);};
        const V Front=V::ForwardVector,Root=V::ZeroVector;
        Wing.Oval(Root,V(10,11,9),P.Hide,R::ZeroRotator,7,4);
        Wing.Oval(Point(2,3,3),V(9,10,8),P.Shell,R::ZeroRotator,6,3);
        switch(Region)
        {
        case 0: // Sap-filled leaves around a thorned central rib.
        {
            const V Stem=Point(-11,28,47);
            Wing.Tube(Root,Stem,6,2,P.Bone,6);
            for(int I=0;I<(Leader?5:3);++I)
            {
                const V Base=Stem*(.19+.16*I);
                const V Tip=Base+Point(-5-I,(I%2? -12:24)+I,18-I);
                Scute(Wing,P,Base,Tip,Front,8,4,(I%2)!=0);
                Wing.Tube(Base+Front*5,Tip+Front,1.6f,.3f,P.Glow,4);
            }
            if(Second) Wing.Oval(Stem,V(8,10,12),P.Glow,R::ZeroRotator,7,5);
            else Scute(Wing,P,Stem*.7,Stem+Point(6,3,13),Front,6,5,true);
            break;
        }
        case 1: // An open crescent with a suspended eclipse bead.
        {
            V Last=Root;
            for(int I=1;I<=8;++I)
            {
                const float A=I*.335f;
                const V To=Point(-3*I,33*FMath::Sin(A),31*(1-FMath::Cos(A)));
                Wing.Tube(Last,To,10-I,9-I,P.Bone,6);
                Wing.Tube(Last+Front*(10-I),To+Front*(9-I),1.7f,1.5f,P.Glow,4);
                Last=To;
            }
            const V Moon=Point(-4,9,30);
            Wing.Oval(Moon,V(7,11,11),P.Glow,R::ZeroRotator,8,5);
            Wing.Oval(Moon+Point(4,-3,0),V(6,10,10),P.Hide,R::ZeroRotator,8,5);
            if(Second) Scute(Wing,P,Last,Last+Point(-5,20,16),Front,7,4,true);
            break;
        }
        case 2: // Ceramic solar fins and their exposed molten cores.
            for(int I=0;I<(Leader?4:3);++I)
            {
                const V A=Point(-I*6,6+I*3,2-I*2);
                const V B=A+Point(-9,7+I*9,60-I*(Second?14:9));
                Scute(Wing,P,A,B,Front,10,6,I==0);
                Organ(Wing,P,A+Front*6,B+Front*4,4);
            }
            break;
        case 3: // Glacial antlers with a line of frozen drops.
        {
            const V Tip=Point(-5,48,32);
            Scute(Wing,P,Root,Tip,Front,10,7,true);
            for(int I=1;I<=(Leader?4:3);++I)
            {
                const V A=Tip*(I*.19);
                Scute(Wing,P,A,A+Point(-6,I*3,(Second?51:32)-I*3),Front,5,5,true);
                Wing.Tube(A,A+Point(1,1,-17+2*I),4,0,P.Glow,5);
            }
            break;
        }
        case 4: // Coupled piston rods on an armored carriage.
            for(int I=0;I<(Leader?3:2);++I)
            {
                const V A=Point(-11*I,7*I,0),B=A+Point(0,12+I*7,41-I*5);
                Wing.Tube(A,B,10,8,P.Hide,6);
                Wing.Tube(A,FMath::Lerp(A,B,.67),11,9,P.Rim,6);
                Wing.Tube(B,B+Point(0,2,7),7,8,P.Bone,6);
                Wing.Tube(B+Point(0,2,7),B+Point(1,3,9),6,6,P.Glow,6);
                if(Second) Wing.Box(B+Point(-4,0,14),V(7,16,13),P.Shell);
            }
            break;
        case 5: // Fragments of a broken seal encircling a rune.
            for(int I=0;I<(Leader?3:2);++I)
            {
                const V C=Point(-6-I*5,11+I*9,15+I*17);
                const V U=Point(0,10,0),Z(0,0,14);
                for(int H:{-1,1})
                {
                    Wing.Tube(C-U*H,C+Z*H,3,3,P.Bone,4);
                    Wing.Tube(C+Z*H,C+U*H,3,3,P.Shell,4);
                }
                Wing.Box(C,V(4,7,7),P.Glow,R(0,0,Second?0:45));
            }
            break;
        case 6: // Weightless stone prisms split along brilliant fault lines.
            for(int I=0;I<(Leader?5:3);++I)
            {
                const V C=Point(-6*I,5+I*10,24+19*FMath::Sin(.88f*I));
                Scute(Wing,P,C,C+Point(0,8,21-I),Front,8,6,I%2==1);
                Scute(Wing,P,C-V(0,0,6),C+Point(2,-3,-19),Front,6,5);
                Wing.Box(C-V(0,0,3),V(8,11,3),P.Glow,R(0,0,Second?-12*S:0));
            }
            break;
        case 7: // A volcanic chimney with glowing rifts and a flared vent.
            for(int I=0;I<(Leader?3:2);++I)
            {
                const V A=Point(-7*I,I*9,0),B=A+Point(-7,7+9*I,46-8*I);
                const V Mid=FMath::Lerp(A,B,.54);
                Wing.Tube(A,Mid,13,9,P.Hide,7);
                Wing.Tube(Mid,Mid+V(0,0,4),9,10,P.Glow,7);
                Wing.Tube(Mid+V(0,0,4),B,11,14,P.Shell,7);
                Wing.Tube(B,B+V(0,0,3),12,10,P.Rim,7);
                Wing.Tube(B+V(0,0,3),B+V(0,0,6),9,7,P.Glow,7);
                if(Second) Wing.Oval(B+V(0,0,14),V(3,4,6),P.Glow,R::ZeroRotator,5,3);
            }
            break;
        case 8: // Buoyant bladders, narrow straps and swaying barbels.
            for(int I=0;I<(Leader?3:2);++I)
            {
                const V Bladder=Point(-8*I,11+17*I,22+8*(I%2));
                Wing.Tube(Root,Bladder,6,3,P.Bone,7);
                Wing.Oval(Bladder,V(11,13,18),P.Shell,R(0,0,18*S),8,4);
                Wing.Oval(Bladder+Point(6,3,1),V(7,11,15),P.Rim,R(0,0,18*S),7,4);
                Wing.Oval(Bladder+Point(10,4,4),V(4,8,10),P.Glow,R::ZeroRotator,6,4);
                Organ(Wing,P,Bladder,Bladder+Point(-9,11,Second?-48:-33),3.5);
            }
            break;
        case 9: // Serrated lightning blades with twin conductive rails.
            for(int I=0;I<(Leader?3:2);++I)
            {
                const V A=Point(-8*I,I*9,0),B=A+Point(-2,19,24-I*4);
                const V C=B+Point(3,-13,0),D=C+Point(-2,28,33-I*7);
                Scute(Wing,P,A,B,Front,8,6,true);
                Scute(Wing,P,C,D,Front,9,5,Second);
                Wing.Tube(B,C,4,4,P.Bone,5);
                Wing.Tube(A+Front*6,B+Front*5,2,2,P.Glow,5);
                Wing.Tube(B+Front*5,C+Front*5,2,2,P.Glow,5);
                Wing.Tube(C+Front*5,D,2,1,P.Glow,5);
            }
            break;
        }
    }

    // The shoulders carry each species' secondary silhouette. These parts
    // share the crest joints, so spreading a pair costs no extra draw calls.
    void LeaderMantle(M& Wing,const FPigment& P,int Region,int S,bool Second)
    {
        const V Front=V::ForwardVector,Root=V::ZeroVector,Up=V::UpVector;
        const uint32 Gleam=(P.Glow&0xffffffu)|0x45000000u;
        auto At=[S](int Y,int Z,int X=-8){return V(X,Y*S,Z);};
        auto Blade=[&](V A,V B,float Width,bool Ivory=false)
        {
            Scute(Wing,P,A,B,Front,Width,Width*.48f,Ivory);
        };
        auto Spine=[&](V A,V B,float Width)
        {
            Blade(A,B,Width,true);
            Wing.Tube(A+Front*(Width*.44),FMath::Lerp(A,B,.85)+Front*(Width*.19),
                Width*.14f,.3f,Gleam,4);
        };
        // Hard edged dark and light facets alternate on the bent horns.
        auto Horn=[&](V A,V B,V C,V D)
        {
            Wing.Tube(A,B,9,14,P.Hide,7);
            Wing.Tube(B,C,14,9,P.Shell,7);
            Wing.Tube(FMath::Lerp(B,C,.76),C,10.7f,10,P.Bone,7);
            Wing.Tube(C,D,10,0,P.Bone,7);
            Spine(B+Front*11,C+Front*9,5);
        };
        auto Pennant=[&](V A,V B,float Radius)
        {
            const V Neck=FMath::Lerp(A,B,.68);
            Wing.Tube(A,Neck,Radius*.50f,Radius*.25f,P.Hide,6);
            Wing.Tube(Neck,B,Radius*.72f,Radius,Gleam,6);
            Wing.Tube(B,B-Up*(Radius*2),Radius,0,P.Bone,6);
        };
        // Two-sided membrane between the rigid fingers of a wing.
        auto Sail=[&](V A,V B,V C)
        {
            const V Bend=FMath::Lerp(A,FMath::Lerp(B,C,.48),.71)+Front*4;
            auto Face=[&](V X,V Y,V Z,uint32 Dye)
            {
                if((((Y-X)^(Z-X))|Front)<0) Swap(Y,Z);
                Wing.Tri(X,Y,Z,Dye);
                Wing.Tri(X,Z,Y,P.Hide);
            };
            Face(A,B,Bend,P.Shell);
            Face(A,Bend,C,P.Rim);
        };

        switch(Region)
        {
        case 0:
            if(!Second) // Thornback. Bramble combs with a long forward barb.
            {
                const V Fork=At(51,34,2);
                Horn(Root,At(33,24),Fork,At(72,55,13));
                for(int I=0;I<3;++I)
                {
                    const V A=FMath::Lerp(Fork,Root,I*.16);
                    Spine(A,A+At(31,-8-I*6,7),11-I);
                    Blade(A,A+At(6,21,-8),5,true);
                }
            }
            else // Spore Matriarch. Thick caps with a lit band under the gills.
            {
                for(int I=0;I<2;++I)
                {
                    const V Cap=I?At(44,23,6):At(60,52);
                    const int Rim=I?17:24;
                    Wing.Tube(Root,Cap,9,6,P.Bone,7);
                    Wing.Tube(Cap-Up*6,Cap,Rim*.53f,Rim,P.Hide,9);
                    Wing.Tube(Cap,Cap+Up*3,Rim,Rim,Gleam,9);
                    Wing.Tube(Cap+Up*3,Cap+Up*15,Rim,Rim*.49f,P.Shell,9);
                    Wing.Tube(Cap+Up*15,Cap+Up*17,Rim*.5f,Rim*.36f,P.Rim,9);
                    for(int J=-1;J<=1;++J)
                    {
                        const V Tip=Cap+At(J*10,-3,Rim-7);
                        Pennant(Tip,Tip-Up*(J?11:17),3);
                    }
                }
            }
            break;
        case 1:
            if(!Second) // Eclipse Hound. Hooked ears enclosing a strip of night sky.
            {
                const V Ear=At(75,42);
                Horn(Root,At(32,4),At(55,8),Ear);
                Blade(Ear,At(40,25,0),7,true);
                Spine(At(47,9,4),At(42,44,5),7);
            }
            else // Pale Oracle. Ivory eclipse wheel, interrupted at the bottom.
            {
                const V Hub=At(52,20);
                const auto Rim=[&](double T)
                {
                    return V(0,S*FMath::Cos(T),FMath::Sin(T));
                };
                for(int I=0;I<12;++I)
                {
                    const V A=Rim(-.9+.40*I),B=Rim(-.9+.40*(I+1));
                    Wing.Tube(Hub+A*29,Hub+B*29,4,4,P.Bone,6);
                    Wing.Tube(Hub+A*23,Hub+B*23,1.7f,1.7f,Gleam,4);
                    if(I%3==1) Blade(Hub+A*31,Hub+A*41,4,true);
                }
                Wing.Oval(Hub,V(10,15,15),P.Hide,R::ZeroRotator,10,6);
                Wing.Oval(Hub+Front*6,V(5,11,11),P.Rim,R::ZeroRotator,8,5);
                Wing.Oval(Hub+Front*10,V(2,7,7),Gleam,R::ZeroRotator,8,5);
            }
            break;
        case 2:
            if(!Second) // Iron Caliph. Layered solar armor over its pauldrons.
            {
                const V Hinge=At(41,20);
                Wing.Tube(Root,Hinge,12,15,P.Shell,8);
                for(int I=0;I<4;++I)
                {
                    const V Tip=At(52+7*I,62-19*I);
                    Blade(Hinge,Tip,13,I==1);
                    Wing.Tube(Hinge+Front*6,Tip+Front,3,1,Gleam,5);
                }
            }
            else // Dune Reaper. A long, forward-curving paired scythe.
            {
                Horn(Root,At(28,9),At(60,16),At(91,52,14));
                Blade(At(35,13),At(70,51,7),12,true);
                Spine(At(59,17,1),At(75,38,24),7);
            }
            break;
        case 3:
            if(!Second) // Hoarfrost. Frosted membrane and broken ice fringe.
            {
                const V Long=At(87,41),Short=At(67,-5);
                Sail(Root,Long,Short);
                Blade(Root,Long,13,true);
                Spine(Root,Short,9);
                for(int I=0;I<4;++I)
                {
                    const V A=FMath::Lerp(Long,Short,.21*I)+Front*3;
                    Pennant(A,A-Up*(14+(I%2)*12),4);
                }
            }
            else // Glacier Jaw. Stark, narrow ice tusks curled toward its prey.
            {
                Horn(Root,At(41,7),At(67,19,11),At(61,49,45));
                for(int I=0;I<3;++I)
                    Blade(At(32+I*8,10,8),At(39+I*8,34-I*3,41-I*4),6,I==1);
            }
            break;
        case 4:
            if(!Second) // Pile Driver. Massive stepped hydraulic hammer heads.
            {
                const V Head=At(62,26);
                Wing.Tube(Root,Head,11,15,P.Shell,8);
                Wing.Box(Head,V(28,26,41),P.Hide);
                for(int H:{-1,1})
                {
                    Wing.Box(Head+Up*(19*H),V(33,31,10),P.Rim);
                    Wing.Box(Head+Up*(12*H),V(30,28,4),Gleam);
                }
                for(int I=-1;I<=1;++I)
                    Wing.Box(Head+Front*15+Up*(6*I),V(4,19,3),P.Bone,R(0,0,21*S));
            }
            else // Rail Marshal. Paired long-barrel rail cannons.
            {
                const V Breech=At(39,14);
                Wing.Tube(Root,Breech,10,14,P.Hide,8);
                for(int I=0;I<2;++I)
                {
                    const V End=At(75-I*7,47-I*23,26);
                    const V Axis=(End-Breech).GetSafeNormal();
                    Wing.Tube(Breech,End,10,7,P.Shell,8);
                    Wing.Tube(End-Axis*8,End,9,9,P.Rim,8);
                    Wing.Tube(End,End+Axis*2,7,7,P.Hide,8);
                    Wing.Tube(End+Axis*2,End+Axis*3,5,5,P.Glow,8);
                    Wing.Tube(Breech+Front*12,End+Front*8,3,1,Gleam,5);
                }
            }
            break;
        case 5:
            if(!Second) // The Last Warden. A split kite shield and a rune boss.
            {
                const V Hub=At(57,27);
                Wing.Tube(Root,Hub,8,13,P.Hide,7);
                for(int H:{-1,1})
                {
                    Blade(Hub,Hub+Up*(38*H),21,true);
                    Blade(Hub,Hub+At(21*H,0,0),16);
                }
                Wing.Tube(Hub+Front*6,Hub+Front*16,19,14,P.Hide,4);
                Wing.Tube(Hub+Front*16,Hub+Front*17,12,12,Gleam,4);
                Wing.Tube(Hub+Front*17,Hub+Front*18,7,7,P.Shell,4);
            }
            else // Choir of Ash. A suspended organ of resonant bells.
            {
                const V Apex=At(46,40),End=At(78,27);
                Wing.Tube(Root,Apex,7,5,P.Shell,6);
                Wing.Tube(Apex,End,5,4,P.Bone,6);
                for(int I=0;I<3;++I)
                {
                    const V Hook=FMath::Lerp(Apex,End,.5*I);
                    const V Lip=Hook-Up*(41-9*I);
                    Wing.Tube(Hook,Lip,4,7,P.Hide,7);
                    Wing.Tube(Lip+Up*10,Lip,5,8,P.Rim,7);
                    Wing.Tube(Lip,Lip-Up*4,8,9,Gleam,7);
                    Pennant(Lip,Lip-Up*13,3);
                }
            }
            break;
        case 6:
            if(!Second) // Vesper. Scalloped, three-fingered bat wings.
            {
                const V Joint=At(49,41);
                Spine(Root,Joint,11);
                for(int I=0;I<3;++I)
                {
                    const V Tip=At(92-14*I,35-17*I,-12);
                    Spine(Joint,Tip,6);
                    Sail(Joint,Tip,I<2?At(78-14*I,18-17*I,-12):Root);
                }
            }
            else // The Hollow Moon. Levitating fragments of a broken geode.
            {
                const V Hub=At(56,11,0);
                for(int I=0;I<6;++I)
                {
                    const V Out=V(0,S*FMath::Cos(I*UE_PI/3),FMath::Sin(I*UE_PI/3));
                    const V Tan=Out^Front;
                    const V Face=Hub+Out*22;
                    Blade(Face-Tan*9,Face+Tan*13,9,I%2==0);
                    Wing.Tube(Face-Out*8-Tan*5,Face-Out*8+Tan*8,2,1,Gleam,4);
                }
                Wing.Box(Hub,V(6,10,10),P.Glow,R(0,0,45));
            }
            break;
        case 7:
            if(!Second) // Sulfur Regent. A sweeping shelf of molten columns.
            {
                const V Edge=At(72,44);
                Blade(Root,Edge,16);
                for(int I=0;I<4;++I)
                {
                    const V A=FMath::Lerp(Root,Edge,1.-I*.13)+Front*5;
                    const V B=A-Up*(18+5*I);
                    Wing.Tube(A,B,8,7,P.Hide,6);
                    Wing.Tube(B,B-Up*4,7,6,Gleam,6);
                    Pennant(B-Up*4,B-Up*(I%2?15:23),4);
                }
            }
            else // Basalt King. Tilted slabs split by a lava seam.
            {
                const V Slab=At(57,13),Axis=V(0,.28*S,.96);
                Wing.Tube(Root,Slab,12,16,P.Hide,6);
                Wing.Tube(Slab-Axis*24,Slab+Axis*14,13,20,P.Hide,6);
                Wing.Tube(Slab+Axis*14,Slab+Axis*19,20,18,P.Glow,6);
                Wing.Tube(Slab+Axis*19,Slab+Axis*38,19,16,P.Shell,6);
                for(int H:{-1,1})
                    Blade(Slab+Front*14,Slab+At(24*H,22+H*11,21),9,true);
            }
            break;
        case 8:
            if(!Second) // Bog Leviathan. Serrated catfish fins.
            {
                const V Pivot=At(39,11);
                Wing.Tube(Root,Pivot,10,12,P.Shell,6);
                V End=At(66,53);
                Spine(Pivot,End,8);
                for(int I=0;I<3;++I)
                {
                    const V Next=At(82-5*I,30-22*I);
                    Sail(Pivot,End,Next);
                    Spine(Pivot,Next,7);
                    End=Next;
                }
            }
            else // The Drowned Eye. Glass floats and weighted tentacles.
            {
                const V Float=At(57,27,4);
                Wing.Tube(Root,Float,6,7,P.Shell,7);
                Wing.Oval(Float,V(14,18,23),P.Hide,R::ZeroRotator,8,5);
                Wing.Oval(Float+Front*5,V(12,16,18),P.Rim,R::ZeroRotator,8,5);
                for(int I=-1;I<=1;++I)
                {
                    const V A=Float+At(I*10,0,12),B=A+At(I*6,-23,-2);
                    Wing.Tube(A+Up*7,B,3,2,Gleam,6);
                    Pennant(B,B-Up*(I?15:34),4);
                }
            }
            break;
        case 9:
            if(!Second) // Breaker Ray. Long sweeping fins with a luminous fork.
            {
                const V Tip=At(98,22,-15),Heel=At(48,-3,-4);
                Sail(Root,Tip,Heel);
                Spine(Root,Tip,13);
                Blade(Heel,At(95,7,-12),7,true);
                Wing.Tube(Heel,Root,7,9,P.Shell,6);
            }
            else // Tempest Crown. Horns conduct through a series of air gaps.
            {
                const V Node=At(51,22,6);
                Spine(Root,Node,10);
                for(int H:{-1,1})
                {
                    const V Joint=Node+At(17,13*H,1);
                    Blade(Node,Joint,8,true);
                    const V Bend=Joint+At(-11,10*H,0);
                    Wing.Tube(Joint,Bend,3,2,Gleam,5);
                    Spine(Bend,Bend+At(24,11*H,0),7);
                }
                Wing.Oval(Node+Front*8,V(5,7,7),P.Glow,R::ZeroRotator,7,4);
            }
            break;
        }
    }

    // Raised, segmented iris surround. Its inner edge sits just outside the
    // damageable eye. A dark rim keeps the gold visible against white skies.
    void ApertureMesh(M& Lens,const FPigment& P,float Radius)
    {
        const V X=V::ForwardVector;
        const auto Arc=[](float T){return V(0,FMath::Cos(T),FMath::Sin(T));};
        for(int I=0;I<6;++I)
        {
            const float Angle=UE_PI*I/3;
            const V Out=Arc(Angle);
            const V Base=(X*.27+Out*1.21)*Radius;
            const V Tip=(X*.16+Out*1.85)*Radius;
            Scute(Lens,P,Base,Tip,X,Radius*.23f,Radius*.14f,true);
            Lens.Tube(Base+X*Radius*.16,Tip+X*Radius*.02,
                Radius*.10f,.3f,0xFFFFEB6A,4);
            for(int J=0;J<3;++J)
            {
                const V A=(Arc(Angle-.45f+.30f*J)*1.18+X*.36)*Radius;
                const V B=(Arc(Angle-.15f+.30f*J)*1.18+X*.36)*Radius;
                Lens.Tube(A,B,Radius*.14f,Radius*.14f,P.Hide,6);
                Lens.Tube(A+X*Radius*.12,B+X*Radius*.12,Radius*.08f,Radius*.08f,0xFFFFEB6A,5);
            }
        }
    }

    constexpr float Height[] = {44.f, 105.f, 125.f};
    constexpr float EyeRadius[] = {10.f, 14.f, 15.f};
    const V Focus[] = {V(34,0,6),V(43,0,31),V(36,0,0)};
    constexpr float Cadence[] = {17.f, 7.f, 4.f};
}

void FVMCreature::Build(USceneComponent* Root, int32 Type, int32 WorldIndex, int32 Variant, bool bBoss, uint8 Breed, int32 Slot, uint8 Family)
{
    using namespace VMCritter;
    for (auto& Part : Limb)
        if (Part.IsValid()) Part->DestroyComponent();
    for(auto& Part:Crest)
    {
        if(Part.IsValid()) Part->DestroyComponent();
        Part.Reset();
    }
    if (Aperture.IsValid()) Aperture->DestroyComponent();
    Aperture.Reset();
    if (Iris.IsValid()) Iris->DestroyComponent();
    if (Body.IsValid()) Body->DestroyComponent();
    if (!Root) return;

    Kind = FMath::Clamp(Type,0,2);
    Species=bBoss?0:Breed;
    WorldIndex = FMath::Clamp(WorldIndex,0,5);
    Variant = FMath::Clamp(Variant,0,17);
    SizeFactor = bBoss ? .80f : 1.f;
    // This motion positions the actual weak spot. Use the same slot on
    // host, guests and replays regardless of local object allocation.
    Phase = FMath::Fmod((Variant+1)*2.3941f + Slot*1.73205f + Kind*.83f + Species*.31f, UE_TWO_PI);
    Stride = Phase;
    Pace = 0;

    M Main, Pupil, Parts[8];
    FPigment P = Palette[WorldIndex];
    if (Variant >= 12) { P.Shell=P.Rim; P.Rim=P.Bone; }
    else if (Variant >= 6) { P.Shell=P.Hide; P.Rim=Palette[WorldIndex].Shell; }
    if (bBoss) { P.Bone=0xFFF5C1; P.Rim=0xE79D39; P.Glow=0xFFFF3515; }
    if(Species)
    {
        P.Rim=VMBeast::Info(Species).Light;
        P.Glow=P.Rim|0xff000000u;
    }
    const auto* Clan=VMFamily::Find(Family);
    Origin=Clan?Family:0;
    if(Clan)
    {
        WorldIndex=INDEX_NONE;
        P={Clan->Hide,Clan->Shell,Clan->Trim,Clan->Bone,0xFF000000u|Clan->Light};
        if(bBoss && VMFamily::Second(*Clan,Kind)) Swap(P.Shell,P.Rim);
        // Retain each specialist's readable markings between destinations.
        else if(Species) P.Rim=VMBeast::Info(Species).Light;
        else if(Variant>=12) P.Shell=P.Rim;
    }
    switch (Kind)
    {
        case 0: Skitter(Main,Parts,Pivots,P,WorldIndex,Variant,bBoss,Species); break;
        case 1: Bulwark(Main,Parts,Pivots,P,WorldIndex,Variant,bBoss,Species); break;
        default: Caster(Main,Parts,Pivots,P,WorldIndex,Variant,bBoss,Species); break;
    }

    M Wings[2];
    V Shoulders[2];
    const double K=Kind==0?.72:Kind==1?1.18:.94;
    if(Clan)
    {
        for(int J=0;J<2;++J)
        {
            const int Side=J*2-1;
            Shoulders[J]=V(-18,(Kind==0?16:Kind==1?31:26)*Side,Kind==0?12:Kind==1?34:27);
            Regalia(Wings[J],P,Family-1,Side,bBoss,bBoss && VMFamily::Second(*Clan,Kind));
            if(bBoss) LeaderMantle(Wings[J],P,Family-1,Side,VMFamily::Second(*Clan,Kind));
            else Main.Append(Wings[J],FTransform(R::ZeroRotator,Shoulders[J],V(K)));
        }
    }
    else if (bBoss) Mantle(Main,P,Kind,Variant%4);
    Eye(Main,Pupil,P,Focus[Kind],EyeRadius[Kind],Kind);
    FVMInk::Finish(Main,Kind==0?.94:1.33);
    Body = Main.Attach(Root);
    if(Clan && bBoss)
    {
        M Lens;
        ApertureMesh(Lens,P,Kind==0?14.f:18.f);
        FVMInk::Finish(Lens,.52);
        Aperture=Lens.Attach(Body.Get(),false);
        Aperture->SetRelativeLocation(Focus[Kind]);
        Aperture->SetVisibility(false);
        for(int J=0;J<2;++J)
        {
            FVMInk::Finish(Wings[J],.86);
            Crest[J]=Wings[J].Attach(Body.Get());
            Crest[J]->SetRelativeLocation(Shoulders[J]);
            Crest[J]->SetRelativeScale3D(V(K*(VMFamily::Second(*Clan,Kind)?1.31:1.16)));
        }
    }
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
    if(Species==VMBeast::Ironhorn) Angles.Pitch-=12*Run+12*Windup;
    if(Species==VMBeast::Kilnback) Angles.Pitch+=14*Windup-7*Hit;
    if(Species==VMBeast::Stinger) Angles.Pitch-=10*Windup;
    if(Species==VMBeast::Glassray) Angles.Roll+=9*Idle*(1-Windup);
    Angles.Pitch += 11*Flinch;
    Angles.Roll += 7*Flinch*FMath::Cos(Phase);
    Body->SetRelativeLocationAndRotation(Center,Angles);

    for(int J=0;J<2;++J)
    {
        if(!Crest[J].IsValid()) continue;
        const float Side=J?1.f:-1.f;
        const float Wave=FMath::Sin(Time*(1.4f+Origin*.09f)+Phase);
        // Unfurl during the tell, snap forward at release, settle with recoil.
        const float Flare=Windup*28.f-Hit*14.f-6.f*Flinch;
        Crest[J]->SetRelativeRotation(R(4.f*Wave-11.f*Windup+13.f*Hit,
            Side*(6.f*Idle+4.f*Hit),Side*(9.f+Wave*5.f+Flare)));
    }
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
            if(Species==VMBeast::Hookjaw) Pose.Yaw=Side*(4*Idle+22*Windup-36*Hit);
            if(Species==VMBeast::Razorwing)
            {
                Pose.Roll=Side*(9*FMath::Sin(Stride*2+Time*4)+26*Windup-24*Hit);
                Pose.Yaw=Side*(4*Idle+15*Windup);
            }
        }
        else if (Kind==1 && I<2)
        {
            Pose.Pitch = 2*Idle-11*Side*Swing+105*Windup+13*Hit+8*Flinch;
            Pose.Yaw = Side*(5*Windup+7*Hit);
            Pose.Roll = -Side*(5+Windup*16);
            if(Species==VMBeast::Borer) Pose.Pitch+=10+4*Side*Idle;
            if(Species==VMBeast::Bellmaw) Pose.Yaw+=Side*33*Windup;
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
            if(Species==VMBeast::Loom) Pose.Roll+=Side*Half*(19*Idle-33*Windup);
            if(Species==VMBeast::Glassray) Pose.Yaw=Side*(5*Idle-13*Windup);
            if(Species==VMBeast::Seedmother) Pose.Yaw=Side*(3*Idle+18*Windup);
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

void FVMCreature::Rupture(float Charge,float Broken,float Time,float Motion)
{
    using namespace VMCritter;
    if(!Aperture.IsValid() || !Iris.IsValid()) return;
    const bool Charging=Charge>0 && Broken<=0;
    Aperture->SetVisibility(Charging);
    if(!Charging && Broken<=0) return;

    const float Power=FMath::Clamp(Charge,0.f,1.f);
    const float Open=Charging?FMath::SmoothStep(0.f,.13f,Power):0.f;
    const float Drop=FMath::SmoothStep(0.f,.30f,Broken);
    const float Weight=FMath::Clamp(Motion,0.f,1.f);
    const float Pulse=FMath::Sin(3.7f*Time+Phase)*Weight;
    const float Recoil=FMath::SmoothStep(.78f,1.f,Broken)*Weight;

    // Only rotate and scale the optical parts around their authored focus.
    // Aim and collision stay identical for the host and every motion setting.
    if(Charging)
    {
        const float Spin=Weight*(18*Open+89*Power*Power+3*Pulse);
        Aperture->SetRelativeRotation(R(0,0,Spin));
        const float Spread=1+.13f*(1-Open)+Pulse*.018f;
        Aperture->SetRelativeScale3D(V(1,Spread,Spread));
    }
    const float Match=(Kind==0?14.f:18.f)/EyeRadius[Kind];
    const float Wide=FMath::Lerp(1.f,Match,Open+.7f*Drop);
    Iris->SetRelativeScale3D(V(1+.08f*Open,Wide,Wide*(1-.44f*Recoil)));
    Iris->SetRelativeRotation(R(0,0,(Kind==2?-36:12)*Open+17*Drop));

    for(int J=0;J<2;++J)
    {
        const int Side=2*J-1;
        if(Crest[J].IsValid())
        {
            // The lifted pose uncovers the glowing optical ring. When it
            // breaks, the entire mantle folds down in a single heavy fall.
            const float Splay=Open*(9+7*Power+2*Pulse);
            const float Sink=Drop*(Kind==0?14:28);
            Crest[J]->SetRelativeRotation(R(6*Open-14*Drop,
                Side*(-10*Open+12*Drop),Side*(9-Splay+Sink-6*Recoil)));
        }
        if(Kind==0)
        {
            // Spread the mandibles and leave the six contact feet planted.
            if(Limb[6+J].IsValid())
                Limb[6+J]->SetRelativeRotation(R(-9*Open-12*Drop,Side*(41*Open+7*Drop),Side*9*Drop));
        }
        else if(Kind==1)
        {
            // Brace the arms wide, then let the gauntlets hang.
            if(Limb[J].IsValid())
                Limb[J]->SetRelativeRotation(R((77+Pulse*3)*Open+8*Drop,
                    Side*(24*Open-6*Drop),-Side*(5+11*Open)));
        }
        else
        {
            for(int I=J;I<4;I+=2)
            {
                const int Half=I<2?1:-1;
                const float Fold=Open*(32+3*Half*Pulse);
                if(Limb[I].IsValid())
                    Limb[I]->SetRelativeRotation(R(Half*Fold-19*Drop,
                        Side*(Fold+15*Drop),Side*Half*(10*Open+17*Drop)));
                if(Limb[I+4].IsValid())
                    Limb[I+4]->SetRelativeRotation(R((22+Half*Pulse*6)*Open-9*Drop,0,-Side*21*Open));
            }
        }
    }
}

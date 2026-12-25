#include "VMAbility.h"
#include "VMGame.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

namespace VMAbility
{
// One dynamic section for the whole spell. A spark, a leaf and the ridge of a
// crystal all use the same three-sided tapered stroke. Reuse its index buffer
// until the marker expires. These meshes are local and have no collision.
struct FAccent
{
    using V=FVector;
    TWeakObjectPtr<UProceduralMeshComponent> Mesh;
    TArray<V> Points,Normals;
    TArray<FColor> Colors;
    V Peak,Forward;
    double R=0,SweepRadians=UE_TWO_PI;
    uint32 Bright=0,Glow=0,Edge=0;
    int32 LastFrame=INDEX_NONE,Uploaded=0;
    bool Full=false;
    static V Up(double Z){return {0,0,Z};}
    static V Ray(double A){return {FMath::Cos(A),FMath::Sin(A),0};}
    static double Unit(double U){return FMath::Clamp(U,0.,1.);}
    static double Out(double U){return 1.-FMath::Square(1.-Unit(U));}
    static double Rise(double U){return FMath::SmoothStep(0.,1.,U);}
    static FColor Ink(uint32 C)
    {
        return FLinearColor::FromSRGBColor(FColor(C>>16,C>>8,C,C>>24)).ToFColor(false);
    }

    void Stroke(V A,V B,double Start,double End,uint32 Tail,uint32 Tip)
    {
        const auto D=(B-A).GetSafeNormal(UE_SMALL_NUMBER,V::UpVector);
        const auto U=(D^(FMath::Abs(D.Z)<.85?V::UpVector:V::ForwardVector)).GetSafeNormal();
        const auto W=(D^U)*.8660254;
        const V Face[]={U,W-U*.5,-W-U*.5};
        const FColor Low=Ink(Tail),High=Ink(Tip);
        for(const auto N:Face)
        {
            Points.Add(A+N*Start);
            Points.Add(B+N*End);
            Normals.Add(N);
            Normals.Add(N);
            Colors.Add(Low);
            Colors.Add(High);
        }
    }
    void Splinter(V Foot,V Tip,double Width)
    {
        const V Joint=FMath::Lerp(Foot,Tip,.34);
        Stroke(Foot,Joint,.2,Width,Edge,Glow);
        Stroke(Joint,Tip,Width,.12,Glow,Bright);
    }
    void Flush(UProceduralMeshComponent* Part)
    {
        if(Uploaded==Points.Num())
        {
            Part->UpdateMeshSection(0,Points,Normals,{},Colors,{});
            return;
        }
        TArray<int32> Indices;
        Indices.Reserve(Points.Num()*4);
        for(int32 I=0;I<Points.Num();I+=6)
        {
            for(int32 N=0;N<3;++N)
            {
                const int32 A=I+2*N,B=I+2*((N+1)%3);
                Indices.Append({A,B+1,B,A,A+1,B+1});
            }
            Indices.Append({I,I+2,I+4,I+1,I+5,I+3});
        }
        Part->CreateMeshSection(0,Points,Indices,Normals,{},Colors,{},false);
        Uploaded=Points.Num();
    }

    // u is normalized marker age. All geometry is expressed relative to the
    // fitted footprint. Peak is the actual airborne impact above that plane.
    void Draw(int32 Id,double U)
    {
        Points.Reset();
        Normals.Reset();
        Colors.Reset();
        const V Right=V::UpVector^Forward;
        const int32 N=Full?12:7;
        const double Wave=Out(U*1.27),Fade=1.-Rise((U-.56)*2.28);
        const double W=(Full?1.:.68)*Fade;
        for(int32 I=0;I<N;++I)
        {
            const bool Sweep=SweepRadians<UE_TWO_PI;
            const double A=Sweep?FMath::Atan2(Forward.Y,Forward.X)+SweepRadians*((I+.5)/N-.5):UE_TWO_PI*I/N;
            const double Stagger=(I*7%13)/13.;
            const double T=Unit((U-.15*Stagger)*1.22);
            const double Open=Out(T),Lift=FMath::Sin(T*UE_PI);
            const V D=Ray(A),Side=V::UpVector^D;
            const double Size=.75+.48*Stagger;
            switch(Id)
            {
            case 22: // Glacier. Frost races outward and fractures into a fan.
            {
                const V Base=D*(R*(.3+.47*Open))+Up(6);
                const V Tip=Base+D*(39*Lift)+Up(162*Size*Lift);
                Stroke(Peak*(1-Open)+D*(.16*R*Open)+Up(6),Base,1.9*W,5.2*W,Edge,Bright);
                Splinter(Base,Tip,17*W);
                for(int S:{-1,1}) Splinter(FMath::Lerp(Base,Tip,.37),
                    Tip+Side*(47*Lift*S)-Up(35*Lift),8*W);
                break;
            }
            case 23: // Singularity. Two tipped orbital planes contract to the core.
            {
                const V Core=Peak+Up(54*Lift);
                const double Range=R*(.73-.65*Open)+12;
                for(int Sign:{-1,1})
                {
                    auto Orbit=[&](double Angle)
                    {
                        return Core+Forward*(Range*FMath::Cos(Angle))
                            +(Right*.69+Up(.40*Sign))*(Range*FMath::Sin(Angle));
                    };
                    const double Angle=A+Sign*T*2.3;
                    const V P=Orbit(Angle);
                    Stroke(P,Orbit(Angle+5./N),6*W,1.6*W,Bright,Glow);
                    Stroke(P,FMath::Lerp(P,Core,.42),2.4*W,.1,Glow,Edge);
                }
                break;
            }
            case 24: // Thunder lance. A staggered vertical strike with short forks.
            {
                const double H=425*Size*(1.-Open*.55);
                V Prev=Peak;
                for(int J=1;J<=5;++J)
                {
                    const double F=J*.2;
                    const double Twist=FMath::Sin(J*8.+I*5.+U*43);
                    const V Tip=Peak+Up(F*H)+D*((R*.14+33*Twist)*F)+Side*(17*Twist);
                    Stroke(Prev,Tip,3.2*W,2.3*W,J%2?Bright:Glow,Glow);
                    if(J==2) Stroke(Tip,Tip+D*(R*.52)+Up(42*Twist-56),3*W,.1,Glow,Edge);
                    Prev=Tip;
                }
                break;
            }
            case 25: // Solar eruption. Arcing jets of plasma fold onto the floor.
            {
                auto At=[&](double X)
                {
                    return Peak*(1-X)+D*(R*(.39+.43*Stagger)*X)+Up(6+208*Size*FMath::Sin(UE_PI*X));
                };
                V Prev=At(FMath::Max(0.,Open-.5));
                for(int J=1;J<=4;++J)
                {
                    const V Tip=At(FMath::Max(0.,Open-(4-J)*.125));
                    Stroke(Prev,Tip,J*3.3*W,(J+1)*3.3*W,J<3?Edge:Glow,J==4?Bright:Glow);
                    Prev=Tip;
                }
                Splinter(Prev,Prev+Up(74*Lift)+D*36,10*W);
                break;
            }
            case 0: // Shatter. Drag, gravity and tumbling chips.
            {
                const V V0=D*(R*(.42+.44*Stagger));
                auto At=[&](double S){return Peak+V0*Out(S)+Up(S*(355*Size-486*S));};
                const V End=At(T);
                Stroke(At(Unit(T-.112)),End,.25,5*W,Edge,Glow);
                const V Axis=Side*FMath::Cos(10*T+A)+Up(FMath::Sin(10*T+A));
                Splinter(End-Axis*11,End+Axis*14,6*W);
                break;
            }
            case 1: // Arc. A crawling fork with a short side branch.
            case 14: // Sentinel. An expanding, electrified wavefront.
            {
                V Prev=Id==1?Peak:D*(R*(.37+.54*Wave))+Up(52*Lift+12);
                for(int J=1;J<=6;++J)
                {
                    const double F=J/6.,K=FMath::Sin(21*U+J*7.3+I*13.2);
                    const double Zig=K*FMath::Sin(UE_PI*F);
                    const V Tip=Id==1?Peak*(1-F)+D*(F*R*(.32+.52*Size)*Wave)
                        +Side*(45*Zig)+Up(8+Lift*(22.+57*F)+Zig*17)
                        :Ray(A+F*UE_TWO_PI/N)*(R*(.37+.54*Wave)+38*Zig)+Up(52*Lift+45*Zig+12);
                    Stroke(Prev,Tip,3.7*W,2.2*W,Glow,J%2?Bright:Edge);
                    if(J==3) Stroke(Tip,Tip+D*(48+K*14)+Up(65*Lift),3.1*W,.1,Glow,Bright);
                    Prev=Tip;
                }
                break;
            }
            case 2: // Ember. A crown of folding flame.
            case 11: // Pyre. Low hooks of fire sweep out from the caster.
            {
                const double Reach=Id==2?.22+.13*Stagger:.26+.64*Open;
                const V Start=D*(R*Reach)+Up(10)+(Id==2?Peak*.49:V::ZeroVector);
                const double H=(Id==2?202.:128.)*Size*Lift;
                const V Mid=Start+Side*(28*Lift)+Up(.47*H);
                const V Tip=Start+Up(H)+D*((Id==2?-38.:62.)*Lift)-Side*(22*Lift);
                Stroke(Start,Mid,17*W,13*W,Edge,Glow);
                Stroke(Mid,Tip,13*W,.2,Glow,Bright);
                Splinter(Tip+Up(17+36*Open),Tip+Up(35+36*Open)+Side*11,4*W);
                break;
            }
            case 3: // Prism. Crystals erupt at different rates then sink.
            case 15: // Rime. Hail lands in a succession of fans.
            case 20: // Relay. A racing frost line leaves needles behind.
            {
                const double Height=(Id==15?190.:137.)*Size;
                const V Base=D*(R*(Id==20?.29+.57*Wave:.18+.63*Stagger))+Up(6);
                const V Axis=(D*(Id==3?.33:.57)+V::UpVector).GetSafeNormal();
                if(Id==15)
                {
                    const double Fall=Unit(T*1.8);
                    const V Drop=Base+Axis*(Height*2.1*(1-Fall*Fall));
                    Splinter(Drop,Drop+Axis*(79*(1-Fall)),11*W*(1-Fall));
                }
                const double Spike=Rise((T-(Id==15?.48:.03))*5)*Fade;
                Splinter(Base,Base+Axis*(Height*Spike),22*Size*W*Spike);
                Splinter(Base,Base+(Axis+Side*.62)*(Height*.64*Spike),11*W*Spike);
                break;
            }
            case 4: // Venom. A budding corolla folds outward.
            case 18: // Warden. Creeping vines and airborne seed pods.
            {
                const bool Heal=R==0;
                const double Spread=Heal?93.:R*(Id==4?.26:.71);
                const V Root=D*(Spread*(Id==4?.25:.34))+Up(8);
                const V Bud=D*(Spread*Open)+Side*(48*Lift)+Up((Heal?142.:78.)*Lift);
                const V Mid=FMath::Lerp(Root,Bud,.45)+Up(23*Lift)-Side*18;
                Stroke(Root,Mid,5*W,7*W,Edge,Glow);
                Stroke(Mid,Bud,7*W,3*W,Glow,Bright);
                for(int S:{-1,1})
                    Splinter(Bud,Bud+(Side*(S*33)+D*43+Up(57*Size))*Lift,11*W);
                const V Seed=Bud+Up(16+78*T);
                Splinter(Seed,Seed+Up(18*Size),8*W);
                break;
            }
            case 5: // Gravity. A helical collapse about the contact point.
            case 16: // Vesper. Two wings fold toward the caster.
            {
                const double Range=R*(Sweep?.13+.81*Open:.94-.81*Open);
                const V Center=Id==5?Peak+Up(72*Lift):Up(36);
                const double Angle=A+(Sweep?0.:T*2);
                const V Tip=Center+Ray(Angle)*Range;
                if(Id==5)
                {
                    V Prev=Tip;
                    for(int J=1;J<=4;++J)
                    {
                        const V P=Center+Ray(A+T*2-J*.147)*(Range+J*19)+Up(J*11*Lift);
                        Stroke(Prev,P,(6-J)*W,(5-J)*W,J==1?Bright:Glow,Edge);
                        Prev=P;
                    }
                }
                else for(int S:{-1,1})
                {
                    const V Wing=Tip+Ray(Angle+S*.63)*(74*Lift)+Up((14+38*Lift)*Size);
                    Stroke(Tip,Wing,8*W,2*W,Glow,Bright);
                    Stroke(Wing,Wing+D*39-Up(18),6*W,.2,Glow,Edge);
                }
                break;
            }
            case 6: // Rift anchor. Suspended spokes pinch shut from both poles.
            case 12: // Catalyst. Three revolving vertical portal blades.
            {
                if(Id==12 && I>=3) break;
                const V Core=Peak+Up(50*Lift);
                const V Across=Ray((Id==12?UE_TWO_PI*I/3:A)+U*2.8);
                if(Id==12)
                {
                    V Prev=Core+Up(-119*Lift);
                    for(int J=1;J<=10;++J)
                    {
                        const double Arc=J*UE_PI/10;
                        const V P=Core+Across*(133*Lift*FMath::Sin(Arc))-Up(119*Lift*FMath::Cos(Arc));
                        Stroke(Prev,P,J*W,(11-J)*W,J<5?Glow:Edge,Bright);
                        Prev=P;
                    }
                }
                else
                {
                    const V Hub=Core+Across*(35+157*Lift);
                    for(int S:{-1,1}) Splinter(Hub,Core+Up(S*132*Lift),7*W);
                }
                break;
            }
            case 7: // Aegis glyph. Shield crests rise beside each pilot.
            case 9: // Mender. Two intertwined strands carry a wave of bubbles.
            {
                if(Id==7)
                {
                    const V Mid=Ray(A+.43*U)*(99+21*Lift)+Up(35+143*T*Size);
                    for(int S:{-1,1})
                    {
                        const V Rim=Mid+Side*(13*S);
                        Stroke(Mid-Up(17),Rim-Up(4),1.9*W,3.7*W,Edge,Glow);
                        Stroke(Rim-Up(4),Rim+Up(10),3.7*W,3.4*W,Glow,Bright);
                        Stroke(Rim+Up(10),Mid+Up(15),3.4*W,2.2*W,Bright,Glow);
                    }
                    Splinter(Mid-Up(8),Mid+Up(10),4*W);
                }
                else
                {
                    for(int S:{-1,1})
                    {
                        const double Turn=U*4.72+A*.5+(S<0?UE_PI:0);
                        const V Start=Ray(Turn)*(118-28*Open)+Up(18+I*135./N+52*U);
                        const V End=Ray(Turn+.19)*(118-28*Open)+Up(18+(I+1)*135./N+52*U);
                        Stroke(Start,End,3.7*W,2.1*W,Glow,Bright);
                        Splinter(Start+D*16,Start+D*16+Up(13*Size),7*W);
                    }
                }
                break;
            }
            case 8: // Vanguard. Ridges of earth kicked up behind a kinetic ram.
            {
                const V Tip=D*(R*(.16+.79*Wave))+Up(22+19*Lift);
                for(int S:{-1,1})
                {
                    const V Shoulder=Tip+Side*(S*72)-D*71+Up(35*Lift);
                    Stroke(Shoulder,Tip,1.1*W,9*W,Glow,Bright);
                    Splinter(Shoulder-D*64,Shoulder+Up(77*Lift*Size),12*W);
                }
                break;
            }
            case 10: // Strider. Parallel slipstreams along the direction of travel.
            case 19: // Harrier. Two feathered rails converge on the sight line.
            {
                const double Sign=I%2?1.:-1.;
                const double Lane=Sign*(Id==10?87+I*7:126-42*Wave);
                const double Fly=Id==10?357*T:197+I*9;
                const V Start=Forward*Fly+Right*Lane+Up(24+I*8);
                const V Tip=Start+Forward*(Id==10?117*Size:43)-Right*(Id==10?0.:Sign*26);
                Stroke(Start,Tip,.23,5*W,Edge,Glow);
                Stroke(Tip,Tip+Forward*23,4*W,.1,Bright,Glow);
                break;
            }
            case 13: // Aegis. Scales turn into place along a curved barrier.
            case 21: // Bastion. A blunt perimeter slam and stone ramparts.
            {
                const bool Guard=Id==13;
                const double Wall=R>0?R*(.25+.68*Wave):Guard?128:102;
                const V Base=Ray(A+(Guard?.39*U:0.))*Wall+Up(8);
                const double Width=Wall*(Guard?.19:.11);
                // Keep a window in front of the caster for aiming through the field.
                const double Window=Guard?1.-.62*Rise(((D|Forward)-.48)*2.):1.;
                const double H=(Guard?156.:115.)*Window*(.86+.14*Size)*Rise(T*4.1)*Fade;
                for(int S:{-1,1})
                {
                    const V Wing=Base+Side*(Width*S);
                    const V Top=Wing+Up(H*.78)-D*(Guard?24:0);
                    Stroke(Base,Wing+Up(H*.25),4*W,3*W,Edge,Glow);
                    Stroke(Wing+Up(H*.25),Top,3*W,5*W,Glow,Bright);
                    Stroke(Top,Base+Up(H)-D*(Guard?35:0),4*W,3*W,Bright,Glow);
                    if(!Guard) Splinter(Wing,Top+Up(31*Lift),18*W);
                }
                break;
            }
            case 17: // Vector. A travelling crescent with a split leading edge.
            {
                const double Slice=(-.59+1.18*I/N)*UE_PI+(Wave-.67)*.88;
                auto Blade=[&](double Angle,double Range)
                {
                    return (Forward*FMath::Cos(Angle)+Right*FMath::Sin(Angle))*Range
                        +Up(74.-46*FMath::Sin(Angle)+53*(1-Open));
                };
                const double Length=R*(.48+.43*Open);
                const V Start=Blade(Slice,Length),End=Blade(Slice+1.18*UE_PI/N,Length);
                Stroke(Start,End,6*W,10*W,Glow,Bright);
                Stroke(Blade(Slice-.13,Length*.64),End,1*W,5*W,Edge,Glow);
                break;
            }
            }
        }
    }
};

#if !UE_BUILD_SHIPPING
bool ValidateAccents()
{
    FAccent Art;
    Art.Forward=FVector::ForwardVector;
    Art.Peak=FVector(0,0,80);
    for(int32 Id=0;Id<Count;++Id)
    for(bool Full:{false,true})
    for(double Radius:{0.,525.})
    {
        Art.Full=Full;
        Art.R=Radius;
        Art.Draw(Id,.21);
        const auto First=Art.Points;
        if(First.IsEmpty() || First.Num()>720 || First.Num()%6) return false;
        Art.Draw(Id,.65);
        if(First==Art.Points || First.Num()!=Art.Points.Num() ||
           Art.Normals.Num()!=First.Num() || Art.Colors.Num()!=First.Num()) return false;
        for(int32 I=0;I<First.Num();++I)
            if(First[I].ContainsNaN() || Art.Points[I].ContainsNaN() || Art.Normals[I].ContainsNaN()) return false;
    }
    return true;
}
#endif

void AdvanceAccent(FMarker& Marker,float Motion)
{
    auto* Art=Marker.Accent.Get();
    if(!Art || !Art->Mesh.IsValid()) return;
    // Never rebuild the fixed topology each tick. Remote effects sample at
    // 30 Hz. The zero-motion option freezes at a readable key pose.
    const int32 Frame=Motion>0?int32(Marker.Age*(Art->Full?60:30)):0;
    if(Art->LastFrame==Frame) return;
    Art->LastFrame=Frame;
    Art->Draw(Marker.Id,FMath::Lerp(.38,double(Marker.Age/Marker.Life),double(FMath::Clamp(Motion,0.f,1.f))));
    Art->Flush(Art->Mesh.Get());
}

void StartAccent(FMarker& Marker,FVector Forward,FVector Peak,float Radius,float Motion,double SweepDegrees)
{
    if(!FApp::CanEverRender() || !Marker.Actor.IsValid()) return;
    auto* Actor=Marker.Actor.Get();
    auto* Mesh=NewObject<UProceduralMeshComponent>(Actor);
    Mesh->SetupAttachment(Actor->GetRootComponent());
    // Marker animation can turn or squash its perimeter. Keep this layer in
    // its own world axes so electric arcs and flying fragments stay on course.
    Mesh->SetAbsolute(false,true,true);
    Mesh->SetCanEverAffectNavigation(false);
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Mesh->SetGenerateOverlapEvents(false);
    Mesh->SetCastShadow(false);
    Mesh->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Surface/M_Composite.M_Composite")));
    Mesh->RegisterComponent();
    Marker.Accent=MakeShared<FAccent>();
    auto& Art=*Marker.Accent;
    Art.Mesh=Mesh;
    Art.Peak=Peak;
    Art.R=Radius;
    Art.Forward=Forward;
    Art.SweepRadians=SweepDegrees<360.?FMath::DegreesToRadians(SweepDegrees):UE_TWO_PI;
    Art.Full=Marker.Local && Motion>.5f;
    const uint32 Tint=Color(Marker.Id);
    Art.Bright=Art.Full?0xDFE2FEFFu:0x72D7FFFFu;
    Art.Glow=Tint|(Art.Full?0xB4000000u:0x65000000u);
    Art.Edge=((Tint>>1)&0x7F7F7Fu)|0x26000000u;
    AdvanceAccent(Marker,Motion);
}
}

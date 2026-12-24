#include "VMGame.h"
#include "VMControls.h"
#include "VMReportPanel.h"
#include "VMArena.h"
#include "VMObjective.h"
#include "VMVisit.h"
#include "VMCacheLayout.h"
#include "VMRelic.h"
#include "VMReward.h"
#include "VMFabricator.h"
#include "VMConversionPanel.h"
#include "VMSurge.h"
#include "VMPairPanel.h"
#include "VMReactionPanel.h"
#include "VMFollowPanel.h"
#include "VMCrownPanel.h"
#include "VMRange.h"
#include "VMWeaponTraitPanel.h"
#include "VMCorePanel.h"
#include "VMBladePanel.h"
#include "VMHitPanel.h"
#include "VMBuild.h"
#include "VMBuildPanel.h"
#include "VMEchoPanel.h"
#include "VMJunctionPanel.h"
#include "VMRejoin.h"
#include "VMTalents.h"
#include "VMSpeciesArt.h"
#include "VMSquadView.h"
#include "VMArchive.h"
#include "VMFinds.h"
#include "VMRouteChart.h"
#include "VMLobbyPanel.h"
#include "VMNav.h"
#include "VMBeast.h"
#include "VMArmory.h"
#include "VMGuide.h"
#include "VMMelee.h"
#include "VMDash.h"
#include "VMPressure.h"
#include "VMTactics.h"
#include "VMTraits.h"
#include "Engine/Canvas.h"
#include "Engine/World.h"
#include "CanvasItem.h"
#include "Styling/CoreStyle.h"
#include "Engine/Engine.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/GameUserSettings.h"

namespace
{
struct FOperatorCard { const TCHAR* Species; const TCHAR* Action; };
constexpr FOperatorCard Cards[]={
    {TEXT("Rhino"),TEXT("Blast enemies back and interrupt attacks. Bosses hold their ground.")},
    {TEXT("Axolotl"),TEXT("Restore 76 HP to the squad and revive downed allies with 3s of guard.")},
    {TEXT("Jackal"),TEXT("Refill ammo, stamina and ordnance. Gain overdrive for 7s.")},
    {TEXT("Fire drake"),TEXT("Ignite nearby enemies, refill stamina and gain overdrive for 5s.")},
    {TEXT("Cephalopod"),TEXT("Aim a rift. Each enemy hit cuts 1.5s off ordnance cooldown, up to 6s.")},
    {TEXT("Tortoise"),TEXT("Protect every standing squad member from damage for 6s.")},
    {TEXT("Automaton"),TEXT("Arc lightning through up to four targets. Each jump loses power.")},
    {TEXT("Snowy owl"),TEXT("Aim an ice storm that damages and slows targets for 2.8s.")},
    {TEXT("Bat"),TEXT("Drag nearby enemies into reach and gain 1.8s of guard.")},
    {TEXT("Mantis"),TEXT("Strike ahead with a shock melee attack and gain 4s of overdrive.")},
    {TEXT("Grove spirit"),TEXT("Heal the standing squad for 44 HP. Poison nearby enemies.")},
    {TEXT("Falcon"),TEXT("Refill your magazine. For 8s, aimed shots pierce. Excludes launchers.")},
    {TEXT("Arctic hare"),TEXT("Freeze nearby enemies for 2.25s. Bosses thaw faster.")},
    {TEXT("Stone golem"),TEXT("Crush nearby enemies with a shockwave and guard the squad for 3s.")}
};
static_assert(UE_ARRAY_COUNT(Cards)==UE_ARRAY_COUNT(VM::Ops));
static_assert(UE_ARRAY_COUNT(Cards)==UE_ARRAY_COUNT(VMSpecies::Palette));

// Keep the sight clear. Overlapping shots from a single direction share
// one crescent and brighten as the nearest impact approaches.
struct FAttackArcs
{
    struct FArc { FVector2D Dir; float Progress; };
    TArray<FArc,TInlineAllocator<4>> Arcs;
    void Add(FVector2D Dir,float Progress)
    {
        if(Dir.IsNearlyZero()) return;
        int Faintest=0;
        for(int I=0;I<Arcs.Num();++I)
        {
            auto& Arc=Arcs[I];
            if((Arc.Dir|Dir)>.87)
            {
                if(Arc.Progress<Progress) Arc=FArc{Dir,Progress};
                return;
            }
            if(Arcs[Faintest].Progress>Arc.Progress) Faintest=I;
        }
        if(Arcs.Num()<4) Arcs.Add(FArc{Dir,Progress});
        else if(Arcs[Faintest].Progress<Progress) Arcs[Faintest]=FArc{Dir,Progress};
    }

    template<class FLine>
    void Draw(float X,float Y,bool Contrast,FLine&& Line) const
    {
        for(const FArc& Arc:Arcs)
        {
            const FVector2D Side(-Arc.Dir.Y,Arc.Dir.X);
            const float Alpha=.62f+.38f*Arc.Progress;
            const float Width=(Contrast?6.f:4.f)+2*Arc.Progress;
            auto At=[&](int I)
            {
                const float A=.045f*I;
                return FVector2D(X,Y)+(Arc.Dir*FMath::Cos(A)+Side*FMath::Sin(A))*100.;
            };
            auto A=At(-6);
            for(int I=-5;I<=6;++I)
            {
                const auto B=At(I);
                const float Fade=1.f-FMath::Abs(I-.5f)/6.5f;
                const float Thickness=Width*Fade;
                Line(A.X,A.Y,B.X,B.Y,0xFF160D,Thickness+13,.25f*Fade*Alpha);
                Line(A.X,A.Y,B.X,B.Y,0x540505,Thickness+3,.7f*Fade);
                Line(A.X,A.Y,B.X,B.Y,0xFF3025,Thickness+1,Alpha);
                A=B;
            }
            const auto Tip=At(0)+Arc.Dir*8.;
            for(int Sign:{-1,1})
            {
                const auto Base=At(Sign*2);
                Line(Base.X,Base.Y,Tip.X,Tip.Y,Contrast?0xFFDDD5:0xFF5647,3.f,Alpha);
            }
        }
    }
};
}

void AVMHUD::DrawHUD()
{
    Super::DrawHUD();
    using namespace VM;
    auto* PC=GetOwningPlayerController();
    auto* P=PC?Cast<AVMPilot>(PC->GetPawn()):nullptr;
    if(!P || !P->State || !Canvas || P->State->Seen<0) return;
    auto* S=P->State.Get();
    const auto R=P->ViewRun(); const auto& K=P->Kit;
    if(S->Seen!=R.Serial) return;
    const bool BaseNow=R.Stage==Base;
    const bool Tour=VMObjective::Tour(S);
    const bool ComboTour=VMPair::Practice(*S);
    const bool ReactionTour=VMReaction::Practice(*S);
    const bool ClassTour=VMFollow::Practice(*S);
    const bool HuntTour=VMCrown::Practice(*S);
    const bool CoreRange=VMCore::Practice(*S);
    const bool BladeRange=VMBlade::Practice(*S);
    const bool Ship=R.Stage==Gate && R.Leg==12;
    const bool CanPush=Ship && !Tour && R.World>=0 && R.World<5 && R.World<R.Furthest;
    float U=FMath::Min(Canvas->SizeX/1440.f,Canvas->SizeY/810.f);
    if(U<.05f) return;
    const bool Playing=P->Screen==None && R.Stage<Lost;
    const bool PadInput=P->PadActive;
    const bool Contrast=P->HighContrast;
    // Preserve authored menu hit boxes. In the field, scale coordinates and
    // projection together so a ring always lines up with its actual target.
    if(Playing) U*=P->HudScale;
    float W=Canvas->SizeX/U,H=Canvas->SizeY/U,X=W/2,Y=H/2;
    auto Color=[](uint32 C,float A=1){
        FLinearColor Out=FLinearColor::FromSRGBColor(FColor(uint8(C>>16),uint8(C>>8),uint8(C),255));
        Out.A=A;
        return Out;
    };
    auto Rect=[&](float L,float T,float B,float D,uint32 C,float A=1){
        if(Contrast && C==Ink && A>=.7f) {C=0;A=1;}
        DrawRect(Color(C,A),L*U,T*U,B*U,D*U);
    };
    auto Line=[&](float A,float B,float C,float D,uint32 Tint,float Thickness=2,float Opacity=1){
        DrawLine(A*U,B*U,C*U,D*U,Color(Tint,Opacity),Thickness*U);
    };
    auto Diamond=[&](float A,float B,float D,uint32 C){
        Line(A,B-D,A+D,B,C); Line(A+D,B,A,B+D,C);
        Line(A,B+D,A-D,B,C); Line(A-D,B,A,B-D,C);
    };
    // Rasterize glyphs at the display size. Upscaling the canvas font makes
    // large headings and the ammo counter blurry at high resolutions.
    struct FLabelItem final : FCanvasTextStringViewItem
    {
        using FCanvasTextStringViewItem::FCanvasTextStringViewItem;
        float Width() const {return float(GetTextSize(1.f).X);}
    };
    auto Label=[&](const FString& Text,float L,float T,float Size,uint32 C=Paper,float Align=0,float MaxWidth=0,float Opacity=1,bool Outline=false){
        if(Text.IsEmpty()) return;
        if(!Playing && Size<=23) Size*=P->HudScale;
        if(Contrast && (C==Muted || C==0x8695A4 || C==0x768999 || C==0xC9D9E5)) C=Paper;
        auto Face=FCoreStyle::GetDefaultFontStyle(Size>=22?TEXT("Bold"):TEXT("Regular"),FMath::Max(7,FMath::RoundToInt(Size*U*.625f)));
        if(Outline)
        {
            Face.OutlineSettings.OutlineSize=FMath::Max(1,FMath::RoundToInt(U*1.55f));
            Face.OutlineSettings.OutlineColor=Color(0x020713,Opacity);
        }
        // The canvas still asks UFont for cache and blend mode when Slate
        // supplies a composite typeface. Keep the runtime UFont on the item.
        UFont* Font=GEngine->GetLargeFont();
        if(!Font) return;
        FLabelItem Item(FVector2D::ZeroVector,FStringView(Text),Font,Color(C,Opacity));
        Item.SlateFontInfo=Face;
        float A=Item.Width();
        if(MaxWidth>0 && A>MaxWidth*U){Item.Scale=FVector2D(MaxWidth*U/A); A=MaxWidth*U;}
        Item.Position=FVector2D(FMath::RoundToFloat(L*U-Align*A),FMath::RoundToFloat(T*U));
        Item.EnableShadow(Color(0x020713,Opacity*(Contrast?1.f:.7f)),FVector2D(0,FMath::Max(1.f,U)));
        Canvas->DrawItem(Item);
    };
    auto Bar=[&](float A,float B,float Length,float Frac,uint32 C,float Depth=6){
        Rect(A,B,Length,Depth,0x233245,.9f);
        Rect(A,B,Length*FMath::Clamp(Frac,0.f,1.f),Depth,C);
    };
    auto Mark=[&](float A,float B,float F){
        for(int I:{-1,1})
        {
            Line(A+I*19*F,B-13*F,A,B+15*F,Ice,5*F);
            Line(A+I*10*F,B-14*F,A,B+1*F,Paper,3*F);
        }
    };
    if(S->RoomMesh && Playing && R.World>=0 && R.World<6 && R.Stage==Fight)
    {
        Rect(0,0,W,H,Ink);
        Mark(X,Y-62,1.15f);
        Label(FString(Worlds[R.World]).ToUpper(),X,Y-17,32,Paper,.5f);
        Label(FString::Printf(TEXT("Arriving   /   %02d"),R.Depth()),X,Y+36,19,Ice,.5f);
        return;
    }
    auto Point=[&](FVector V,FVector2D& Q){
        if(!PC->ProjectWorldLocationToScreen(V,Q,true)) return false;
        Q/=U;
        return true;
    };
    auto N=[](int I){return FString::FromInt(I);};
    const auto& Op=Ops[K.Op];
    const int Focus=P->Focus();
    if(P->Harm>0)
    {
        for(int I=0;I<26;I++)
        {
            float A=.38f*P->Harm*(1-I/26.f);
            Rect(I*5,0,5,H,Red,A);
            Rect(W-(I+1)*5,0,5,H,Red,A);
        }
    }
    if(R.Stage>=Lost)
    {
        VMReportPanel::Draw(*P,R,Tour,X,Y,Rect,Line,Label,Mark);
        return;
    }
    float NoticeTop=P->Screen?H-90:H-175;
    if(P->Screen==None)
    {
        const float Fade=P->Aim;
        FAttackArcs Incoming;
        const bool Mission=R.Stage==Fight && R.Hold();
        const bool VaultHere=R.Stage==Gate && VMEcho::Site(R);
        const bool JunctionHere=VMJunction::Site(R);
        const bool ChargedBoss=VMJunction::Boss(R);
        const bool GridVisible=ChargedBoss && R.GridTime>0 &&
            (R.Junction==VMJunction::Shelter || R.GridTime<=VMJunction::Warning);
        const uint32 GridTint=VMJunctionPanel::Tint(R.Junction);
        const FVector JunctionPos=JunctionHere?VMJunction::Location(*S):FVector::ZeroVector;
        const bool Large=P->ActionHeld(PC,MapKey);
        const bool CanParry=!Large && K.HP>0 && R.Stage==Fight && P->Revive<=0 &&
            (PadInput?P->PadBinds:P->Binds)[MeleeKey].IsValid() && VMBlade::Incoming(*P);
        // Leave the timed follow-up visible while the shot can still be repeated.
        const float ParryX=X+(K.Conversion==VMConversion::Delay && P->PrimeTime>0?158.f:0.f);
        const bool BladeFeedback=!Large && K.HP>0 && VMBladePanel::Visible(*P);
        TArray<FVector2D,TInlineAllocator<5>> Labels;
        if(CanParry) Labels.Add(FVector2D(ParryX,Y+47));
        constexpr uint32 VaultColor=0xD6A6FF;
        auto Nodes=Mission?VMObjective::Nodes(S):TArray<VMObjective::FNode>();
        if(Mission && R.World==2)
        {
            const bool Escort=!Nodes.ContainsByPredicate([](const auto& N){return N.Id<2 && N.Active;});
            for(auto& Node:Nodes) Node.Active&=VMObjective::Relevant(P,Node,Escort);
        }
        if(R.Stage==Fight)
        {
            if(!Large && K.HP>0)
                VMConversionPanel::Guidance(*P,W,H,Point,Rect,Label,Line,Diamond);
            // Keep markers above the actual interactable so the sight never
            // covers a target with its own name. Stack off-screen directions.
            const bool CrownVisible=!Large && Fade<.45f && VMCrown::Active(*S)>=0;
            const bool FollowVisible=!Large && K.HP>0 && (VMFollow::Remaining(*P)>0 ||
                (P->FollowRoom==R.Serial && P->FollowFlash>GetWorld()->GetTimeSeconds()));
            int Left=0,Right=0;
            for(const auto& Node:Nodes)
            {
                if(!Node.Active || Node.Complete) continue;
                const float Range=FVector::Dist2D(P->GetActorLocation(),Node.Pos);
                const bool Target=R.World==1 || R.World==3 || R.World==5;
                if(!Target && Range<Node.Radius) continue;
                const FVector Anchor=Target?VMObjective::Center(R,Node):Node.Pos+FVector(0,0,135);
                FVector2D Q;
                const bool Ahead=Point(Anchor,Q);
                const bool Across=Ahead && Q.X>84 && Q.X<W-84;
                const bool Here=Across && Q.Y>70 && Q.Y<H-60;
                const FString Caption=FString::Printf(TEXT("%s   %dm"),*Node.Label,FMath::RoundToInt(Range/100.f));
                const uint32 Tint=Node.Tint;
                if(Here)
                {
                    // A distant marker should never identify the dish a pilot
                    // is about to shoot as a different, much farther target.
                    if(Node.Halo>0 && Range>650 && Nodes.ContainsByPredicate([&](const auto& Near){
                        FVector2D Face;
                        return Near.Active && FVector::Dist2D(P->GetActorLocation(),Near.Pos)<650 &&
                            Point(VMObjective::Center(R,Near),Face) && FMath::Abs(Face.X-Q.X)<185 && FMath::Abs(Face.Y-Q.Y)<200;
                    })) continue;
                    if(Fade>.7f && FVector2D::Distance(Q,FVector2D(X,Y))<125) continue;
                    float B=float(Q.Y)-57;
                    // Clear the model itself when close enough to interact.
                    FVector2D Above;
                    const float Height=Target?Node.Radius+32:R.World==4?215:86;
                    if(Point(Anchor+FVector(0,0,Height),Above))
                        B=FMath::Min(B,float(Above.Y)-39);
                    if(FMath::Abs(Q.X-X)<100 && B<Y+30) B=FMath::Min(B,Y-74);
                    // Avoid obscuring a second label when two targets align.
                    for(int Try=0;Try<Labels.Num();++Try)
                    {
                        if(!Labels.ContainsByPredicate([&](const FVector2D& Used){
                            return FMath::Abs(Used.X-Q.X)<150 && FMath::Abs(Used.Y-B)<38;
                        })) break;
                        B-=39;
                    }
                    B=FMath::Max(10.f,B);
                    if(Q.X<530) B=FMath::Max(B,JunctionHere && Fade<.45f?(K.EchoTrial>=0?282.f:240.f):K.EchoTrial>=0?240.f:198.f);
                    if(Q.X>W-328 && B<316) B=316;
                    if(CrownVisible && Q.X>W-397 && B>275 && B<411) Q.X=W-400;
                    if(FollowVisible && Q.X>W-418 && B>H-325 && B<H-207)
                        Q.X=W-420;
                    Labels.Add(FVector2D(Q.X,B));
                    Rect(Q.X-73,B,146,23,Ink,.86f);
                    Label(Caption,Q.X,B+1,16,Tint,.5f,136);
                    const float Tail=B<Q.Y?B+26:B-3;
                    const int Dir=B<Q.Y?1:-1;
                    for(int Sign:{-1,1})
                    {
                        Line(Q.X+Sign*9,Tail,Q.X,Tail+Dir*7,Ink,5);
                        Line(Q.X+Sign*9,Tail,Q.X,Tail+Dir*7,Tint,2.5f);
                    }
                }
                else if(Across)
                {
                    float A=FMath::Clamp(float(Q.X),X-225,X+225);
                    const int Sign=Q.Y<Y?-1:1;
                    if(BladeFeedback && Sign>0 && FMath::Abs(A-X)<194) A=X+(A<X?-194:194);
                    const float B=Sign<0?132:H-46;
                    Rect(A-73,B-12,146,24,Ink,.9f);
                    Label(Caption,A,B-10,16,Tint,.5f,136);
                    for(int Side:{-1,1}) Line(A+Side*7,B+Sign*16,A,B+Sign*24,Tint,3);
                }
                else
                {
                    const bool East=((Anchor-P->Origin())|P->Eye->GetRightVector())>=0;
                    const float B=Y-26+32*(East?Right++:Left++);
                    const float A=East?((CrownVisible && B>295 && B<421) || (FollowVisible && B>H-305 && B<H-205)?W-361:W-37):37;
                    const int Sign=East?1:-1;
                    Rect(East?A-156:A-12,B-13,168,27,Ink,.9f);
                    Label(Caption,A-83*Sign,B-10,16,Tint,.5f,138);
                    for(int Side:{-1,1}) Line(A-Sign*6,B+Side*7,A+Sign*2,B,Tint,3);
                }
            }
            // Draw friendly cues first. Incoming attacks and the sight stay
            // above these even when four fields overlap.
            auto TargetMark=[&](FVector World,int32 Id,float Fuse,float Total)
            {
                FVector2D Q;
                if(!Point(World,Q) || Q.X<55 || Q.X>W-55 || Q.Y<64 || Q.Y>H-78) return;
                const uint32 C=VMAbility::Color(Id);
                const bool Flying=Total>0;
                if(P->Aim>.9f && FVector2D::Distance(Q,FVector2D(X,Y))<60) return;
                const double Span=Flying?12.:21.;
                for(int A:{-1,1})
                {
                    const double Edge=Q.X+Span*A;
                    Line(Edge,Q.Y-6,Edge,Q.Y+6,C,2);
                    Line(Edge,Q.Y+6,Edge-4*A,Q.Y+6,C,2);
                    Line(Edge,Q.Y-6,Edge-4*A,Q.Y-6,C,2);
                }
                if(Flying)
                {
                    const FString State=Id==0 || Id==VMAbility::PowerId(9)?FString::Printf(TEXT("%.1f s"),Fuse):
                        Id==1?TEXT("ARC"):TEXT("ICE");
                    Rect(Q.X-21,Q.Y-41,42,22,Ink,.82);
                    Label(State,Q.X,Q.Y-40,15,C,.5);
                    Bar(Q.X-21,Q.Y-19,42,Fuse/Total,C,2);
                }
            };
            bool Flying=false;
            for(const auto& Shot:S->Thrown)
                if(Shot.Pilot.Get()==P && Shot.Age>=0)
                {
                    TargetMark(Shot.At,VMAbility::PowerId(Shot.Type),FMath::Max(0.f,Shot.Fuse-Shot.Age),Shot.Fuse);
                    Flying=true;
                }
            if(!Flying && P->CueTime>0 && VMAbility::IsPower(P->CueId) && P->CueId!=7)
                TargetMark(P->CuePoint,P->CueId,0,0);
            int32 Inspected=INDEX_NONE;
            double AimScore=.97;
            const FVector Forward=P->Eye->GetForwardVector();
            const FVector Player=P->GetActorLocation(),EyeRight=P->Eye->GetRightVector();
            for(int I=0;I<S->Foes.Num();I++)
            {
                const auto& F=S->Foes[I];
                if(F.HP<=0) continue;
                if(F.CrownCast>0 && F.Crown>=0 && F.Crown<=VMCrown::Rime &&
                   FVector::DistSquared2D(F.CrownPoint,Player)<=FMath::Square(VMCrown::Info(F.Crown).Radius) &&
                   S->Clear(F.CrownPoint+FVector(0,0,14),Player))
                    Incoming.Add(VMNav::Bearing(F.Pos,Player,EyeRight),F.CrownCast);
                if(F.Attack>0)
                {
                    const FVMStrikes Zones=F.Strikes(&S->Level);
                    if(F.Breed==VMBeast::Lifebloom && S->Foes.IsValidIndex(F.AidTarget) && F.Attack<.20f)
                    {
                        const auto& Patient=S->Foes[F.AidTarget];
                        const FVector Anchor=Patient.Pos+FVector(0,0,Patient.Type==0?44:Patient.Type==1?105:125);
                        const FVector Caster=F.Pos+FVector(0,0,125);
                        FVector2D A,B;
                        if(Patient.HP>0 && Patient.Reinforcement==F.AidGeneration && Point(Caster,A) && Point(Anchor,B) &&
                            S->Clear(Caster,Anchor,2) && S->Clear(P->Origin(),Caster))
                        {
                            Line(A.X,A.Y,B.X,B.Y,Ink,5,.7f);
                            Line(A.X,A.Y,B.X,B.Y,Mint,2,.95f);
                            Line(B.X-7,B.Y,B.X+7,B.Y,Mint,4);
                            Line(B.X,B.Y-7,B.X,B.Y+7,Mint,4);
                        }
                    }
                    for(int J=0;J<Zones.Num();J++)
                    {
                        const auto& Zone=Zones[J];
                        if((F.Spent & (1<<J)) || F.Attack>=Zone.At) continue;
                        const float Progress=F.Attack/Zone.At;
                        const bool Danger=K.HP>0 && VMNav::Threatens(*S,F,Zone,Player);
                        if(Danger) Incoming.Add(VMNav::Bearing(F.Source,Player,EyeRight),Progress);
                        if(!VMNav::GroundCue(F)) continue;
                        const FVector Along=(Zone.B-Zone.A).GetSafeNormal2D();
                        const FVector Across=Along.IsNearlyZero()?FVector::RightVector:FVector(-Along.Y,Along.X,0);
                        const uint32 Tone=Danger || Progress>.77f ? Red : Gold;
                        // Two semicircles joined on both sides also cover
                        // long charge lanes and the three-way ground attack.
                        FVector2D Last(0,0);
                        bool Valid=false;
                        auto Segment=[&](FVector V)
                        {
                            FVector2D Q;
                            if(!F.Vaulting() && F.Perch==INDEX_NONE) V.Z=S->Level.Floor(V);
                            const bool On=Point(V+FVector(0,0,5),Q);
                            if(Valid && On && FVector2D::Distance(Q,Last)<610)
                            {
                                const float Stroke=(Contrast?3.f:1.6f)+Progress*2.1f;
                                Line(Last.X,Last.Y,Q.X,Q.Y,Ink,Stroke+2.5f,.76f);
                                Line(Last.X,Last.Y,Q.X,Q.Y,Contrast && Danger?Paper:Tone,Stroke,.97f);
                            }
                            if(On) Last=Q;
                            Valid=On;
                        };
                        for(int Step=0;Step<=16;Step++)
                            Segment(Zone.A+Across.RotateAngleAxis(180.f*Step/16,FVector::UpVector)*Zone.Radius);
                        for(int Step=0;Step<=8;Step++)
                            Segment(FMath::Lerp(Zone.A,Zone.B,Step/8.)-Across*Zone.Radius);
                        for(int Step=0;Step<=16;Step++)
                            Segment(Zone.B-Across.RotateAngleAxis(180.f*Step/16,FVector::UpVector)*Zone.Radius);
                        for(int Step=0;Step<=8;Step++)
                            Segment(FMath::Lerp(Zone.B,Zone.A,Step/8.)+Across*Zone.Radius);
                    }
                }
                const TCHAR* Defense=F.Shield>0 ? TEXT("SHIELD") : F.Type==1 ? TEXT("ARMOR") : TEXT("FLESH");
                const uint32 Tone=F.Shield>0 ? Ice : F.Type==1 ? Gold : Red;
                if(F.Boss)
                {
                    Rect(X-202,24,404,81,Ink,.84f);
                    Label(F.Name(R.World),X-189,31,23,Paper,0,268);
                    VMReactionPanel::Hint(*P,F,X,109,Rect,Label);
                    Label(Defense,X+189,35,16,Tone,1);
                    Bar(X-190,65,380,F.HP/F.MaxHP,Red,7);
                    if(F.Shield>0) Bar(X-190,59,380,F.Shield/F.MaxShield,Ice,4);
                    for(int J=1;J<=2;J++) Rect(X-191+126.7f*J,64,2,9,Ink);
                    Label(FString::Printf(TEXT("PHASE  %d / 3"),F.Phase()+1),X-189,78,16,Muted);
                    const FString Counter=VMArena::Hint(S,P);
                    if(!Counter.IsEmpty())
                    {
                        const bool Safe=VMArena::Safe(S,P);
                        if(!Safe) Incoming.Add(VMNav::Bearing(F.Pos,Player,EyeRight),
                            1.f-FMath::Clamp(VMArena::UntilHit(R)/2.85f,0.f,1.f));
                        Label(Counter,X+189,78,16,Safe?Mint:Red,1);
                    }
                    continue;
                }
                const FVector Body=F.Pos+FVector(0,0,F.Type==0?50:F.Type==1?120:125);
                const double Score=(Body-P->Origin()).GetSafeNormal()|Forward;
                if(Score>AimScore && S->Clear(P->Origin(),Body))
                {
                    Inspected=I;
                    AimScore=Score;
                }
            }
            if(Inspected!=INDEX_NONE)
            {
                const auto& F=S->Foes[Inspected];
                FVector2D Q;
                const bool Crowned=F.Crown>=0 && F.Crown<VMCrown::Count;
                const float Head=Crowned?(F.Type==0?205:F.Type==1?298:320):(F.Type==0?121:242);
                if(Point(F.Pos+FVector(0,0,Head),Q) && (Crowned || Q.Y>150) && Q.Y<H-98)
                {
                    if(Crowned) Q.Y=FMath::Max(108.,Q.Y);
                    if(BladeRange && F.Type==2 && FMath::Abs(Q.X-X)<115 && Q.Y>Y-128 && Q.Y<Y+74) Q.Y=Y-132;
                    else if(FMath::Abs(Q.X-X)<111 && Q.Y>Y-40 && Q.Y<Y+74) Q.Y=Y-53;
                    const TCHAR* Defense=F.Shield>0 ? TEXT("SHIELD") : F.Type==1 ? TEXT("ARMOR") : TEXT("FLESH");
                    const uint32 Tone=F.Shield>0 ? Ice : F.Type==1 ? Gold : Red;
                    Rect(Q.X-94,Q.Y-29,188,27,Ink,.84f);
                    if(Crowned)
                    {
                        const auto& Elite=VMCrown::Info(F.Crown);
                        VMCrownPanel::Mark(Q.X-79,Q.Y-16,8,Elite.Tint,Line);
                        Label(FString(Elite.Name)+TEXT(" elite"),Q.X-64,Q.Y-26,16,Elite.Tint,0,96);
                    }
                    else Label(F.Name(R.World),Q.X-88,Q.Y-26,16,F.Breed?VMBeast::Info(F.Breed).Light:Paper,0,116);
                    Label(Defense,Q.X+88,Q.Y-25,14,Tone,1);
                    Bar(Q.X-94,Q.Y-2,188,F.HP/F.MaxHP,Red,4);
                    if(F.Shield>0) Bar(Q.X-94,Q.Y+3,188,F.Shield/F.MaxShield,Ice,3);
                    Labels.Add(FVector2D(Q.X,Q.Y-40));
                    if(Q.Y>200) VMReactionPanel::Hint(*P,F,Q.X,Q.Y-76,Rect,Label);
                }
            }
        }
        for(int I=0;I<S->Level.Stations.Num();I++)
        {
            uint32 C=Ice; FString Name;
            if(BaseNow){C=StationColors[I];Name=Stations[I];}
            else if(R.Stage==Reward && I==0 && !K.Claimed){C=Gold;Name=TEXT("Reward cache");}
            else if(R.Stage==Gate && I==0 && R.Cache()){Name=TEXT("Fabricator");C=Mint;}
            else if(VaultHere && I==1){Name=K.EchoTrial>=0?TEXT("Trial accepted"):TEXT("Echo vault");C=VaultColor;}
            else if(R.Stage==Gate && I==2)
            {
                C=Ship?Gold:Ice;
                Name=Ship?TEXT("Departure"):TEXT("Route map");
            }
            else continue;
            FVector2D Q;
            FVector Pos=S->Level.Stations[I];
            float Distance=FVector::Dist2D(P->GetActorLocation(),Pos);
            if(BaseNow && Distance>495) continue;
            if(Distance<230 && Focus==I) continue;
            if(!Point(Pos+FVector(0,0,BaseNow?(I==3?310:211):268),Q) || Q.X<45 || Q.X>W-45 || Q.Y<70 || Q.Y>H-80) continue;
            float A=Q.X,B=Q.Y;
            if(BaseNow && (I==1 || I==4)) B-=53;
            if(!BaseNow && I==0 && R.Stage==Gate) B+=55;
            if(VaultHere && I==1) B+=54;
            float BoxWidth=FMath::Clamp(float(Name.Len()*9+32),88.f,182.f);
            if(R.Stage==Gate && I>0)
            {
                A=FMath::Clamp(A,BoxWidth*.5f+5,W-BoxWidth*.5f-5);
                if(JunctionHere && A-BoxWidth*.5f<448) B=FMath::Max(B,261.f);
                if(VaultHere && A-BoxWidth*.5f<448) B=FMath::Max(B,I==1?336.f:282.f);
                if(A-BoxWidth*.5f<372) B=FMath::Max(B,Ship || R.Cache()?256.f:214.f);
                if(A+BoxWidth*.5f>W-257) B=FMath::Max(B,Fade<.45f?350.f:142.f);
            }
            Rect(A-BoxWidth*.5f,B-39,BoxWidth,27,Ink,.86f);
            if(JunctionHere) Labels.Add(FVector2D(A,B-39));
            Label(Name.ToUpper(),A,B-36,17,C,.5f,BoxWidth-10);
            Diamond(A,B,7,C);
            Line(A,B+9,A,B+23,C,1.35,.75f);
        }
        if(JunctionHere && Focus!=VMJunction::FocusId && Fade<.45f && !Large)
        {
            // The junction is an extra waypoint on the flank. Keep the mission
            // labels on top when two pylons line up across a long corridor.
            FVector2D Q;
            if(Point(JunctionPos+FVector(0,0,392),Q) && Q.X>30 && Q.X<W-30 && Q.Y<H-110)
            {
                const float A=FMath::Clamp(float(Q.X),110.f,W-110);
                const float MinY=A<555?278.f:A>W-345?313.f:106.f;
                float B=FMath::Max(MinY,float(Q.Y)-41);
                for(int J=0;J<Labels.Num();++J)
                {
                    if(!Labels.ContainsByPredicate([&](const FVector2D& Used){
                        return FMath::Abs(A-Used.X)<196 && FMath::Abs(B-Used.Y)<50;
                    })) break;
                    B+=51;
                }
                if(B<H-96 && (FMath::Abs(A-X)>122 || B<Y-61 || B>Y+30))
                {
                    Rect(A-102,B,204,26,Ink,.92f);
                    const int Meters=FMath::RoundToInt(FVector::Dist2D(P->GetActorLocation(),JunctionPos)/100.);
                    Label(FString::Printf(TEXT("%s   /   %d m"),VMJunctionPanel::Name(R.Junction),Meters),
                        A,B+2,17,GridTint,.5f,188);
                    Diamond(A,B+36,7,GridTint);
                    Line(A,B+44,A,B+53,GridTint,2);
                }
            }
        }
        const auto Squadmates=S->Team();
        for(auto* Friend:Squadmates) if(Friend!=P)
        {
            FVector2D Q;
            if(Point(Friend->GetActorLocation()+FVector(0,0,121),Q))
            {
                Labels.Add(Q);
                const bool Carrier=Mission && R.World==2 && Friend->Cargo>=0;
                FString Ally=FString(Ops[Friend->Kit.Op].Name)+(Carrier?TEXT("   /   CELL"):TEXT(""));
                if(BaseNow) Ally+=FString(TEXT("   /   "))+Coats[Friend->Kit.Coat];
                Label(Friend->Kit.HP>0?Ally:TEXT("HOLD ")+P->Button(UseKey)+TEXT("   /   REVIVE"),Q.X,Q.Y,19,Friend->Kit.HP>0?Mint:Red,.5);
                Bar(Q.X-34,Q.Y+24,68,Friend->Kit.HP/Friend->Kit.MaxHP(),Mint,4);
            }
        }
        const int Pickup=Focus<0?P->NearestDrop():-1;
        // Keep confirmations clear of the swap card at large HUD sizes.
        if(Pickup>=0 || Focus>=0) NoticeTop=H-88;
        for(const auto& D:S->Drops)
        {
            bool CacheItem=D.Cost>0;
            float Range=FVector::Dist2D(P->GetActorLocation(),D.Pos);
            if(Pickup==D.ID && K.HP>0)
            {
                for(float Side:{-156.f,0.f,156.f}) Labels.Add(FVector2D(X+Side,Y+157));
                if(D.Power>=0 && !CacheItem && D.Roll.Level>0)
                {
                    for(float Side:{-156.f,0.f,156.f}) Labels.Add(FVector2D(X+Side,Y+209));
                    VMCorePanel::Offer(*P,D,X,Y+116,Rect,Label);
                    continue;
                }
                if(D.Blade>=0 && !CacheItem && D.Roll.Level>0)
                {
                    for(float Side:{-156.f,0.f,156.f}) Labels.Add(FVector2D(X+Side,Y+209));
                    VMBladePanel::Offer(*P,D,X,Y+116,Rect,Label);
                    continue;
                }
                if(D.Gun>=0 && !CacheItem && D.Roll.Level>0)
                {
                    for(float Side:{-156.f,0.f,156.f}) Labels.Add(FVector2D(X+Side,Y+195));
                    VMWeaponTraitPanel::Offer(*P,D,X,Y+116,Rect,Label);
                    continue;
                }
                Rect(X-258,Y+131,516,CacheItem?69:92,Ink,.94f);
                Label(TEXT("[ ")+P->Button(UseKey)+TEXT(" ]    ")+VMRelic::Label(D,K),X,Y+140,21,D.Cost>K.Money?Red:Gold,.5f,434);
                if(D.Upgrade>=0)
                {
                    Label(VMReward::Detail({VMReward::EKind::Upgrade,D.Upgrade,0,D.Tier},K),X,Y+168,18,Mint,.5f,488);
                    Label(TEXT("Run upgrade    /    Keep your equipment"),X,Y+194,16,Muted,.5f,488);
                }
                else if(CacheItem)
                {
                    const FString Benefit=VMRelic::Complete(K)
                        ?FString::Printf(TEXT("+%d current and maximum HP this run"),VMRelic::ShardHP)
                        :FString::Printf(TEXT("New passive this run    /    %d of %d active"),VMRelic::Active(K),VMRelic::Count);
                    Label(Benefit,X,Y+170,17,Paper,.5f,428);
                }
                else
                {
                    const FVMRoll& Current=D.Gun>=0?K.GunRoll:D.Blade>=0?K.BladeRoll:K.PowerRoll;
                    Label(D.Roll.Summary(),X,Y+168,18,Mint,.5f,488);
                    Label(FString(TEXT("Equipped    /    "))+Current.Summary(),X,Y+194,16,Muted,.5f,488);
                }
                continue;
            }
            FVector2D Q;
            const FVector Pin=D.Pos+FVector(0,0,118);
            if(Fade>.3f || Range>(CacheItem?1350:670) || !Point(Pin,Q) || !S->Clear(P->Origin(),Pin)) continue;
            Diamond(Q.X,Q.Y,6,CacheItem?Gold:Mint);
            if(Range<380)
            {
                Labels.Add(FVector2D(Q.X,Q.Y-43));
                Rect(Q.X-111,Q.Y-39,222,24,Ink,.79f);
                Label(VMRelic::Label(D,K),Q.X,Q.Y-36,16,Paper,.5f,209);
            }
        }
        if(P->Revive>0) Bar(X-120,Y+90,240,P->Revive/1.6f,Mint);
        if(K.HP<=0) Label(TEXT("DOWNED   /   Awaiting revival"),X,Y+67,27,Red,.5);
        if(!P->Weapon.SightVisible() && P->Reload<=0 && K.HP>0)
        {
            // Fade the brackets, but never drop the center point before the optic takes over.
            const float Open=1.f-FMath::SmoothStep(.15f,.88f,Fade);
            // The eye preserves vertical FOV. Project the same cone used by
            // the next hip shot, including movement, stability and burst heat.
            const float Focal=.5f*H*P->Eye->AspectRatio/FMath::Tan(FMath::DegreesToRadians(.5f*P->Eye->FieldOfView));
            const float G=FMath::Max(4.f,Focal*FMath::Tan(FMath::DegreesToRadians(P->ConeDegrees(false))))*Open;
            for(int I:{-1,1})
            {
                Line(X+G*I,Y,X+(G+6)*I,Y,Paper,2,Open);
                Line(X,Y+G*I,X,Y+(G+6)*I,Paper,2,Open);
            }
            Rect(X-1,Y-1,2,2,Paper);
        }
        if(!Large)
        {
            if(CanParry) VMBladePanel::Prompt(*P,ParryX,Y+47,Rect,Label);
            if(BladeFeedback) VMBladePanel::Status(*P,X,H-42,Rect,Label);
            for(const auto& Arc:Incoming.Arcs)
                Labels.Add(FVector2D(X,Y)+Arc.Dir*100.-FVector2D(0,16));
            if(P->MessageTime>0 && !P->Notice.IsEmpty())
                for(float Side:{-122.f,0.f,122.f}) Labels.Add(FVector2D(X+Side,NoticeTop));
            if(R.Stage==Fight && K.HP>0 && P->Revive<=0)
                VMCorePanel::Hint(*P,Squadmates,W,H,Point,Rect,Label,Diamond,Labels);
            VMHitPanel::Draw(*P,W,H,X,Y,Rect,Line,Label,Point,Labels);
        }
        if(Mission)
        {
            const float Top=Fade>=.98f && P->Reload<=0?31:108;
            uint32 Accent=R.Charge>=1?Mint:Ice;
            for(const auto& Node:Nodes) if(Node.Active && !Node.Complete){Accent=Node.Tint;break;}
            const bool Race=R.World==4 && R.ObjectiveTime>0 && R.Charge<1;
            const int Steps=VMObjective::Steps(R);
            const FString Value=Race?FString::Printf(TEXT("%.1f s"),R.ObjectiveTime):
                Steps==1?FString::Printf(TEXT("%d%%"),FMath::FloorToInt(R.Charge*100)):
                FString::Printf(TEXT("%d / %d"),FMath::RoundToInt(R.Charge*Steps),Steps);
            Rect(32,Top,416,81,Ink,.88f);
            Rect(32,Top,3,81,Accent);
            Label(VMObjective::Title(R).ToUpper(),46,Top+6,18,Accent,0,215);
            Label(R.Charge<1?FString(TEXT("WAVES")):FString::Printf(TEXT("%d hostile%s"),R.Remaining,R.Remaining==1?TEXT(""):TEXT("s")),433,Top+7,16,Paper,1,95);
            Label(Value,319,Top+6,18,Race && R.ObjectiveTime<4?Red:Accent,1,58);
            Label(VMObjective::Instruction(S,P),46,Top+33,18,Paper,0,388);
            Bar(46,Top+65,387,R.Charge,Accent,6);
            for(int I=1;I<Steps;++I) Rect(45+387*I/Steps,Top+64,3,8,Ink);
        }
        if((R.Stage==Fight && K.EchoTrial>=0) || VaultHere)
        {
            const bool HiddenHud=Fade>=.98f && P->Reload<=0;
            const float Top=HiddenHud?(Mission?119:31):Mission || VaultHere?196:218;
            const bool Accepted=uint32(K.EchoTrial)<VMEchoPower::Count;
            const bool Done=Accepted && VMEcho::Complete(R,K);
            const uint32 Tint=Done?Mint:VaultColor;
            Rect(32,Top,416,36,Ink,.9f);
            Rect(32,Top,3,36,Tint);
            if(Done)
            {
                Line(45,Top+18,50,Top+23,Mint,2.5f);
                Line(50,Top+23,60,Top+12,Mint,2.5f);
            }
            else Diamond(52,Top+18,7,Tint);
            if(Accepted)
            {
                Label(FString(TEXT("Trial    /    "))+VMEchoPower::Info(K.EchoTrial).Name,70,Top+7,18,Paper,0,234);
                Label(VaultHere?FString(TEXT("Accepted")):VMEcho::Tracker(R,K),433,Top+7,18,Done?Mint:Muted,1,120);
            }
            else Label(TEXT("Optional trial    /    Visit the Echo vault by the exit"),70,Top+7,17,VaultColor,0,364);
        }
        if(JunctionHere && Fade<.45f && !Large)
        {
            const float Top=Mission?(K.EchoTrial>=0?238.f:196.f):R.Stage==Gate?177.f:149.f;
            Rect(32,Top,416,36,Ink,.89f);
            Rect(32,Top,3,36,GridTint);
            Line(56,Top+7,47,Top+19,GridTint,3);
            Line(47,Top+19,57,Top+17,GridTint,3);
            Line(57,Top+17,49,Top+29,GridTint,3);
            if(R.Junction==VMJunction::Bypass)
            {
                // The side lane can start outside the forward field of view.
                const FVector To=(JunctionPos-P->GetActorLocation()).GetSafeNormal2D();
                const double Side=To|P->Eye->GetRightVector();
                const bool InFront=(To|P->Eye->GetForwardVector())>0;
                const TCHAR* Bearing=FMath::Abs(Side)<.28?(InFront?TEXT("Ahead"):TEXT("Behind")):
                    Side>0?TEXT("Right"):TEXT("Left");
                const int Meters=FMath::RoundToInt(FVector::Dist2D(P->GetActorLocation(),JunctionPos)/100.);
                const auto Votes=VMJunction::CountVotes(*S);
                if(Votes.Shield || Votes.Storm)
                    Label(FString::Printf(TEXT("Shelter %d   /   Overload %d"),Votes.Shield,Votes.Storm),70,Top+7,17,GridTint,0,225);
                else Label(Votes.Crew>1?TEXT("Vote    /    Power junction"):TEXT("Optional    /    Power junction"),70,Top+7,17,GridTint,0,225);
                Label(Meters<=2?FString(TEXT("Nearby")):FString::Printf(TEXT("%s   %d m"),Bearing,Meters),
                    432,Top+7,17,Paper,1,126);
            }
            else Label(R.Junction==VMJunction::Shelter?TEXT("Shelter ready    /    Squad shield for 18s"):
                TEXT("Overload ready    /    Lightning and +2 gear"),70,Top+7,17,GridTint,0,365);
        }
        if(ChargedBoss && K.HP>0 && !Large) VMJunctionPanel::Battle(*P,32,149,Rect,Label);
        const VMPairPanel::FNotice Combo(*P);
        if(!Large && R.Stage==Fight && K.HP>0)
        {
            VMReactionPanel::Notice(*P,W,H,Rect,Label);
            VMFollowPanel::Notice(*P,W,H,Rect,Label);
        }
        const bool ComboShown=!Large && Combo.Pair>=0;
        const bool SurgeShown=!Large && !BaseNow && K.HP>0 && P->SurgeRoom==R.Serial && P->SurgeFlash>=0 &&
            P->SurgeFlash<VMSurge::Count && P->SurgeUntil>GetWorld()->GetTimeSeconds();
        const float NoticeHeight=ComboShown?56.f:SurgeShown?38.f:0.f;
        if(R.Stage==Fight && K.HP>0 && P->EchoRoom==R.Serial)
        {
            int Row=0;
            const double Now=GetWorld()->GetTimeSeconds();
            for(int Id=0;Id<P->EchoFeedback.Num();++Id)
            {
                const float Left=float(P->EchoFeedback[Id]-Now);
                if(Left<=0 || !(K.Echoes&(1<<Id))) continue;
                const float Top=H-294-33*Row-NoticeHeight; // Clear guard, overdrive and Surge.
                ++Row;
                const auto& Power=VMEchoPower::Info(Id);
                Rect(32,Top,269,30,Ink,.87f);
                Rect(32,Top,3,30,Power.Color);
                Diamond(54,Top+15,6,Power.Color);
                Label(Power.Name,75,Top+4,17,Paper,0,153);
                Label(TEXT("ECHO"),290,Top+5,15,Power.Color,1);
                Rect(35,Top+28,266*FMath::Clamp(Left/1.45f,0.f,1.f),2,Power.Color);
            }
        }
        // One short receipt above the ability rows, clear of the reticle,
        // objective and attack warnings. A new event replaces the old one.
        if(ComboShown) Combo.Draw(K,H,Rect,Line,Label,Diamond);
        else if(SurgeShown)
        {
            const auto& Power=VMSurge::Info(P->SurgeFlash);
            const uint32 Accent=P->SurgeLinked?Gold:Power.Color;
            const float Top=H-297;
            const float TimeLeft=FMath::Clamp(float(P->SurgeUntil-GetWorld()->GetTimeSeconds()),0.f,1.25f);
            Rect(32,Top,269,36,Ink,.83f);
            Rect(32,Top,4,36,Accent);
            VMSurge::Glyph(P->SurgeFlash,P->SurgeLinked,61,Top+18,.47f,Line,Diamond);
            Label(Power.Name,89,Top+7,17,Power.Color,0,122);
            Label(P->SurgeLinked?TEXT("EVOLVED"):TEXT("SURGE"),290,Top+8,15,Accent,1,72);
            Rect(36,Top+34,265*TimeLeft/1.25f,2,Accent);
        }
        const bool ShowAmmo=Fade<.98f || BaseNow || P->Reload>0;
        const bool Converted=!BaseNow && K.Conversion!=VMConversion::Stock;
        const bool TraitShown=!Large && K.HP>0 && VMWeaponTrait::Enabled(*P) &&
            (ShowAmmo || VMWeaponTrait::Flash(*P)>0 || VMWeaponTrait::Hits(*P)>0);
        if(TraitShown)
            VMWeaponTraitPanel::Charge(*P,W-339,H-143,Converted?182.f:307.f,Rect,Label);
        if(ShowAmmo)
        {
            if(VMRange::Active(*S)) VMRange::Panel(*P,W,Rect,Line,Label);
            else
            {
                Rect(32,31,291,71,Ink,.81f);
                Rect(32,31,3,71,Ice);
                Mark(65,66,.88f);
                Label(BaseNow?TEXT("V O I D M A R C H"):FString(Worlds[R.World]).ToUpper(),99,41,23);
                FString Sub=BaseNow?TEXT("ORBITAL BASE   /   01"):FString::Printf(TEXT("%s   /   %02d   +   %d threat"),R.Cache()?TEXT("CACHE"):R.Boss()?TEXT("BOSS"):TEXT("ROOM"),R.Depth(),R.Threat());
                if(!BaseNow && VMPressure::Hard(R)) Sub=TEXT("HARD    /    ")+Sub;
                Label(Sub,99,73,15,!BaseNow && VMPressure::Hard(R)?Gold:Ice,0,232);
                if(BaseNow)
                {
                    Rect(W-291,31,259,71,Ink,.79f);
                    Label(TEXT("Mission launch ahead"),W-47,38,21,Paper,1);
                    if(!S->SaveNotice.IsEmpty())
                    {
                        Rect(32,108,575,36,Ink,.9f);
                        Label(S->SaveNotice,46,115,17,Gold,0,545);
                    }
                    Label(P->Button(UseKey)+TEXT("   Use      ")+P->Button(MapKey)+(PadInput?TEXT("   Map     Menu   Pause"):TEXT("   Map     P   Menu")),W-47,71,16,Ice,1,228);
                }
                else
                {
                    FString Objective=R.Stage==Reward?(K.Claimed?TEXT("Waiting for squad"):TEXT("Open reward cache")):R.Stage==Gate?(Ship?TEXT("Gather at departure"):TEXT("Open the exit map")):FString::Printf(TEXT("%d hostile%s remaining"),R.Remaining,R.Remaining==1?TEXT(""):TEXT("s"));
                    if(!Mission) Label(Objective,37,115,20,Paper);
                    if(R.Stage==Gate && R.Cache() && !Ship)
                    {
                        Rect(32,149,340,62,Ink,.87f);
                        Rect(32,149,3,62,Mint);
                        Label(TEXT("Fabricator    /    Free conversions"),46,155,18,Mint,0,310);
                        Label(TEXT("Change how your shots work."),46,182,16,Paper,0,310);
                    }
                    if(R.Stage==Gate && !Ship && (R.Leg%4==1 || R.Leg%4==2))
                    {
                        auto Next=R;
                        ++Next.Leg;
                        const FString Ahead=Next.Hold()?VMObjective::Title(Next):FString(VMArena::AttackTitle(Next));
                        Label((Next.Hold()?TEXT("Next   /   "):TEXT("Boss hazard   /   "))+Ahead,37,144,17,Gold,0,310);
                        if(Next.Hold() && R.VisitVersion) Label(TEXT("Locks 3 rooms   /   Objective, boss and depot"),37,168,16,Paper,0,355);
                    }
                    if(R.Stage==Fight && !Mission)
                    {
                        for(int Route:{1,2})
                        {
                            if(Route!=R.Route) continue;
                            const auto Patrol=VMVisit::Patrol(R);
                            if(Patrol==VMVisit::EPatrol::None) continue;
                            Rect(32,149,334,62,Ink,.87f);
                            Rect(32,149,3,62,Gold);
                            Label(FString::Printf(TEXT("%s   /   %s"),Paths[Route],VMVisit::Name(Patrol)),46,155,18,Gold,0,310);
                            Label(FString::Printf(TEXT("+%d %s    /    +%d salvage each"),VMVisit::Escorts,
                                Patrol==VMVisit::EPatrol::IronGuard?TEXT("bulwarks"):TEXT("casters"),VMVisit::Bounty),46,182,16,Paper,0,310);
                        }
                    }
                    if(Ship && !Tour)
                    {
                        Rect(32,149,340,65,Ink,.85f);
                        Label(FString::Printf(TEXT("Extract    /    Bank +%d points"),R.Payout()),46,155,18,Mint,0,312);
                        Label(CanPush?FString::Printf(TEXT("Push to %s    /    Risk %d"),Worlds[R.World+1],R.AtRisk()):
                            FString(TEXT("Last stop    /    Return to base")),46,182,18,Gold,0,312);
                    }
                    Rect(W-253,24,228,71,Ink,.78f);
                    const int RunTime=R.PriorSeconds+R.Elapsed;
                    Label(FString::Printf(TEXT("%02d:%02d     /     %d salvage"),RunTime/60,RunTime%60,K.Money),W-36,34,21,Gold,1,205);
                    Label(P->Button(MapKey)+TEXT("  Map    ")+P->Button(PackKey)+(PadInput?TEXT("  Bag    Menu  Pause"):TEXT("  Bag    P  Menu")),W-36,66,16,Paper,1,205);
                }
            }
            Rect(32,H-113,269,81,Ink,.83f);
            Rect(32,H-113,4,81,K.HP<40?Red:Mint);
            Label(N(FMath::CeilToInt(K.HP)),50,H-110,36);
            Label(FString(Op.Name).ToUpper(),279,H-98,18,Paper,1);
            Bar(51,H-67,229,K.HP/K.MaxHP(),K.HP<40?Red:Mint,9);
            Bar(51,H-51,229,P->Energy,Ice,4);
            if(K.HP>0)
            {
                const bool Shortcut=PadInput && P->Modes.DoubleTapDash && P->PadBinds[CrouchKey].IsValid();
                const bool Bound=(PadInput?P->PadBinds:P->Binds)[DashKey].IsValid();
                const bool Ready=P->CanDash() && (Shortcut || Bound);
                const float Top=H-(BaseNow?153.f:227.f);
                const uint32 Tint=Ready?Ice:Muted;
                const FString Status=!Bound && !Shortcut?FString(TEXT("UNBOUND")):Ready?FString(TEXT("READY")):
                    P->DashCooldown>0?FString::Printf(TEXT("%.1fs"),FMath::Max(.1f,P->DashCooldown)):
                    R.Countdown>0?FString(TEXT("WAIT")):FString(TEXT("IN AIR"));
                FString DashKeys=Bound?P->Button(DashKey):FString();
                if(Shortcut)
                {
                    if(Bound) DashKeys+=TEXT("  /  ");
                    DashKeys+=P->Button(CrouchKey)+TEXT(" x2");
                }
                Rect(32,Top,269,34,Ink,.83f);
                Rect(32,Top,4,34,Ice);
                Rect(43,Top+5,45,22,Ice,Ready?.22f:.10f);
                for(float Left:{57.f,65.f})
                {
                    Line(Left,Top+11,Left+5,Top+16,Tint);
                    Line(Left+5,Top+16,Left,Top+21,Tint);
                }
                Label(TEXT("Dash"),95,Top+6,17,Ready?Paper:Muted);
                Label(DashKeys,144,Top+7,15,Tint,0,87);
                Label(Status,290,Top+6,15,Ready?Ice:Paper,1,DashKeys.IsEmpty()?81:56);
                if(P->DashCooldown>0) Bar(43,Top+30,247,1-P->DashCooldown/VMDash::Cooldown,Ice,2);
            }
            if(!BaseNow)
            {
                auto AbilityRow=[&](float Top,int Id,int Key,float Remaining,float Seconds)
                {
                    const uint32 Tint=VMAbility::Color(Id);
                    const bool Ready=Remaining<=0;
                    const FString Status=Ready?FString(TEXT("READY")):Remaining>=1?
                        FString::Printf(TEXT("%ds"),FMath::CeilToInt(Remaining)):
                        FString::Printf(TEXT("%.1fs"),FMath::Max(.1f,Remaining));
                    Rect(32,Top,269,34,Ink,.83f);
                    Rect(32,Top,4,34,Tint);
                    Rect(43,Top+5,45,22,Tint,Ready?.22f:.1f);
                    Label(P->Button(Key),65,Top+6,16,Tint,.5,47);
                    Label(Key==SkillKey && K.Alt?VMTactics::Name(K.Op):VMAbility::Name(Id),95,Top+6,17,Ready?Paper:Muted,0,132);
                    Label(Status,290,Top+6,15,Ready?Tint:Paper,1,58);
                    if(!Ready) Bar(43,Top+30,247,1-Remaining/Seconds,Tint,2);
                };
                AbilityRow(H-190,VMAbility::PowerId(K.Power),CastKey,P->Grenade,(P->CastPower==7?18.f:9.f)*K.PowerRoll.Recharge());
                AbilityRow(H-153,VMAbility::TacticalBase+(K.Alt?VMTactics::Visual(K.Op):K.Op),SkillKey,P->Skill,K.TacticalCooldown());
                if(P->Buff>0 || P->Guard>1.6f)
                {
                    const TCHAR* Effect=P->Buff<=0?TEXT("GUARDED"):K.Op!=11?TEXT("OVERDRIVE"):
                        K.Arm().Family==5?TEXT("OVERDRIVE"):P->Scoped?TEXT("PIERCING"):TEXT("AIM TO PIERCE");
                    Label(FString::Printf(TEXT("%s    %.1fs"),Effect,P->Buff>0?P->Buff:P->Guard),38,H-253,16,Gold);
                }
            }
            if(Converted)
            {
                const uint32 Tint=VMConversion::Color(K.Conversion);
                const float Width=TraitShown?122.f:173.f;
                const float Left=W-32-Width;
                Rect(Left,H-143,Width,28,Ink,.83f);
                VMConversionPanel::Glyph(K.Conversion,Left+17,H-129,Tint,Line);
                Label(VMConversion::Name(K.Conversion),Left+34,H-140,17,Tint,0,Width-41);
            }
            Rect(W-339,H-113,307,81,Ink,.83f);
            Rect(W-36,H-113,4,81,Tints[K.Arm().Element]);
            Label(K.Tier?FString::Printf(TEXT("%s   Lv %d"),K.Arm().Name,K.Tier):FString(K.Arm().Name),W-319,H-101,23,Paper,0,185);
            // Keep the center clear for attack warnings during a magazine change.
            if(P->Reload>0)
            {
                Label(TEXT("RELOADING"),W-319,H-73,15,Gold);
                Bar(W-319,H-48,181,1-P->Reload/K.ReloadTime(),Gold,4);
            }
            else Label(FString::Printf(TEXT("%s   /   %s"),Elements[K.Arm().Element],K.Mod?Prefix[K.Mod]:Families[K.Arm().Family]),W-319,H-66,16,Tints[K.Arm().Element],0,188);
            Label(N(K.Ammo),W-58,H-110,39,K.Ammo<1?Red:K.Ammo<=FMath::Max(1,K.MaxAmmo()/5)?Gold:Paper,1);
            Label(FString::Printf(TEXT("/ %d"),K.MaxAmmo()),W-58,H-63,17,Muted,1);
        }
        if(Focus>=0)
        {
            const bool AtJunction=Focus==VMJunction::FocusId;
            FString Prompt=AtJunction?(R.Junction?TEXT("Review junction"):S->Team().Num()>1?TEXT("Vote on power"):TEXT("Route power")):
                BaseNow?Stations[Focus]:R.Stage==Reward?TEXT("Open cache"):Focus==0?TEXT("Fabricator"):Ship?TEXT("Extract"):TEXT("Open route map");
            if(VaultHere && Focus==1) Prompt=K.EchoTrial>=0?TEXT("Review trial"):TEXT("Open Echo vault");
            const bool ExitGate=Ship && Focus==2;
            if(ExitGate && CanPush) Prompt=TEXT("Extract or push deeper");
            const FString Action=ExitGate && !P->HasAuthority()?FString(TEXT("Host chooses departure")):
                TEXT("[ ")+P->Button(UseKey)+TEXT(" ]    ")+Prompt;
            Rect(X-153,Y+131,306,44,Ink,.9f);
            Label(Action,X,Y+140,21,AtJunction?GridTint:Ice,.5f,291);
            if(Focus==0 && R.Stage==Gate && R.Cache())
            {
                Rect(X-153,Y+175,306,29,Ink,.9f);
                Label(TEXT("Free gun conversions    /    Tab 3"),X,Y+177,17,Mint,.5f,290);
            }
        }
        if(BaseNow && Focus<0)
        {
            Rect(X-221,H-88,442,41,Ink,.79f);
            Label(P->Button(FireKey)+TEXT("   Practice fire      /      ")+P->Button(AimKey)+TEXT("   Aim      /      ")+P->Button(ReloadKey)+TEXT("   Reload"),X,H-78,18,Paper,.5,420);
        }
        if(Large || (!BaseNow && Fade<.45f))
        {
            const float CX=Large?X:W-136, CY=Large?Y+(Mission?18:4):206;
            if(Large)
            {
                Rect(X-413,Y-312,826,624,Ink,.96f);
                Label(BaseNow?TEXT("ORBITAL BASE"):FString::Printf(TEXT("%s    /    SEED  %d"),Worlds[R.World],R.Seed),X,Y-296,22,Ice,.5f);
                if(Mission) Label(VMObjective::Instruction(S,P),X,Y-261,17,Paper,.5f,792);
            }
            else
            {
                Rect(CX-111,CY-100,222,200,Ink,.71f);
                Line(CX-111,CY-100,CX-84,CY-100,Ice,2,.66f);
                Line(CX+111,CY+100,CX+84,CY+100,Ice,2,.66f);
            }
            const auto B=S->Level.Bounds;
            float Scale=FMath::Min((Large?715.f:202.f)/float(B.GetSize().Y),(Large?(Mission?434.f:462.f):181.f)/float(B.GetSize().X));
            auto Map=[&](FVector A){return FVector2D(CX+A.Y*Scale,CY-A.X*Scale);};
            // Use the map's own glyphs in the legend. The current font need
            // not contain any special arrow or geometric symbol characters.
            auto SlopeMark=[&](FVector2D Center,FVector2D Up,float Size)
            {
                const FVector2D Side(-Up.Y,Up.X);
                const auto Tip=Center+Up*Size*.8;
                for(int Sign:{-1,1})
                {
                    const auto End=Center+Side*Size*Sign;
                    Line(End.X,End.Y,Tip.X,Tip.Y,Ice,2);
                }
            };
            auto HostileMark=[&](FVector2D Q,int Type,float Size)
            {
                if(Type==0) Diamond(Q.X,Q.Y,Size,Red);
                else if(Type==1) Rect(Q.X-Size,Q.Y-Size,Size*2,Size*2,0xFF9058);
                else
                {
                    Line(Q.X-Size,Q.Y+Size,Q.X,Q.Y-Size,0xFF7DC0);
                    Line(Q.X+Size,Q.Y+Size,Q.X,Q.Y-Size,0xFF7DC0);
                    Line(Q.X-Size,Q.Y+Size,Q.X+Size,Q.Y+Size,0xFF7DC0);
                }
            };
            auto PilotMark=[&](FVector2D Q,FVector2D Dir,float Size,uint32 Tint)
            {
                const FVector2D Side(-Dir.Y,Dir.X);
                const auto Tip=Q+Dir*Size,Rear=Q-Dir*(Size*.28);
                for(int Sign:{-1,1})
                {
                    const auto Wing=Q+(Side*(.64*Sign)-Dir*.66)*Size;
                    Line(Tip.X,Tip.Y,Wing.X,Wing.Y,Ink,5);
                    Line(Wing.X,Wing.Y,Rear.X,Rear.Y,Ink,5);
                    Line(Tip.X,Tip.Y,Wing.X,Wing.Y,Tint,2.6f);
                    Line(Wing.X,Wing.Y,Rear.X,Rear.Y,Tint,2.6f);
                }
            };
            // Each band uses the same plan projection as the world. Distinguish
            // slopes from solid cover and point the chevron uphill.
            for(const auto& G:S->Level.Grades)
            {
                const auto A=Map(G.A),End=Map(G.B);
                const float Half=G.Width*Scale*.5f;
                const auto D=(End-A).GetSafeNormal();
                const FVector2D Side(-D.Y,D.X);
                const auto Corner=A-Side*Half,Opposite=End+Side*Half;
                Rect(FMath::Min(Corner.X,Opposite.X),FMath::Min(Corner.Y,Opposite.Y),
                    FMath::Abs(Corner.X-Opposite.X),FMath::Abs(Corner.Y-Opposite.Y),0x287C92,.26f);
                if(!Large || FMath::Abs(G.B.Z-G.A.Z)<25) continue;
                const int Count=FMath::Max(1,FMath::FloorToInt(Half/32));
                for(int I=0;I<Count;++I)
                {
                    const auto Center=(A+End)*.5+Side*(Half*((2.*I+1.)/Count-1));
                    const FVector World((CY-Center.Y)/Scale,(Center.X-CX)/Scale,0);
                    if(S->Level.Floor(World)>(G.A.Z+G.B.Z)*.5+1.) continue;
                    SlopeMark(Center,G.B.Z>G.A.Z?D:-D,5);
                }
            }
            for(const auto& Box:S->Level.Solids)
            {
                auto Q=Map(Box.Min);
                Rect(Q.X,Q.Y-Box.GetSize().X*Scale,Box.GetSize().Y*Scale,Box.GetSize().X*Scale,0x486273);
            }
            for(const auto& D:S->Drops)
            {
                auto Q=Map(D.Pos); float Size=Large?4:2;
                Rect(Q.X-Size,Q.Y-Size,Size*2,Size*2,D.Cost?Gold:0xCE9FFF);
                if(Large && D.Cost) Label(N(D.Cost),Q.X+9,Q.Y-8,14,Gold);
            }
            for(const auto& F:S->Foes) if(F.HP>0)
            {
                auto Q=Map(F.Pos);
                float Size=Large?6:3;
                if(F.Boss) Diamond(Q.X,Q.Y,Size+4,Gold);
                HostileMark(Q,F.Type,Size);
                if(F.Crown>=0 && F.Crown<VMCrown::Count)
                {
                    const auto& Elite=VMCrown::Info(F.Crown);
                    VMCrownPanel::Mark(Q.X,Q.Y-(Large?18:10),Large?11:7,Elite.Tint,Line);
                    if(Large) Label(FString(Elite.Name)+TEXT(" elite"),Q.X,Q.Y+9,15,Elite.Tint,.5f,108);
                }
                else if(Large) Label(F.Name(R.World),Q.X,Q.Y+9,14,Paper,.5f,104);
            }
            for(int I=0;I<S->Level.Stations.Num();I++)
            {
                auto Q=Map(S->Level.Stations[I]);
                if(BaseNow) Label(Stations[I],Q.X,Q.Y,15,StationColors[I],.5f);
                else if(I==0 && (R.Stage==Reward || (R.Stage==Gate && R.Cache()))) Diamond(Q.X,Q.Y,Large?9:5,Gold);
                else if(VaultHere && I==1)
                {
                    Diamond(Q.X,Q.Y,Large?11:7,VaultColor);
                    Diamond(Q.X,Q.Y,Large?6:3,VaultColor);
                    if(Large) Label(TEXT("Echo vault"),Q.X,Q.Y-33,16,VaultColor,.5f);
                }
                else if(R.Stage==Gate && I==2) Diamond(Q.X,Q.Y,Large?9:5,Ship?Gold:Ice);
            }
            if(JunctionHere)
            {
                const FVector2D Q=Map(JunctionPos);
                const float Size=Large?11.f:7.f;
                Rect(Q.X-Size,Q.Y-Size,2*Size,2*Size,Ink,.95f);
                Line(Q.X+Size*.42,Q.Y-Size,Q.X-Size*.52,Q.Y+.8,GridTint,2.5f);
                Line(Q.X-Size*.52,Q.Y+.8,Q.X+Size*.52,Q.Y-.8,GridTint,2.5f);
                Line(Q.X+Size*.52,Q.Y-.8,Q.X-Size*.42,Q.Y+Size,GridTint,2.5f);
                if(Large)
                {
                    const bool Left=Q.X<X;
                    Label(VMJunctionPanel::Name(R.Junction),Q.X+(Left?-19:19),Q.Y-11,17,GridTint,Left?1:0,151);
                }
            }
            if(GridVisible)
            {
                const auto Q=Map(R.GridPoint);
                const float Radius=Scale*(R.Junction==VMJunction::Shelter?VMJunction::ShelterRadius:VMJunction::ShockRadius);
                for(int I=0;I<28;++I)
                {
                    const float A=I*(2*PI/28),D=(I+1)*(2*PI/28);
                    Line(Q.X+FMath::Cos(A)*Radius,Q.Y+FMath::Sin(A)*Radius,
                         Q.X+FMath::Cos(D)*Radius,Q.Y+FMath::Sin(D)*Radius,GridTint,Large?3:2);
                }
            }
            for(const auto& Node:Nodes) if(!Node.Complete)
            {
                const auto Q=Map(Node.Pos);
                const uint32 Tint=Node.Active?Node.Tint:Muted;
                Diamond(Q.X,Q.Y,Large?10:6,Tint);
                if(Node.Active) Diamond(Q.X,Q.Y,Large?6:3,Tint);
                if(Large)
                {
                    const bool Pair=R.World==2 && VMVisit::Alternate(R) && Node.Id<2;
                    const float Side=Pair?(Node.Id?1.f:-1.f):0.f;
                    Label(Node.Label,Q.X+Side*9,Q.Y-32,16,Tint,.5f-Side*.5f,116);
                }
            }
            auto DrawPilot=[&](AVMPilot* A)
            {
                const auto Q=Map(A->GetActorLocation());
                const auto D=A->GetActorForwardVector();
                const uint32 Tone=A==P?Ice:A->Kit.HP>0?Mint:Red;
                PilotMark(Q,FVector2D(D.Y,-D.X).GetSafeNormal(),Large?12:7,Tone);
                if(A!=P) Label(Ops[A->Kit.Op].Name,Q.X,Q.Y+(Large?12:8),Large?16:12,Tone,.5f,Large?106:57);
            };
            for(auto* A:S->Team()) if(A!=P) DrawPilot(A);
            DrawPilot(P);
            if(Large)
            {
                const float Row=Y+282;
                Line(X-386,Row-22,X+386,Row-22,0x486273,1.5f);
                const FVector2D North(0,-1);
                PilotMark({X-365,Row},North,12,Ice);
                Label(TEXT("You"),X-347,Row-11,17,Paper);
                PilotMark({X-276,Row},North,12,Mint);
                Label(TEXT("Squad"),X-258,Row-11,17,Paper);
                if(BaseNow)
                    Label(TEXT("Approach a station and press ")+P->Button(UseKey),X+364,Row-11,17,Paper,1,512);
                else
                {
                    SlopeMark({X-163,Row+3},North,9);
                    Label(TEXT("Uphill"),X-146,Row-11,17,Paper);
                    for(int Type=0;Type<3;Type++) HostileMark({X-62+Type*16,Row},Type,5.5f);
                    Label(TEXT("Hostiles"),X-14,Row-11,17,Paper);
                    Rect(X+92,Row-5,10,10,0xCE9FFF);
                    Label(TEXT("Gear"),X+113,Row-11,17,Paper);
                    Diamond(X+196,Row,8,Gold);
                    Label(TEXT("Cache"),X+213,Row-11,17,Paper);
                    Diamond(X+308,Row,8,Ship?Gold:Ice);
                    Label(Ship?TEXT("Ship"):TEXT("Exit"),X+325,Row-11,17,Paper);
                }
            }
        }
        if(Large && ChargedBoss && K.HP>0) VMJunctionPanel::Battle(*P,X-182,Y+177,Rect,Label);
        if(K.HP>0 && R.Leg>=5) VMCrownPanel::Notice(*P,W,H,Large,Fade>=.45f,Rect,Line,Label);
        Incoming.Draw(X,Y,Contrast,Line);
    }
    else if(P->Screen==Junction)
    {
        if(VMJunction::Site(R))
            VMJunctionPanel::Draw(*P,W,H,GetWorld()->GetRealTimeSeconds(),Rect,Line,Label,Mark);
        return;
    }
    else if(P->Screen==EchoVault)
    {
        if(R.Stage==Gate && VMEcho::Site(R))
            VMEchoPanel::Vault(*P,W,H,GetWorld()->GetRealTimeSeconds(),Rect,Line,Label,Mark);
        return;
    }
    else if(P->Screen==JoinLan || P->Screen==HostLobby)
    {
        VMLobbyPanel::Draw(*P,W,H,GetWorld()->GetRealTimeSeconds(),Rect,Line,Label,Mark);
        return;
    }
    else if(P->Screen==RouteMap)
    {
        VMRouteMap::Draw(*P,W,H,GetWorld()->GetRealTimeSeconds(),Rect,Line,Label,Diamond);
        VMJunctionPanel::Forecast(*S,W,H,Rect,Label);
        return;
    }
    else if(P->Screen==Loot)
    {
        using VMReward::EKind;
        using VMReward::FCard;
        if(R.Stage!=Reward || K.Claimed) return;
        const auto Hand=VMReward::Deal(R,K);
        const int ChargedSlot=VMReward::ChargedSlot(R,Hand);
        const int Index=FMath::Clamp(P->Selected,0,2);
        const auto& Pick=Hand[Index];
        const auto TintOf=[](const FCard& Card) -> uint32 {
            switch(Card.Kind)
            {
            case EKind::Gun: return Tints[Guns[Card.Id].Element];
            case EKind::Melee: return Gold;
            case EKind::Grenade:
            case EKind::Spell: return VMAbility::Color(VMAbility::PowerId(Card.Id));
            case EKind::Path: return Card.Id==0?0xFFAA64:0xCB9AFF;
            case EKind::Artifact: return Artifacts[Card.Id].Color;
            case EKind::Surge: return VMSurge::Info(Card.Id).Color;
            default: return Card.Tier>1?Gold:Mint;
            }
        };
        const auto KindOf=[&](const FCard& Card) -> FString {
            switch(Card.Kind)
            {
            case EKind::Gun: return TEXT("PRIMARY WEAPON");
            case EKind::Melee: return TEXT("MELEE WEAPON");
            case EKind::Grenade: return TEXT("GRENADE");
            case EKind::Spell: return TEXT("SPELL");
            case EKind::Path: return FString::Printf(TEXT("%s PATH    /    RANK %d"),Op.Name,Card.Tier).ToUpper();
            case EKind::Artifact: return TEXT("RELIC");
            case EKind::Surge:
            {
                const FString Type=FString(VMSurge::Info(Card.Id).Grade)+TEXT(" SURGE");
                if(Card.Mod>0) return (Type+TEXT("   /   REPLACE ")+VMSurge::Info(Card.Mod-1).Name).ToUpper();
                return (Type+(VMSurge::Owned(K,VMSurge::Partner(Card.Id))?TEXT("    /    EVOLVE PAIR"):TEXT(""))).ToUpper();
            }
            default: return Card.Tier>1?TEXT("ENHANCED UPGRADE"):TEXT("UPGRADE");
            }
        };
        const uint32 Accent=TintOf(Pick);
        auto Glyph=[&](const FCard& Card,float CX,float CY,float Scale)
        {
            const uint32 C=TintOf(Card);
            auto Slash=[&](float A,float B,float D,float E,float Stroke=3){
                Line(CX+Scale*A,CY+Scale*B,CX+Scale*D,CY+Scale*E,C,Stroke*Scale);
            };
            if(Card.Kind==EKind::Gun)
            {
                Slash(-24,-8,15,-8,5); Slash(5,-12,-14,-12);
                Slash(-17,-4,10,-4,5); Slash(-5,-15,4,-15,5);
                Slash(11,-6,11,0); Slash(13,-5,23,-5);
                Slash(21,-8,21,-3); Slash(-21,-6,-23,1);
                Slash(-7,-2,-13,12,6); Slash(2,-2,8,10,7);
            }
            if(Card.Kind==EKind::Melee)
            {
                Slash(-18,18,-6,6,5); Slash(-14,-2,2,14,4);
                Slash(-9,2,9,-16,5); Slash(9,-16,19,-19);
                Slash(19,-19,16,-9); Slash(16,-9,-2,9,5);
            }
            if(Card.Kind==EKind::Grenade)
            {
                Slash(-7,-12,-7,-18); Slash(-7,-18,8,-18); Slash(8,-18,18,-8);
                Slash(-9,-9,9,-9); Slash(-8,17,8,17); Slash(-13,4,13,4);
                for(int D:{-1,1})
                {
                    Slash(D*8,-9,D*14,-3); Slash(D*14,-3,D*14,11);
                    Slash(D*14,11,D*8,17); Slash(D*4,-9,D*4,17);
                }
            }
            if(Card.Kind==EKind::Spell)
            {
                for(int D:{-1,1}) for(int E:{-1,1})
                {
                    Slash(0,E*22,D*6,E*6);
                    Slash(D*6,E*6,D*18,0);
                }
                Slash(-17,15,-17,7); Slash(-21,11,-13,11);
                Slash(17,-15,17,-7); Slash(21,-11,13,-11);
            }
            if(Card.Kind==EKind::Path)
            {
                Slash(0,16,0,1,4);
                for(int D:{-1,1})
                {
                    Slash(0,1,D*14,-12,4);
                    Slash(D*14,-12,D*5,-12);
                    Slash(D*14,-12,D*14,-3);
                }
                Diamond(CX,CY+16*Scale,4*Scale,C);
            }
            if(Card.Kind==EKind::Surge)
                VMSurge::Glyph(Card.Id,VMSurge::Owned(K,VMSurge::Partner(Card.Id)),CX,CY,Scale,Line,Diamond);
            if(Card.Kind==EKind::Upgrade)
            {
                for(int D:{-1,1}) for(int I:{-1,0,1})
                    Slash(0,I*12-8,D*16,I*12+1,4);
            }
            if(Card.Kind==EKind::Artifact)
            {
                for(int D:{-1,1})
                {
                    Slash(0,-20,D*16,-10); Slash(0,20,D*16,10);
                    Slash(D*16,-10,D*16,10); Slash(0,0,D*16,-10);
                }
                Slash(0,0,0,20);
                Diamond(CX,CY-10*Scale,4*Scale,C);
            }
        };

        // Let the live equipment model show through its own viewport. Keep
        // type and selection cues legible even over a bright surface.
        const float Left=X+VMCacheLayout::Left,Right=X+36,End=X+660;
        const float Top=Y+VMCacheLayout::Top(0),Bottom=Y+VMCacheLayout::Top(2)+VMCacheLayout::Height;
        const bool Symbol=Pick.Kind==EKind::Upgrade || Pick.Kind==EKind::Artifact || Pick.Kind==EKind::Surge;
        Rect(0,0,W,Top,Ink,.96f);
        Rect(0,Top,Right,253,Ink,.96f);
        Rect(Right,Top,End-Right,253,Ink,Symbol?.92f:.40f);
        Rect(End,Top,W-End,253,Ink,.96f);
        Rect(0,Top+253,W,H-Top-253,Ink,.96f);
        Mark(Left+16,Y-338,.83f);
        Label(FString::Printf(TEXT("V O I D M A R C H      /      %s      /      STOP %02d"),Worlds[R.World],R.Leg).ToUpper(),Left+48,Y-349,18,Ice);
        Label(N(K.Money)+TEXT("   SALVAGE"),End,Y-349,19,Gold,1);
        Label(TEXT("Choose one reward"),Left,Y-299,56);
        Label(FString(Op.Name).ToUpper(),End,Y-296,26,Paper,1);
        const FString Build=K.Path>=0?FString::Printf(TEXT("%s    /    Rank %d of 3"),VMTalents::Name(K.Op,K.Path),K.Rank):TEXT("No path chosen");
        Label(Build,End,Y-259,19,Muted,1);
        for(int I=0;I<3;++I)
        {
            const FCard& Card=Hand[I];
            const bool On=I==Index;
            const uint32 C=TintOf(Card);
            const float B=Y+VMCacheLayout::Top(I);
            const float D=VMCacheLayout::Height,L=VMCacheLayout::Width;
            Rect(Left,B,L,D,On?0x162C3F:0x101E2E);
            Rect(Left,B,112,D,C,On?.14f:.055f);
            Rect(Left,B,On?5:2,D,C,On?1.f:.5f);
            if(On)
            {
                for(float Edge:{B,B+D}) Line(Left,Edge,Left+L,Edge,C,1.8f);
                Line(Left+L,B,Left+L,B+D,C,1.8f);
                Line(Left+L-23,B+61,Left+L-13,B+71,C,3);
                Line(Left+L-13,B+71,Left+L-23,B+81,C,3);
            }
            const float A=Left+135;
            const float Center=Left+57;
            Diamond(Center,B+71,39,C);
            Glyph(Card,Center,B+71,.88f);
            const auto* Trait=Card.Kind==EKind::Gun && Card.Roll.Level>0?&VMWeaponTrait::Info(Card.Id):nullptr;
            const auto* Art=Card.Kind==EKind::Melee && Card.Roll.Level>0?&VMBlade::Info(Card.Id):nullptr;
            const auto* Crystal=(Card.Kind==EKind::Grenade || Card.Kind==EKind::Spell) && Card.Roll.Level>0?
                &VMCore::Info(Card.Id):nullptr;
            if(I==ChargedSlot)
                Label(FString(TEXT("OVERLOAD   /   +2 LEVELS     ")) + KindOf(Card),A,B+17,18,VMJunctionPanel::Storm,0,Trait || Crystal || Art?274:411);
            else Label(KindOf(Card),A,B+17,18,C,0,411);
            Label(VMReward::Name(Card,K),A,B+47,32,On?Paper:0xCFDFEB,0,468);
            if(Trait)
            {
                Label(Trait->Name,Left+L-73,B+17,18,Trait->Color,1,155);
                Label(VMReward::Detail(Card,K),A,B+85,18,On?Paper:Muted,0,478);
                Label(Trait->Rule,A,B+110,18,Trait->Color,0,478);
            }
            else if(Art)
            {
                Label(Art->Name,Left+L-73,B+17,18,Art->Color,1,155);
                Label(VMReward::Detail(Card,K),A,B+85,18,On?Paper:Muted,0,478);
                Label(Art->Effect,A,B+110,18,Art->Color,0,478);
            }
            else if(Crystal)
            {
                Label(VMCorePanel::CoreName(*Crystal),Left+L-73,B+17,18,Crystal->Color,1,155);
                Label(VMReward::Detail(Card,K),A,B+85,18,On?Paper:Muted,0,478);
                Label(Crystal->Effect,A,B+110,18,Crystal->Color,0,478);
            }
            else if(Card.Kind==EKind::Surge)
            {
                const auto& Surge=VMSurge::Info(Card.Id);
                Label(Surge.Trigger,A,B+87,17,C,0,478);
                Label(Surge.Effect,A,B+110,18,On?Paper:Muted,0,478);
            }
            else if(Card.Kind==EKind::Path)
            {
                Label(VMReward::Detail(Card,K),A,B+85,18,On?Paper:Muted,0,478);
                Label(TEXT("After your active    ")+VMFollow::Step(*P,2*K.Op+Card.Id),A,B+110,17,C,0,478);
            }
            else Label(VMReward::Detail(Card,K),A,B+96,20,On?Paper:Muted,0,478);
            Rect(Left+L-54,B+13,34,30,On?C:0x203649);
            Label(N(I+1),Left+L-37,B+16,22,On?Ink:Paper,.5);
        }

        const float A=X+VMCacheLayout::PreviewX,B=Y+VMCacheLayout::PreviewY;
        for(int D:{-1,1}) for(int E:{-1,1})
        {
            const float BX=A+311*D,BY=B+126*E;
            Line(BX,BY,BX-25*D,BY,Accent);
            Line(BX,BY,BX,BY-22*E,Accent);
        }
        if(Pick.Kind==EKind::Surge && VMSurge::Owned(K,VMSurge::Partner(Pick.Id)))
            VMPairPanel::Preview(Pick.Id/2,A,B,Line,Label,Diamond);
        else if(Symbol)
        {
            for(int J=0;J<36;++J)
            {
                const float Angle=J*UE_TWO_PI/36;
                const float DX=FMath::Cos(Angle),DY=FMath::Sin(Angle);
                const float Length=J%3?99.f:108.f;
                Line(A+DX*94,B+DY*94,A+DX*Length,B+DY*Length,Accent,2,J%3?.35f:.9f);
            }
            Diamond(A,B,83,Accent);
            Glyph(Pick,A,B,2.2f);
        }

        const float Info=Y+68,Pad=Right+22;
        Rect(Right,Info,End-Right,Bottom-Info,0x101E2E);
        Rect(Right,Info,End-Right,3,Accent);
        const auto TitleLine=[&](const FString& Text){
            Label(Text,Pad,Info+17,20,Accent,0,579);
            Line(Pad,Info+52,End-22,Info+52,Muted,1,.25f);
        };
        auto InfoLine=[&](int Row,const FString& Text,uint32 ColorCode=Paper){
            Label(Text,Pad,Info+67+Row*39,20,ColorCode,0,579);
        };
        FVMKit After=K;
        VMReward::Apply(Pick,After);
        if(!Symbol && Pick.Kind!=EKind::Path)
            VMReactionPanel::Compare(K,After,A,B+87,Rect,Label);
        if(Pick.Kind==EKind::Path)
        {
            Rect(A+8,B+82,233,32,Ink,.93f);
            Label(FString::Printf(TEXT("BRACER    /    RANK %d"),Pick.Tier),A+124,B+87,17,Accent,.5f,212);
            VMFollowPanel::Reward(*P,Pick.Id,Pick.Tier,Right,Info,Rect,Label);
            if(Pick.Tier<3)
                Label(TEXT("Next rank    /    ")+VMTalents::Benefit(K.Op,Pick.Id,Pick.Tier+1),Pad,Bottom+9,17,Muted,0,578);
        }
        else if(Pick.Kind==EKind::Gun)
        {
            TitleLine(FString::Printf(TEXT("Replace %s    /    %s"),K.Arm().Name,*K.GunRoll.Summary()));
            auto Compare=[&](int Row,const FString& Stat,float Was,float Now,bool Seconds=false){
                InfoLine(Row,Stat,Muted);
                auto Value=[&](float Amount){ return Seconds?FString::Printf(TEXT("%.2f s"),Amount):N(FMath::RoundToInt(Amount)); };
                const bool Better=Seconds?Now<Was:Now>Was;
                const float T=Info+67+Row*39;
                Label(Value(Was),End-199,T,20,Paper,1);
                Label(TEXT(">"),End-153,T,20,Muted,1);
                Label(Value(Now),End-22,T-1,22,FMath::IsNearlyEqual(Now,Was)?Paper:Better?Mint:Red,1);
            };
            Compare(0,TEXT("Damage per shot"),K.Arm().Impact*K.Strength()*K.Arm().Lanes,After.Arm().Impact*After.Strength()*After.Arm().Lanes);
            Compare(1,TEXT("Magazine"),K.MaxAmmo(),After.MaxAmmo());
            Compare(2,TEXT("Reload"),K.ReloadTime(),After.ReloadTime(),true);
            if(Pick.Roll.Level>0)
            {
                const auto& Trait=VMWeaponTrait::Info(Pick.Id);
                const bool Found=K.GunRoll.Level>0;
                const FString Change=!Found?FString(TEXT("Gain gun trait    /    "))+Trait.Name:
                    K.Gun==Pick.Id?FString(TEXT("Keep gun trait    /    "))+Trait.Name:
                    FString::Printf(TEXT("Gun trait    /    %s   >   %s"),VMWeaponTrait::Info(K.Gun).Name,Trait.Name);
                Label(Change,Pad,Bottom+9,18,Trait.Color,0,579);
            }
        }
        else if(Pick.Kind==EKind::Melee)
        {
            TitleLine(FString::Printf(TEXT("Replace %s    /    %s"),Blades[K.Blade],*K.BladeRoll.Summary()));
            InfoLine(0,FString::Printf(TEXT("[%s]    %s"),*P->Button(MeleeKey),Blades[Pick.Id])+
                (Pick.Roll.Level>0?FString(TEXT("    /    Blade art    /    "))+VMBlade::Info(Pick.Id).Name:FString()));
            InfoLine(1,FString::Printf(TEXT("+%.0f%% strike power    /    +%.0f%% radius"),
                100*(Pick.Roll.Strength()-1),100*(Pick.Roll.Radius()-1)),Mint);
            if(Pick.Roll.Level>0)
            {
                InfoLine(2,VMBladePanel::Rule,VMBlade::Info(Pick.Id).Color);
                Label(TEXT("Your old melee weapon drops beside the cache."),Pad,Bottom+9,18,Muted,0,579);
            }
            else InfoLine(2,TEXT("Your old melee weapon drops beside the cache."),Muted);
        }
        else if(Pick.Kind==EKind::Grenade || Pick.Kind==EKind::Spell)
        {
            TitleLine(FString::Printf(TEXT("Replace %s    /    %s"),Powers[K.Power],*K.PowerRoll.Summary()));
            InfoLine(0,VMReward::PowerDescription(Pick.Id));
            InfoLine(1,FString::Printf(TEXT("+%.0f%% %s    /    %.1fs cooldown    /    +%.0f%% radius"),
                100*(Pick.Roll.Strength()-1),Pick.Id==7?TEXT("healing"):TEXT("damage"),
                (Pick.Id==7?18.f:9.f)*Pick.Roll.Recharge(),100*(Pick.Roll.Radius()-1)),Mint);
            if(Pick.Roll.Level>0)
            {
                const auto& Crystal=VMCore::Info(Pick.Id);
                InfoLine(2,VMCorePanel::Rule,Crystal.Color);
                Label(TEXT("Only your newest core stays active. Swapping keeps your cooldown."),Pad,Bottom+9,18,Muted,0,579);
            }
            else InfoLine(2,TEXT("Swapping preserves the remaining cooldown."),Muted);
        }
        else if(Pick.Kind==EKind::Surge)
        {
            const auto& Surge=VMSurge::Info(Pick.Id);
            const auto& Link=VMSurge::Info(VMSurge::Partner(Pick.Id));
            const bool Linked=VMSurge::Evolved(After,Pick.Id);
            if(Pick.Mod>0) TitleLine(FString::Printf(TEXT("Swap out %s   /   Keep your other two surges"),VMSurge::Info(Pick.Mod-1).Name));
            else TitleLine(FString::Printf(TEXT("Run surge    /    Slot %d of 3    /    Stays between planets"),FMath::CountBits(uint64(After.Surges))));
            InfoLine(0,FString::Printf(TEXT("%s   %s"),Linked?TEXT("EVOLVES NOW WITH"):TEXT("EVOLVES WITH"),Link.Name),Linked?Gold:Link.Color);
            InfoLine(1,FString::Printf(TEXT("%s   /   %s"),Surge.Name,Surge.Evolution),Linked?Mint:Paper);
            InfoLine(2,FString::Printf(TEXT("%s   /   %s"),Link.Name,Link.Evolution),Linked?Mint:Paper);
        }
        else if(Pick.Kind==EKind::Upgrade)
        {
            TitleLine(TEXT("Equipment upgrade    /    Lasts for this run"));
            auto Benefit=[&](const FVMKit& Kit){
                switch(Pick.Id)
                {
                case 0: return N(Kit.MaxAmmo())+TEXT(" rounds");
                case 1: return FString::Printf(TEXT("%.2fx stability"),Kit.Stability());
                case 2: return FString::Printf(TEXT("%.2f s reload"),Kit.ReloadTime());
                case 3: return N(FMath::RoundToInt(60.f/Kit.Period()))+TEXT(" rounds per minute");
                case 4: return FString::Printf(TEXT("%.2fx weapon damage"),Kit.Strength());
                case 5: return FString::Printf(TEXT("%.2fx payload"),Kit.Payload);
                case 7: return FString::Printf(TEXT("%.0f%% movement speed"),100*VMBuild::MoveSpeed(Kit));
                case 8: return FString::Printf(TEXT("+%d%% melee damage"),Kit.EdgePower);
                case 9: return FString::Printf(TEXT("+%d%% weak point damage"),Kit.Precision);
                case 10: return FString::Printf(TEXT("+%d%% dash recharge speed"),Kit.DashRate);
                case 11: return FString::Printf(TEXT("+%d%% ordnance recharge speed"),Kit.OrdnanceRate);
                case 12: return FString::Printf(TEXT("+%d%% damage to shielded foes"),Kit.ShieldBreach);
                case 13: return FString::Printf(TEXT("%.1f%% damage reduction"),100.f*Kit.Armor/(100+Kit.Armor));
                default: return N(FMath::RoundToInt(Kit.MaxHP()))+TEXT(" maximum HP");
                }
            };
            InfoLine(0,TEXT("Current      /    ")+Benefit(K),Muted);
            InfoLine(1,TEXT("Upgraded  /    ")+Benefit(After));
            InfoLine(2,TEXT("Keep your weapon and ordnance."),Muted);
        }
        else
        {
            TitleLine(TEXT("Relic    /    Passive effect"));
            InfoLine(0,Artifacts[Pick.Id].Benefit);
            InfoLine(1,TEXT("Keep your weapon and ordnance."));
            InfoLine(2,TEXT("Inventory   [ ")+P->Button(PackKey)+TEXT(" ]    Review active relics."),Muted);
        }
        Line(Left,Y+305,End,Y+305,Muted,1,.35f);
        Label(PadInput?TEXT("D-pad    Browse       A    Claim       B    Back"):TEXT("W / S    Browse       ENTER    Claim       1 - 3    Quick claim       P    Back"),Left,Y+331,19,Ice);
        Label(TEXT("Click a reward to claim it"),End,Y+331,19,Muted,1);
        return;
    }
    else
    {
        const int Page=P->Screen, Rows=P->Count();
        const int Section=P->Panel;
        const bool EchoArchive=Page==Archive && Section==6;
        const bool ModArchive=Page==Archive && Section==7;
        const bool ModShop=Page==Shop && Section==2;
        const bool ReactionPack=Page==Backpack && Section==VMBuild::Tabs(K);
        const bool EchoPack=Page==Backpack && Section==P->PageTabs()-1;
        const int Start=P->First;
        const int Selected=FMath::Clamp(P->Selected,0,FMath::Max(0,Rows-1));
        const bool Splash=Page==Title;
        const bool Departing=Page==VM::Departure;
        const bool Replacing=Page==VM::Restart;
        if(Departing && (!Ship || R.World<0 || R.World>=6)) return;
        const bool HasCheckpoint=R.CanResume && R.SavedWorld>=0 && R.SavedWorld<6;
        constexpr const TCHAR* Titles[]={
            TEXT(""),TEXT("Operators"),TEXT("Armory"),TEXT("Archive"),TEXT("Mission launch"),
            TEXT("Records"),TEXT("Settings"),TEXT("Reward cache"),TEXT("Field menu"),TEXT("Fabricator"),
            TEXT("VOIDMARCH"),TEXT("Controls"),TEXT("Inventory"),TEXT("Join game"),TEXT("Smaller squad")
        };
        constexpr const TCHAR* Terrain[]={TEXT("Overgrown foothills"),TEXT("Lunar highlands"),TEXT("Basalt canyons"),TEXT("Glacial shelf"),TEXT("Orbital refinery"),TEXT("Lost citadel")};
        constexpr uint32 Orbits[]={0x65E8AC,0xD4E4EE,0xFF936A,0x86D6FF,0xFFD080,0xC699FF};
        auto Dot=[&](float L,float T,float Radius,uint32 Tint)
        {
            for(int I=-int(Radius);I<=int(Radius);++I)
            {
                const float Half=FMath::Sqrt(FMath::Max(0.f,Radius*Radius-I*I));
                Rect(L-Half,T+I,Half*2,1.25f,Tint);
            }
        };

        // Preserve the live scene on the right. The title treatment fades
        // into the orbital view. Terminals use a straight edge and a rail.
        const bool ViewingPilot=Page==Roster || Page==Bench || (Page==Archive && (Section==0 || Section==4));
        const bool Overview=Page==Bench && Section==VMArmory::Overview;
        const bool AbilityPage=Page==Bench && (Section==VMArmory::Active || Section==VMArmory::Passive);
        const bool HiddenPilot=Page==Roster && Section==0 && Selected>=2 && VMArchive::Hidden(R,0,Selected-2);
        Rect(0,0,W,H,0x010711,Splash || ViewingPilot?.12f:.38f);
        Rect(0,0,Splash?507:694,H,Ink,Splash?.97f:.96f);
        if(Splash)
        {
            for(int I=0;I<86;++I)
                Rect(507+4*I,0,4.5f,H,Ink,.97f*(1-FMath::SmoothStep(0.f,85.f,float(I))));
            Rect(49,53,70,3,Ice);
            Label(BladeRange?TEXT("B L A D E    R A N G E"):CoreRange?TEXT("O R D N A N C E    R A N G E"):
                TEXT("S O L A R    E X P E D I T I O N"),136,43,17,Ice);
            Mark(99,129,2.52f);
            Label(TEXT("VOIDMARCH"),176,77,88,Paper,0,462);
            Line(49,182,644,182,Ice,1,.32f);
        }
        else
        {
            Rect(692,0,2,H,Ice,.32f);
            Mark(66,55,.81f);
            Label(TEXT("V O I D M A R C H"),100,44,17,Ice);
            if(Page==Archive || Page==Roster || Page==Bench)
                Label(FString::Printf(TEXT("LEVEL %d     /     %d POINTS"),R.Level(),R.Points),643,44,17,Gold,1,365);
            else if(Page==Backpack)
                Label(FString::Printf(TEXT("%d INSIGHT     /     %d SALVAGE"),K.Insights,K.Money),643,44,17,Gold,1,340);
            else if(Page==Shop)
                Label(N(K.Money)+TEXT("  SALVAGE"),643,44,17,Gold,1);
            else if(Page==Launch || Page==Pause || Departing || Replacing)
                Label(FString::Printf(TEXT("SQUAD     %d / 4"),S->Team().Num()),643,44,17,Muted,1);
            if(Departing) Label(FString::Printf(TEXT("%s secured"),Worlds[R.World]),46,80,51,Paper,0,597);
            else if(Replacing) Label(TEXT("Replace checkpoint?"),46,80,51,Paper,0,597);
            else if(Page>=0 && Page<int(UE_ARRAY_COUNT(Titles))) Label(Titles[Page],46,80,51);
        }
        VMRejoin::FReview Review;
        const bool HostReview=P->HasAuthority() && (Page==ReviewCrew || (Page==Launch && Selected==6));
        if(HostReview) Review=VMRejoin::Review(*S);
        const bool Changed=Page==ReviewCrew && (!Review.Problem.IsEmpty() || Review.Slots!=P->ReviewedSlots);
        FString Hint;
        if(Page==ReviewCrew) Hint=Changed?TEXT("Squad changed. Return to Mission launch."):
            FString::Printf(TEXT("%d of %d saved profiles are here, including the host."),Review.Slots.Num(),R.SavedCount);
        if(Page==Launch) Hint=HuntTour?TEXT("Crown hunts    /    Choose an elite to fight"):ClassTour?TEXT("Class practice    /    Pick a path to try in room 2"):ReactionTour?TEXT("Reaction practice    /    Try each loadout in room 2"):ComboTour?TEXT("Surge practice    /    Start at room 5    /    No campaign saves"):Tour?TEXT("Planet tour    /    Start at room 2    /    No campaign saves"):
            P->HasAuthority()?TEXT("Start on Earth. Preview the route below."):TEXT("The host launches the expedition. Preview your route.");
        if(Replacing) Hint=TEXT("Starting on Earth ends the suspended expedition.");
        if(Departing) Hint=Tour?TEXT("Planet tour    /    Practice only"):CanPush?
            TEXT("Extract for points or carry your build to the next world."):TEXT("Final destination    /    Extract to complete the expedition.");
        if(Page==Pause) Hint=BladeRange?TEXT("Blade range paused"):CoreRange?TEXT("Ordnance range paused"):
            VMRange::Enabled(*S)?TEXT("Weapon range paused"):S->Team().Num()>1?TEXT("Squad session    /    Combat continues"):BaseNow?TEXT("Orbital base"):TEXT("Expedition paused");
        if(Page==Records) Hint=FString::Printf(TEXT("%d XP     /     %d %s     /     %d %s"),R.XP,
            R.Points,R.Points==1?TEXT("point"):TEXT("points"),R.Victories,R.Victories==1?TEXT("extraction"):TEXT("extractions"));
        if(Page==Backpack)
        {
            const TCHAR* Note=VMRelic::Complete(K)?TEXT("Field crates now offer Vital shards"):TEXT("Effects last for this run");
            Hint=FString::Printf(TEXT("%d of %d relics active     /     %s"),VMRelic::Active(K),VMRelic::Count,Note);
        }
        if(P->PageTabs()>1)
        {
            constexpr const TCHAR* Books[]={TEXT("Operators"),TEXT("Guns"),TEXT("Gear"),TEXT("Augments"),TEXT("Finishes"),TEXT("Run finds"),TEXT("Echoes"),TEXT("Mods")};
            constexpr const TCHAR* Panels[]={TEXT("Roster"),TEXT("Augments & finishes")};
            const int Tabs=P->PageTabs();
            const float Span=595.f/Tabs;
            for(int I=0; I<Tabs; ++I)
            {
                const TCHAR* Name=Page==Keys?(I?TEXT("Controller"):TEXT("Keyboard & mouse")):
                    Page==Settings?(I?TEXT("Display & sound"):TEXT("Gameplay")):
                    Page==Shop?(I==2?TEXT("Conversions   /   Free"):I?TEXT("Rotating stock   /   6"):TEXT("Upgrades & services")):
                    Page==Archive?Books[I]:Page==Backpack?(I==Tabs-1?TEXT("Echoes"):I==Tabs-2?TEXT("Reactions"):VMBuild::Tab(K,I)):Panels[I];
                const float L=48+Span*I;
                Rect(L,149,Span-3,37,Section==I?0x183646:0x101F2F);
                if(Section==I) Rect(L,185,Span-3,2,Ice);
                Label(Name,L+Span*.5f,156,18,Section==I?Ice:Muted,.5f,Span-12);
            }
        }
        else if(!Hint.IsEmpty()) Label(Hint,49,154,20,Muted,0,595);

        if(Overview)
        {
            Label(FString(Op.Name).ToUpper(),49,155,21,Paper,0,200);
            Label(FString(Cards[K.Op].Species)+FString::Printf(TEXT("   /   %.0f HP   /   %.0f%% speed"),Op.HP,Op.Speed*100),
                642,155,19,Muted,1,382);
            Line(48,189,643,189,Muted,1,.32f);
        }
        else if(Page==Bench)
        {
            Rect(48,149,163,37,0x173343);
            Line(72,160,65,167,Ice,2); Line(65,167,72,174,Ice,2);
            Label(TEXT("Loadout"),86,155,20,Ice);
            Label(FString(VMArmory::Slots[Section]).ToUpper(),232,155,20,Paper);
            Label(Op.Name,643,155,19,Muted,1,210);
        }
        // The same five pictograms appear on the slot and its chooser.
        auto SlotMark=[&](int Part,float L,float T,uint32 C)
        {
            auto Stroke=[&](int A,int B,int D,int E){Line(L+A,T+B,L+D,T+E,C,2.6f);};
            if(Part==VMArmory::Gun)
            {
                Rect(L-16,T-8,25,10,C); Rect(L+9,T-6,10,4,C);
                Rect(L-19,T-5,5,8,C); Rect(L-5,T-11,10,3,C);
                Stroke(-10,1,-14,10); Stroke(-14,10,-9,10); Stroke(-9,10,-6,2);
                Stroke(1,2,4,10); Stroke(4,10,9,10); Stroke(9,10,6,2);
            }
            if(Part==VMArmory::Blade)
            {
                Stroke(-9,3,9,-15); Stroke(9,-15,16,-16); Stroke(16,-16,15,-9);
                Stroke(15,-9,-3,9); Stroke(-13,0,0,13); Stroke(-6,6,-15,15);
                Stroke(-17,13,-13,17); Stroke(-2,2,10,-10);
            }
            if(Part==VMArmory::Ordnance)
            {
                Stroke(-6,-9,-13,-2); Stroke(-13,-2,-13,8); Stroke(-13,8,-6,15);
                Stroke(-6,15,6,15); Stroke(6,15,13,8); Stroke(13,8,13,-2);
                Stroke(13,-2,6,-9); Stroke(6,-9,-6,-9); Rect(L-5,T-15,10,6,C);
                Stroke(4,-15,12,-15); Stroke(12,-15,17,-6); Diamond(L,T+3,5,C);
            }
            if(Part==VMArmory::Active)
            {
                Stroke(2,-16,-11,2); Stroke(-11,2,0,2); Stroke(0,2,-3,16);
                Stroke(-3,16,11,-3); Stroke(11,-3,0,-3); Stroke(0,-3,2,-16);
                Stroke(-16,-5,-10,-13); Stroke(16,4,10,13);
            }
            if(Part==VMArmory::Passive)
            {
                Stroke(-14,-10,0,-16); Stroke(0,-16,14,-10); Stroke(14,-10,12,5);
                Stroke(12,5,0,16); Stroke(0,16,-12,5); Stroke(-12,5,-14,-10);
                Diamond(L,T-1,6,C);
            }
        };
        if(Page==VM::Squad)
        {
            const auto Crew=VMSquadView::Roster(*P);
            if(Crew.IsEmpty()) return;
            const int Pick=FMath::Clamp(Selected,0,Crew.Num()-1);
            const auto& Pilot=*Crew[Pick];
            const auto& Kit=Pilot.Kit;
            const auto View=VMSquadView::Inspect(Kit,Cards[Kit.Op].Action);
            auto Seat=[&](const AVMPilot& A){return FString::Printf(TEXT("P%d"),VMSquadView::Number(Crew,A));};
            const uint32 Glow=VMSpecies::Palette[Kit.Op].Glow;
            const bool Online=Crew.Num()>1 || !P->HasAuthority();
            Label(TEXT("Squad"),46,80,51);
            Label(FString::Printf(TEXT("%d / 4   PLAYERS"),Crew.Num()),643,44,17,Muted,1);
            Label(BaseNow?TEXT("Orbital base"):Online?TEXT("Combat continues while you inspect the squad"):
                TEXT("Expedition paused"),49,154,20,Online && !BaseNow?Gold:Muted,0,595);
            for(int I=0;I<Crew.Num();++I)
            {
                const auto& Member=*Crew[I];
                const auto& Load=Member.Kit;
                const auto Tint=VMSpecies::Palette[Load.Op].Glow;
                const float Top=209+I*52;
                const bool On=I==Pick;
                Rect(48,Top,595,46,On?0x1C3E51:0x122536,On?.98f:.81f);
                if(On) Rect(48,Top,Contrast?8:4,46,Contrast?Paper:Tint);
                Label(Seat(Member),77,Top+13,17,Tint,.5);
                Label(Ops[Load.Op].Name,111,Top+10,22,On?Paper:0xC9D9E5,0,130);
                if(Crew[I]==P) Label(TEXT("YOU"),252,Top+13,16,Ice,0,43);
                Label(Load.Arm().Name,307,Top+12,18,On?Paper:Muted,0,172);
                if(Load.HP>0)
                {
                    const float Ratio=Load.HP/Load.MaxHP();
                    Label(FString::Printf(TEXT("%d / %.0f HP"),FMath::CeilToInt(Load.HP),Load.MaxHP()),
                        624,Top+6,16,Paper,1,132);
                    Bar(496,Top+32,128,Ratio,Ratio<.3f?Red:Mint,4);
                }
                else Label(TEXT("Downed"),624,Top+11,19,Red,1,128);
            }

            // Leave the squad rows at the shared 52-pixel click targets.
            // Use the remaining space for the selected player's upgrades.
            const float Up=268+42*Crew.Num();
            Label(Seat(Pilot)+TEXT("    /    UPGRADES"),49,Up,17,Glow,0,300);
            Label(FString::Printf(TEXT("+%d max HP"),Kit.Vitality),643,Up,17,Kit.Vitality?Mint:Muted,1,234);
            constexpr const TCHAR* Stats[]={TEXT("Damage"),TEXT("Fire rate"),TEXT("Magazine"),
                TEXT("Handling"),TEXT("Reload speed"),TEXT("Payload")};
            static_assert(UE_ARRAY_COUNT(Stats)==UE_ARRAY_COUNT(View.Bonus));
            for(int I=0;I<int(UE_ARRAY_COUNT(Stats));++I)
            {
                const float L=48+I%3*201,T=Up+35+I/3*46;
                Rect(L,T,193,40,0x102335,.97f);
                Label(Stats[I],L+11,T+9,17,Muted,0,107);
                Label(FString::Printf(TEXT("+%d%%"),View.Bonus[I]),L+182,T+8,18,View.Bonus[I]?Mint:Muted,1,60);
            }
            Label(TEXT("AUGMENT"),49,Up+145,16,Muted,0,103);
            Label(View.Augment,173,Up+142,20,Paper,0,467);
            Label(TEXT("PATH"),49,Up+184,16,Muted,0,103);
            Label(View.Path,173,Up+180,22,Kit.Path<0?Muted:Gold,0,467);
            Label(View.PathEffect,173,Up+211,18,Paper,0,467);
            if(!BaseNow && &Pilot==P)
            {
                const bool Done=(R.Mastery&(1<<Kit.Op))!=0;
                const bool EarnedTrait=(R.TraitMastery&(1<<Kit.Op))!=0;
                Label(Done?FString(TEXT("Active challenge complete")):TEXT("Active    /    ")+VMArchive::Counter(Kit,false)+TEXT(" within 6s of skill, then a Hard boss"),
                    49,Up+242,16,Done?Mint:Ice,0,590);
                Label(EarnedTrait?FString(TEXT("Passive challenge complete")):TEXT("Passive    /    ")+VMArchive::Counter(Kit,true)+
                    (Kit.Downs?TEXT("    /    Retry next planet"):TEXT("    /    Final boss, no downs")),
                    49,Up+265,16,EarnedTrait?Mint:Muted,0,590);
            }
            if(P->MessageTime>0 && (BaseNow || &Pilot!=P || Crew.Num()<3)) Label(P->Notice,49,681,17,Gold,0,590);
            Line(48,H-93,644,H-93,Muted,1,.30f);
            Label(PadInput?TEXT("D-pad   Inspect player       B   Back"):
                TEXT("W / S   Inspect player       ESC / RMB   Back"),51,H-65,18,Ice,0,588);

            const float L=(W+694-650)*.5f,T=(H-746)*.5f;
            Rect(L,T,650,746,Ink,.97f);
            Rect(L,T,650,3,Glow);
            Label(Seat(Pilot)+TEXT("    /    LOADOUT"),L+24,T+18,16,Glow);
            Label(N(Kit.Money)+TEXT("  SALVAGE"),L+626,T+18,16,Gold,1,271);
            Label(Ops[Kit.Op].Name,L+23,T+45,36,Paper,0,280);
            Label(FString(Cards[Kit.Op].Species)+TEXT("    /    ")+Coats[Kit.Coat],L+626,T+60,18,Muted,1,308);
            const uint32 Colors[]={Tints[Kit.Arm().Element],Tints[VMMelee::Stats[Kit.Blade].Element],
                VMAbility::Color(VMAbility::PowerId(Kit.Power)),Ice,0xAE9CFF};
            static_assert(UE_ARRAY_COUNT(Colors)==VMArmory::Overview);
            for(int Part=0;Part<VMArmory::Overview;++Part)
            {
                const auto& Item=View.Slots[Part];
                const float Top=T+105+Part*84;
                Rect(L+16,Top,618,79,0x102335);
                SlotMark(Part,L+51,Top+41,Colors[Part]);
                Label(FString(VMArmory::Slots[Part]).ToUpper(),L+88,Top+15,16,Colors[Part],0,106);
                Label(Item.Name,L+205,Top+10,23,Paper,0,302);
                if(Part==VMArmory::Blade && Kit.BladeRoll.Level>0)
                {
                    const auto& Art=VMBlade::Info(Kit.Blade);
                    Label(Art.Name,L+617,Top+14,17,Art.Color,1,99);
                    Label(Item.Detail,L+88,Top+36,16,0xC9D9E5,0,528);
                    Label(FString(TEXT("Parry or 3 hits    /    "))+Art.Effect,L+88,Top+56,16,Art.Color,0,528);
                }
                else if(Part==VMArmory::Ordnance && Kit.PowerRoll.Level>0)
                {
                    const auto& Crystal=VMCore::Info(Kit.Power);
                    Label(Item.Detail,L+88,Top+36,16,0xC9D9E5,0,528);
                    Label(TEXT("Shoot core    /    ")+FString(Crystal.Effect),L+88,Top+56,16,Crystal.Color,0,528);
                }
                else Label(Item.Detail,L+88,Top+47,18,0xC9D9E5,0,528);
                if(Part==VMArmory::Gun)
                    Label(FString::Printf(TEXT("%d / %d"),Kit.Ammo,Kit.MaxAmmo()),L+617,Top+14,17,Muted,1,99);
                if(!BaseNow && Kit.HP>0 && (Part==VMArmory::Ordnance || Part==VMArmory::Active))
                {
                    const float Delay=Part==VMArmory::Active?Pilot.Skill:Pilot.Grenade;
                    Label(Delay>0?N(FMath::CeilToInt(Delay))+TEXT("s"):FString(TEXT("Ready")),
                        L+617,Top+14,17,Delay>0?Gold:Mint,1,99);
                }
            }
            Label(TEXT("SURGES"),L+24,T+541,16,Glow);
            int Socket=0;
            for(int I=0;I<VMSurge::Count;++I) if(VMSurge::Owned(Kit,I))
            {
                const auto& Surge=VMSurge::Info(I);
                const bool Linked=VMSurge::Evolved(Kit,I);
                const float Left=L+122+Socket++*172;
                Diamond(Left,T+551,6,Linked?Gold:Surge.Color);
                Label(Surge.Name,Left+13,T+540,18,Linked?Gold:Paper,0,147);
            }
            if(!Socket) Label(TEXT("None"),L+122,T+540,18,Muted);
            Label(TEXT("ECHOES"),L+24,T+575,16,Glow);
            int EchoSlot=0;
            for(int I=0;I<VMEchoPower::Count;++I) if(Kit.Echoes&(1<<I))
            {
                const auto& Echo=VMEchoPower::Info(I);
                const float Left=L+122+EchoSlot++*172;
                Diamond(Left,T+585,6,Echo.Color);
                Label(Echo.Name,Left+13,T+574,18,Echo.Color,0,147);
            }
            if(!EchoSlot) Label(TEXT("None"),L+122,T+574,18,Muted);
            Label(TEXT("RELICS"),L+24,T+610,16,Glow);
            Label(FString::Printf(TEXT("%d / %d"),VMRelic::Active(Kit),VMRelic::Count),L+626,T+610,17,Muted,1);
            int Shown=0;
            for(int I=0;I<VMRelic::Count;++I) if(Kit.Has(I))
            {
                const float Left=L+30+(Shown%4)*152,Top=T+641+(Shown/4)*32;
                Diamond(Left,Top+11,5,Artifacts[I].Color);
                Label(Artifacts[I].Name,Left+16,Top,18,Paper,0,124);
                ++Shown;
            }
            if(!Shown) Label(TEXT("No relics equipped"),L+24,T+641,19,Muted);
            return;
        }
        FString Caption,Heading,Line1,Line2,Line3,Status;
        const VMWeaponTrait::FInfo* StockTrait=nullptr;
        const VMCore::FInfo* StockCrystal=nullptr;
        const VMBlade::FInfo* StockArt=nullptr;
        uint32 Accent=Ice;
        UGameUserSettings* UserSettings=Page==Settings?UGameUserSettings::GetGameUserSettings():nullptr;
        // Resolve the selected item's detail even if the wheel has panned
        // that row out of the viewport. Only visible rows have hit targets.
        const int End=FMath::Min(Start+9,Rows);
        const bool Detached=Selected<Start || Selected>=End;
        for(int Row=Start;Row<End+int(Detached);++Row)
        {
            const int I=Row==End?Selected:Row;
            const bool Visible=Row<End;
            const float Top=209+(I-Start)*(Page==Bench?VMArmory::Spacing(Section):52);
            const bool On=Selected==I;
            FString Main,Detail;
            bool Locked=false,Equipped=false;
            uint32 Tint=Ice;
            float MainSpace=264;
            const bool RangeMenu=(Splash || Page==Pause) && VMRange::Enabled(*S);
            if(RangeMenu)
            {
                const TCHAR* RangeName=BladeRange?TEXT("Blade range"):CoreRange?TEXT("Ordnance range"):TEXT("Weapon range");
                const TCHAR* RangeDetail=BladeRange?TEXT("Try parries & blade arts"):CoreRange?TEXT("Try grenades & spells"):TEXT("Try all 24 guns");
                Main=I==0?(Splash?RangeName:TEXT("Resume")):I==1?TEXT("Settings"):TEXT("Quit");
                Detail=I==0?RangeDetail:I==1?TEXT("Video, sound & controls"):TEXT("Exit to desktop");
            }
            else if(Splash)
            {
                constexpr const TCHAR* Options[]={TEXT("Play"),TEXT("Settings"),TEXT("Join game"),TEXT("Host game"),TEXT("Quit")};
                Main=Options[I];
                Detail=I==0?TEXT("Enter orbital base"):I==1?TEXT("Video, sound & controls"):
                    I==2?TEXT("Public lobbies & invites"):I==3?VMLobbyPanel::ModeName(S->Lobby.Mode):TEXT("Exit to desktop");
            }
            if(Page==Roster && Section==0)
            {
                const bool Hidden=I>=2 && VMArchive::Hidden(R,0,I-2);
                MainSpace=164;
                Locked=(R.Unlocked&(1<<I))==0;
                Equipped=I==K.Op;
                if(Hidden)
                {
                    Main=TEXT("???");
                    if(On)
                    {
                        Caption=TEXT("UNDISCOVERED");
                        Heading=TEXT("Unknown operator");
                        Line1=TEXT("A secret challenge guards this recruit.");
                        Line2=VMArchive::Requirement(R,0,I-2);
                        Accent=Gold;
                    }
                }
                else
                {
                    const auto& Candidate=Ops[I];
                    Main=Candidate.Name;
                    Tint=VMSpecies::Palette[I].Glow;
                    Detail=FString::Printf(TEXT("%.0f HP"),Candidate.HP);
                    if(On)
                    {
                        Accent=Tint;
                        Caption=FString(Cards[I].Species).ToUpper();
                        Heading=Candidate.Name;
                        Line1=K.Op==I && K.Trait?VMTraits::Description(I):Traits[I];
                        const auto* GunName=Candidate.Gun>=4 && VMArchive::Hidden(R,1,Candidate.Gun-2)?
                            TEXT("???"):Guns[Candidate.Gun].Name;
                        const auto* BladeName=Candidate.Blade>=2 && VMArchive::Hidden(R,2,Candidate.Blade-2)?
                            TEXT("???"):Blades[Candidate.Blade];
                        const auto* PowerName=(R.PowerMask&(1<<Candidate.Power)) || (R.SeenPowers&(1<<Candidate.Power)) ||
                            !Locked?Powers[Candidate.Power]:TEXT("???");
                        Line2=FString::Printf(TEXT("%s    /    %s    /    %s"),GunName,BladeName,PowerName);
                        Line3=FString::Printf(TEXT("%s    /    %s"),VMTalents::Name(I,0),VMTalents::Name(I,1));
                    }
                }
            }
            if(Page==Roster && Section==1)
            {
                const int Id=VMArmory::Extras(R)[I];
                const bool IsPerk=Id<4;
                Main=IsPerk?VMGuide::Title(3,Id):FString(Coats[Id-4]);
                MainSpace=323;
                Equipped=IsPerk?K.Perk==Id:K.Coat==Id-4;
                Detail=IsPerk?TEXT("Augment"):TEXT("Finish");
                if(Id>4) Tint=Paint[Id-4];
                if(On && !IsPerk)
                {
                    Caption=Equipped?TEXT("SUIT    /    EQUIPPED"):TEXT("PREVIEW    /    OWNED");
                    Heading=Main;
                    Line1=FString::Printf(TEXT("%s    /    Wearing %s"),Op.Name,Coats[K.Coat]);
                    Line2=Equipped?TEXT("Your squad sees this finish."):TEXT("Select to equip this finish.");
                    Line3=TEXT("Find more finishes and augments in the Archive.");
                    Accent=Tint;
                }
                if(On && IsPerk)
                {
                    Caption=TEXT("AUGMENT");
                    Heading=Main;
                    const auto Info=VMGuide::Describe(3,Id);
                    Line1=Info.A; Line2=Info.B; Line3=Info.C;
                }
            }
            if(Page==Bench)
            {
                const int Part=Overview?I:Section;
                const int Id=Overview?VMArmory::Worn(K,Part):VMArmory::Item(R,K,Part,I);
                if(Id==INDEX_NONE) continue;
                const bool IsSkill=Part>=VMArmory::Active;
                const bool IsPassive=Part==VMArmory::Passive;
                const bool Owned=VMArmory::Available(R,K,Part,Id);
                const bool Earned=((IsPassive?R.TraitMastery:R.Mastery)&(1<<K.Op))!=0;
                const int Cost=IsPassive?VMArchive::PassiveCost:VMArchive::TacticalCost;
                Equipped=Id==VMArmory::Worn(K,Part);
                FString Effect;
                if(Part==VMArmory::Gun)
                {
                    const auto& Arm=Guns[Id];
                    Main=Arm.Name;
                    Detail=FString::Printf(TEXT("%s    /    %d rounds"),Elements[Arm.Element],Arm.Clip);
                    Tint=Tints[Arm.Element];
                }
                if(Part==VMArmory::Blade)
                {
                    Main=Blades[Id];
                    const auto& Blade=VMMelee::Stats[Id];
                    Detail=FString::Printf(TEXT("%.0f damage    /    %.2f s"),Blade.Damage,Blade.Interval);
                    Tint=Tints[Blade.Element];
                }
                if(Part==VMArmory::Ordnance)
                {
                    Main=Powers[Id];
                    Detail=VM::IsGrenade(Id)?TEXT("Grenade"):TEXT("Spell");
                    Tint=VMAbility::Color(VMAbility::PowerId(Id));
                }
                if(IsSkill)
                {
                    if(IsPassive)
                    {
                        const FString Full=Id?VMTraits::Description(K.Op):Traits[K.Op];
                        if(!Full.Split(TEXT("/"),&Main,&Effect)) Main=Full;
                        Main.TrimEndInline(); Effect.TrimStartInline();
                    }
                    else
                    {
                        Main=Id?VMTactics::Name(K.Op):Op.Skill;
                        Effect=Id?VMTactics::Description(K.Op):Cards[K.Op].Action;
                    }
                    Tint=IsPassive?0xAE9CFF:Ice;
                    Detail=Equipped?TEXT("Equipped"):Owned?TEXT("Equip"):!Earned?
                        FString::Printf(TEXT("Locked    /    %d points"),Cost):FString::Printf(TEXT("Unlock    /    %d points"),Cost);
                }
                if(On && !AbilityPage)
                {
                    Accent=Tint;
                    Caption=FString(VMArmory::Slots[Part]).ToUpper()+(Equipped?TEXT("    /    EQUIPPED"):TEXT("    /    PREVIEW"));
                    Heading=Main;
                    if(IsSkill)
                    {
                        Line1=Effect;
                        Line2=IsPassive?TEXT("Always active"):FString::Printf(TEXT("%s    /    19s cooldown"),*P->Button(SkillKey));
                        Line3=TEXT("Select this slot to compare abilities.");
                    }
                    else
                    {
                        const auto Info=VMGuide::Equipment(Part,Id);
                        Line1=Info.A; Line2=Info.B; Line3=Info.C;
                        if(Part==VMArmory::Blade) Status=VMBladePanel::ParryTip(*P);
                    }
                }
                if(Overview)
                {
                    Rect(48,Top,595,83,On?0x1C3E51:0x102335,.98f);
                    if(On) Rect(48,Top,4,83,Contrast?Paper:Tint);
                    Rect(65,Top+13,57,57,0x081523,.83f);
                    SlotMark(Part,93,Top+42,Tint);
                    Label(FString(VMArmory::Slots[Part]).ToUpper(),142,Top+12,16,Tint,0,220);
                    Label(Main,141,Top+33,27,On?Paper:0xDCE7F1,0,374);
                    const int UnlockedCount=IsSkill?1+int(VMArmory::Available(R,K,Part,1)):VMArmory::Count(R,K,Part);
                    Label(FString::Printf(TEXT("%d available"),UnlockedCount),586,Top+31,17,On?Paper:Muted,1,112);
                    Line(609,Top+34,616,Top+41,On?Ice:Muted,2);
                    Line(616,Top+41,609,Top+48,On?Ice:Muted,2);
                    continue;
                }
                if(AbilityPage)
                {
                    const uint32 Tone=Owned?(Equipped?Mint:Tint):Gold;
                    Rect(48,Top,595,130,On?0x1C3E51:0x102335,.98f);
                    if(On) Rect(48,Top,4,130,Contrast?Paper:Tone);
                    Label(Main,69,Top+12,27,Paper,0,340);
                    Label(Detail,622,Top+18,18,Tone,1,195);
                    Label(Effect,69,Top+54,20,0xDCE7F1,0,552);
                    if(Id)
                        Label(Earned?FString(TEXT("Challenge complete")):TEXT("This planet    /    ")+VMArchive::Feat(K.Op,IsPassive),
                            69,Top+94,17,Earned?Mint:Muted,0,552);
                    else Label(IsPassive?TEXT("Always active"):TEXT("19s cooldown"),69,Top+94,17,Muted,0,552);
                    continue;
                }
            }
            if(ModShop || ModArchive)
            {
                const int Id=ModArchive?I+1:VMConversion::Option(R,I);
                const bool Hidden=ModArchive && VMConversion::Hidden(R,Id);
                Main=Hidden?TEXT("???"):VMConversion::Name(Id);
                Equipped=ModShop && K.Conversion==Id;
                Tint=Hidden?Muted:VMConversion::Color(Id);
                Detail=Hidden?TEXT("Undiscovered"):ModArchive?TEXT("Field tested"):
                    Equipped?TEXT("Installed"):Id==VMConversion::Stock?TEXT("Restore"):TEXT("Install free");
            }
            else if(EchoArchive || EchoPack)
            {
                const int Id=EchoArchive?I:VMEcho::Item(K,I);
                const bool Known=Id>=0 && Id<VMEchoPower::Count && (!EchoArchive || (R.SeenEchoes&(1<<Id)));
                if(Known)
                {
                    const auto& Entry=VMEchoPower::Info(Id);
                    Main=Entry.Name;
                    Detail=Entry.Trigger;
                    Tint=Entry.Color;
                    Equipped=EchoPack && (K.Echoes&(1<<Id));
                }
                else
                {
                    Main=EchoArchive?TEXT("???"):TEXT("No echoes collected");
                    if(EchoArchive) Detail=TEXT("Undiscovered");
                    else if(K.EchoTrial>=0 && R.Stage==Fight) Detail=VMEcho::Tracker(R,K);
                    else Detail=K.EchoTrial>=0?TEXT("Trial accepted"):TEXT("Find an Echo vault");
                    Tint=Muted;
                }
            }
            else if(Page==Archive && Section==5)
            {
                const auto Entry=VMFinds::Read(R,K,I);
                Main=Entry.Name;
                Detail=Entry.Detail;
                Tint=Entry.Tint;
                if(On)
                {
                    Caption=Entry.Caption;
                    Accent=Entry.Tint;
                    Heading=Entry.Known?Main:Detail;
                    Line1=Entry.First;
                    Line2=Entry.Second;
                    Line3=Entry.Third;
                    Status=Entry.Status;
                    VMFinds::Draw(Entry,R,W,H,Rect,Label,Line,Diamond);
                }
            }
            else if(Page==Archive)
            {
                const bool Hidden=VMArchive::Hidden(R,Section,I);
                const bool Owned=R.HasUnlock(Section,I);
                Main=Hidden?TEXT("???"):VMGuide::Title(Section,I);
                MainSpace=263;
                const FString Gate=VMArchive::Requirement(R,Section,I);
                const int Cost=Price(Section,I);
                Equipped=(Section==3 && K.Perk==I)||(Section==4 && K.Coat==I+1);
                Detail=Owned?TEXT("Unlocked"):N(Cost)+(Cost==1?TEXT(" point"):TEXT(" points"));
                if(!Gate.IsEmpty()) Detail=Hidden?(Gate.StartsWith(TEXT("Secret"))?TEXT("Challenge"):TEXT("Undiscovered")):Gate;
                Tint=Owned?Mint:Gate.IsEmpty() && R.Points>=Cost?Gold:Muted;
                if(On)
                {
                    constexpr const TCHAR* Types[]={TEXT("OPERATOR"),TEXT("GUN"),TEXT("GEAR"),TEXT("AUGMENT"),TEXT("FINISH")};
                    Caption=FString(Types[Section])+(Owned?TEXT("    /    UNLOCKED"):Hidden?TEXT("    /    UNDISCOVERED"):TEXT("    /    ARCHIVE"));
                    Accent=Hidden?Gold:Owned?Mint:Ice;
                    Heading=Hidden?(Section==0?TEXT("Unknown operator"):TEXT("Unknown item")):Main;
                    if(Hidden)
                    {
                        const bool Challenge=Gate.StartsWith(TEXT("Secret"));
                        Line1=Challenge?Gate:Section==2 && I>=3?TEXT("Take this power on an expedition."):
                            Section==3 && !(R.SeenAugments&(1<<I))?Gate:TEXT("Secret challenge complete.");
                        Line2=Section==0?(I==11?TEXT("Stay up for the entire planet through that fight."):
                            TEXT("The operator joins your roster automatically.")):
                            (Section==2 && I>=3)?TEXT("Find powers in caches, field drops and depots."):
                            Section==3?TEXT("A run bonus reveals its matching augment."):
                            TEXT("Identity revealed on unlock.");
                    }
                    else
                    {
                        const auto Info=VMGuide::Describe(Section,I);
                        Line1=Info.A; Line2=Info.B; Line3=Info.C;
                    }
                    if(Section==0 && Hidden) Status=TEXT("Challenge only    /    No level or point cost");
                    else if(Hidden && ((Section==2 && I>=3) || (Section==3 && !(R.SeenAugments&(1<<I)))))
                        Status=Gate.StartsWith(TEXT("Secret"))?TEXT("Complete the challenge first."):
                            TEXT("Discover in a run to reveal this entry.");
                    else if(Owned)
                    {
                        Status=VMArchive::Proof(R,Section,I);
                        if(Status.IsEmpty()) Status=Section<3?TEXT("Available in your loadout."):Equipped?TEXT("Select to remove."):TEXT("Select to equip.");
                    }
                    else
                    {
                        const FString HintText=Gate.StartsWith(TEXT("Secret"))?TEXT("Complete the challenge"):!Gate.IsEmpty()?Gate:
                            R.Points<Cost?
                            FString::Printf(TEXT("Earn %d more"),Cost-R.Points):TEXT("Select to unlock");
                        Status=FString::Printf(TEXT("%d %s    /    %s"),Cost,Cost==1?TEXT("point"):TEXT("points"),*HintText);
                    }
                }
            }
            if(Page==ReviewCrew)
            {
                Main=I==0?TEXT("Cancel"):Changed?TEXT("Review changes"):TEXT("Continue without them");
                Detail=I==0?TEXT("Keep all profiles"):Changed?TEXT("Back to launch"):TEXT("Remove missing profiles");
                Tint=I==0?Mint:Gold;
            }
            if(Replacing)
            {
                Main=I?TEXT("Start over"):TEXT("Cancel");
                Detail=I?TEXT("New run on Earth"):TEXT("Keep checkpoint");
                Tint=I?Red:Mint;
            }
            if(Departing)
            {
                const bool Push=I==1 && CanPush;
                Main=Push?TEXT("Push deeper"):TEXT("Extract");
                Detail=Push?FString(Worlds[R.World+1]):Tour?FString(TEXT("Return to base")):
                    FString::Printf(TEXT("Bank +%d points"),R.Payout());
                Tint=Push?Gold:Mint;
                if(On)
                {
                    Accent=Tint;
                    Caption=Push?TEXT("NEXT DESTINATION"):TEXT("RETURN TO BASE");
                    Heading=Push?Worlds[R.World+1]:TEXT("Orbital base");
                    if(Push)
                    {
                        auto Next=R;
                        ++Next.World;
                        Next.Leg=2;
                        Line1=FString::Printf(TEXT("First objective    /    %s"),*VMObjective::Title(Next));
                        Next.Leg=3;
                        Line2=FString::Printf(TEXT("First hazard    /    %s"),VMArena::AttackTitle(Next));
                        Line3=TEXT("Keep your gear, upgrades and salvage.");
                    }
                    else
                    {
                        Line1=Tour?FString(TEXT("Campaign progress unchanged.")):
                            FString::Printf(TEXT("Balance after extraction    /    %d points"),R.Points+R.Payout());
                        Line2=TEXT("Leave run gear and salvage behind.");
                        Line3=Tour?TEXT("Choose another planet to practice."):TEXT("Your next expedition starts on Earth.");
                    }
                }
            }
            if(Page==Launch)
            {
                if(I==6)
                {
                    Main=TEXT("Continue expedition");
                    Detail=R.SavedWorld>=0 && R.SavedWorld<6 ? FString::Printf(TEXT("%s    /    Leg %d"),Worlds[R.SavedWorld],R.SavedLeg) : FString(TEXT("Resume checkpoint"));
                    Tint=Mint;
                }
                else
                {
                    Main=Worlds[I]; Locked=I>R.Furthest; Tint=Orbits[I];
                    Detail=HuntTour?VMCrown::Info(I).Name:ClassTour?VMTalents::Name(K.Op,I%2):ReactionTour?VMReaction::Name(I):ComboTour?VMPair::Info(VMPair::PracticePair(I)).Name:Tour?Terrain[I]:I==0?TEXT("Start expedition"):
                        (R.ClearMask&(1<<I))?TEXT("Cleared    /    Preview"):TEXT("On route    /    Preview");
                }
                if(On)
                {
                    Caption=I==6?TEXT("CHECKPOINT"):Tour?TEXT("PLANET TOUR"):Locked?TEXT("LOCKED"):
                        I==0?TEXT("NEW EXPEDITION"):TEXT("ROUTE PREVIEW");
                    Heading=Main;
                    Line1=I==6?FString::Printf(TEXT("Saved squad    /    %d"),FMath::Max(1,R.SavedCount)):
                        Locked && I>0?FString::Printf(TEXT("Defeat the final boss on %s."),Worlds[I-1]):
                        I>0 && !Tour?FString::Printf(TEXT("Push deeper from %s."),Worlds[I-1]):FString(Terrain[I]);
                    Line2=I==6?Detail:FString::Printf(TEXT("%s    /    %s"),Tour?TEXT("Objective"):TEXT("Featured objective"),*VMObjective::Title(I));
                    Line3=I==6?TEXT("The host resumes the saved loadouts."):FString::Printf(TEXT("%s    /    %s"),Tour?TEXT("Boss hazard"):TEXT("Featured hazard"),VMArena::AttackTitle(I));
                    if(HuntTour && I<6)
                    {
                        const auto& Elite=VMCrown::Info(I);
                        Caption=TEXT("CROWN HUNT    /    ")+FString(Worlds[I]).ToUpper();
                        Heading=FString(Elite.Name)+TEXT(" crown");
                        Line1=Elite.Danger;
                        Line2=TEXT("Interrupt with an eye shot or melee hit.");
                        Line3=TEXT("Kill the elite to take its power.");
                    }
                    else if(ClassTour && I<6)
                    {
                        const int Id=2*K.Op+I%2;
                        Caption=TEXT("CLASS PRACTICE    /    ")+FString(Op.Name).ToUpper();
                        Heading=VMTalents::Name(K.Op,I%2);
                        Line1=TEXT("1    ")+VMFollow::Start(*P);
                        Line2=TEXT("2    ")+VMFollow::Step(*P,Id)+TEXT(" within 6 seconds");
                        Line3=VMFollow::Info(Id).Effect;
                    }
                    else if(ReactionTour && I<6)
                    {
                        Caption=TEXT("REACTION PRACTICE");
                        Heading=VMReaction::Name(I);
                        FVMKit Sample;
                        VMReaction::Equip(Sample,I);
                        Line1=VMReactionPanel::Move(*P,Sample,I==VMReaction::Shatter?1:0);
                        Line2=VMReactionPanel::Move(*P,Sample,I==VMReaction::Shatter?0:1);
                        Line3=TEXT("Hit the same enemy twice within 3 seconds.");
                    }
                    else if(ComboTour && I<6)
                    {
                        const int Pair=VMPair::PracticePair(I);
                        const auto& Combo=VMPair::Info(Pair);
                        Caption=TEXT("SURGE PRACTICE");
                        Heading=Combo.Name;
                        Line1=FString::Printf(TEXT("%s  +  %s"),VMSurge::Info(2*Pair).Name,VMSurge::Info(2*Pair+1).Name);
                        Line2=FString::Printf(TEXT("%s  +  %s   /   %.0f s"),VMPair::Follow(2*Pair),VMPair::Follow(2*Pair+1),Combo.Window);
                        Line3=Combo.Effect;
                    }
                    if(I==6 && HostReview && (!Review.Problem.IsEmpty() || Review.Smaller))
                    {
                        Caption=Review.Smaller?TEXT("REVIEW REQUIRED"):TEXT("CANNOT CONTINUE");
                        Line3=Review.Smaller?TEXT("Check who is missing before continuing."):TEXT("The saved squad is unchanged.");
                        Tint=Gold;
                    }
                    Accent=Tint;
                }
            }
            if(Page==Shop && !ModShop)
            {
                MainSpace=340;
                const auto O=Section?VMFabricator::Offer(R,K,I):VMFabricator::FOffer{};
                const int Cost=Section?O.Price:K.Price(I);
                const bool Ready=!Section && ((I==6 && K.HP>=K.MaxHP()) ||
                    (I==7 && P->Skill<=0 && P->Grenade<=0 && P->Swing<=0));
                Detail=O.Sold?TEXT("Purchased"):Ready?(I==6?TEXT("Full health"):TEXT("Ready")):N(Cost)+TEXT(" salvage");
                Tint=Ready || O.Sold || K.Money<Cost?Muted:Section?Mint:Gold;
                if(!Section) Main=Upgrades[I];
                else if(O.Trim) Main=TEXT("Tactical accelerator");
                else Main=VMReward::Name(O.Card,K);
                if(On)
                {
                    Accent=Section?Mint:Ice;
                    Heading=Main;
                    Status=Ready || O.Sold?Detail:K.Money<Cost?N(Cost-K.Money)+TEXT(" more salvage needed"):
                        FString::Printf(TEXT("Spend %d salvage    /    %d left"),Cost,K.Money-Cost);
                    if(!Section)
                    {
                        constexpr const TCHAR* Help[]={
                            TEXT("Carry more rounds per magazine and refill it now."),
                            TEXT("Tighten your spread and control recoil."),
                            TEXT("Spend less time reloading each magazine."),
                            TEXT("Fire more shots per second."),
                            TEXT("Hit harder with every shot from your gun."),
                            TEXT("Increase damage from grenades and offensive spells."),
                            TEXT("Recover up to 60 HP without raising your maximum."),
                            TEXT("Reset tactical, ordnance and melee cooldowns.")};
                        static_assert(UE_ARRAY_COUNT(Help)==UE_ARRAY_COUNT(Upgrades));
                        Caption=I<6?TEXT("RUN UPGRADE"):TEXT("INSTANT SERVICE");
                        Line1=Help[I];
                        Line2=VMFabricator::Compare(K,I);
                        if(I<5) Line3=FString(TEXT("Equipped    /    "))+K.Arm().Name;
                        if(I==5) Line3=K.Power==7?TEXT("Does not increase Mender healing."):Powers[K.Power];
                    }
                    else if(O.Trim)
                    {
                        Caption=TEXT("ACTIVE ABILITY    /    RUN UPGRADE");
                        Line1=FString(TEXT("Reduce the cooldown of "))+ (K.Alt?VMTactics::Name(K.Op):Op.Skill);
                        auto Next=K;
                        Next.TacticalTrim=FMath::Min(K.TacticalTrim+O.Trim,FVMKit::MaxTrim);
                        if(!O.Sold) Line2=FString::Printf(TEXT("Cooldown    %.1fs   >   %.1fs"),K.TacticalCooldown(),Next.TacticalCooldown());
                        Line3=TEXT("Applies from your next cast.");
                    }
                    else
                    {
                        using VMReward::EKind;
                        const auto& C=O.Card;
                        Line1=VMReward::Detail(C,K);
                        if(C.Kind==EKind::Gun)
                        {
                            Caption=TEXT("FIREARM    /    EQUIP");
                            if(C.Roll.Level>0) StockTrait=&VMWeaponTrait::Info(C.Id);
                            auto Next=K;
                            VMReward::Apply(C,Next);
                            Line2=FString::Printf(TEXT("Damage per shot   %.0f > %.0f    /    Magazine   %d > %d"),
                                K.Arm().Impact*K.Arm().Lanes*K.Strength(),Next.Arm().Impact*Next.Arm().Lanes*Next.Strength(),
                                K.MaxAmmo(),Next.MaxAmmo());
                            Line3=FString::Printf(TEXT("Equipped    %s    /    %s"),K.Arm().Name,*K.GunRoll.Summary());
                        }
                        else if(C.Kind==EKind::Grenade || C.Kind==EKind::Spell)
                        {
                            Caption=C.Kind==EKind::Spell?TEXT("SPELL    /    EQUIP"):TEXT("GRENADE    /    EQUIP");
                            if(C.Roll.Level>0) StockCrystal=&VMCore::Info(C.Id);
                            Line2=VMReward::PowerDescription(C.Id);
                            Line3=FString::Printf(TEXT("Equipped    %s    /    %s"),Powers[K.Power],*K.PowerRoll.Summary());
                        }
                        else if(C.Kind==EKind::Melee)
                        {
                            Caption=TEXT("MELEE    /    EQUIP");
                            if(C.Roll.Level>0) StockArt=&VMBlade::Info(C.Id);
                            Line2=FString::Printf(TEXT("Strike power   %.2fx > %.2fx    /    Radius   %.2fx > %.2fx"),
                                K.BladeRoll.Strength(),C.Roll.Strength(),K.BladeRoll.Radius(),C.Roll.Radius());
                            Line3=FString::Printf(TEXT("Equipped    %s    /    %s"),Blades[K.Blade],*K.BladeRoll.Summary());
                        }
                        else Caption=C.Kind==EKind::Artifact?TEXT("RELIC    /    THIS RUN"):TEXT("RUN UPGRADE");
                    }
                }
            }
            if(Page==Settings && !Section)
            {
                constexpr const TCHAR* Options[]={TEXT("Mouse sensitivity"),TEXT("Controller look speed"),TEXT("ADS look sensitivity"),TEXT("Invert controller Y"),
                    TEXT("Sprint"),TEXT("Crouch"),TEXT("Aim down sights"),TEXT("Double-tap crouch to dash"),TEXT("Controls")};
                static_assert(UE_ARRAY_COUNT(Options)==VMControls::GameplayRows);
                Main=Options[I];
                MainSpace=300;
                auto Mode=[](bool Toggle){return Toggle?TEXT("Toggle"):TEXT("Hold");};
                const auto& M=P->Modes;
                switch(I)
                {
                    case VMControls::MouseRate: Detail=FString::Printf(TEXT("%.3f"),P->Sens); break;
                    case VMControls::StickSpeed: Detail=N(FMath::RoundToInt(P->StickRate))+TEXT(" degrees / sec"); break;
                    case VMControls::ADSSpeed: Detail=N(FMath::RoundToInt(P->ADSSens*100))+TEXT("%"); break;
                    case VMControls::Invert: Detail=M.InvertY?TEXT("On"):TEXT("Off"); break;
                    case VMControls::SprintMode: Detail=Mode(M.SprintToggle); break;
                    case VMControls::CrouchMode: Detail=Mode(M.CrouchToggle); break;
                    case VMControls::AimMode: Detail=Mode(M.AimToggle); break;
                    case VMControls::DoubleTap: Detail=M.DoubleTapDash?TEXT("On"):TEXT("Off"); break;
                    case VMControls::Bindings: Detail=TEXT("Edit bindings"); break;
                }
                if(On)
                {
                    Caption=TEXT("GAMEPLAY    /    ")+Detail.ToUpper();
                    Heading=Main;
                    const int Action=I==VMControls::SprintMode?SprintKey:I==VMControls::CrouchMode?CrouchKey:AimKey;
                    if(I==VMControls::Invert || I==VMControls::StickSpeed)
                    {
                        Line1=M.InvertY?TEXT("Push up to look down."):TEXT("Push up to look up.");
                        Line2=TEXT("Applies only to the right stick.");
                        Line3=N(FMath::RoundToInt(P->StickRate))+TEXT(" degrees per second");
                    }
                    else if(I==VMControls::ADSSpeed)
                    {
                        Line1=TEXT("Adjust mouse and stick speed while aiming.");
                        Line2=TEXT("100% keeps the normal zoom adjustment.");
                        Line3=TEXT("Cycles from 40% to 160%. Hip look is unchanged.");
                    }
                    else if(I==VMControls::MouseRate)
                    {
                        Line1=TEXT("Adjust mouse look speed.");
                        Line2=TEXT("Aim down sights for finer control.");
                        Line3=TEXT("Controller sensitivity stays the same.");
                    }
                    else if(I==VMControls::DoubleTap || I==VMControls::Bindings)
                    {
                        const bool Shortcut=M.DoubleTapDash && P->PadBinds[CrouchKey].IsValid();
                        Heading=I==VMControls::Bindings?TEXT("Edit bindings"):TEXT("Dash shortcut");
                        Line1=Shortcut?TEXT("Double-tap ")+P->KeyLabel(CrouchKey,true)+TEXT(" to dash."):FString(TEXT("Crouch shortcut inactive."));
                        Line2=TEXT("Dash    /    ")+P->KeyLabel(DashKey,false)+TEXT("    /    ")+P->KeyLabel(DashKey,true);
                        Line3=TEXT("Move to steer or stand still to dash ahead.");
                    }
                    else
                    {
                        Line1=Detail==TEXT("Toggle")?TEXT("Press once to start. Press again to stop."):TEXT("Release the button to stop.");
                        Line2=I==VMControls::SprintMode?TEXT("Move forward to sprint."):I==VMControls::CrouchMode?
                            TEXT("Crouch while on the ground."):TEXT("Raise the weapon to use its sights.");
                        Line3=TEXT("Keyboard / pad    ")+P->KeyLabel(Action,false)+TEXT("   /   ")+P->KeyLabel(Action,true);
                    }
                }
            }
            if(Page==Settings && Section)
            {
                constexpr const TCHAR* Options[]={TEXT("Field of view"),TEXT("Master volume"),TEXT("Music volume"),TEXT("Camera motion"),
                    TEXT("Graphics quality"),TEXT("Frame cap"),TEXT("HUD & text size"),TEXT("High contrast")};
                static_assert(UE_ARRAY_COUNT(Options)==VMControls::DisplayRows);
                constexpr const TCHAR* Grades[]={TEXT("Low"),TEXT("Medium"),TEXT("High"),TEXT("Epic"),TEXT("Cinematic")};
                Main=Options[I];
                if(I==VMControls::FieldOfView) Detail=N(FMath::RoundToInt(P->FOV))+TEXT(" degrees");
                if(VMControls::IsVolume(I))
                {
                    const bool Master=I==VMControls::Sound;
                    const float Gain=Master?P->Volume:P->Music;
                    Detail=Gain>0?N(FMath::RoundToInt(100*Gain))+TEXT("%"):FString(TEXT("Muted"));
                    MainSpace=VMControls::TrackLeft-125;
                    if(On)
                    {
                        Caption=TEXT("AUDIO    /    ")+Detail.ToUpper();
                        Heading=Main;
                        Line1=Master?TEXT("Controls all music and sound effects."):
                            P->Volume==0?TEXT("Master volume is muted."):TEXT("Set the score relative to sound effects.");
                        Line2=PadInput?TEXT("D-pad left / right adjusts by 5%."):TEXT("Use left / right for 5% steps.");
                        Line3=PadInput?TEXT("A cycles through levels and mute."):TEXT("Click the bar to set an exact level.");
                    }
                }
                if(I==VMControls::Motion) Detail=N(FMath::RoundToInt(100*P->Shake))+TEXT("%");
                if(I==VMControls::Graphics)
                {
                    const int Quality=UserSettings?UserSettings->GetOverallScalabilityLevel():-1;
                    Detail=Quality>=0 && Quality<5?Grades[Quality]:TEXT("Custom");
                }
                if(I==VMControls::FrameCap)
                {
                    const int Limit=UserSettings?FMath::RoundToInt(UserSettings->GetFrameRateLimit()):0;
                    Detail=Limit>0?N(Limit)+TEXT(" FPS"):FString(TEXT("Unlimited"));
                }
                if(I==VMControls::HudSize) Detail=N(FMath::RoundToInt(100*P->HudScale))+TEXT("%");
                if(I==VMControls::Contrast) Detail=P->HighContrast?TEXT("On"):TEXT("Off");
                if(On && (I==VMControls::HudSize || I==VMControls::Contrast || I==VMControls::Motion))
                {
                    Caption=TEXT("ACCESSIBILITY");
                    Heading=Main;
                    Line1=I==VMControls::Motion?TEXT("Zero reduces camera and weapon sway."):I==VMControls::HudSize?TEXT("Adjust field HUD and menu text."):TEXT("Brighter text and thicker warnings.");
                    Line2=I==VMControls::Motion?TEXT("Set to zero for minimum camera motion."):TEXT("Red arcs point toward incoming attacks.");
                    Line3=Detail;
                }
            }
            if(Page==Keys)
            {
                const int Action=P->BindAction(I);
                Main=Action==BindCount?TEXT("Restore defaults"):Action==MeleeKey?TEXT("Melee / parry"):BindLabels[Action];
                if(Action<BindCount) Detail=P->Rebinding==Action?
                    FString(P->SwapWith>=0?TEXT("Confirm swap"):TEXT("Listening...")):P->KeyLabel(Action,Section==1);
                else Detail=Section?TEXT("Controller only"):TEXT("Keyboard & mouse only");
                if(P->Rebinding==Action || Action==BindCount) Tint=Gold;
                if(On)
                {
                    Caption=Section?TEXT("CONTROLLER    /    XBOX LABELS"):TEXT("KEYBOARD & MOUSE");
                    Heading=Main;
                    Line1=Section?TEXT("Left stick moves. Right stick looks."):TEXT("Select an action to reassign it.");
                    if(Action==MeleeKey) Line1=TEXT("Swing just before impact to return a shot.");
                    Line2=TEXT("Delete or X clears the selected action.");
                    Line3=TEXT("P, Esc and Menu always let you go back.");
                    if(P->Rebinding>=0)
                    {
                        Heading=Section?TEXT("Press a controller button"):TEXT("Press a key or mouse button");
                        Line1=FString(TEXT("Change   /   "))+BindLabels[P->Rebinding];
                        Line2=TEXT("Delete clears this binding.");
                        Line3=TEXT("P, Esc or Menu cancels.");
                        if(P->SwapWith>=0)
                        {
                            Heading=TEXT("Swap bindings?");
                            Line1=FString(BindLabels[P->Rebinding])+TEXT("   >   ")+P->KeyLabel(P->SwapWith,Section==1);
                            Line2=FString(BindLabels[P->SwapWith])+TEXT("   >   ")+P->KeyLabel(P->Rebinding,Section==1);
                            Line3=TEXT("Enter / A   Swap        Esc / B   Cancel");
                        }
                    }
                }
            }
            if(ReactionPack)
            {
                Main=VMReaction::Name(I);
                Detail=VMReactionPanel::Recipe(I);
                MainSpace=183;
                Tint=VMReactionPanel::Color(I);
            }
            else if(Page==Backpack && Section && !EchoPack)
            {
                const auto Choice=VMBuild::Option(R,K,Section,I);
                Main=Choice.Name;
                Detail=Choice.Action;
                MainSpace=VMBuild::Tree(K,Section)<0?343:243;
                Locked=!Choice.Active && !Choice.Ready;
                Tint=Choice.Active?Mint:VMBuild::Tree(K,Section)<0?Gold:Ice;
            }
            if(Page==Backpack && !Section)
            {
                const auto& A=Artifacts[I];
                const bool Concealed=!K.Has(I) && !(R.SeenRelics&(1<<I));
                Main=Concealed?TEXT("???"):A.Name;
                Detail=Concealed?TEXT("Undiscovered relic"):A.Benefit;
                Locked=!K.Has(I);
                Tint=Concealed?Muted:A.Color;
                MainSpace=172;
                if(On)
                {
                    Caption=Locked?TEXT("ARTIFACT    /    NOT FOUND"):TEXT("ARTIFACT    /    ACTIVE");
                    Heading=Concealed?TEXT("Unknown relic"):A.Name;
                    Line1=Concealed?TEXT("Claim this relic in an expedition to reveal it."):A.Benefit;
                    Line2=FString::Printf(TEXT("%d kills    /    %d weak hits"),K.Frags,K.WeakHits);
                    Line3=FString::Printf(TEXT("%d damage dealt    /    %d taken"),K.DamageDone,K.DamageTaken);
                    Accent=Tint;
                }
            }
            if(Page==Records)
            {
                Main=S->History.IsValidIndex(I)?S->History[I].Summary:FString(TEXT("No completed runs yet"));
                MainSpace=495;
            }
            if(Page==Pause && !RangeMenu)
            {
                const TCHAR* Options[]={TEXT("Resume"),TEXT("Squad"),TEXT("Settings"),TEXT("Lobby settings"),
                    !P->HasAuthority()?TEXT("Leave lobby"):BaseNow?TEXT("Main menu"):TEXT("Return to lobby"),TEXT("Quit")};
                static_assert(UE_ARRAY_COUNT(Options)==VM::PauseRows);
                Main=Options[I];
                if(I==VM::InspectSquad){Detail=TEXT("Loadouts & upgrades"); Tint=Ice;}
                if(I==VM::PauseSettings) Detail=TEXT("Controls, display & sound");
                if(I==VM::LobbySettings)
                {
                    Detail=!P->HasAuthority()?TEXT("Host only"):!BaseNow?TEXT("In orbital base only"):VMLobbyPanel::ModeName(S->Lobby.Mode);
                    if(!P->HasAuthority() || !BaseNow) Tint=Muted;
                }
                if(I==VM::ReturnToBase && !P->HasAuthority()) Detail=TEXT("Disconnect from host");
                else if(I==VM::ReturnToBase && !BaseNow && R.CanResume) Detail=S->SaveNotice.IsEmpty()?TEXT("Checkpoint saved"):TEXT("Check save status");
                if(I==VM::QuitToDesktop) Detail=TEXT("Exit to desktop");
            }
            if(!Visible) continue;
            if(Locked && Page!=Backpack && Page!=Launch) Detail=TEXT("Locked    /    Archive");
            if(Locked && Page==Launch) Detail=TEXT("Locked");
            if(Equipped) Detail=TEXT("Equipped");
            const uint32 Light=Locked?0x768999:Equipped?Mint:Tint;
            Rect(48,Top,595,46,On?0x1C3E51:0x122536,On?.98f:.81f);
            if(On) Rect(48,Top,Contrast?8:4,46,Contrast?Paper:Light);
            if(Splash)
            {
                if(On)
                {
                    Line(71,Top+16,80,Top+23,Ice,2.5);
                    Line(80,Top+23,71,Top+30,Ice,2.5);
                }
                else Diamond(75,Top+23,4,Muted);
            }
            else if(Page==Launch && I<6 && !Tour)
            {
                if(I>0) Line(77,Top,77,Top+11,Locked?0x416074:Mint,1.5f);
                if(I<5) Line(77,Top+35,77,Top+52,I<R.Furthest?Mint:0x416074,1.5f);
                if(Locked) Diamond(77,Top+23,6,Light);
                else Dot(77,Top+23,5,Light);
                if(On) Diamond(77,Top+23,10,Paper);
            }
            else if(ReactionPack && VMReactionPanel::Available(K,I))
                Dot(77,Top+23,6,Mint);
            else if(Equipped || (Page==Backpack && !Section && !Locked) || (Page==Launch && I<6 && !Locked))
                Dot(77,Top+23,5,Light);
            else Label(FString::Printf(TEXT("%02d"),I-(EchoArchive || (Page==Backpack && Section)?0:Start)+1),77,Top+13,17,On?Light:Muted,.5);
            Label(Main,111,Top+10,Splash?24:22,On?Paper:Locked?0x8695A4:0xC9D9E5,0,MainSpace);
            if(Page==Settings && Section && VMControls::IsVolume(I))
            {
                const float Left=VMControls::TrackLeft,Width=VMControls::TrackRight-Left;
                const float Fill=Width*(I==VMControls::Sound?P->Volume:P->Music);
                Rect(Left,Top+20,Width,6,Muted,.26f);
                if(Fill>0) Rect(Left,Top+20,Fill,6,On?Ice:Muted);
                Rect(Left+Fill-3,Top+14,6,18,On?Paper:Muted);
            }
            if(Page==Roster && Section==0 && !(I>=2 && VMArchive::Hidden(R,0,I-2)))
                Label(Cards[I].Species,286,Top+13,17,On?Tint:Muted,0,157);
            Label(Detail,624,Top+13,17,On || Locked || Equipped || Page==Shop || Page==Archive?Light:Muted,1,
                Page==Roster && Section==0?172:495-MainSpace);
        }
        if(ModShop || ModArchive)
            VMConversionPanel::Details(*P,W,H,ModArchive?Selected+1:VMConversion::Option(R,Selected),
                ModArchive,GetWorld()->GetRealTimeSeconds(),Rect,Line,Label,Diamond);
        else if(Page==Shop)
        {
            Label(Section?TEXT("One of each per pilot. New stock at the next depot."):
                TEXT("Each upgrade raises future prices. Service prices stay fixed."),49,209+Rows*52+8,18,Muted,0,590);
            Label(Section?TEXT("Replaced equipment drops beside you."):
                PadInput?TEXT("LB / RB    Browse stock and free conversions"):TEXT("TAB    Browse stock and free conversions"),
                49,209+Rows*52+36,18,Ice,0,590);
        }
        if(Rows>9)
        {
            Rect(658,209,3,462,Muted,.25);
            const float Step=462.f/Rows;
            Rect(658,209+Step*Start,3,9*Step,Ice,.86f);
            Label(FString::Printf(TEXT("%d - %d   /   %d"),Start+1,End,Rows),643,681,17,Muted,1);
            if(Detached) Label(Selected<Start?TEXT("Selection above"):TEXT("Selection below"),49,681,17,Ice);
        }
        if(Departing && !Tour)
        {
            const bool Pushing=CanPush && Selected==1;
            const int Bonus=R.Payout();
            const int Loss=CanPush?R.AtRisk():0;
            auto Stat=[&](float L,const TCHAR* Name,int Amount,uint32 ColorCode)
            {
                Label(Name,L,346,16,Muted,0,176);
                Label(N(Amount),L,372,35,ColorCode,0,176);
            };
            Line(48,327,643,327,Muted,1,.3f);
            Stat(51,TEXT("BANKED"),R.Points,Mint);
            Stat(248,TEXT("SHIP BONUS"),Bonus,Gold);
            Stat(445,TEXT("RISK ON PUSH"),Loss,Loss?Red:Muted);
            if(CanPush)
            {
                Label(FString::Printf(TEXT("On %s    /    Extract for +%d or lose %d on a wipe"),
                    Worlds[R.World+1],Bonus+R.NextBonus(),Loss),51,428,19,Paper,0,590);
                Label(FString::Printf(TEXT("Next push    /    +%d%% enemy HP    /    +%d%% spawn rate"),
                    (R.Pushes+1)*FVMRun::PushHealthPercent,(R.Pushes+1)*FVMRun::PushPacePercent),51,466,19,Pushing?Gold:Muted,0,590);
            }
            else
            {
                Label(TEXT("End of the route. Extract to collect your entire bonus."),51,428,19,Paper,0,590);
            }
            if(R.ClearedHere)
            {
                FString Secured=FString::Printf(TEXT("First clear    /    +%d points banked"),FVMRun::FirstClearPoints);
                if(R.World>=2 && R.World<5) Secured+=FString::Printf(TEXT("    /    %s unlocked"),Worlds[R.World+1]);
                Label(Secured,51,506,18,Mint,0,590);
            }
        }
        if(Replacing && HasCheckpoint)
        {
            Label(TEXT("SUSPENDED EXPEDITION"),51,348,17,Ice);
            Label(FString::Printf(TEXT("%s    /    Leg %d    /    Squad of %d"),Worlds[R.SavedWorld],R.SavedLeg,
                FMath::Max(1,R.SavedCount)),51,382,26,Paper,0,590);
            Label(TEXT("The squad loses its current gear, upgrades and salvage."),51,437,20,Gold,0,590);
            if(R.Stake>0)
                Label(FString::Printf(TEXT("Ship bonus    /    Keep %d points    /    Lose %d"),R.Stake/2,(R.Stake+1)/2),51,476,20,Gold,0,590);
            Label(TEXT("Banked points and unlocked worlds stay yours."),51,514,19,Mint,0,590);
        }
        if(Splash && (CoreRange || BladeRange))
        {
            Rect(49,438,594,194,0x102235,.95f);
            Rect(49,438,4,194,Ice);
            Diamond(92,475,17,Ice);
            Diamond(92,475,9,Paper);
            Label(BladeRange?TEXT("Parry incoming shots"):TEXT("Shoot the floating core"),130,456,29,Paper,0,462);
            Label(BladeRange?VMBladePanel::ParryTip(*P):FString(TEXT("Found grenades and spells leave a crystal on impact.")),
                73,505,19,Paper,0,543);
            Label(BladeRange?TEXT("Found blades unleash an art on a parry or every third hit."):
                TEXT("Shoot it within 6 seconds to trigger a second effect."),73,532,19,Ice,0,543);
            Label(FString(PadInput?TEXT("D-pad left / right"):TEXT("Wheel or arrows"))+
                (BladeRange?TEXT("    Switch blade"):TEXT("    Switch ordnance")),73,575,17,Muted,0,281);
            Label(VMRange::ToggleLabel(*P)+TEXT("    Found / starter"),617,575,17,Muted,1,237);
        }
        else if(Splash || Replacing || Departing)
        {
            const int Highlight=Departing?(Selected==1 && CanPush?R.World+1:R.World):
                Replacing && HasCheckpoint?R.SavedWorld:R.Furthest;
            const float A=77;
            const float Span=103;
            const float Mid=Splash?548:608;
            Label(HuntTour?TEXT("CROWN HUNTS"):ClassTour?TEXT("CLASS PRACTICE"):ReactionTour?TEXT("REACTION PRACTICE"):ComboTour?TEXT("SURGE PRACTICE"):Tour?TEXT("PLANET TOUR"):TEXT("EXPEDITION ROUTE"),49,Mid-55,17,Ice);
            if(!Tour) Label(FString::Printf(TEXT("OPEN THROUGH   /   %s"),Worlds[FMath::Clamp(R.Furthest,0,5)]),
                643,Mid-55,16,Mint,1,314);
            for(int I=0;I<5;++I)
                Line(A+Span*I+15,Mid,A+Span*(I+1)-15,Mid,I<R.Furthest?Mint:0x416074,1.5f);
            for(int I=0;I<6;++I)
            {
                const float L=A+Span*I;
                const bool Open=I<=R.Furthest;
                const uint32 Tone=Open?Orbits[I]:0x4A6176;
                if(I==Highlight) Diamond(L,Mid,20,Ice);
                Dot(L,Mid,I==1?5:I==5?7:9,Tone);
                if(I==4) Line(L-14,Mid+4,L+14,Mid-4,Open?Gold:Muted,1.4f);
                Label(Worlds[I],L,Mid+33,16,Open?Paper:Muted,.5f,95);
            }
        }
        if(Splash && !CoreRange && !BladeRange)
        {
            if(HasCheckpoint)
                Label(FString::Printf(TEXT("Checkpoint available    /    %s    /    Leg %d"),Worlds[R.SavedWorld],R.SavedLeg),49,614,19,Mint);
            else Label(HuntTour?TEXT("Choose an elite at Mission launch. Campaign saves are off."):ClassTour?TEXT("Pick an operator, then try a path at Mission launch."):ReactionTour?TEXT("Try a reaction at Mission launch. Campaign saves are off."):ComboTour?TEXT("Select a pair at Mission launch. Campaign saves are off."):Tour?TEXT("Try every operator and weapon. Campaign saves are off."):
                TEXT("Start on Earth. After each planet, extract or push deeper."),49,614,19,Paper,0,578);
        }
        if(EchoArchive || EchoPack)
            VMEchoPanel::Details(*P,W,EchoArchive?Selected:VMEcho::Item(K,Selected),EchoArchive,Rect,Line,Label);
        else if(ReactionPack) VMReactionPanel::Guide(*P,W,Selected,Rect,Line,Label,Dot);
        else if(Page==Backpack && Section) VMBuild::Draw(*P,W,Selected,Rect,Line,Label,Diamond);
        const float BagOffset=Page==Backpack && !Section?VMCorePanel::BagOffset(K):0.f;
        if(Page==Backpack && !Section)
        {
            const float L=W-659,T=H-654+BagOffset;
            if(BagOffset>0) NoticeTop=H-67;
            VMCorePanel::Equipment(K,L,T,Rect,Label);
            Rect(L,T,610,174,Ink,.95f);
            Rect(L,T,4,174,Gold);
            Label(FString(Op.Name).ToUpper()+TEXT("   /   CLASS PATH"),L+26,T+11,17,Gold);
            if(K.Path<0)
            {
                Label(TEXT("Choose after a boss"),L+581,T+11,17,Muted,1,275);
                for(int Branch=0;Branch<2;++Branch)
                {
                    Label(VMTalents::Name(K.Op,Branch),L+26,T+38+65*Branch,21,Branch==0?0xFFAA64:0xCB9AFF);
                    Label(VMTalents::Benefit(K.Op,Branch,1),L+26,T+67+65*Branch,18,Paper,0,555);
                }
            }
            else
            {
                Label(VMTalents::Name(K.Op,K.Path),L+26,T+38,23,Paper,0,415);
                Label(FString::Printf(TEXT("RANK   %d / 3"),K.Rank),L+581,T+42,18,Gold,1);
                const int Move=VMFollow::IdFor(K);
                Label(VMTalents::Benefit(K.Op,K.Path,K.Rank),L+26,T+72,18,Paper,0,555);
                if(Move!=INDEX_NONE)
                {
                    Label(VMFollow::Start(*P)+TEXT("    then    ")+VMFollow::Step(*P,Move)+TEXT(" within 6 s"),L+26,T+105,18,Gold,0,555);
                    Label(VMFollow::Info(Move).Effect,L+26,T+134,18,Paper,0,555);
                }
            }
            VMPairPanel::Bag(K,L,T+185,Rect,Line,Label,Diamond);
            Rect(L,T+333,172,202,Ink,.94f);
            Rect(L,T+333,4,202,Ice);
            auto Stat=[&](int Row,const TCHAR* Name,const FString& Value){
                Label(Name,L+20,T+347+Row*61,16,Ice,0,140);
                Label(Value,L+20,T+368+Row*61,23,Paper,0,140);
            };
            Stat(0,TEXT("MOVEMENT"),FString::Printf(TEXT("%.0f%%"),VMBuild::MoveSpeed(K)*100));
            Stat(1,TEXT("MELEE"),FString::Printf(TEXT("+%d%%"),K.EdgePower));
            Stat(2,TEXT("ARMOR"),N(K.Armor));
        }
        if(AbilityPage)
        {
            // The two cards already compare the candidates. Keep their partner
            // in view so the player can see the effect they will retain.
            const bool PartnerPassive=Section==VMArmory::Active;
            Caption=FString(Op.Name).ToUpper()+(PartnerPassive?TEXT("    /    EQUIPPED PASSIVE"):TEXT("    /    EQUIPPED ACTIVE"));
            if(PartnerPassive)
            {
                const FString Trait=K.Trait?VMTraits::Description(K.Op):Traits[K.Op];
                Trait.Split(TEXT("/"),&Heading,&Line1);
                Heading.TrimEndInline(); Line1.TrimStartInline();
                Line2=TEXT("Always active");
                Accent=0xAE9CFF;
            }
            else
            {
                Heading=K.Alt?VMTactics::Name(K.Op):Op.Skill;
                Line1=K.Alt?VMTactics::Description(K.Op):Cards[K.Op].Action;
                Line2=FString::Printf(TEXT("%s    /    19s cooldown"),*P->Button(SkillKey));
                Accent=Ice;
            }
            Status=TEXT("One planet per attempt    /    Track in Pause / Squad");
            Line3=FString::Printf(TEXT("%s    /    %s    /    %s"),Guns[K.Gun].Name,Blades[K.Blade],Powers[K.Power]);
        }
        if(!Heading.IsEmpty() && (Page==Bench || Page==Archive || Page==Shop || HiddenPilot))
        {
            const float Span=FMath::Min(648.f,W-752),L=(W+694-Span)*.5f,T=H-323;
            if(StockCrystal) VMCorePanel::Stock(*StockCrystal,L,T,Span,Rect,Label);
            else if(StockArt) VMBladePanel::Stock(*StockArt,L,T,Span,Rect,Label);
            else if(StockTrait)
            {
                Rect(L,T-76,Span,69,Ink,.96f);
                Rect(L,T-76,4,69,StockTrait->Color);
                Label(TEXT("GUN TRAIT"),L+23,T-66,16,StockTrait->Color,0,104);
                Label(StockTrait->Name,L+136,T-69,22,Paper,0,Span-159);
                Label(StockTrait->Rule,L+23,T-40,19,Paper,0,Span-46);
            }
            Rect(L,T,Span,222,Ink,.96f);
            Rect(L,T,Span,3,Accent);
            Label(Caption,L+23,T+15,16,Accent,0,Span-46);
            Label(Heading,L+22,T+39,33,Paper,0,Span-46);
            Line(L+23,T+85,L+Span-23,T+85,Muted,1,.32f);
            Label(Line1,L+23,T+98,20,Paper,0,Span-46);
            Label(Line2,L+23,T+127,19,0xC9D9E5,0,Span-46);
            Label(Line3,L+23,T+155,18,Muted,0,Span-46);
            if(!Status.IsEmpty()) Label(Status,L+23,T+185,19,Gold,0,Span-46);
            if(Page==Bench) SlotMark(Overview?Selected:AbilityPage?
                (Section==VMArmory::Active?VMArmory::Passive:VMArmory::Active):Section,L+Span-48,T+44,Accent);
        }
        else if(!Heading.IsEmpty() && Page==Roster && Section==0)
        {
            const auto& Candidate=Ops[Selected];
            const float Span=FMath::Min(650.f,W-752),L=(W+694-Span)*.5f,T=H-321;
            Rect(L,T,Span,222,Ink,.96f);
            Rect(L,T,Span,3,Accent);
            Label(Heading,L+23,T+12,32,Paper,0,218);
            Label(Caption,L+254,T+24,16,Accent,0,166);
            Label(FString::Printf(TEXT("%.0f HP    /    %.0f%% speed"),Candidate.HP,100*Candidate.Speed),
                L+Span-23,T+23,17,Muted,1,192);
            Line(L+23,T+58,L+Span-23,T+58,Muted,1,.32f);
            const bool Variant=K.Op==Selected && K.Alt;
            Label(Variant?VMTactics::Name(Selected):Candidate.Skill,L+23,T+65,22,Accent,0,Span-196);
            Label(TEXT("ACTIVE    /    19s"),L+Span-23,T+70,15,Muted,1,152);
            Label(Variant?VMTactics::Description(Selected):Cards[Selected].Action,L+23,T+95,18,Paper,0,Span-46);
            auto Spec=[&](const TCHAR* Key,const FString& Value,float YPos,uint32 Tone){
                Label(Key,L+23,T+YPos+2,15,Muted,0,92);
                Label(Value,L+128,T+YPos,17,Tone,0,Span-150);
            };
            Spec(TEXT("PASSIVE"),Line1,129,Paper);
            Spec(TEXT("GEAR"),Line2,157,Paper);
            Spec(TEXT("PATHS"),Line3,185,Gold);
        }
        else if(!Heading.IsEmpty() && W>=1170)
        {
            const float L=W-477;
            const float T=H-321+BagOffset;
            Rect(L,T,428,202,Ink,.94f);
            Rect(L,T,4,202,Accent);
            Label(Caption,L+23,T+17,16,Accent,0,380);
            Label(Heading,L+22,T+45,31,Paper,0,380);
            Line(L+23,T+91,L+405,T+91,Muted,1,.32f);
            Label(Line1,L+23,T+104,18,Paper,0,378);
            Label(Line2,L+23,T+134,18,Paper,0,378);
            Label(Line3,L+23,T+164,18,Muted,0,378);
        }
        if(Page==Records)
        {
            Label(TEXT("LIFETIME"),50,596,16,Ice);
            Label(FString::Printf(TEXT("%d kills     /     %d best run     /     %d revives"),R.TotalKills,R.Best,R.LifetimeRevives),50,629,20,Paper,0,590);
            Label(FString::Printf(TEXT("%d lifetime damage     /     %s unlocked"),R.LifetimeDamage,Worlds[FMath::Clamp(R.Furthest,0,5)]),50,665,19,Muted,0,590);
            if(S->History.IsValidIndex(Selected))
            {
                const auto& Entry=S->History[Selected];
                const int Count=FMath::Min(4,Entry.Loadouts.Num());
                const float Step=Entry.Loadouts.ContainsByPredicate([](const FVMOutfit& A){return !A.Highlight.IsEmpty();})?104.f:79.f;
                const float Height=149+Step*Count;
                const float L=W-682,T=(H-FMath::Max(464.f,Height))*.5f;
                Rect(L,T,632,Height,Ink,.96f);
                Rect(L,T,4,Height,Ice);
                Label(TEXT("GATE DIFFICULTIES"),L+29,T+20,16,Ice);
                Label(Entry.Difficulty.IsEmpty()?FString(TEXT("Unavailable for this record")):Entry.Difficulty,L+28,T+50,23,Paper,0,570);
                if(Entry.ExpeditionSeconds>=0)
                    Label(FString::Printf(TEXT("%sRun %02d:%02d   /   Seed %d   /   Crew took %d here"),
                        Entry.FirstClear?TEXT("First clear   /   "):TEXT(""),Entry.ExpeditionSeconds/60,Entry.ExpeditionSeconds%60,
                        Entry.Seed,Entry.CrewTaken),L+29,T+79,16,Gold,0,570);
                Label(Count?TEXT("FINAL LOADOUTS"):TEXT("LOADOUTS UNAVAILABLE"),L+29,T+101,16,Ice);
                for(int I=0;I<Count;++I)
                {
                    const auto& Outfit=Entry.Loadouts[I];
                    const float Top=T+143+Step*I;
                    Line(L+29,Top-9,L+602,Top-9,Muted,1,.32f);
                    Label(Outfit.Suit,L+29,Top,22,Paper,0,570);
                    Label(Outfit.Gear,L+29,Top+32,18,Muted,0,570);
                    if(!Outfit.Highlight.IsEmpty()) Label(Outfit.Highlight,L+29,Top+59,18,Mint,0,570);
                }
            }
        }
        if(Page==Pause)
        {
            Label(TEXT("FIELD CONTROLS"),51,532,16,Ice);
            if(PadInput && P->Modes.DoubleTapDash && P->PadBinds[CrouchKey].IsValid())
                Label(TEXT("Double-tap ")+P->Button(CrouchKey)+TEXT(" to dash"),642,532,16,Ice,1,341);
            constexpr int Order[]={FireKey,AimKey,ReloadKey,MeleeKey,CastKey,SkillKey,UseKey,MapKey,PackKey,SprintKey,CrouchKey,DashKey};
            for(int I=0;I<int(UE_ARRAY_COUNT(Order));++I)
            {
                const float L=51+I%3*201,T=558+I/3*24;
                const bool ToggleTrait=Order[I]==PackKey && VMRange::Enabled(*S);
                Label(ToggleTrait?VMRange::ToggleLabel(*P):P->Button(Order[I]),L,T,17,Ice,0,70);
                const TCHAR* Action=Order[I]==MeleeKey?TEXT("Melee / parry"):BindLabels[Order[I]];
                Label(ToggleTrait?(CoreRange || BladeRange?TEXT("Found / starter"):TEXT("Gun trait")):Action,L+76,T,17,Paper,0,112);
            }
            if(!Tour && !BaseNow && R.Stake>0)
                Label(FString::Printf(TEXT("Ship bonus    /    %d carried    /    Lose %d on a wipe"),R.Stake,(R.Stake+1)/2),51,660,19,Gold,0,590);
            else if(CoreRange || BladeRange)
                Label(FString::Printf(TEXT("%s    Switch %s      [%s] Reset the range"),
                    PadInput?TEXT("D-pad left / right"):TEXT("Wheel or arrows"),BladeRange?TEXT("blade"):TEXT("ordnance"),
                    *P->Button(UseKey)),51,660,19,Muted,0,590);
            else if(VMRange::Enabled(*S))
                Label(FString::Printf(TEXT("[%s] Toggle gun trait      [%s] Reset the range"),*VMRange::ToggleLabel(*P),*P->Button(UseKey)),51,660,19,Muted,0,590);
            else Label(BaseNow?TEXT("Choose an operator and loadout, then deploy from mission launch."):TEXT("Clear each room, claim the reward cache and choose your next route."),51,660,19,Muted,0,590);
        }
        if(Page==ReviewCrew && S->Profile)
        {
            Label(TEXT("SAVED LOADOUTS"),51,348,17,Ice);
            for(int32 I=0;I<S->Profile->Kits.Num() && I<4;++I)
            {
                const auto& Saved=S->Profile->Kits[I];
                const float Top=389+42*I;
                const bool Here=Review.Slots.Contains(I);
                Label(FString::Printf(TEXT("%s    /    %s"),Ops[Saved.Op].Name,Saved.Arm().Name),51,Top,20,Paper,0,420);
                Label(Changed?TEXT("Check again"):Here?TEXT("Returning"):TEXT("Missing"),639,Top,18,Here && !Changed?Mint:Gold,1);
            }
            Label(TEXT("A reset profile or new PC can change a guest's ID."),51,579,19,Muted,0,590);
            Label(TEXT("Cancel to wait for the original profiles."),51,617,19,Paper,0,590);
            Label(TEXT("Missing players cannot rejoin this expedition if you continue."),51,655,19,Gold,0,590);
        }
        if(Page==Launch && HostReview && (!Review.Problem.IsEmpty() || Review.Smaller))
        {
            Label(Review.Smaller?FString::Printf(TEXT("%d of %d saved profiles are here."),Review.Slots.Num(),R.SavedCount):
                Review.Problem,51,605,20,Gold,0,590);
            Label(Review.Smaller?FString(TEXT("Select Continue to review missing players.")):Review.Advice,51,647,19,Paper,0,590);
        }
        else if(Page==Launch)
        {
            if(HuntTour && Selected<6)
            {
                Label(TEXT("Stolen power    /    No campaign saves"),51,619,17,Ice,0,590);
                Label(VMCrown::Info(Selected).Power,51,659,19,Paper,0,590);
            }
            else if(ClassTour && Selected<6)
            {
                Label(VMTalents::Benefit(K.Op,Selected%2,1),51,619,19,Paper,0,590);
                Label(TEXT("Practice only    /    7 s active cooldown    /    No saves"),51,659,17,Ice,0,590);
            }
            else if(ReactionTour && Selected<VMReaction::Count)
            {
                FVMKit Sample;
                VMReaction::Equip(Sample,Selected);
                Label(FString::Printf(TEXT("%s     /     %s     /     %s"),Op.Name,Sample.Arm().Name,Powers[Sample.Power]),51,619,20,Paper,0,590);
                Label(VMReaction::Effect(Selected),51,659,17,Ice,0,590);
            }
            else Label(FString::Printf(TEXT("%s     /     %s     /     %s"),Op.Name,K.Arm().Name,Powers[K.Power]),51,619,20,Paper,0,590);
            if(!Tour && R.CanResume && Selected==0)
                Label(TEXT("Starting over replaces your checkpoint after confirmation."),51,659,17,Gold,0,590);
            else if(!Tour && Selected==6 && R.Stake>0)
                Label(FString::Printf(TEXT("Ship bonus    /    %d carried    /    Lose %d on a wipe"),R.Stake,(R.Stake+1)/2),51,659,17,Gold,0,590);
            else if(!Tour)
                Label(TEXT("Defeat a planet's final boss to secure the next world, even after a wipe."),51,659,17,Ice,0,590);
        }
        if((Splash || Page==Launch || Page==Pause || Departing || Replacing) && !S->SaveNotice.IsEmpty())
            Label(S->SaveNotice,49,691,17,Gold,0,591);
        Line(48,H-93,644,H-93,Muted,1,.30f);
        FString Footer=PadInput?TEXT("D-pad   Navigate       A   Select"):TEXT("W / S   Navigate       ENTER   Select");
        if(Page==Records) Footer=PadInput?TEXT("D-pad   Review       A   Close"):TEXT("W / S   Review       ENTER   Close");
        if(ReactionPack || (Page==Archive && Section>=5) || (EchoPack && (R.Stage!=Gate || !K.EchoBank)))
            Footer=PadInput?TEXT("D-pad   Inspect"):TEXT("W / S   Inspect");
        if(ModShop) Footer=PadInput?TEXT("D-pad   Inspect       A   Fit"):TEXT("W / S   Inspect       ENTER   Fit");
        else if(Page==Shop) Footer=PadInput?TEXT("D-pad   Inspect       A   Buy"):TEXT("W / S   Inspect       ENTER   Buy");
        if(P->PageTabs()>1) Footer+=PadInput?TEXT("       LB / RB   Tabs"):TEXT("       TAB   Next tab");
        if(!Splash) Footer+=PadInput?TEXT("       B   Back"):TEXT("       P / RMB   Back");
        if(Page==Bench) Footer=PadInput?TEXT("D-pad   Navigate       A   Select       B   Back"):
            TEXT("W / S   Navigate       ENTER   Select       ESC / RMB   Back");
        if(P->SwapWith>=0) Footer=PadInput?TEXT("A   Swap       B   Cancel"):TEXT("Enter or click   Swap       Esc or RMB   Cancel");
        else if(P->Rebinding>=0) Footer=TEXT("Listening    /    P, Esc or Menu cancels");
        Label(Footer,51,H-65,18,Ice,0,588);
        if(P->Stand.IsValid() && (Page==Roster || Page==Bench || (Page==Archive && !EchoArchive && !ModArchive)) && P->MessageTime<=0)
        {
            const float Mid=(W+694)*.5f;
            Rect(Mid-122,H-72,244,35,Ink,.86f);
            Label(PadInput?TEXT("Right stick    Rotate"):TEXT("A  /  D     Rotate"),Mid,H-65,17,Paper,.5f,220);
        }
    }
    if(P->Screen!=EchoVault && P->MessageTime>0 && !P->Notice.IsEmpty())
    {
        const float MX=P->Screen?W-264:X, MY=NoticeTop;
        Rect(MX-226,MY,452,37,Ink,.91f);
        Label(P->Notice,MX,MY+7,19,Gold,.5f,430);
    }
}

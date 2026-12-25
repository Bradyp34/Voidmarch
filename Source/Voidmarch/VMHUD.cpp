#include "VMGame.h"
#include "VMMasteryPractice.h"
#include "VMRupture.h"
#include "VMControls.h"
#include "VMInterface.h"
#include "VMFieldPanel.h"
#include "VMEvade.h"
#include "VMAtlas.h"
#include "VMComparePanel.h"
#include "VMReportPanel.h"
#include "VMArena.h"
#include "VMObjective.h"
#include "VMVisit.h"
#include "VMCacheLayout.h"
#include "VMRelic.h"
#include "VMAwakenPanel.h"
#include "VMReward.h"
#include "VMFabricator.h"
#include "VMRedlineShop.h"
#include "VMConversionPanel.h"
#include "VMSurge.h"
#include "VMPairPanel.h"
#include "VMReactionPanel.h"
#include "VMLinkPanel.h"
#include "VMRedlineTour.h"
#include "VMFollowPanel.h"
#include "VMEvolutionPanel.h"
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
#include "VMGate.h"
#include "Misc/ScopeExit.h"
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
    {TEXT("Axolotl"),TEXT("Give all standing pilots 50 shield for 8s. Shields stack to 75.")},
    {TEXT("Jackal"),TEXT("Refill ammo, stamina and ordnance. Gain overdrive for 7s.")},
    {TEXT("Fire drake"),TEXT("Ignite nearby enemies, refill stamina and gain overdrive for 5s.")},
    {TEXT("Cephalopod"),TEXT("Aim a rift. Each enemy hit cuts 1.5s off ordnance cooldown, up to 6s.")},
    {TEXT("Tortoise"),TEXT("Protect every standing squad member from damage for 6s.")},
    {TEXT("Automaton"),TEXT("Arc lightning through up to four targets. Each jump loses power.")},
    {TEXT("Snowy owl"),TEXT("Aim an ice storm that damages and slows targets for 2.8s.")},
    {TEXT("Bat"),TEXT("Drag nearby enemies into reach and gain 1.8s of guard.")},
    {TEXT("Mantis"),TEXT("Strike ahead with a shock melee attack and gain 4s of overdrive.")},
    {TEXT("Grove spirit"),TEXT("Give all standing pilots 44 shield for 8s. Poison nearby enemies.")},
    {TEXT("Falcon"),TEXT("Refill your magazine. For 8s, aimed shots pierce. Excludes launchers.")},
    {TEXT("Arctic hare"),TEXT("Freeze nearby enemies for 2.25s. Bosses thaw faster.")},
    {TEXT("Stone golem"),TEXT("Crush nearby enemies with a shockwave and guard the squad for 3s.")}
};
static_assert(UE_ARRAY_COUNT(Cards)==UE_ARRAY_COUNT(VM::Ops));
static_assert(UE_ARRAY_COUNT(Cards)==UE_ARRAY_COUNT(VMSpecies::Palette));

template<class TLine,class TLabel>
void DrawRedlineShop(const FVMRun& Run,const FVMKit& Kit,int Selected,float Width,bool Pad,
    const VMUI::FBrush& UI,const TLine& Line,const TLabel& Label)
{
    using namespace VMRedlineShop;
    using VM::Paper;
    using VM::Muted;
    using VM::Mint;
    using VM::Gold;
    constexpr uint32 Risk=0xFF927F;
    const bool Own=Kit.Redline!=0,Active=Kit.Overclocked(),Safety=Selected==Toggle;
    const int Items[]={Offer(Run,Kit,0),Offer(Run,Kit,1),Kit.Redline};
    const int Chosen=Items[Selected];
    const bool Installed=Chosen==Kit.Redline,Affordable=Kit.Money>=VMRedline::Price;
    const bool Enabled=Safety || (!Installed && Affordable);
    const uint32 Accent=VMRedline::Color(Chosen);
    const FString PriceLabel=FString::Printf(TEXT("%d salvage"),VMRedline::Price);
    Label(TEXT("REDLINE MODULES"),49,199,16,Gold);
    Label(TEXT("One slot per pilot"),643,199,17,Muted,1,258);
    for(int I=0;I<=Toggle;++I)
    {
        const float Y=FirstY+I*Pitch;
        const int Id=Items[I];
        if(!Id)
        {
            UI.Plate(48,Y,595,Height,0x1D2036,VMUI::Deep);
            Label(TEXT("Empty module slot"),70,Y+19,24,Muted);
            Label(TEXT("Your module stays with you until the run ends."),70,Y+58,19,Paper,0,550);
            Label(TEXT("Replacing it costs 90 salvage and discards the old one."),70,Y+87,18,Muted,0,550);
            continue;
        }
        const bool On=Selected==I,Current=I==Toggle,Held=Id==Kit.Redline;
        const uint32 C=VMRedline::Color(Id);
        UI.Plate(48,Y,595,Height,On?C:VMUI::Edge,On?C:VMUI::Deep);
        UI.Plate(50,Y+2,591,Height-4,UI.Contrast?0:On?0x303657:0x1D2036,VMUI::Deep);
        UI.Gem(76,Y+27,On?9:6,C,On);
        Label(Current?TEXT("YOUR MODULE"):I?TEXT("OFFER  02"):TEXT("OFFER  01"),96,Y+17,16,C);
        if(Current) Label(Active?TEXT("Active"):TEXT("Disabled"),620,Y+16,18,Active?Mint:Muted,1);
        else if(Held) Label(TEXT("Installed"),620,Y+16,18,Mint,1);
        else Label(PriceLabel,620,Y+16,18,Affordable?Gold:Risk,1);
        Label(VMRedline::Name(Id),70,Y+42,26,Paper,0,543);
        Label(Current?(Active?TEXT("Turn off for free at this depot"):TEXT("Reactivate for free at this depot")):
            VMRedline::Trigger(Id),70,Y+84,19,On?Paper:Muted,0,545);
    }
    Label(Own?TEXT("Select your module to turn its power and risk on or off."):
        TEXT("Select a module to see its power and risk."),50,666,18,Muted,0,589);

    const float L=ButtonX(Width),End=L+ButtonWidth;
    UI.Panel(L-24,82,ButtonWidth+48,623,Accent,Line);
    const float CX=L+54,CY=161;
    // A segmented gauge surrounds the module's own combat motif.
    for(int I=0;I<10;++I)
        UI.Arc(CX,CY,49,I*UE_TWO_PI/10.f+.05f,.49f,I>7?Risk:Accent,4,1.f,Line);
    auto Stroke=[&](float A,float B,float C,float D){Line(CX+A,CY+B,CX+C,CY+D,Accent,4);};
    if(Chosen==VMRedline::Deadeye)
    {
        UI.Arc(CX,CY,20,0,UE_TWO_PI,Accent,3,1.f,Line);
        for(int D:{-1,1}){Stroke(0,D*11,0,D*30); Stroke(D*11,0,D*30,0);}
        UI.Gem(CX,CY,6,Paper);
    }
    else if(Chosen==VMRedline::Splitstream)
    {
        Stroke(-26,0,-5,0);
        for(int D:{-1,1}){Stroke(-5,0,12,D*17); Stroke(12,D*17,28,D*17);}
    }
    else if(Chosen==VMRedline::Faultbreaker)
    {
        Stroke(-32,0,-12,0); Stroke(-12,0,-3,-24); Stroke(-3,-24,4,24);
        Stroke(4,24,13,0); Stroke(13,0,32,0);
    }
    else if(Chosen==VMRedline::LastEmber)
    {
        Stroke(10,-27,-16,-5); Stroke(-16,-5,-18,11); Stroke(-18,11,0,25);
        Stroke(0,25,19,9); Stroke(19,9,14,-9); Stroke(14,-9,3,-2); Stroke(3,-2,10,-27);
        UI.Gem(CX,CY+9,8,Paper);
    }
    else if(Chosen==VMRedline::Rimeburst)
    {
        for(int I=0;I<6;++I)
        {
            const float A=I*UE_TWO_PI/6.f,X=FMath::Cos(A),Y=FMath::Sin(A);
            Stroke(0,0,30*X,30*Y);
            for(int D:{-1,1}) Stroke(X*15,Y*15,22*X+D*9*Y,22*Y-D*9*X);
        }
    }
    else for(int D:{-1,1}) for(int Y:{-23,-5,13}) Stroke(0,Y,D*19,Y+12);
    Label(Safety?TEXT("YOUR MODULE"):Installed?TEXT("INSTALLED"):TEXT("MODULE PREVIEW"),L+131,123,16,Accent);
    Label(VMRedline::Name(Chosen),L+130,148,38,Paper,0,ButtonWidth-132);
    Label(VMRedline::Trigger(Chosen),L,231,21,Accent,0,ButtonWidth);
    const FString Effect=VMRedline::Benefit(Chosen);
    int BreakAt=Effect.Len();
    if(BreakAt>45)
    {
        BreakAt=Effect.Len()/2;
        while(BreakAt<Effect.Len() && Effect[BreakAt]!=' ') ++BreakAt;
    }
    Label(Effect.Left(BreakAt),L,269,22,Paper,0,ButtonWidth);
    if(BreakAt<Effect.Len()) Label(Effect.Mid(BreakAt+1),L,302,22,Paper,0,ButtonWidth);
    UI.Plate(L,355,ButtonWidth,138,0x392239,0x241B2D);
    Label(TEXT("WHILE ACTIVE"),L+21,371,16,Risk);
    Label(TEXT("You take 25% more damage."),L+21,402,23,Paper,0,ButtonWidth-40);
    Label(FString::Printf(TEXT("Your shield cap drops from %.0f to %d."),FVMKit::BarrierCap,VMRedline::Capacity),
        L+21,445,21,Paper,0,ButtonWidth-40);
    if(Own && !Installed)
    {
        Label(FString::Printf(TEXT("Replaces %s"),VMRedline::Name(Kit.Redline)),L,511,20,Gold,0,ButtonWidth);
        Label(VMRedline::Benefit(Kit.Redline),L,546,18,Muted,0,ButtonWidth);
        Label(TEXT("The old module is lost. The new one activates immediately."),L,575,17,Paper,0,ButtonWidth);
    }
    else
    {
        Label(Installed?(Active?TEXT("Currently active"):TEXT("Currently disabled")):
            TEXT("Activates immediately"),L,521,21,Gold);
        Label(Safety && Active?TEXT("Turn off the power and both penalties. You keep the module."):
            TEXT("You can switch this module on or off for free at any depot."),L,561,18,Paper,0,ButtonWidth);
    }
    const FString Button=Safety?FString(Active?TEXT("Disable for free"):TEXT("Activate for free")):
        Installed?FString(TEXT("Already installed")):
        !Affordable?FString::Printf(TEXT("Need %d more salvage"),VMRedline::Price-Kit.Money):
        FString::Printf(TEXT("%s for %s"),Own?TEXT("Replace"):TEXT("Install"),*PriceLabel);
    UI.Plate(L,ButtonY,ButtonWidth,ButtonHeight,Enabled?Gold:VMUI::Slate,Enabled?0xFFB55B:VMUI::Slate);
    if(Enabled)
    {
        UI.Plate(L+12,ButtonY+10,86,ButtonHeight-20,VMUI::Deep,0x272139,6);
        Label(Pad?TEXT("A"):TEXT("ENTER"),L+55,ButtonY+17,18,Gold,.5f,69);
    }
    Label(Button,(L+End)*.5f+(Enabled?44:0),ButtonY+14,23,Enabled?VMUI::Deep:Installed?Mint:Risk,.5f,438);
}

// Keep the sight clear. Overlapping shots from a single direction share
// one crescent and brighten as the nearest impact approaches.
struct FAttackArcs
{
    struct FArc { FVector2D Dir; float Progress; bool Split,Late; };
    bool CanCounter=false;
    TArray<FArc,TInlineAllocator<4>> Arcs;
    void Add(FVector2D Dir,float Progress,bool Split=false,float Until=FLT_MAX)
    {
        if(Dir.IsNearlyZero()) return;
        const bool Late=CanCounter && Until>0 && Until<=VMEvade::WindowSeconds;
        int Faintest=0;
        for(int I=0;I<Arcs.Num();++I)
        {
            auto& Arc=Arcs[I];
            if((Arc.Dir|Dir)>.87)
            {
                if(Arc.Progress<Progress || (Split && !Arc.Split)) Arc.Dir=Dir;
                Arc.Progress=FMath::Max(Arc.Progress,Progress);
                Arc.Split=Arc.Split || Split;
                Arc.Late|=Late;
                return;
            }
            if(Arcs[Faintest].Progress>Arc.Progress) Faintest=I;
        }
        if(Arcs.Num()<4) Arcs.Add(FArc{Dir,Progress,Split,Late});
        else if(Arcs[Faintest].Progress<Progress) Arcs[Faintest]=FArc{Dir,Progress,Split,Late};
    }

    template<class FLine>
    void Draw(float X,float Y,bool Contrast,FLine&& Line) const
    {
        for(const FArc& Arc:Arcs)
        {
            const FVector2D Side(-Arc.Dir.Y,Arc.Dir.X);
            const float Alpha=.62f+.38f*Arc.Progress;
            const float Width=(Contrast?6.f:4.f)+2*Arc.Progress;
            // Frame the boss instead of drawing an opaque bar over its eye.
            // The centre stays clear as the player lifts the gun into ADS.
            if(Arc.Split)
            {
                const double Radius=174.-12.*Arc.Progress;
                for(double Sign:{-1.,1.})
                {
                    auto Edge=[&](int I){
                        const double Angle=.36+.046*I;
                        return FVector2D(X,Y)+(Arc.Dir*FMath::Cos(Angle)+Side*(Sign*FMath::Sin(Angle)))*Radius;
                    };
                    if(Arc.Late)
                    {
                        const auto A=Edge(0),B=A+Arc.Dir*10.;
                        Line(A.X,A.Y,B.X,B.Y,VM::Ink,8.f);
                        Line(A.X,A.Y,B.X,B.Y,VM::Paper,4.f);
                    }
                    // Paint each layer in one pass. Thick canvas lines can
                    // ignore alpha and obscure the thinner adjacent segments.
                    for(int Pass=0;Pass<2;++Pass)
                    for(int I=0;I<6;++I)
                    {
                        const FVector2D A=Edge(I),B=Edge(I+1);
                        const float Size=(Width+1)*(1.f-.145f*I);
                        const uint32 Hue=Pass==0?0x480810:I==0?(Contrast?0xFFFFFF:0xFFBA84):0xFF3934;
                        Line(A.X,A.Y,B.X,B.Y,Hue,Size+(Pass==0?3.f:0.f));
                    }
                }
                continue;
            }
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
            const auto Tip=At(0)+Arc.Dir*(Arc.Late?14.:8.);
            for(int Sign:{-1,1})
            {
                const auto Base=At(Sign*2);
                if(Arc.Late) Line(Base.X,Base.Y,Tip.X,Tip.Y,VM::Ink,7.f);
                Line(Base.X,Base.Y,Tip.X,Tip.Y,Arc.Late?VM::Paper:Contrast?0xFFDDD5:0xFF5647,Arc.Late?4.f:3.f,Alpha);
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
    const bool LinkTour=VMLink::Practice(*S);
    const bool RedlineTour=VMRedlineTour::Practice(*S);
    const bool ClassTour=VMFollow::Practice(*S);
    const bool BossTour=VMRupture::Practice(*S);
    const bool MasteryTour=VMMastery::Practice(*S);
    const bool RelicTour=VMAwaken::Practice(*S);
    const bool HuntTour=VMCrown::Practice(*S);
    const bool CoreRange=VMCore::Practice(*S);
    const bool BladeRange=VMBlade::Practice(*S);
    const bool Ship=R.Stage==Gate && R.Departure();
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
    const VMUI::FBrush UI{Canvas,U,Contrast,P->Shake>0?.5f+.5f*FMath::Sin(float(GetWorld()->GetRealTimeSeconds())*3.f):0.f};
    auto Color=[](uint32 C,float A=1){return VMUI::Pigment(C,A);};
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
        const TCHAR* Weight=Size>=40?TEXT("BlackItalic"):Size>=25?TEXT("Black"):
            Size>=20?TEXT("Bold"):Size<=16?TEXT("BoldCondensed"):TEXT("Medium");
        auto Face=FCoreStyle::GetDefaultFontStyle(Weight,FMath::Max(7,FMath::RoundToInt(Size*U*.625f)));
        if(Outline)
        {
            Face.OutlineSettings.OutlineSize=FMath::Max(1,FMath::RoundToInt(U*1.55f));
            Face.OutlineSettings.OutlineColor=Color(0x020713,Opacity);
        }
        // The canvas still asks UFont for cache and blend mode when Slate
        // supplies a composite typeface. Keep the runtime UFont on the item.
        UFont* Font=GEngine->GetLargeFont();
        if(!Font) return;
        auto Render=[&](const FString& Part,float Left,float Factor,float Anchor,float Limit)
        {
            FLabelItem Item(FVector2D::ZeroVector,FStringView(Part),Font,Color(C,Opacity));
            Item.SlateFontInfo=Face;
            const float Width=Item.Width();
            if(Limit>0 && Width>Limit*U) Factor=Limit*U/Width;
            Item.Scale=FVector2D(Factor,Factor);
            Item.Position=FVector2D(FMath::RoundToFloat(Left*U-Anchor*Width*Factor),
                FMath::RoundToFloat((T+Size*(1-Factor)*.48f)*U));
            if(Outline || (Playing && C!=VMUI::Deep) || Size>=24)
                Item.EnableShadow(Color(0x07081C,Opacity*(Contrast?1.f:.66f)),FVector2D(0,FMath::Max(1.f,U)));
            Canvas->DrawItem(Item);
        };
        // Legacy records and notices store multiple values in a single string.
        // Keep their saved data intact. Lay out each field with measured spacing.
        if(!Text.Contains(TEXT(" / "))) {Render(Text,L,1,Align,MaxWidth);return;}
        TArray<FString> Fields;
        Text.ParseIntoArray(Fields,TEXT(" / "),true);
        TArray<float,TInlineAllocator<8>> Widths;
        const float Gap=Size*1.26f;
        float Total=0;
        for(auto& Part:Fields)
        {
            Part.TrimStartAndEndInline();
            FLabelItem Test(FVector2D::ZeroVector,FStringView(Part),Font,Color(C));
            Test.SlateFontInfo=Face;
            const float B=Test.Width()/U;
            if(Widths.Num()) Total+=Gap;
            Total+=B;
            Widths.Add(B);
        }
        const float Fit=MaxWidth>0 && Total>MaxWidth?MaxWidth/Total:1.f;
        float Cursor=L-Total*Fit*Align;
        for(int I=0;I<Fields.Num();++I)
        {
            if(I)
            {
                const float A=Cursor+Gap*Fit*.5f,B=T+Size*.59f;
                Line(A,B-Size*Fit*.26f,A,B+Size*Fit*.26f,C,1.25f,Opacity*.52f);
                Cursor+=Gap*Fit;
            }
            Render(Fields[I],Cursor,Fit,0,0);
            Cursor+=Widths[I]*Fit;
        }
    };
    auto Bar=[&](float A,float B,float Length,float Frac,uint32 C,float Depth=6){
        Rect(A,B,Length,Depth,0x233245,.9f);
        Rect(A,B,Length*FMath::Clamp(Frac,0.f,1.f),Depth,C);
    };
    auto Mark=[&](float A,float B,float F){UI.Seal(A,B,F,Line);};
    if(S->RoomMesh && Playing && R.World>=0 && R.World<6 && R.Stage==Fight)
    {
        Rect(0,0,W,H,Ink);
        Mark(X,Y-62,1.15f);
        Label(FString(R.PlaceName()).ToUpper(),X,Y-17,32,Paper,.5f);
        UI.Arc(X,Y-62,41,GetWorld()->GetRealTimeSeconds()*2.f*(P->Shake>0),4.6f,Gold,2,.93f,Line);
        Label(FString::Printf(TEXT("Arriving at room %02d"),R.ShortVisit()?R.Leg:R.Depth()),X,Y+36,19,Ice,.5f);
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
        VMReportPanel::Draw(*P,R,Tour,X,Y,UI,Rect,Line,Label,Mark);
        return;
    }
    float NoticeTop=P->Screen?H-90:H-175;
    // Other full-screen menus can return early. Keep the departure clock
    // above them while a teammate is shopping or reviewing their build.
    ON_SCOPE_EXIT
    {
        if(R.Stage==Gate && P->Screen!=None && P->Screen!=RouteMap &&
            P->Screen!=EchoVault && P->Screen!=Departure)
        {
            const auto V=VMGate::View(*P);
            if(V.Ready>0)
            {
                const uint32 Tone=V.Seconds?Gold:Ice;
                Rect(X-219,0,438,32,Ink,.99f);
                Rect(X-219,30,V.Seconds?438.f*V.Seconds/VMGate::Duration:438.f,2,Tone);
                const FString Timer=V.Seconds?FString::Printf(TEXT("Leaving in %ds"),V.Seconds):
                    FString::Printf(TEXT("%d of %d ready"),V.Ready,V.Total);
                Label(Timer,X-202,4,18,Tone,0,155);
                Label(V.Choice>=0?TEXT("You are ready"):TEXT("Close menu to join the vote"),
                    X+202,5,17,Paper,1,239);
            }
        }
    };
    if(P->Screen==None)
    {
        const float Fade=P->Aim;
        const VMFieldPanel::FPlates Field{UI};
        FAttackArcs Incoming;
        Incoming.CanCounter=P->CanDash() && !VMRange::Active(*S);
        const bool Mission=R.Stage==Fight && R.Hold();
        const float ExtraRow=Mission && R.Branched()?34.f:0.f;
        const auto GateView=R.Stage==Gate?VMGate::View(*P):VMGate::FView();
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
        if(Mission && R.Destination()==2)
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
                const bool Target=VMObjective::Shootable(R) || R.Destination()==3;
                if(!Target && Range<Node.Radius) continue;
                const FVector Anchor=Target?VMObjective::Center(R,Node):Node.Pos+FVector(0,0,135);
                FVector2D Q;
                const bool Ahead=Point(Anchor,Q);
                const bool Across=Ahead && Q.X>84 && Q.X<W-84;
                const bool Here=Across && Q.Y>70 && Q.Y<H-60;
                // A marker through solid cover should never read as an open shot.
                const bool Blocked=Here && VMObjective::Shootable(R) && !S->Clear(P->Origin(),Anchor);
                const FString Caption=Blocked?Node.Label+TEXT("   Blocked"):
                    FString::Printf(TEXT("%s   %dm"),*Node.Label,FMath::RoundToInt(Range/100.f));
                const uint32 Tint=Blocked?Gold:Node.Tint;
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
                    const float Height=Target?Node.Radius+32:R.Destination()==4?215:86;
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
                    if(Q.X<530) B=FMath::Max(B,ExtraRow+(JunctionHere && Fade<.45f?(K.EchoTrial>=0?282.f:240.f):K.EchoTrial>=0?240.f:198.f));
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
                    Incoming.Add(VMNav::Bearing(F.Pos,Player,EyeRight),F.CrownCast,false,
                        (1.f-F.CrownCast)*(F.CrownRepeat?VMCrown::SecondBoltSeconds:VMCrown::CastSeconds));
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
                        float Until=FLT_MAX;
                        const bool Danger=K.HP>0 && VMNav::Threatens(*S,F,Zone,Player,&Until);
                        if(Danger) Incoming.Add(VMNav::Bearing(F.Source,Player,EyeRight),Progress,false,Until);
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
#if !UE_BUILD_SHIPPING
                if(S->Test && F.Boss && R.Stage==Gate && S->Foes.Num()==2 && S->Foes[0].Boss && S->Foes[1].Boss)
                {
                    const float PortraitX=X+(I?260.f:-260.f);
                    Field.Plate(PortraitX-154,44,308,48,Gold,9);
                    Label(F.Name(R.Destination()),PortraitX,53,24,Paper,.5f,283);
                    continue;
                }
#endif
                if(F.Boss)
                {
                    Field.Plate(X-202,24,404,81,Red,12);
                    Line(X-190,24,X-110,24,Red,2.5f);
                    VMCrownPanel::Mark(X-177,45,11,Gold,Line);
                    Label(F.Name(R.Destination()),X-154,31,23,Paper,0,236);
                    const bool Casting=F.RupturePhase && F.RuptureTime>0;
                    const bool Broken=F.BrokenTime>0;
                    float NextBlast=FLT_MAX;
                    if(F.RupturePhase && VMRupture::Threatens(*S,F,*P,&NextBlast))
                        Incoming.Add(VMNav::Bearing(F.Pos,Player,EyeRight),
                            1.f-FMath::Clamp(NextBlast/FMath::Max(.01f,F.RuptureWindow),0.f,1.f),true,NextBlast);
                    if(Casting || Broken)
                    {
                        const uint32 Hue=Broken?Mint:Gold;
                        const float CastLeft=Broken?F.BrokenTime:F.RuptureTime;
                        const float Full=Broken?VMRupture::Stagger:F.RuptureWindow;
                        Field.Plate(X-202,108,404,60,Hue,8);
                        const FString Title=Broken?FString(TEXT("Staggered")):
                            FString(VMRupture::Name(R.Destination(),VMRupture::Second(*S,F)));
                        Label(Title,X-189,111,20,Hue,0,221);
                        Label(FString::Printf(TEXT("%.1f s"),CastLeft),X+189,113,17,Paper,1,65);
                        if(Casting)
                            for(int Segment=0;Segment<F.MaxResolve;++Segment)
                                Rect(X+117-(F.MaxResolve-Segment)*12,118,9,9,Segment<F.Resolve?Gold:0x504656);
                        Label(Broken?TEXT("Squad deals 35% more damage"):TEXT("Shoot the eye or use melee to interrupt"),
                            X-189,134,17,Paper,0,378);
                        Bar(X-189,157,378,CastLeft/FMath::Max(.01f,Full),Hue,3);
                    }
                    else VMReactionPanel::Hint(*P,F,X,109,Rect,Label);
                    Label(Defense,X+189,35,16,Tone,1);
                    Bar(X-190,65,380,F.HP/F.MaxHP,Red,7);
                    if(F.Shield>0) Bar(X-190,59,380,F.Shield/F.MaxShield,Ice,4);
                    for(int J=1;J<=2;J++) Rect(X-191+126.7f*J,64,2,9,Ink);
                    Label(FString::Printf(TEXT("Phase %d of 3"),F.Phase()+1),X-189,77,16,Muted);
                    const FString Counter=VMArena::Hint(S,P);
                    if(!Counter.IsEmpty())
                    {
                        const bool Safe=VMArena::Safe(S,P);
                        if(!Safe) Incoming.Add(VMNav::Bearing(F.Pos,Player,EyeRight),
                            1.f-FMath::Clamp(VMArena::UntilHit(R)/2.85f,0.f,1.f),false,VMArena::UntilHit(R));
                        Label(Counter,X+189,77,16,Safe?Mint:Red,1,274);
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
                    Field.Plate(Q.X-94,Q.Y-29,188,27,Tone,6);
                    if(Crowned)
                    {
                        const auto& Elite=VMCrown::Info(F.Crown);
                        VMCrownPanel::Mark(Q.X-79,Q.Y-16,8,Elite.Tint,Line);
                        Label(FString(Elite.Name)+TEXT(" elite"),Q.X-64,Q.Y-26,16,Elite.Tint,0,96);
                    }
                    else Label(F.Name(R.Destination()),Q.X-88,Q.Y-26,16,F.Breed?VMBeast::Info(F.Breed).Light:Paper,0,116);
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
            else if(R.Stage==Reward && I==0 && !K.Claimed){C=Gold;Name=R.BonusCache()?TEXT("Bonus cache"):TEXT("Reward cache");}
            else if(R.Stage==Gate && I==0 && R.Cache()){Name=TEXT("Fabricator");C=Mint;}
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
            float BoxWidth=FMath::Clamp(float(Name.Len()*9+32),88.f,182.f);
            if(R.Stage==Gate && I>0)
            {
                A=FMath::Clamp(A,BoxWidth*.5f+5,W-BoxWidth*.5f-5);
                if(JunctionHere && A-BoxWidth*.5f<448) B=FMath::Max(B,261.f);
                if(A-BoxWidth*.5f<372) B=FMath::Max(B,Ship || R.Cache()?256.f:214.f);
                if(A+BoxWidth*.5f>W-257) B=FMath::Max(B,Fade<.45f?350.f:142.f);
            }
            Field.Plate(A-BoxWidth*.5f,B-39,BoxWidth,27,C,6);
            Line(A-10,B-12,A+10,B-12,C,1.8f);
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
                    Field.Plate(A-102,B,204,26,GridTint,6);
                    const int Meters=FMath::RoundToInt(FVector::Dist2D(P->GetActorLocation(),JunctionPos)/100.);
                    Label(VMJunctionPanel::Name(R.Junction),A-89,B+2,17,GridTint,0,128);
                    Label(FString::Printf(TEXT("%d m"),Meters),A+91,B+2,16,Paper,1,45);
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
                const bool Carrier=Mission && R.Destination()==2 && Friend->Cargo>=0;
                const bool Down=Friend->Kit.HP<=0;
                FString Ally=Ops[Friend->Kit.Op].Name;
                if(Carrier) Ally+=TEXT(" carries the cell");
                if(BaseNow) Ally+=FString(TEXT("   "))+Coats[Friend->Kit.Coat];
                if(Down) Ally=TEXT("Hold ")+P->Button(UseKey)+TEXT(" to revive");
                Label(Ally,Q.X,Q.Y,19,Down?Red:Mint,.5f,210,1,true);
                Bar(Q.X-34,Q.Y+24,68,Friend->Kit.HP/Friend->Kit.MaxHP(),Mint,4);
                if(!Down && Friend->Kit.Barrier>0)
                    Bar(Q.X-34,Q.Y+19,68,Friend->Kit.Barrier/Friend->Kit.ShieldLimit(),Ice,3);
            }
        }
        const int Pickup=Focus<0?P->NearestDrop():-1;
        // Keep confirmations clear of the swap card at large HUD sizes.
        if(Pickup>=0) NoticeTop=H-52;
        else if(Focus>=0) NoticeTop=H-88;
        for(const auto& D:S->Drops)
        {
            bool CacheItem=D.Cost>0;
            float Range=FVector::Dist2D(P->GetActorLocation(),D.Pos);
            if(Pickup==D.ID && K.HP>0)
            {
                VMComparePanel::Pickup(*P,D,X,Y,H,Labels,UI,Rect,Line,Label);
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
        if(K.HP<=0)
        {
            Field.Plate(X-163,Y+62,326,44,Red);
            Label(TEXT("Downed"),X-145,Y+68,24,Red,0,90);
            Label(TEXT("Waiting for a revive"),X+145,Y+73,18,Paper,1,177);
        }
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
            {
                const FVector2D Origin=FVector2D(X,Y)-FVector2D(0,16);
                if(!Arc.Split) Labels.Add(Origin+Arc.Dir*100.);
                else for(double Side:{-78.,78.})
                    Labels.Add(Origin+Arc.Dir*148.+FVector2D(-Arc.Dir.Y,Arc.Dir.X)*Side);
            }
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
            const bool Race=(R.Destination()==4 || R.Destination()==9) && R.ObjectiveTime>0 && R.Charge<1;
            const int Steps=VMObjective::Steps(R);
            const FString Value=Race?FString::Printf(TEXT("%.1f s"),R.ObjectiveTime):
                Steps==1?FString::Printf(TEXT("%d%%"),FMath::FloorToInt(R.Charge*100)):
                FString::Printf(TEXT("%d of %d"),FMath::RoundToInt(R.Charge*Steps),Steps);
            Field.Plate(32,Top,416,81+ExtraRow,Accent,10);
            UI.Gem(55,Top+19,11,Accent,true);
            Label(VMObjective::Title(R),75,Top+6,20,Paper,0,208);
            Label(R.Charge>=1?TEXT("Secure"):Race?TEXT("Time left"):TEXT("Progress"),433,Top+8,16,Muted,1,78);
            Label(Value,348,Top+7,18,Race && R.ObjectiveTime<4?Red:Accent,1,62);
            Label(VMObjective::Instruction(S,P),46,Top+33,18,Paper,0,388);
            Bar(46,Top+65,387,R.Charge,Accent,7);
            for(int I=1;I<Steps;++I) Rect(45+387*I/Steps,Top+64,3,9,Ink);
            if(ExtraRow>0)
            {
                const bool Won=R.ObjectiveBonus==FVMRun::EarnedBonus;
                const bool Miss=R.ObjectiveBonus==FVMRun::MissedBonus;
                const bool Live=R.ObjectiveBonus==FVMRun::Racing;
                const float Limit=VMObjective::BonusLimit(R);
                const uint32 Tone=Won?Mint:Miss?Muted:Gold;
                const float J=Top+93;
                if(Won)
                {
                    Line(47,J,52,J+5,Tone,3);
                    Line(52,J+5,61,J-6,Tone,3);
                }
                else Diamond(54,J,6,Tone);
                const FString Note=Won?TEXT("Bonus earned. Choose from six rewards."):
                    Miss?TEXT("Bonus expired. You keep your progress."):
                    Live?TEXT("Finish for 3 more choices"):
                    FString::Printf(TEXT("Finish within %.0f s for 3 more choices"),Limit);
                Label(Note,71,J-11,17,Tone,0,Live?221:363);
                if(Live)
                {
                    Bar(292,J-2,71,R.BonusTime/Limit,Gold,5);
                    Label(FString::Printf(TEXT("%.1f s"),R.BonusTime),433,J-12,18,Gold,1,65);
                }
            }
        }
        if(R.Stage==Fight && uint32(K.EchoTrial)<VMEchoPower::Count)
        {
            const bool HiddenHud=Fade>=.98f && P->Reload<=0;
            const float Top=ExtraRow+(HiddenHud?(Mission?119:31):Mission?196:218);
            const bool Done=VMEcho::Complete(R,K);
            const uint32 Tint=Done?Mint:VaultColor;
            Field.Plate(32,Top,416,36,Tint,7);
            if(Done)
            {
                Line(45,Top+18,50,Top+23,Mint,2.5f);
                Line(50,Top+23,60,Top+12,Mint,2.5f);
            }
            else Diamond(52,Top+18,7,Tint);
            Label(TEXT("TRIAL"),70,Top+9,15,Tint,0,50);
            Label(VMEchoPower::Info(K.EchoTrial).Name,126,Top+7,18,Paper,0,183);
            Label(VMEcho::Tracker(R,K),433,Top+7,18,Done?Mint:Muted,1,116);
        }
        if(JunctionHere && Fade<.45f && !Large)
        {
            const float Top=ExtraRow+(Mission?(K.EchoTrial>=0?238.f:196.f):R.Stage==Gate?177.f:149.f);
            Field.Plate(32,Top,416,36,GridTint,7);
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
                    Label(FString::Printf(TEXT("Shelter %d    Overload %d"),Votes.Shield,Votes.Storm),70,Top+7,17,GridTint,0,225);
                else Label(Votes.Crew>1?TEXT("Vote at the power junction"):TEXT("Optional power junction"),70,Top+7,17,GridTint,0,225);
                Label(Meters<=2?FString(TEXT("Nearby")):FString::Printf(TEXT("%s   %d m"),Bearing,Meters),
                    432,Top+7,17,Paper,1,126);
            }
            else Label(R.Junction==VMJunction::Shelter?TEXT("Shelter grants a squad shield for 18 seconds."):
                TEXT("Overload adds lightning and better loot."),70,Top+7,17,GridTint,0,365);
        }
        if(ChargedBoss && K.HP>0 && !Large) VMJunctionPanel::Battle(*P,32,149,Rect,Label);
        const VMPairPanel::FNotice Combo(*P);
        const bool ShowAmmo=Fade<.98f || BaseNow || P->Reload>0;
        if(!Large && R.Stage==Fight && K.HP>0)
        {
            const bool LinkShown=R.WaveBand>0 && R.Countdown<=0 && !VMRange::Active(*S) &&
                VMLinkPanel::Field(*P,W,H,ShowAmmo,Rect,Line,Label);
            VMReactionPanel::Notice(*P,W,H,LinkShown,Rect,Label);
            VMFollowPanel::Notice(*P,W,H,Rect,Label);
        }
        const bool ComboShown=!Large && Combo.Pair>=0;
        const bool SurgeShown=!Large && !BaseNow && K.HP>0 && P->SurgeRoom==R.Serial && P->SurgeFlash>=0 &&
            P->SurgeFlash<VMSurge::Count && P->SurgeUntil>GetWorld()->GetTimeSeconds();
        // Keep the relic in one place even when all three echoes trigger.
        float RelicHeight=!Large && K.HP>0 && (R.Stage==Fight || (R.Stage==Gate && Fade<.45f))?
            VMAwakenPanel::Field(*P,R,H,Field,Rect,Line,Label):0.f;
        if(!Large && R.Stage==Fight && K.HP>0 && K.Overclocked() && R.WaveBand>0 && R.Countdown<=0 &&
            !VMRange::Active(*S))
        {
            const float Top=H-294-RelicHeight;
            const uint32 Tint=VMRedline::Color(K.Redline);
            Field.Plate(32,Top,278,30,Tint,7);
            Line(43,Top+21,50,Top+9,0xFF536A,3);
            Line(50,Top+21,57,Top+9,0xFF536A,3);
            Label(VMRedline::Name(K.Redline),65,Top+4,17,Tint,0,120);
            Label(VMRedline::Status(*P),299,Top+5,15,Paper,1,111);
            RelicHeight+=34;
        }
        if(!Large && R.Stage==Fight && K.HP>0 && P->MasteryFlash>0 && P->MasteryLast>=1 && P->MasteryLast<=3)
        {
            constexpr uint32 Tones[]={0xFF9365,0x75D6FF,0x91F1AD};
            const int Which=P->MasteryLast;
            const float Top=H-294-RelicHeight;
            const uint32 Tint=Tones[Which-1];
            Field.Plate(32,Top,278,30,Tint,7);
            Diamond(54,Top+15,7,Tint);
            Label(VMBuild::MasteryName(Which),74,Top+4,17,Tint,0,142);
            Label(TEXT("MASTERY"),297,Top+5,15,Paper,1,74);
            Rect(36,Top+28,266*FMath::Min(1.f,P->MasteryFlash/1.35f),2,Tint);
            RelicHeight+=34;
        }
        const float NoticeHeight=RelicHeight+(ComboShown?56.f:SurgeShown?38.f:0.f);
        if(R.Stage==Fight && K.HP>0 && P->EchoRoom==R.Serial)
        {
            int Row=0;
            const float Pitch=FMath::Clamp((H-264-NoticeHeight-274)/3.f,25.f,33.f);
            const double Now=GetWorld()->GetTimeSeconds();
            for(int Id=0;Id<P->EchoFeedback.Num();++Id)
            {
                const float Left=float(P->EchoFeedback[Id]-Now);
                if(Left<=0 || !(K.Echoes&(1<<Id))) continue;
                const float Top=H-261-Pitch*(Row+1)-NoticeHeight;
                ++Row;
                const auto& Power=VMEchoPower::Info(Id);
                const float Center=Top+(Pitch-3)*.5f;
                Field.Plate(32,Top,278,Pitch-3,Power.Color,6);
                Diamond(54,Center,6,Power.Color);
                Label(Power.Name,75,Center-11,17,Paper,0,153);
                Label(TEXT("ECHO"),290,Center-10,15,Power.Color,1);
                Rect(35,Top+Pitch-5,266*FMath::Clamp(Left/1.45f,0.f,1.f),2,Power.Color);
            }
        }
        // One short receipt above the ability rows, clear of the reticle,
        // objective and attack warnings. A new event replaces the old one.
        if(ComboShown) Combo.Draw(K,H-RelicHeight,Rect,Line,Label,Diamond);
        else if(SurgeShown)
        {
            const auto& Power=VMSurge::Info(P->SurgeFlash);
            const uint32 Accent=P->SurgeLinked?Gold:Power.Color;
            const float Top=H-297-RelicHeight;
            const float TimeLeft=FMath::Clamp(float(P->SurgeUntil-GetWorld()->GetTimeSeconds()),0.f,1.25f);
            Field.Plate(32,Top,278,36,Accent,6);
            VMSurge::Glyph(P->SurgeFlash,P->SurgeLinked,61,Top+18,.47f,Line,Diamond);
            Label(Power.Name,89,Top+7,17,Power.Color,0,122);
            Label(P->SurgeLinked?TEXT("EVOLVED"):TEXT("SURGE"),290,Top+8,15,Accent,1,72);
            Rect(36,Top+34,265*TimeLeft/1.25f,2,Accent);
        }
        const bool Converted=!BaseNow && K.Conversion!=VMConversion::Stock;
        const bool TraitShown=!Large && K.HP>0 && VMWeaponTrait::Enabled(*P) &&
            (ShowAmmo || VMWeaponTrait::Flash(*P)>0 || VMWeaponTrait::Hits(*P)>0);
        if(TraitShown)
            VMWeaponTraitPanel::Charge(*P,W-318,H-144,Converted?168.f:286.f,Rect,Label);
        if(ShowAmmo)
        {
            if(VMRange::Active(*S)) VMRange::Panel(*P,W,Rect,Line,Label);
            else
            {
                VMFieldPanel::Location(R,BaseNow,Field,Rect,Line,Label,Mark);
                VMFieldPanel::Readout(*P,R,W,BaseNow,Field,Rect,Line,Label);
                if(BaseNow && !S->SaveNotice.IsEmpty())
                {
                    Field.Plate(32,108,575,36,Gold,7);
                    Label(S->SaveNotice,46,115,17,Gold,0,545);
                }
                if(!BaseNow && !Mission)
                {
                    const FString Objective=R.Stage==Reward?(K.Claimed?TEXT("Waiting for squad"):R.BonusCache()?TEXT("Open bonus cache"):TEXT("Open reward cache")):
                        R.Stage==Gate?(Ship?TEXT("Ready up at departure"):TEXT("Ready up at the exit")):
                        R.Boss()?FString(TEXT("Clear the arena")):R.Cache()?FString(TEXT("Secure the depot")):FString(TEXT("Clear the area"));
                    const uint32 Task=R.Stage==Reward?Gold:R.Stage==Gate?Mint:Ice;
                    Field.Plate(32,105,334,38,Task,7);
                    UI.Gem(54,124,9,Task,true);
                    Label(Objective,75,112,20,Paper,0,273);
                    auto Brief=[&](const FString& Heading,const FString& Note,uint32 Tone)
                    {
                        Field.Plate(32,147,334,Note.IsEmpty()?28:60,Tone,6);
                        Label(Heading,47,Note.IsEmpty()?150:153,18,Tone,0,304);
                        if(!Note.IsEmpty()) Label(Note,47,179,17,Paper,0,304);
                    };
                    if(R.Stage==Gate && R.Cache() && !Ship)
                        Brief(TEXT("Free conversions at the fabricator"),
                            R.ShortVisit()?TEXT("Next choice locks rooms 5 and 6."):TEXT("Change how your shots work."),Mint);
                    if(R.Stage==Gate && !Ship && !R.Cache())
                    {
                        const auto Next=VMRouteMap::Next(R,1);
                        const int Span=VMEncounter::Commitment(Next);
                        const bool Choose=VMRouteMap::Count(R)>1;
                        Brief(Next.Hold()?VMObjective::Title(Next):Next.Boss()?FString(TEXT("Boss ahead")):FString(TEXT("Depot raid ahead")),
                            Choose && Span>1?FString::Printf(TEXT("Difficulty locks for %d rooms."),Span):FString(),Gold);
                    }
                    if(R.Stage==Fight && S->Foes.Num()>2 && VMVisit::Patrol(R)!=VMVisit::EPatrol::None)
                        Brief(TEXT("Extra patrol"),TEXT("Clear the room for bonus salvage."),Gold);
                    if(Ship && !Tour)
                        Brief(FString::Printf(TEXT("Extract to bank %d points"),R.Payout()),
                            CanPush?FString::Printf(TEXT("Risk %d to push to %s"),R.AtRisk(),R.StopName(R.World+1)):
                            FString(TEXT("Return to base after this final stop.")),Mint);
                }
            }
            VMFieldPanel::Vitals(*P,H,BaseNow,Field,Rect,Line,Label);
            if(Converted)
            {
                const uint32 Tint=VMConversion::Color(K.Conversion);
                const float Width=TraitShown?115.f:173.f;
                const float Left=W-32-Width;
                Field.Plate(Left,H-144,Width,28,Tint,6,true);
                VMConversionPanel::Glyph(K.Conversion,Left+17,H-130,Tint,Line);
                Label(VMConversion::Name(K.Conversion),Left+34,H-141,17,Tint,0,Width-41);
            }
            VMFieldPanel::Weapon(*P,W,H,Field,Rect,Line,Label);
        }
        else if(!Large) VMFieldPanel::CounterNotice(*P,H,Field,Rect,Line,Label);
        if(GateView.Ready>0 && !Large)
        {
            const uint32 Tone=GateView.Seconds?Gold:Ice;
            Field.Plate(X-178,36,356,65,Tone,7);
            Label(FString::Printf(TEXT("%d of %d ready"),GateView.Ready,GateView.Total),X-158,43,20,Paper,0,142);
            Label(GateView.Seconds?FString::Printf(TEXT("Leaving in %ds"),GateView.Seconds):
                FString::Printf(TEXT("Need %d to start"),GateView.Needed),X+156,43,19,Tone,1,160);
            const bool Shortcut=PadInput?!P->PadBinds.Contains(EKeys::Gamepad_DPad_Right):!P->Binds.Contains(EKeys::Enter);
            const FString Key=Shortcut?FString(PadInput?TEXT("D-Right"):TEXT("Enter")):P->Button(UseKey);
            Label(Shortcut || (Focus<0 && P->NearestDrop()<0)?FString::Printf(TEXT("[%s]  %s"),*Key,
                GateView.Choice>=0?TEXT("Review your vote"):TEXT("Join the vote")):FString(TEXT("Step clear of loot to vote")),
                X,71,17,Mint,.5f,320);
        }
        if(Focus>=0 && !Large)
        {
            const bool AtJunction=Focus==VMJunction::FocusId;
            FString Prompt=AtJunction?(R.Junction?TEXT("Review junction"):S->Team().Num()>1?TEXT("Vote on power"):TEXT("Route power")):
                BaseNow?Stations[Focus]:R.Stage==Reward?TEXT("Open cache"):Focus==0?TEXT("Fabricator"):Ship?TEXT("Extract"):TEXT("Open route map");
            if(Ship && Focus==2) Prompt=CanPush?TEXT("Vote on departure"):TEXT("Ready to extract");
            const uint32 Tint=AtJunction?GridTint:Ice;
            Field.Plate(X-153,Y+131,306,44,Tint);
            VMFieldPanel::Key(P->Button(UseKey),X-139,Y+142,50,Tint,Rect,Label);
            Label(Prompt,X-72,Y+140,21,Paper,0,201);
            UI.Gem(X+137,Y+153,6,Tint,true);
            if(Focus==0 && R.Stage==Gate && R.Cache())
            {
                Rect(X-153,Y+175,306,29,Ink,.95f);
                Label(TEXT("Free gun conversions on tab 3"),X,Y+179,17,Mint,.5f,290);
            }
        }
        if(BaseNow && Focus<0 && !Large)
        {
            Field.Plate(X-220,H-88,440,41,Ice,9);
            const auto Binding=[&](float L,int Bind,const TCHAR* Action,float Limit)
            {
                VMFieldPanel::Key(P->Button(Bind),L,H-78,51,Ice,Rect,Label);
                Label(Action,L+60,H-78,17,Paper,0,Limit);
            };
            Binding(X-207,FireKey,TEXT("Practice fire"),98);
            Binding(X-31,AimKey,TEXT("Aim"),51);
            Binding(X+87,ReloadKey,TEXT("Reload"),64);
        }
        if(Large || (!BaseNow && Fade<.45f))
        {
            const float CX=Large?X:W-139, CY=Large?Y+(Mission?18:6):206;
            if(Large)
            {
                Rect(0,0,W,H,Ink,.43f);
                Field.Plate(X-413,Y-312,826,624,Ice,17);
                Line(X-396,Y-312,X-155,Y-312,Ice,3);
                UI.Gem(X-376,Y-283,11,Gold,true);
                Label(BaseNow?FString(TEXT("Orbital base")):FString(R.PlaceName()),X-351,Y-301,26,Paper,0,252);
                Label(TEXT("Area map"),X,Y-295,19,Ice,.5f);
                if(!BaseNow)
                {
                    Label(TEXT("SEED"),X+262,Y-293,15,Muted,1);
                    Label(N(R.Seed),X+384,Y-298,22,Gold,1,109);
                }
                if(Mission) Label(VMObjective::Instruction(S,P),X,Y-266,17,Paper,.5f,742);
            }
            else
            {
                Field.Plate(CX-114,CY-100,228,200,Ice,11,true);
                Line(CX-103,CY-100,CX-75,CY-100,Ice,2);
                Line(CX+103,CY+100,CX+75,CY+100,Ice,2);
            }
            const float HalfW=Large?389:105,HalfH=Large?(Mission?231:243):92;
            Rect(CX-HalfW,CY-HalfH,2*HalfW,2*HalfH,0x070C1C,.72f);
            for(int I=-4;I<=4;++I)
                Rect(CX+HalfW*I*.2f,CY-HalfH,1,2*HalfH,Ice,I?.055f:.11f);
            for(int I=-3;I<=3;++I)
                Rect(CX-HalfW,CY+HalfH*I*.25f,2*HalfW,1,Ice,I?.055f:.11f);
            const auto B=S->Level.Bounds;
            const FVector CenterOfMap=B.GetCenter();
            const float Scale=FMath::Min((Large?708.f:199.f)/float(B.GetSize().Y),(Large?(Mission?427.f:448.f):175.f)/float(B.GetSize().X));
            auto Map=[&](FVector A){return FVector2D(CX+(A.Y-CenterOfMap.Y)*Scale,CY-(A.X-CenterOfMap.X)*Scale);};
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
                    const FVector World=CenterOfMap+FVector((CY-Center.Y)/Scale,(Center.X-CX)/Scale,0);
                    if(S->Level.Floor(World)>(G.A.Z+G.B.Z)*.5+1.) continue;
                    SlopeMark(Center,G.B.Z>G.A.Z?D:-D,5);
                }
            }
            for(const auto& Box:S->Level.Solids)
            {
                auto Q=Map(Box.Min);
                const float DX=Box.GetSize().Y*Scale,DY=Box.GetSize().X*Scale;
                Rect(Q.X,Q.Y-DY,DX,DY,0x474C6A);
                if(Large && DX>3 && DY>3)
                {
                    Rect(Q.X,Q.Y-DY,DX,1.5f,0x8D97BC);
                    Rect(Q.X,Q.Y-2,DX,2,0x2A2D49);
                }
            }
            for(const auto& D:S->Drops)
            {
                auto Q=Map(D.Pos); float Size=Large?4:2;
                Rect(Q.X-Size,Q.Y-Size,Size*2,Size*2,D.Cost?Gold:0xCE9FFF);
                if(Large && D.Cost) Label(N(D.Cost),Q.X+9,Q.Y-8,14,Gold);
            }
            // Spread names around a pack. Marks stay at their actual
            // coordinates even when no readable label fits nearby.
            TArray<FVector2D,TInlineAllocator<12>> TagCenters;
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
                else if(Large)
                {
                    for(int Row:{1,-1,2,-2})
                    {
                        FVector2D Tag(Q.X,Q.Y+Row*18);
                        if(FMath::Abs(Tag.Y-CY)>HalfH-11 || FMath::Abs(Tag.X-CX)>HalfW-45) continue;
                        if(TagCenters.ContainsByPredicate([&](const FVector2D& Other){
                            return FMath::Abs(Tag.X-Other.X)<101 && FMath::Abs(Tag.Y-Other.Y)<18;
                        })) continue;
                        TagCenters.Add(Tag);
                        Label(F.Name(R.Destination()),Tag.X,Tag.Y-9,14,Paper,.5f,97,1,true);
                        break;
                    }
                }
            }
            for(int I=0;I<S->Level.Stations.Num();I++)
            {
                auto Q=Map(S->Level.Stations[I]);
                if(BaseNow)
                {
                    UI.Gem(Q.X,Q.Y,7,StationColors[I]);
                    Label(Stations[I],Q.X,Q.Y-29,16,StationColors[I],.5f,121,1,true);
                }
                else if(I==0 && (R.Stage==Reward || (R.Stage==Gate && R.Cache()))) Diamond(Q.X,Q.Y,Large?9:5,Gold);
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
                    const bool Pair=R.Destination()==2 && VMVisit::Alternate(R) && Node.Id<2;
                    const float Side=Pair?(Node.Id?1.f:-1.f):0.f;
                    Label(Node.Label,Q.X+Side*9,Q.Y-32,16,Tint,.5f-Side*.5f,116);
                }
            }
            auto DrawPilot=[&](AVMPilot* A)
            {
                const auto Q=Map(A->GetActorLocation());
                const auto D=A->GetActorForwardVector();
                const uint32 Tone=A==P?Ice:A->Kit.HP>0?Mint:Red;
                if(A==P)
                {
                    UI.Arc(Q.X,Q.Y,Large?17:9.5f,0,2*UE_PI,Tone,1.4f,.68f,Line);
                    UI.Arc(Q.X,Q.Y,Large?14:7,0,2*UE_PI,Ink,3,.7f,Line);
                }
                PilotMark(Q,FVector2D(D.Y,-D.X).GetSafeNormal(),Large?12:7,Tone);
                if(A!=P) Label(Ops[A->Kit.Op].Name,Q.X,Q.Y+(Large?12:8),Large?16:12,Tone,.5f,Large?106:57);
            };
            for(auto* A:S->Team()) if(A!=P) DrawPilot(A);
            DrawPilot(P);
            if(Large)
            {
                const float Row=Y+282;
                Rect(X-388,Row-22,776,1.5f,Muted,.45f);
                UI.Gem(X,Row-22,5,Gold);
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
                    if(JunctionHere)
                    {
                        const uint32 Tone=GridTint;
                        const float TagY=CY-HalfH+25;
                        VMFieldPanel::Glyph(24,X-359,TagY,Tone,Line);
                        Label(VMJunctionPanel::Name(R.Junction),X-339,TagY-10,16,Tone,0,120,1,true);
                    }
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
        const bool TwoHands=R.BonusCache();
        const auto Hand=TwoHands && P->Panel==1?VMReward::BonusHand(R,K):VMReward::Deal(R,K);
        const int ChargedSlot=VMReward::ChargedSlot(R,Hand);
        const int Index=FMath::Clamp(P->Selected,0,2);
        const auto& Pick=Hand[Index];
        const auto Evolution=[&](const FCard& Card)->const VMEvolution::FInfo* {
            return Card.Kind==EKind::Path && Card.Mod?
                &VMEvolution::Info(2*K.Op+Card.Id,Card.Mod,Card.Tier):nullptr;
        };
        const auto TintOf=[&](const FCard& Card) -> uint32 {
            if(const auto* Power=Evolution(Card)) return Power->Color;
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
            case EKind::Path:
                if(Card.Mod) return FString::Printf(TEXT("%s EVOLUTION    RANK %d"),VMTalents::Name(K.Op,Card.Id),Card.Tier).ToUpper();
                return FString::Printf(TEXT("%s PATH    RANK %d"),Op.Name,Card.Tier).ToUpper();
            case EKind::Artifact: return TEXT("RELIC");
            case EKind::Surge:
            {
                const FString Type=FString(VMSurge::Info(Card.Id).Grade)+TEXT(" SURGE");
                if(Card.Mod>0) return (Type+TEXT("    REPLACES ")+VMSurge::Info(Card.Mod-1).Name).ToUpper();
                return (Type+(VMSurge::Owned(K,VMSurge::Partner(Card.Id))?TEXT("    EVOLVE PAIR"):TEXT(""))).ToUpper();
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
            if(const auto* Power=Evolution(Card))
                VMEvolutionPanel::Emblem(*Power,CX,CY,Scale,Line);
            else if(Card.Kind==EKind::Path)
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
                VMAwakenPanel::Glyph(Card.Id,CX,CY,1.84f*Scale,C,Line);
        };

        const float Left=X+VMCacheLayout::Left,Right=X+36,End=X+660;
        const float Top=Y+VMCacheLayout::Top(0),Bottom=Y+VMCacheLayout::Top(2)+VMCacheLayout::Height;
        const bool Symbol=Pick.Kind==EKind::Upgrade || Pick.Kind==EKind::Artifact || Pick.Kind==EKind::Surge;
        const float ChoiceTime=P->Shake>0?GetWorld()->GetRealTimeSeconds():0;
        const VMChoiceUI::TPaint Choice(Rect,Line,Label,ChoiceTime);
        // Keep the authored equipment viewport clear. Only the surrounding
        // canvas is opaque so the selected weapon still turns in the light.
        Rect(0,0,W,Top,Ink,.965f);
        Rect(0,Top,Right,253,Ink,.965f);
        Rect(Right,Top,End-Right,253,Ink,Evolution(Pick)?1.f:Symbol?.965f:.34f);
        Rect(End,Top,W-End,253,Ink,.965f);
        Rect(0,Top+253,W,H-Top-253,Ink,.965f);
        Mark(Left+16,Y-345,.83f);
        Label(R.Boss()?TEXT("BOSS CACHE"):TEXT("REWARD CACHE"),Left+47,Y-358,20,Gold);
        Choice.Spark(Left+224,Y-345,5,Gold);
        Label(FString::Printf(TEXT("%s   ROOM %02d"),R.PlaceName(),R.Leg).ToUpper(),Left+244,Y-358,19,Muted,0,354);
        Label(TEXT("Choose one reward"),Left-3,Y-314,54);
        if(TwoHands)
        {
            // These are two views of a single personal pick.
            const float Row=Y+VMCacheLayout::TabY;
            const float Span=VMCacheLayout::TabWidth;
            for(int Page=0;Page<2;++Page)
            {
                const bool On=P->Panel==Page;
                const float Tab=X+VMCacheLayout::TabX+190*Page;
                const uint32 Tone=Page?Gold:Ice;
                Choice.Tile(Tab,Row,Span,VMCacheLayout::TabHeight,On?Tone:VMChoiceUI::Edge,8,On?1.f:.67f);
                if(Page) Choice.Spark(Tab+27,Row+24,8,On?Ink:Tone);
                Label(Page?TEXT("Bonus"):TEXT("Standard"),Tab+Span*.5f,Row+9,23,On?Ink:Paper,.5f,123);
                if(On) Rect(Tab+15,Row+45,Span-30,3,Paper);
            }
            Label(TEXT("Objective complete. Pick one of six."),X+80,Row+55,18,Gold,.5f,370);
        }
        Label(FString(Op.Name),End,Y-354,33,Paper,1,330);
        if(K.Path>=0)
        {
            Label(VMTalents::Name(K.Op,K.Path),End-97,Y-306,20,Muted,1,250);
            for(int J=0;J<3;++J)
                Rect(End-80+J*28,Y-297,24,6,J<K.Rank?Gold:VMChoiceUI::Edge);
        }
        Label(N(K.Money)+TEXT(" salvage"),End,Y-264,22,Gold,1,257);
        Line(Left,Y-224,End,Y-224,VMChoiceUI::Edge,1);
        Choice.Spark(Left+14,Y-224,6,Gold);
        for(int I=0;I<3;++I)
        {
            const FCard& Card=Hand[I];
            const bool On=I==Index;
            const uint32 C=TintOf(Card);
            const float B=Y+VMCacheLayout::Top(I);
            const float D=VMCacheLayout::Height,L=VMCacheLayout::Width;
            Choice.Frame(Left,B,L,D,C,On,true);
            const float Center=Left+65,A=Left+133;
            Choice.Sun(Center,B+71,46,C,On);
            Diamond(Center,B+71,38,C);
            Glyph(Card,Center,B+71,.82f);
            const bool Equipment=Card.Roll.Level>0;
            const float Badge=Left+L-55;
            if(!PadInput) Choice.Cap(N(I+1),Badge,B+14,34,C,On);
            else if(On) Choice.Spark(Badge+15,B+28,10,Paper);
            Label(KindOf(Card),A,B+11,17,C,0,Equipment?202:447);
            if(Equipment)
            {
                const bool Charged=I==ChargedSlot;
                const bool Boosted=I==VMReward::BonusSlot(R,Hand);
                if(Charged || Boosted)
                {
                    const FString Quality=Boosted?(R.Danger()==2?TEXT("ELITE"):TEXT("ENHANCED")):TEXT("");
                    Label(Charged?Quality+(Boosted?TEXT(" + OVERLOAD"):TEXT("OVERLOAD  +2")):Quality,
                        Badge-108,B+11,17,Charged?VMJunctionPanel::Storm:Gold,1,148);
                }
                Choice.Tile(Badge-96,B+9,79,25,Charged?VMJunctionPanel::Storm:C,5,.18f);
                Label(FString::Printf(TEXT("LV %d"),Card.Roll.Level),Badge-56,B+10,17,Charged?VMJunctionPanel::Storm:C,.5f,69);
            }
            Label(VMReward::Name(Card,K),A,B+32,31,Paper,0,454);
            if(Equipment)
            {
                auto Affix=[&](int Code,float At,float Span)
                {
                    Choice.Tile(At,B+73,Span,26,VMChoiceUI::Deep,4,.84f);
                    Label(VMComparePanel::Affix(Code),At+Span*.5f,B+74,17,Paper,.5f,Span-14);
                };
                Affix(Card.Roll.First,A,147);
                Affix(Card.Roll.Second,A+155,147);
                const bool Gun=Card.Kind==EKind::Gun,Blade=Card.Kind==EKind::Melee;
                const auto TraitColor=Gun?VMWeaponTrait::Info(Card.Id).Color:
                    Blade?VMBlade::Info(Card.Id).Color:VMCore::Info(Card.Id).Color;
                const FString Name=Gun?FString(VMWeaponTrait::Info(Card.Id).Name):
                    Blade?FString(VMBlade::Info(Card.Id).Name):VMCorePanel::CoreName(VMCore::Info(Card.Id));
                const FString Effect=Gun?VMWeaponTrait::Info(Card.Id).Rule:
                    Blade?VMBlade::Info(Card.Id).Effect:VMCore::Info(Card.Id).Effect;
                Label(Name,Left+L-22,B+75,17,TraitColor,1,179);
                Label(Effect,A,B+106,18,On?Paper:Muted,0,492);
            }
            else if(Card.Kind==EKind::Surge)
            {
                const auto& Surge=VMSurge::Info(Card.Id);
                Label(Surge.Trigger,A,B+74,18,C,0,491);
                Label(Surge.Effect,A,B+104,19,On?Paper:Muted,0,491);
            }
            else if(const auto* Power=Evolution(Card))
                VMEvolutionPanel::Effect(Power->Effect,A,B+74,490,20,On?Paper:Muted,Label);
            else if(Card.Kind==EKind::Path)
            {
                Label(VMReward::Detail(Card,K),A,B+74,19,Paper,0,491);
                Label(TEXT("After your active    ")+VMFollow::Step(*P,2*K.Op+Card.Id),A,B+104,18,C,0,491);
            }
            else if(Card.Kind==EKind::Artifact)
            {
                Label(Artifacts[Card.Id].Benefit,A,B+74,19,Paper,0,491);
                Label(FString(TEXT("Awaken to gain "))+VMAwaken::Info(Card.Id).Name,A,B+104,18,C,0,491);
            }
            else Label(VMReward::Detail(Card,K),A,B+83,22,On?C:Paper,0,491);
        }

        const float A=X+VMCacheLayout::PreviewX,B=Y+VMCacheLayout::PreviewY;
        for(int D:{-1,1}) for(int E:{-1,1})
        {
            const float BX=A+311*D,BY=B+126*E;
            Line(BX,BY,BX-36*D,BY,Accent,3);
            Line(BX,BY,BX,BY-23*E,Accent,3);
        }
        if(Pick.Kind==EKind::Surge && VMSurge::Owned(K,VMSurge::Partner(Pick.Id)))
            VMPairPanel::Preview(Pick.Id/2,A,B,Line,Label,Diamond);
        else if(Symbol)
        {
            Choice.Sun(A,B,96,Accent,true);
            for(int Side:{-1,1})
            {
                Line(A+Side*135,B,A+Side*242,B,VMChoiceUI::Edge,1);
                Choice.Spark(A+Side*159,B,9,Accent);
                Choice.Spark(A+Side*225,B,5,Muted);
            }
            Diamond(A,B,78,Accent);
            Glyph(Pick,A,B,2.08f);
        }

        const float Info=Y+68,Pad=Right+22;
        const auto TitleLine=[&](const FString& Text){
            Label(Text,Pad,Info+14,21,Accent,0,579);
            Line(Pad,Info+49,End-22,Info+49,VMChoiceUI::Edge,1);
        };
        auto InfoLine=[&](int Row,const FString& Text,uint32 ColorCode=Paper){
            Label(Text,Pad,Info+60+Row*41,20,ColorCode,0,579);
        };
        FVMKit After=K;
        VMReward::Apply(Pick,After);
        if(!Symbol && Pick.Kind!=EKind::Path)
        {
            const VMLinkPanel::FChange Links(K,After);
            if(Links.Visible())
            {
                const bool Reactions=VMReactionPanel::ReadyMask(K)!=VMReactionPanel::ReadyMask(After);
                Links.Draw(*P,A-296,B+(Reactions?51:87),592,32,Rect,Line,Label);
            }
            VMReactionPanel::Compare(K,After,A,B+87,Rect,Label);
            VMComparePanel::Compare(K,Pick,Right,Info,End-Right,Bottom-Info,UI,Rect,Line,Label);
            if(Pick.Kind==EKind::Gun)
            {
                const auto& Trait=VMWeaponTrait::Info(Pick.Id);
                const bool Found=K.GunRoll.Level>0;
                const FString Change=!Found?FString(TEXT("Gain the ")) + Trait.Name + TEXT(" trait."):
                    K.Gun==Pick.Id?FString(TEXT("Keep the ")) + Trait.Name + TEXT(" trait."):
                    FString::Printf(TEXT("%s replaces %s."),Trait.Name,VMWeaponTrait::Info(K.Gun).Name);
                Label(Change,Pad,Bottom+9,18,Trait.Color,0,579);
            }
            else if(Pick.Kind==EKind::Melee)
                Label(VMBladePanel::Rule,Pad,Bottom+9,18,VMBlade::Info(Pick.Id).Color,0,578);
            else
            {
                Choice.Tile(Right+13,Top+10,End-Right-26,32,VMChoiceUI::Deep,5,.93f);
                Label(VMReward::PowerDescription(Pick.Id),A,Top+15,18,Paper,.5f,567);
                Label(TEXT("Shoot the newest core within 6 s. Swapping keeps your cooldown."),Pad,Bottom+9,18,
                    VMCore::Info(Pick.Id).Color,0,578);
            }
        }
        else
        {
            Choice.Tile(Right,Info,End-Right,Bottom-Info,VMChoiceUI::Panel,12);
            Rect(Right,Info,End-Right-12,3,Accent);
        }
        if(Evolution(Pick))
        {
            VMEvolutionPanel::Preview(K,Pick.Id,Pick.Mod,Pick.Tier,Right,Top,Choice,Diamond);
            VMEvolutionPanel::Reward(*P,Pick.Id,Pick.Tier,Right,Info,Choice);
            Label(VMEvolution::Choice(K)?TEXT("Upgrade your follow-up and passive to their final rank."):
                TEXT("Choose one evolution. It adds to your follow-up for this run."),
                Pad,Bottom+9,17,Muted,0,578);
        }
        else if(Pick.Kind==EKind::Path)
        {
            Choice.Tile(A+8,B+82,233,32,Ink,6,.93f);
            Label(FString::Printf(TEXT("RANK %d BRACER"),Pick.Tier),A+124,B+87,17,Accent,.5f,212);
            VMFollowPanel::Reward(*P,Pick.Id,Pick.Tier,Right,Info,Rect,Label);
            if(Pick.Tier<3)
                Label(TEXT("Next rank grants ")+VMEvolutionPanel::Passive(K,Pick.Id,Pick.Tier+1),Pad,Bottom+9,17,Muted,0,578);
        }
        else if(Pick.Kind==EKind::Surge)
        {
            const auto& Surge=VMSurge::Info(Pick.Id);
            const auto& Link=VMSurge::Info(VMSurge::Partner(Pick.Id));
            const bool Linked=VMSurge::Evolved(After,Pick.Id);
            if(Pick.Mod>0) TitleLine(FString::Printf(TEXT("Replace %s and keep your other two surges."),VMSurge::Info(Pick.Mod-1).Name));
            else TitleLine(FString::Printf(TEXT("Surge %d of 3 stays with you between planets."),FMath::CountBits(uint64(After.Surges))));
            InfoLine(0,FString::Printf(TEXT("%s   %s"),Linked?TEXT("EVOLVES NOW WITH"):TEXT("EVOLVES WITH"),Link.Name),Linked?Gold:Link.Color);
            for(int J=0;J<2;++J)
            {
                const auto& Gift=J?Link:Surge;
                const float Row=Info+99+J*40;
                Label(Gift.Name,Pad,Row,19,Gift.Color,0,156);
                Label(Gift.Evolution,Pad+167,Row,19,Linked?Mint:Paper,0,410);
            }
        }
        else if(Pick.Kind==EKind::Upgrade)
        {
            TitleLine(TEXT("This upgrade lasts for the rest of the run."));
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
            for(int Side:{-1,1})
            {
                const float CX=A+Side*149;
                Label(Side<0?TEXT("CURRENT"):TEXT("UPGRADED"),CX,Info+64,16,Side<0?Muted:Mint,.5f,235);
                Label(Benefit(Side<0?K:After),CX,Info+93,24,Side<0?Paper:Mint,.5f,252);
                Line(A-8,Info+99+Side*10,A+4,Info+99,Mint,3);
            }
            Label(TEXT("Keep your weapon and ordnance."),A,Info+147,18,Muted,.5f,566);
        }
        else if(Pick.Kind==EKind::Artifact)
        {
            const auto& Extra=VMAwaken::Info(Pick.Id);
            Label(FString(TEXT("Awakened power    "))+Extra.Name,Pad,Info+14,21,Accent,0,403);
            Label(VMAwakenPanel::Cooldown(Pick.Id),End-22,Info+17,17,Muted,1,161);
            Line(Pad,Info+49,End-22,Info+49,VMChoiceUI::Edge,1);
            InfoLine(0,Extra.Trigger);
            InfoLine(1,Extra.Effect);
            Choice.Key(P->Button(PackKey),TEXT("Open your bag at a gate to awaken one relic for free."),Pad,Info+141,61,572);
            Label(TEXT("Every relic you collect keeps its passive effect."),Pad,Bottom+9,18,Muted,0,579);
        }
        Line(Left,Y+305,End,Y+305,VMChoiceUI::Edge,1);
        Choice.Key(PadInput?TEXT("D-pad"):TEXT("W  S"),TEXT("Browse"),Left,Y+327,72,198);
        Choice.Key(PadInput?TEXT("A"):TEXT("ENTER"),TEXT("Claim"),Left+198,Y+327,PadInput?36:80,177);
        Choice.Key(PadInput?TEXT("B"):TEXT("RMB"),TEXT("Back"),Left+380,Y+327,PadInput?36:62,150);
        if(!PadInput)
        {
            Choice.Key(TEXT("1  2  3"),TEXT("Quick claim"),Left+548,Y+327,85,261);
            if(!TwoHands) Label(TEXT("Click any reward to claim it."),End,Y+330,19,Muted,1,426);
        }
        if(TwoHands)
        {
            Choice.Key(PadInput?TEXT("LB   RB"):TEXT("TAB"),TEXT("Switch rewards"),End-273,Y+327,95,273);
        }
        return;
    }
    else
    {
        const int Page=P->Screen, Rows=P->Count();
        const int Section=P->Panel;
        const bool EchoArchive=Page==Archive && Section==6;
        const bool ModArchive=Page==Archive && Section==7;
        const bool ModShop=Page==Shop && Section==2;
        const bool RedlineShop=Page==Shop && Section==VMRedlineShop::Panel;
        const bool ReactionPack=Page==Backpack && Section==VMBuild::Tabs(K);
        const bool RelicPack=Page==Backpack && !Section;
        const bool EchoPack=Page==Backpack && Section==P->PageTabs()-1;
        const int Start=P->First;
        const bool Splash=Page==Title;
        const bool Departing=Page==VM::Departure;
        const bool Replacing=Page==VM::Restart;
        if(Departing && (!Ship || R.World<0 || R.World>=6)) return;
        const auto ShipVote=Departing?VMGate::View(*P):VMGate::FView{};
        const bool ShipReady=ShipVote.Choice>=0;
        const int Selected=FMath::Clamp(ShipReady?ShipVote.Choice:P->Selected,0,FMath::Max(0,Rows-1));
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

        // Keep the live operator, item stand and world visible on the right.
        const bool ViewingPilot=Page==Roster || Page==Bench || (Page==Archive && (Section==0 || Section==4));
        const bool Overview=Page==Bench && Section==VMArmory::Overview;
        const bool AbilityPage=Page==Bench && (Section==VMArmory::Active || Section==VMArmory::Passive);
        const bool HiddenPilot=Page==Roster && Section==0 && Selected>=2 && VMArchive::Hidden(R,0,Selected-2);
        Rect(0,0,W,H,0x09081D,Splash?.08f:ViewingPilot?.15f:.45f);
        UI.Plate(0,0,Splash?521:694,H,0x211D38,Contrast?0:VMUI::Deep,0);
        if(Splash)
        {
            for(int I=0;I<76;++I)
                Rect(521+4*I,0,4.25f,H,VMUI::Deep,1.f-FMath::SmoothStep(0.f,75.f,float(I)));
            UI.Sky(505,H,true,Line);
            Label(RedlineTour?TEXT("REDLINE PRACTICE"):LinkTour?TEXT("ELEMENTAL LINKS"):MasteryTour?TEXT("MASTERY PRACTICE"):RelicTour?TEXT("RELIC PRACTICE"):BladeRange?TEXT("BLADE RANGE"):CoreRange?TEXT("ORDNANCE RANGE"):
                TEXT("S O L A R    E X P E D I T I O N"),183,49,17,Gold,0,445);
            Label(TEXT("VOIDMARCH"),173,73,85,Paper,0,470);
            Line(180,169,555,169,Ice,2,.85f);
            Line(571,169,638,169,Ice,1,.54f);
            UI.Gem(563,169,5,Gold,true);
        }
        else
        {
            UI.Sky(688,H,false,Line);
            Rect(687,0,7,H,VMUI::Deep,.77f);
            Line(692,0,692,H,VMUI::Edge,2);
            Line(691,23,691,121,Gold,3);
            UI.Gem(691,132,6,Gold);
            Mark(66,50,.74f);
            Label(TEXT("V O I D M A R C H"),98,41,16,Ice);
            auto Resource=[&](float Right,float Width,const FString& Name,int Amount,uint32 Tone)
            {
                UI.Plate(Right-Width,32,Width,35,0x32314B,0x202139,7);
                UI.Gem(Right-Width+16,49,6,Tone,Name==TEXT("POINTS"));
                Label(Name,Right-Width+30,41,15,Muted,0,Width*.46f);
                Label(N(Amount),Right-11,37,20,Tone,1,Width*.36f);
            };
            if(Page==Archive || Page==Roster || Page==Bench)
            {
                Resource(480,133,TEXT("LEVEL"),R.Level(),Ice);
                Resource(643,154,TEXT("POINTS"),R.Points,Gold);
            }
            else if(Page==Backpack)
            {
                Resource(464,150,TEXT("INSIGHT"),K.Insights,Ice);
                Resource(643,170,TEXT("SALVAGE"),K.Money,Gold);
            }
            else if(Page==Shop) Resource(643,170,TEXT("SALVAGE"),K.Money,Gold);
            else if(ShipVote.Total>1)
            {
                Label(FString::Printf(TEXT("%d of %d ready"),ShipVote.Ready,ShipVote.Total),537,41,17,Paper,1,158);
                for(int I=0;I<ShipVote.Total;++I)
                    if(I<ShipVote.Ready) UI.Gem(558+25*I,50,8,Mint);
                    else Diamond(558+25*I,50,6,Muted);
            }
            else if(Page==Launch || Page==Pause || Departing || Replacing)
            {
                Label(TEXT("SQUAD"),537,41,16,Muted,1);
                for(int I=0,NM=S->Team().Num();I<4;++I)
                    if(I<NM) UI.Gem(558+25*I,50,8,Mint);
                    else Diamond(558+25*I,50,6,VMUI::Edge);
            }
            if(Departing) Label(FString::Printf(TEXT("%s secured"),R.PlaceName()),46,80,51,Paper,0,597);
            else if(Replacing) Label(TEXT("Replace checkpoint?"),46,80,51,Paper,0,597);
            else if(Page>=0 && Page<int(UE_ARRAY_COUNT(Titles))) Label(Titles[Page],46,75,53,Paper,0,595);
        }
        VMRejoin::FReview Review;
        const bool HostReview=P->HasAuthority() && (Page==ReviewCrew || (Page==Launch && Selected==6));
        if(HostReview) Review=VMRejoin::Review(*S);
        const bool Changed=Page==ReviewCrew && (!Review.Problem.IsEmpty() || Review.Slots!=P->ReviewedSlots);
        FString Hint;
        if(Page==ReviewCrew) Hint=Changed?TEXT("Squad changed. Return to Mission launch."):
            FString::Printf(TEXT("%d of %d saved profiles are here, including the host."),Review.Slots.Num(),R.SavedCount);
        if(Page==Launch) Hint=RedlineTour?TEXT("Choose a module to try with a preset loadout."):
            LinkTour?TEXT("Pick a matching weapon and ordnance pair to practice."):MasteryTour?TEXT("Choose a rank 1 mastery to try in the next fight."):RelicTour?TEXT("The first relic in each pair starts awakened."):
            BossTour?TEXT("Solo boss practice. The game rolls one opponent at this stop."):HuntTour?TEXT("Crown hunts    /    Choose an elite to fight"):ClassTour?TEXT("Try a base move or a fully evolved follow-up."):ReactionTour?TEXT("Reaction practice    /    Try each loadout in room 2"):ComboTour?TEXT("Surge practice    /    Start at room 5    /    No campaign saves"):Tour?TEXT("Planet tour    /    Start at room 2    /    No campaign saves"):
            P->HasAuthority()?TEXT("Your route is rolled at launch. Inspect each stop below."):TEXT("The host launches the expedition. Preview your route.");
        if(Replacing) Hint=TEXT("Starting over ends the suspended expedition.");
        if(Departing)
        {
            if(ShipReady) Hint=CanPush?TEXT("Unready to change your vote. Closing keeps it."):
                TEXT("You're ready to extract. You can close this menu.");
            else if(ShipVote.Total>1) Hint=CanPush?TEXT("Vote to extract or push deeper. Ties favor extraction."):
                TEXT("Ready up to return to base with your squad.");
            else Hint=Tour?TEXT("Practice complete. Return to base."):CanPush?
                TEXT("Extract for points or carry your build to the next world."):TEXT("Extract to complete the expedition.");
        }
        if(Page==Pause) Hint=BladeRange?TEXT("Blade range paused"):CoreRange?TEXT("Ordnance range paused"):
            VMRange::Enabled(*S)?TEXT("Weapon range paused"):S->Team().Num()>1?TEXT("Squad session    /    Combat continues"):BaseNow?TEXT("Orbital base"):TEXT("Expedition paused");
        if(Page==Records) Hint=FString::Printf(TEXT("%d XP     /     %d %s     /     %d %s"),R.XP,
            R.Points,R.Points==1?TEXT("point"):TEXT("points"),R.Victories,R.Victories==1?TEXT("extraction"):TEXT("extractions"));
        if(RelicPack) VMAwakenPanel::Header(K,R.Stage==Gate,UI,Line,Label);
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
                    Page==Shop?(I==VMRedlineShop::Panel?TEXT("Redline"):I==2?TEXT("Free conversions"):I?TEXT("Rotating stock"):
                        Tabs>3?TEXT("Upgrades"):TEXT("Upgrades & services")):
                    Page==Archive?Books[I]:Page==Backpack?(!I?TEXT("Relics"):I==Tabs-1?TEXT("Echoes"):I==Tabs-2?TEXT("Reactions"):VMBuild::Tab(K,I)):Panels[I];
                const float L=48+Span*I;
                const bool ActiveTab=Section==I;
                UI.Plate(L,149,Span-3,37,ActiveTab?Gold:0x252841,ActiveTab?0xFFDA87:0x1A1C32,6);
                if(ActiveTab) UI.Gem(L+Span*.5f-2,186,5,Gold);
                Label(Name,L+Span*.5f-1.5f,156,18,ActiveTab?VMUI::Deep:Contrast?Paper:Muted,.5f,Span-11);
            }
        }
        else if(!Hint.IsEmpty()) Label(Hint,49,154,20,Muted,0,595);

        if(Overview)
        {
            Label(FString(Op.Name).ToUpper(),49,153,22,Paper,0,190);
            Label(Cards[K.Op].Species,249,157,17,Muted,0,124);
            UI.Plate(394,151,105,31,0x19393D,0x222E42,6);
            UI.Plate(507,151,136,31,0x243451,0x2F2649,6);
            Label(FString::Printf(TEXT("%.0f HP"),Op.HP),446,156,17,Mint,.5f,94);
            Label(FString::Printf(TEXT("%.0f%% speed"),Op.Speed*100),575,156,17,Ice,.5f,117);
            Line(48,189,643,189,Muted,1,.32f);
        }
        else if(Page==Bench)
        {
            UI.Plate(48,149,163,37,0x2D394C,0x1A293C,8);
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
            Label(FString::Printf(TEXT("%d of 4 players"),Crew.Num()),643,44,17,Muted,1);
            Label(BaseNow?TEXT("Orbital base"):Online?TEXT("Combat continues while you inspect the squad"):
                TEXT("Expedition paused"),49,154,20,Online && !BaseNow?Gold:Muted,0,595);
            for(int I=0;I<Crew.Num();++I)
            {
                const auto& Member=*Crew[I];
                const auto& Load=Member.Kit;
                const auto Tint=VMSpecies::Palette[Load.Op].Glow;
                const float Top=209+I*52;
                const bool On=I==Pick;
                UI.Row(48,Top,595,46,On,Tint,Line);
                Label(Seat(Member),77,Top+13,17,Tint,.5);
                Label(Ops[Load.Op].Name,111,Top+10,22,On?Paper:0xC9D9E5,0,130);
                if(Crew[I]==P) Label(TEXT("YOU"),252,Top+13,16,Ice,0,43);
                Label(Load.Arm().Name,307,Top+12,18,On?Paper:Muted,0,172);
                if(Load.HP>0)
                {
                    const float Ratio=Load.HP/Load.MaxHP();
                    Label(FString::Printf(TEXT("%d of %.0f HP"),FMath::CeilToInt(Load.HP),Load.MaxHP()),
                        624,Top+6,16,Paper,1,132);
                    Bar(496,Top+32,128,Ratio,Ratio<.3f?Red:Mint,4);
                    if(Load.Barrier>0) Bar(496,Top+27,128,Load.Barrier/Load.ShieldLimit(),Ice,3);
                }
                else Label(TEXT("Downed"),624,Top+11,19,Red,1,128);
            }

            // Leave the squad rows at the shared 52-pixel click targets.
            // Use the remaining space for the selected player's upgrades.
            const float Up=223+52*Crew.Num();
            Label(Seat(Pilot)+TEXT("    UPGRADES"),49,Up,17,Glow,0,148);
            if(Kit.Redline)
            {
                const uint32 Tone=Kit.Overclocked()?VMRedline::Color(Kit.Redline):Muted;
                UI.Plate(207,Up-3,288,27,0x242945,VMUI::Slate,5);
                UI.Gem(222,Up+10,6,Tone);
                Label(VMRedline::Name(Kit.Redline),237,Up,17,Tone,0,147);
                Label(Kit.Overclocked()?TEXT("25 shield cap"):TEXT("Disabled"),485,Up,16,Paper,1,100);
            }
            UI.Plate(504,Up-3,139,27,0x242945,VMUI::Slate,5);
            Label(FString::Printf(TEXT("+%d max HP"),Kit.Vitality),632,Up,17,Kit.Vitality?Mint:Muted,1,117);
            constexpr const TCHAR* Stats[]={TEXT("Damage"),TEXT("Fire rate"),TEXT("Magazine"),
                TEXT("Handling"),TEXT("Reload speed"),TEXT("Payload")};
            static_assert(UE_ARRAY_COUNT(Stats)==UE_ARRAY_COUNT(View.Bonus));
            for(int I=0;I<int(UE_ARRAY_COUNT(Stats));++I)
            {
                const float L=48+I%3*201,T=Up+35+I/3*46;
                UI.Plate(L,T,193,40,0x242945,VMUI::Slate,6);
                Label(Stats[I],L+11,T+9,17,Muted,0,107);
                Label(FString::Printf(TEXT("+%d%%"),View.Bonus[I]),L+182,T+8,18,View.Bonus[I]?Mint:Muted,1,60);
            }
            Label(View.Path,49,Up+129,21,Kit.Path<0?Muted:Gold,0,312);
            Label(TEXT("AUGMENT"),376,Up+133,16,Muted,0,86);
            Label(View.Augment,643,Up+130,19,Paper,1,175);
            Label(View.PathEffect,49,Up+158,18,Paper,0,590);
            if(View.Evolution)
            {
                const auto& Skill=*View.Evolution;
                Rect(49,Up+185,594,50,Skill.Color,.11f);
                VMEvolutionPanel::Emblem(Skill,74,Up+210,.71f,Line);
                Label(Skill.Name,104,Up+185,19,Skill.Color,0,535);
                Label(Skill.Effect,104,Up+210,17,Paper,0,530);
            }
            else if(Kit.Rank>0 && Kit.Rank<3)
                Label(TEXT("Choose a follow-up evolution at the next boss cache."),49,Up+199,18,Muted,0,590);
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
            if(P->MessageTime>0 && (BaseNow || &Pilot!=P || Crew.Num()<3)) Label(P->Notice,49,686,17,Gold,0,590);
            Line(48,H-93,644,H-93,Muted,1,.30f);
            UI.Key(49,H-69,260,PadInput?TEXT("D-pad"):TEXT("W  S"),TEXT("Inspect player"),Rect,Label);
            UI.Key(447,H-69,196,PadInput?TEXT("B"):TEXT("Esc  RMB"),TEXT("Back"),Rect,Label);

            const float L=(W+694-650)*.5f,T=(H-746)*.5f;
            UI.Panel(L,T,650,746,Glow,Line);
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
                UI.Plate(L+16,Top,618,79,VMUI::Slate,VMUI::Deep,7);
                UI.Gem(L+51,Top+41,33,VMUI::Deep);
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
                    Label(FString::Printf(TEXT("%d of %d"),Kit.Ammo,Kit.MaxAmmo()),L+617,Top+14,17,Muted,1,99);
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
            const int Awakened=VMAwaken::Active(Kit);
            if(Awakened>=0)
            {
                const auto& Item=Artifacts[Awakened];
                VMAwakenPanel::Glyph(Awakened,L+122,T+620,.87f,Item.Color,Line);
                Label(FString::Printf(TEXT("Awakened    %s"),Item.Name),L+139,T+609,18,Item.Color,0,339);
            }
            Label(FString::Printf(TEXT("%d of %d"),VMRelic::Active(Kit),VMRelic::Count),L+626,T+610,17,Muted,1);
            int Shown=0;
            for(int I=0;I<VMRelic::Count;++I) if(Kit.Has(I))
            {
                const float Left=L+30+(Shown%4)*152,Top=T+641+(Shown/4)*32;
                if(I==Awakened) UI.Gem(Left,Top+11,9,Gold,true);
                else Diamond(Left,Top+11,5,Artifacts[I].Color);
                Label(Artifacts[I].Name,Left+16,Top,18,I==Awakened?Artifacts[I].Color:Paper,0,124);
                ++Shown;
            }
            if(!Shown) Label(TEXT("No relics equipped"),L+24,T+641,19,Muted);
            return;
        }
        FString Caption,Heading,Line1,Line2,Line3,Status;
        TOptional<VMReward::FCard> StockGear;
        TOptional<VMFabricator::FChange> Service;
        uint32 Accent=Ice;
        UGameUserSettings* UserSettings=Page==Settings?UGameUserSettings::GetGameUserSettings():nullptr;
        // Resolve the selected item's detail even if the wheel has panned
        // that row out of the viewport. Only visible rows have hit targets.
        const int End=FMath::Min(Start+9,Rows);
        const bool Detached=Selected<Start || Selected>=End;
        for(int Row=Start;!RedlineShop && Row<End+int(Detached);++Row)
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
                if(On)
                {
                    Accent=Tint;
                    Caption=FString(VMArmory::Slots[Part]).ToUpper()+(Equipped?TEXT("    /    EQUIPPED"):TEXT("    /    PREVIEW"));
                    Heading=Main;
                    if(IsSkill)
                    {
                        Line1=Effect;
                        Line2=IsPassive?TEXT("Always active"):FString::Printf(TEXT("%s    /    19s cooldown"),*P->Button(SkillKey));
                        if(AbilityPage)
                        {
                            FString Partner;
                            if(IsPassive) Partner=K.Alt?VMTactics::Name(K.Op):Op.Skill;
                            else
                            {
                                const FString Trait=K.Trait?VMTraits::Description(K.Op):Traits[K.Op];
                                if(!Trait.Split(TEXT("/"),&Partner,nullptr)) Partner=Trait;
                            }
                            Line3=FString(TEXT("Pairs with your "))+ (IsPassive?TEXT("active    "):TEXT("passive    "))+Partner.TrimEnd();
                            if(!Owned) Status=Earned?FString::Printf(TEXT("Unlock for %d points"),Cost):
                                FString(TEXT("Track the challenge under Squad in the pause menu."));
                            else if(!Equipped) Status=TEXT("Select to equip this ability.");
                        }
                        else Line3=TEXT("Select this slot to compare abilities.");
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
                    UI.Row(48,Top,595,83,On,Tint,Line,true);
                    UI.Plate(65,Top+13,57,57,0x101324,0x191930,10);
                    UI.Arc(93,Top+41,24,-1.67f,4.73f,Tint,1,.51f,Line);
                    SlotMark(Part,93,Top+42,Tint);
                    Label(FString(VMArmory::Slots[Part]).ToUpper(),142,Top+12,16,Tint,0,220);
                    Label(Main,141,Top+33,27,On?Paper:0xDCE7F1,0,374);
                    const int UnlockedCount=IsSkill?1+int(VMArmory::Available(R,K,Part,1)):VMArmory::Count(R,K,Part);
                    UI.Plate(457,Top+25,135,33,VMUI::Deep,0x20223B,7);
                    Label(FString::Printf(TEXT("%d available"),UnlockedCount),524,Top+31,17,On?Gold:Muted,.5f,116);
                    Line(609,Top+34,616,Top+41,On?Ice:Muted,2);
                    Line(616,Top+41,609,Top+48,On?Ice:Muted,2);
                    continue;
                }
                if(AbilityPage)
                {
                    const uint32 Tone=Owned?(Equipped?Mint:Tint):Gold;
                    UI.Row(48,Top,595,130,On,Tone,Line,true);
                    Line(70,Top+85,619,Top+85,Tone,1,.23f);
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
                    else Detail=K.EchoTrial>=0?TEXT("Trial accepted"):TEXT("Choose a trial at the exit");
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
                    if(Entry.Known && Entry.Relic)
                    {
                        const auto& Power=VMAwaken::Info(Entry.Id);
                        Caption=FString(TEXT("RELIC      AWAKENED POWER    "))+Power.Name;
                        Line2=Power.Trigger;
                        Line3=Power.Effect;
                        Status=TEXT("Awaken one relic in your bag at a gate. All passives stay.");
                    }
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
                Detail=I?TEXT("Roll a new route"):TEXT("Keep checkpoint");
                Tint=I?Red:Mint;
            }
            if(Departing)
            {
                const bool Push=I==1 && CanPush;
                Main=Push?TEXT("Push deeper"):TEXT("Extract");
                if(ShipVote.Total>1) MainSpace=152;
                Detail=Push?FString(R.StopName(R.World+1)):Tour?FString(TEXT("Return to base")):
                    FString::Printf(TEXT("Bank +%d points"),R.Payout());
                Tint=Push?Gold:Mint;
                if(On)
                {
                    Accent=Tint;
                    Caption=Push?TEXT("NEXT DESTINATION"):TEXT("RETURN TO BASE");
                    Heading=Push?R.StopName(R.World+1):TEXT("Orbital base");
                    if(Push)
                    {
                        auto Next=R;
                        ++Next.World;
                        Next.Leg=2;
                        Line1=FString::Printf(TEXT("First objective    %s"),*VMObjective::Title(Next));
                        Line2=R.ShortVisit()?TEXT("Six rooms. Bosses in rooms 3 and 6."):TEXT("Difficulty resets at landing.");
                        Line3=TEXT("Keep your gear, upgrades and salvage.");
                    }
                    else
                    {
                        Line1=Tour?FString(TEXT("Campaign progress unchanged.")):
                            FString::Printf(TEXT("Balance after extraction    %d points"),R.Points+R.Payout());
                        Line2=TEXT("Leave run gear and salvage behind.");
                        Line3=Tour?TEXT("Choose another planet to practice."):TEXT("Your next expedition rolls a new route.");
                    }
                }
            }
            if(Page==Launch)
            {
                if(MasteryTour && I<6)
                {
                    if(!Visible) continue;
                    const uint32 Tone=VMMastery::PracticeColor(I);
                    UI.Row(48,Top,595,46,On,Tone,Line);
                    UI.Gem(79,Top+23,8,Tone,On);
                    Label(VMBuild::MasteryName(I%3+1),104,Top+9,22,Paper,0,301);
                    Label(I<3?TEXT("Class"):TEXT("Arc spool"),623,Top+11,19,Tone,1,175);
                    continue;
                }
                if(RelicTour && I<6)
                {
                    if(!Visible) continue;
                    UI.Row(48,Top,595,46,On,Artifacts[2*I].Color,Line);
                    for(int J=0;J<2;++J)
                    {
                        const int Id=2*I+J;
                        const float Left=80+J*219;
                        const auto& Relic=Artifacts[Id];
                        VMAwakenPanel::Glyph(Id,Left,Top+23,1.13f,Relic.Color,Line);
                        Label(Relic.Name,Left+25,Top+10,22,J?Muted:Paper,0,159);
                    }
                    Label(FString::Printf(TEXT("Stop %02d"),I+1),623,Top+12,18,On?Gold:Muted,1,101);
                    continue;
                }
                if(I==6)
                {
                    Main=TEXT("Continue expedition");
                    Detail=R.SavedWorld>=0 && R.SavedWorld<6 ? FString::Printf(TEXT("%s    Room %d"),R.StopName(R.SavedWorld),R.SavedLeg) : FString(TEXT("Resume checkpoint"));
                    Tint=Mint;
                }
                else
                {
                    Locked=I>R.Furthest;
                    Tint=Tour?Orbits[I]:I==0?Gold:Ice;
                    if(Tour)
                    {
                        Main=Worlds[I];
                        Detail=HuntTour?VMCrown::Info(I).Name:ReactionTour?VMReaction::Name(I):ComboTour?VMPair::Info(VMPair::PracticePair(I)).Name:Terrain[I];
                        if(RedlineTour)
                        {
                            Main=VMRedline::Name(I+1);
                            Detail=Guns[VMRedlineTour::Presets[I].Gun].Name;
                            Tint=VMRedline::Color(I+1);
                        }
                        else if(LinkTour)
                        {
                            Main=VMLink::Name(I);
                            Detail=Elements[I];
                            Tint=Tints[I];
                        }
                        else if(BossTour)
                        {
                            Main=VMTravel::PoolName(I);
                            Detail=FString::Printf(TEXT("Stop %02d"),I+1);
                        }
                        else if(ClassTour)
                        {
                            Main=I<2?VMTalents::Name(K.Op,I):VMEvolution::Info(2*K.Op+I%2,I/2,3).Name;
                            Detail=I<2?FString(TEXT("Base move")):FString(VMTalents::Name(K.Op,I%2))+TEXT("    Rank 3");
                        }
                    }
                    else
                    {
                        Main=I?VMTravel::PoolName(I):FString(TEXT("Start expedition"));
                        Detail=I==0?FString(TEXT("Earth or Luna")):Locked?FString(TEXT("Locked")):
                            FString::Printf(TEXT("Stop %02d    Preview"),I+1);
                    }
                }
                if(On && Tour)
                {
                    Caption=I==6?TEXT("CHECKPOINT"):Tour?TEXT("PLANET TOUR"):Locked?TEXT("LOCKED"):
                        I==0?TEXT("NEW EXPEDITION"):TEXT("ROUTE PREVIEW");
                    Heading=Main;
                    Line1=I==6?FString::Printf(TEXT("Saved squad    /    %d"),FMath::Max(1,R.SavedCount)):
                        Locked && I>0?FString::Printf(TEXT("Defeat the final boss on %s."),Worlds[I-1]):
                        I>0 && !Tour?FString::Printf(TEXT("Push deeper from %s."),Worlds[I-1]):FString(Terrain[I]);
                    Line2=I==6?Detail:FString::Printf(TEXT("%s    /    %s"),Tour?TEXT("Objective"):TEXT("Featured objective"),*VMObjective::Title(I));
                    Line3=I==6?FString(TEXT("The host resumes the saved loadouts.")):Tour?FString::Printf(TEXT("Boss hazard    /    %s"),VMArena::AttackTitle(I)):FString(TEXT("Six rooms. Bosses in rooms 3 and 6."));
                    if(BossTour && I<6)
                    {
                        Caption=TEXT("BOSS PRACTICE");
                        Heading=Main;
                        Line1=TEXT("Fight one boss on Medium without reinforcements.");
                        Line2=TEXT("Shoot the eye or use melee during the windup.");
                        Line3=TEXT("Break the cast for 35% extra damage or dodge the blast.");
                    }
                    else if(HuntTour && I<6)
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
                        Caption=FString::Printf(TEXT("%s    %s"),Op.Name,Worlds[I]).ToUpper();
                        Heading=Main;
                        Line1=VMFollow::Start(*P);
                        Line2=VMFollow::Step(*P,Id)+TEXT(" within 6 seconds");
                        Line3=I<2?VMFollow::Info(Id).Effect:VMEvolution::Info(Id,I/2,3).Effect;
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
                        FString::Printf(TEXT("Spend %d salvage and keep %d"),Cost,K.Money-Cost);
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
                        if(I<7) Service=VMFabricator::Compare(K,I);
                        else Line2=TEXT("Your abilities will be ready immediately.");
                        if(I<5) Line3=FString(TEXT("Equipped    /    "))+K.Arm().Name;
                        if(I==5) Line3=K.Power==7?TEXT("Does not increase Aegis shields."):Powers[K.Power];
                    }
                    else if(O.Trim)
                    {
                        Caption=TEXT("ACTIVE ABILITY    /    RUN UPGRADE");
                        Line1=FString(TEXT("Reduce the cooldown of "))+ (K.Alt?VMTactics::Name(K.Op):Op.Skill);
                        auto Next=K;
                        Next.TacticalTrim=FMath::Min(K.TacticalTrim+O.Trim,FVMKit::MaxTrim);
                        if(!O.Sold) Service=VMFabricator::FChange{TEXT("Cooldown"),FString::Printf(TEXT("%.1fs"),K.TacticalCooldown()),
                            FString::Printf(TEXT("%.1fs"),Next.TacticalCooldown())};
                        Line3=TEXT("Applies from your next cast.");
                    }
                    else
                    {
                        using VMReward::EKind;
                        const auto& C=O.Card;
                        Line1=VMReward::Detail(C,K);
                        if(C.Kind==EKind::Gun || C.Kind==EKind::Grenade || C.Kind==EKind::Spell || C.Kind==EKind::Melee)
                            StockGear=C;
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
                    case VMControls::StickSpeed: Detail=N(FMath::RoundToInt(P->StickRate))+TEXT(" degrees per second"); break;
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
                        Line3=TEXT("Keyboard    ")+P->KeyLabel(Action,false)+TEXT("    /    Controller    ")+P->KeyLabel(Action,true);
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
                        Line2=PadInput?TEXT("Press left or right on the D-pad for 5% steps."):TEXT("Use the arrow keys for 5% steps.");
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
                Main=Action==BindCount?TEXT("Restore defaults"):Action==MeleeKey?TEXT("Melee & parry"):BindLabels[Action];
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
                            Line1=FString(BindLabels[P->Rebinding])+TEXT("   moves to   ")+P->KeyLabel(P->SwapWith,Section==1);
                            Line2=FString(BindLabels[P->SwapWith])+TEXT("   moves to   ")+P->KeyLabel(P->Rebinding,Section==1);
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
                Tint=Choice.Specialize?Gold:Choice.Active?Mint:VMBuild::Tree(K,Section)<0?Gold:Ice;
            }
            if(RelicPack)
            {
                if(Visible) VMAwakenPanel::Row(K,R,I,Top,On,UI,Line,Label);
                continue;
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
            if(Locked && Page!=Backpack && Page!=Launch) Detail=TEXT("Unlock in Archive");
            if(Locked && Page==Launch) Detail=TEXT("Locked");
            if(Equipped) Detail=TEXT("Equipped");
            const uint32 Light=Locked?(On?Paper:Muted):Equipped?Mint:Tint;
            UI.Row(48,Top,595,46,On,Light,Line,Splash);
            if(Splash || Page==Pause)
            {
                constexpr int32 Paused[]={0,2,1,3,5,4};
                UI.Symbol(RangeMenu && I==2?4:Splash?I:Paused[FMath::Min(I,5)],77,Top+23,On?Gold:Muted,Line);
            }
            else if(Page==Launch && I<6 && !Tour)
            {
                if(I>0) Line(77,Top,77,Top+11,Locked?0x416074:Mint,1.5f);
                if(I<5) Line(77,Top+35,77,Top+52,I<R.Furthest?Mint:0x416074,1.5f);
                if(Locked) Diamond(77,Top+23,6,Light);
                else Dot(77,Top+23,5,Light);
                if(On) Diamond(77,Top+23,10,Paper);
            }
            else if(Locked) UI.Symbol(7,77,Top+23,On?Gold:Muted,Line);
            else if(Equipped) UI.Symbol(6,77,Top+23,Mint,Line);
            else if(ReactionPack && VMReactionPanel::Available(K,I))
                Dot(77,Top+23,6,Mint);
            else if(Page==Launch && I<6 && !Locked)
                Dot(77,Top+23,5,Light);
            else Label(FString::Printf(TEXT("%02d"),I-(EchoArchive || (Page==Backpack && Section)?0:Start)+1),77,Top+13,17,On?Light:Muted,.5);
            Label(Main,111,Top+(Splash?7:10),Splash?26:22,On?Paper:Locked?Muted:0xE3E3F3,0,MainSpace);
            if(ShipVote.Total>1)
            {
                Label(Detail,281,Top+13,17,On?Tint:Muted,0,151);
                if(ShipVote.Choice==I)
                {
                    UI.Plate(443,Top+10,98,26,Tint,Tint,5);
                    Label(CanPush?TEXT("YOUR VOTE"):TEXT("READY"),492,Top+13,16,VMUI::Deep,.5f,89);
                }
                if(CanPush)
                {
                    const int VotesHere=ShipVote.Votes[I];
                    Label(FString::Printf(TEXT("%d vote%s"),VotesHere,VotesHere==1?TEXT(""):TEXT("s")),
                        624,Top+13,17,VotesHere?Paper:Muted,1,74);
                }
                continue;
            }
            if(Page==Keys && P->BindAction(I)<BindCount)
            {
                const float Cap=FMath::Clamp(Detail.Len()*9.f+24,46.f,193.f);
                UI.Plate(624-Cap,Top+10,Cap,27,On?Gold:VMUI::Edge,On?Gold:VMUI::Edge,5);
                UI.Plate(624-Cap,Top+8,Cap,26,On?Paper:0x373853,On?0xE6DFCD:0x2B2D49,5);
                Label(Detail,624-.5f*Cap,Top+11,18,On?VMUI::Deep:Paper,.5f,Cap-12);
                continue;
            }
            if(Page==Settings && ((!Section && I>=VMControls::Invert && I<=VMControls::DoubleTap)
                || (Section && I==VMControls::Contrast)))
            {
                const bool Enabled=Detail==TEXT("Toggle") || Detail==TEXT("On");
                const uint32 Cue=Enabled?Mint:Muted;
                UI.Plate(571,Top+11,53,24,Enabled?0x21645B:0x42435D,Enabled?0x19514E:0x32334F,7);
                UI.Gem(Enabled?609:586,Top+23,10,Cue);
                Label(Detail,555,Top+12,19,On?Paper:Cue,1,132);
                continue;
            }
            if(Page==Settings && ((!Section && I<=VMControls::ADSSpeed)
                || (Section && (I==VMControls::FieldOfView || I==VMControls::Motion || I==VMControls::HudSize))))
            {
                // Discrete ticks for settings that cycle. Only volume has a draggable track.
                float Fraction;
                if(!Section) Fraction=I==VMControls::MouseRate?(P->Sens-.035f)/.165f:
                    I==VMControls::StickSpeed?(P->StickRate-90)/270:(P->ADSSens-.4f)/1.2f;
                else Fraction=I==VMControls::FieldOfView?(P->FOV-80)/30:
                    I==VMControls::Motion?P->Shake:(P->HudScale-.85f)/.30f;
                const int Lit=FMath::RoundToInt(10*FMath::Clamp(Fraction,0.f,1.f));
                for(int Nth=0;Nth<10;Nth++)
                    Rect(348+Nth*10,Top+18,7,10,Nth<Lit?(On?Gold:Ice):VMUI::Edge);
                Label(Detail,624,Top+13,17,On?Paper:Muted,1,161);
                continue;
            }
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
        if(RedlineShop)
            DrawRedlineShop(R,K,Selected,W,PadInput,UI,Line,Label);
        else if(ModShop || ModArchive)
            VMConversionPanel::Details(*P,W,H,ModArchive?Selected+1:VMConversion::Option(R,Selected),
                ModArchive,GetWorld()->GetRealTimeSeconds(),Rect,Line,Label,Diamond);
        else if(Page==Shop)
        {
            Label(Section?TEXT("Each pilot can buy each item once."):
                TEXT("Each upgrade raises future prices. Service prices stay fixed."),49,209+Rows*52+8,18,Muted,0,590);
            Label(Section?TEXT("Replaced equipment drops beside you."):
                R.ShortVisit()?(PadInput?TEXT("LB or RB    Browse stock, conversions and Redline modules"):
                    TEXT("TAB    Browse stock, conversions and Redline modules")):
                PadInput?TEXT("LB or RB    Browse stock and free conversions"):TEXT("TAB    Browse stock and free conversions"),
                49,209+Rows*52+36,18,Ice,0,590);
        }
        if(Rows>9)
        {
            Rect(658,209,5,462,Muted,.18);
            const float Step=462.f/Rows;
            UI.Plate(657,209+Step*Start,7,9*Step,Ice,0x619CBB,3);
            Label(FString::Printf(TEXT("%d to %d of %d"),Start+1,End,Rows),643,681,17,Muted,1);
            if(Detached) Label(Selected<Start?TEXT("Selection above"):TEXT("Selection below"),49,681,17,Ice);
            else if(RelicPack)
                Label(VMRelic::Complete(K)?FString(TEXT("All relics collected. Crates now offer Vital shards.")):
                    FString::Printf(TEXT("%d of %d relics collected this run"),VMRelic::Active(K),VMRelic::Count),
                    49,681,17,Ice,0,406);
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
                Label(FString::Printf(TEXT("On %s, extract for +%d or lose %d on a wipe."),
                    R.StopName(R.World+1),Bonus+R.NextBonus(),Loss),51,428,19,Paper,0,590);
                Label(FString::Printf(TEXT("Next push adds %d%% enemy HP and raises spawn rate by %d%%."),
                    (R.Pushes+1)*FVMRun::PushHealthPercent,(R.Pushes+1)*FVMRun::PushPacePercent),51,466,19,Pushing?Gold:Muted,0,590);
            }
            else
            {
                Label(TEXT("End of the route. Extract to collect your entire bonus."),51,428,19,Paper,0,590);
            }
            if(R.ClearedHere)
            {
                FString Secured=FString::Printf(TEXT("First clear    +%d points banked"),FVMRun::FirstClearPoints);
                if(R.World>=2 && R.World<5) Secured+=FString::Printf(TEXT("    Stop %d open"),R.World+2);
                Label(Secured,51,506,18,Mint,0,590);
            }
        }
        if(ShipVote.Total>1)
        {
            const float L=W-477,T=H-512;
            const bool Running=ShipVote.Seconds>0;
            const bool Tie=CanPush && ShipVote.Ready && ShipVote.Votes[0]==ShipVote.Votes[1];
            const uint32 Tone=Running?(ShipVote.Seconds<=3?Red:Gold):Ice;
            UI.Panel(L,T,428,169,Tone,Line);
            Label(TEXT("SQUAD DEPARTURE"),L+23,T+17,16,Tone,0,185);
            if(CanPush && ShipVote.Leader>=0)
                Label(ShipVote.Leader==1?TEXT("PUSH LEADS"):Tie?TEXT("EXTRACT WINS TIE"):TEXT("EXTRACT LEADS"),
                    L+405,T+17,16,ShipVote.Leader==1?Gold:Mint,1,182);
            const FString Countdown=Running?FString::Printf(TEXT("Leaving in %d s"),ShipVote.Seconds):
                FString::Printf(TEXT("Timer starts at %d ready"),ShipVote.Needed);
            Label(Countdown,L+22,T+43,29,Paper,0,380);
            Rect(L+23,T+88,382,4,VMUI::Edge);
            if(Running) Rect(L+23,T+88,382.f*ShipVote.Seconds/VMGate::Duration,4,Tone);
            Label(TEXT("Leave immediately when everyone is ready."),L+23,T+103,18,Paper,0,382);
            Label(ShipReady?TEXT("Unready to withdraw your vote."):CanPush?
                TEXT("Ready up to cast your vote."):TEXT("Ready up to join the extraction."),L+23,T+132,18,Muted,0,382);
        }
        if(Replacing && HasCheckpoint)
        {
            Label(TEXT("SUSPENDED EXPEDITION"),51,348,17,Ice);
            Label(FString::Printf(TEXT("%s    Room %d    Squad of %d"),R.StopName(R.SavedWorld),R.SavedLeg,
                FMath::Max(1,R.SavedCount)),51,382,26,Paper,0,590);
            Label(TEXT("The squad loses its current gear, upgrades and salvage."),51,437,20,Gold,0,590);
            if(R.Stake>0)
                Label(FString::Printf(TEXT("Ship bonus    /    Keep %d points    /    Lose %d"),R.Stake/2,(R.Stake+1)/2),51,476,20,Gold,0,590);
            Label(TEXT("Banked points and unlocked worlds stay yours."),51,514,19,Mint,0,590);
        }
        if(Splash && MasteryTour)
        {
            Label(TEXT("TRY A MASTERY"),49,486,17,Gold);
            Label(TEXT("Solo practice"),641,486,17,Muted,1);
            for(int I=0;I<3;++I)
            {
                const float Left=49+I*201;
                UI.Plate(Left,520,190,52,VMUI::Slate,VMUI::Deep,9);
                Label(VMBuild::MasteryName(I+1),Left+95,532,20,VMMastery::PracticeColor(I),.5f,171);
            }
            Label(TEXT("Choose a class or Arc spool mastery at Mission launch."),49,597,20,Paper,0,590);
            Label(TEXT("Campaign saves are off during practice."),49,631,18,Muted,0,590);
        }
        else if(Splash && RelicTour)
        {
            Label(TEXT("AWAKEN A RELIC"),49,486,17,Gold);
            Label(TEXT("Solo practice"),641,486,17,Muted,1);
            for(int I=0;I<6;++I)
            {
                const float Left=49+I*101;
                UI.Plate(Left,520,88,52,VMUI::Slate,VMUI::Deep,9);
                for(int J=0;J<2;++J)
                {
                    const int Id=2*I+J;
                    VMAwakenPanel::Glyph(Id,Left+24+J*40,546,1.32f,Artifacts[Id].Color,Line);
                }
            }
            Label(TEXT("Choose a pair at Mission launch to try all 12 relics."),49,597,20,Paper,0,590);
            Label(TEXT("Campaign saves are off during practice."),49,631,18,Muted,0,590);
        }
        else if(Splash && (CoreRange || BladeRange))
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
            Label(RedlineTour?TEXT("REDLINE PRACTICE"):LinkTour?TEXT("LINK PRACTICE"):BossTour?TEXT("BOSS PRACTICE"):HuntTour?TEXT("CROWN HUNTS"):ClassTour?TEXT("CLASS PRACTICE"):ReactionTour?TEXT("REACTION PRACTICE"):ComboTour?TEXT("SURGE PRACTICE"):Tour?TEXT("PLANET TOUR"):TEXT("EXPEDITION ROUTE"),49,Mid-55,17,Ice);
            if(!Tour) Label(FString::Printf(TEXT("%d of 6 stops open"),R.Furthest+1),
                643,Mid-55,16,Mint,1,314);
            for(int I=0;I<5;++I)
                Line(A+Span*I+15,Mid,A+Span*(I+1)-15,Mid,I<R.Furthest?Mint:0x416074,1.5f);
            for(int I=0;I<6;++I)
            {
                const float L=A+Span*I;
                const bool Open=I<=R.Furthest;
                const bool Reveal=Tour || ((Departing || HasCheckpoint) && (!R.Branched() ||
                    I<=(Departing?R.World+int(CanPush):R.SavedWorld)));
                const int Id=Tour?I:Reveal?R.DestinationAt(I):INDEX_NONE;
                const uint32 Tone=!Open?0x4A6176:Reveal?VMTravel::Place(Id).Tint:Ice;
                if(I==Highlight) Diamond(L,Mid,20,Ice);
                Dot(L,Mid,Reveal?(Id==1?5:Id==5?7:9):7,Tone);
                if(Id==4) Line(L-14,Mid+4,L+14,Mid-4,Open?Gold:Muted,1.4f);
                Label(BossTour?FString::Printf(TEXT("Stop %d"),I+1):Tour?FString(Worlds[I]):Reveal?FString(R.StopName(I)):FString::Printf(TEXT("Stop %d"),I+1),
                    L,Mid+33,16,Open?Paper:Muted,.5f,95);
            }
        }
        if(Splash && !CoreRange && !BladeRange && !RelicTour && !MasteryTour)
        {
            if(HasCheckpoint)
                Label(FString::Printf(TEXT("Checkpoint available    %s    Room %d"),R.StopName(R.SavedWorld),R.SavedLeg),49,614,19,Mint);
            else Label(RedlineTour?TEXT("Try a module at Mission launch. Campaign saves are off."):
                LinkTour?TEXT("Try a charged shot at Mission launch. Campaign saves are off."):BossTour?TEXT("Practice a boss at Mission launch. Campaign saves are off."):HuntTour?TEXT("Choose an elite at Mission launch. Campaign saves are off."):ClassTour?TEXT("Pick an operator, then try a path at Mission launch."):ReactionTour?TEXT("Try a reaction at Mission launch. Campaign saves are off."):ComboTour?TEXT("Select a pair at Mission launch. Campaign saves are off."):Tour?TEXT("Try every operator and weapon. Campaign saves are off."):
                TEXT("Land on Earth or Luna. Extract or push on after each stop."),49,614,19,Paper,0,578);
        }
        if(EchoArchive || EchoPack)
            VMEchoPanel::Details(*P,W,EchoArchive?Selected:VMEcho::Item(K,Selected),EchoArchive,Rect,Line,Label);
        else if(ReactionPack) VMReactionPanel::Guide(*P,W,Selected,Rect,Line,Label,Dot);
        else if(Page==Backpack && Section) VMBuild::Draw(*P,W,Selected,UI,Rect,Line,Label,Diamond);
        if(RelicPack)
        {
            const float BagOffset=VMCorePanel::BagOffset(K);
            const float L=W-659,T=H-654+BagOffset;
            if(BagOffset>0) NoticeTop=H-67;
            VMCorePanel::Equipment(K,L,T,UI,Rect,Line,Label);
            UI.Panel(L,T,610,174,Gold,Line);
            const int BranchChoice=VMEvolution::Choice(K);
            if(!BranchChoice) Label(FString(Op.Name).ToUpper()+TEXT("   CLASS PATH"),L+26,T+11,17,Gold);
            if(K.Path<0)
            {
                Label(TEXT("Choose after a boss"),L+581,T+11,17,Muted,1,275);
                for(int Branch=0;Branch<2;++Branch)
                {
                    Label(VMTalents::Name(K.Op,Branch),L+26,T+38+65*Branch,21,Branch==0?0xFFAA64:0xCB9AFF);
                    Label(VMTalents::Benefit(K.Op,Branch,1),L+26,T+67+65*Branch,18,Paper,0,555);
                }
            }
            else if(BranchChoice)
            {
                const int Move=VMFollow::IdFor(K);
                const auto& Skill=VMEvolution::Info(Move,BranchChoice,K.Rank);
                VMEvolutionPanel::Emblem(Skill,L+42,T+30,.75f,Line);
                Label(Skill.Name,L+70,T+13,24,Paper,0,233);
                Label(FString::Printf(TEXT("%s    Rank %d of 3"),VMTalents::Name(K.Op,K.Path),K.Rank),L+581,T+17,18,Gold,1,260);
                Label(VMEvolutionPanel::Passive(K,K.Path,K.Rank),L+26,T+49,17,Paper,0,555);
                Label(VMFollow::Start(*P)+TEXT("   then   ")+VMFollow::Step(*P,Move)+TEXT(" within 6 s"),L+26,T+78,18,Gold,0,555);
                Label(VMFollow::Info(Move).Effect,L+26,T+105,18,Paper,0,555);
                Rect(L+21,T+133,568,29,Skill.Color,.11f);
                Label(Skill.Effect,L+30,T+136,18,Skill.Color,0,550);
            }
            else
            {
                Label(VMTalents::Name(K.Op,K.Path),L+26,T+38,23,Paper,0,415);
                Label(FString::Printf(TEXT("RANK   %d of 3"),K.Rank),L+581,T+42,18,Gold,1);
                const int Move=VMFollow::IdFor(K);
                Label(VMEvolutionPanel::Passive(K,K.Path,K.Rank),L+26,T+72,18,Paper,0,555);
                if(Move!=INDEX_NONE)
                {
                    Label(VMFollow::Start(*P)+TEXT("    then    ")+VMFollow::Step(*P,Move)+TEXT(" within 6 s"),L+26,T+105,18,Gold,0,555);
                    Label(VMFollow::Info(Move).Effect,L+26,T+134,18,Paper,0,555);
                }
            }
            VMPairPanel::Bag(K,L,T+185,Rect,Line,Label,Diamond);
            VMAwakenPanel::Bag(K,R,Selected,L,T+333,UI,Rect,Line,Label);
        }
        if(StockGear.IsSet())
        {
            const float Span=FMath::Min(648.f,W-752),L=(W+694-Span)*.5f,T=H-387;
            const auto& Card=StockGear.GetValue();
            const VMLinkPanel::FChange Links(K,VMComparePanel::PreviewKit(K,Card));
            Links.Draw(*P,L,T-41,Span,36,Rect,Line,Label);
            VMComparePanel::Compare(K,Card,L,T,Span,178,UI,Rect,Line,Label);
            VMComparePanel::BonusEffect(Card,L,T+182,Span,62,UI,Rect,Line,Label);
            UI.Plate(L,T+248,Span,42,0x32324A,0x14182C);
            UI.Gem(L+21,T+269,7,Gold,true);
            Label(Status,L+42,T+257,19,Gold,0,Span-62);
        }
        else if(Service.IsSet())
        {
            const auto& Change=Service.GetValue();
            const float Span=FMath::Min(648.f,W-752),L=(W+694-Span)*.5f,T=H-363;
            UI.Panel(L,T,Span,266,Gold,Line);
            Label(Caption,L+24,T+14,16,Ice,0,Span-245);
            Label(Line3,L+Span-22,T+14,16,Muted,1,216);
            Label(Heading,L+22,T+39,32,Paper,0,Span-44);
            Label(Line1,L+23,T+83,19,Paper,0,Span-46);
            UI.Plate(L+20,T+121,Span-40,81,VMUI::Deep,0x1D263D);
            Label(Change.Name,L+36,T+147,20,Paper,0,202);
            const float Center=L+Span-196;
            for(int D:{-1,1})
            {
                const float A=Center+D*82;
                Label(D<0?TEXT("CURRENT"):TEXT("AFTER"),A,T+130,16,D<0?Muted:Mint,.5f,130);
                Label(D<0?Change.Before:Change.After,A,T+152,27,D<0?Paper:Mint,.5f,123);
                Line(Center-4,T+161+D*9,Center+5,T+161,Gold,3);
            }
            UI.Gem(L+34,T+233,7,Gold,true);
            Label(Status,L+54,T+220,20,Gold,0,Span-72);
        }
        else if(!Heading.IsEmpty() && (Page==Bench || Page==Archive || Page==Shop || HiddenPilot))
        {
            const float Span=FMath::Min(648.f,W-752),L=(W+694-Span)*.5f,T=H-323;
            UI.Panel(L,T,Span,222,Accent,Line);
            Label(Caption,L+23,T+15,16,Accent,0,Span-46);
            Label(Heading,L+22,T+39,33,Paper,0,Span-46);
            Line(L+23,T+85,L+Span-23,T+85,Muted,1,.32f);
            Label(Line1,L+23,T+98,20,Paper,0,Span-46);
            Label(Line2,L+23,T+127,19,0xC9D9E5,0,Span-46);
            Label(Line3,L+23,T+155,18,Muted,0,Span-46);
            if(!Status.IsEmpty()) Label(Status,L+23,T+185,19,Gold,0,Span-46);
            if(Page==Bench) SlotMark(Overview?Selected:Section,L+Span-48,T+44,Accent);
        }
        else if(!Heading.IsEmpty() && Page==Roster && Section==0)
        {
            // Hidden pilots use the anonymous panel above. Only revealed
            // operators expose their signature counter and color here.
            const auto& Candidate=Ops[Selected];
            const auto& Gift=VMEvade::Info(Selected);
            const uint32 CounterTint=Contrast?Paper:Gift.Tint;
            const float Span=FMath::Min(650.f,W-752),L=(W+694-Span)*.5f,T=H-332;
            UI.Panel(L,T,Span,236,Accent,Line);
            Label(Heading,L+23,T+5,30,Paper,0,218);
            Label(Caption,L+254,T+16,16,Accent,0,166);
            Label(FString::Printf(TEXT("%.0f HP      %.0f%% speed"),Candidate.HP,100*Candidate.Speed),
                L+Span-23,T+15,17,Muted,1,192);
            Line(L+23,T+43,L+Span-23,T+43,Muted,1,.32f);
            const bool Variant=K.Op==Selected && K.Alt;
            Label(Variant?VMTactics::Name(Selected):Candidate.Skill,L+23,T+47,20,Accent,0,Span-196);
            Label(TEXT("ACTIVE     19 s"),L+Span-23,T+50,15,Muted,1,152);
            Label(Variant?VMTactics::Description(Selected):Cards[Selected].Action,L+23,T+72,18,Paper,0,Span-46);

            UI.Plate(L+12,T+98,Span-24,53,Contrast?0:VMUI::Deep,Contrast?0:VMUI::Slate,6);
            VMFieldPanel::CounterMark(UI,L+32,T+112,CounterTint,Line);
            Label(Gift.Name,L+54,T+99,20,CounterTint,0,Span-375);
            Label(TEXT("PERFECT DODGE     Dash clear just before impact"),L+Span-23,T+103,15,Muted,1,291);
            Label(Gift.Detail,L+23,T+125,18,Paper,0,Span-46);

            auto Spec=[&](const TCHAR* Key,const FString& Value,float YPos,uint32 Tone){
                Label(Key,L+23,T+YPos+2,15,Muted,0,92);
                Label(Value,L+128,T+YPos,17,Tone,0,Span-150);
            };
            Spec(TEXT("PASSIVE"),Line1,156,Paper);
            Spec(TEXT("GEAR"),Line2,181,Paper);
            Spec(TEXT("PATHS"),Line3,206,Gold);
        }
        else if(Page==Launch && RedlineTour && Selected<6)
            VMRedlineTour::Preview(*P,Selected,W,H,Rect,Line,Label);
        else if(Page==Launch && LinkTour && Selected<6)
            VMLinkPanel::Practice(*P,Selected,W,H,Rect,Line,Label);
        else if(Page==Launch && MasteryTour && Selected<6)
            VMMastery::PracticePanel(Selected,W,H,UI,Line,Label);
        else if(Page==Launch && RelicTour && Selected<6)
            VMAwakenPanel::Practice(Selected,W,H,UI,Line,Label);
        else if(Page==Launch && !Tour)
            VMAtlas::Panel(R,W,H,Selected,UI,Rect,Line,Label);
        else if(!Heading.IsEmpty() && W>=1170)
        {
            const float L=W-477;
            const float T=H-321;
            UI.Panel(L,T,428,202,Accent,Line);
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
            Label(FString::Printf(TEXT("%d lifetime damage      %d of 6 stops open"),R.LifetimeDamage,R.Furthest+1),50,665,19,Muted,0,590);
            if(S->History.IsValidIndex(Selected))
            {
                const auto& Entry=S->History[Selected];
                const int Count=FMath::Min(4,Entry.Loadouts.Num());
                const float Step=Entry.Loadouts.ContainsByPredicate([](const FVMOutfit& A){return !A.Highlight.IsEmpty();})?104.f:79.f;
                const float Height=149+Step*Count;
                const float L=W-682,T=(H-FMath::Max(464.f,Height))*.5f;
                UI.Panel(L,T,632,Height,Ice,Line);
                Label(TEXT("GATE DIFFICULTIES"),L+29,T+20,16,Ice);
                Label(Entry.Difficulty.IsEmpty()?FString(TEXT("Unavailable for this record")):Entry.Difficulty,L+28,T+50,23,Paper,0,570);
                if(Entry.ExpeditionSeconds>=0)
                    Label(FString::Printf(TEXT("%sRun %02d:%02d   /   Seed %d   /   Crew took %d here"),
                        Entry.FirstClear && P->HasAuthority()?TEXT("First clear   /   "):TEXT(""),Entry.ExpeditionSeconds/60,Entry.ExpeditionSeconds%60,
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
            if(!VMRange::Enabled(*S))
            {
                const auto& Gift=VMEvade::Info(K.Op);
                const uint32 C=Contrast?Paper:Gift.Tint;
                const float L=(W+694-612)*.5f,T=H-306;
                if(K.Redline)
                {
                    const uint32 Tone=K.Overclocked()?VMRedline::Color(K.Redline):Muted;
                    const float Top=T-237;
                    UI.Panel(L,Top,612,220,Tone,Line);
                    Line(L+26,Top+39,L+35,Top+20,Tone,4);
                    Line(L+37,Top+39,L+46,Top+20,Tone,4);
                    Label(TEXT("REDLINE"),L+59,Top+20,17,Tone);
                    Label(K.Overclocked()?TEXT("ACTIVE"):TEXT("DISABLED"),L+586,Top+20,17,Tone,1);
                    Label(VMRedline::Name(K.Redline),L+24,Top+45,31,Paper);
                    Label(VMRedline::Trigger(K.Redline),L+26,Top+88,20,Tone,0,560);
                    Label(VMRedline::Benefit(K.Redline),L+26,Top+120,19,Paper,0,560);
                    Line(L+26,Top+160,L+586,Top+160,Tone,1,.5f);
                    Label(K.Overclocked()?TEXT("You take 25% more damage. Your shield caps at 25."):
                        TEXT("Standard protection. Reactivate for free at a depot."),
                        L+26,Top+177,19,K.Overclocked()?0xFF927F:Muted,0,560);
                }
                UI.Panel(L,T,612,199,C,Line);
                VMFieldPanel::CounterMark(UI,L+36,T+31,C,Line);
                Label(TEXT("PERFECT DODGE"),L+58,T+21,17,C,0,255);
                Label(FString(Op.Name).ToUpper(),L+586,T+21,17,Muted,1,239);
                Label(Gift.Name,L+24,T+47,31,Paper,0,530);
                Label(Gift.Detail,L+26,T+90,19,Paper,0,560);
                Line(L+26,T+125,L+586,T+125,C,1,.5f);

                const bool Shortcut=PadInput && P->Modes.DoubleTapDash && P->PadBinds[CrouchKey].IsValid();
                const bool Bound=(PadInput?P->PadBinds:P->Binds)[DashKey].IsValid();
                const FString Input=Shortcut?P->Button(CrouchKey)+TEXT(" x2"):P->Button(DashKey);
                VMFieldPanel::Key(Input,L+26,T+151,85,C,Rect,Label);
                Label(Bound || Shortcut?TEXT("Dash clear when a white arrow marks the red arc."):
                    TEXT("Bind Dash in Settings to use your counter."),L+130,T+134,19,C,0,456);
                Label(TEXT("Start on the ground. One counter per dash."),L+130,T+162,17,Paper,0,456);
            }
            Label(TEXT("FIELD CONTROLS"),51,532,16,Ice);
            if(PadInput && P->Modes.DoubleTapDash && P->PadBinds[CrouchKey].IsValid())
                Label(TEXT("Double-tap ")+P->Button(CrouchKey)+TEXT(" to dash"),642,532,16,Ice,1,341);
            constexpr int Order[]={FireKey,AimKey,ReloadKey,MeleeKey,CastKey,SkillKey,UseKey,MapKey,PackKey,SprintKey,CrouchKey,DashKey};
            for(int I=0;I<int(UE_ARRAY_COUNT(Order));++I)
            {
                const float L=51+I%3*201,T=558+I/3*24;
                const bool ToggleTrait=Order[I]==PackKey && VMRange::Enabled(*S);
                UI.Plate(L,T,64,21,0x333451,0x252944,4);
                Label(ToggleTrait?VMRange::ToggleLabel(*P):P->Button(Order[I]),L+32,T+1,16,Ice,.5f,58);
                const TCHAR* Action=Order[I]==MeleeKey?TEXT("Melee & parry"):BindLabels[Order[I]];
                Label(ToggleTrait?(CoreRange || BladeRange?TEXT("Switch gear"):TEXT("Gun trait")):Action,L+76,T,17,Paper,0,112);
            }
            if(!Tour && !BaseNow && R.Stake>0)
                Label(FString::Printf(TEXT("Ship bonus    /    %d carried    /    Lose %d on a wipe"),R.Stake,(R.Stake+1)/2),51,660,19,Gold,0,590);
            else if(CoreRange || BladeRange)
                Label(FString::Printf(TEXT("%s    Switch %s      [%s] Reset the range"),
                    PadInput?TEXT("D-pad left / right"):TEXT("Wheel or arrows"),BladeRange?TEXT("blade"):TEXT("ordnance"),
                    *P->Button(UseKey)),51,660,19,Muted,0,590);
            else if(VMRange::Enabled(*S))
                Label(FString::Printf(TEXT("[%s] Toggle gun trait      [%s] Reset the range"),*VMRange::ToggleLabel(*P),*P->Button(UseKey)),51,660,19,Muted,0,590);
            else Label(BaseNow?TEXT("Choose an operator and loadout, then deploy from mission launch."):
                R.ShortVisit()?TEXT("Choose difficulty after rooms 1 and 4. Depart after room 6."):
                TEXT("Clear each room, claim the reward cache and choose your next route."),51,660,19,Muted,0,590);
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
            if((RelicTour || MasteryTour) && Selected<6)
            {
                Label(TEXT("Start at the gate. Use the exit map to enter room 5."),51,619,19,Paper,0,590);
                Label(TEXT("Practice only. Your campaign is unchanged."),51,659,17,Ice,0,590);
            }
            else if(HuntTour && Selected<6)
            {
                Label(TEXT("Stolen power    /    No campaign saves"),51,619,17,Ice,0,590);
                Label(VMCrown::Info(Selected).Power,51,659,19,Paper,0,590);
            }
            else if(ClassTour && Selected<6)
            {
                Label(VMTalents::Benefit(K.Op,Selected%2,1),51,619,19,Paper,0,590);
                Label(TEXT("Practice only    /    7 s active cooldown    /    No saves"),51,659,17,Ice,0,590);
            }
            else if(RedlineTour && Selected<6)
            {
                Label(TEXT("Move out of spawn to start the fight."),51,619,19,Paper,0,590);
                Label(TEXT("Practice only. Nothing carries over to your campaign."),51,659,17,Ice,0,590);
            }
            else if(LinkTour && Selected<6)
            {
                Label(TEXT("Use your ordnance, then shoot an enemy."),51,619,19,Paper,0,590);
                Label(TEXT("Practice only. Your campaign is unchanged."),51,659,17,Ice,0,590);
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
                Label(TEXT("After each stop, extract or carry your build forward."),51,659,17,Ice,0,590);
        }
        if((Splash || Page==Launch || Page==Pause || Departing || Replacing) && !S->SaveNotice.IsEmpty())
            Label(S->SaveNotice,49,691,17,Gold,0,591);
        Line(48,H-93,644,H-93,Muted,1,.30f);
        const float Bottom=H-68;
        if(P->SwapWith>=0)
        {
            UI.Key(49,Bottom,172,PadInput?TEXT("A"):TEXT("Enter"),TEXT("Swap"),Rect,Label);
            UI.Key(230,Bottom,174,PadInput?TEXT("B"):TEXT("Esc"),TEXT("Cancel"),Rect,Label);
        }
        else if(P->Rebinding>=0)
            Label(TEXT("Listening for input. Press Esc or Menu to cancel."),50,Bottom+1,19,Gold,0,585);
        else if(Departing)
        {
            if(CanPush && !ShipReady)
                UI.Key(49,Bottom,151,PadInput?TEXT("D-pad"):TEXT("W  S"),TEXT("Browse"),Rect,Label);
            UI.Key(204,Bottom,224,PadInput?TEXT("A"):TEXT("Enter"),ShipReady?TEXT("Unready"):TEXT("Ready up"),Rect,Label);
            UI.Key(485,Bottom,161,PadInput?TEXT("B"):TEXT("Esc  RMB"),ShipReady?TEXT("Close"):TEXT("Back"),Rect,Label);
        }
        else
        {
            const bool Inspect=(Page==Launch && !Tour && Selected>0 && Selected<6) || ReactionPack || (Page==Archive && Section>=5) ||
                (EchoPack && (R.Stage!=Gate || !K.EchoBank)) ||
                (RelicPack && (R.Stage!=Gate || K.HP<=0 || !K.Has(Selected) || VMAwaken::Active(K)==Selected));
            UI.Key(49,Bottom,151,PadInput?TEXT("D-pad"):TEXT("W  S"),Page==Shop || Inspect?TEXT("Inspect"):TEXT("Browse"),Rect,Label);
            if(!Inspect || ModShop)
                UI.Key(204,Bottom,146,PadInput?TEXT("A"):TEXT("Enter"),RedlineShop?TEXT("Confirm"):ModShop?TEXT("Fit"):Page==Shop?TEXT("Buy"):
                    RelicPack?(VMAwaken::Active(K)>=0?TEXT("Switch"):TEXT("Awaken")):
                    Page==Records?TEXT("Close"):TEXT("Select"),Rect,Label);
            if(P->PageTabs()>1)
                UI.Key(353,Bottom,145,PadInput?TEXT("LB  RB"):TEXT("Tab"),PadInput?TEXT("Tabs"):TEXT("Next tab"),Rect,Label);
            if(!Splash)
                UI.Key(500,Bottom,148,PadInput?TEXT("B"):Page==Bench?TEXT("Esc  RMB"):TEXT("P  RMB"),TEXT("Back"),Rect,Label);
        }
        if(P->Stand.IsValid() && (Page==Roster || Page==Bench || (Page==Archive && !EchoArchive && !ModArchive)) && P->MessageTime<=0)
        {
            const float Mid=(W+694)*.5f;
            UI.Plate(Mid-105,H-75,210,40,VMUI::Slate,VMUI::Deep);
            UI.Key(Mid-(PadInput?88:62),H-69,192,PadInput?TEXT("Right stick"):TEXT("A  D"),TEXT("Rotate"),Rect,Label);
        }
    }
    if(P->Screen!=EchoVault && P->MessageTime>0 && !P->Notice.IsEmpty())
    {
        const float MX=P->Screen?W-264:X, MY=NoticeTop;
        UI.Plate(MX-226,MY,452,37,0x292339,VMUI::Deep);
        UI.Gem(MX-206,MY+19,6,Gold,true);
        Label(P->Notice,MX+8,MY+7,19,Gold,.5f,406);
    }
}

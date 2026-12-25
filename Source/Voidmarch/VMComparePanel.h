#pragma once
#include "VMGame.h"
#include "VMInterface.h"
#include "VMLinkPanel.h"
#include "VMFieldPanel.h"
#include "VMMelee.h"
#include "VMOrdnance.h"
#include "VMRelic.h"
#include "VMReward.h"

// Shared by the field prompt, cache and fabricator. A ground swap can
// return a starter item or a legacy drop, so use its actual slot fields.
namespace VMComparePanel
{
using VMReward::EKind;
using VMReward::FCard;

inline FString Affix(int32 Code)
{
    constexpr const TCHAR* Names[]={
        TEXT(""),TEXT("Power"),TEXT("Radius"),TEXT("Root"),TEXT("Stun"),
        TEXT("Cooldown"),TEXT("Fire rate"),TEXT("Stability"),TEXT("Reload speed"),TEXT("Magazine")
    };
    static_assert(UE_ARRAY_COUNT(Names)==VMGear::Capacity+1);
    const int32 Type=Code/100,Amount=Code%100;
    if(Type<=0 || Type>=int32(UE_ARRAY_COUNT(Names))) return {};
    if(Type==VMGear::Root || Type==VMGear::Stun)
        return FString::Printf(TEXT("%s %.1f s"),Names[Type],Amount*.1);
    return FString::Printf(TEXT("%s %s%d%%"),Names[Type],Type==VMGear::Cooldown?TEXT("-"):TEXT("+"),Amount);
}

enum class EMeasure : uint8 { Damage,Barrier,Magazine,Radius,Team,Reload,Swing,Cooldown };

struct FMetric
{
    EMeasure Type;
    float Amount;

    const TCHAR* Name() const
    {
        switch(Type)
        {
        case EMeasure::Barrier: return TEXT("Shield");
        case EMeasure::Magazine: return TEXT("Magazine");
        case EMeasure::Radius: return TEXT("Radius");
        case EMeasure::Team: return TEXT("Targets");
        case EMeasure::Reload: return TEXT("Reload");
        case EMeasure::Swing: return TEXT("Swing time");
        case EMeasure::Cooldown: return TEXT("Cooldown");
        default: return TEXT("Damage");
        }
    }

    bool Duration() const
    {
        return Type==EMeasure::Reload || Type==EMeasure::Swing || Type==EMeasure::Cooldown;
    }

    FString Value() const
    {
        if(Type==EMeasure::Team) return TEXT("Squad");
        if(Type==EMeasure::Radius) return FString::Printf(TEXT("%.2f m"),Amount*.01);
        if(Duration()) return FString::Printf(TEXT("%.2f s"),Amount);
        return FString::FromInt(FMath::RoundToInt(Amount));
    }

    int32 Trend(const FMetric& Previous) const
    {
        // Never imply that shielding is worse than damage. Round at the
        // displayed precision so equal-looking values never show an arrow.
        if(Type!=Previous.Type || Type==EMeasure::Team) return 0;
        if(Duration() || Type==EMeasure::Radius)
        {
            if(Value()==Previous.Value()) return 0;
        }
        else if(FMath::RoundToInt(Amount)==FMath::RoundToInt(Previous.Amount)) return 0;
        return (Amount>Previous.Amount)!=Duration()?1:-1;
    }
};

struct FColumn
{
    FString Name;
    EKind Kind;
    FVMRoll Roll;
    FMetric Values[3];
    int32 Level;
};

inline FColumn Read(const FVMKit& K,EKind Slot)
{
    using M=EMeasure;
    if(Slot==EKind::Gun)
    {
        const auto& Gun=K.Arm();
        return {FString(VM::Prefix[K.Mod])+Gun.Name,Slot,K.GunRoll,
            {{M::Damage,Gun.Impact*K.Strength()*Gun.Lanes},{M::Magazine,float(K.MaxAmmo())},
             {M::Reload,K.ReloadTime()}},K.Tier};
    }
    if(Slot==EKind::Melee)
        return {VM::Blades[K.Blade],Slot,K.BladeRoll,
            {{M::Damage,VMMelee::Damage(K)*(1+.01f*K.EdgePower)},{M::Radius,VMMelee::Radius(K)},
             {M::Swing,VMMelee::Stats[K.Blade].Interval}},K.BladeRoll.Level};
    const bool Ward=K.Power==VMOrdnance::Mender;
    const auto& Spell=VMOrdnance::Profiles[K.Power];
    const auto& Roll=K.PowerRoll;
    return {VM::Powers[K.Power],VM::IsGrenade(K.Power)?EKind::Grenade:EKind::Spell,Roll,
        {{Ward?M::Barrier:M::Damage,Ward?FMath::Min(FVMKit::BarrierCap,Spell.Amount(1.f,Roll)):Spell.Amount(K.Payload,Roll)},
         {Ward?M::Team:M::Radius,Spell.Radius(K.Payload,Roll)},
         {M::Cooldown,VMOrdnance::Cooldown(K.Power,Roll,K.OrdnanceRate)}},Roll.Level};
}

inline FVMKit PreviewKit(const FVMKit& K,const FCard& Card)
{
    FVMKit Next=K;
    if(Card.Kind==EKind::Gun)
    {
        Next.Gun=Card.Id;
        Next.Mod=Card.Mod;
        Next.Tier=Card.Tier;
        Next.GunRoll=Card.Roll;
    }
    else if(Card.Kind==EKind::Melee){Next.Blade=Card.Id;Next.BladeRoll=Card.Roll;}
    else {Next.Power=Card.Id;Next.PowerRoll=Card.Roll;}
    return Next;
}

inline FColumn Preview(const FVMKit& K,const FCard& Card)
{
    return Read(PreviewKit(K,Card),Card.Kind);
}

// Reorder the presentation only. Common bonuses occupy the same position
// even when the two items rolled them in a different order.
inline void AlignBonuses(FVMRoll& Left,FVMRoll& Right)
{
    if(!Left.Level || !Right.Level) return;
    if(Left.First/100==Right.Second/100 || Left.Second/100==Right.First/100)
        Swap(Right.First,Right.Second);
    if(Left.First/100!=Right.First/100 && Left.Second/100==Right.Second/100)
    {
        Swap(Left.First,Left.Second);
        Swap(Right.First,Right.Second);
    }
}

#if !UE_BUILD_SHIPPING
inline bool Test()
{
    FVMKit Kit;
    Kit.Power=0;
    Kit.PowerRoll.Level=2;
    Kit.PowerRoll.First=405;
    Kit.PowerRoll.Second=214;
    FCard SwapIn{EKind::Grenade,0,0,1};
    SwapIn.Roll.Level=1;
    SwapIn.Roll.First=308;
    SwapIn.Roll.Second=225;
    auto Old=Read(Kit,SwapIn.Kind),New=Preview(Kit,SwapIn);
    AlignBonuses(Old.Roll,New.Roll);
    if(Old.Roll.First!=214 || New.Roll.First!=225 || Old.Roll.Second!=405 || New.Roll.Second!=308 ||
       New.Values[0].Trend(Old.Values[0])!=-1 || New.Values[1].Trend(Old.Values[1])!=1 ||
       New.Values[2].Trend(Old.Values[2]) || Kit.PowerRoll.First!=405 || SwapIn.Roll.First!=308 ||
       Affix(308)!=TEXT("Root 0.8 s") || Affix(225)!=TEXT("Radius +25%")) return false;
    const auto Restore=Preview(Kit,{EKind::Spell,VMOrdnance::Mender});
    if(Restore.Values[0].Type!=EMeasure::Barrier || Restore.Values[0].Value()!=TEXT("36") ||
       Restore.Values[0].Trend(Old.Values[0]) || Restore.Values[1].Trend(Old.Values[1]) ||
       Restore.Values[2].Trend(Old.Values[2])!=-1 || Restore.Level!=0) return false;

    // Compare every displayed metric with the kit actually produced by
    // accepting the candidate. Vary level, prefix and active run upgrades.
    Kit.EdgePower=36;
    Kit.OrdnanceRate=22;
    Kit.Damage=1.18f;
    Kit.Payload=1.42f;
    Kit.Conversion=2;
    FRandomStream Seed(762);
    int Count=0;
    for(auto Slot:{VMGear::Firearm,VMGear::Melee,VMGear::Ordnance})
    {
        const int32 Num=Slot==VMGear::Firearm?UE_ARRAY_COUNT(VM::Guns):Slot==VMGear::Melee?
            UE_ARRAY_COUNT(VM::Blades):UE_ARRAY_COUNT(VM::Powers);
        for(int32 Id=0;Id<Num;++Id)
        {
            const EKind Kind=Slot==VMGear::Firearm?EKind::Gun:Slot==VMGear::Melee?EKind::Melee:
                VM::IsGrenade(Id)?EKind::Grenade:EKind::Spell;
            const int32 Tier=1+Id%16;
            const FCard Card{Kind,Id,Kind==EKind::Gun?1+Id%5:0,Tier,FVMRoll::Make(Seed,Slot,Id,Tier)};
            const auto Offered=Preview(Kit,Card);
            auto Next=Kit;
            if(!VMReward::Apply(Card,Next)) return false;
            const auto Accepted=Read(Next,Kind);
            if(Offered.Name!=Accepted.Name || Offered.Level!=Tier || !(Offered.Roll==Accepted.Roll)) return false;
            for(int I=0;I<3;++I)
                if(Offered.Values[I].Type!=Accepted.Values[I].Type ||
                   Offered.Values[I].Value()!=Accepted.Values[I].Value()) return false;
            ++Count;
        }
    }
    // Test real floor swaps, including an unrolled starter. The preview must
    // keep a link when one of several possible triggers is replaced.
    FVMKit Start;
    Start.Power=1;
    const FCard Rifle{EKind::Gun,0,0,1,FVMRoll::Make(Seed,VMGear::Firearm,0,1)};
    const FCard Rail{EKind::Gun,2,0,1,FVMRoll::Make(Seed,VMGear::Firearm,2,1)};
    const auto Pulse=PreviewKit(Start,Rifle);
    const auto Shocked=PreviewKit(Pulse,Rail);
    const auto Starter=PreviewKit(Shocked,{EKind::Gun,0});
    const auto Pike=PreviewKit(Pulse,{EKind::Melee,3});
    const VMLinkPanel::FChange Gain(Start,Pulse),Switch(Pulse,Shocked),Lost(Shocked,Starter),Partial(Pulse,Pike);
    if(!Gain.Visible() || Gain.Old!=INDEX_NONE || Gain.Next!=VM::Kinetic ||
        !Switch.Visible() || Switch.Old!=VM::Kinetic || Switch.Next!=VM::Shock ||
        !Lost.Visible() || Lost.Next!=INDEX_NONE || VMLinkPanel::FChange(Pulse,Pulse).Visible() ||
        !Partial.Visible() || Partial.Next!=VM::Kinetic || Partial.After!=(1<<3)) return false;
    UE_LOG(LogTemp,Display,TEXT("VM COMPARE gear=%d shatter=1 shield=1 links=5"),Count);
    return true;
}
#endif

template<class TLine>
void Glyph(EKind Type,float X,float Y,uint32 C,const TLine& Line)
{
    auto Stroke=[&](float A,float B,float U,float V,float Weight=2.4f)
    {
        Line(X+A,Y+B,X+U,Y+V,C,Weight);
    };
    switch(Type)
    {
    case EKind::Gun:
        Stroke(-12,-3,9,-3,6); Stroke(8,-3,15,-3,2);
        Stroke(-9,0,-12,6,4); Stroke(-1,0,2,8,4); Stroke(-4,-8,4,-8,2);
        break;
    case EKind::Melee:
        Stroke(-6,6,9,-9,4); Stroke(3,-9,9,-9); Stroke(9,-9,9,-3);
        Stroke(-10,-1,1,10,3); Stroke(-8,8,-12,12,3);
        break;
    case EKind::Upgrade:
        for(float Offset:{-6.f,2.f})
        {
            Stroke(-10,Offset+6,0,Offset-2,3); Stroke(0,Offset-2,10,Offset+6,3);
        }
        break;
    default:
        for(float Side:{-1.f,1.f})
        {
            Stroke(0,-12,10*Side,0); Stroke(10*Side,0,0,12);
            Stroke(0,-5,4*Side,0); Stroke(4*Side,0,0,5);
        }
        break;
    }
}

template<class TLine>
void Change(float X,float Y,int32 Direction,const TLine& Line)
{
    if(!Direction) return;
    const uint32 C=Direction>0?VM::Mint:VM::Red;
    Line(X-4,Y+2*Direction,X,Y-3*Direction,C,2.5f);
    Line(X,Y-3*Direction,X+4,Y+2*Direction,C,2.5f);
}

template<class TRect,class TLine,class TLabel>
void Action(const FString& Key,const TCHAR* Verb,float End,float Y,uint32 C,
    const VMUI::FBrush& UI,const TRect& Rect,const TLine& Line,const TLabel& Label)
{
    const float Width=FMath::Clamp(Key.Len()*8.f+12,24.f,62.f);
    Rect(End-Width-53,Y,Width+53,22,C,.14f);
    UI.Plate(End-Width-53,Y,Width,22,VM::Paper,C,4);
    Line(End-Width-53,Y+22,End-53,Y+22,VM::Paper,1,.55f);
    Label(Key,End-53-Width*.5f,Y+1,16,VMUI::Deep,.5f,Width-4);
    Label(Verb,End-26,Y+1,16,C,.5f,47);
}

template<class TRect,class TLine,class TLabel>
void Bonuses(const FVMRoll& Roll,const FVMRoll& Opposite,bool Offer,float L,float Y,float W,float Height,
    const TRect& Rect,const TLine& Line,const TLabel& Label)
{
    using namespace VM;
    if(!Roll.Level)
    {
        Label(TEXT("No bonus stats"),L+W*.5f,Y+Height*.5f-10,16,Muted,.5f,W-10);
        return;
    }
    const float Span=(W-5)*.5f;
    for(int32 I=0;I<2;++I)
    {
        const int32 Code=I?Roll.Second:Roll.First,Type=Code/100;
        const int32 Other=Opposite.Value(Type);
        const float Left=L+I*(Span+5);
        const int32 Trend=Other && Offer?FMath::Sign(Code%100-Other):0;
        const bool Unique=!Other;
        const uint32 C=Unique?(Offer?Mint:Red):Trend>0?Mint:Trend<0?Red:Paper;
        Rect(Left,Y,Span,Height,C,Unique?.11f:.07f);
        const float CX=Left+11,CY=Y+Height*.5f;
        if(Unique)
        {
            Line(CX-4,CY,CX+4,CY,C,2);
            if(Offer) Line(CX,CY-4,CX,CY+4,C,2);
        }
        else Change(CX,CY,Trend,Line);
        const float Inset=Unique || Trend?15.f:0.f;
        Label(Affix(Code),Left+(Span+Inset)*.5f,CY-10,16,C,.5f,Span-Inset-7);
    }
}

// Width and height follow the owning menu. Metal ink on the left marks the
// equipped slot. The warm edge and swap prompt always belong to the offer.
template<class TRect,class TLine,class TLabel>
void Compare(const FVMKit& K,const FCard& Card,float L,float T,float Width,float Height,
    const VMUI::FBrush& UI,const TRect& Rect,const TLine& Line,const TLabel& Label,const FString& Key={})
{
    using namespace VM;
    const auto Next=PreviewKit(K,Card);
    FColumn Old=Read(K,Card.Kind),New=Read(Next,Card.Kind);
    AlignBonuses(Old.Roll,New.Roll);
    const float W=(Width-5)*.5f;
    const bool Field=!Key.IsEmpty(),Roomy=Height>=165;
    const float Top=T+Height*.39f;
    const float BonusY=T+Height*.758f;
    const float Gap=Roomy?11:7;
    for(int32 I=0;I<2;++I)
    {
        const auto& Col=I?New:Old;
        const float Left=L+I*(W+5),Right=Left+W;
        const uint32 C=I?Gold:Ice;
        const uint32 Shade=I?0x3F3241:0x1E3549;
        UI.Plate(Left,T,W,Height,UI.Contrast?0:Shade,UI.Contrast?0:VMUI::Deep,11);
        Line(Left,T+11,Left+11,T,C,2);
        Line(Left+11,T,Left+67,T,C,2.6f);
        UI.Gem(Left+76,T,4,C,true);
        Line(Left+85,T,Right,T,C,1,.55f);
        Line(Right-11,T+Height,Right,T+Height-11,C,2);
        Line(Left+13,Top,Right-13,Top,C,1,.25f);
        const float IconY=(T+Top)*.5f+1;
        UI.Arc(Left+29,IconY,18,-.55f,3.85f,C,1.35f,.54f,Line);
        UI.Arc(Left+29,IconY,18,3.61f,1.72f,C,1.35f,.54f,Line);
        if(Col.Kind==EKind::Spell || Col.Kind==EKind::Grenade)
            VMFieldPanel::Glyph(VMAbility::PowerId(I?Card.Id:K.Power),Left+29,IconY,C,Line);
        else Glyph(Col.Kind,Left+29,IconY,C,Line);
        const float NameL=Left+53;
        const float HeaderY=IconY-(Roomy?25.f:22.f);
        const bool Prompt=I && Field;
        if(!Prompt) Label(I?TEXT("OFFER"):TEXT("EQUIPPED"),NameL,HeaderY,16,C,0,I?54:84);
        const float Tag=NameL+(Prompt?0:I?58:88);
        Rect(Tag,HeaderY,52,20,C,.16f);
        const FString Level=Col.Level?FString::Printf(TEXT("Lv %d"),Col.Level):FString(TEXT("Base"));
        Label(Level,Tag+26,HeaderY,16,Paper,.5f,46);
        if(Prompt) Action(Key,TEXT("Equip"),Right-11,HeaderY-1,Gold,UI,Rect,Line,Label);
        const int Slot=Col.Kind==EKind::Gun?0:Col.Kind==EKind::Melee?2:1;
        const int Id=VMReaction::Element(I?Next:K,Slot);
        const float End=Right-12-(Prompt?FMath::Clamp(Key.Len()*8.f+12,24.f,62.f)+60:0);
        Label(Id==INDEX_NONE?TEXT("Support"):Elements[Id],End,HeaderY,16,Id==INDEX_NONE?Mint:Tints[Id],1,End-Tag-59);
        Label(Col.Name,NameL,HeaderY+(Roomy?23:20),Roomy?24:22,Paper,0,Right-NameL-10);
        const float Step=(W-18)/3;
        const float Mid=(Top+BonusY-Gap)*.5f;
        for(int32 J=0;J<3;++J)
        {
            const auto& V=Col.Values[J];
            const int32 Delta=I?V.Trend(Old.Values[J]):0;
            const uint32 Tone=Delta>0?Mint:Delta<0?Red:Paper;
            const float X=Left+9+(J+.5f)*Step;
            if(J) Rect(X-Step*.5f,Mid-14,1,29,Muted,.2f);
            Label(V.Name(),X,Mid-(Roomy?22:20),16,Muted,.5f,Step-3);
            Change(X-Step*.5f+10,Mid+11,Delta,Line);
            Label(V.Value(),X+(Delta?7.f:0.f),Mid-1,Roomy?23:21,Tone,.5f,Step-(Delta?23:7));
        }
        Bonuses(Col.Roll,I?Old.Roll:New.Roll,I!=0,Left+12,BonusY,W-24,T+Height-BonusY-Gap,Rect,Line,Label);
    }
}

template<class TRect,class TLine,class TLabel>
void BonusEffect(const FCard& Card,float L,float T,float Width,float Height,
    const VMUI::FBrush& UI,const TRect& Rect,const TLine& Line,const TLabel& Label)
{
    using namespace VM;
    FString Title;
    const TCHAR* Effect;
    const TCHAR* Rule=nullptr;
    uint32 C;
    if(Card.Kind==EKind::Gun)
    {
        const auto& Trait=VMWeaponTrait::Info(Card.Id);
        Title=Trait.Name;
        Effect=Trait.Rule;
        C=Trait.Color;
    }
    else if(Card.Kind==EKind::Melee)
    {
        const auto& Art=VMBlade::Info(Card.Id);
        Title=Art.Name;
        Effect=Art.Effect;
        C=Art.Color;
        Rule=TEXT("Parry or land three melee swings.");
    }
    else
    {
        const auto& Core=VMCore::Info(Card.Id);
        Title=FString(Core.Name)+TEXT(" core");
        Effect=Core.Effect;
        C=Core.Color;
        Rule=TEXT("Shoot the core within 6 seconds of impact.");
    }
    UI.Plate(L,T+2,Width,Height-2,UI.Contrast?0:VMUI::Deep,UI.Contrast?0:VMUI::Slate,6);
    Rect(L+40,T+2,Width-48,1,C,.42f);
    const float Mid=T+Height*.5f;
    for(float Side:{-1.f,1.f})
    {
        Line(L+21,Mid-8,L+21+6*Side,Mid,C,2);
        Line(L+21+6*Side,Mid,L+21,Mid+8,C,2);
    }
    Label(Title,L+38,Mid-11,18,C,0,125);
    Rect(L+170,T+5,1,Height-10,C,.34f);
    const bool TwoLines=Height>=40 && Rule;
    if(TwoLines) Label(Rule,L+183,Mid-20,16,Muted,0,Width-194);
    Label(Effect,L+183,Mid-(TwoLines?1:10),17,Paper,0,Width-194);
}

// A run upgrade or a sealed relic uses one short claim card. Neither
// replaces the gear the player is carrying.
template<class TRect,class TLine,class TLabel>
void Claim(const AVMPilot& P,const FVMDrop& D,float X,float Top,const VMUI::FBrush& UI,
    const TRect& Rect,const TLine& Line,const TLabel& Label)
{
    using namespace VM;
    const bool Crate=D.Cost>0;
    const bool Full=VMRelic::Complete(P.Kit),Short=Crate && P.Kit.Money<D.Cost;
    const uint32 C=Short?Red:Crate?Gold:Mint;
    const float L=X-228;
    UI.Panel(L,Top,456,100,C,Line);
    UI.Arc(L+30,Top+50,20,.21f,5.73f,C,1.5f,.66f,Line);
    Line(L+61,Top+13,L+61,Top+87,C,1,.4f);
    Glyph(Crate?EKind::Artifact:EKind::Upgrade,L+30,Top+50,C,Line);
    Label(Crate?TEXT("RELIC CACHE"):TEXT("RUN UPGRADE"),L+78,Top+10,16,C);
    const FString Name=Crate?FString(Full?TEXT("Vital shard"):TEXT("Mystery relic")):D.Label();
    Label(Name,L+77,Top+31,24,Paper,0,230);
    Action(P.Button(UseKey),Crate?TEXT("Open"):TEXT("Take"),L+440,Top+12,C,UI,Rect,Line,Label);
    if(Crate) Label(FString::Printf(TEXT("%d salvage"),D.Cost),L+440,Top+38,17,C,1,115);
    const FString Description=!Crate?VMReward::Detail({EKind::Upgrade,D.Upgrade,0,D.Tier},P.Kit):
        Short?FString::Printf(TEXT("You need %d more salvage."),D.Cost-P.Kit.Money):
        Full?FString::Printf(TEXT("Gain %d HP and raise your maximum HP by %d."),VMRelic::ShardHP,VMRelic::ShardHP):
        FString::Printf(TEXT("Gain a new passive. You have %d of %d."),VMRelic::Active(P.Kit),VMRelic::Count);
    Label(Description,L+78,Top+66,18,Short?Red:Paper,0,365);
}

template<class TLabels,class TRect,class TLine,class TLabel>
void Pickup(const AVMPilot& P,const FVMDrop& D,float X,float Y,float H,
    TLabels& Labels,const VMUI::FBrush& UI,const TRect& Rect,const TLine& Line,const TLabel& Label)
{
    if(D.Cost>0 || D.Upgrade>=0)
    {
        Claim(P,D,X,Y+126,UI,Rect,Line,Label);
        for(float Side:{-151.f,0.f,151.f}) Labels.Add(FVector2D(X+Side,Y+171));
        return;
    }
    FCard Item;
    if(D.Gun>=0) Item={EKind::Gun,D.Gun,D.Mod,D.Tier,D.Roll};
    else if(D.Blade>=0) Item={EKind::Melee,D.Blade,0,D.Roll.Level,D.Roll};
    else if(D.Power>=0) Item={VM::IsGrenade(D.Power)?EKind::Grenade:EKind::Spell,D.Power,0,D.Roll.Level,D.Roll};
    else return;

    // Leave a clear sight, an unobstructed warning arc, and room below for
    // confirmation messages. A large HUD uses the one-line bonus strip.
    const bool Notice=P.MessageTime>0 && !P.Notice.IsEmpty();
    const float Width=FMath::Clamp(X*2-636,580.f,608.f);
    const VMLinkPanel::FChange Links(P.Kit,PreviewKit(P.Kit,Item));
    const float LinkHeight=Links.Visible()?30.f:0.f;
    const float Height=FMath::Min(202.f,H-(Notice?59:55)-Y-105-LinkHeight);
    const float Footer=!D.Roll.Level?0.f:Height>=188?(D.Gun>=0?30.f:44.f):26.f;
    const float Body=FMath::Min(Height-Footer,166.f);
    const float L=X-Width*.5f,Top=Y+105;
    for(float Side:{-.34f,0.f,.34f})
        for(float Row:{.18f,.55f,.88f})
            Labels.Add(FVector2D(X+Side*Width,Top+Row*(Body+Footer+LinkHeight)));
    Compare(P.Kit,Item,L,Top,Width,Body,UI,Rect,Line,Label,P.Button(VM::UseKey));
    if(Footer>0) BonusEffect(Item,L,Top+Body,Width,Footer,UI,Rect,Line,Label);
    Links.Draw(P,L,Top+Body+Footer+2,Width,LinkHeight-2,Rect,Line,Label);
}
}

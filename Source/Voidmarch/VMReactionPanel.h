#pragma once
#include "VMGame.h"
#include "VMReaction.h"
#include "VMLinkPanel.h"
#include "VMChoiceUI.h"
#include "Engine/World.h"

namespace VMReactionPanel
{
inline uint32 Color(int Id)
{
    constexpr uint32 Tones[]={0x8DF3FF,0xFF9353,0xFFDC63,0xC6A4FF,0xF9C9AD,0xB0F176};
    static_assert(UE_ARRAY_COUNT(Tones)==VMReaction::Count);
    return Tones[Id];
}

inline const TCHAR* Recipe(int Id)
{
    constexpr const TCHAR* Lines[]={TEXT("Cryo then Kinetic"),TEXT("Fire + Corrosive"),
        TEXT("Shock + Fire, Cryo or Corrosive"),TEXT("Void + Fire, Cryo, Shock or Corrosive"),
        TEXT("Fire + Cryo"),TEXT("Cryo + Corrosive")};
    static_assert(UE_ARRAY_COUNT(Lines)==VMReaction::Count);
    return Lines[Id];
}

inline const TCHAR* ElementName(int Id)
{
    if(Id==VM::Heat) return TEXT("Fire");
    return Id<0?TEXT("Support"):VM::Elements[Id];
}

// Prefer a route using gear on hand. If one half is missing, use a
// compatible element already equipped so a teammate can fill the gap.
struct FPlan
{
    int Slots[2]={INDEX_NONE,INDEX_NONE};
    int Types[2]={};
    explicit FPlan(const FVMKit& K,int Kind)
    {
        int Best=-1;
        for(int A=VM::Shock;A<=VM::Void;++A)
            for(int B=VM::Kinetic;B<=VM::Void;++B)
            {
                if(VMReaction::Match(A,B)!=Kind) continue;
                int First=INDEX_NONE,Second=INDEX_NONE;
                for(int Slot=3;Slot>=0;--Slot)
                {
                    const int Type=VMReaction::Element(K,Slot);
                    if(A==Type) First=Slot;
                    if(B==Type) Second=Slot;
                }
                const int Score=10*int(First>=0)+10*int(Second>=0)+3*int(First==0)+int(Second==0)+int(First==1);
                if(Score<=Best) continue;
                Best=Score;
                Slots[0]=First;Slots[1]=Second;
                Types[0]=A;Types[1]=B;
            }
    }
    bool Ready() const {return Slots[0]>=0 && Slots[1]>=0;}
};

inline bool Available(const FVMKit& K,int Id){return FPlan(K,Id).Ready();}

// Compare the whole kit. Swapping a gun does not lose a reaction that
// is still available from the blade and spell.
inline int ReadyMask(const FVMKit& K)
{
    int Mask=0;
    for(int A=0;A<4;++A) for(int B=0;B<4;++B)
    {
        const int Kind=VMReaction::Match(VMReaction::Element(K,A),VMReaction::Element(K,B));
        if(Kind>=0) Mask|=1<<Kind;
    }
    return Mask;
}

template<class R,class T>
void Compare(const FVMKit& Before,const FVMKit& After,float X,float Y,const R& Rect,const T& Label)
{
    const int Old=ReadyMask(Before),New=ReadyMask(After);
    if(Old==New) return;
    FString Gains,Losses;
    for(int I=0;I<VMReaction::Count;++I)
    {
        const int Bit=1<<I;
        if(!((Old^New)&Bit)) continue;
        auto& List=(New&Bit)?Gains:Losses;
        if(!List.IsEmpty()) List+=TEXT(", ");
        List+=VMReaction::Name(I);
    }
    Rect(X-296,Y,592,32,VMChoiceUI::Deep,.96f);
    Rect(X-296,Y,143,32,VMChoiceUI::Well);
    Label(TEXT("SOLO REACTIONS"),X-224,Y+6,16,VM::Paper,.5f,130);
    const bool Both=!Gains.IsEmpty() && !Losses.IsEmpty();
    if(!Gains.IsEmpty()) Label(TEXT("Gain   ")+Gains,X-138,Y+5,18,VM::Mint,0,Both?203:416);
    if(!Losses.IsEmpty()) Label(TEXT("Lose   ")+Losses,X+282,Y+5,18,VM::Gold,1,Both?202:416);
}

inline FString Move(const AVMPilot& P,const FVMKit& K,int Slot)
{
    const TCHAR* Verb=Slot==0?TEXT("Shoot with"):Slot==2?TEXT("Strike with"):Slot==3?TEXT("Use"):
        VM::IsGrenade(K.Power)?TEXT("Hit with"):TEXT("Cast");
    return FString::Printf(TEXT("[%s]   %s %s"),*P.Button(VMReaction::Button(Slot)),Verb,VMReaction::Item(K,Slot));
}

template<class R,class T>
void Hint(const AVMPilot& P,const FVMFoe& F,float X,float Top,const R& Rect,const T& Label)
{
    const float Left=VMReaction::Remaining(*P.State,F);
    if(Left<=0 || F.Primer<VM::Shock || F.Primer>VM::Void) return;
    const auto& K=P.Kit;
    int Slot=VMReaction::Follow(K,F.Primer);
    if(Slot==1 && P.Grenade>0)
        Slot=VMReaction::Match(F.Primer,VMReaction::Element(K,2))>=0?2:
            VMReaction::Match(F.Primer,VMReaction::Element(K,3))>=0?3:INDEX_NONE;
    if(Slot==3 && P.Skill>0) return;
    if(Slot<0) return;
    const int Kind=VMReaction::Match(F.Primer,VMReaction::Element(K,Slot));
    const uint32 C=Color(Kind);
    const TCHAR* Verb=Slot==0?TEXT("Shoot"):Slot==2?TEXT("Melee"):Slot==3?TEXT("Active"):
        VM::IsGrenade(K.Power)?TEXT("Grenade"):TEXT("Cast");
    Rect(X-112,Top+12,224,30,VMChoiceUI::Deep,.94f);
    Rect(X-108,Top+15,46,22,VMChoiceUI::Well);
    Label(P.Button(VMReaction::Button(Slot)),X-85,Top+16,16,VM::Paper,.5f,40);
    Label(Verb,X-56,Top+16,16,VM::Paper,0,61);
    Label(VMReaction::Name(Kind),X+104,Top+16,16,C,1,93);
    Rect(X-112,Top+40,224*Left/VMReaction::Window,2,C);
}

template<class R,class T>
void Notice(const AVMPilot& P,float W,float H,bool Compact,const R& Rect,const T& Label)
{
    const int Id=P.LastReaction;
    if(Id<0 || Id>=VMReaction::Count || P.ReactionRoom!=P.State->Run.Serial) return;
    const float Left=P.ReactionNoticeUntil-P.GetWorld()->GetTimeSeconds();
    if(Left<=0) return;
    const uint32 C=Color(Id);
    const float Top=H-211;
    if(Compact)
    {
        Rect(W-318,Top,286,29,VMChoiceUI::Panel,.96f);
        Rect(W-318,Top,3,29,C);
        Label(P.SharedReaction?TEXT("SQUAD REACTION"):TEXT("REACTION"),W-306,Top+4,16,C,0,112);
        Label(VMReaction::Name(Id),W-45,Top+3,18,VM::Paper,1,139);
        Rect(W-315,Top+27,283*FMath::Clamp(Left/1.65f,0.f,1.f),2,C);
        return;
    }
    Rect(W-339,Top,307,59,VMChoiceUI::Panel,.96f);
    Rect(W-339,Top,4,59,C);
    Label(P.SharedReaction?TEXT("SQUAD REACTION"):TEXT("REACTION"),W-322,Top+6,15,C);
    Label(VMReaction::Name(Id),W-322,Top+24,23,VM::Paper,0,162);
    Rect(W-147,Top+24,54,25,VMChoiceUI::Well);
    Label(P.Button(VM::PackKey),W-120,Top+26,16,VM::Paper,.5f,47);
    Label(TEXT("Bag"),W-46,Top+26,17,VM::Muted,1,39);
    Rect(W-335,Top+57,303*FMath::Clamp(Left/1.65f,0.f,1.f),2,C);
}

template<class R,class L,class T,class D>
void Guide(const AVMPilot& P,float W,int Id,const R& Rect,const L& Line,const T& Label,const D& Dot)
{
    using namespace VM;
    if(Id<0 || Id>=VMReaction::Count) return;
    const FVMKit& K=P.Kit;
    const FPlan Plan(K,Id);
    const float X=W-680;
    const uint32 C=Color(Id);
    const VMChoiceUI::TPaint UI(Rect,Line,Label,0.f);
    Dot(60,535,5,Mint);
    Label(TEXT("Green dots mark solo reactions. Teammates can land either hit."),77,523,18,Mint,0,563);
    VMLinkPanel::Guide(P,Rect,Line,Label);

    UI.Frame(X,53,620,653,C,false);
    Rect(X,53,184,4,C);
    UI.Spark(X+184,55,8,C);
    Label(TEXT("ELEMENTAL REACTION"),X+29,79,17,C,0,292);
    const float StatusW=Plan.Ready()?123.f:211.f;
    UI.Cap(Plan.Ready()?TEXT("GEAR READY"):TEXT("FIND GEAR OR TEAM UP"),X+590-StatusW,74,StatusW,Plan.Ready()?Mint:Gold,true);
    Label(VMReaction::Name(Id),X+28,111,40,Paper,0,558);
    Label(VMReaction::Effect(Id),X+30,169,20,Paper,0,558);
    Line(X+30,213,X+590,213,C,1,.48f);
    Label(TEXT("Hit the same enemy twice within 3 seconds."),X+30,236,21,Paper,0,558);
    Label(Id==VMReaction::Shatter?TEXT("Start with Cryo. A Kinetic hit breaks the ice."):
        TEXT("Either order works. The first hit starts the timer."),X+30,270,18,Muted,0,558);
    for(int I=0;I<2;++I)
    {
        const int Slot=Plan.Slots[I],Type=Plan.Types[I];
        const float Y=315+I*83;
        UI.Tile(X+30,Y,560,72,VMChoiceUI::Well,9);
        Rect(X+30,Y,4,63,Tints[Type]);
        UI.Cap(FString::FromInt(I+1),X+44,Y+20,34,Tints[Type],true);
        Label(ElementName(Type),X+93,Y+8,17,Tints[Type],0,472);
        const FString Action=Slot<0?FString::Printf(TEXT("Find a %s weapon or ask a teammate"),ElementName(Type)):Move(P,K,Slot);
        Label(Action,X+93,Y+34,21,Slot<0?Gold:Paper,0,472);
    }
    Label(TEXT("YOUR LOADOUT"),X+30,499,16,Ice,0,218);
    Label(TEXT("Fire is listed as Incendiary on guns."),X+589,499,16,Muted,1,328);
    const int Linked=VMLink::Mask(K);
    for(int I=0;I<4;++I)
    {
        const int Type=VMReaction::Element(K,I);
        const float Y=538+38*I;
        UI.Cap(P.Button(VMReaction::Button(I)),X+30,Y-5,86);
        Label(VMReaction::Item(K,I),X+138,Y-2,20,Paper,0,276);
        if(Linked && (!I || (Linked&(1<<I)))) VMLinkPanel::Mark(X+437,Y+10,Tints[Type],Line,.94f);
        Label(ElementName(Type),X+588,Y-1,18,Type<0?Mint:Tints[Type],1,131);
    }
}
}

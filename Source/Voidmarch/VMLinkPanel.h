#pragma once
#include "VMChoiceUI.h"
#include "VMGame.h"
#include "VMLink.h"
#include "VMReaction.h"

namespace VMLinkPanel
{
// A pair of interlocking hexagons remains legible even at the smallest HUD scale.
template<class L>
void Mark(float X,float Y,uint32 C,const L& Line,float Scale=1.f)
{
    for(int Side:{-1,1})
    {
        auto Stroke=[&](float A,float B,float D,float E){
            Line(X+A*Side*Scale,Y+B*Side*Scale,X+D*Side*Scale,Y+E*Side*Scale,C,2.3f*Scale);
        };
        Stroke(2,-3,5,-6);
        Stroke(5,-6,9,-6);
        Stroke(9,-6,13,0);
        Stroke(13,0,9,6);
        Stroke(9,6,5,6);
        Stroke(5,6,2,3);
    }
    Line(X-7*Scale,Y,X+7*Scale,Y,C,2.6f*Scale);
}

inline FString ChargeWith(const AVMPilot& P,int Slots)
{
    FString Action;
    for(int Slot:{1,3}) if(Slots&(1<<Slot))
    {
        Action+=Action.IsEmpty()?TEXT("Use "):TEXT(" or ");
        Action+=P.Button(VMReaction::Button(Slot));
    }
    if(Slots&(1<<2))
    {
        Action+=Action.IsEmpty()?TEXT("Land a hit with "):TEXT(" or hit with ");
        Action+=P.Button(VM::MeleeKey);
    }
    return Action;
}

// Share the notification lane with a reaction. Leave both the class prompt
// and the weapon trait meter in place, even if they trigger on this hit.
template<class R,class L,class T>
bool Field(const AVMPilot& P,float W,float H,bool ShowAmmo,const R& Rect,const L& Line,const T& Label)
{
    using namespace VM;
    const int Id=VMLink::Element(P.Kit);
    if(Id==INDEX_NONE) return false;
    const bool Primed=VMLink::Charged(P);
    const float Left=VMLink::Rest(P);
    if(!ShowAmmo && !Primed && Left<=0) return false;
    const float X=W-318,Y=H-178;
    const uint32 C=Tints[Id];
    const VMChoiceUI::TPaint UI(Rect,Line,Label,0.f);
    UI.Tile(X,Y,286,29,Ink,6,.96f);
    Mark(X+19,Y+14,C,Line,.88f);
    if(Primed)
    {
        UI.Tile(X+34,Y+3,85,23,C,4);
        Label(TEXT("NEXT HIT"),X+76,Y+5,16,VMChoiceUI::Deep,.5f,76);
        Label(FString(Elements[Id])+TEXT("   ")+VMLink::Name(Id),X+277,Y+4,17,Paper,1,149);
    }
    else if(Left>0)
    {
        Label(VMLink::Name(Id),X+39,Y+3,18,C,0,149);
        Label(FString::Printf(TEXT("%.1f s"),FMath::Max(.1f,Left)),X+274,Y+4,17,Paper,1,76);
        Rect(X+6,Y+26,274,3,VMChoiceUI::Edge);
        Rect(X+6,Y+26,274*FMath::Clamp(1.f-Left/VMLink::Cooldown,0.f,1.f),3,C);
    }
    else
    {
        Label(FString(Elements[Id])+TEXT(" link"),X+39,Y+4,17,C,0,103);
        Label(ChargeWith(P,VMLink::Mask(P.Kit)),X+276,Y+5,16,Paper,1,129);
    }
    return true;
}

// Losing a single charge source is different from losing the entire link.
// The roll on a discarded starter can be empty. Always compare the actual kits.
struct FChange
{
    int Old,Next,Before,After;
    FChange(const FVMKit& A,const FVMKit& B)
        :Old(VMLink::Element(A)),Next(VMLink::Element(B)),
        Before(VMLink::Mask(A)),After(VMLink::Mask(B)){}
    bool Visible() const {return Old!=Next || Before!=After;}

    template<class R,class L,class T>
    void Draw(const AVMPilot& P,float X,float Y,float W,float H,const R& Rect,const L& Line,const T& Label) const
    {
        if(!Visible()) return;
        using namespace VM;
        const bool Lost=Next==INDEX_NONE;
        const int Id=Lost?Old:Next;
        const bool Swap=!Lost && Old!=INDEX_NONE && Old!=Next;
        const bool Same=Old==Next;
        const bool Reduced=Same && (Before&~After);
        const uint32 C=Tints[Id],Tone=Lost || Reduced?Red:Swap?Gold:Mint;
        const TCHAR* Verb=Lost?TEXT("LOSE LINK"):Swap?TEXT("SWAP LINK"):Same?
            (Reduced?TEXT("LOSE SOURCE"):TEXT("ADD SOURCE")):TEXT("GAIN LINK");
        const float Mid=Y+.5f*H;
        const VMChoiceUI::TPaint UI(Rect,Line,Label,0.f);
        UI.Tile(X,Y,W,H,VMChoiceUI::Deep,5,.98f);
        UI.Tile(X+2,Y+2,127,H-4,Tone,4,.14f);
        Mark(X+20,Mid,Tone,Line,.85f);
        Label(Verb,X+79,Mid-10,16,Tone,.5f,89);
        Label(VMLink::Name(Id),X+141,Mid-11,18,C,0,124);
        const FString Rule=Swap?FString::Printf(TEXT("Replaces %s. %s"),VMLink::Name(Old),VMLink::Detail(Id)):
            Same?ChargeWith(P,After)+TEXT(" to charge the link."):FString(VMLink::Detail(Id));
        Label(Rule,X+W-11,Mid-10,17,Paper,1,W-286);
    }
};

template<class R,class L,class T>
void Guide(const AVMPilot& P,const R& Rect,const L& Line,const T& Label)
{
    using namespace VM;
    const int Slots=VMLink::Mask(P.Kit);
    const int Id=P.Kit.Arm().Element;
    const uint32 C=Tints[Id];
    const VMChoiceUI::TPaint UI(Rect,Line,Label,0.f);
    UI.Tile(48,559,595,141,VMChoiceUI::Panel,10);
    UI.Tile(48,559,595,41,C,8,.13f);
    Mark(78,580,C,Line,1.18f);
    Label(FString(Elements[Id])+TEXT(" link"),108,567,21,C,0,201);
    Label(VMLink::Name(Id),623,567,21,Paper,1,267);
    if(Slots)
    {
        Label(ChargeWith(P,Slots)+TEXT(" to charge your next gun hit."),68,608,19,Paper,0,555);
        Label(VMLink::Detail(Id),68,638,19,C,0,555);
        Label(FString::Printf(TEXT("Misses keep the charge. Recharge time is %.0f seconds."),VMLink::Cooldown),
            68,668,17,Muted,0,555);
    }
    else
    {
        Label(TEXT("Match your gun's element to ordnance, melee or an active."),68,608,19,Paper,0,555);
        Label(TEXT("At least one matching item must be found during the run."),68,638,18,Muted,0,555);
        Label(FString(TEXT("On a charged hit    "))+VMLink::Detail(Id),68,668,17,C,0,555);
    }
}

template<class R,class L,class T>
void Practice(const AVMPilot& P,int Id,float W,float H,const R& Rect,const L& Line,const T& Label)
{
    using namespace VM;
    FVMKit Sample;
    VMLink::Equip(Sample,Id);
    const uint32 C=Tints[Id];
    const float X=W-678,Y=H-419;
    const VMChoiceUI::TPaint UI(Rect,Line,Label,0.f);
    UI.Frame(X,Y,619,311,C,false);
    Mark(X+49,Y+40,C,Line,1.3f);
    Label(FString(Elements[Id]).ToUpper()+TEXT(" LINK"),X+86,Y+29,18,C,0,304);
    Label(Worlds[Id],X+589,Y+29,18,Muted,1,170);
    Label(VMLink::Name(Id),X+27,Y+58,43,Paper,0,565);
    Label(VMLink::Detail(Id),X+30,Y+117,21,C,0,559);
    Line(X+30,Y+161,X+589,Y+161,C,1,.44f);
    UI.Key(P.Button(CastKey),FString::Printf(TEXT("Use %s to charge the link."),Powers[Sample.Power]),X+30,Y+183,85,551);
    UI.Key(P.Button(FireKey),FString::Printf(TEXT("Shoot an enemy with %s."),Sample.Arm().Name),X+30,Y+225,85,551);
    Label(FString::Printf(TEXT("Misses keep your charge. The link recharges in %.0f seconds."),VMLink::Cooldown),
        X+30,Y+273,17,Muted,0,559);
}
}

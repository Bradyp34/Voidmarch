#pragma once
#include "VMGame.h"
#include "VMBlade.h"

namespace VMBladePanel
{
inline constexpr const TCHAR* Rule=TEXT("This art triggers on parries and every third melee hit.");

inline FString ParryTip(const AVMPilot& P)
{
    if(!(P.PadActive?P.PadBinds:P.Binds)[VM::MeleeKey].IsValid())
        return TEXT("Bind Melee in Settings to parry incoming shots.");
    return FString::Printf(TEXT("Face the shot and press [%s] just before impact to send it back."),*P.Button(VM::MeleeKey));
}

// A brief prompt in the free space between the sight and the warning arcs.
template<class R,class T>
void Prompt(const AVMPilot& P,float X,float Top,const R& Rect,const T& Label)
{
    using namespace VM;
    Rect(X-55,Top,110,24,Ink,.93f);
    Rect(X-55,Top,46,24,Gold,.23f);
    Label(P.Button(MeleeKey),X-32,Top+2,16,Gold,.5f,42);
    Label(TEXT("Parry"),X+23,Top+1,18,Paper,.5f,59);
}

// Leave the shot and class meters in place. Only show melee progress once
// the player has connected, or while swinging. A parry preserves progress.
inline bool Visible(const AVMPilot& P)
{
    return P.ParryFlash>0 || P.ArtFlash>0 || ((P.BladeHits>0 || P.Swing>0) && VMBlade::Enabled(P));
}

template<class R,class T>
void Status(const AVMPilot& P,float X,float Top,const R& Rect,const T& Label)
{
    using namespace VM;
    // A fast follow-up can trigger a second art before the parry flash fades.
    const bool Parried=P.ParryFlash>0 && P.ParryFlash>=P.ArtFlash;
    const bool Released=P.ArtFlash>0 && P.ArtFlash>=P.ParryFlash && P.LastBlade>=0;
    if(Parried && !Released)
    {
        Rect(X-80,Top,160,30,Ink,.91f);
        Label(TEXT("Shot returned"),X,Top+4,18,Mint,.5f,145);
        return;
    }
    const auto& Art=VMBlade::Info(Released?P.LastBlade:P.Kit.Blade);
    const bool Same=!Released || P.LastBlade==P.Kit.Blade;
    const bool Filled=Released && !Parried && !P.BladeHits;
    Rect(X-111,Top,222,30,Ink,.92f);
    Label(Art.Name,X-100,Top+3,18,Art.Color,0,110);
    const FString State=Parried?FString(TEXT("Parried")):Released?FString(TEXT("Triggered")):
        FString::Printf(TEXT("%d / 3"),P.BladeHits);
    Label(State,X+100,Top+4,16,Released?Mint:Paper,1,81);
    if(VMBlade::Enabled(P) && Same)
        for(int I=0;I<3;++I)
            Rect(X-111+I*75,Top+27,72,3,Filled || I<P.BladeHits?Art.Color:0x40536A);
}
}

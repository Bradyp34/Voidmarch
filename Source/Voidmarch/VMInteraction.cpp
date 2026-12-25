#include "VMGame.h"
#include "VMAwaken.h"
#include "VMRange.h"
#include "VMReaction.h"
#include "VMArchive.h"
#include "VMEcho.h"
#include "VMGate.h"
#include "VMJunction.h"
#include "VMArmory.h"
#include "VMControls.h"
#include "VMReward.h"
#include "VMFabricator.h"
#include "VMRedlineShop.h"
#include "VMConversion.h"
#include "VMRouteMap.h"
#include "VMSurge.h"
#include "VMPair.h"
#include "VMBuild.h"
#include "VMLobbyLayout.h"
#include "VMObjective.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameUserSettings.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/KismetSystemLibrary.h"
#include "GameFramework/PlayerController.h"

void AVMPilot::Show_Implementation(int32 Page){Menu(Page);}
void AVMPilot::Menu(int32 Id)
{
    if(Id==VM::Settings && Screen!=VM::Keys)
        FromPage=(Screen==VM::Title || Screen==VM::Pause)?Screen:VM::None;
    Rebinding=SwapWith=-1;
    StickDirection=VolumeDirection=0;
    StickRepeat=VolumeRepeat=0;
    if(Id!=Screen && IsLocallyControlled())
    {
        if(auto* PC=Cast<APlayerController>(Controller))
        {
            PC->bShowMouseCursor=Id!=VM::None;
            if(Id!=VM::None)
            {
                FInputModeGameAndUI UI;
                UI.SetHideCursorDuringCapture(false);
                UI.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
                PC->SetInputMode(UI);
            }
            else
            {
                PC->SetInputMode(FInputModeGameOnly());
                BlockTrigger=true;
            }
        }
    }
    const int32 Previous=Screen;
    if(Previous==VM::ReviewCrew) ReviewedSlots.Reset();
    Screen=Id;
    MenuPointer=FVMMenuPointer();
    First=0;
    Panel=Id==VM::Bench?VMArmory::Overview:0;
    if(Id==VM::Keys && PadActive) Panel=1;
    Selected=0;
    if(Id==VM::Backpack && State && State->Run.Stage==VM::Gate && Kit.Relics)
    {
        const int Current=VMAwaken::Active(Kit);
        Selected=Current>=0?Current:int32(FMath::CountTrailingZeros(uint32(Kit.Relics)));
        First=FMath::Clamp(Selected-4,0,FMath::Max(0,Count()-9));
    }
    if(State && IsLocallyControlled()) State->Lobby.Menu(*this,Previous);
    RoutePreviews.Reset();
    MapSerial=INDEX_NONE;
    if((Id==VM::Shop || Id==VM::Loot || Id==VM::EchoVault || Id==VM::Departure) && State) MapSerial=State->Run.Serial;
    if(Id==VM::Junction && State)
    {
        MapSerial=State->Run.Serial;
        const int Circuit=State->Run.Junction?State->Run.Junction:VMJunction::Choice(*this);
        Selected=Circuit==VMJunction::Overload?1:0;
    }
    if(Id==VM::RouteMap && State)
    {
        MapSerial=State->Run.Serial;
        Selected=Previous==VM::EchoVault?GatePick:Count()==3?1:0;
        for(int I=0;I<Count();++I)
            VMRouteMap::Preview(VMRouteMap::Next(State->Run,I),RoutePreviews.AddDefaulted_GetRef());
    }
    if((Id==VM::RouteMap || Id==VM::Departure) && State)
    {
        const int Voted=VMGate::View(*this).Choice;
        if(Voted>=0) Selected=Voted;
    }
    if(Id==VM::Settings && Previous==VM::Keys) Selected=VMControls::Bindings;
    if(Id==VM::Pause && Previous==VM::Squad) Selected=VM::InspectSquad;
    if(Id==VM::Pause && Previous==VM::Settings) Selected=State && VMRange::Enabled(*State)?1:int(VM::PauseSettings);
    if(Id==VM::Launch && State)
    {
        const auto& R=State->Run;
        Selected=R.CanResume?6:0;
    }
    Modes.Reset(Id==VM::None && Previous!=VM::None);
    if(Id!=VM::None)
    {
        if(State) State->Sound(6,.42f);
        HeldTrigger=WantsSprint=WantsScope=false;
        Grace=JumpBuffer=SprintDelay=0;
        StopJumping();
        if(Controller) Stance(false,false);
        if(GetNetMode()==NM_Standalone)
        {
            CancelDash();
            GetCharacterMovement()->StopMovementImmediately();
        }
    }
}
int32 AVMPilot::Count() const
{
    switch(Screen)
    {
        case VM::Roster:return Panel==0?int(UE_ARRAY_COUNT(VM::Ops)):State?VMArmory::Extras(Progress()).Num():0;
        case VM::Bench:return State?VMArmory::Count(Progress(),Kit,Panel):0;
        case VM::Junction:return 2;
        case VM::EchoVault:return 3;
        case VM::Archive:return Panel==7?3:Panel==6?VMEchoPower::Count:Panel==5?VMArchive::FindCount():VM::ArchiveRows[FMath::Clamp(Panel,0,4)];
        case VM::RouteMap:return State?VMRouteMap::Count(State->Run):0;
        case VM::Launch:return 6+int(State && State->Run.CanResume);
        case VM::Departure:
            return State && State->Run.World<5 && State->Run.World<State->Run.Furthest && !VMObjective::Tour(State)?2:1;
        case VM::Restart:
        case VM::ReviewCrew:return 2;
        case VM::Records:return State?FMath::Max(1,State->History.Num()):1;
        case VM::Loot:return 3;
        case VM::Shop:
            if(Panel==VMRedlineShop::Panel) return PageTabs()>Panel?(Kit.Redline?3:2):0;
            return Panel==2?(State && State->Run.ShortVisit()?4:3):Panel?VMFabricator::Slots:int32(UE_ARRAY_COUNT(VM::Prices));
        case VM::Settings:return Panel?int(VMControls::DisplayRows):int(VMControls::GameplayRows);
        case VM::Keys:return VM::BindCount+1-BindAction(0);
        case VM::Backpack:return Panel==VMBuild::Tabs(Kit)?int(VMReaction::Count):
            Panel==PageTabs()-1?FMath::Max(1,int(FMath::CountBits(uint64(Kit.EchoBank)))):
            Panel?VMBuild::Rows(State->Run,Kit,Panel):int32(UE_ARRAY_COUNT(VM::Artifacts));
        case VM::Pause:return State && VMRange::Enabled(*State)?3:int(VM::PauseRows);
        case VM::Squad:return State?FMath::Min(4,State->Team().Num()):0;
        case VM::Title:return State && VMRange::Enabled(*State)?3:5;
        case VM::JoinLan:return VMLobbyLayout::Room+(State?State->Lobby.Rooms.Num():0);
        case VM::HostLobby:return State && State->Lobby.Mode==FVMLobby::Private?7:5;
        default:return 1;
    }
}
void AVMPilot::Choose(int32 Slot)
{
    if(!State || Screen==VM::None || Slot<0 || Slot>=Count()) return;
    if(Screen==VM::Archive && Panel>=5) return;
    if(Screen==VM::Loot)
    {
        if(!Near(0) || MapSerial!=State->Run.Serial || Kit.Claimed){Menu(VM::None);return;}
        if(!Panel) Act(10+VM::Loot,Slot,FVector::ForwardVector);
        else if(State->Run.BonusCache()) Act(97,MapSerial*4+Slot,FVector::ForwardVector);
        return;
    }
    if(Screen==VM::Shop && Panel==VMRedlineShop::Panel)
    {
        const auto& R=State->Run;
        if(!Near(0) || MapSerial!=R.Serial || R.Stage!=VM::Gate || !R.Cache() || !R.ShortVisit())
        {Menu(VM::None);return;}
        if(Slot!=VMRedlineShop::Toggle)
        {
            if(VMRedlineShop::Offer(R,Kit,Slot)==Kit.Redline){Tell(TEXT("Module already installed"),6);return;}
            if(Kit.Money<VMRedline::Price){Tell(TEXT("More salvage required"),6);return;}
        }
        Act(VMRedlineShop::Action,VMRedlineShop::Code(R,Kit,Slot),FVector::ForwardVector);
        return;
    }
    if(Screen==VM::Shop && Panel==2)
    {
        if(!Near(0) || MapSerial!=State->Run.Serial){Menu(VM::None);return;}
        Act(95,MapSerial*4+VMConversion::Option(State->Run,Slot),FVector::ForwardVector);
        return;
    }
    if(Screen==VM::Junction)
    {
        if(!IsLocallyControlled() || MapSerial!=State->Run.Serial ||
            !VMJunction::Near(*this) || State->Run.Junction){Menu(VM::None);return;}
        Act(94,MapSerial*4+Slot+1,FVector::ForwardVector);
        Menu(VM::None);
        return;
    }
    if(Screen==VM::EchoVault || Screen==VM::RouteMap || Screen==VM::Departure)
    {
        const auto& R=State->Run;
        if(!IsLocallyControlled() || R.Stage!=VM::Gate || MapSerial!=R.Serial || Kit.HP<=0)
        {Menu(VM::None);return;}
        if(VMGate::View(*this).Choice>=0)
        {
            if(Screen==VM::EchoVault) Menu(VM::RouteMap);
            else GateVote(MapSerial,INDEX_NONE,INDEX_NONE);
            return;
        }
        if(!Near(2) && !VMGate::Invited(*this)){Menu(VM::None);return;}
        if(Screen==VM::EchoVault)
        {
            if(!VMEcho::Site(R) || GatePick<0 || GatePick>=VMRouteMap::Count(R)) return;
            const int Trial=Slot==2?INDEX_NONE:VMEcho::Offer(R,Kit,Slot);
            Menu(VM::RouteMap);
            GateVote(MapSerial,GatePick,Trial);
        }
        else if(Screen==VM::RouteMap && VMEcho::Site(R) && Kit.EchoTrial<0)
        {
            GatePick=Slot;
            Menu(VM::EchoVault);
        }
        else GateVote(MapSerial,Slot,INDEX_NONE);
        return;
    }
    if(Screen==VM::Roster && Panel==1)
    {
        Act(10+VM::Roster,100+VMArmory::Extras(Progress())[Slot],Eye->GetForwardVector());
        return;
    }
    if(Screen==VM::Bench)
    {
        if(Panel==VMArmory::Overview){VMArmory::Open(*this,Slot);return;}
        const int Id=VMArmory::Item(Progress(),Kit,Panel,Slot);
        if(Id<0) return;
        const bool Available=VMArmory::Available(Progress(),Kit,Panel,Id);
        Act(10+VM::Bench,Panel*100+Id,Eye->GetForwardVector());
        if(Available || (HasAuthority() && VMArmory::Available(Progress(),Kit,Panel,Id))) VMArmory::Back(*this);
        return;
    }
    if(Screen==VM::Restart)
    {
        if(!HasAuthority() || !IsLocallyControlled() || State->Run.Stage!=VM::Base) return;
        if(Slot==0){Menu(VM::Launch);return;}
        if(!Near(3)){Tell(TEXT("Move closer to Mission launch"),6);return;}
        State->Launch(0,false,true);
        return;
    }
    if(Screen==VM::ReviewCrew)
    {
        if(!HasAuthority() || !IsLocallyControlled() || State->Run.Stage!=VM::Base) return;
        if(Slot==0){Menu(VM::Launch);return;}
        if(!Near(3)){Tell(TEXT("Move closer to Mission launch"),6);return;}
        State->Resume(&ReviewedSlots);
        return;
    }
    if(Screen==VM::JoinLan || Screen==VM::HostLobby)
    {
        State->Lobby.Choose(*this,Slot);
        return;
    }
    if(Screen==VM::Squad){Selected=Slot;return;}
    if(Screen==VM::Title || Screen==VM::Pause)
    {
        const bool Paused=Screen==VM::Pause;
        if(VMRange::Enabled(*State))
        {
            if(Slot==0)
            {
                Menu(VM::None);
                if(!Paused) State->Launch(0,false);
            }
            else if(Slot==1) Menu(VM::Settings);
            else if(Slot==2) UKismetSystemLibrary::QuitGame(this,Cast<APlayerController>(Controller),EQuitPreference::Quit,false);
            return;
        }
        if(Slot==0) Menu(VM::None);
        else if(Paused && Slot==VM::InspectSquad) Menu(VM::Squad);
        else if(Slot==(Paused?int(VM::PauseSettings):1)) Menu(VM::Settings);
        else if(!Paused && Slot==2)
        {
            if(State->Lobby.Mode!=FVMLobby::Offline && State->Team().Num()>1)
                Tell(TEXT("Your squad is here. Guests must leave before you join another game."),6);
            else Menu(VM::JoinLan);
        }
        else if(Slot==(Paused?int(VM::LobbySettings):3))
        {
            if(!HasAuthority()) Tell(TEXT("Only the host can change lobby settings"),6);
            else if(State->Run.Stage!=VM::Base) Tell(TEXT("Change lobby settings in the orbital base"),6);
            else Menu(VM::HostLobby);
        }
        else if(Paused && Slot==VM::ReturnToBase)
        {
            if(!HasAuthority()) State->Lobby.Leave(*this);
            else if(State->Run.Stage==VM::Base) Menu(VM::Title);
            else {Menu(VM::None); Act(90,0,FVector::ForwardVector);}
        }
        else if(Slot==(Paused?int(VM::QuitToDesktop):4))
            UKismetSystemLibrary::QuitGame(this,Cast<APlayerController>(Controller),EQuitPreference::Quit,false);
        return;
    }
    if(Screen==VM::Records){Menu(VM::None);return;}
    if(Screen==VM::Backpack)
    {
        if(Panel==VMBuild::Tabs(Kit)) return;
        if(Panel==PageTabs()-1)
        {
            const int Id=VMEcho::Item(Kit,Slot);
            if(Id!=INDEX_NONE) Act(93,Id+((Kit.Echoes&(1<<Id))?32:0),FVector::ForwardVector);
            return;
        }
        if(Panel)
        {
            const auto O=VMBuild::Option(State->Run,Kit,Panel,Slot);
            if(O.Ready) Act(91,O.Code,FVector::ForwardVector);
            else Tell(State->Run.Stage!=VM::Gate?TEXT("Spend after the squad claims rewards"):TEXT("Check prerequisites and price"),6);
            return;
        }
        if(State->Run.Stage==VM::Gate && Kit.Has(Slot) && VMAwaken::Active(Kit)!=Slot)
            Act(96,Slot,FVector::ForwardVector);
        return;
    }
    if(Screen==VM::Keys)
    {
        if(BindAction(Slot)==VM::BindCount)
        {
            if(Panel) PadBinds=VM::PadDefaults(); else Binds=VM::Defaults();
            SaveKeys();
            Rebinding=-1;
            Tell(Panel?TEXT("Controller defaults restored"):TEXT("Keyboard and mouse defaults restored"),7);
        }
        else Rebinding=BindAction(Slot);
        return;
    }
    if(Screen==VM::Settings)
    {
        if(!Panel)
        {
            switch(Slot)
            {
                case VMControls::MouseRate:Sens=Sens>=.195f?.035f:Sens+.015f;break;
                case VMControls::StickSpeed:StickRate=StickRate>=360?90:StickRate+45;break;
                case VMControls::ADSSpeed:
                    ADSSens=ADSSens>=1.55f?.40f:(FMath::RoundToInt(ADSSens*10)+1)*.1f;
                    break;
                case VMControls::Invert:Modes.InvertY=!Modes.InvertY;break;
                case VMControls::SprintMode:Modes.SprintToggle=!Modes.SprintToggle;break;
                case VMControls::CrouchMode:Modes.CrouchToggle=!Modes.CrouchToggle;break;
                case VMControls::AimMode:Modes.AimToggle=!Modes.AimToggle;break;
                case VMControls::DoubleTap:Modes.DoubleTapDash=!Modes.DoubleTapDash;break;
                case VMControls::Bindings:Menu(VM::Keys);return;
                default:return;
            }
            Modes.Reset();
            SaveKeys();
        }
        else if(Slot==VMControls::Graphics || Slot==VMControls::FrameCap)
        {
            if(auto* Settings=UGameUserSettings::GetGameUserSettings())
            {
                if(Slot==VMControls::Graphics)
                {
                    const int32 Quality=Settings->GetOverallScalabilityLevel();
                    Settings->SetOverallScalabilityLevel(Quality<0?2:(Quality+1)%4);
                }
                else
                {
                    const float Current=Settings->GetFrameRateLimit();
                    float Next=0;
                    for(float Cap:{60.f,90.f,120.f,144.f,165.f,240.f})
                        if(Cap>Current+.01f){Next=Cap;break;}
                    Settings->SetFrameRateLimit(Next);
                }
                Settings->ApplyNonResolutionSettings();
                Settings->SaveSettings();
                if(Slot==VMControls::FrameCap)
                {
                    GConfig->SetBool(TEXT("Voidmarch"),TEXT("CustomRate"),true,GGameUserSettingsIni);
                    GConfig->Flush(false,GGameUserSettingsIni);
                    if(auto* Cap=IConsoleManager::Get().FindConsoleVariable(TEXT("t.MaxFPS")))
                        Cap->Set(Settings->GetFrameRateLimit(),ECVF_SetByCode);
                }
            }
        }
        else
        {
            if(Slot==VMControls::FieldOfView) FOV=FOV>=110?80:FOV+5;
            if(VMControls::IsVolume(Slot))
            {
                float& Gain=Slot==VMControls::Sound?Volume:Music;
                Gain=VMControls::VolumeStep(Gain,1,true);
            }
            if(Slot==VMControls::Motion) Shake=Shake>.9f?0:Shake+.5f;
            if(Slot==VMControls::HudSize) HudScale=HudScale>1.1f?.85f:HudScale+.15f;
            if(Slot==VMControls::Contrast) HighContrast=!HighContrast;
            SaveKeys();
        }
        State->Sound(7,.3f);
        return;
    }
    Act(10+Screen,Slot+Panel*100,Eye->GetForwardVector());
}
bool AVMPilot::Near(int32 I) const
{
    if(!State || !State->Level.Stations.IsValidIndex(I)) return false;
    FVector Point=State->Level.Stations[I]+FVector(0,0,94);
    return FVector::Dist(GetActorLocation(),Point)<295 && State->Clear(Origin(),Point);
}
int32 AVMPilot::Focus() const
{
    const auto& R=State->Run;
    if(VMJunction::Near(*this))
    {
        const FVector To=VMJunction::Location(*State)+FVector(0,0,116)-Origin();
        if(To.Size2D()<135 || (To.GetSafeNormal()|Eye->GetForwardVector())>.35f) return VMJunction::FocusId;
    }
    int32 Best=-1;
    float Score=-1;
    for(int32 I=0;I<State->Level.Stations.Num();I++)
    {
        if(!Near(I)) continue;
        if(R.Stage==VM::Reward && (I!=0 || Kit.Claimed)) continue;
        if(R.Stage==VM::Gate && I!=2 && !(I==0 && R.Cache())) continue;
        if(R.Stage!=VM::Reward && R.Stage!=VM::Base && R.Stage!=VM::Gate) continue;
        FVector To=State->Level.Stations[I]+FVector(0,0,100)-Origin();
        float Dot=To.GetSafeNormal()|Eye->GetForwardVector();
        if(Dot<.36f && To.Size2D()>123) continue;
        float Value=1.f+Dot-To.Size()/350;
        if(Value>Score){Score=Value;Best=I;}
    }
    return Best;
}
void AVMPilot::Interact()
{
    for(auto* P:State->Team()) if(P!=this && P->Kit.HP<=0 && FVector::Dist(P->GetActorLocation(),GetActorLocation())<230)
    {Act(7,0,FVector::ForwardVector);return;}
    int32 I=Focus();
    if(I<0)
    {
        int32 Id=NearestDrop();
        if(Id>=0) Act(9,Id,FVector::ForwardVector);
        else if(VMGate::Invited(*this)) Menu(State->Run.Departure()?VM::Departure:VM::RouteMap);
        return;
    }
    if(State->Run.Stage==VM::Base) Menu(I+1);
    else if(I==VMJunction::FocusId) Menu(VM::Junction);
    else if(State->Run.Stage==VM::Reward) Menu(VM::Loot);
    else if(I==0) Menu(VM::Shop);
    else Menu(State->Run.Departure()?VM::Departure:VM::RouteMap);
}
void AVMPilot::Act_Implementation(int32 Action,int32 Value,FVector_NetQuantizeNormal Dir)
{
    if(!State || !Controller) return;
    auto& R=State->Run;
    if(Action==90)
    {
        if(!IsLocallyControlled()){Tell(TEXT("Host controls return to base"),6);return;}
        if(R.Stage==VM::Base) return;
        State->EnterBase();
        return;
    }
    if(Kit.HP<=0 || R.Stage>=VM::Lost) return;
    if(Action==91){VMBuild::Choose(*this,Value);return;}
    if(Action==93){VMEcho::Toggle(*this,Value);return;}
    if(Action==94){VMJunction::Commit(*this,Value);return;}
    if(Action==96){VMAwaken::Choose(*this,Value);return;}
    if(Action==95){VMConversion::Equip(*this,Value);return;}
    if(Action==VMRedlineShop::Action){VMRedlineShop::Purchase(*this,Value);return;}
    if(Action==8){Rescue.Reset(); Revive=0;return;}
    if(Action==7)
    {
        for(auto* P:State->Team()) if(P!=this && P->Kit.HP<=0 && FVector::Dist(P->GetActorLocation(),GetActorLocation())<235)
        {Rescue=P;Revive=0;return;}
        return;
    }
    if(Action==9)
    {
        if(Value>0 && R.Stage!=VM::Base) State->TryDrop(this,Value);
        return;
    }
    if(Action<5)
    {
        if(Action<0 || (R.Stage==VM::Base && Action>1) || (R.Countdown>0 && Action!=1)) return;
        FVector D=Dir.GetSafeNormal();
        if(D.IsNearlyZero() || (!IsLocallyControlled() && (D|GetControlRotation().Vector())<.80)) return;
        if(Action==0) Shoot(D);
        if(Action==1 && Kit.Ammo<Kit.MaxAmmo() && Reload<=0 && Swing<=0 && !Casting())
        {
            Reload=Kit.ReloadTime();
            Scoped=false;
            ReloadGun=-1;
        }
        if(Action>=2) UseSkill(Action,D);
        return;
    }
    const bool Extra=Action==97;
    if(Extra)
    {
        if(!R.BonusCache() || Value<0 || Value/4!=R.Serial || Value%4>=3) return;
        Action=10+VM::Loot;
        Value%=4;
    }
    if(Value<0 || Value>499 || Action<10 || Action>10+VM::Shop) return;
    const int32 Page=Action-10;
    if(Page==VM::Loot && R.Stage==VM::Reward && Near(0) && !Kit.Claimed)
    {
        if(Value>=3) return;
        // Resolve only the chosen slot on the host. No item or stat supplied
        // by the client is trusted. Preserve the exact equipment being traded.
        const auto Hand=VMReward::Deal(ViewRun(),Kit);
        const auto Card=Extra?VMReward::BonusHand(ViewRun(),Kit)[Value]:Hand[Value];
        auto Chosen=Kit;
        if(!VMReward::Apply(Card,Chosen)) return;
        if(Card.Kind==VMReward::EKind::Gun) State->DiscardGun(this);
        else if(Card.Kind==VMReward::EKind::Spell || Card.Kind==VMReward::EKind::Grenade || Card.Kind==VMReward::EKind::Melee)
        {
            FVMDrop Old;
            if(Card.Kind==VMReward::EKind::Melee){Old.Blade=Kit.Blade; Old.Roll=Kit.BladeRoll; VMBlade::Reset(*this);}
            else {Old.Power=Kit.Power; Old.Roll=Kit.PowerRoll;}
            State->AddDrop(Old,GetActorLocation()+GetActorRightVector()*62);
        }
        const FString Label=VMReward::Name(Card,Kit);
        int SeenSurge=INDEX_NONE;
        for(const auto& Offer:Hand) if(Offer.Kind==VMReward::EKind::Surge) SeenSurge=Offer.Id;
        VMBuild::Earn(ViewRun(),Chosen,SeenSurge);
        Kit=Chosen;
        Kit.Ammo=Kit.MaxAmmo();
        Kit.Claimed=true;
        Reload=0;
        Show(VM::None);
        const bool Linked=Card.Kind==VMReward::EKind::Surge && VMSurge::Evolved(Kit,Card.Id);
        const FString Title=Linked?FString::Printf(TEXT("Combo ready   /   %s"),VMPair::Info(Card.Id/2).Name):Label;
        Tell(Title+FString::Printf(TEXT("    /    +%d insight    /    Open bag to spend"),R.InsightPay()),7);
        ForceNetUpdate();
        return;
    }
    if(Page==VM::Shop && IsLocallyControlled() && Screen==VM::Shop && Panel==VMRedlineShop::Panel) return;
    if(Page==VM::Shop && Value>=100)
    {
        VMFabricator::Purchase(*this,Value-100);
        return;
    }
    if(Page==VM::Shop && R.Stage==VM::Gate && R.Cache() && Near(0) && Value<8)
    {
        if(Value==6 && Kit.HP>=Kit.MaxHP()){Tell(TEXT("Already at full health"),6);return;}
        if(Value==7 && Skill<=0 && Grenade<=0 && Swing<=0){Tell(TEXT("Abilities already ready"),6);return;}
        const int32 Cost=Kit.Price(Value);
        if(Kit.Money<Cost){Tell(TEXT("More salvage required"),6);return;}
        Kit.Money-=Cost;
        Kit.ShopSpent+=Cost;
        if(Value==3) ++Kit.CycleBuys;
        if(Value==4) ++Kit.DamageBuys;
        if(Value<6) ++Kit.Purchases;
        VMFabricator::Tune(Kit,Value);
        if(Value==7) Skill=Grenade=Swing=0;
        State->Save(true);
        Tell(TEXT("Upgrade applied"),7);
        return;
    }
    if(R.Stage!=VM::Base || Page<VM::Roster || Page>VM::Launch) return;
    if(!Near(Page-1))
    {
        Tell(Page==VM::Launch?TEXT("Move closer to Mission launch"):TEXT("Move closer to the terminal"),6);
        return;
    }
    if(Page==VM::Launch)
    {
        if(!IsLocallyControlled()){Tell(TEXT("Host controls deployment"),6);return;}
        if(Value>6 || (Value==6 && !R.CanResume)) return;
        if(Value>0 && Value<6 && !VMObjective::Tour(State))
        {
            Tell(Value>R.Furthest?FString::Printf(TEXT("Defeat the boss at stop %d"),Value):
                FString(TEXT("Launch from stop 1. Your destination is automatic.")),6);
            return;
        }
        if(Value==0 && R.CanResume){Menu(VM::Restart);return;}
        State->Launch(Value,Value==6);
        return;
    }
    if(Participant.IsEmpty()) return;
    if(Page==VM::Roster)
    {
        if(Value<int32(UE_ARRAY_COUNT(VM::Ops)))
        {
            if((Progress().Unlocked&(1<<Value))==0){Tell(TEXT("Unlock this operator in the Archive"),6);return;}
            const auto& Op=VM::Ops[Value];
            if(Kit.Op!=Value) Kit.Trait=Kit.Alt=0;
            Kit.Op=Value; Kit.Gun=Op.Gun; Kit.Power=Op.Power; Kit.Blade=Op.Blade; Kit.HP=Op.HP;
            FireTimer=Reload=0;
            Kit.Ammo=Kit.MaxAmmo();
            Show(VM::None);
            Tell(Op.Name,7);
        }
        else if(Value>=100 && Value<104)
        {
            const int32 I=Value-100;
            if(!(Progress().PerkMask&(1<<I))){Tell(TEXT("Unlock this augment in the Archive"),6);return;}
            Kit.Perk=Kit.Perk==I?-1:I;
            Tell(Kit.Perk<0?TEXT("Augment removed"):TEXT("Augment equipped"),7);
        }
        else if(Value>=104 && Value<108)
        {
            const int32 I=Value-104;
            if(!EquipFinish(I)) return;
            State->Save(false);
            Tell(VM::Coats[I],7);
        }
        return;
    }
    if(Page==VM::Bench)
    {
        const int Part=Value/100,Id=Value%100;
        if((Part==VMArmory::Active || Part==VMArmory::Passive) && Id<2)
        {
            VMArchive::Equip(*this,(Part==VMArmory::Passive?2:0)+Id);
            return;
        }
        if(!VMArmory::Available(Progress(),Kit,Part,Id))
        {
            Tell(TEXT("Unlock this equipment in the Archive"),6);
            return;
        }
        if(Part==VMArmory::Gun)
        {
            Kit.Gun=Id; Kit.Ammo=Kit.MaxAmmo();
            FireTimer=Reload=0;
        }
        else if(Part==VMArmory::Blade) Kit.Blade=Id;
        else if(Part==VMArmory::Ordnance) Kit.Power=Id;
        else return;
        ForceNetUpdate();
        Tell(TEXT("Loadout updated"),7);
        return;
    }
    if(Page==VM::Archive) Buy(Value/100,Value%100);
}

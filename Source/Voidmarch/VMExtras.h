#pragma once
#include "CoreMinimal.h"
#include "VMData.h"
#include "InputCoreTypes.h"

namespace VM
{
// The loopback harness skips the title and saves and drives both peers.
// A packaged Shipping game must never interpret its command line switch.
inline bool NetCheck()
{
#if UE_BUILD_SHIPPING
    return false;
#else
    static const bool Enabled=FParse::Param(FCommandLine::Get(),TEXT("VMNetCheck"));
    return Enabled;
#endif
}

struct FArtifact
{
    const TCHAR* Name;
    const TCHAR* Benefit;
    uint32 Color;
};
inline constexpr FArtifact Artifacts[]={
 {TEXT("Siphon"),TEXT("Gain 5 shield on a kill"),0xFE7089},
 {TEXT("Arc web"),TEXT("Weak hits arc to a second enemy"),0x6FE4FF},
 {TEXT("Spare fuse"),TEXT("Kills recharge ordnance by 1.2s"),0xFFC273},
 {TEXT("Flash frost"),TEXT("Fresh magazines freeze the first target"),0x99EEFF},
 {TEXT("Starling"),TEXT("Gain a burst of speed after a kill"),0xFFE575},
 {TEXT("Second heart"),TEXT("Survive one lethal hit with 35 HP"),0xFA6376},
 {TEXT("Reactor"),TEXT("Every fifth kill triggers a blast"),0xFF723C},
 {TEXT("Bounty"),TEXT("Earn 1 more salvage per kill"),0xFAE343},
 {TEXT("Carapace"),TEXT("Take 15% less damage"),0x8BF9CA},
 {TEXT("Split core"),TEXT("Weak hits deal 30% extra damage"),0xBC9DF8},
 {TEXT("Rewind"),TEXT("A melee kill instantly readies your tactical"),0xADD0FC},
 {TEXT("Ion leech"),TEXT("Breaking a shield grants two seconds of guard"),0x72F3EC}
};
inline constexpr const TCHAR* Traits[]={
 TEXT("Plated kit   /   16% less damage"),TEXT("First shield   /   15 shield at fight start"),
 TEXT("Light frame   /   faster sprint recovery"),TEXT("Heat sink   /   stronger incendiary hits"),
 TEXT("Rift core   /   void siphons tactical time"),TEXT("Reactive plate   /   16% less damage"),
 TEXT("Hard shell   /   shock breaks shields faster"),TEXT("Insulated   /   frost lasts longer"),
 TEXT("Null cloak   /   brief guard on void kills"),TEXT("Synchronized   /   melee restores ammo"),
 TEXT("Field graft   /   3 shield per kill"),TEXT("Eagle eye   /   tighter spread"),
 TEXT("Momentum   /   energy on kill"),TEXT("Heavy rig   /   16% less damage")
};
inline constexpr const TCHAR* Augments[]={TEXT("Prospector   /   Start with 45 salvage"),TEXT("Combat rig   /   12% more damage"),TEXT("Bandolier   /   20% more rounds"),TEXT("Flux relay   /   25% stronger ordnance")};
inline constexpr const TCHAR* Coats[]={TEXT("Factory"),TEXT("Solar brass"),TEXT("Ice glass"),TEXT("Orchid")};
inline constexpr uint32 Paint[]={0,0xEAAA3F,0x74E7DD,0xAF86FF};
enum EBind { Forward,Backward,Left,Right,JumpKey,SprintKey,CrouchKey,FireKey,AimKey,ReloadKey,UseKey,MeleeKey,CastKey,SkillKey,MapKey,PackKey,DashKey,BindCount };
inline constexpr const TCHAR* BindLabels[]={TEXT("Forward"),TEXT("Back"),TEXT("Left"),TEXT("Right"),TEXT("Jump"),TEXT("Sprint"),TEXT("Crouch"),TEXT("Shoot"),TEXT("Aim"),TEXT("Reload"),TEXT("Interact"),TEXT("Melee"),TEXT("Ordnance"),TEXT("Tactical"),TEXT("Field map"),TEXT("Inventory"),TEXT("Dash")};
static_assert(UE_ARRAY_COUNT(BindLabels)==BindCount);
inline TArray<FKey> Defaults()
{
    return {EKeys::W,EKeys::S,EKeys::A,EKeys::D,EKeys::SpaceBar,EKeys::LeftShift,EKeys::C,EKeys::LeftMouseButton,EKeys::RightMouseButton,EKeys::R,EKeys::E,EKeys::F,EKeys::Q,EKeys::V,EKeys::Tab,EKeys::I,EKeys::LeftAlt};
}
inline TArray<FKey> PadDefaults()
{
    // Movement uses the analog stick, leaving every face button assignable.
    return {FKey(),FKey(),FKey(),FKey(),EKeys::Gamepad_FaceButton_Bottom,EKeys::Gamepad_LeftThumbstick,
        EKeys::Gamepad_FaceButton_Right,EKeys::Gamepad_RightTrigger,EKeys::Gamepad_LeftTrigger,
        EKeys::Gamepad_FaceButton_Left,EKeys::Gamepad_FaceButton_Top,EKeys::Gamepad_RightThumbstick,
        EKeys::Gamepad_LeftShoulder,EKeys::Gamepad_RightShoulder,EKeys::Gamepad_Special_Left,EKeys::Gamepad_DPad_Up,EKeys::Gamepad_DPad_Down};
}
// Archive rows skip the starter inventory without renumbering saved IDs.
inline constexpr int ArchiveRows[]={12,22,13,4,3};
inline constexpr int GunId(int I){return I<2?I+1:I+2;}
inline constexpr int PowerIndex(int I){return I<9?I-2:I-1;}
inline int32 Price(int32 Panel,int32 ID)
{
    if(Panel==0) return ID<2?3+ID:7+ID;
    if(Panel==1) return ID<2?2+ID:4+ID/2;
    if(Panel==2) return ID<2 || ID==3 || ID==4?2:5+ID/2;
    return Panel==3?5+ID*3:1;
}
inline FString UnlockName(int32 P,int32 I)
{
    if(P==0)return Ops[I+2].Name;
    if(P==1)return Guns[GunId(I)].Name;
    if(P==2)return I<3?Blades[I+2]:Powers[PowerIndex(I)];
    if(P==3)return Augments[I];
    return Coats[I+1];
}
}

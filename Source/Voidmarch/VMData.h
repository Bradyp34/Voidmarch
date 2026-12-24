#pragma once
#include "CoreMinimal.h"
namespace VM
{
enum EStage : int32 { Base, Fight, Reward, Gate, Lost, Extracted };
enum EScreen : int32 { None, Roster, Bench, Archive, Launch, Records, Settings, Loot, Pause, Shop, Title, Keys, Backpack, JoinLan, ReviewCrew, Departure, Restart, Squad, RouteMap, HostLobby, EchoVault, Junction };
enum EPauseRow { ResumePlay, InspectSquad, PauseSettings, LobbySettings, ReturnToBase, QuitToDesktop, PauseRows };
enum EElement : int32 { Kinetic, Shock, Heat, Cold, Toxic, Void };
inline constexpr uint32 Ink=0x101326, Paper=0xFFF5DC, Ice=0x66E3D3, Muted=0xB5B6CF, Gold=0xFFBF59, Red=0xFF766D, Mint=0x87F2B4;
inline constexpr uint32 Tints[]={0x65CCFF,0xF9DC73,0xFF8547,0x8CFAF9,0xB0F255,0xD293FF};
inline constexpr const TCHAR* Worlds[]={TEXT("Earth"),TEXT("Luna"),TEXT("Mars"),TEXT("Europa"),TEXT("Asteroid Belt"),TEXT("Outer Ruins")};
inline constexpr const TCHAR* Stations[]={TEXT("Operators"),TEXT("Armory"),TEXT("Archive"),TEXT("Mission launch"),TEXT("Records"),TEXT("Settings")};
inline constexpr uint32 StationColors[]={Ice,Gold,Mint,0xFF9045,0xB1AAFF,0xB9E3FF};
inline constexpr const TCHAR* Paths[]={TEXT("Easy"),TEXT("Medium"),TEXT("Hard"),TEXT("Boss gate"),TEXT("Depot raid"),TEXT("Extract")};
inline constexpr uint32 PathColors[]={Mint,Ice,Red,Gold,0xC586FF,Gold};
inline constexpr const TCHAR* Elements[]={TEXT("Kinetic"),TEXT("Shock"),TEXT("Incendiary"),TEXT("Cryo"),TEXT("Corrosive"),TEXT("Void")};
inline constexpr const TCHAR* Prefix[]={TEXT(""),TEXT("Overclocked "),TEXT("Stabilized "),TEXT("High-capacity "),TEXT("Volatile "),TEXT("Quickdraw ")};
inline constexpr const TCHAR* Blades[]={TEXT("Chainblade"),TEXT("Grav hammer"),TEXT("Volt spear"),TEXT("Rime pike"),TEXT("Null cleaver")};
// Power IDs are stored in player profiles and suspended expeditions. Append only.
inline constexpr const TCHAR* Powers[]={
    TEXT("Shatter grenade"),TEXT("Arc grenade"),TEXT("Ember sigil"),TEXT("Cryo prism"),
    TEXT("Venom bloom"),TEXT("Gravity well"),TEXT("Rift anchor"),TEXT("Mender glyph"),
    TEXT("Glacier grenade"),TEXT("Singularity grenade"),TEXT("Thunder lance"),TEXT("Solar eruption")
};
inline constexpr bool IsGrenade(int32 P){return P==0 || P==1 || P==8 || P==9;}
inline constexpr int32 PowerElements[]={Kinetic,Shock,Heat,Cold,Toxic,Void,Void,INDEX_NONE,Cold,Void,Shock,Heat};
static_assert(UE_ARRAY_COUNT(PowerElements)==UE_ARRAY_COUNT(Powers));
struct FArm {const TCHAR* Name; int32 Family,Element,Clip; float Impact,Period,Load,Spread,Recoil; int32 Lanes;};
inline constexpr FArm Guns[]={
 {TEXT("Pulse rifle"),0,Kinetic,32,27,.092f,1.43f,.98f,.46f,1},
 {TEXT("Splitbarrel"),1,Heat,7,20,.62f,1.82f,5.8f,2.4f,9},
 {TEXT("Railcaster"),2,Shock,6,166,.70f,1.67f,.32f,1.94f,1},
 {TEXT("Spore needler"),3,Toxic,42,9,.094f,1.46f,2.6f,.37f,3},
 {TEXT("Rift beam"),4,Void,64,14,.055f,1.78f,.48f,.13f,1},
 {TEXT("Cinderburst"),5,Heat,4,155,.87f,2.03f,.87f,2.83f,1},
 {TEXT("Arc Splitter"),1,Shock,8,17,.52f,1.67f,5,2.2f,10},
 {TEXT("Frostline lance"),2,Cold,8,121,.49f,1.55f,.26f,1.35f,1},
 {TEXT("Hailstorm"),3,Cold,52,8,.073f,1.57f,2.4f,.37f,3},
 {TEXT("Lodestar"),2,Void,5,235,.83f,2.03f,.27f,2.28f,1},
 {TEXT("Frostbite"),1,Cold,6,19,.63f,1.63f,5.3f,2.4f,10},
 {TEXT("Mireburst"),1,Toxic,8,22,.59f,1.78f,6.4f,2.2f,8},
 {TEXT("Parallax"),0,Void,40,15,.114f,1.47f,1.32f,.47f,2},
 {TEXT("Moonshot DMR"),0,Shock,16,69,.215f,1.58f,.56f,.94f,1},
 {TEXT("Cobalt Arc"),0,Shock,48,21,.074f,1.62f,1.21f,.41f,1},
 {TEXT("Magnetar"),0,Void,36,8,.106f,1.54f,3.2f,.61f,4},
 {TEXT("Stormcell"),5,Shock,5,41,.85f,2.12f,3.8f,2.8f,5},
 {TEXT("Aurora"),0,Cold,39,11,.112f,1.66f,1.6f,.5f,3},
 {TEXT("Axiom Saw"),0,Kinetic,90,25,.079f,2.52f,2.4f,.76f,1},
 {TEXT("Venom SMG"),3,Toxic,48,7,.067f,1.38f,2.8f,.46f,3},
 {TEXT("Glassvine"),0,Toxic,30,28,.096f,1.17f,.81f,.4f,1},
 {TEXT("Slagburst"),0,Heat,27,17,.16f,1.56f,1.44f,.91f,3},
 {TEXT("Quakecoil"),5,Kinetic,4,192,.94f,1.96f,.7f,2.64f,1},
 {TEXT("Storm railcaster"),2,Shock,5,218,.84f,1.87f,.23f,2.2f,1}
};
struct FOperator { const TCHAR* Name; const TCHAR* Trait; const TCHAR* Skill; int32 Gun,Blade,Power; float HP,Speed; };
inline constexpr FOperator Ops[]={
 {TEXT("Vanguard"),TEXT("Plated kit"),TEXT("Breach pulse"),0,0,0,140,1},
 {TEXT("Mender"),TEXT("Field medic"),TEXT("Restore pulse"),3,1,7,115,1},
 {TEXT("Strider"),TEXT("Light frame"),TEXT("Quick cycle"),2,2,1,100,1.18f},
 {TEXT("Pyre"),TEXT("Heat sink"),TEXT("Ignition rush"),1,0,2,125,1.05f},
 {TEXT("Catalyst"),TEXT("Rift core"),TEXT("Rift sync"),4,4,5,110,1.06f},
 {TEXT("Aegis"),TEXT("Reactive plating"),TEXT("Shield field"),2,1,7,162,.96f},
 {TEXT("Sentinel"),TEXT("Hard shell"),TEXT("Chain surge"),23,2,1,150,.99f},
 {TEXT("Rime"),TEXT("Insulated"),TEXT("Ice storm"),7,2,1,119,1.08f},
 {TEXT("Vesper"),TEXT("Null cloak"),TEXT("Void pull"),4,4,5,112,1.13f},
 {TEXT("Vector"),TEXT("Synchronized"),TEXT("Surge"),6,2,5,110,1.16f},
 {TEXT("Warden"),TEXT("Field graft"),TEXT("Mending spores"),20,1,4,133,1.03f},
 {TEXT("Harrier"),TEXT("Eagle eye"),TEXT("Rapid focus"),13,2,6,109,1.14f},
 {TEXT("Relay"),TEXT("Momentum"),TEXT("Freeze pulse"),8,3,3,105,1.22f},
 {TEXT("Bastion"),TEXT("Heavy rig"),TEXT("Iron tide"),18,1,5,176,.91f}
};
inline constexpr const TCHAR* Upgrades[]={TEXT("Magazine   +15%"),TEXT("Handling   +15%"),TEXT("Reload speed   +14%"),TEXT("Cycle speed   +7%"),TEXT("Damage   +8%"),TEXT("Payload   +25%"),TEXT("Heal   +60 HP"),TEXT("Reset cooldowns")};
inline constexpr int32 Prices[]={46,46,48,76,76,56,35,30};
inline constexpr const TCHAR* Bosses[]={TEXT("Brood Matriarch"),TEXT("Apex Bulwark"),TEXT("Spore Sovereign"),TEXT("Phase Stalker"),TEXT("Iron Harvester"),TEXT("Null Oracle"),TEXT("Venom Maw"),TEXT("Storm Bastion"),TEXT("Solar Warder"),TEXT("Frostglass Prowler"),TEXT("Quake Regent"),TEXT("Rift Choir")};
inline constexpr const TCHAR* Families[]={TEXT("Pulse"),TEXT("Scatter"),TEXT("Piercing"),TEXT("Needles"),TEXT("Beam"),TEXT("Explosive")};
}

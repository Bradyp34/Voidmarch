#pragma once

#include "VMTravel.h"
#include "VMMove.h"

// Family is one-based on the wire so zero can preserve the old campaign,
// practice targets and player-authored fixtures. Keep the roster in save ID order.
namespace VMFamily
{
    struct FLeader
    {
        const TCHAR* Name;
        uint8 Body;
        uint8 Mantle;
        VMNav::EMove Follow;
        VMNav::EMove Enraged;
    };

    struct FClan
    {
        const TCHAR* Names[3];
        const TCHAR* Prefix;
        uint32 Hide,Shell,Trim,Bone,Light;
        VMNav::EMove Talent;
        uint8 Bearer;
        FLeader Leaders[2];
    };

    namespace Roster
    {
        using namespace VMNav;
        inline constexpr FClan Clans[]={
            // Earth. A burrower drives players toward a thorn wall. The
            // matriarch stays back and peppers escape routes with spores.
            {{TEXT("Bramble mite"),TEXT("Root guard"),TEXT("Sporepod")},TEXT("Briar"),
                0x26152E,0x903443,0xD14D30,0xFFCC82,0xACFF4A,Briars,1,
                {{TEXT("Thornback"),1,0,Rush,Undertow},{TEXT("Spore Matriarch"),2,2,Garden,Volley}}},
            // Luna
            {{TEXT("Lunar hound"),TEXT("Basalt ox"),TEXT("Umbra eye")},TEXT("Lunar"),
                0x211341,0x624091,0x9D98DC,0xD8F3FF,0xFF6FAB,Moonfall,2,
                {{TEXT("Eclipse Hound"),0,1,Leap,Gravity},{TEXT("Pale Oracle"),2,3,Gravity,Scatter}}},
            // Mars
            {{TEXT("Sirocco"),TEXT("Slag ram"),TEXT("Cinder eye")},TEXT("Ash"),
                0x141D2B,0x225368,0x3EA4A1,0xFFE5A0,0xFF6335,SunLanes,1,
                {{TEXT("Iron Caliph"),1,3,Quake,Furnace},{TEXT("Dune Reaper"),0,2,WingCut,Trail}}},
            // Europa
            {{TEXT("Ice lynx"),TEXT("Floe ox"),TEXT("Rime moth")},TEXT("Frost"),
                0x2C163A,0x80316A,0xD8628A,0xF4CEFF,0x67F6FF,IceFan,2,
                {{TEXT("Hoarfrost"),2,1,Lance,Stitch},{TEXT("Glacier Jaw"),0,3,Leap,Sting}}},
            // Belt
            {{TEXT("Rivet mite"),TEXT("Ore crusher"),TEXT("Salvager")},TEXT("Alloy"),
                0x291924,0x8A4724,0xF9A02B,0xFFF0BA,0xFFE955,RailCross,2,
                {{TEXT("Pile Driver"),1,0,Stampede,Drill},{TEXT("Rail Marshal"),2,1,Rail,Lance}}},
            // Ruins
            {{TEXT("Rift blade"),TEXT("Gatekeeper"),TEXT("Chanter")},TEXT("Null"),
                0x13193A,0x254994,0x459ACA,0xB7F6FF,0xD096FF,RuneSeal,1,
                {{TEXT("The Last Warden"),1,1,Gravity,Quake},{TEXT("Choir of Ash"),2,3,Star,Stitch}}},
            // Deimos
            {{TEXT("Fracture"),TEXT("Tomb guard"),TEXT("Rift wisp")},TEXT("Rift"),
                0x240F2E,0x592259,0xB655CF,0xFFD39D,0xFF72F5,RiftTide,0,
                {{TEXT("Vesper"),0,2,Leap,Scissor},{TEXT("The Hollow Moon"),1,1,Undertow,Stampede}}},
            // Io
            {{TEXT("Sinter tick"),TEXT("Kiln ox"),TEXT("Lava lily")},TEXT("Kiln"),
                0x2D1A29,0x71262D,0xFA4925,0xFFCB64,0xFFF231,Caldera,2,
                {{TEXT("Sulfur Regent"),2,2,Furnace,Star},{TEXT("Basalt King"),1,3,Drill,Erupt}}},
            // Titan
            {{TEXT("Tar lurker"),TEXT("Reef ogre"),TEXT("Pitch eel")},TEXT("Tar"),
                0x0A2226,0x195545,0x66A750,0xFFC672,0xC1FF21,TarWave,1,
                {{TEXT("Bog Leviathan"),1,2,Undertow,Drill},{TEXT("The Drowned Eye"),2,0,Scatter,Garden}}},
            // Neptune
            {{TEXT("Volt skate"),TEXT("Squall ram"),TEXT("Arc jelly")},TEXT("Arc"),
                0x18102D,0x493187,0x3875F6,0xCCFDFF,0x60FFFF,StormFork,2,
                {{TEXT("Breaker Ray"),0,3,WingCut,Rush},{TEXT("Tempest Crown"),2,1,Stitch,Rail}}}
        };
        static_assert(UE_ARRAY_COUNT(Clans)==VMTravel::Count);
        static_assert([]{
            for(const auto& Entry:Clans)
                if(Entry.Leaders[0].Body==Entry.Leaders[1].Body || Entry.Talent<Briars ||
                   Entry.Talent>=MoveCount || Entry.Bearer>2) return false;
            return true;
        }());
    }

    inline uint8 At(int32 Destination)
    {
        return Destination>=0 && Destination<VMTravel::Count?uint8(Destination+1):0;
    }
    inline const FClan* Find(uint8 Family)
    {
        return Family>0 && Family<=VMTravel::Count?&Roster::Clans[Family-1]:nullptr;
    }
    inline bool Second(const FClan& Clan,int32 Body){return Clan.Leaders[1].Body==Body;}
}

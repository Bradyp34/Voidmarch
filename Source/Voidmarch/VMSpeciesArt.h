#pragma once
#include "CoreMinimal.h"

struct FVMesh;

namespace VMSpecies
{
    // The swatches are sRGB. Finish unlocks replace armor paint only.
    struct FPalette {uint32 Armor,Trim,Glow,Skin;};
    inline constexpr FPalette Palette[]={
        {0xE8D5AF,0xD36536,0x58EBF7,0x8092A7}, // Vanguard
        {0xE8FFF1,0x239D89,0x62FFBE,0xFFA4A7}, // Mender
        {0x295872,0xF5A442,0x59E6F7,0x343957}, // Strider
        {0x563043,0xE89334,0xFF7625,0xD74C2C}, // Pyre
        {0x49396B,0xD396E7,0xDA77FF,0x6ECAC8}, // Catalyst
        {0x247B79,0xF2B755,0x6CDFFF,0xA4BF70}, // Aegis
        {0x477EB0,0xF2EBDD,0x69CDFF,0x2D4B69}, // Sentinel
        {0xB5D5EF,0x456D97,0x8DFAFF,0xF7F1E5}, // Rime
        {0x694B87,0xE0739E,0xBA86FF,0x524668}, // Vesper
        {0xBCCC3F,0x244D51,0xFFDC46,0x48AD74}, // Vector
        {0x407355,0xB1D550,0xA1FF84,0x9D593A}, // Warden
        {0xBE6744,0xF4C675,0xFFD75A,0x725345}, // Harrier
        {0x48ABC9,0xE37266,0x5DEAFD,0xD8E7EF}, // Relay
        {0xAF8155,0xEBC887,0x75B2FF,0x504E5B}  // Bastion
    };

    // Relative to the solved hip. Torso height and face size are cosmetic.
    struct FProportions { double Hip,HeadSize,HeadZ; };
    inline constexpr FProportions Proportions[]={
        {-4,1.09,70}, {-14,1.24,72}, {3,1.04,72}, {0,1.07,72},
        {0,1.13,72}, {-12,1.16,70}, {-4,1.19,71}, {3,1.04,74},
        {2,1.05,73}, {4,1.07,72}, {1,1.11,73}, {2,1.08,72},
        {-7,1.13,70}, {-8,.97,69}
    };
    static_assert(UE_ARRAY_COUNT(Proportions)==UE_ARRAY_COUNT(Palette));
    constexpr bool Hovers(int32 Op){return Op==4 || Op==6;}
    FTransform MantlePose(int32 Op,int32 Side,double Time,float Motion,float Pace=0,float Crouch=0);

    struct FRig
    {
        FVMesh &Torso,&Head,&Eyes,&Thigh,&Shin,&Boot,&Upper,&Lower;
        FVMesh (&Mantle)[2];
    };
    // Both the owner and the remote suit use this key to invalidate cached
    // geometry when a specialization advances, or vanishes upon extraction.
    constexpr int32 PathKey(int32 Path,int32 Rank)
    {
        return Path>=0 && Path<2 && Rank>0 && Rank<=3?3*Path+Rank:0;
    }
    void PathMarks(FVMesh& Forearm,int32 Op,int32 Insignia,bool FirstPerson);
    void Build(FRig Mesh,int32 Op,uint32 Paint,int32 Insignia=0);
    double Width(int32 Op);
    double Crown(int32 Op);
    FTransform HeadPose(int32 Op,double Time,float Motion);
    float EyeOpen(int32 Op,double Time,float Motion);
}

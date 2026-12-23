#pragma once
#include "VMesh.h"

// A print-style separation pass for rigid, closed shapes. Run once when a
// model is authored, never in Tick. No outline material or extra draw call.
struct FVMInk
{
    static void Finish(FVMesh& M,double Width=0)
    {
        const int32 Count=M.Vertices.Num();
        if(!Count) return;
        // Keep the cel shapes stable in local space while the normal material
        // still picks up room light. Warm light, cool halftone, violet shadow.
        const FVector Key(.32,-.48,.817);
        for(int32 I=0;I<Count;++I)
        {
            FLinearColor& C=M.Colors[I];
            if(C.A>0) continue;
            const double Facing=M.Normals[I]|Key;
            if(Facing>.59)
            {
                C.R=C.R*1.38f+.047f; C.G=C.G*1.24f+.031f; C.B=C.B*1.07f+.019f;
            }
            else if(Facing<-.18)
            {
                C.R=C.R*.47f+.006f; C.G*=.38f; C.B=C.B*.65f+.014f;
            }
            else if(Facing<.22)
            {
                C.R*=.73f; C.G*=.78f; C.B=C.B*.95f+.009f;
            }
        }
        if(Width<=0) return;

        // Weld the flat-shaded face corners only for the reverse shell. One
        // averaged extrusion per unique corner avoids cracks along bevels.
        struct FCorner
        {
            FVector At,Sum;
            int32 Index=INDEX_NONE;
        };
        TMap<FIntVector,int32> Weld;
        TArray<FCorner> Corners;
        TArray<int32> Remap;
        Weld.Reserve(Count/4);
        Corners.Reserve(Count/4);
        Remap.Init(INDEX_NONE,Count);
        for(int32 I=0;I<Count;++I)
        {
            if(M.Colors[I].A>0) continue;
            const FVector P=M.Vertices[I];
            const FIntVector K(FMath::RoundToInt(P.X*200.),FMath::RoundToInt(P.Y*200.),FMath::RoundToInt(P.Z*200.));
            int32& Id=Weld.FindOrAdd(K,Corners.Num());
            if(Id==Corners.Num()) Corners.Add(FCorner{P,FVector::ZeroVector});
            Corners[Id].Sum+=M.Normals[I];
            Remap[I]=Id;
        }
        auto Index=[&](int32 I)
        {
            FCorner& Corner=Corners[Remap[I]];
            if(Corner.Index==INDEX_NONE)
            {
                const FVector N=Corner.Sum.GetSafeNormal();
                Corner.Index=M.Vertices.Add(Corner.At+N*Width);
                M.Normals.Add(-N);
                M.Colors.Add(FLinearColor(.003f,.004f,.012f,0));
            }
            return Corner.Index;
        };
        const int32 End=M.Indices.Num();
        M.Indices.Reserve(End*2);
        M.Vertices.Reserve(Count+Corners.Num());
        M.Colors.Reserve(Count+Corners.Num());
        M.Normals.Reserve(Count+Corners.Num());
        for(int32 I=0;I<End;I+=3)
        {
            const int32 A=M.Indices[I], B=M.Indices[I+1], C=M.Indices[I+2];
            if(Remap[A]<0 || Remap[B]<0 || Remap[C]<0) continue;
            M.Indices.Append({Index(A),Index(C),Index(B)});
        }
    }
};

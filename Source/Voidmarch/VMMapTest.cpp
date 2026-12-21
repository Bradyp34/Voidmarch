#include "VMLevel.h"

namespace VMMapValidation
{
    // At this spacing an entire row of samples still fits in the narrowest
    // allowed alley, even with a generous horizontal clearance on each side.
    constexpr int Cell = 80;
    constexpr int Clearance = 70;

    static bool Open(const FVMLevel& L,FVector P,double Margin)
    {
        if(P.X<L.Bounds.Min.X+Margin || P.Y<L.Bounds.Min.Y+Margin ||
           P.X>L.Bounds.Max.X-Margin || P.Y>L.Bounds.Max.Y-Margin) return false;
        for(const FBox& B:L.Solids)
            if(P.X>B.Min.X-Margin && P.X<B.Max.X+Margin &&
               P.Y>B.Min.Y-Margin && P.Y<B.Max.Y+Margin) return false;
        return true;
    }

    static bool Connected(const FVMLevel& L)
    {
        const FVector Size=L.Bounds.GetSize();
        const int Width=FMath::CeilToInt(Size.X/Cell), Height=FMath::CeilToInt(Size.Y/Cell);
        // The extra border prevents row wrapping in the 4-neighbour flood.
        const int Pitch=Width+2;
        TArray<uint8> Grid;
        Grid.Init(0,Pitch*(Height+2));
        int Free=0;
        auto Index=[&](FVector P)
        {
            const FVector Local=(P-L.Bounds.Min)/Cell;
            return int(1+FMath::FloorToInt(Local.X)+Pitch*(1+FMath::FloorToInt(Local.Y)));
        };
        for(int Y=0;Y<Height;Y++) for(int X=0;X<Width;X++)
        {
            const FVector P=L.Bounds.Min+FVector((X+.5)*Cell,(Y+.5)*Cell,0);
            if(Open(L,P,Clearance)) { Grid[Index(P)]=1; Free++; }
        }
        TArray<int> Queue;
        Queue.Reserve(Free);
        if(!Open(L,L.Start,120)) return false;
        int First=Index(L.Start);
        if(Grid[First]!=1) return false;
        Grid[First]=2;
        Queue.Add(First);
        for(int N=0;N<Queue.Num();N++)
        {
            for(int Step:{-1,1,-Pitch,Pitch})
            {
                int Next=Queue[N]+Step;
                if(Grid[Next]==1)
                {
                    Grid[Next]=2;
                    Queue.Add(Next);
                }
            }
        }
        if(Queue.Num()!=Free) return false;
        auto Reached=[&](FVector P){return P.Z==0 && Open(L,P,120) && Grid[Index(P)]==2;};
        for(int Y:{0,-90,90,180})
            if(!Reached(L.Start+FVector(0,Y,0))) return false;
        for(FVector P:L.Stations)
            if(!Reached(P) || !Reached(P-FVector(147,0,0))) return false;

        if(L.Plan==EVMPlan::Dock) return true;
        if(L.SpawnMasks.Num()!=L.Spawns.Num() || L.SpawnMasks[0]!=7) return false;
        // Walk the entire entry lane, including clearance for an emerging
        // boss. Test the corners of the larger open boss area separately.
        const FVector FirstGate=L.Spawns[0];
        for(int Step=0;Step<=20;Step++)
            if(!Open(L,FMath::Lerp(L.Start,FirstGate,Step/20.),286)) return false;
        if(L.Leg%4==3 && !Open(L,FirstGate,L.Plan==EVMPlan::Pit?999:644)) return false;
        if(L.Plan==EVMPlan::Redoubt && !Open(L,L.Stations[0],453)) return false;
        for(int Mask:{1,2,4,7})
        {
            int Count=0;
            for(int Assigned:L.SpawnMasks) if(Assigned==Mask) Count++;
            if(Count<4) return false;
        }
        for(int I=0;I<L.Spawns.Num();I++)
        {
            const FVector P=L.Spawns[I];
            if(!Reached(P) || !Open(L,P,244) || FVector::DistSquared(P,L.Start)<1400*1400) return false;
            for(FVector Marker:L.Stations) if(FVector::DistSquared(P,Marker)<360*360) return false;
            for(int J=0;J<I;J++) if(FVector::DistSquared(P,L.Spawns[J])<200*200) return false;
        }
        return true;
    }
}

bool VMMapTest()
{
    FVMLevel Original,Replay;
    TSet<FIntPoint> Dimensions;
    TSet<uint32> Signatures;
    TSet<int32> Plans;
    int MinCover=MAX_int32,MaxCover=0;
    Original.Generate(0,-1,nullptr);
    if(Original.Stations.Num()!=6 || !VMMapValidation::Connected(Original))
    {
        UE_LOG(LogTemp,Error,TEXT("VMMapTest hub station or crew spawn unreachable"));
        return false;
    }
    for(int World=0;World<6;World++) for(int N=0;N<200;N++)
    {
        int Seed=World*200+N;
        Original.Leg=Replay.Leg=Seed%12+1;
        Original.Route=Replay.Route=(Seed/12)%3;
        Original.Generate(Seed,World,nullptr);
        Replay.Generate(Seed,World,nullptr);
        const bool Same=Original.Start==Replay.Start && Original.Bounds==Replay.Bounds &&
            Original.Spawns==Replay.Spawns && Original.Stations==Replay.Stations &&
            Original.Solids==Replay.Solids && Original.Plan==Replay.Plan &&
            Original.SpawnMasks==Replay.SpawnMasks;
        if(!Same || Original.Spawns.Num()!=22 || Original.Stations.Num()!=4 ||
            !VMMapValidation::Connected(Original))
        {
            UE_LOG(LogTemp,Error,TEXT("VMMapTest failure seed=%d world=%d deterministic=%d spawns=%d stations=%d"),
                Seed,World,int(Same),Original.Spawns.Num(),Original.Stations.Num());
            return false;
        }
        Plans.Add(int32(Original.Plan));
        FVector Size=Original.Bounds.GetSize();
        Dimensions.Add(FIntPoint(int(Size.X),int(Size.Y)));
        uint32 Signature=0;
        for(const FBox& B:Original.Solids)
        {
            Signature=HashCombineFast(Signature,GetTypeHash(B.Min));
            Signature=HashCombineFast(Signature,GetTypeHash(B.Max));
        }
        Signatures.Add(Signature);
        MinCover=FMath::Min(MinCover,Original.Solids.Num()-4);
        MaxCover=FMath::Max(MaxCover,Original.Solids.Num()-4);
    }
    UE_LOG(LogTemp,Display,TEXT("VMMapTest 1200 seeds, deterministic and connected. Unique layouts=%d dimensions=%d cover=%d..%d plans=%d. Squad starts, role masks, rift and boss clearance verified."),
        Signatures.Num(),Dimensions.Num(),MinCover,MaxCover,Plans.Num());
    return Signatures.Num()>=1195 && Dimensions.Num()>=96 && Plans.Num()==8 && MinCover>=6 && MaxCover>MinCover;
}

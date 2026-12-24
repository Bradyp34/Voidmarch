#include "VMGame.h"
#include "VMVisit.h"
#if !UE_BUILD_SHIPPING
#include "Misc/FileHelper.h"
#include "VMesh.h"

// The preview builds a single mesh. Runtime generates the level first and
// batches its geometry from a copy of the level on a worker. Verify that
// every paint mark, normal and triangle survives batching and index rebasing.
struct FVMMapMeshCheck
{
    // Inspect the rendered cap rims, not just the collision used by pathing.
    // The carved entry must be free of shelf fungi on either side of Earth.
    static bool Junction(int32 Seed,int32 Route)
    {
        FVMRun R;
        R.World=0; R.Leg=2; R.Route=Route; R.Seed=Seed;
        R.VisitVersion=FVMRun::CurrentVisit;
        FVMLevel L;
        L.Leg=R.Leg; L.Route=Route; L.VisitPlan=VMVisit::Plan(R);
        L.LongRoute=L.JunctionPath=true;
        FVMesh Art;
        L.Generate(R.Layout(),0,&Art);
        const auto Lip=FLinearColor::FromSRGBColor(FColor(255,206,86));
        int32 Rims[2]={};
        for(int32 I=0;I<Art.Vertices.Num();I++)
        {
            const FVector& V=Art.Vertices[I];
            if(V.X<L.Bounds.Min.X || V.X>L.Solids[4].Max.X || FMath::Abs(V.Y)>2100) continue;
            const auto& C=Art.Colors[I];
            if(C.R!=Lip.R || C.G!=Lip.G || C.B!=Lip.B) continue;
            const int32 Side=V.Y>0;
            const double Face=Side?L.Solids[5].Min.Y:L.Solids[4].Max.Y;
            if(FMath::Abs(V.Y-Face)>66.) return false;
            ++Rims[Side];
        }
        return Rims[0]>0 && Rims[0]==Rims[1];
    }

    // In a foundry, the large wall directly facing the start supports the
    // roof of a freight lane. Require a full structural face at the trace
    // plane and relief on the front, including on Earth. Restrict the
    // pigment check to broad faces, leaving room for ivy and green glass.
    static bool Foundry(int32 Seed,int32 World)
    {
        FVMLevel L;
        L.VisitPlan=EVMPlan::Foundry;
        L.LongRoute=true;
        FVMesh Art;
        L.Generate(Seed,World,&Art);
        const FBox* Wall=L.Solids.FindByPredicate([](const FBox& B)
        {
            return B.Min.X<0 && B.Max.X>0 && B.Min.Y<0 && B.Max.Y>0;
        });
        if(!Wall) return false;
        const double Area=Wall->GetSize().Y*Wall->GetSize().Z;
        double Backing=0,Relief=0;
        for(int32 I=0;I<Art.Indices.Num();I+=3)
        {
            const int32 Index=Art.Indices[I];
            if(Art.Normals[Index].X>-.99) continue;
            const auto& A=Art.Vertices[Index];
            const auto& B=Art.Vertices[Art.Indices[I+1]];
            const auto& C=Art.Vertices[Art.Indices[I+2]];
            const FVector Mid=(A+B+C)/3.;
            const double Offset=Wall->Min.X-Mid.X;
            if(Offset<-.1 || Offset>21 || Mid.Z>Wall->Max.Z ||
               Mid.Y<Wall->Min.Y || Mid.Y>Wall->Max.Y) continue;
            const double Coverage=.5*FMath::Abs(((B-A)^(C-A)).X)/Area;
            if(Offset<.1) Backing+=Coverage;
            else Relief+=Coverage;
            const auto& Pigment=Art.Colors[Index];
            if(World==0 && Coverage>.09 && Pigment.G>Pigment.R*1.3f && Pigment.G>Pigment.B*1.1f) return false;
        }
        return Backing>=.99 && Relief>.7;
    }

    static bool Streamed(const FVMLevel& L,int32 Seed,int32 World,const FVMesh& Preview)
    {
        TArray<FVMesh> Parts;
        FVMesh Stream;
        Stream.BatchInto(Parts);
        L.BuildArt(Seed,World,Stream);
        Stream.FlushBatch();
        const int32 Count=Preview.Vertices.Num();
        if(Parts.Num()<2 || Count!=Preview.Colors.Num() || Count!=Preview.Normals.Num()) return false;
        int32 Offset=0,Index=0;
        for(const FVMesh& Part:Parts)
        {
            const int32 N=Part.Vertices.Num();
            if(N==0 || Offset+N>Count || N!=Part.Normals.Num() || N!=Part.Colors.Num()) return false;
            for(int32 I=0;I<N;I++)
            {
                if(Part.Vertices[I]!=Preview.Vertices[Offset+I] || Part.Normals[I]!=Preview.Normals[Offset+I] ||
                   Part.Colors[I]!=Preview.Colors[Offset+I]) return false;
            }
            for(int32 Local:Part.Indices)
            {
                if(Local<0 || Local>=N || !Preview.Indices.IsValidIndex(Index) ||
                   Local+Offset!=Preview.Indices[Index++]) return false;
            }
            Offset+=N;
        }
        UE_LOG(LogTemp,Display,TEXT("VMMapTest world=%d vertices=%d batches=%d"),World,Count,Parts.Num());
        return Offset==Count && Index==Preview.Indices.Num();
    }
};

namespace VMMapValidation
{
    // Lock the same seed and plan across worlds. Every planet should change
    // the walkable profile, while preserving the existing tactical layout.
    static bool Biomes()
    {
        constexpr int32 Seed=481537;
        TArray<FVMLevel> Variants;
        for(int World=0;World<VMTravel::Count;World++)
        {
            if(!FVMMapMeshCheck::Foundry(Seed,World)) return false;
            FVMLevel L;
            L.VisitPlan=EVMPlan::Canyon;
            L.Generate(Seed,World,nullptr);
            for(const FVMLevel& Other:Variants)
            {
                if(L.Grades==Other.Grades || L.Bounds!=Other.Bounds || L.Start!=Other.Start ||
                   L.Spawns.Num()!=Other.Spawns.Num() || L.Stations.Num()!=Other.Stations.Num() ||
                   L.Solids.Num()!=Other.Solids.Num()) return false;
                for(int I=0;I<L.Spawns.Num();I++)
                    if(FVector::DistSquared2D(L.Spawns[I],Other.Spawns[I])>0) return false;
                for(int I=0;I<L.Stations.Num();I++)
                    if(FVector::DistSquared2D(L.Stations[I],Other.Stations[I])>0) return false;
                for(int I=0;I<L.Solids.Num();I++)
                    if(FVector::DistSquared2D(L.Solids[I].Min,Other.Solids[I].Min)>0 ||
                       FVector::DistSquared2D(L.Solids[I].Max,Other.Solids[I].Max)>0) return false;
            }
            FVMesh Preview;
            FVMLevel Direct;
            Direct.VisitPlan=L.VisitPlan;
            Direct.Generate(Seed,World,&Preview);
            if(!FVMMapMeshCheck::Streamed(L,Seed,World,Preview)) return false;
            Variants.Add(MoveTemp(L));
        }
        return true;
    }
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

    // Validate the same oriented boxes that AVMState registers with Chaos.
    // The top face of each slab must pass through its authored endpoints.
    static bool Surfaces(const FVMLevel& L)
    {
        if(L.Grades.IsEmpty()) return false;
        for(const auto& G:L.Grades)
        {
            const FVector E=G.Box.GetExtent();
            if(E.GetMin()<=0 || G.Width<=0 || G.Rotation.ContainsNaN()) return false;
            for(const auto& P:{G.A,G.B})
            {
                const FVector Q=G.Rotation.UnrotateVector(P-G.Box.GetCenter());
                if(FMath::Abs(Q.Z-E.Z)>.1 || FMath::Abs(Q.X)>E.X+.1 || FMath::Abs(Q.Y)>E.Y+.1) return false;
            }
            if(FMath::Abs(G.A.Z-G.B.Z)>.50*FVector::Dist2D(G.A,G.B)) return false;
        }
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
        TArray<float> Z;
        Z.SetNumZeroed(Grid.Num());
        int Free=0;
        double Peak=0;
        auto Index=[&](FVector P)
        {
            const FVector Local=(P-L.Bounds.Min)/Cell;
            return int(1+FMath::FloorToInt(Local.X)+Pitch*(1+FMath::FloorToInt(Local.Y)));
        };
        for(int Y=0;Y<Height;Y++) for(int X=0;X<Width;X++)
        {
            const FVector P=L.Bounds.Min+FVector((X+.5)*Cell,(Y+.5)*Cell,0);
            if(!Open(L,P,Clearance)) continue;
            const int At=Index(P);
            const double Floor=L.Floor(P);
            if(!FMath::IsFinite(Floor) || Floor<-.1) return false;
            Peak=FMath::Max(Peak,Floor);
            // The movement capsule is 1.8 m tall. Allow additional room for
            // a jump and enemy gates under a covered connector.
            for(const auto& Roof:L.Roofs)
                if(P.X>=Roof.Min.X-Clearance && P.X<=Roof.Max.X+Clearance &&
                   P.Y>=Roof.Min.Y-Clearance && P.Y<=Roof.Max.Y+Clearance &&
                   Roof.Min.Z-Floor<350.) return false;
            Z[At]=Floor;
            for(int Step:{-1,-Pitch})
                if(Grid[At+Step] && FMath::Abs(Z[At+Step]-Floor)>Cell*.5+.1) return false;
            Grid[At]=1; ++Free;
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
        auto Reached=[&](FVector P){return FMath::Abs(P.Z-L.Floor(P))<.1 && Open(L,P,120) && Grid[Index(P)]==2;};
        for(int Y:{0,-90,90,180})
            if(!Reached(L.Start+FVector(0,Y,0))) return false;
        for(FVector P:L.Stations)
            if(!Reached(P) || !Reached(P-FVector(147,0,0))) return false;

        if(L.Plan==EVMPlan::Dock) return true;
        if(Peak<50 || L.Spawns.IsEmpty()) return false;
        if(L.SpawnMasks.Num()!=L.Spawns.Num() || L.SpawnMasks[0]!=7) return false;
        // Walk the entire entry lane, including clearance for an emerging
        // boss. Test the corners of the larger open boss area separately.
        const FVector FirstGate=L.Spawns[0];
        for(int Step=0;Step<=20;Step++)
            if(!Open(L,FMath::Lerp(L.Start,FirstGate,Step/20.),286)) return false;
        if((L.Plan==EVMPlan::Pit || L.Plan==EVMPlan::Colonnade) && !Open(L,FirstGate,L.Plan==EVMPlan::Pit?999:644)) return false;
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

// Export one example Earth route for the overhead comparison. The data
// is in world centimetres. Include all generated solids in placement order.
static bool VMExportTerrain()
{
    constexpr int Routes[]={1,1,3,4,0,1,3,4,1,0,3,4};
    FVMRun Run;
    Run.World=0;
    Run.Seed=483404;
    Run.VisitVersion=1;
    FString Data;
    for(int I=0;I<12;++I)
    {
        FVMLevel L;
        Run.Leg=L.Leg=I+1;
        Run.Route=L.Route=Routes[I];
        L.VisitPlan=VMVisit::Plan(Run);
        L.Generate(Run.Layout(),0,nullptr);
        Data+=FString::Printf(TEXT("map %d %d %d %d %d %d\n"),Run.Leg,int(L.Plan),Run.Route,Run.Layout(),int(L.Bounds.Max.X),int(L.Bounds.Max.Y));
        auto Emit=[&](const TCHAR* Kind,FVector A,FVector B)
        {
            Data+=FString::Printf(TEXT("%s %.2f %.2f %.2f %.2f %.2f %.2f\n"),Kind,A.X,A.Y,A.Z,B.X,B.Y,B.Z);
        };
        Emit(TEXT("start"),L.Start,L.Stations[0]);
        for(int N=1;N<4;++N) Emit(TEXT("gate"),L.Stations[N],L.Stations[N]);
        for(const auto& G:L.Grades) Emit(TEXT("grade"),G.A,G.B);
        for(const auto& B:L.Solids) Emit(TEXT("solid"),B.Min,B.Max);
        for(const auto& B:L.Roofs) Emit(TEXT("roof"),B.Min,B.Max);
    }
    return FFileHelper::SaveStringToFile(Data,*(FPaths::ProjectSavedDir()/TEXT("TerrainRoute.txt")));
}

bool VMMapTest()
{
    if(FParse::Param(FCommandLine::Get(),TEXT("VMTerrainTest")) && !VMExportTerrain()) return false;
    for(int Route=0;Route<3;Route++)
    {
        if(!FVMMapMeshCheck::Junction(134690,Route))
        {
            UE_LOG(LogTemp,Error,TEXT("VMMapTest unsupported junction foliage seed=134690 route=%d"),Route);
            return false;
        }
    }
    if(!VMMapValidation::Biomes())
    {
        UE_LOG(LogTemp,Error,TEXT("VMMapTest biome profiles or streamed scene mismatch"));
        return false;
    }
    FVMLevel Original,Replay;
    TSet<FIntPoint> Dimensions;
    TSet<uint32> Signatures;
    TSet<int32> Plans;
    int MinCover=MAX_int32,MaxCover=0,Covered=0,Repeat=0,Similar=0;
    const int Expeditions=FParse::Param(FCommandLine::Get(),TEXT("VMTerrainTest"))?140:17;
    const int Layouts=Expeditions*VMTravel::Stops*(12+6+6);
    int CurrentPlaces=0;
    TSet<int32> ExpeditionSeeds;
    uint32 Previous=0;
    EVMPlan LastPlan=EVMPlan::Dock;
    Original.Generate(0,-1,nullptr);
    if(Original.Stations.Num()!=6 || !VMMapValidation::Connected(Original))
    {
        UE_LOG(LogTemp,Error,TEXT("VMMapTest hub station or crew spawn unreachable"));
        return false;
    }
    for(int World=0;World<VMTravel::Stops;World++) for(int N=0;N<Expeditions;N++)
    for(int Format:{5,6,FVMRun::CurrentVisit})
    for(int Leg=1;Leg<=(Format==5?12:6);++Leg)
    {
        FVMRun Run;
        Run.VisitVersion=Format;
        Run.Seed=481537+(N+(Run.ShortVisit()?Expeditions:0))*1867;
        Run.Leg=Original.Leg=Replay.Leg=Leg;
        Run.World=World;
        if(Format==FVMRun::CurrentVisit)
        {
            Run.Seed=N==0?483404:N==1?100746:731501+N*2713;
            Run.Itinerary=VMTravel::Roll(Run.Seed);
            if(!VMTravel::Valid(Run.Itinerary)) return false;
            CurrentPlaces|=1<<Run.Destination();
        }
        // Reserve 483404 for the current itinerary. It was also the
        // second historical sample (481537+1867), producing identical
        // rooms for the destinations shared by both schedules.
        else if(Run.Seed==483404) Run.Seed=481538;
        if(World==0 && Leg==1)
        {
            if(ExpeditionSeeds.Contains(Run.Seed))
            {
                UE_LOG(LogTemp,Error,TEXT("VMMapTest duplicate expedition input seed=%d format=%d"),Run.Seed,Format);
                return false;
            }
            ExpeditionSeeds.Add(Run.Seed);
        }
        const int Destination=Run.Destination();
        // Use legal route IDs, including mandatory boss and depot gates.
        Run.Route=Original.Route=Replay.Route=Leg==1?1:Run.Boss()?3:Run.Cache()?4:(N+Leg/4+Leg%4)%3;
        const int32 Seed=Run.Layout();
        Original.VisitPlan=Replay.VisitPlan=VMVisit::Plan(Run);
        Original.LongRoute=Replay.LongRoute=Run.VisitVersion>=3;
        Original.JunctionPath=Replay.JunctionPath=Run.VisitVersion>=4 && Destination==0 && Leg==2;
        Original.Generate(Seed,Destination,nullptr);
        Replay.Generate(Seed,Destination,nullptr);
        const bool Same=Original.Start==Replay.Start && Original.Bounds==Replay.Bounds &&
            Original.Spawns==Replay.Spawns && Original.Stations==Replay.Stations &&
            Original.JunctionPoint==Replay.JunctionPoint &&
            Original.Solids==Replay.Solids && Original.Plan==Replay.Plan &&
            Original.Grades==Replay.Grades && Original.Roofs==Replay.Roofs &&
            Original.SpawnMasks==Replay.SpawnMasks;
        if(!Same || Original.Spawns.Num()!=22 || Original.Stations.Num()!=4 ||
            (Original.JunctionPath && !VMMapValidation::Open(Original,Original.JunctionPoint,350)) ||
            !VMMapValidation::Surfaces(Original) || !VMMapValidation::Connected(Original))
        {
            UE_LOG(LogTemp,Error,TEXT("VMMapTest failure seed=%d depth=%d world=%d leg=%d route=%d layout=%d plan=%d deterministic=%d spawns=%d stations=%d slabs=%d"),
                Run.Seed,World,Destination,Leg,Run.Route,Seed,int(Original.Plan),int(Same),Original.Spawns.Num(),Original.Stations.Num(),int(VMMapValidation::Surfaces(Original)));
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
        if(!Original.Roofs.IsEmpty()) ++Covered;
        for(const auto& G:Original.Grades)
        {
            Signature=HashCombineFast(Signature,GetTypeHash(G.A));
            Signature=HashCombineFast(Signature,GetTypeHash(G.B));
        }
        if(Leg>1 && Previous==Signature) ++Repeat;
        if(Leg>1 && LastPlan==Original.Plan) ++Similar;
        Previous=Signature;
        LastPlan=Original.Plan;
        Signatures.Add(Signature);
        MinCover=FMath::Min(MinCover,Original.Solids.Num()-4);
        MaxCover=FMath::Max(MaxCover,Original.Solids.Num()-4);
    }
    UE_LOG(LogTemp,Display,TEXT("VMMapTest %d layouts, deterministic and connected. Unique=%d dimensions=%d cover=%d..%d plans=%d covered=%d consecutive repeats=%d same plan=%d pairs=%d destinations=%x"),
        Layouts,Signatures.Num(),Dimensions.Num(),MinCover,MaxCover,Plans.Num(),Covered,Repeat,Similar,Expeditions*VMTravel::Stops*(11+5+5),uint32(CurrentPlaces));
    return CurrentPlaces==VMTravel::Mask && !Repeat && Covered>0 && Signatures.Num()>=Layouts-5 && Dimensions.Num()>=96 &&
        Plans.Num()==8 && MinCover>=6 && MaxCover>MinCover;
}
#endif // !UE_BUILD_SHIPPING

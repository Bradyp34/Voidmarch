#include "VMGame.h"
#if !UE_BUILD_SHIPPING
#include "VMNav.h"
#include "VMBeast.h"
#include "VMFamily.h"
#include "VMVisit.h"
#include "VMPressure.h"
#include "VMMantle.h"
#include "GameFramework/Controller.h"
#include "Engine/World.h"
#include "CollisionQueryParams.h"

namespace VMNav
{
    int32 Choose(const FVMFoe& F,float Distance,bool ChargingLane);
    bool Shoots(int32 Pattern);
    FVector Orb(const FVMFoe& F,const FVMStrike& Shot,float Progress);
    float SpawnDelay(const FVMRun& Run,int32 Spawned,int32 Allies);
    FVector LeadShot(const AVMState& State,FVector Muzzle,FVector Feet,FVector Velocity);
    void MarkPatient(const AVMState& State,FVMFoe& Medic);
    void Mend(AVMState& State,FVMFoe& Medic);

    static bool BreedTest(AVMState& State)
    {
        FVMRun Run;
        // The old format dealt every specialist on all difficulties.
        Run.VisitVersion=5;
        FRandomStream Roll;
        int32 Seen=0;
        for(int Seed=0;Seed<16;++Seed)
        for(Run.World=0;Run.World<6;++Run.World)
        {
            Run.Seed=95231+Seed*9283;
            Run.Leg=2;
            Run.Route=1;
            int32 Ranged=0;
            for(int Slot=0;Slot<8;++Slot)
            {
                const auto F=MakeFoe(Run,Slot,0,false,Roll);
                const auto Other=MakeFoe(Run,Slot,3,false,Roll);
                if(!F.Breed || F.Breed>=VMBeast::Count || F.Breed!=Other.Breed ||
                    (F.Breed-1)/4!=F.Type || Other.HP<=F.HP) return false;
                Seen|=1<<F.Breed;
                if(F.Type==2) Ranged|=1<<(F.Breed-9);
            }
            if(Ranged!=15) return false;
            Run.Leg=3;
            Run.Route=3;
            if(MakeFoe(Run,0,0,true,Roll).Breed) return false;
        }
        if(Seen!=(1<<VMBeast::Count)-2) return false;
        Run.VisitVersion=0;
        Run.Leg=2;Run.Route=1;
        const auto Preview=MakeFoe(Run,0,0,false,Roll,true);
        const auto Legacy=MakeFoe(Run,0,0,false,Roll);
        if(!Preview.Breed || Legacy.Breed || Preview.Type!=Legacy.Type || Preview.Variant!=Legacy.Variant) return false;

        TSet<int32> Attacks;
        TSet<FString> Names;
        for(uint8 Id=1;Id<VMBeast::Count;++Id)
        {
            FVMFoe F;
            F.Type=(Id-1)/4;
            F.Breed=Id;
            F.Source=State.Level.Start;
            F.Target=F.Source+FVector(265,33,0);
            F.Pattern=Choose(F,267,true);
            Names.Add(F.Name(0));
            Attacks.Add(F.Pattern);
            const auto Zones=F.Strikes(&State.Level);
            if(!F.SkillName()[0] || Zones.Num()<1 || Zones.Num()>5) return false;
            for(const auto& Z:Zones)
            {
                if(Z.At<=.20f || Z.At>=1 || Z.Radius<1 || Z.A.ContainsNaN() || Z.B.ContainsNaN() ||
                    Z.A.Z!=State.Level.Floor(Z.A) || Z.B.Z!=State.Level.Floor(Z.B)) return false;
                if(Shoots(F.Pattern) && !Orb(F,Z,Z.At).Equals(Z.B+FVector(0,0,14),.1)) return false;
            }
        }
        if(Attacks.Num()!=12 || Names.Num()!=12) return false;

        // Reusing a slot, dying or hiding invalidates the locked heal.
        TGuardValue<TArray<FVMFoe>> Saved(State.Foes,{});
        State.Foes.SetNum(3);
        for(int I=0;I<3;++I)
        {
            auto& F=State.Foes[I];
            F.Arrival=1;
            F.MaxHP=100;
            F.HP=80-30*I;
            F.Pos=State.Level.Start+FVector(I*95,0,0);
        }
        auto& Medic=State.Foes[0];
        Medic.Type=2;
        Medic.Breed=VMBeast::Lifebloom;
        auto& Patient=State.Foes[2];
        MarkPatient(State,Medic);
        if(Medic.AidTarget!=2) return false;
        Patient.Reinforcement++;
        Mend(State,Medic);
        if(Patient.HP!=20) return false;
        MarkPatient(State,Medic);
        Patient.HP=0;
        Mend(State,Medic);
        if(Patient.HP!=0) return false;
        Patient.HP=20;
        MarkPatient(State,Medic);
        const FVector Original=Patient.Pos;
        Patient.Pos=State.Level.Start-FVector(560,0,0);
        Mend(State,Medic);
        if(Patient.HP!=20) return false;
        Patient.Pos=Original;
        MarkPatient(State,Medic);
        Mend(State,Medic);
        Mend(State,Medic);
        if(Patient.HP!=38 || Medic.AidTarget!=INDEX_NONE) return false;
        Patient.Boss=true;
        MarkPatient(State,Medic);
        if(Medic.AidTarget!=1) return false;
        UE_LOG(LogTemp,Display,TEXT("VMNavTest breeds=12 signature attacks=12 seeded rooms=96, healing and stale slot rejection passed"));
        return true;
    }

    static bool FamilyTest()
    {
        FVMRun R;
        R.Stage=VM::Fight;
        R.VisitVersion=FVMRun::CurrentVisit;
        FRandomStream Dice;
        TSet<FString> Leaders,Natives,Talents;
        TSet<uint32> Shapes;
        int32 Cases=0,Families=0;
        for(int32 Seed=483404;Seed<483468;++Seed)
        for(R.World=0;R.World<VMTravel::Stops;++R.World)
        {
            R.Seed=Seed;
            R.Itinerary=VMTravel::Roll(Seed);
            const int32 Region=R.Destination();
            const auto* Clan=VMFamily::Find(VMFamily::At(Region));
            if(!Clan || !R.Branched()) return false;
            Families|=1<<Region;
            for(int32 Role=0;Role<3;++Role)
            {
                FVMFoe Native;
                Native.Family=VMFamily::At(Region);
                Native.Type=Role;
                Native.Sequence=1;
                Natives.Add(Native.Name(R.World));
                if(Role==Clan->Bearer && Choose(Native,720,true)!=Clan->Talent) return false;
            }
            R.Route=3;
            for(int32 Rank=0;Rank<3;++Rank)
            {
                R.ChoiceBits=((Rank+1)<<2)|((Rank+1)<<8);
                FString First;
                for(int32 Leg:{3,6})
                {
                    R.Leg=Leg;
                    auto Lead=MakeFoe(R,0,0,true,Dice);
                    const auto Squad=MakeFoe(R,0,3,true,Dice);
                    const auto& Entry=Clan->Leaders[int32(VMVisit::AlternateBoss(R))];
                    const FString Title=Lead.Name(R.World);
                    if(!Lead.Boss || Lead.Family!=Region+1 || Lead.Breed || Lead.Type!=Entry.Body ||
                       Lead.Variant%4!=Entry.Mantle || Lead.HP>=Squad.HP || Title==First ||
                       Title!=Entry.Name || Title!=Squad.Name(R.World)) return false;
                    First=Title;
                    Leaders.Add(Title);
                    Lead.Source=FVector::ZeroVector;
                    Lead.Target=FVector(610,0,0);
                    Lead.Pattern=Choose(Lead,610,true);
                    if(Lead.Pattern!=Clan->Talent || (!Shoots(Lead.Pattern) && !GroundCue(Lead))) return false;
                    Talents.Add(Lead.SkillName());
                    const auto Zones=Lead.Strikes();
                    if(Zones.Num()<2 || Zones.Num()>5) return false;
                    uint32 Shape=0;
                    for(const auto& Zone:Zones)
                    {
                        if(Zone.At<=LaunchTime || Zone.At>=1 || Zone.Radius<=0 ||
                           Zone.A.ContainsNaN() || Zone.B.ContainsNaN()) return false;
                        if(Shoots(Lead.Pattern) && !Orb(Lead,Zone,Zone.At).Equals(Zone.B+FVector(0,0,14),.1)) return false;
                        Shape=HashCombineFast(Shape,GetTypeHash(Zone.A));
                        Shape=HashCombineFast(Shape,GetTypeHash(Zone.B));
                        Shape=HashCombineFast(Shape,GetTypeHash(Zone.At));
                    }
                    Shapes.Add(Shape);
                    Lead.Sequence=1;
                    if(Choose(Lead,235,true)!=Entry.Follow) return false;
                    Lead.HP=.2f*Lead.MaxHP;
                    Lead.Sequence=2;
                    if(Choose(Lead,235,true)!=Entry.Enraged) return false;
                    for(int32 I=1;I<=6;++I)
                    {
                        const auto Guard=MakeFoe(R,I,0,false,Dice);
                        if(Guard.Family!=Lead.Family || Guard.Boss || Guard.Name(R.World).IsEmpty()) return false;
                    }
                    ++Cases;
                }
            }
        }
        UE_LOG(LogTemp,Display,TEXT("VM FAMILIES cases=%d native=%d bosses=%d signatures=%d shapes=%d"),
            Cases,Natives.Num(),Leaders.Num(),Talents.Num(),Shapes.Num());
        return Families==VMTravel::Mask && Natives.Num()==VMTravel::Count*3 && Leaders.Num()==VMTravel::Count*2 &&
            Talents.Num()==VMTravel::Count && Shapes.Num()==VMTravel::Count*2;
    }

    static bool DifficultyTest()
    {
        using namespace VMBeast;
        constexpr int32 Elite=(1<<Razorwing)|(1<<Ironhorn)|(1<<Kilnback)|(1<<Loom)|(1<<Lifebloom);
        int32 Seen[3]={},Cases=0;
        FVMRun R;
        R.VisitVersion=FVMRun::CurrentVisit;
        FRandomStream Roll;
        for(int32 Seed=0;Seed<16;++Seed)
        for(R.World=0;R.World<6;++R.World)
        for(R.Leg=2;R.Leg<=6;++R.Leg)
        {
            R.Seed=95231+Seed*9283;
            R.Itinerary=VMTravel::Roll(R.Seed);
            float PriorHealth=0,PriorHit=0,Delay=100;
            int32 Cap=0,Budget=0;
            for(int32 Rank=0;Rank<3;++Rank)
            {
                R.Route=R.Boss()?3:R.Cache()?4:Rank;
                // Deliberately set the earlier gate to the opposite risk.
                R.ChoiceBits=(R.Leg==6?3-Rank:Rank+1)<<2;
                if(R.Leg>=5) R.ChoiceBits|=(Rank+1)<<8;
                const int32 Patrol=VMVisit::Patrol(R)!=VMVisit::EPatrol::None?VMVisit::Escorts:0;
                const int32 CountNow=VMPressure::EnemyCount(R,0)-Patrol;
                const int32 Limit=VMPressure::ActiveLimit(R,0);
                const float Health=VMPressure::HealthScale(R,0,R.Boss());
                const float Hit=VMPressure::DamageScale(R,0);
                float Time=0;
                for(int32 I=1;I<=6;++I) Time+=SpawnDelay(R,I,0);
                if(VMPressure::Difficulty(R)!=Rank || CountNow<=Budget || Limit<=Cap ||
                    Health<=PriorHealth || Hit<=PriorHit || Time>=Delay || VMPressure::ActiveLimit(R,3)>9 ||
                    VMPressure::GunTier(R)!=1+R.World+int32(R.Leg==6)) return false;
                PriorHealth=Health; PriorHit=Hit; Delay=Time; Cap=Limit; Budget=CountNow;
                if(R.Boss() && MakeFoe(R,0,0,true,Roll).Breed) return false;
                int32 Medics=0,Shots=0;
                for(int32 I=0;I<12;++I)
                {
                    const int32 Slot=I+int32(R.Boss());
                    const auto F=MakeFoe(R,Slot,0,false,Roll),Other=MakeFoe(R,Slot,3,false,Roll);
                    if(F.Breed>=Count || F.Breed!=Other.Breed || F.Type!=Other.Type ||
                        F.Variant!=Other.Variant || F.HP>=Other.HP ||
                        (F.Breed && (F.Breed-1)/4!=F.Type)) return false;
                    const int32 Bit=1<<F.Breed;
                    Seen[Rank]|=Bit;
                    if(I<2 && (bool(Bit&Elite)!=(Rank==2) || (Rank==1 && !F.Breed))) return false;
                    Medics+=int32(F.Breed==Lifebloom);
                    Shots+=int32(F.Type==2);
                    if((I==1 && Shots!=1) || (I==2 && !Rank && Shots!=1) ||
                        (I==4 && Rank==2 && !Patrol && Shots!=3)) return false;
                }
                if(Medics>1) return false;
                ++Cases;
            }
        }
        UE_LOG(LogTemp,Display,TEXT("VM RISK formations=%d easy=%x medium=%x hard=%x"),
            Cases,uint32(Seen[0]),uint32(Seen[1]),uint32(Seen[2]));
        return Seen[0]==((1<<Native)|(1<<Hookjaw)) && !(Seen[1]&Elite) &&
            (Seen[2]&Elite)==Elite && (Seen[0]|Seen[1]|Seen[2])==(1<<Count)-1;
    }

    static bool RosterTest()
    {
        // Exercise the same rolls as live arrivals. Never consume the
        // current room's random stream or move a player to run this test.
        FVMRun R;
        FRandomStream Roll;
        auto Spawn=[&](int32 I,int32 Allies=0) {
            return MakeFoe(R,I,Allies,R.Boss() && I==0,Roll);
        };
        int32 Openers=0,Casters=0,FirstRoles=0;
        constexpr float MinHP[]={110,280,148};
        for (int32 Seed=0; Seed<16; ++Seed)
        for (R.World=0; R.World<6; ++R.World)
        {
            R.Seed=483404+Seed*7919;
            R.Leg=1; R.Route=1;
            constexpr int32 Intro[]={0,2,1,2};
            int32 Ranged=0;
            for (int32 I=0; I<6; ++I)
            {
                const auto F=Spawn(I),Squad=Spawn(I,3);
                if ((I<4 && F.Type!=Intro[I]) || F.Type!=Squad.Type || F.Variant!=Squad.Variant ||
                    F.HP!=F.MaxHP || F.HP<MinHP[F.Type]*(1+.28f*R.World) || Squad.HP<=F.HP ||
                    (F.Type==2)!=(F.Shield>0) || F.Shield!=F.MaxShield) return false;
                if (F.Type==2)
                {
                    ++Ranged;
                    if (F.Range()<2200 || !Shoots(Choose(F,2100,false))) return false;
                }
            }
            if (Ranged!=3) return false;
            ++Openers;
            Casters+=Ranged;

            R.Leg=2;
            for (R.Route=0; R.Route<=2; ++R.Route)
            {
                const int32 Group=R.Route==1?2:5;
                for (int32 Start=0; Start<10; Start+=Group)
                {
                    int32 Count=0;
                    for (int32 I=0; I<Group; ++I)
                    {
                        const auto F=Spawn(Start+I),Repeat=Spawn(Start+I);
                        if (F.Type!=Repeat.Type || F.Variant!=Repeat.Variant || F.HP!=Repeat.HP) return false;
                        Count+=int32(F.Type==2);
                        if (I==0) FirstRoles|=1<<F.Type;
                        if (I==1 && Count!=1) return false;
                    }
                    constexpr int32 Expected[]={2,1,3};
                    if (Count!=Expected[R.Route]) return false;
                }
            }
            R.Route=3;
            int32 Bosses=0;
            for (R.Leg=3; R.Leg<=11; R.Leg+=4)
            {
                const auto Leader=Spawn(0);
                const int32 Bit=1<<(Leader.Type+3*(Leader.Variant%4));
                if (!Leader.Boss || Leader.HP<2000 || (Bosses&Bit) ||
                    (Spawn(1).Type==2)==(Spawn(2).Type==2)) return false;
                Bosses|=Bit;
            }
            R.Leg=4; R.Route=4;
            if ((Spawn(0).Type==2)==(Spawn(1).Type==2) || Spawn(2).Type==2) return false;
        }
        UE_LOG(LogTemp,Display,TEXT("VMNavTest openers=%d casters=%d/%d Easy=2/5 Medium=1/2 Hard=3/5"),
            Openers,Casters,Openers*6);
        return FirstRoles==7;
    }

    static bool PressureTest(const AVMState& State)
    {
        FVMRun R;
        R.World=0; R.Leg=1;
        if (SpawnDelay(R,1,0)<1.22f) return false;
        R.Leg=2;
        R.Route=0; const float Easy=SpawnDelay(R,1,0);
        R.Route=1; const float Medium=SpawnDelay(R,1,0);
        R.Route=2; const float Hard=SpawnDelay(R,1,0);
        if (!(Easy>Medium && Medium>Hard && SpawnDelay(R,5,0)>Hard &&
            SpawnDelay(R,1,3)<Hard)) return false;
        R.World=5; R.Elapsed=8*240;
        if (!FMath::IsNearlyEqual(SpawnDelay(R,1,3),.22f) || SpawnDelay(R,1,3)>=Hard) return false;

        // There is clear ground around deployment, with the perimeter
        // directly behind it. Neither a jump nor a wall can lift the mark.
        const FVector Feet=State.Level.Start,Eye=Feet+FVector(0,0,125);
        const FVector Open=LeadShot(State,Eye,Feet,FVector(100,0,550));
        FVector Expected=Feet+FVector(95,0,0);
        Expected.Z=State.Level.Floor(Expected);
        if (!Open.Equals(Expected,.01) ||
            !LeadShot(State,Eye,Feet,FVector(-920,0,0)).Equals(Feet,.01)) return false;

        // The two boss follow-ups must be telegraphed from the outset.
        // A health threshold crossed mid-attack cannot move the markers.
        for(int32 Role=0;Role<=1;++Role)
        {
            FVMFoe F;
            F.Boss=true; F.MaxHP=F.HP=100; F.Type=Role; F.Variant=Role?2:0;
            F.Target=FVector(900,0,0);
            F.Pattern=Choose(F,900,true);
            const auto Zones=F.Strikes();
            if (Zones.Num()!=3 || Zones[1].At<=Zones[0].At || Zones[2].At!=Zones[1].At ||
                Zones[1].B.Y>=0 || Zones[2].B.Y<=0 || Shoots(Choose(F,1900,true))) return false;
            F.HP=25;
            const auto Later=F.Strikes();
            if (Later.Num()!=3 || Later[1].B!=Zones[1].B || Later[2].B!=Zones[2].B ||
                !Shoots(Choose(F,1900,true))) return false;
            F.Boss=false;
            if (F.Strikes().Num()!=1) return false;
        }
        UE_LOG(LogTemp,Display,TEXT("VMNavTest pack delays %.2f/%.2f/%.2f, cover-aware lead and boss follow-ups passed"),Easy,Medium,Hard);
        return true;
    }

    static bool VaultTest(AVMState& State)
    {
        // Put a synthetic crate next to the pilot, without moving the pilot
        // or changing world collision. Test both directions on that lip.
        const auto Party=State.Team();
        if(Party.IsEmpty()) return false;
        const FVector Pilot=Party[0]->GetActorLocation();
        const FVector Base(Pilot.X,Pilot.Y,0);
        const FVector Top=Base+FVector(280,0,104);
        FVMLevel L{};
        L.Bounds=FBox(Base-FVector(2000,2000,10),Base+FVector(2000,2000,1100));
        L.Solids.Emplace(Base+FVector(140,-155,0),Base+FVector(410,155,104));
        if(VMMantle::Support(L,Top+FVector(0,0,2))!=0 ||
            VMMantle::Support(L,Top+FVector(0,0,40))!=INDEX_NONE) return false;
        FVMFoe Start;
        Start.Arrival=1;
        Start.Pos=Base;
        Start.HP=Start.MaxHP=100;
        auto Climb=[&](FVMFoe& F){return VMMantle::Plan(L,F,Top,0,55);};
        for(int Role:{0,1}) for(bool Boss:{false,true})
        {
            FVMFoe F=Start;
            F.Type=Role;
            F.Boss=Boss;
            if(!Climb(F) || F.Landing!=0 || !VMMantle::At(F).Equals(Base,.01)) return false;
            double Peak=0;
            for(int Step=0;Step<=80;++Step)
            {
                F.Attack=Step*.01f;
                const FVector At=VMMantle::At(F);
                if(At.X>=Base.X+85 && At.Z<103.99) return false;
                Peak=FMath::Max(Peak,At.Z);
            }
            if(Peak<145 || !VMMantle::At(F).Equals(F.Target,.01) ||
                VMMantle::Support(L,F.Target)!=0) return false;
        }
        FVMFoe Blocked=Start;
        Blocked.Type=2;
        if(Climb(Blocked)) return false;
        Blocked=Start;
        Blocked.RootTime=1;
        if(Climb(Blocked)) return false;
        L.Solids.Emplace(Base+FVector(75,-200,0),Base+FVector(82,200,700));
        Blocked=Start;
        if(Climb(Blocked)) return false;
        L.Solids.Pop();
        L.Roofs.Emplace(Base+FVector(60,-200,200),Base+FVector(90,200,230));
        Blocked=Start;
        if(Climb(Blocked)) return false;
        L.Roofs.Reset();

        TGuardValue<FVMLevel> Level(State.Level,L);
        TGuardValue<TArray<FVMFoe>> Enemies(State.Foes,{});
        TGuardValue<int32> Pending(State.Pending,0),SpawnIndex(State.SpawnIndex,0);
        FVMFoe& F=State.Foes.Add_GetRef(Start);
        F.Pos=Top;
        F.Perch=0;
        constexpr float Dt=1.f/30.f;
        State.Simulate(Dt);
        if(!F.Vaulting() || !F.Pos.Equals(Top,.01) || F.Strikes(&L).Num()!=1 ||
            !F.Strikes(&L)[0].B.Equals(F.Target,.01) || F.Target.Z!=0) return false;
        for(int I=0;I<18;++I) State.Simulate(Dt);
        if(F.Pos.Z<=Top.Z || F.Spent!=0) return false;
        const FVector Landing=F.Target;
        F.Interrupt();
        if(!F.Vaulting() || !F.Spent) return false;
        for(int I=0;I<55 && F.Vaulting();++I) State.Simulate(Dt);
        if(F.Perch!=INDEX_NONE || F.Vaulting() || !F.Pos.Equals(Landing,.01)) return false;
        // Reuse the server-selected move to simulate a committed upward
        // strike after the pilot has already dropped back down to Base.
        F.Wait=0;
        if(!Climb(F)) return false;
        F.Spent=0;
        F.Attack=.001f;
        const FVector Locked=F.Target;
        if(F.Strikes(&L)[0].B.Z!=Top.Z) return false;
        for(int I=0;I<55 && F.Vaulting();++I) State.Simulate(Dt);
        if(F.Perch!=0 || F.Vaulting() || F.Spent!=1 || !F.Pos.Equals(Locked,.01)) return false;
        UE_LOG(LogTemp,Display,TEXT("VMNavTest vault ascent, clearance, descent and midair interrupt passed"));
        return true;
    }

    static bool RootTest(AVMState& State)
    {
        // The deployment lane is clear. Suppress attacks and fresh arrivals
        // while a single pursuer is frozen, rooted, then free to move.
        TGuardValue<TArray<FVMFoe>> Enemies(State.Foes,{});
        TGuardValue<int32> Pending(State.Pending,0);
        TGuardValue<int32> SpawnIndex(State.SpawnIndex,0);
        FVMFoe& F=State.Foes.AddDefaulted_GetRef();
        F.Pos=State.Level.Start+FVector(95,0,0);
        F.Yaw=0;
        F.Arrival=1;
        F.Wait=2;
        F.HP=F.MaxHP=100;
        constexpr float Dt=1.f/16.f;
        F.Freeze=Dt;
        F.RootTime=3*Dt;
        F.ControlLock=4*Dt;
        F.RecoilTravel=FVector(12,0,0);
        State.Simulate(Dt);
        const FVector Pushed=F.Pos;
        if(F.RootTime!=2*Dt || F.ControlLock!=3*Dt || Pushed.X<=State.Level.Start.X+95 || F.Yaw!=0) return false;
        F.RecoilTravel=FVector::ZeroVector;
        State.Simulate(Dt);
        if(!F.Pos.Equals(Pushed,.01) || F.Speed!=0 || F.Yaw==0) return false;
        State.Simulate(Dt);
        if(F.RootTime>0 || F.Pos.X>=Pushed.X || F.ControlLock!=Dt) return false;
        State.Simulate(Dt);
        return F.ControlLock==0;
    }

    static bool CueTest(AVMState& State)
    {
        const FVector Front=FVector::ForwardVector,Right=FVector::RightVector;
        const FVector V=State.Level.Start+FVector(0,0,90);
        if(Bearing(V+Front,V,Right)!=FVector2D(0,-1) || Bearing(V-Front,V,Right)!=FVector2D(0,1) ||
           Bearing(V+Right,V,Right)!=FVector2D(1,0) || Bearing(V-Right,V,Right)!=FVector2D(-1,0) ||
           Bearing(V+Right,V,-Front)!=FVector2D(0,-1)) return false;
        FVMFoe F;
        F.Pos=F.Source=State.Level.Start+Front*125;
        F.Target=State.Level.Start;
        F.Attack=.15f;
        const auto Bite=F.Strikes(&State.Level)[0];
        if(GroundCue(F) || !Threatens(State,F,Bite,V) || Threatens(State,F,Bite,V+Right*259) ||
           Threatens(State,F,Bite,V+FVector(0,0,210))) return false;
        State.Level.Solids.Emplace(V+FVector(35,-75,-90),V+FVector(70,75,120));
        const bool Blocked=!Threatens(State,F,Bite,V);
        State.Level.Solids.Pop();
        if(!Blocked) return false;
        F.Type=2; F.Pattern=2;
        F.Pos=F.Source=State.Level.Start+Front*625;
        const auto Dart=F.Strikes(&State.Level)[0];
        if(GroundCue(F) || !Threatens(State,F,Dart,V) || !Threatens(State,F,Dart,V+Front*300) ||
           Threatens(State,F,Dart,V+Right*365)) return false;
        F.Breed=VMBeast::Glassray;
        F.Pattern=Choose(F,625,true);
        if(!GroundCue(F)) return false;
        F.Breed=0; F.Type=1; F.Pattern=5;
        if(GroundCue(F)) return false;
        F.Boss=true;
        return GroundCue(F);
    }

    static bool AttackTest()
    {
        TSet<int32> Seen;
        FVMFoe F;
        F.Source=FVector(0,0,0);
        F.Target=FVector(900,120,0);
        F.MaxHP=100;
        for(int Role=0;Role<3;Role++)
        for(int Form=0;Form<18;Form++)
        for(int Phase=0;Phase<=3;Phase++)
        for(int Seq=0;Seq<3;Seq++)
        for(float Distance:{100.f,450.f,950.f})
        {
            F.Type=Role;
            F.Variant=Form;
            F.Boss=Phase>0;
            F.HP=Phase==0?100.f:130.f-Phase*33.f;
            if(F.Phase()!=FMath::Max(0,Phase-1)) return false;
            F.Sequence=Seq;
            F.Pattern=Choose(F,Distance,true);
            if(Seen.Contains(F.Pattern)) continue;
            Seen.Add(F.Pattern);
            const auto Strikes=F.Strikes();
            if(Strikes.IsEmpty() || Strikes.Num()>5 || !F.SkillName()[0]) return false;
            for(const auto& Zone:Strikes)
            {
                if(Zone.At<=.2f || Zone.At>=1 || Zone.Radius<=0 ||
                    Zone.A.ContainsNaN() || Zone.B.ContainsNaN()) return false;
                if(!Shoots(F.Pattern)) continue;
                const FVector Middle=Orb(F,Zone,(Zone.At+.2f)*.5f);
                const FVector End=Orb(F,Zone,Zone.At);
                if(Middle.Z<30 || FVector::Dist(End,Zone.B+FVector(0,0,14))>.1) return false;
            }
        }
        UE_LOG(LogTemp,Display,TEXT("VMNavTest reached %d distinct attack patterns across 3 roles and 3 boss phases"),Seen.Num());
        return Seen.Num()==12;
    }

    // Check both sides of each incline against real world collision. The
    // analytic query drives bullets and NPCs, the slab drives characters.
    static bool Probe(AVMState* State,FVector Point,FVector Direction,FVector Normal)
    {
        FHitResult Hit;
        const FVector From=Point-Direction*96;
        const FVector To=Point+Direction*46;
        const bool Blocked=State->GetWorld()->LineTraceSingleByObjectType(Hit,From,To,
            FCollisionObjectQueryParams(ECC_WorldStatic));
        FVector Actual;
        const float Range=State->Trace(From,Direction,142,&Actual);
        if (!Blocked || FMath::Abs(Hit.Distance-96)>2 || FMath::Abs(Range-96)>.2f ||
            (Hit.ImpactNormal|Normal)<.995 || (Actual|Normal)<.995 ||
            !State->Clear(From,Point-Direction*3) || State->Clear(From,To))
        {
            UE_LOG(LogTemp,Error,TEXT("VMNavTest surface %s collision=%.2f ray=%.2f face=%s expected=%s"),
                *Point.ToString(),Hit.Distance,Range,*Actual.ToString(),*Normal.ToString());
            return false;
        }
        return true;
    }

    static bool Cross(const FVMLevel& L,FVector From,FVector To)
    {
        const FVector Along=(To-From).GetSafeNormal2D();
        FVector At=From;
        for(int32 I=0; I<500 && FVector::Dist(At,To)>12; ++I)
        {
            const FVector Next=Advance(L,At,Along*12,53);
            if(FMath::Abs(FVector::Dist(Next,At)-12)>.1 ||
               (Next.Z-At.Z)*(To.Z-From.Z)<=0 || !Walkable(L,At,Next,52)) return false;
            At=Next;
        }
        return FVector::Dist(At,To)<=12;
    }

    static bool SurfaceTest(AVMState* State)
    {
        const FVMLevel& L=State->Level;
        int32 Ramps=0,Checks=0,Crossings=0,Ceilings=0;
        for(const FVMGrade& G:L.Grades)
        {
            if(FMath::Abs(G.B.Z-G.A.Z)<1) continue;
            ++Ramps;
            const FVector Across=FVector::UpVector^(G.B-G.A).GetSafeNormal2D();
            const FVector Normal=((G.B-G.A)^Across).GetSafeNormal();
            // Bands span the room, including sections under walls. Sweep
            // lateral lanes until a clear crossing is found.
            bool Crossed=false;
            for (int32 I=0;I<49 && !Crossed;++I)
            {
                const FVector Shift=Across*((I%2?-1.:1.)*((I+1)/2)*G.Width/50.);
                const FVector A=FMath::Lerp(G.A,G.B,.09)+Shift;
                const FVector B=FMath::Lerp(G.A,G.B,.91)+Shift;
                if(!Walkable(L,A,B,54) || !L.FloorNormal(A).Equals(Normal,.001) ||
                    !L.FloorNormal(B).Equals(Normal,.001)) continue;
                for (double U:{.1,.5,.9})
                {
                    if(!Probe(State,FMath::Lerp(A,B,U),-FVector::UpVector,Normal)) return false;
                    ++Checks;
                }
                if(!Cross(L,A,B) || !Cross(L,B,A))
                {
                    UE_LOG(LogTemp,Error,TEXT("VMNavTest grade traversal %s to %s"),*A.ToString(),*B.ToString());
                    return false;
                }
                // Fan projectiles and ground effects at different heights
                // should share the same destination geometry as the HUD.
                FVMFoe F;
                F.Type=2;
                F.Source=A;
                F.Target=B;
                for(F.Pattern=0;F.Pattern<12;++F.Pattern)
                    for(const FVMStrike& Z:F.Strikes(&L))
                    {
                        if(FMath::Abs(Z.A.Z-L.Floor(Z.A))>.01 || FMath::Abs(Z.B.Z-L.Floor(Z.B))>.01)
                            return false;
                        if(Shoots(F.Pattern) && !Orb(F,Z,Z.At).Equals(Z.B+FVector(0,0,14),.1)) return false;
                    }
                Crossed=true;
                Crossings+=2;
            }
            if(!Crossed)
            {
                UE_LOG(LogTemp,Error,TEXT("VMNavTest no open lane along incline %s to %s"),*G.A.ToString(),*G.B.ToString());
                return false;
            }
        }
        for(const FBox& Roof:L.Roofs)
        {
            FVector Point=Roof.GetCenter();
            Point.Z=Roof.Min.Z;
            if(!Walkable(L,Point,Point,1)) continue;
            if(!Probe(State,Point,FVector::UpVector,-FVector::UpVector)) return false;
            ++Ceilings;
        }
        UE_LOG(LogTemp,Display,TEXT("VMNavTest inclines=%d floor probes=%d uphill/downhill crossings=%d ceilings=%d"),
            Ramps,Checks,Crossings,Ceilings);
        return Crossings>0;
    }
}

// Test the deployed geometry without moving a live player or consuming
// stream state. A Bulwark walks from each arrival to the deployment lane
// in short strides, using the same line tests and steering as Simulate.
bool VMNavTest(AVMState* State)
{
    if (!State || State->Level.Spawns.IsEmpty()) return false;
    if (!VMNav::BreedTest(*State))
    {
        UE_LOG(LogTemp,Error,TEXT("VMNavTest breed roster, signature or healing mismatch"));
        return false;
    }
    if (!VMNav::FamilyTest())
    {
        UE_LOG(LogTemp,Error,TEXT("VMNavTest destination clans, leadership or signature attack mismatch"));
        return false;
    }
    if (!VMNav::DifficultyTest())
    {
        UE_LOG(LogTemp,Error,TEXT("VMNavTest route formations or difficulty scaling mismatch"));
        return false;
    }
    if (!VMNav::RosterTest())
    {
        UE_LOG(LogTemp,Error,TEXT("VMNavTest enemy health, ranged mix or boss roster mismatch"));
        return false;
    }
    if (!VMNav::CueTest(*State))
    {
        UE_LOG(LogTemp,Error,TEXT("VMNavTest directional warning, cover or selective ground cue mismatch"));
        return false;
    }
    if (!VMNav::AttackTest())
    {
        UE_LOG(LogTemp,Error,TEXT("VMNavTest invalid attack geometry or phase selection"));
        return false;
    }
    if (!VMNav::PressureTest(*State))
    {
        UE_LOG(LogTemp,Error,TEXT("VMNavTest pack timing, lead or boss follow-up mismatch"));
        return false;
    }
    if (!VMNav::VaultTest(*State))
    {
        UE_LOG(LogTemp,Error,TEXT("VMNavTest melee vault mismatch"));
        return false;
    }
    if (!VMNav::RootTest(*State))
    {
        UE_LOG(LogTemp,Error,TEXT("VMNavTest root, displacement or control immunity timing mismatch"));
        return false;
    }
    if(!VMNav::SurfaceTest(State)) return false;
    const FVMLevel& L=State->Level;
    const FVector Eye=L.Start+FVector(0,0,156);
    const float FloorDistance=State->Trace(Eye,-FVector::UpVector,2000);
    FVector WallNormal;
    const float WallDistance=State->Trace(Eye,-FVector::ForwardVector,2000,&WallNormal);
    if (FMath::Abs(FloorDistance-156)>.1f ||
        FMath::Abs(WallDistance-(Eye.X-L.Bounds.Min.X))>.1 ||
        !WallNormal.Equals(FVector::ForwardVector,.001) ||
        State->Clear(Eye,Eye-FVector(640,0,0)) ||
        !State->Clear(Eye,Eye+FVector(0,0,97)))
    {
        UE_LOG(LogTemp,Error,TEXT("VMNavTest ray mismatch floor=%.2f wall=%.2f"),FloorDistance,WallDistance);
        return false;
    }
    int32 Routed=0;
    for (int32 I=0;I<L.Spawns.Num();++I)
    {
        FVector Pos=L.Spawns[I];
        constexpr float Width=53;
        if (!VMNav::Walkable(L,Pos,L.Start,Width)) ++Routed;
        FVector Goal=Pos;
        for (int32 Step=0; Step<480 && FVector::Dist2D(Pos,L.Start)>115; ++Step)
        {
            if (VMNav::Walkable(L,Pos,L.Start,Width-.5f)) Goal=L.Start;
            else if(FVector::DistSquared2D(Pos,Goal)<58*58) Goal=State->Waypoint(Pos,L.Start,Width);
            const FVector Delta=Goal-Pos;
            const FVector Next=VMNav::Advance(L,Pos,Delta.GetSafeNormal2D()*FMath::Min(58.,Delta.Size2D()),Width);
            if (!VMNav::Walkable(L,Pos,Next,Width-1) || FMath::Abs(Next.Z-L.Floor(Next))>.01 ||
                FMath::Abs(Next.Z-Pos.Z)>FVector::Dist2D(Pos,Next)*.5+.05)
            {
                UE_LOG(LogTemp,Error,TEXT("VMNavTest obstruction at spawn %d step %d"),I,Step);
                return false;
            }
            Pos=Next;
        }
        if (FVector::Dist2D(Pos,L.Start)>115)
        {
            UE_LOG(LogTemp,Error,TEXT("VMNavTest no route from spawn %d layout %d pos=%s goal=%s"),
                I,State->Run.Layout(),*Pos.ToString(),*Goal.ToString());
            return false;
        }
    }
    UE_LOG(LogTemp,Display,TEXT("VMNavTest rays passed, %d spawns reached start, %d required pathfinding"),L.Spawns.Num(),Routed);
    return true;
}

// Place both real leaders on the deployment apron in their encounter
// order. Gate state holds their AI while breathing and ornament poses run.
void VMFamilyLineup(AVMState* State,AVMPilot* Pilot)
{
    if(!State || !Pilot || !Pilot->GetController() || !State->Run.Branched()) return;
    Pilot->Menu(VM::None);
    Pilot->MessageTime=0;
    Pilot->Kit.HP=Pilot->Kit.MaxHP();
    State->Run.Stage=VM::Gate;
    const FVector Base=State->Level.Start;
    State->Foes.Reset();
    FRandomStream Rolls;
    FVMRun Stage=State->Run;
    for(int32 I=0;I<2;++I)
    {
        Stage.Leg=I?6:3;
        Stage.Route=3;
        auto& F=State->Foes.Add_GetRef(VMNav::MakeFoe(Stage,0,0,true,Rolls));
        F.Arrival=1;
        F.Pos=Base+FVector(F.Type==0?415:540,(I?1:-1)*(F.Type==0?157:205),0);
        F.Pos.Z=State->Level.Floor(F.Pos);
        F.Yaw=float((Base-F.Pos).Rotation().Yaw)+(I?12.f:-12.f);
    }
    Pilot->SetActorLocation(Base+FVector(0,0,94),false,nullptr,ETeleportType::TeleportPhysics);
    Pilot->GetController()->SetControlRotation(FRotator(-8,0,0));
}

// VMWorldReview uses a fresh deployment apron per row. Render the same
// living geometry and idle animation used by the gameplay puppets.
void VMEnemyLineup(AVMState* State,AVMPilot* Pilot,int32 Role)
{
    if(!State || !Pilot || !Pilot->GetController() || Role<0 || Role>2) return;
    const FVector Here=State->Level.Start;
    const double Gap=Role==0?168.:245.;
    const double Depth=Role==0?419.:608.;
    State->Foes.Reset();
    State->Run.Stage=VM::Gate;
    for(int32 I=0;I<4;++I)
    {
        auto& F=State->Foes.AddDefaulted_GetRef();
        F.Breed=1+4*Role+I;
        F.Type=Role;
        F.Arrival=1;
        F.HP=F.MaxHP=150;
        F.Pos=Here+FVector(Depth,(I-1.5)*Gap,0);
        F.Yaw=float((Here-F.Pos).Rotation().Yaw)+(I%2?14.f:-14.f);
    }
    Pilot->GetController()->SetControlRotation(FRotator(Role==0?-19.:-10.,0,0));
}
#endif // !UE_BUILD_SHIPPING

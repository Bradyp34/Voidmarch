#include "VMRelic.h"
#if !UE_BUILD_SHIPPING

// Run after the verifier has aimed at the real second-room crate. Keep the
// preview, actors and checkpoint isolated from the ordinary purchase next tick.
bool VMRelic::Test(AVMState* S,AVMPilot* P)
{
    if(!S || !P || !S->Test || !S->HasAuthority() || S->GetNetMode()!=NM_Standalone ||
       S->Run.Stage!=VM::Gate || P->State!=S || S->Team().Num()!=1) return false;
    const FVMDrop* Found=S->Drops.FindByPredicate([](const FVMDrop& D){return D.Cost>0;});
    if(!Found || P->NearestDrop()!=Found->ID) return false;
    const FVMDrop Crate=*Found;
    TGuardValue<FVMKit> Original(P->Kit,FVMKit());
    TGuardValue<FVMRun> Run(S->Run,S->Run);
    TGuardValue<TObjectPtr<UVMProfile>> Profile(S->Profile,NewObject<UVMProfile>(S));
    TGuardValue<TArray<FVMDrop>> Drops(S->Drops,{Crate});
    TGuardValue<TMap<int32,TWeakObjectPtr<AActor>>> Models(S->FieldModels,{});
    TGuardValue<TArray<FVMEffect>> Effects(S->Effects,{});
    TGuardValue<float> Volume(P->Volume,0),Message(P->MessageTime,0);
    TGuardValue<FString> Notice(P->Notice,FString());
    auto& K=P->Kit;
    K.Relics=FullMask;
    K.HP=K.MaxHP();
    const float Before=K.MaxHP();
    K.Money=Crate.Cost-1;
    S->FieldTick();
    const auto Model=S->FieldModels.FindRef(Crate.ID);
    P->Interact();
    const bool Denied=K.Money==Crate.Cost-1 && K.MaxHP()==Before && S->Drops.Num()==1 &&
        Model.IsValid() && Model->GetLifeSpan()==0 && P->Notice.Contains(TEXT("salvage"));

    K.Money=2*Crate.Cost;
    const bool Preview=Label(Crate,K).Contains(TEXT("Vital shard"));
    P->Interact();
    S->FieldTick();
    S->TryDrop(P,Crate.ID); // A second request for an already opened case.
    const bool Bought=S->Drops.IsEmpty() && K.Money==Crate.Cost && K.Relics==FullMask &&
        K.MaxHP()==Before+ShardHP && K.HP==K.MaxHP() && P->Notice.Contains(TEXT("Vital shard")) &&
        Model.IsValid() && Model->GetLifeSpan()>0;
    const bool Saved=S->Profile->Field.IsEmpty() && S->Profile->Kits.Num()==1 &&
        FVMKit::StaticStruct()->CompareScriptStruct(&S->Profile->Kits[0],&K,0);

    // Consuming Second heart makes it eligible for a mystery roll again.
    S->Drops.Add(Crate);
    K.Relics&=~(1<<5);
    const bool Mystery=Label(Crate,K).Contains(TEXT("Mystery relic"));
    S->TryDrop(P,Crate.ID);
    const bool Restored=K.Relics==FullMask && K.Money==0 && K.MaxHP()==Before+ShardHP &&
        P->Notice.Contains(VM::Artifacts[5].Name) && S->Drops.IsEmpty();
    if(auto* Actor=Model.Get()) Actor->Destroy();
    for(const auto& Effect:S->Effects) if(auto* Actor=Effect.Actor.Get()) Actor->Destroy();
    UE_LOG(LogTemp,Display,TEXT("VM RELIC denied=%d preview=%d acquired=%d saved=%d missing=%d"),
        int(Denied),int(Preview),int(Bought),int(Saved),int(Mystery && Restored));
    return Denied && Preview && Bought && Saved && Mystery && Restored;
}
#endif // !UE_BUILD_SHIPPING

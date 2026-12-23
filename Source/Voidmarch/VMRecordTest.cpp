#include "VMGame.h"
#if !UE_BUILD_SHIPPING
#include "Kismet/GameplayStatics.h"

bool VMRecordTest(const UVMProfile* Profile)
{
    if(!Profile || Profile->Debriefs.Num()!=6) return false;
    auto Reload=[](UVMProfile* Save)->UVMProfile*
    {
        TArray<uint8> Bytes;
        if(!UGameplayStatics::SaveGameToMemory(Save,Bytes)) return nullptr;
        auto* Copy=Cast<UVMProfile>(UGameplayStatics::LoadGameFromMemory(Bytes));
        if(Copy) Copy->Migrate();
        return Copy;
    };
    const FString Old=TEXT("Luna    /    Lost    /    8 kills    /    04:31");
    auto* Legacy=NewObject<UVMProfile>();
    Legacy->History.Add(Old);
    Legacy->Inventory.Coat=3;
    Legacy->Account.CanResume=true;
    Legacy->Checkpoint.CoatMask=15;
    Legacy->Checkpoint.Leg=2;
    auto* Copy=Reload(Legacy);
    if(!Copy || Copy->Debriefs.Num()!=1 || Copy->Debriefs[0].Summary!=Old ||
        !Copy->Debriefs[0].Loadouts.IsEmpty() || !Copy->Debriefs[0].Difficulty.IsEmpty() || Copy->Debriefs[0].ExpeditionSeconds!=-1 ||
        Copy->Checkpoint.Difficulty()!=TEXT("Unknown") || Copy->Account.CoatMask!=1 ||
        Copy->Inventory.Coat!=0 || Copy->FinishFor(TEXT("Captain"))!=0) return false;
    Copy->Account.CoatMask|=1<<2;
    Copy->Crew={TEXT("guest"),TEXT("Captain"),TEXT("other")};
    Copy->Kits.SetNum(3);
    Copy->Kits[0].Coat=2;
    Copy->Kits[1].Coat=3;
    Copy->Kits[2].Coat=MAX_int32;
    Copy->Finishes.Add(TEXT("stale"),3);
    Copy=Reload(Copy);
    if(!Copy || Copy->FinishFor(TEXT("guest"))!=2 || Copy->FinishFor(TEXT("stale"))!=0 ||
        Copy->Kits[1].Coat!=0 || Copy->Kits[2].Coat!=0 || Copy->Account.OwnsFinish(3)) return false;

    auto* Mixed=DuplicateObject<UVMProfile>(Profile,GetTransientPackage());
    Mixed->History.Add(Old);
    Copy=Reload(Mixed);
    if(!Copy) return false;
    Copy=Reload(Copy);
    return Copy && !Copy->Account.CanResume && Copy->Account.OwnsFinish(2) &&
        !Copy->Account.OwnsFinish(3) && Copy->FinishFor(TEXT("Captain"))==2 &&
        Copy->Debriefs.Num()==7 && Copy->Debriefs.Last().Summary==Old &&
        Copy->Debriefs[0].ExpeditionSeconds>=0 && Copy->Debriefs[0].Seed==Profile->Debriefs[0].Seed &&
        Copy->Debriefs[0].ExpeditionSeconds==Profile->Debriefs[0].ExpeditionSeconds &&
        Copy->Debriefs[0].CrewTaken==Profile->Debriefs[0].CrewTaken && Copy->Debriefs[5].FirstClear &&
        Copy->Debriefs[0].Loadouts.Num()==1 && Copy->Debriefs[0].Loadouts[0].Suit.Contains(TEXT("Ice glass")) &&
        Copy->Debriefs[5].Difficulty==Profile->Debriefs[5].Difficulty;
}
#endif

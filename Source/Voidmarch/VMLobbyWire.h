#pragma once
#include "CoreMinimal.h"

// The browser takes its address from the received datagram. No text supplied by
// another player is used as a hostname, travel option, or lobby label.
struct FVMListing
{
    FString Name, Address;
    int32 Port=0, Players=0;
    FString Id;
    double LastSeen=0;
};

// Per-world, game-thread only. Private authentication and admission are
// transient, separate from game state replication and the profile.
class FVMLobbyWire
{
public:
    FVMLobbyWire();
    ~FVMLobbyWire();
    bool Host(int32 Port,bool bPrivate);
    void Stop();
    void Tick(int32 Players=0,bool bJoinable=true);
    const FString& Code() const;
    const FString& Name() const;
    bool Consume(const FString& Address,const FString& Ticket);

    bool Browse();
    void Refresh();
    const TArray<FVMListing>& Listings() const;
    bool Resolve(const FString& Code);
    bool Resolving() const;
    bool TakeInvite(FVMListing& Out,FString& Ticket);
    const FString& Error() const {return Failure;}

private:
    struct FState;
    TUniquePtr<FState> State;
    FString Failure;
    bool Open(bool bHost);
};

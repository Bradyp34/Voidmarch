#pragma once
#include "VMLobbyWire.h"
class AVMState;
class AVMPilot;
class APlayerController;

// Local to the current world. Never replicate credentials or save a host's
// visibility into the campaign. A new game always starts offline.
struct FVMLobby
{
    enum EMode : int32 { Offline, Private, Public };
    int32 Mode=Offline;
    FString Code,Name,Status;
    TArray<FVMListing> Rooms;
    bool Searching=false,Connecting=false;

    void Begin(AVMState& S);
    void Stop(AVMState& S);
    void HostTick(AVMState& S);
    void LocalTick(AVMPilot& P);
    void Menu(AVMPilot& P,int Previous);
    void Choose(AVMPilot& P,int Slot);
    void Input(AVMPilot& P,APlayerController& PC,float Dt,float X,float Y,bool Confirm);
    void Back(AVMPilot& P);
    void Start(AVMPilot& P);
    void Leave(AVMPilot& P);
    // Verify admission before map travel, and recheck the same admission
    // when the remote player actually spawns.
    bool Admit(const FString& Address,const FString& Options,bool Joining);

private:
    FVMLobbyWire Wire;
    TMap<FString,double> Granted;
    bool Traveling=false,AutoFocus=false,Browsing=false;
    double NextScan=0,Deadline=0;
    int Horizontal=0;
    float Repeat=0;
    bool SetMode(AVMPilot& P,int Requested,bool Rotate=false);
    void StopHost(AVMPilot& P);
    void Travel(AVMPilot& P,const FVMListing& Game,const FString& Ticket);
    void Refresh();
    void Failed(const FString& Why);
};

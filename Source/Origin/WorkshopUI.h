// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "CoreMinimal.h"
#include "Workshop.h"
#include "ClayField.h"

// Only valid for the current interaction. Regional arrays can change order
// when a neighbouring tile is retired, so the page holds sites, not indices.
enum class EWorkSite {Rack,Table,Oven};
struct FWorkshopSite {
    EWorkSite Type=EWorkSite::Rack;
    FVector At=FVector::ZeroVector;
    Grove::Spot Chamber{};
};
struct FWorkshopUnit {
    Grove::BrickBench* Tray=nullptr;
    Grove::Chamber* Room=nullptr;
    int Rack=-1;
    bool Valid()const{return Tray || Room;}
};
struct FWorkshopPage {
    bool Open=false,Confirm=false,More=false;
    TArray<FWorkshopSite> Units;
    TArray<FVector> Containers;
    int Selected=0,From=-1,To=-1;
    FVector2D Pointer{720.,402.};
    FString Note;
    bool Failed=false;
    void Message(FString S,bool Error=false){Note=MoveTemp(S);Failed=Error;}
    static constexpr double Reach=280.;
    bool IsNear(FVector Eye,FVector P)const{
        return (P-Eye).Size2D()<=Reach && FMath::Abs(P.Z-Eye.Z+148.)<=90.;
    }
};

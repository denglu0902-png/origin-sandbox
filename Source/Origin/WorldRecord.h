// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "StandingWood.h"
#include "Workshop.h"
#include "Ground.h"
#include "ClayField.h"
#include "Mating.h"

namespace OriginWorld {
// No UE component pointers or input states are stored. Opening the inventory,
// starting a stroke or moving a ghost does not create a second physical item.
// Every region owns a half-open 64 m square. Floor division assigns
// border samples, including negative coordinates, to a single writer.
inline constexpr int RegionSide=8,RequiredCells=9;
inline FIntPoint RegionOf(FIntPoint Cell){
    return {int(std::floor(Cell.X/double(RegionSide))),int(std::floor(Cell.Y/double(RegionSide)))};
}
inline FIntPoint TreeRegion(FIntVector Id){return RegionOf({Id.X,Id.Y});}
inline FIntPoint SampleRegion(FIntPoint P){
    return RegionOf({Grove::Land::Cell(double(P.X)*Grove::Land::Grid),Grove::Land::Cell(double(P.Y)*Grove::Land::Grid)});
}
inline FIntPoint SiteRegion(FVector Site){
    return RegionOf({Grove::Land::Cell(Site.X),Grove::Land::Cell(Site.Y)});
}
inline bool Regional(const Mating::Installed& Item){
    // A work surface owns global crafting slots. Extra-large assemblies
    // may reach further than the neighbourhood of their anchor point.
    return !Item.Desk && Item.Model.Bounds.GetExtent().Size2D()*.1<=1600.;
}
// Motion is transient. At rest the contact normal and the angle around
// the stem must survive unloading, as well as the actual region of rest.
struct Loose {
    Grove::WoodPlan Plan;
    bool Mud=false,Snapped=false;
    // Millimetres. A tapered stem keeps both radii until it is cut/picked up.
    int Length=0,Diameter=0,Tip=0,Riven=0; // rough cut on butt (1) / tip (2)
    FVector Site{},Normal=FVector::UpVector;
    double Yaw=0.,Roll=0.;
    double Moisture=Grove::WorldTime::Fresh,GroundSince=0.;
    bool Round()const{return Length>0;}
    FVector Half()const{
        if(Round()) return FVector(Length,Diameter,Diameter)*.05;
        return Mud?FVector(9.,8.,5.5):FVector(Plan.Base.W,Plan.Base.H,Plan.Thickness)*.05;
    }
    FQuat Frame()const{
        return FQuat::FindBetweenNormals(FVector::UpVector,Normal)*FQuat(FVector::UpVector,Yaw);
    }
    FQuat Rotation()const{
        return Round()?Frame()*FQuat(FVector::ForwardVector,Roll):Frame();
    }
    FVector Velocity{};
    FQuat Initial=FQuat::Identity;
    double Age=0.,Quiet=0.,TurnRate=0.,RollRate=0.,Mass=0.;
    bool Active=false,Seated=false;
};
struct Carrier {
    FVector Site=FVector::ZeroVector;
    double Angle=0.;
    Grove::Freight Box;
    double Radius()const{return Box.Wheels?63.:50.;}
};
struct FormingRack {
    FVector Site=FVector::ZeroVector;
    double Angle=0.;
    Grove::Workshop::RackJob Job;
};
struct Area {
    TArray<FormingRack> Racks;
    TArray<Carrier> Cargo;
    TMap<FIntPoint,float> Dents;
    TSet<FIntPoint> Quarried;
    TMap<FIntVector,FOriginStem> Trees;
    TArray<Mating::Installed> Objects;
    TArray<Loose> Drops;
    bool Empty()const{return Racks.IsEmpty() && Cargo.IsEmpty() && Drops.IsEmpty() && Dents.IsEmpty() && Quarried.IsEmpty() && Trees.IsEmpty() && Objects.IsEmpty();}
};
using Areas=TMap<FIntPoint,Area>;
struct Page {
    int64 Modified=0;
    int Bytes=0;
    uint32 Check=0;
    int Taken=0;
};
using Directory=TMap<FIntPoint,Page>;
inline int RadiusTo(FIntPoint Cell,FIntPoint Key){
    const auto Corner=Key*RegionSide,End=Corner+FIntPoint(RegionSide-1,RegionSide-1);
    return FMath::Max(FMath::Max3(0,Corner.X-Cell.X,Cell.X-End.X),FMath::Max3(0,Corner.Y-Cell.Y,Cell.Y-End.Y));
}
struct Record : Area {
    FVector Eye=FVector(-120.,0.,164.);
    double Yaw=0.,Pitch=-28.;
    Grove::Inventory Pack;
    bool Hauling=false;
    Carrier Transit;
    Grove::Effort Body;
    Grove::Terrain Soil;
    Grove::ClayField Clay;
    Grove::WorldTime Clock;
    Grove::BrickBench Forms;
    Grove::Workbench Table;
    Grove::MortiseSet Furniture;
    bool BuiltSet=false;
    FVector Station=FVector::ZeroVector;
    double TableAngle=0.;
    Areas Updates;
};
struct Slots {
    FString Path;
    int Current=-1;
    int64 Revision=0;
    bool Protected=false,Recovered=false;
    Directory Index;
    bool Legacy=false,RepairAll=false;
    int Written=0,Mirrored=0;
    FString File(int Side)const;
    static FString AreaFile(const FString& Folder,int Side,FIntPoint Key);
    static bool Fetch(const FString& Folder,int Side,FIntPoint Key,const Page& Expected,Area& Out);
    bool Read(Record& World);
    bool Store(Record& World);
};
}

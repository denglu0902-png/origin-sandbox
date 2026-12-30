// SPDX-License-Identifier: MPL-2.0
#include "Origin.h"
#include "Camera/CameraComponent.h"
#include "GroveGeometry.h"

using namespace Grove;
using namespace GroveArt;
using OriginWorld::FormingRack;

void AOriginWalker::DrawRack(int I){
    const auto& R=Racks[I];
    auto& Mesh=RackMeshes[I];
    if(!Mesh){
        Mesh=StandMesh();
        Mesh->SetRelativeLocationAndRotation(R.Site,FRotator(0.,R.Angle,0.));
        Geo Frame,Mold,ClayFill,Blank,Ready,Roof;
        const C Oak(.71,.43,.21),Pine(.99,.81,.56);
        for(double X:{-23.,23.}) for(double Y:{-36.,36.})
            Box(Frame,V(X,Y,36.),V(3,3,36),Oak);
        for(double Y:{-36.,36.}) Box(Frame,V(0,Y,37.),V(27,2,3),Oak);
        for(double X:{-23.,23.}) Box(Frame,V(X,0,65.),V(3,40,4),Oak);
        for(int J=-2;J<=2;J++) Box(Frame,V(J*12.,0,73.),V(5.75,43,2.4),Pine);
        // A mould on the left, a slatted drying board on the right.
        for(double S:{-1.,1.}){
            Box(Mold,V(0,-20.+S*8.,79.),V(13,1.3,3.8),Oak);
            Box(Mold,V(S*12.,-20.,79.),V(1.3,7,3.8),Oak);
        }
        for(int J=-2;J<=2;J++) Box(Mold,V(J*6.,20.,76.6),V(2.45,13.,1.2),Oak);
        Box(ClayFill,V(0,-20.,79.),V(10.4,6.5,3.7),C(.61,.25,.075));
        Box(Blank,V(0,20.,81.4),V(10.4,6.5,3.6),C(.67,.29,.10));
        Box(Ready,V(0,20.,81.4),V(10.,6.3,3.6),C(.96,.75,.48));
        for(double S:{-1.,1.}) Roof.Tube(V(24,S*38.,75.),V(24,S*38.,137.),2.,2.,Oak,8);
        for(int J=-3;J<=3;J++)
            Box(Roof,V(J*10.,0,135.+J*1.2),V(5.4,47.,1.7),Oak);
        Frame.Push(Mesh,0,TEXT("fine_grained_wood"));
        Mold.Push(Mesh,1,TEXT("cut_wood"));
        ClayFill.Push(Mesh,2,TEXT("mossy_rock"));
        Blank.Push(Mesh,3,TEXT("mossy_rock"));
        Ready.Push(Mesh,4,TEXT("mossy_rock"));
        Roof.Push(Mesh,5,TEXT("fine_grained_wood"));
    }
    const auto& F=R.Job.Form;
    Mesh->SetMeshSectionVisible(2,F.InFrame!=Empty);
    Mesh->SetMeshSectionVisible(3,F.Board==Wet);
    Mesh->SetMeshSectionVisible(4,F.Board==Dry);
    Mesh->SetMeshSectionVisible(5,F.Covered);
    if(F.Board==Wet) DryingRacks.Add(I);else DryingRacks.Remove(I);
}
void AOriginWalker::RemoveRack(int I){
    DryingRacks.Remove(I);
    const int Last=Racks.Num()-1;
    if(I!=Last && DryingRacks.Remove(Last)) DryingRacks.Add(I);
    if(RackMeshes[I]) RackMeshes[I]->DestroyComponent();
    RackMeshes.RemoveAtSwap(I,1,EAllowShrinking::No);
    Racks.RemoveAtSwap(I,1,EAllowShrinking::No);
}
void AOriginWalker::AdvanceRacks(){
    if(DryingRacks.IsEmpty()) return;
    TArray<int,TInlineAllocator<8>> Finished;
    for(int I:DryingRacks) if(Racks[I].Job.AdvanceTo(Clock.Seconds)) Finished.Add(I);
    // Do not dirty a region every frame. A saved sample and the world time
    // fully determine drying until the player changes a tray or cover.
    for(int I:Finished) DrawRack(I);
}
bool AOriginWalker::BuildRack(){
    if(!TableBuild.Ready()){Say(TEXT("先按 J 搭好自己的第一张工作桌"));return false;}
    if(!Pack.Bare() || Airborne || Working || Hauling){Say(TEXT("请站稳并按 E 腾出双手"));return false;}
    if(Pack.Bag[Slat]<Workshop::RackCost){Say(TEXT("独立制坯台连木模需 8 根木条，石斧劈一段原木可得 4 根"));return false;}
    const V Ray=View->GetForwardVector(),Eye=EyesOnMap();
    if(Ray.Z>-.38){Say(TEXT("请对准前方约一米半的平地"));return false;}
    V P=Eye+Ray*((SoilOffset(Eye)-Eye.Z)/Ray.Z);
    P=Eye+Ray*((SoilOffset(P)-Eye.Z)/Ray.Z);
    const double Range=(P-MapPosition()).Size2D();
    if(Range<92. || Range>228. || !CargoRoom(P,54.)){
        Say(TEXT("这里放不下制坯台，请对准一至两米外的平坦空地"));return false;
    }
    for(int J=0;J<8;J++){
        if(FMath::Abs(SoilOffset(P+Rad(J*PI/4.)*47.)-P.Z)>3.){
            Say(TEXT("地面不平，换一处再搭"));return false;
        }
    }
    FormingRack R;
    R.Site=P;R.Angle=FRotator::NormalizeAxis(Yaw);R.Job.Sampled=Clock.Seconds;
    Pack.Bag[Slat]-=Workshop::RackCost;
    RackMeshes.Add(nullptr);
    DrawRack(Racks.Add(MoveTemp(R)));
    MarkRegion(OriginWorld::SiteRegion(P));
    Say(TEXT("制坯台已搭好    按 L 选择料箱、备料和开工"));
    return true;
}
int AOriginWalker::RackAt(V P)const{
    return Racks.IndexOfByPredicate([&](const auto& Rack){return Rack.Site==P;});
}
int AOriginWalker::SupplyBox(int Slot)const{
    if(!Shop.Containers.IsValidIndex(Slot)) return -1;
    return Cargo.IndexOfByPredicate([&](const auto& D){return D.Site==Shop.Containers[Slot];});
}
FWorkshopUnit AOriginWalker::InspectUnit(int Index){
    if(!Shop.Units.IsValidIndex(Index)) return {};
    const auto& Ref=Shop.Units[Index];
    if(!Shop.IsNear(MapPosition(),Ref.At)) return {};
    if(Ref.Type==EWorkSite::Table){
        if(TableBuild.Ready() && Ref.At==Station) return {&Forms,nullptr,-1};
    }else if(Ref.Type==EWorkSite::Oven){
        auto It=Masonry.Chambers.find(Ref.Chamber);
        if(It!=Masonry.Chambers.end()) return {nullptr,&It->second,-1};
    }else{
        int I=RackAt(Ref.At);
        if(I>=0) return {&Racks[I].Job.Form,nullptr,I};
    }
    return {};
}
int AOriginWalker::NextOven(V From){
    double Best=350.;
    int Chosen=-1;
    for(int I=0;I<Shop.Units.Num();I++){
        const auto& Ref=Shop.Units[I];
        if(Ref.Type!=EWorkSite::Oven) continue;
        const auto* Room=InspectUnit(I).Room;
        if(!Room || Room->Oven.Locked() || Room->Oven.Busy()) continue;
        const double D=(From-Ref.At).Size();
        if(D<Best){Chosen=I;Best=D;}
    }
    return Chosen;
}
void AOriginWalker::OpenWorkshop(){
    Shop={};Shop.Open=true;
    const V Here=MapPosition();
    for(const auto& R:Racks)
        if(Shop.IsNear(Here,R.Site)) Shop.Units.Add(FWorkshopSite{EWorkSite::Rack,R.Site,{}});
    if(TableBuild.Ready() && Shop.IsNear(Here,Station)) Shop.Units.Add(FWorkshopSite{EWorkSite::Table,Station,{}});
    for(const auto& Pair:Masonry.Chambers){
        if(FMath::Abs(Pair.first.X*ClayField::Step-Here.X)>Shop.Reach ||
           FMath::Abs(Pair.first.Y*ClayField::Step-Here.Y)>Shop.Reach) continue;
        V At=SpotPosition(Pair.first);
        if(Shop.IsNear(Here,At)) Shop.Units.Add(FWorkshopSite{EWorkSite::Oven,At,Pair.first});
    }
    Shop.Units.Sort([&](const auto& A,const auto& B){
        if(A.Type!=B.Type) return A.Type<B.Type;
        return (A.At-Here).SizeSquared2D()<(B.At-Here).SizeSquared2D();
    });
    for(const auto& D:Cargo) if(Shop.IsNear(Here,D.Site)) Shop.Containers.Add(D.Site);
    Shop.Containers.Sort([&](V A,V B){return (A-Here).SizeSquared2D()<(B-Here).SizeSquared2D();});
    // Prefer a parked crate for supply and a cart for dispatch. The arrows
    // expose both directions for every endpoint, including the backpack.
    for(int I=0;I<Shop.Containers.Num();I++){
        const int C=SupplyBox(I);
        if(C<0) continue;
        if(Cargo[C].Box.Wheels){
            if(Shop.To<0) Shop.To=I;
        }else if(Shop.From<0) Shop.From=I;
    }
    if(Shop.From<0 && Shop.Containers.Num()) Shop.From=0;
    if(Shop.To<0 && Shop.Containers.Num()) Shop.To=Shop.Containers.Num()-1;
    if(Shop.Units.IsEmpty()) Shop.Message(TEXT("附近没有工位。先按 J 搭工作桌，再用 Shift + J 搭制坯台，或用 K 自己垒窑。"));
}
void AOriginWalker::DismantleRack(){
    const auto TargetUnit=InspectUnit(Shop.Selected);
    if(TargetUnit.Rack<0) return;
    const auto& F=*TargetUnit.Tray;
    if(F.Board!=Empty || F.InFrame!=Empty){Shop.Message(TEXT("先退料、收走干坯，再拆台"),true);return;}
    if(!Shop.Confirm){Shop.Confirm=true;Shop.Message(TEXT("再次点击拆台，木条会退入背包"));return;}
    const int Refund=Workshop::RackCost+(F.Covered?2:0);
    if(!Workshop::Stock(Pack).Put(Slat,Refund)){Shop.Message(TEXT("请先给背包留出空间"),true);return;}
    MarkRegion(OriginWorld::SiteRegion(Racks[TargetUnit.Rack].Site));
    RemoveRack(TargetUnit.Rack);
    Shop.Units.RemoveAt(Shop.Selected);
    Shop.Selected=FMath::Max(0,FMath::Min(Shop.Selected,Shop.Units.Num()-1));
    Shop.Confirm=false;
    Shop.Message(FString::Printf(TEXT("已收回 %d 根木条"),Refund));
}

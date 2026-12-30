// SPDX-License-Identifier: MPL-2.0
#include "Origin.h"
#include "Camera/CameraComponent.h"
#include "GroveGeometry.h"

using namespace Grove;
using namespace Grove::Workshop;

bool AOriginWalker::RunWork(Action A){
    Shop.Confirm=false;
    auto Fail=[&](FString Text){Shop.Message(MoveTemp(Text),true);return false;};
    if(!Shop.Open || Hauling) return false;
    const auto Unit=InspectUnit(Shop.Selected);
    if(!Unit.Valid()) return Fail(TEXT("请靠近工位，再按 L 查看"));
    const auto& Ref=Shop.Units[Shop.Selected];
    const bool Loading=A==Action::Feed || A==Action::Alternative;
    const bool Igniting=Unit.Room && (A==Action::Start || A==Action::Coal);
    const bool Combined=A==Action::FireLog || A==Action::FireCoal;
    const bool UsesSource=Combined || A==Action::PressNow || Loading || Igniting || A==Action::Refund || A==Action::Cover;
    const bool UsesTarget=A==Action::Unload;
    const int In=SupplyBox(Shop.From),Out=SupplyBox(Shop.To);
    auto Accessible=[&](int I){
        return Cargo.IsValidIndex(I) && Shop.IsNear(MapPosition(),Cargo[I].Site) &&
            (Ref.At-Cargo[I].Site).Size()<=400.;
    };
    if(UsesSource && Shop.From>=0 && !Accessible(In)) return Fail(TEXT("供料箱太远或已移走，请改选近处的材料"));
    if(UsesTarget && Shop.To>=0 && !Accessible(Out)) return Fail(TEXT("收货箱太远或已移走，请改选近处的箱子"));
    if(Ref.Type==EWorkSite::Table && (Loading || A==Action::PressNow || A==Action::Start)){
        if(!Pack.Bag[BrickMold]) return Fail(TEXT("先在工作桌用 4 根木条制作木模"));
        if(Pack.OnTable) return Fail(TEXT("工作桌被占用，请先收回桌面材料"));
    }
    Stock From=In<0?Stock(Pack):Stock(Cargo[In].Box);
    Stock To=Out<0?Stock(Pack):Stock(Cargo[Out].Box);
    const int Next=(Combined || A==Action::Pass)?NextOven(Ref.At):-1;
    if(Combined && Next>=0 && In>=0 && (Shop.Units[Next].At-Cargo[In].Site).Size()>400.)
        return Fail(TEXT("供料处离窑太远，干坯仍在晾板上"));
    auto* Receiver=Next>=0?InspectUnit(Next).Room:nullptr;
    const bool Closing=A==Action::Cover && !(Unit.Tray?Unit.Tray->Covered:Unit.Room->Oven.Limited);
    const Item Before=Unit.Tray?Unit.Tray->InFrame:Unit.Room->Oven.Load;
    const Item Product=Unit.Tray?Unit.Tray->Board:Before;
    const Result R=Unit.Tray?
        Operate(*Unit.Tray,Recipes,A,From,To,Receiver?&Receiver->Oven:nullptr):
        Operate(Unit.Room->Oven,Unit.Room->Area(),Recipes,A,From,To);
    switch(R){
        case Result::Missing:
            if(A==Action::Cover) return Fail(Unit.Tray?TEXT("供料处需要 2 根木条搭雨棚"):
                FString::Printf(TEXT("供料处需要 %d 份黏土封窑"),Unit.Room->Area()));
            return Fail(TEXT("所选供料处缺少这种材料，换个箱子或先去补货"));
        case Result::NeedFuel:
            if(Combined) return Fail(A==Action::FireCoal?TEXT("供料处缺木炭，干坯仍在晾板上"):TEXT("供料处缺原木，干坯仍在晾板上"));
            return Fail(A==Action::Coal?TEXT("供料处没有木炭，窑里的原料已保留"):TEXT("供料处没有原木，窑里的原料已保留"));
        case Result::Occupied:
            if(Unit.Room) return Fail(Unit.Room->Oven.Busy()?TEXT("窑正在加工，冷却后再操作"):TEXT("窑内已有物料，请先收货或退料"));
            return Fail(Loading?TEXT("模内已有备料，请先开工或退料"):TEXT("晾板正在使用，请先收走干坯"));
        case Result::Closed:return Fail(TEXT("窑盖已封，请按 V 揭盖"));
        case Result::NoSpace:return Fail(TEXT("目标已满或超重，物品仍在原位。请腾出空间或换箱"));
        case Result::NotReady:
            if(A==Action::Refund) return Fail(TEXT("没有可退的原料。成品请按 G 收取"));
            if(A==Action::Unload || A==Action::Pass) return Fail(TEXT("还没有完成的成品"));
            return Fail(TEXT("先放入原料，再开工"));
        case Result::NoKiln:return Fail(TEXT("附近没有空着的敞口窑，干坯仍在晾板上"));
        case Result::Invalid:return Fail(TEXT("配方不匹配。烧砖请敞口，制炭用原木封窑后再用原木点火"));
        case Result::Ok:break;
    }
    // Dirtiness is recorded in the same game-thread operation for both
    // owners. The save worker only sees the immutable before/after snapshot.
    if(UsesSource && In>=0) CargoChanged(In);
    if(UsesTarget && Out>=0) CargoChanged(Out);
    if(Unit.Rack>=0){
        auto& Rack=Racks[Unit.Rack];
        Rack.Job.Sampled=Clock.Seconds;
        MarkRegion(OriginWorld::SiteRegion(Rack.Site));
        DrawRack(Unit.Rack);
    }else if(Unit.Tray) UpdateBench();
    if(Unit.Room || Receiver) UpdateKiln();
    if(A==Action::PressNow || (A==Action::Start && Unit.Tray && Before==Clay))
        Body.Grime[0]=FMath::Min(1.,Body.Grime[0]+.16);
    if(Loading) Shop.Message(FString::Printf(TEXT("已放入%s    可开工，也可按 Shift + G 退回供料处"),ItemLabel(Unit.Tray?Unit.Tray->InFrame:Unit.Room->Oven.Load)));
    else if(A==Action::Cover) Shop.Message(Unit.Tray?(Closing?TEXT("已搭好雨棚，雨中也能晾晒"):TEXT("已拆棚并退回木条")):
        (Closing?TEXT("窑已密封，原木可烧制木炭"):TEXT("已揭盖并退回黏土")));
    else if(A==Action::Unload) Shop.Message(FString::Printf(TEXT("已将 1 份%s装入收货处"),ItemLabel(Product)));
    else if(A==Action::Refund) Shop.Message(FString::Printf(TEXT("已将%s退回当前供料处"),ItemLabel(Before)));
    else if(Combined){
        Shop.Message(FString::Printf(TEXT("已送 %02d 号窑烧砖，消耗%s ×1"),Next+1,ItemLabel(Receiver->Oven.Fuel)));
    }else if(Receiver){
        Shop.Selected=Next;
        Shop.Message(FString::Printf(TEXT("干坯已送到 %02d 号窑，按 F 用原木或 Shift + F 用木炭点火"),Next+1));
    }else if(Unit.Tray) Shop.Message(Unit.Tray->DryRate(Clock.Current())>0.?
        TEXT("已开始晾坯。可以在模内准备下一份原料"):TEXT("露天遇雨，晾晒暂停。按 V 搭棚或等雨停"));
    else Shop.Message(FString::Printf(TEXT("已消耗 1 份%s，正在烧制%s"),ItemLabel(Unit.Room->Oven.Fuel),ItemLabel(Unit.Room->Oven.Pending)));
    return true;
}

// Disposable workshop with an ordinary ring kiln, racks and parked carriers.
// It uses the same item, transfer and persistence paths as a built workshop.
void AOriginWalker::StartWorkshopPractice(){
    using namespace GroveArt;
    Pack.Stow(Pack.Left);
    TableBuild.Progress=Workbench::Stage::Finished;
    Station=ClearSite;
    Bench->SetRelativeLocationAndRotation(Station,FRotator::ZeroRotator);
    MoveOnMap(V(-55.,292.,164.));
    Yaw=0.;Pitch=-32.;View->SetRelativeRotation(FRotator(Pitch,Yaw,0.));
    Stream(0.,true);
    for(V Place:{V(85.,232.,0.),V(-100.,140.,0.)}){
        OriginWorld::FormingRack R;
        R.Site=Place;
        R.Job.Sampled=Clock.Seconds;
        MarkRegion(OriginWorld::SiteRegion(R.Site));
        RackMeshes.Add(nullptr);
        DrawRack(Racks.Add(MoveTemp(R)));
    }
    for(int CY:{5,15}) for(int X=-9;X<=-7;X++) for(int Y=CY-1;Y<=CY+1;Y++)
        if(X!=-8 || Y!=CY) Masonry.Columns[{X,Y}]=2;
    Masonry.Rebuild();
    OriginWorld::Carrier Supply,Cart;
    Supply.Site=V(-154.,266.,0.);
    Stock Store(Supply.Box);
    Store.Put(Clay,8);Store.Put(Slat,4);Store.Put(Charcoal,3);
    for(double Wetness:{27.,38.,43.,25.}){
        WoodObject W{StockSize::FromLog(66.,10.),{}};
        W.Moisture=Wetness;Store.Put(Log,1,W);
    }
    Cart.Site=V(85.,357.,0.);Cart.Angle=25.;Cart.Box.Wheels=true;
    CargoChanged(Cargo.Add(MoveTemp(Supply)));
    CargoChanged(Cargo.Add(MoveTemp(Cart)));
    UpdateClayMesh();ShowItems();
    GameMenu.LastSave=TEXT("工坊练习场退出后重置");
    Say(TEXT("L 打开工坊，选择「压一块坯」"));
    HintTime=14.;
}

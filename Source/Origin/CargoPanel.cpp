// SPDX-License-Identifier: MPL-2.0
#include "OriginPanel.h"
#include "Camera/CameraComponent.h"
#include "GroveGeometry.h"

using namespace Grove;
using CargoKey=EOriginAction;
namespace FreightUI {
using Joinery::Area;
using Result=Freight::Result;
constexpr int PageSize=7;
constexpr Area Single{731.,674.,115.,54.},Group{854.,674.,115.,54.},MoveBox{997.,674.,374.,54.};
constexpr Area Close{1228,49,154,51};
Area Row(int Side,int I){return {57.+674.*Side,221.+61.*I,640.,54.};}
Area Palm(int I){return {57.+322.*I,674.,311.,54.};}
Area Page(int Side,int I){return {566.+674.*Side+68.*I,159.,60.,43.};}
struct Entry{
    Item Kind=Empty;
    std::vector<int> Positions;
    FormKey Key;
    const WoodObject* Example=nullptr;
    int Units=0;
    int Count()const{return Units;}
};
using List=std::vector<Entry>;
List Entries(const Inventory& P,const Freight& Box,int Side){
    List Rows;
    auto Append=[&](Item Kind,const WoodObject* W,int At,int Many=1){
        const auto Key=W?StackKey(Kind,*W):FormKey{};
        auto It=std::find_if(Rows.begin(),Rows.end(),[&](const Entry& R){
            return R.Kind==Kind && R.Key==Key && (Kind!=Log || W->Moisture==R.Example->Moisture);
        });
        if(It==Rows.end()){Rows.push_back({Kind,{},Key,W});It=Rows.end()-1;}
        It->Positions.push_back(At);It->Units+=Many;
    };
    if(Side){
        for(int I=0;I<Box.Count();I++){
            const auto& U=Box.Goods[I];
            Append(U.Kind,Inventory::Wooden(U.Kind)?&U.Data:nullptr,I);
        }
    }else{
        for(Item Kind:{Brick,Charcoal,Log,Plank,Part,Offcut,Slat,Clay,Wet,Dry,Ash}){
            if(P.Bag[Kind]<=0) continue;
            if(!Inventory::Wooden(Kind)) Append(Kind,nullptr,0,P.Bag[Kind]);
            else for(int I=0;I<int(P.Lumber[Kind].size());I++) Append(Kind,&P.Lumber[Kind][I],I);
        }
    }
    return Rows;
}
int LastPage(const List& Rows){return Rows.empty()?0:(int(Rows.size())-1)/PageSize;}
FString Note(Result R){
    switch(R){
    case Result::Heavy:return TEXT("超过 250 kg 载重上限，未装入");
    case Result::Full:return TEXT("木箱已满，最多存放 24 件");
    case Result::Excluded:return TEXT("木箱只收材料和木件，工具和其他箱子请留在背包");
    case Result::Limit:return TEXT("背包已满，货物留在箱内");
    case Result::Missing:return TEXT("没有可转移的物品");
    default:return {};
    }
}
FString Specification(const Entry& R){
    const auto* W=R.Example;
    if(!W) return {};
    if(R.Kind==Log) return FString::Printf(TEXT("%d mm    直径 %d    含水 %.1f%%"),W->Size.Length,W->Size.Width,W->Moisture);
    if(R.Kind==Part) return FString::Printf(TEXT("%d × %d × %d    %d 处切除"),
        W->Plan.Base.W,W->Plan.Base.H,W->Plan.Thickness,int(W->Plan.Cuts.size()));
    return FString::Printf(TEXT("%d × %d × %d    %d 处取料"),W->Size.Length,W->Size.Width,W->Size.Depth,int(W->Pockets.size()));
}
}
bool AOriginWalker::StowAndHaul(int Index){
    auto Fail=[&](const TCHAR* Msg){if(OpenBox>=0) CargoNote=Msg;else Say(Msg);return false;};
    if(Airborne || Hauling || !Cargo.IsValidIndex(Index)) return Fail(TEXT("站稳后靠近货物再操作"));
    auto& D=Cargo[Index];
    if(!D.Box.CanMove()) return Fail(TEXT("超过 50 kg，先卸货或按 V 安装轮架"));
    double Range=(MapPosition()-D.Site).Size2D();
    if(Range>D.Radius()+18. && Range<=260.){
        auto Counts=Pack.Bag;
        for(Item K:{Pack.Right,Pack.Left}) if(K!=Empty && ++Counts[K]>(Inventory::Wooden(K)?65536:1000000))
            return Fail(TEXT("背包放不下，物品仍在手上"));
        const Item L=Pack.Left,R=Pack.Right;
        Pack.Stow(Pack.Left);Pack.Stow(Pack.Right);
        if(!LiftCargo(Index)){
            Pack.Equip(R,Pack.Right);Pack.Equip(L,Pack.Left);
            return Fail(TEXT("无法搬运，物品仍在手上"));
        }
        OpenBox=-1;ShowItems();return true;
    }
    return Fail(Range>260.?TEXT("请再靠近一些"):TEXT("离货物太近，请后退一步"));
}
bool AOriginWalker::ManageCargo(){
    using Key=CargoKey;
    auto Press=[&](Key K){return Intent.Start(K);};
    const bool Shift=Intent.Held(Key::Precision);
    if(Hauling){
        if(Press(Key::ReleaseWood)) ParkCargo();
        else if(Press(Key::Backpack) || Press(Key::Place) || Press(Key::Context) || Press(Key::Craft))
            Say(TEXT("双手正在搬运    按 X 放下后再操作"));
        return true;
    }
    if(Press(Key::ReleaseWood)){
        const bool Left=Shift || (Pack.Right==Empty && Pack.Left==Crate);
        if((Left?Pack.Left:Pack.Right)==Crate){PlaceCrate(Left);return true;}
        return false;
    }
    if(!Press(Key::Craft) && !Press(Key::Place) && !Press(Key::ReturnItem) && !Press(Key::Vent) && !Press(Key::Context)) return false;
    const int I=CargoTarget();
    if(I<0) return false;
    auto& D=Cargo[I];
    auto& Box=D.Box;
    if(Press(Key::Context)){
        if(!Pack.Bare()) return false; // E still stows hand items.
        if(!LiftCargo(I) && Airborne) Say(TEXT("站稳后再搬运"));
        return true;
    }
    if(Press(Key::Craft) || (Press(Key::Place) && Pack.Bare())){
        OpenBox=I; WholeGroup=false;CargoPage[0]=CargoPage[1]=0;
        CargoPointer={720.,404.};CargoNote.Reset();
        return true;
    }
    if(Press(Key::Vent)){
        FVector Spot=D.Site;
        if(!Box.Wheels && ((Spot-MapPosition()).Size2D()<84. || !CargoRoom(Spot,63.,I))){
            Say(TEXT("轮架需要更多空间，请移到空地再安装"));return true;
        }
        if(!Box.Kit(Pack)){Say(Box.Wheels?TEXT("请先给木条留出背包空间"):TEXT("背包里需要 6 根木条来做轮架"));return true;}
        CargoChanged(I);
        Say(Box.Wheels?TEXT("手推车已装好    空手 E 推车    X 停车"):TEXT("轮架已拆下，收回 6 根木条"));
        return true;
    }
    if(Press(Key::ReturnItem) && Shift){
        if(!Box.CanRecover(Pack)){
            Say(Box.Count()?TEXT("请先取空箱子，货物仍在箱中"):Box.Wheels?TEXT("请先按 V 拆下轮架"):TEXT("背包已满"));return true;
        }
        MarkRegion(OriginWorld::SiteRegion(D.Site));RemoveCargo(I);Pack.Store(Crate);
        Say(TEXT("空箱已收回背包"));return true;
    }
    const bool Out=Press(Key::ReturnItem);
    const auto R=Out?Box.ToBag(Pack,Box.Count()-1):Box.FromHand(Pack,Shift || Pack.Right==Empty);
    if(R==Freight::Result::Ok){
        CargoChanged(I);ShowItems();
        Say(FString::Printf(TEXT("%s    箱内 %d / %d 件    %.1f kg"),Out?TEXT("已取到背包"):TEXT("已存入"),Box.Count(),Freight::Slots,Box.Net()));
    }else Say(FreightUI::Note(R));
    return true;
}
FString AOriginWalker::CargoHelp()const{
    if(Hauling) return FString::Printf(TEXT("%s    %d 件    总重 %.1f kg    WASD 移动    鼠标转向    X 放下"),
        Transit.Box.Wheels?TEXT("推车运输"):TEXT("双手搬运"),Transit.Box.Count(),Transit.Box.Gross());
    const int I=CargoTarget();
    if(I>=0){
        const auto& Box=Cargo[I].Box;
        return FString::Printf(TEXT("%s  %d 件    F 存取    T 存手中物    G 取一件    V %s    空手 E %s%s"),
            Box.Wheels?TEXT("手推车"):TEXT("木箱"),Box.Count(),Box.Wheels?TEXT("拆轮架"):TEXT("装轮架"),
            Box.Wheels?TEXT("推车"):TEXT("搬箱"),!Box.Count() && !Box.Wheels?TEXT("    Shift + G 收箱"):TEXT(""));
    }
    if(Pack.Right==Crate || Pack.Left==Crate)
        return Pack.Left==Crate && Pack.Right!=Empty?TEXT("Shift + X 放下左手木箱"):TEXT("对准前方空地    X 放下木箱");
    return {};
}
bool AOriginWalker::CargoWindow(){
    using namespace FreightUI;
    if(OpenBox<0) return false;
    if(!Cargo.IsValidIndex(OpenBox)){OpenBox=-1;return true;}
    auto Press=[&](CargoKey Key){return Intent.Start(Key);};
    const bool Click=Press(CargoKey::Use);
    CargoPointer+=CursorMotion();
    CargoPointer.X=FMath::Clamp(CargoPointer.X,1.,1438.);
    CargoPointer.Y=FMath::Clamp(CargoPointer.Y,1.,808.);
    if(Press(CargoKey::Exit) || (Click && Close.Has(CargoPointer))){
        OpenBox=-1;HintTime=0;GameMenu.Release=Intent.Held(CargoKey::Use);
        return true;
    }
    if(!Click && !Intent.Wheel) return true;
    if(Click && (Single.Has(CargoPointer) || Group.Has(CargoPointer))){
        WholeGroup=Group.Has(CargoPointer);return true;
    }
    if(Click && MoveBox.Has(CargoPointer)){
        if(StowAndHaul(OpenBox)) GameMenu.Release=true;
        return true;
    }
    auto& Box=Cargo[OpenBox].Box;
    for(int I=0;Click && I<2;I++) if(Palm(I).Has(CargoPointer)){
        auto R=Box.FromHand(Pack,I==0);
        if(R==Result::Ok){CargoChanged(OpenBox);ShowItems();CargoNote=Box.Wheels?TEXT("手中物品已装车"):TEXT("手中物品已放入木箱");}
        else CargoNote=Note(R);
        return true;
    }
    const int Side=CargoPointer.X>=720.?1:0;
    const auto Rows=Entries(Pack,Box,Side);
    auto& PageIndex=CargoPage[Side];
    auto Change=[&](int N){PageIndex=FMath::Clamp(PageIndex+N,0,LastPage(Rows));};
    if(Intent.Wheel){Change(Intent.Wheel>0?-1:1);return true;}
    for(int I=0;I<2;I++) if(LastPage(Rows)>0 && Page(Side,I).Has(CargoPointer)){Change(I?1:-1);return true;}
    for(int I=0;I<PageSize;I++){
        const int At=PageIndex*PageSize+I;
        if(!Row(Side,I).Has(CargoPointer) || At>=int(Rows.size())) continue;
        const auto& E=Rows[At];
        // Remove highest indices first so identical stock elsewhere stays put.
        const int Want=(WholeGroup || Intent.Held(CargoKey::Precision))?E.Count():1;
        int Done=0;
        Result Last=Result::Ok;
        while(Done<Want){
            const int Index=E.Positions.size()==1?E.Positions[0]:E.Positions[E.Positions.size()-1-Done];
            Last=Side?Box.ToBag(Pack,Index):Box.FromBag(Pack,E.Kind,Index);
            if(Last!=Result::Ok) break;
            ++Done;
        }
        CargoNote=Done?FString::Printf(TEXT("已%s %d 件%s"),Box.Wheels?(Side?TEXT("卸车"):TEXT("装车")):(Side?TEXT("取回"):TEXT("存入")),Done,ItemLabel(E.Kind)):FString();
        if(Done){
            CargoChanged(OpenBox);
            PageIndex=FMath::Min(PageIndex,LastPage(Entries(Pack,Box,Side)));
        }
        if(Done<Want) CargoNote+=FString::Printf(TEXT("    %s"),*Note(Last));
        return true;
    }
    return true;
}
void AOriginHUD::DrawCargo(AOriginWalker& W){
    FOriginPanel(*this,Canvas,W.CargoPointer).CargoView(W);
}
void FOriginPanel::CargoView(AOriginWalker& W){
    using namespace FreightUI;
    if(!W.Cargo.IsValidIndex(W.OpenBox)) return;
    const auto& Box=W.Cargo[W.OpenBox].Box;
    Hud.DrawRect(Color(.004,.01,.013,.83),0,0,Canvas->SizeX,Canvas->SizeY);
    Fill({27,24,1386,762},Ink);Border({27,24,1386,762},Edge);
    Print(Box.Wheels?TEXT("手推车货物"):TEXT("木箱储物"),58,73,32,White);
    Print(FString::Printf(TEXT("货物  %.1f / %.0f kg      %d / %d 件"),Box.Net(),Freight::MaxKg,Box.Count(),Freight::Slots),346,74,20,Mint);
    Print(FString::Printf(TEXT("总重 %.1f kg    %s"),Box.Gross(),Box.Wheels?TEXT("可推行"):Box.CanMove()?TEXT("可搬起"):TEXT("需装轮架")),
        1187,74,19,Box.CanMove()?White:Amber,1.);
    Button(Close,TEXT("关闭  Esc"));
    Fill({58,116,1324,6},Edge);
    const double Ratio=FMath::Max(Box.Net()/Freight::MaxKg,double(Box.Count())/Freight::Slots);
    Fill({58,116,1324*Ratio,6},Ratio>.9?Amber:Mint);
    for(int Side=0;Side<=1;Side++){
        const auto Rows=Entries(W.Pack,Box,Side);
        const int N=W.CargoPage[Side];
        const double X=57.+674.*Side;
        Print(Side?(Box.Wheels?TEXT("车上货物"):TEXT("箱内物资")):TEXT("背包材料"),X,179,24,White);
        Print(Box.Wheels?(Side?TEXT("卸车"):TEXT("装车")):(Side?TEXT("取回背包"):TEXT("存入木箱")),X+158,181,17,Side?Amber:Mint);
        if(LastPage(Rows)>0) Print(FString::Printf(TEXT("%d / %d"),N+1,LastPage(Rows)+1),X+479,180,17,Soft,1.);
        if(LastPage(Rows)>0) for(int I=0;I<2;I++) Button(Page(Side,I),I?TEXT(">"):TEXT("<"));
        if(Rows.empty()){
            Fill({X,221,640,420},Panel);
            Print(Side?(Box.Wheels?TEXT("车上暂无货物"):TEXT("箱子是空的")):TEXT("没有可存入的材料"),X+320,418,22,Soft,.5);
            if(Side) Print(TEXT("点击左侧材料即可存入"),X+320,461,17,Mint,.5);
        }
        for(int I=0;I<PageSize;I++){
            const int At=N*PageSize+I;
            if(At>=int(Rows.size())) break;
            const auto& E=Rows[At];
            const Area A=Row(Side,I);
            Color Tint=Side?Amber:Mint;
            Fill(A,A.Has(Mouse)?Hover:Panel);
            Fill({A.X,A.Y,3,A.H},Tint);
            Print(AOriginWalker::ItemLabel(E.Kind),X+19,A.Y+27,20,White,0.,98.);
            Print(Specification(E),X+132,A.Y+27,15,Soft,0.,250.);
            Print(FString::Printf(TEXT("%.1f kg"),ItemKg(E.Kind,E.Example)*E.Count()),X+477,A.Y+27,16,Soft,1.,90.);
            Print(FString::Printf(TEXT("× %d"),E.Count()),X+566,A.Y+27,19,White,1.,83.);
            Print(Box.Wheels?(Side?TEXT("卸"):TEXT("装")):(Side?TEXT("取"):TEXT("存")),X+606,A.Y+27,19,Tint,.5);
        }
    }
    for(int I=0;I<2;I++){
        const Item K=I?W.Pack.Right:W.Pack.Left;
        Button(Palm(I),FString::Printf(TEXT("%s    %s%s"),I?TEXT("右手"):TEXT("左手"),AOriginWalker::ItemLabel(K),
            Freight::Accepts(K)?TEXT("    存入"):TEXT("")),Freight::Accepts(K));
    }
    Button(Single,TEXT("一件"),!W.WholeGroup);
    Button(Group,TEXT("整组"),W.WholeGroup);
    Button(MoveBox,Box.Wheels?(W.Pack.Bare()?TEXT("推车"):TEXT("收好再推车")):
        (W.Pack.Bare()?TEXT("搬起木箱"):TEXT("收好再搬箱")));
    Print(Box.Wheels?TEXT("单击货物转移    Shift + 单击整组    关闭后 V 拆轮架"):
        TEXT("单击转移    Shift + 单击整组    关闭后 V 装轮架    Shift + G 收空箱"),58,758,16,Soft);
    Print(W.CargoNote,1380,758,18,Amber,1.,724.);
    Arrow();
}
void AOriginWalker::StartCargoPractice(){
    // Production worlds still require four logs on a work surface.
    Pack.Stow(Pack.Left);
    Pack.Bag[Crate]=1; Pack.Bag[Brick]=12; Pack.Bag[Charcoal]=4;
    Pack.Bag[Slat]=Freight::WheelCost;
    WoodObject Stock{StockSize::FromLog(90.,16.),{}};
    Stock.Moisture=28.5;Pack.Store(Log,Stock);
    Stock.Moisture=47.;Pack.Store(Log,Stock);
    MoveOnMap(GroveArt::BenchClearing-FVector(140.,0.,-164.));
    Yaw=0.;Pitch=-49.5;
    View->SetRelativeRotation(FRotator(Pitch,Yaw,0.));
    Stream(0.,true);ShowItems();
    GameMenu.LastSave=TEXT("运输练习场退出后重置");
    Say(TEXT("按 4 取箱，按 X 放在前方    F 存取货物    V 装轮架    空手 E 推车"));
    HintTime=14.;
}

// SPDX-License-Identifier: MPL-2.0
#include "OriginPanel.h"
using namespace Grove;
namespace WorkMenu {
using Joinery::Area;
using Workshop::Action;
constexpr int PerPage=6;
constexpr Area Close{1220,43,160,54},Prev{294,128,51,39},Next{355,128,51,39};
inline Area Row(int Slot){return {54.,185.+85.*Slot,352.,76.};}
inline Area ArrowBox(int Side,int Step){return {458.+481.*Side+384.*Step,148.,46.,47.};}
inline Area ButtonAt(int I){return {446.+316.*(I%3),487.+72.*(I/3),302.,59.};}
constexpr Area More{1078,631,302,59},Remove{762,631,302,59};
inline Area Header(int Side){return {505.+481.*Side,148.,336.,47.};}
struct Choice{ Area Where;FString Caption;Action Do;bool Main; };
using Options=TArray<Choice,TInlineAllocator<8>>;
Options Choices(const FWorkshopUnit& U,bool Full,int NextId,bool Rain,bool Cart){
    Options List;
    auto Add=[&](int Slot,FString Caption,Action Do,bool Main=false){
        const Area A=Full?ButtonAt(Slot):Slot==0?Area{446.,487.,618.,59.}:Slot==1?ButtonAt(2):Slot==2?ButtonAt(3):ButtonAt(4);
        List.Add(Choice{A,MoveTemp(Caption),Do,Main});
    };
    if(!U.Valid()) return List;
    const bool Oven=U.Room!=nullptr;
    const FString Cover=Oven?(U.Room->Oven.Limited?FString(TEXT("揭盖   V")):FString::Printf(TEXT("封窑 · 黏土 ×%d   V"),U.Room->Area())):
        U.Tray->Covered?TEXT("拆棚   V"):TEXT("搭棚 · 木条 ×2   V");
    const FString Unload=Cart?TEXT("装车   G"):TEXT("收货   G");
    if(Full){
        Add(0,Oven?TEXT("装干坯   T"):TEXT("备黏土   T"),Action::Feed);
        Add(1,Oven?TEXT("装原木   Shift + T"):TEXT("备湿坯   Shift + T"),Action::Alternative);
        Add(2,Oven?TEXT("原木点火   F"):TEXT("压坯晾晒   F"),Action::Start);
        Add(3,TEXT("退回供料处   Shift + G"),Action::Refund);
        Add(4,Cover,Action::Cover);
        Add(5,Unload,Action::Unload);
        if(Oven) Add(6,TEXT("木炭点火   Shift + F"),Action::Coal);
        else if(NextId>=0) Add(6,FString::Printf(TEXT("只送 %02d 号窑   Enter"),NextId+1),Action::Pass);
    }else if(U.Tray){
        const auto& F=*U.Tray;
        if(F.Board==Dry){
            if(NextId>=0){
                Add(0,FString::Printf(TEXT("送 %02d 号窑并点火  ·  原木 ×1"),NextId+1),Action::FireLog,true);
                Add(1,FString::Printf(TEXT("送 %02d 号窑点火 · 木炭 ×1"),NextId+1),Action::FireCoal);
                Add(2,FString::Printf(TEXT("只送 %02d 号窑   Enter"),NextId+1),Action::Pass);
                Add(3,Unload,Action::Unload);
            }else Add(0,Unload,Action::Unload,true);
        }else if(F.Board==Wet){
            if(Rain && !F.Covered) Add(0,Cover,Action::Cover,true);
            else if(F.InFrame==Empty) Add(0,TEXT("备下一份  ·  黏土 ×1    T"),Action::Feed,true);
        }else if(F.InFrame==Empty) Add(0,TEXT("压一块坯  ·  黏土 ×1    F"),Action::PressNow,true);
        else Add(0,TEXT("压坯晾晒    F"),Action::Start,true);
    }else{
        const auto& K=U.Room->Oven;
        if(K.Busy()) return List;
        if(K.Limited && K.Load!=Log) Add(0,Cover,Action::Cover,true);
        else if(K.Load==Dry){
            Add(0,TEXT("点火烧砖  ·  原木 ×1    F"),Action::Start,true);
            Add(1,TEXT("木炭 ×1   Shift + F"),Action::Coal);
        }else if(K.Load==Log){
            if(!K.Limited) Add(0,Cover,Action::Cover,true);
            Add(K.Limited?0:1,K.Limited?TEXT("烧炭 · 原木 ×1    F"):TEXT("烧灰 · 原木 ×1    F"),Action::Start,K.Limited);
        }else if(K.Load==Empty){
            Add(0,TEXT("装入干砖坯    T"),Action::Feed,true);
            Add(1,TEXT("装原木    Shift + T"),Action::Alternative);
        }else Add(0,Unload,Action::Unload,true);
    }
    return List;
}
FString Title(const FWorkshopSite& Ref){
    if(Ref.Type==EWorkSite::Rack) return TEXT("制坯台");
    return Ref.Type==EWorkSite::Table?TEXT("工作桌"):TEXT("土窑");
}
struct Progress {
    FString State,Detail;
    double Part=0.;
    bool Active=false,Ready=false,Paused=false;
};
Progress Status(const FWorkshopUnit& U,const WorldTime& Clock,const Book& Rules){
    Progress P;
    if(U.Tray){
        const auto& F=*U.Tray;
        P.Detail=FString::Printf(TEXT("模内  %s       晾板  %s       %s"),F.InFrame==Empty?TEXT("空"):AOriginWalker::ItemLabel(F.InFrame),
            F.Board==Empty?TEXT("空"):AOriginWalker::ItemLabel(F.Board),F.Covered?TEXT("雨棚已搭"):TEXT("露天晾晒"));
        if(F.Board==Wet){
            const auto* R=FindRecipe(Rules,StationType::Rack,{Wet});
            P.Active=true; P.Part=R && R->Seconds>0.?1.-F.Left/R->Seconds:0.;
            const double Rate=F.DryRate(Clock.Current());
            P.Paused=Rate<=0.;
            P.State=P.Paused?TEXT("等雨停，或搭棚"):FString::Printf(TEXT("晾晒    约 %.1f 秒"),F.Left/Rate);
        }else if(F.Board==Dry){P.Ready=true;P.Part=1.;P.State=TEXT("干坯待转运");}
        else P.State=F.InFrame==Empty?TEXT("等待原料"):TEXT("已备料，等待开工");
    }else if(U.Room){
        const auto& K=U.Room->Oven;
        P.Detail=FString::Printf(TEXT("窑内  %s       燃料  %s       %s"),K.Load==Empty?TEXT("空"):AOriginWalker::ItemLabel(K.Load),
            K.Fuel==Empty?TEXT("未点火"):AOriginWalker::ItemLabel(K.Fuel),K.Limited?TEXT("密封"):TEXT("敞口"));
        if(K.Busy()){
            P.Active=true;P.Part=K.Elapsed/K.Duration;
            const auto Phase=K.Stage();
            P.State=FString::Printf(TEXT("%s    %d%%"),Phase==Kiln::Phase::Heating?TEXT("升温"):Phase==Kiln::Phase::Soaking?TEXT("保温"):TEXT("冷却"),
                FMath::FloorToInt(P.Part*100.));
        }else if(K.Load==Brick || K.Load==Charcoal || K.Load==Ash){
            P.Ready=true;P.Part=1.;
            P.State=FString::Printf(TEXT("%s%s"),AOriginWalker::ItemLabel(K.Load),K.Limited?TEXT("待揭盖"):TEXT("待收货"));
        }else P.State=K.Load==Empty?TEXT("等待原料"):K.Load==Dry?TEXT("干坯待点火"):K.Limited?TEXT("制炭待点火"):TEXT("敞口烧木会成灰");
    }else P.State=TEXT("请重新靠近");
    return P;
}
}
bool AOriginWalker::EditWorkshop(){
    using namespace WorkMenu;
    using Key=EOriginAction;
    auto Press=[&](Key K){return Intent.Start(K);};
    if(!Shop.Open){
        if(!Press(Key::Workshop) || Pocket.Open || Rig.Open || Sketch.Open || Rig.Placing) return false;
        if(Hauling || Planning || PlacingSet || Building || Working || Airborne || Stem().State.Age>=0){
            Say(Hauling?TEXT("请先按 X 停车或放箱"):TEXT("请先站稳并结束当前操作"));return false;
        }
        OpenWorkshop();return true;
    }
    Shop.Pointer+=CursorMotion();
    Shop.Pointer.X=FMath::Clamp(Shop.Pointer.X,1.,1438.);
    Shop.Pointer.Y=FMath::Clamp(Shop.Pointer.Y,1.,808.);
    auto Hit=[&](Area A){return Press(Key::Use) && A.Has(Shop.Pointer);};
    if(Press(Key::Exit) || Hit(Close)){
        if(Press(Key::Exit) && Shop.More){Shop.More=Shop.Confirm=false;Shop.Message({});return true;}
        Shop={};GameMenu.Release=Intent.Held(Key::Use) || Intent.Held(Key::Dig);
        HintTime=0.;return true;
    }
    if(Shop.Units.IsEmpty()) return true;
    auto Select=[&](int I){
        if(Shop.Units.IsValidIndex(I)){
            Shop.Selected=I;Shop.More=Shop.Confirm=false;Shop.Message({});
        }
    };
    if(Intent.Wheel){Select(Shop.Selected+(Intent.Wheel>0?-1:1));return true;}
    const int First=Shop.Selected/PerPage*PerPage;
    if(Shop.Units.Num()>PerPage && (Hit(Prev) || Hit(Next))){Select(Hit(Prev)?First-PerPage:First+PerPage);return true;}
    for(int I=0;I<PerPage;I++) if(Hit(Row(I))){Select(First+I);return true;}
    for(int Side=0;Side<2;Side++) for(int Step=0;Step<2;Step++) if(Hit(ArrowBox(Side,Step)) || (Step && Hit(Header(Side)))){
        int& Pick=Side?Shop.To:Shop.From;
        const int N=Shop.Containers.Num()+1;
        Pick=(Pick+1+N+(Step?1:-1))%N-1;
        Shop.Confirm=false;Shop.Message({});return true;
    }
    const auto U=InspectUnit(Shop.Selected);
    if(Hit(More)){Shop.More=!Shop.More;Shop.Confirm=false;Shop.Message({});return true;}
    if(Shop.More && Hit(Remove) && U.Rack>=0){DismantleRack();return true;}
    const bool Shift=Intent.Held(Key::Precision);
    if(Press(Key::Place)) RunWork(Shift?Action::Alternative:Action::Feed);
    else if(Press(Key::ReturnItem)) RunWork(Shift?Action::Refund:Action::Unload);
    else if(Press(Key::Vent)) RunWork(Action::Cover);
    else if(Press(Key::Craft)){
        const bool Direct=!Shop.More && U.Tray && U.Tray->Board==Empty && U.Tray->InFrame==Empty;
        RunWork(Direct?Action::PressNow:Shift && U.Room?Action::Coal:Action::Start);
    }else if(Press(Key::Accept) && U.Tray) RunWork(Action::Pass);
    else if(Press(Key::Use)){
        const int Out=SupplyBox(Shop.To);
        const auto List=Choices(U,Shop.More,U.Tray?NextOven(Shop.Units[Shop.Selected].At):-1,
            Clock.Current()==Weather::Rain,Out>=0 && Cargo[Out].Box.Wheels);
        for(const auto& ChoiceRow:List) if(Hit(ChoiceRow.Where)){RunWork(ChoiceRow.Do);break;}
    }
    return true;
}
void AOriginHUD::DrawWorkshop(AOriginWalker& W){
    FOriginPanel(*this,Canvas,W.Shop.Pointer).WorkshopView(W);
}
void FOriginPanel::WorkshopView(AOriginWalker& W){
    using namespace WorkMenu;
    auto& D=W.Shop;
    Hud.DrawRect(Color(.004,.01,.013,.85),0,0,Canvas->SizeX,Canvas->SizeY);
    Fill({23,22,1394,766},Ink);Border({23,22,1394,766},Edge);
    Print(TEXT("工坊生产"),55,69,33,White);
    const auto Condition=W.Clock.Current();
    const int Minute=W.Clock.Minute();
    Print(FString::Printf(TEXT("第 %d 天    %02d:%02d      %s"),W.Clock.Day(),Minute/60,Minute%60,
        Condition==Weather::Rain?TEXT("阵雨"):Condition==Weather::Wind?TEXT("有风"):TEXT("晴")),295,69,21,Mint);
    Print(TEXT("仅操作身边 2.8 米内的工位与货物"),1169,69,17,Soft,1.);
    Button(Close,TEXT("关闭  Esc"));
    Line({54,111},{1380,111},Edge);
    if(D.Units.IsEmpty()){
        Print(TEXT("附近还没有可用的工位"),720,296,32,White,.5);
        Print(TEXT("J  搭工作桌      Shift + J  用 8 根木条搭制坯台      K  垒土窑"),720,375,21,Soft,.5);
        Print(TEXT("把木箱或手推车放在工位旁，按 L 选择供料和收货位置"),720,447,21,Mint,.5);
        Arrow();return;
    }
    const int PageNo=D.Selected/PerPage;
    if(D.Units.Num()>PerPage){
        Button(Prev,TEXT("<"));Button(Next,TEXT(">"));
        Print(FString::Printf(TEXT("附近工位   %d / %d"),PageNo+1,(D.Units.Num()+PerPage-1)/PerPage),55,147,21,White);
    }else Print(TEXT("附近工位"),55,147,21,White);
    for(int I=0;I<PerPage;I++){
        const int J=I+PageNo*PerPage;
        if(!D.Units.IsValidIndex(J)) break;
        const Area A=Row(I);
        const auto& Ref=D.Units[J];
        const auto Info=Status(W.InspectUnit(J),W.Clock,W.Recipes);
        const bool Chosen=J==D.Selected;
        Fill(A,Chosen?Selected:A.Has(Mouse)?Hover:Panel);
        Border(A,Chosen?Mint:Edge);
        if(Chosen) Fill({A.X,A.Y,4,A.H},Mint);
        Print(FString::Printf(TEXT("%02d    %s"),J+1,*Title(Ref)),A.X+19,A.Y+21,20,Chosen?Mint:White);
        Print(FString::Printf(TEXT("%.1f m"),(Ref.At-W.MapPosition()).Size2D()*.01),A.X+A.W-18,A.Y+21,16,Soft,1.);
        Print(Info.State,A.X+19,A.Y+51,17,Info.Paused || Info.Ready?Amber:Soft);
        if(Info.Part>0.) Fill({A.X+2,A.Y+71,(A.W-4)*FMath::Min(1.,Info.Part),4},Info.Ready?Amber:Mint);
    }
    Line({425,136},{425,690},Edge);
    for(int Side=0;Side<2;Side++){
        const double X=446.+481.*Side;
        const int Slot=Side?D.To:D.From;
        const int C=W.SupplyBox(Slot);
        Freight* Box=C>=0?&W.Cargo[C].Box:nullptr;
        const auto Source=Box?Workshop::Stock(*Box):Workshop::Stock(W.Pack);
        Fill({X,132,454,151},Panel);
        const Color Hue=Side?Amber:Mint;
        Fill({X,132,454,3},Hue);
        FString Name=Slot<0?TEXT("背包"):Box?FString::Printf(TEXT("%s %02d"),Box->Wheels?TEXT("手推车"):TEXT("木箱"),Slot+1):TEXT("已移走");
        if(!D.Containers.IsEmpty()){
            Button(ArrowBox(Side,0),TEXT("<"));Button(ArrowBox(Side,1),TEXT(">"));
            if(Header(Side).Has(Mouse)) Fill(Header(Side),Hover);
        }
        Print(FString::Printf(TEXT("%s     %s"),Side?TEXT("收货"):TEXT("供料"),*Name),X+227,170,21,Hue,.5,316.);
        if(Slot>=0 && !Box) continue;
        if(Side){
            Print(FString::Printf(TEXT("干坯 %d      红砖 %d      木炭 %d      灰 %d"),Source.Count(Dry),Source.Count(Brick),
                Source.Count(Charcoal),Source.Count(Ash)),X+227,218,17,White,.5,420.);
            Print(Box?FString::Printf(TEXT("%d / %d 件      %.1f / %.0f kg"),Box->Count(),Freight::Slots,Box->Net(),Freight::MaxKg):
                FString(TEXT("成品放入随身背包")),X+227,254,17,Soft,.5,420.);
        }else{
            Print(FString::Printf(TEXT("黏土 %d      湿坯 %d      干坯 %d"),Source.Count(Clay),Source.Count(Wet),Source.Count(Dry)),X+227,218,17,White,.5);
            Print(FString::Printf(TEXT("原木 %d      木炭 %d      木条 %d"),Source.Count(Log),Source.Count(Charcoal),Source.Count(Slat)),X+227,254,17,Soft,.5);
        }
    }
    const auto& Ref=D.Units[D.Selected];
    auto U=W.InspectUnit(D.Selected);
    const auto P=Status(U,W.Clock,W.Recipes);
    Fill({446,302,935,165},Blueprint);
    Print(FString::Printf(TEXT("%02d    %s"),D.Selected+1,*Title(Ref)),469,335,23,White);
    Print(P.State,1353,335,23,P.Ready || P.Paused?Amber:Mint,1.);
    Fill({469,364,887,7},Edge);
    if(P.Part>0.) Fill({469,364,887*FMath::Min(1.,P.Part),7},P.Ready?Amber:Mint);
    Print(P.Detail,469,406,19,White);
    const int NextId=U.Tray?W.NextOven(Ref.At):-1;
    const int Out=W.SupplyBox(D.To);
    const bool Cart=Out>=0 && W.Cargo[Out].Box.Wheels;
    const auto List=Choices(U,D.More,NextId,Condition==Weather::Rain,Cart);
    if(U.Tray && P.Ready && NextId<0) Print(TEXT("暂无敞口空窑，可以先把干坯收走"),469,441,16,Amber);
    else if(U.Room && !P.Active && !P.Ready) Print(TEXT("敞口烧砖或烧灰，封窑烧炭"),469,441,16,Soft);
    else if(U.Tray && P.Active && U.Tray->InFrame!=Empty) Print(TEXT("下一份已备好"),469,441,16,Mint);
    for(const auto& ChoiceRow:List) Button(ChoiceRow.Where,ChoiceRow.Caption,false,ChoiceRow.Main);
    if(List.IsEmpty() && P.Active) Print(TEXT("加工中，可以切换到其他工位"),470,516,19,Mint);
    Button(More,D.More?TEXT("收起   Esc"):TEXT("更多操作"),D.More);
    if(D.More && U.Rack>=0) Button(Remove,D.Confirm?TEXT("确认拆台"):TEXT("拆除制坯台"),D.Confirm);
    Line({54,711},{1380,711},Edge);
    Print(TEXT("滚轮切换工位"),55,748,17,Soft);
    Print(D.Note.IsEmpty()?TEXT("点击供料或收货位置切换容器"):D.Note,
        446,748,18,D.Failed?Amber:Mint,0.,936.);
    Arrow();
}

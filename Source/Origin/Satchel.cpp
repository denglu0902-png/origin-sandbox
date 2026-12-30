// SPDX-License-Identifier: MPL-2.0
#include "Satchel.h"
#include "Origin.h"
#include "GroveGeometry.h"

using namespace Grove;
using namespace Satchel;
using Key=EOriginAction;
void AOriginWalker::EvaluateSet(){
    auto& D=Pocket;
    if(BuiltSet || TableBuild.Started()){D.Issue=FitIssue::Unavailable;return;}
    D.Issue=Furniture.Prepare(D.Get(D.Board),D.Get(D.Legs),D.Margin);
    D.Joined=0;
    if(D.Issue==FitIssue::Ok && D.Assembly) InspectSet(true);
}

void AOriginWalker::SelectPile(bool Suggest){
    auto& D=Pocket;
    auto Top=D.Get(D.Board)?D.Rows[D.Board].Key:FormKey{};
    auto Feet=D.Get(D.Legs)?D.Rows[D.Legs].Key:FormKey{};
    D.Rows=GroupPack(Pack);
    D.Board=D.Legs=-1;
    for(int I=0;I<int(D.Rows.size());I++){
        const auto& Row=D.Rows[I];
        if(Row.Kind!=Part) continue;
        if(Row.Key==Top) D.Board=I;
        if(Row.Key==Feet) D.Legs=I;
    }
    if(Suggest){
        for(int I=0;I<int(D.Rows.size());I++){
            auto& Row=D.Rows[I];
            if(Row.Kind!=Part) continue;
            WoodPlan P=Longways(Row.Example.Plan);
            if(D.Board==-1 && P.Base.H>=180) D.Board=I;
            if(P.Base.H<=160 && (D.Legs==-1 || Row.Count>D.Rows[D.Legs].Count)) D.Legs=I;
        }
    }
    D.Selected=FMath::Clamp(D.Selected,0,FMath::Max(0,int(D.Rows.size())-1));
    D.Index=D.Selected/PageSize;
    EvaluateSet();
    CaptureIcons();
}

bool AOriginWalker::OpenPack(double Dt){
    auto& D=Pocket;
    auto Press=[&](Key K){return Intent.Start(K);};
    if(!D.Open){
        if(Sketch.Open) return false;
        if(D.ReturnDesign){
            D.Open=true;D.ReturnDesign=false;
            for(int I=0;I<3;I++) D.Templates[I]=Sketch.Saved[I].Base.Empty()?FormKey{}:GeometryKey(Sketch.Saved[I]);
            SelectPile(false);return true;
        }
        if(!Press(Key::Backpack)) return false;
        if(PlacingSet) return false;
        if(Building || Planning || Working || Stem().State.Age>=0){
            Say(TEXT("先结束当前动作或退出建造，再按 [B] 打开背包"));return false;
        }
        D={};D.Open=true;
        Sketch.ReadSlots();
        for(int I=0;I<3;I++) if(!Sketch.Saved[I].Base.Empty()) D.Templates[I]=GeometryKey(Sketch.Saved[I]);
        LastTracked[0]=LastTracked[1]=false;
        SelectPile(true);
        return true;
    }
    if(Motor.Open){EditMotor(Dt);return true;}
    D.Time-=Dt;
    auto Close=[&](){
        D.Open=false;D.Turning=false;
        Album->SetVisibility(false); Sample->SetVisibility(false);
        if(!GameMenu.Practice) HintTime=0;
    };
    if(Press(Key::Exit)){
        if(D.ToolPage) D.ToolPage=false;else Close();return true;
    }
    auto Step=CursorMotion();
    if(D.Turning){
        if(!Intent.Held(Key::Use) && !Intent.Held(Key::Dig)) D.Turning=false;
        else if(!Step.IsNearlyZero()){
            D.Angle+=Step.X*.56;
            D.Pitch=FMath::Clamp(D.Pitch+Step.Y*.5,-84.,84.);
            InspectSet(false);
        }
        return true;
    }
    D.Pointer.X=FMath::Clamp(D.Pointer.X+Step.X,1.,1438.);
    D.Pointer.Y=FMath::Clamp(D.Pointer.Y+Step.Y,1.,808.);
    auto P=D.Pointer;
    bool Click=Press(Key::Use),Secondary=Press(Key::Dig);
    if(Click && Leave.Has(P)){Close();return true;}
    auto* PickedRow=D.Get(D.Selected);
    const bool IsPart=D.Focused && PickedRow && PickedRow->Kind==Part;
    const bool CanDesign=D.Focused && PickedRow && Grove::Inventory::Wooden(PickedRow->Kind) && !D.Assembly;
    if(Click && Tools.Has(P)){
        D.ToolPage=!D.ToolPage;
        if(D.ToolPage){D.Assembly=false;Sample->SetVisibility(false);}
        return true;
    }
    if(Click && ((D.ToolPage && WoodTools.Has(P)) || (!D.ToolPage && CanDesign && Design.Has(P)))){
        const bool ToolsOnly=D.ToolPage;
        D.ToolPage=false;D.ReturnDesign=true;Close();
        Intent.Pressed=Intent.Bit(Key::Design);GameMenu.Release=true;
        EditWood(Dt);
        if(ToolsOnly && Sketch.Open){Sketch.Previous=Sketch.Page;Sketch.Page=Joinery::Mode::Tools;}
        return true;
    }
    if(D.ToolPage && Click && MotorLab::Launch.Has(P)){
        D.ToolPage=false;
        Motor.Open=true;
        Sample->SetVisibility(false);
        Motor.Scan();DisplayMotor(true);
        return true;
    }
    if(D.ToolPage){
        if(!Click && !Secondary && !Intent.Wheel) return true;
        if(P.X>900 && !Inspect.Has(P)) return true;
        D.ToolPage=false;
    }
    if(Intent.Wheel && Preview.Has(P) && D.Assembly && D.Issue==FitIssue::Ok){
        D.Zoom=FMath::Clamp(D.Zoom*pow(1.15,Intent.Wheel),.56,2.4);InspectSet(false);return true;
    }
    if(Click || Secondary) D.Time=0;
    if((Click && IsPart && FreeFit.Has(P)) || (!D.Assembly && Press(Key::Craft))){
        OpenAssembly(true);return true;
    }
    if(Click && Resume.Has(P) && Rig.Parts.Num()){OpenAssembly(false);return true;}
    if(Click && (D.Assembly || IsPart) && Assemble.Has(P)){
        D.Assembly=true;
        if(D.Issue==FitIssue::Ok) InspectSet(true);
        return true;
    }
    if(Click && Inspect.Has(P)){D.Assembly=false;return true;}
    if(Press(Key::Context) || (Click && (Palm(0).Has(P) || Palm(1).Has(P)))){
        Item& Hand=(Click?Palm(0).Has(P):Pack.Right==Empty)?Pack.Left:Pack.Right;
        if(Pack.Stow(Hand)){
            ShowItems(); SelectPile(true);D.Say(TEXT("物品已收好"));
        }else D.Say(TEXT("手里没有物品"));
        return true;
    }
    if((Click && D.Pages()>1 && (Back.Has(P) || Ahead.Has(P))) || Intent.Wheel!=0){
        D.Index=FMath::Clamp(D.Index+((Intent.Wheel>0 || (Click && Back.Has(P)))?-1:1),0,D.Pages()-1);
        D.Selected=D.Index*PageSize;D.Focused=false;
        CaptureIcons();return true;
    }
    bool TakeRow=false;
    for(int I=0;I<PageSize && (Click || Secondary);I++){
        int Row=D.Index*PageSize+I;
        if(!Slot(I).Has(P) || !D.Get(Row)) continue;
        D.Selected=Row;D.Focused=true;
        if(!Secondary) return true;
        TakeRow=true; break;
    }
    const auto* Choice=D.Get(D.Selected);
    if((Click && !D.Assembly && Take.Has(P)) || Press(Key::Accept) || TakeRow){
        if(!Choice) return true;
        Item Type=Choice->Kind;
        if(!Grove::Inventory::Wooden(Type) && Type!=Shovel && Type!=Hatchet && Type!=Crate){
            D.Say(TEXT("这种材料会在制作时从背包取用"));return true;
        }
        Item& Hand=Type==Hatchet?Pack.Left:Type==Shovel?Pack.Right:
            Pack.Right==Empty?Pack.Right:Pack.Left;
        if(Hand!=Empty){D.Say(TEXT("点击下方的手收起物品，再取出一件"));return true;}
        if(Type==Shovel && Pack.Left==Hatchet) Pack.Stow(Pack.Left);
        if(Type==Hatchet && Pack.Right==Shovel) Pack.Stow(Pack.Right);
        if(EquipPile(Pack,*Choice,Hand)){
            ShowItems(); SelectPile(false);
            D.Say(Type==Log || Type==Plank || Type==Offcut?TEXT("已拿起，关上背包按 [C] 画图"):TEXT("已拿起一件"));
        }
        return true;
    }
    if(!D.Assembly) return true;
    if((Click || Secondary) && Preview.Has(P) && D.Issue==FitIssue::Ok){D.Turning=true;return true;}
    if(Click && (PickTop.Has(P) || PickLegs.Has(P))){
        if(!Choice || Choice->Kind!=Part){D.Say(TEXT("先在左边选择已加工的自制木件"));return true;}
        if(PickTop.Has(P)) D.Board=D.Selected; else D.Legs=D.Selected;
        EvaluateSet();return true;
    }
    if(Click && (Less.Has(P) || More.Has(P))){
        D.Margin=FMath::Clamp(D.Margin+(Less.Has(P)?-5:5),5,100);
        EvaluateSet();return true;
    }
    if((Click && Install.Has(P)) || Press(Key::Craft)){
        if(D.Issue!=FitIssue::Ok){D.Say(TEXT("请先配齐合适的木件"));return true;}
        if(D.Joined<4){
            ++D.Joined; InspectSet(true);WoodSound(false);
            Controls->OnTouch.Broadcast(D.Joined%2==0,.4f);
        }else PlaceSet();
    }
    return true;
}

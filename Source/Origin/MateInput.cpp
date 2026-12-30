// SPDX-License-Identifier: MPL-2.0
#include "Origin.h"
#include "Components/SceneCaptureComponent2D.h"

void AOriginWalker::OpenAssembly(bool AddSelected){
    using namespace Mating;
    auto& D=Rig;
    if(AddSelected && D.Page==Step::Ready){
        auto* RowData=Pocket.Get(Pocket.Selected);
        if(!RowData || RowData->Kind!=Grove::Part){
            Pocket.Say(TEXT("请先用 C 加工木件，收进背包后点选木件再按 F"));return;
        }
        if(RowData->Count<=D.Count(RowData->Key)){
            Pocket.Say(TEXT("这组木件都已在草稿中，请换一组，或点「返回装配」"));return;
        }
        if(!D.Add(*RowData)){Pocket.Say(TEXT("无法生成这个木件，请检查切口"));return;}
    }
    if(D.Parts.IsEmpty()) return;
    Pocket.Assembly=Pocket.Open=Pocket.Turning=false;
    D.Open=true;D.Editing=-1;D.ClearPrompt=false;D.Grab={};
    Album->SetVisibility(false);
    InspectAssembly(true);
}

void AOriginWalker::InspectAssembly(bool Geometry){
    if(Rig.Parts.IsEmpty()) return;
    PrepareCapture();
    Rig.Camera();
    const FVector Focus(0,0,6000.);
    if(Geometry){
        GroveArt::Geo Model;Rig.Draw(Model,true);
        Model.Push(Sample,0,TEXT("cut_wood"));
        Sample->SetWorldLocation(Focus);Sample->SetVisibility(true);
    }
    double Unit=106./Rig.Display.GetSize().GetMax();
    Lens->SetWorldLocationAndRotation(Focus+(Rig.Eye-Rig.Display.GetCenter())*Unit,Rig.ViewX.Rotation());
    Lens->CaptureScene();
}
bool AOriginWalker::EditAssembly(double Dt){
    using namespace Mating;
    using Key=EOriginAction;
    auto& D=Rig;
    if(!D.Open) return false;
    D.Time-=Dt;
    auto Press=[&](Key K){return Intent.Start(K);};
    auto ToBag=[&](){
        D.Open=D.ClearPrompt=false;D.Grab={};D.Editing=-1;
        Sample->SetVisibility(false);
        Pocket.Open=true;Pocket.Assembly=Pocket.Turning=false;
        SelectPile(false);
        if(D.Page==Step::Ready && D.Parts.Num()) Pocket.Say(TEXT("选择一个木件，按 F 添加到装配，或点上方「返回装配」"));
    };
    auto Undo=[&](){
        D.Back();
        if(D.Parts.IsEmpty()){D={};ToBag();}
        else InspectAssembly(true);
    };
    const bool Exit=Press(Key::Exit);
    auto Motion=CursorMotion();
    const bool Dragging=D.Grab.Kind!=Drag::None;
    if(Dragging && Intent.Held(Key::Precision)) Motion*=.25;
    if(!Dragging && Exit){
        if(D.Editing>=0){D.Editing=-1;D.Buffer.Reset();}
        else if(D.ClearPrompt){D.ClearPrompt=false;D.Time=0.;}
        else ToBag();
        return true;
    }
    const bool PanView=Intent.Held(Key::Crouch) && Intent.Held(Key::Pan);
    if(!Dragging && !PanView && (Intent.Held(Key::Dig) || Intent.Held(Key::Pan)) && D.Editing<0){
        if(!Motion.IsNearlyZero()){
            D.Yaw+=Motion.X*.48;D.Pitch=FMath::Clamp(D.Pitch+Motion.Y*.42,-89.99,89.99);
            InspectAssembly(false);
        }
        return true;
    }
    D.Pointer.X=FMath::Clamp(D.Pointer.X+Motion.X,1.,1438.);
    D.Pointer.Y=FMath::Clamp(D.Pointer.Y+Motion.Y,1.,808.);
    auto Cursor=D.Pointer;
    if(Dragging){
        const bool Cancel=Exit || Press(Key::Dig);
        const bool Held=Intent.Held(D.Grab.Middle?Key::Pan:Key::Use);
        if(D.MoveDrag(Cancel?D.Grab.Cursor:Cursor)) InspectAssembly(D.Grab.Kind!=Drag::Pan);
        if(Cancel || !Held) D.Grab={};
        return true;
    }
    if(PanView && D.Editing<0 && Joinery::AssemblyViewport.Has(Cursor)){
        D.BeginDrag(true,true);return true;
    }
    bool Click=Press(Key::Use);
    auto Hit=[&](Area A){return Click && A.Has(Cursor);};
    auto& Moving=D.Parts[D.Current()];
    auto Set=[&](int Index,int Amount){
        Moving.Mate.Offset[Index]=Index==3?Amount%360:FMath::Clamp(Amount,-9999,9999);
        D.Editing=-1;D.Time=0.;D.Solve();InspectAssembly(true);
    };
    if(D.Editing>=0){
        constexpr Key Digits[]={Key::Number0,Key::Axe,Key::Timber,Key::Board,Key::Box,Key::Shovel,
            Key::PartSlot,Key::Number7,Key::Number8,Key::Number9};
        for(int I=0;I<10;I++) if(Press(Digits[I]) && D.Buffer.Len()<4) D.Buffer+=FString::FromInt(I);
        if(Press(Key::Erase) && !D.Buffer.IsEmpty()) D.Buffer.LeftChopInline(1);
        if(Press(Key::Dig)){D.Editing=-1;return true;}
        if(!Click && !Press(Key::Accept)) return true;
        if(D.Buffer.IsEmpty()) D.Editing=-1;
        else Set(D.Editing,FCString::Atoi(*D.Buffer));
        if(!Click) return true;
    }
    if(Hit(ReturnBag)){ToBag();return true;}
    if(D.Revision>=0 && Hit(LoadButton)){D.CancelChange();InspectAssembly(true);return true;}
    if(Hit(ResetButton)){
        if(!D.ClearPrompt){D.ClearPrompt=true;D.Say(TEXT("再点一次清空装配草稿，所有木件仍在背包里"));return true;}
        D={};ToBag();return true;
    }
    if(Click || D.Time<=0.) D.ClearPrompt=false;
    if(Press(Key::Undo) || (D.Page==Step::Ready && Hit(UndoButton))){Undo();return true;}
    if(Hit(TopView) || Hit(FrontView) || Hit(EndView) || Hit(FitView)){
        if(Hit(FitView)) D.ResetView();
        else{
            double PitchValue=Hit(TopView)?89.99:0.;
            double Angle=Hit(EndView)?0.:-90.;
            // A second click on a principal view reveals its reverse.
            if(Hit(TopView) && D.Pitch==PitchValue) PitchValue=-PitchValue;
            else if(!Hit(TopView) && D.Yaw==Angle && D.Pitch==0.) Angle+=180.;
            D.Yaw=Angle;D.Pitch=PitchValue;D.Zoom=1.;D.Pan=V::ZeroVector;
        }
        InspectAssembly(false);return true;
    }
    if(D.Page==Step::Ready && D.ShowLoad){
        const int ProbeIndex=D.Probe.Piece;
        if(Hit(Unload)){D.TestPoint(-1,{},0.);return true;}
        const bool Wheel=Intent.Held(Key::Precision) && Intent.Wheel && Joinery::AssemblyViewport.Has(Cursor);
        if(Hit(Decrease) || Hit(Increase) || Wheel){
            if(ProbeIndex<0) D.Say(TEXT("先点木件上的受力点"));
            else D.TestPoint(ProbeIndex,D.Probe.Point,D.Probe.Kg+(Wheel?Intent.Wheel:Hit(Increase)?5.:-5.));
            return true;
        }
        if(Click && !Intent.Held(Key::Crouch) && !StepLabel.Has(Cursor) && !StatusBar.Has(Cursor)){
            V Point;
            auto ProbeFace=D.Trace(Cursor,&Point);
            if(ProbeFace.Valid()){
                D.TestPoint(ProbeFace.Piece,Point,ProbeIndex<0?10.:D.Probe.Kg);
                D.Time=0.;return true;
            }
        }
    }
    if(Click && Joinery::AssemblyViewport.Has(Cursor)){
        if(StepLabel.Has(Cursor) || StatusBar.Has(Cursor)) return true;
        if(!D.Selecting() || !D.Trace(Cursor).Valid() || Intent.Held(Key::Crouch)){
            D.BeginDrag(Intent.Held(Key::Crouch));return true;
        }
    }
    if(Intent.Wheel && Joinery::AssemblyViewport.Has(Cursor)){
        D.Zoom=FMath::Clamp(D.Zoom*pow(1.14,Intent.Wheel),.45,6.);
        InspectAssembly(false);return true;
    }
    bool OK=Hit(Confirm) || Press(Key::Craft) || Press(Key::Accept);
    if(D.Selecting()){
        if(Hit(Aux) && D.Page==Step::Fixed){D.UseSocket=!D.UseSocket;return true;}
        if(Hit(Secondary)){Undo();return true;}
        if(Click && Joinery::AssemblyViewport.Has(Cursor)){
            auto Sel=D.Trace(Cursor);
            if(Sel.Valid()){D.Pick(Sel);InspectAssembly(true);}
            else D.Say(TEXT("请点在木件的面上，可按住右键旋转观察"));
        }
        return true;
    }
    if(D.Page==Step::Adjust){
        if(Hit(FineButton)){D.Fine=!D.Fine;return true;}
        if(D.Fine) for(int I=0;I<4;I++){
            int Current=Moving.Mate.Offset[I];
            if(Hit(Value(I))){D.Editing=I;D.Buffer.Reset();return true;}
            if(Hit(Sign(I))){Set(I,-Current);return true;}
            int Delta=Hit(Minus(I))?-1:Hit(Plus(I))?1:0;
            if(Value(I).Has(Cursor) && Intent.Wheel) Delta=Intent.Wheel>0?1:-1;
            if(Delta){Set(I,Current+Delta);return true;}
        }
        if(Hit(Flip)){Moving.Mate.Flip=!Moving.Mate.Flip;D.Solve();InspectAssembly(true);return true;}
        if(Hit(Quarter)){Set(3,Moving.Mate.Offset[3]+90);return true;}
        if(Hit(Center)){for(int& X:Moving.Mate.Offset) X=0;Moving.Mate.Flip=false;D.Solve();InspectAssembly(true);return true;}
        if(Hit(Secondary) || Hit(Aux)){
            bool Again=Hit(Aux);Undo();if(Again) Undo();return true;
        }
        if(OK){
            if(D.Clash){D.Say(TEXT("实体发生重叠，检查榫头尺寸、旋转角度和插入深度"));return true;}
            D.ConfirmChange();InspectAssembly(true);
            WoodSound(false);Controls->OnTouch.Broadcast(true,.32f);
        }
        return true;
    }
    for(int I=0;I<5;I++) if(Hit(Row(I))){
        int Index=D.Sheet*5+I;
        if(Index==0) D.Say(TEXT("第一件是基准件，可用下方按钮翻转整个装配体"));
        else if(D.Parts.IsValidIndex(Index)){D.Revise(Index);InspectAssembly(true);}
        return true;
    }
    if(Hit(PageLeft) || Hit(PageRight)){
        D.Sheet=FMath::Clamp(D.Sheet+(Hit(PageLeft)?-1:1),0,(D.Parts.Num()-1)/5);return true;
    }
    if(Hit(TurnX) || Hit(TurnY)){
        D.Turn(Hit(TurnX)?V::ForwardVector:V::RightVector);D.TestPoint(-1,{},0.);
        InspectAssembly(true);return true;
    }
    if(Hit(Aux)){
        if(TableBuild.Started()) D.Say(TEXT("本轮已有工作桌，仍可放置任意数量的普通装配体"));
        else if(D.WorkTop()<0) D.Say(TEXT("需要平稳支撑，高 350–1250 mm，最高处有至少 450 × 180 mm 的水平矩形板"));
        else D.Desk=!D.Desk;
        return true;
    }
    if(Hit(Secondary) || (OK && !D.CanPlace())){ToBag();return true;}
    if(OK){BeginPlacement();return true;}
    if(Hit(LoadButton)){D.ShowLoad=!D.ShowLoad;D.TestPoint(-1,{},0.);D.Time=0.;}
    return true;
}

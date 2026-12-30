// SPDX-License-Identifier: MPL-2.0
#include "OriginPanel.h"

using namespace Grove;
namespace QuickUI {
static Joinery::Area LineAt(int I){return {470.,170.+61.*I,500.,53.};}
}
bool AOriginWalker::EditOptions(double Dt){
    using Key=EOriginAction;
    using Page=FOriginOptions::Page;
    auto& V=Options;
    auto Press=[&](Key K){return Intent.Start(K);};
    auto Clear=[&](){V.Waiting=false;V.Current=Page::Closed;V.Rows.Reset();V.Held=0.;};
    if(V.Open()){
        V.Pointer+=CursorMotion();
        V.Pointer.X=FMath::Clamp(V.Pointer.X,1.,1439.);
        V.Pointer.Y=FMath::Clamp(V.Pointer.Y,1.,809.);
        const bool Click=Press(Key::Use);
        if(Press(Key::Exit) || Press(Key::Dig)){
            Clear();GameMenu.Release=Click || Intent.Held(Key::Dig);return true;
        }
        int Pick=V.Current==Page::Build && Press(Key::Joinery)?0:-1;
        for(int I=0;I<V.Rows.Num();++I)
            if((Click || Press(Key::Accept)) && QuickUI::LineAt(I).Has(V.Pointer)) Pick=I;
        if(Pick<0) return true;
        const auto SelectedRow=V.Rows[Pick];
        Clear();
        GameMenu.Release=Click;
        if(SelectedRow.Action==Key::StowRight){
            StowAndHaul(CargoTarget());return true;
        }
        // Dispatch through the same world action as the keyboard, consuming the menu click.
        Intent.Pressed=Intent.Bit(SelectedRow.Action);
        Intent.Down=Intent.Pressed | (SelectedRow.Shift?Intent.Bit(Key::Precision):0);
        Intent.Look=FVector2D::ZeroVector;Intent.Wheel=0;
        return false;
    }
    if(Pocket.Open || Shop.Open || OpenBox>=0 || Rig.Open || Rig.Placing || Sketch.Open || Building ||
       Planning || PlacingSet || Hauling || Intent.Motion || Working || Airborne || Stem().State.Age>=0){
        if(V.Waiting) Clear();
        return false;
    }
    if(V.Waiting && Press(Key::Exit)){Clear();return true;}
    const bool Build=Press(Key::Joinery) && !Intent.Held(Key::Precision);
    if(!Build){
        if(Press(Key::Craft) && !Intent.Held(Key::Precision)){V.Waiting=true;V.Held=0.;}
        if(!V.Waiting) return false;
        Intent.Pressed&=~Intent.Bit(Key::Craft);
        const uint64 Passive=Intent.Bit(Key::Inspect) | Intent.Bit(Key::Forward) | Intent.Bit(Key::Back) |
            Intent.Bit(Key::Right) | Intent.Bit(Key::Left) | Intent.Bit(Key::Crouch);
        if(Intent.Pressed & ~Passive){Clear();return false;}
        if(!Intent.Held(Key::Craft)){
            Clear();Intent.Pressed|=Intent.Bit(Key::Craft);return false;
        }
        V.Held+=FMath::Min(Dt,.1);
        if(V.Held<.32) return false;
    }
    Clear();V.Current=Build?Page::Build:Page::Use;
    V.Pointer={720.,196.};
    auto Add=[&](FString Name,FString HintText,Key K,bool Shift=false){
        V.Rows.Add(FOriginOptions::Option{MoveTemp(Name),MoveTemp(HintText),K,Shift});
    };
    if(Build){
        if(TableBuild.Ready()) Add(TEXT("工作桌已搭好"),TEXT("按住 Tab 查看方向"),Key::Joinery);
        else if(TableBuild.Started()) Add(TEXT("继续铺桌面"),TEXT("石斧 · 1 段原木    J"),Key::Joinery);
        else Add(TEXT("搭工作桌"),TEXT("石斧 · 2 段原木    J"),Key::Joinery);
        Add(TEXT("独立制坯台"),TEXT("木条 ×8    Shift + J"),Key::Joinery,true);
        Add(TEXT("自由垒泥"),TEXT("空手 · 黏土    K"),Key::Plan);
    }else{
        const int Index=CargoTarget();
        if(Index>=0){
            const auto& Box=Cargo[Index].Box;
            Add(Box.Wheels?TEXT("装车与卸车"):TEXT("打开木箱"),TEXT("F"),Key::Craft);
            Add(Box.Wheels?TEXT("推车"):TEXT("搬起木箱"),Pack.Bare()?TEXT("E"):TEXT("先收好手中物品"),Key::StowRight);
            if(!Pack.Bare()) Add(TEXT("放入手中物品"),TEXT("T"),Key::Place);
            if(Box.Count()) Add(TEXT("取出一件"),TEXT("G"),Key::ReturnItem);
            Add(Box.Wheels?TEXT("拆下轮架"):TEXT("装上轮架"),Box.Wheels?TEXT("收回 6 根木条    V"):TEXT("木条 ×6    V"),Key::Vent);
            if(!Box.Wheels && !Box.Count()) Add(TEXT("收起空箱"),TEXT("Shift + G"),Key::ReturnItem,true);
        }else if(AtKiln && ActiveChamber()){
            auto& K=ActiveChamber()->Oven;
            if(!K.Busy()){
                if(K.Load==Empty && !K.Limited) Add(TEXT("放入窑料"),TEXT("T"),Key::Place);
                if(K.Load==Dry && !K.Limited){
                    Add(TEXT("点火烧砖"),TEXT("原木 ×1    F"),Key::Craft);
                    Add(TEXT("点火烧砖"),TEXT("木炭 ×1    Shift + F"),Key::Craft,true);
                }
                if(K.Load==Log) Add(K.Limited?TEXT("点火烧炭"):TEXT("点火烧灰"),TEXT("原木 ×1    F"),Key::Craft);
                if(!K.Limited && K.Load!=Empty) Add(TEXT("取出窑内物品"),TEXT("G"),Key::ReturnItem);
                Add(K.Limited?TEXT("揭开窑盖"):TEXT("用黏土封窑"),TEXT("V"),Key::Vent);
            }
        }else if(AtTable){
            Add(TEXT("工作桌制作"),TEXT("F"),Key::Craft);
            Add(TEXT("摆上桌面"),TEXT("T"),Key::Place);
            if(Pack.OnTable || Forms.Board==Dry) Add(TEXT("取回背包"),TEXT("G"),Key::ReturnItem);
            Add(Forms.Covered?TEXT("拆下雨棚"):TEXT("搭雨棚"),Forms.Covered?TEXT("V"):TEXT("木条 ×2    V"),Key::Vent);
        }else if(Pack.Left==Log && Pack.Right==Log) Add(TEXT("合成木板"),TEXT("双手原木    F"),Key::Craft);
        else if(Pack.Left==Hatchet && (Pack.Right==Log || Pack.Right==Plank)) Add(TEXT("劈成木条"),TEXT("F"),Key::Craft);
        if(Index<0 && (Inventory::Wooden(Pack.Right) || Inventory::Wooden(Pack.Left) || Pack.Right==Crate || Pack.Left==Crate))
            Add(TEXT("放下手中木料或木箱"),TEXT("X"),Key::ReleaseWood);
        Add(TEXT("打开背包"),TEXT("B"),Key::Backpack);
        Add(TEXT("木工设计"),TEXT("C"),Key::Design);
        Add(TEXT("工坊"),TEXT("L"),Key::Workshop);
    }
    return true;
}
void AOriginWalker::UpdateCue(double Dt){
    auto& V=Options;
    if(HintTime<=0.) V.Visible-=Dt;
    V.NextCheck-=Dt;
    if(V.NextCheck>0.) return;
    V.NextCheck=.10;
    FString Next;
    if(Hauling) Next=Transit.Box.Wheels?TEXT("X 停车"):TEXT("X 放下木箱");
    else if(Planning) Next=TEXT("按住左键沿相邻格铺泥");
    else if(Building || PlacingSet) Next=TEXT("按住左键搭建");
    else if(InReach) Next=AimedLog<0?TEXT("左键 砍树"):TEXT("左键 劈开原木");
    else if(CargoTarget()>=0) Next=TEXT("F 存取物品    长按 F 更多");
    else if(AtKiln || AtTable) Next=TEXT("L 查看工坊    长按 F 更多");
    else if(CanDig) Next=TEXT("按住右键挖黏土");
    else if(Pack.Left==Log && Pack.Right==Log) Next=TEXT("F 合成木板");
    else if(!Pack.Bare() && (Pack.Left!=Hatchet || Pack.Right!=Empty)){
        const bool R=Pack.Right!=Empty;
        Next=FString::Printf(TEXT("E 收起%s%s"),R?TEXT("右手"):TEXT("左手"),ItemLabel(R?Pack.Right:Pack.Left));
    }else if(Nearby>=0 || GroundTarget()>=0)
        Next=Pack.Bare()?TEXT("E 右手拾取"):TEXT("E 收起左手石斧");
    if(Next!=V.Cue){V.Cue=MoveTemp(Next);V.Visible=2.4;}
}
void AOriginHUD::DrawOptions(AOriginWalker& W){
    FOriginPanel(*this,Canvas,W.Options.Pointer).OptionsView(W.Options);
}
void FOriginPanel::OptionsView(const FOriginOptions& V){
    const Area Card{448.,97.,544.,127.+61.*V.Rows.Num()};
    Fill(Card,Ink);Border(Card,Edge);
    Print(V.Current==FOriginOptions::Page::Build?TEXT("建造"):TEXT("选择操作"),472,133,24,White);
    Print(TEXT("返回   Esc"),965,134,17,Soft,1.);
    for(int I=0;I<V.Rows.Num();++I){
        const Area Row=QuickUI::LineAt(I);
        const bool Hot=Row.Has(Mouse);
        Fill(Row,Hot?Selected:Panel);
        if(Hot) Fill({Row.X,Row.Y,4,Row.H},Mint);
        Print(V.Rows[I].Name,491,Row.Y+26,19,Hot?Mint:White,0.,247);
        Print(V.Rows[I].Hint,948,Row.Y+26,16,Soft,1.,204);
    }
    Print(TEXT("单击选择     回车确认"),720,Card.Y+Card.H-29,16,Soft,.5);
    Arrow();
}

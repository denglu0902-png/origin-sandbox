// SPDX-License-Identifier: MPL-2.0
#include "OriginPanel.h"

using namespace Satchel;
namespace {
FString StockLabel(const Pile& P){
    if(P.Kind==Part){
        const auto& A=P.Example.Plan;
        return FString::Printf(TEXT("%d × %d × %d"),A.Base.W,A.Base.H,A.Thickness);
    }
    if(Grove::Inventory::Wooden(P.Kind)){
        const auto& Z=P.Example.Size;
        if(Z.Round) return FString::Printf(TEXT("长 %d   直径 %d"),Z.Length,Z.Width);
        return FString::Printf(TEXT("%d × %d × %d"),Z.Length,Z.Width,Z.Depth);
    }
    return FString();
}
FString FitHelp(FitIssue F){
    switch(F){
    case FitIssue::NeedTop: return TEXT("选择一块宽板，点「桌面」指定用途");
    case FitIssue::NeedLeg: return TEXT("选择四个同款木件，点「桌腿」");
    case FitIssue::NeedFour:return TEXT("需要四条相同的桌腿，尺寸与孔槽都要一致");
    case FitIssue::Same:return TEXT("请分别指定桌面和桌腿");
    case FitIssue::LegSize:return TEXT("桌腿长 350–1100，宽 24–160，厚 24–150 mm");
    case FitIssue::TopSize:return TEXT("桌面长 450–1500，宽 180–800，厚 18–100 mm");
    case FitIssue::End:return TEXT("桌腿需留出平整无孔的一端来做榫头");
    case FitIssue::Clash:return TEXT("榫眼与已有切口冲突，请调整边距或更换桌面");
    case FitIssue::Edge:return TEXT("桌腿超出桌面或相互重叠，请调整边距");
    case FitIssue::Unavailable:return TEXT("本轮已有工作桌或桌架，无法再搭第二张");
    default:return TEXT("");
    }
}
}
void AOriginHUD::DrawPack(AOriginWalker& Walker){
    FOriginPanel(*this,Canvas,Walker.Pocket.Pointer).PackView(Walker);
}
void FOriginPanel::PackView(AOriginWalker& Walker){
    if(Walker.Motor.Open){MotorView(Walker);return;}
    const auto& D=Walker.Pocket;
    const auto& Pack=Walker.Pack;
    const auto& Desk=Walker.Furniture;
    const auto* Row=D.Get(D.Selected);
    const auto* Board=D.Get(D.Board);
    const auto* Legs=D.Get(D.Legs);
    const bool Fits=D.Issue==FitIssue::Ok;
    auto Icon=[&](int Index,Area A){
        if(!Walker.IconSheet || Index<0 || Index>=14) return;
        const auto Q=XY({A.X,A.Y});
        Hud.DrawTexture(Walker.IconSheet,Q.X,Q.Y,A.W*S,A.H*S,(Index%4)*.25,(Index/4)*.25,.25,.25,
            Color::White,BLEND_Additive);
    };
    int Total=0;
    for(auto& Stack:D.Rows) Total+=Stack.Count;
    Hud.DrawRect(Color(.003,.009,.012,.79),0,0,Canvas->SizeX,Canvas->SizeY);
    Fill({32,24,1376,759},Ink);Border({32,24,1376,759},Edge);
    Border({58,53,27,24},Mint,2); Border({65,47,13,6},Mint,2);
    Line({59,62},{84,62},Mint,2);Fill({69,60,5,6},Mint);
    Print(TEXT("背包"),102,62,29,White);
    Line({191,45},{191,79},Edge);
    Print(FString::Printf(TEXT("共 %d 件    %d 组"),Total,int(D.Rows.size())),218,63,20,Mint);
    auto PartName=[&](const Pile& R)->FString{
        if(R.Kind!=Part) return Walker.ItemLabel(R.Kind);
        const auto& A=R.Example.Plan;
        const TCHAR* Type=A.Base.Kind==Shape::Round?TEXT("圆件"):A.Base.Kind==Shape::Polygon?TEXT("异形件"):
            !A.Cuts.empty()?TEXT("开槽木件"):A.Base.H>A.Thickness*3?TEXT("木板"):TEXT("方材");
        for(int I=0;I<3;I++) if(R.Key==D.Templates[I]) return FString::Printf(TEXT("模板 %d · %s"),I+1,Type);
        return Type;
    };
    const bool Piece=D.Focused && Row && Row->Kind==Part;
    if(Piece && !D.ToolPage) Button(FreeFit,Walker.Rig.Parts.IsEmpty()?TEXT("自由装配   F"):
        Walker.Rig.Page==Mating::Step::Ready?TEXT("添加所选木件   F"):TEXT("继续选面   F"),false,true);
    if(!D.ToolPage && Walker.Rig.Parts.Num()) Button(Resume,FString::Printf(TEXT("返回装配  ·  %d 件"),Walker.Rig.Parts.Num()),true);
    if(!D.Assembly && !D.ToolPage && D.Focused && Row && Grove::Inventory::Wooden(Row->Kind)) Button(Design,TEXT("设计"));
    Button(Tools,TEXT("工具"),D.ToolPage);
    Button(Leave,TEXT("关闭   Esc"));
    Print(TEXT("随身物品"),56,114,20,White);
    Print(FString::Printf(TEXT("负重 %.1f kg     体力 %.0f / %.0f"),Walker.CarryKg(),Walker.Body.Energy,Walker.Body.Capacity),230,115,16,Soft);
    if(D.Pages()>1) Print(FString::Printf(TEXT("第 %d / %d 页"),D.Index+1,D.Pages()),735,114,16,Soft,1.);
    if(D.Pages()>1){Button(Back,TEXT("<"));Button(Ahead,TEXT(">"));}
    for(int I=0;I<PageSize;I++){
        int N=I+D.Index*PageSize;
        auto* Stack=D.Get(N);
        Area A=Slot(I);
        const bool Lit=D.Focused && Stack && N==D.Selected;
        Fill(A,Lit?Selected:Stack && A.Has(Mouse)?Hover:Stack?Panel:RGB(0x122732));
        Border(A,Lit?Mint:Stack?Edge:RGB(0x213742),Lit?2.:1.);
        if(!Stack){
            Line({A.X+92,A.Y+71},{A.X+104,A.Y+71},Edge);
            Line({A.X+98,A.Y+65},{A.X+98,A.Y+77},Edge);
            continue;
        }
        Icon(I,{A.X+31,A.Y+7,134,84});
        FString Name=PartName(*Stack);
        if(D.Assembly && N==D.Board) Name=TEXT("桌面");
        else if(D.Assembly && N==D.Legs) Name=TEXT("桌腿");
        Print(Name,A.X+13,A.Y+101,18,Lit?Mint:White,0.,126.);
        Print(FString::Printf(TEXT("×%d"),Stack->Count),A.X+181,A.Y+101,19,Amber,1.);
        Print(StockLabel(*Stack),A.X+13,A.Y+125,15,Soft,0.,174);
        if(D.Assembly && (N==D.Board || N==D.Legs)) Fill({A.X+1,A.Y+1,4,A.H-2},Amber);
    }
    Print(TEXT("手持物品"),56,623,19,White);
    Print(TEXT("点击收起    E 优先收右手"),875,623,16,Soft,1.);
    for(int I=0;I<2;I++){
        auto A=Palm(I);
        Item Held=I?Pack.Right:Pack.Left;
        Fill(A,A.Has(Mouse)?Hover:Panel);Border(A,Edge);
        if(Held!=Empty) Icon(12+I,{A.X+8,A.Y+8,110,69});
        Print(I?TEXT("右手"):TEXT("左手"),A.X+135,A.Y+26,16,Soft);
        if(Held==Log)
            Print(FString::Printf(TEXT("原木   含水 %.0f%%"),Pack.HandWood[I].Moisture),A.X+135,A.Y+56,18,White,0.,172.);
        else Print(Walker.ItemLabel(Held),A.X+135,A.Y+56,20,White);
        if(Held!=Empty) Print(TEXT("已装备"),A.X+385,A.Y+43,17,Mint,1.);
    }
    Fill({913,145,469,586},Panel);
    Button(Inspect,TEXT("物品详情"),!D.Assembly && !D.ToolPage);
    if(!D.ToolPage && (Piece || D.Assembly)) Button(Assemble,Fits?TEXT("快捷工作桌   ·   可用"):TEXT("快捷工作桌"),D.Assembly);
    if(D.ToolPage){
        Print(TEXT("工具"),938,191,24,White);
        Button(WoodTools,TEXT("木工工具与制作"));
        Button(MotorLab::Launch,TEXT("电机试转"));
        const auto Sky=Walker.Clock.Current();
        const int Seconds=FMath::CeilToInt(WorldTime::Next(Walker.Clock.Seconds)-Walker.Clock.Seconds);
        Line({937,416},{1356,416},Edge);
        Print(FString::Printf(TEXT("第 %d 天    %s    剩余 %d 秒"),Walker.Clock.Day(),
            Sky==Weather::Rain?TEXT("阵雨"):Sky==Weather::Wind?TEXT("有风"):TEXT("晴"),Seconds),938,451,18,White);
        Print(FString::Printf(TEXT("加工中的窑   %d      木模   %d"),int(Walker.ActiveOvens.size()),Pack.Bag[BrickMold]),938,491,18,Soft);
        Line({937,528},{1356,528},Edge);
        Print(TEXT("快捷装备"),938,563,18,White);
        Print(TEXT("1 石斧    2 原木    3 木板"),938,606,17,Soft);
        Print(TEXT("4 木箱    5 铲子    6 木件"),938,642,17,Soft);
        Print(TEXT("X 放下木料    Shift + X 放下左手木料"),938,684,17,Soft);
    }else if(!D.Assembly){
        if(Row){
            Fill(Preview,Blueprint);
            Icon(D.Selected-D.Index*PageSize,{950,161,393,245});
            Print(PartName(*Row),940,457,25,White);
            Print(FString::Printf(TEXT("× %d"),Row->Count),1353,458,22,Mint,1.);
            Print(StockLabel(*Row),940,498,21,Amber);
            Line({940,529},{1353,529},Edge);
            const bool Handled=Grove::Inventory::Wooden(Row->Kind) || Row->Kind==Hatchet || Row->Kind==Shovel || Row->Kind==Crate;
            FString Hint=TEXT("制作时会从背包按需取用");
            if(!D.Focused && Grove::Inventory::Wooden(Row->Kind)) Hint=TEXT("点选左侧木料可设计，成品木件可装配");
            else if(Row->Kind==Part){
                Hint=FString::Printf(TEXT("共 %d 处孔槽    选中木件后按 F 自由装配"),int(Row->Example.Plan.Cuts.size()));
                int Used=Walker.Rig.Count(Row->Key);
                if(Used) Print(FString::Printf(TEXT("装配草稿已用 %d 件    还能添加 %d 件"),Used,FMath::Max(0,Row->Count-Used)),940,604,16,Mint);
            }
            else if(Row->Kind==Offcut) Hint=FString::Printf(TEXT("保留了 %d 处切口    点「设计」再次取料"),int(Row->Example.Pockets.size()));
            else if(Row->Kind==Log || Row->Kind==Plank) Hint=TEXT("点击上方「设计」直接使用这份木料");
            else if(Row->Kind==Hatchet) Hint=TEXT("左键砍树    倒地后瞄准木头继续劈砍");
            else if(Row->Kind==Carver) Hint=TEXT("木工时自动使用，可做圆件、轮廓雕刻和单面开槽");
            else if(Row->Kind==Shovel) Hint=TEXT("对准红土，按住右键采挖，左键回填");
            else if(Row->Kind==Crate) Hint=TEXT("由四段木头在工作桌上组装而成");
            Print(Hint,940,568,18,White,0.,410);
            if(Row->Kind==Offcut) Print(FString::Printf(TEXT("可用体积约 %.1f 立方厘米"),Row->Example.VolumeTwice()/2000.),940,604,16,Soft);
            Button(Take,Handled?TEXT("取出一件    回车"):TEXT("制作材料"),false,Handled);
        }else{
            Print(TEXT("背包是空的"),1148,359,22,White,.5);
            Print(TEXT("按 E 把手里的东西收好"),1148,405,18,Soft,.5);
        }
    }else{
        Fill(Preview,Blueprint);
        if(Fits && Walker.PreviewTexture){
            auto Q=XY({Preview.X,Preview.Y});
            Hud.DrawTexture(Walker.PreviewTexture,Q.X,Q.Y,Preview.W*S,Preview.H*S,0,0,1,1,Color::White,BLEND_Opaque);
            Print(TEXT("按住右键旋转    滚轮缩放"),944,176,15,Soft);
            Print(FString::Printf(TEXT("%d × %d × %d mm"),Desk.Length,Desk.Breadth,Desk.Height),943,399,16,White);
        }else{
            Print(TEXT("自制工作桌"),1148,201,22,Mint,.5);
            Print(TEXT("1 块桌面    +    4 条同款桌腿"),1148,248,22,White,.5);
            Print(TEXT("建议桌面  800 × 300 × 45"),1148,290,18,Soft,.5);
            Print(TEXT("建议桌腿  720 × 60 × 60"),1148,320,18,Soft,.5);
            Print(TEXT("用 C 画好木件，把成品收到背包"),1148,373,17,Soft,.5);
        }
        auto Pick=[&](Area A,const Pile* PartRow,FString Name,int Need){
            Fill(A,A.Has(Mouse)?Hover:Ink); Border(A,PartRow?Mint:Edge);
            Print(Name,A.X+11,A.Y+20,18,Mint);
            Print(FString::Printf(TEXT("%d / %d"),PartRow?FMath::Min(Need,PartRow->Count):0,Need),A.X+A.W-12,A.Y+20,17,White,1.);
            Print(PartRow?StockLabel(*PartRow):TEXT("选择后点此指定"),A.X+11,A.Y+48,16,Soft,0.,A.W-20);
        };
        Pick(PickTop,Board,TEXT("桌面"),1);Pick(PickLegs,Legs,TEXT("桌腿"),4);
        Button(Less,TEXT("-"));Button(More,TEXT("+"));
        Print(FString::Printf(TEXT("边距 %d mm"),D.Margin),1054,532,17,White,.5);
        Print(FString::Printf(TEXT("已合榫   %d / 4"),D.Joined),1354,532,18,Mint,1.);
        if(Fits){
            Print(FString::Printf(TEXT("透榫    %d × %d mm    榫长 %d mm"),Desk.PinX,Desk.PinY,Desk.Top.Thickness),939,577,18,White);
            Print(TEXT("落地时取用 5 个木件，取消不扣材料"),939,613,16,Soft);
        }else{
            Print(FitHelp(D.Issue),939,579,18,Amber,0.,416);
            Print(TEXT("选中左侧木件，再点桌面或桌腿分配"),939,613,16,Soft);
        }
        Button(Install,!Fits?TEXT("等待配齐木件"):D.Joined==4?TEXT("去空地放置    F"):
            FString::Printf(TEXT("装入第 %d 条桌腿    F"),D.Joined+1),false,Fits);
    }
    Print(D.ToolPage?TEXT("选择工具，或按 Esc 返回物品"):D.Time>0?D.Note:D.Assembly?TEXT("选择木件    点击桌面或桌腿    调整边距    F 逐条合榫"):
        TEXT("左键选择    右键取出一件"),57,757,17,D.Time>0?Amber:Soft);
    Print(FString::Printf(TEXT("手部污渍    左 %.0f%%    右 %.0f%%"),Walker.Body.Grime[0]*100,Walker.Body.Grime[1]*100),1381,757,16,Soft,1.);
    if(!Walker.GameMenu.Open) Arrow();
}

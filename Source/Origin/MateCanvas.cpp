// SPDX-License-Identifier: MPL-2.0
#include "OriginPanel.h"

void AOriginHUD::DrawAssembly(AOriginWalker& Walker){
    FOriginPanel(*this,Canvas,Walker.Rig.Pointer).AssemblyView(Walker);
}
void FOriginPanel::AssemblyView(AOriginWalker& Walker){
    using namespace Mating;
    const auto& D=Walker.Rig;
    if(D.Parts.IsEmpty()) return;
    auto& Last=D.Parts[D.Current()];
    const auto& JointData=Last.Mate;
    bool Ready=D.Page==Step::Ready,First=D.Page==Step::Moving,Second=D.Page==Step::Fixed;
    auto Dimensions=[](const Member& Part){
        const auto& Design=Part.Data->Plan;
        return FString::Printf(TEXT("%d × %d × %d"),Design.Base.W,Design.Base.H,Design.Thickness);
    };
    auto SizeOf=[](const Mating::Plane& Patch){
        return FString::Printf(TEXT("%.0f × %.0f mm"),Patch.Width,Patch.Height);
    };
    auto Midway=[](V Q){return FString::Printf(TEXT("%.0f × %.0f × %.0f mm"),Q.X,Q.Y,Q.Z);};
    Hud.DrawRect(Ink,0,0,Canvas->SizeX,Canvas->SizeY);
    Line({23,76},{1418,76},Edge);
    Border({25,26,25,21},Mint,2);Border({38,37,25,21},Amber,2);
    Print(TEXT("自由装配"),81,40,28,White);
    Print(FString::Printf(TEXT("木件   %02d       /       已配合   %02d"),D.Parts.Num(),
        FMath::Max(0,D.Parts.Num()-(Ready?1:2))),251,41,19,Mint);
    const bool Testing=Ready && D.ShowLoad;
    const bool Loaded=Testing && D.Parts.IsValidIndex(D.Probe.Piece);
    const auto& Result=Loaded?D.Reading:D.EmptyLoad;
    if(Ready) Button(LoadButton,TEXT("承重测试"),D.ShowLoad);
    if(D.Revision>=0) Button(LoadButton,TEXT("取消修改"));
    if(Ready) Button(UndoButton,TEXT("撤回木件   Z"));
    Button(ResetButton,D.ClearPrompt?TEXT("确定清空"):TEXT("清空草稿"),D.ClearPrompt);
    Button(ReturnBag,TEXT("返回背包   Esc"));
    auto Viewport=Joinery::AssemblyViewport;
    Fill(Viewport,Blueprint);
    if(Walker.PreviewTexture){
        auto Pos=XY({Viewport.X,Viewport.Y});
        Hud.DrawTexture(Walker.PreviewTexture,Pos.X,Pos.Y,Viewport.W*S,Viewport.H*S,0,0,1,1,Color::White,BLEND_Opaque);
    }
    Border(Viewport,Edge);
    auto Ray=D.Trace(Mouse);
    auto Overlay=[&](Selection Hit){
        const auto& Part=D.Parts[Hit.Piece];
        const auto& Face=Part.Data->Faces[Hit.Face];
        auto ToPanel=[&](V Pt){return D.Project(Part.Point(Pt));};
        Color Tint=Second?Mint:Amber;
        const bool Adjusting=D.Page==Step::Adjust;
        Color Glaze=Tint;Glaze.A=Adjusting?.16:.44;
        if(Face.Cut>=0){
            TArray<P> Path;
            for(V Pt:Face.Rim){
                P Q=ToPanel(Pt);
                if(!Viewport.Has(Q)) return;
                Path.Add(Q);
            }
            Poly(Path,Glaze,Tint,true);
        }else{
            TArray<FCanvasUVTri> Tris;
            const auto& Points=Part.Data->Mesh.Points;
            for(int J:Face.Tri){
                P A=ToPanel(Points[J]),B=ToPanel(Points[J+1]),E=ToPanel(Points[J+2]);
                if(Viewport.Has(A) && Viewport.Has(B) && Viewport.Has(E)) Tris.Add(Triangle(A,B,E,Glaze));
            }
            if(Tris.Num()) Canvas->K2_DrawTriangle(nullptr,MoveTemp(Tris));
        }
        P Q=ToPanel(Face.O+Face.N*Face.Depth);
        if(!Adjusting && Viewport.Has(Q)) Ring(Q,6,Tint);
    };
    if(D.Selecting() && Ray.Valid()) Overlay(Ray);
    if(Ready && D.ShowLoad){
        P Mark=D.Project(Result.Center);
        P Foot=D.Project(V(Result.Center.X,Result.Center.Y,D.Bounds.Min.Z));
        Color Status=Result.Safe()?Mint:Amber;
        if(Loaded){
            P Site=D.Project(D.Probe.Point);
            if(Viewport.Has(Site) && Site.Y>210. && Site.Y<679.){
                Line(Site-P(0,51),Site-P(0,5),White,3.);
                for(int K:{-1,1}) Line(Site-P(0,5),Site-P(K*8,17),White,3.);
                Ring(Site,6,White);
            }
        }
        TArray<P> Outline;
        for(auto Q:D.Support){
            P Node=D.Project(V(Q.X,Q.Y,D.Bounds.Min.Z));
            if(!Viewport.Has(Node)){Outline.Reset();break;}
            Outline.Add(Node);
        }
        if(Outline.Num()>=3){
            Poly(Outline,Status,Status,false,2.);
            for(P Node:Outline) Ring(Node,3.,Status);
        }
        if(Viewport.Has(Mark) && Viewport.Has(Foot)){
            Line(Mark,Foot,Ink,4.);Line(Mark,Foot,Status,1.7);
            Ring(Foot,6,Status);Ring(Mark,11,Ink);Ring(Mark,10,Amber);
            Fill({Mark.X-3,Mark.Y-3,6,6},Amber);
            Fill({Mark.X+14,Mark.Y-15,52,30},Ink);
            Print(TEXT("重心"),Mark.X+40,Mark.Y,17,Amber,.5);
        }
    }
    if(D.Page==Step::Adjust){
        const int AxisUnder=D.HitAxis(Mouse);
        const auto Dragging=D.Grab.Kind;
        const P Q=D.Project(D.Pivot());
        const bool Direct=Dragging==Drag::Plane || (Dragging==Drag::None && AxisUnder<0 &&
            (Ray.Piece==D.Current() || (Q-Mouse).Size()<13.));
        if(Direct && Ray.Piece==D.Current() && !D.Clash) Overlay(Ray);
        if(Viewport.Has(Q)){
            for(int I=0;I<2;I++){
                P Root,Tip;
                if(!D.Handle(I,Root,Tip)) continue;
                const P Dir=(Tip-Root).GetSafeNormal(),Side(-Dir.Y,Dir.X);
                const bool Hot=Dragging==(I?Drag::VAxis:Drag::U) || (Dragging==Drag::None && AxisUnder==I);
                const Color Tint=I?Amber:Mint;
                Line(Root,Tip,Ink,Hot?6.:4.);
                Line(Root,Tip,Tint,Hot?3.5:2.);
                Poly({Tip+Dir*5.,Tip-Dir*8.+Side*6.,Tip-Dir*8.-Side*6.},Tint,Hot?White:Tint,true,1.5);
                const P LabelAt=Tip+Dir*18.;
                if(Viewport.Has(LabelAt)) Print(I?TEXT("V"):TEXT("U"),LabelAt.X,LabelAt.Y,17,Tint,.5);
            }
            Ring(Q,9,Ink);Ring(Q,8,Direct?Amber:White);
            if(Direct) Ring(Q,4,White);
        }
    }
    Fill(StepLabel,Ink);
    if(Testing){
        Button(Decrease,TEXT("−5"));Button(Increase,TEXT("+5"));Button(Unload,TEXT("卸载"));
    }
    Print(Testing?(Loaded?FString::Printf(TEXT("木件 %02d    试重 %.0f kg"),D.Probe.Piece+1,D.Probe.Kg):FString(TEXT("点木件选择受力点"))):Ready?TEXT("总装视图"):First?TEXT("01    选择活动件上的面"):Second?TEXT("02    选择固定件上的面"):TEXT("03    检查配合"),50,121,19,First?Amber:Mint);
    Button(EndView,TEXT("右视"));Button(FrontView,TEXT("前视"));Button(TopView,TEXT("俯视"));Button(FitView,TEXT("等轴视图"));
    Fill(StatusBar,Ink);
    if(D.Selecting()){
        if(Ray.Valid()){
            const auto& Piece=D.Parts[Ray.Piece];
            const auto& Patch=Piece.Data->Faces[Ray.Face];
            FString FaceText=Patch.Cut>=0?FString::Printf(TEXT("%s %d     插入深度 %.0f mm"),
                Piece.Data->Plan.Cuts[Patch.Cut].Depth?TEXT("榫眼"):TEXT("通孔"),Patch.Cut+1,Patch.Depth):TEXT("平面");
            Print(FString::Printf(TEXT("木件 %02d      %s      %s"),Ray.Piece+1,*FaceText,*SizeOf(Patch)),51,718,18,White);
            Print(TEXT("左键选取"),1057,718,18,Mint,1.);
        }else Print(First?TEXT("将鼠标移到榫头端面或其他平面"):TEXT("可选任意已固定木件。点孔口可对准榫眼中心"),51,718,18,Soft);
    }else if(!Ready){
        Print(D.Clash?TEXT("木料相互穿插，请调整位置或更换木件"):TEXT("未检测到实体重叠"),51,718,18,D.Clash?Amber:Mint);
        const auto Mode=D.Grab.Kind;
        const TCHAR* Gesture=Mode==Drag::U?TEXT("沿 U 轴移动"):Mode==Drag::VAxis?TEXT("沿 V 轴移动"):
            Mode==Drag::Pan?TEXT("平移视图"):Mode==Drag::Plane?TEXT("沿配合面移动"):TEXT("拖动木件或白圈自由移动，拖箭头沿单轴移动");
        Print(Gesture,1059,718,16,Mode==Drag::None?Soft:White,1.);
    }else{
        FString Left=Testing?FString::Printf(TEXT("自重 %.2f kg    重心距边缘 %.1f mm"),D.Kg,Result.Edge):Midway(D.Bounds.GetSize());
        if(Loaded) Left+=D.Capacity>=999.99?TEXT("    可加 ≥1000 kg"):FString::Printf(TEXT("    预计可加 %.1f kg"),FMath::FloorToDouble(D.Capacity*10.)*.1);
        Print(Left,50,718,17,White,0.,655.);
        FString Right=Testing?FString::Printf(TEXT("%s    %s"),*Result.Utilization(),*Result.Label()):
            FString::Printf(TEXT("自重 %.2f kg    /    %s"),D.Kg,*Result.Label());
        Print(Right,1055,718,17,Result.Safe()?Mint:Amber,1.,348.);
    }
    Fill({1105,87,315,668},Panel);
    Border({1105,87,315,668},Edge);
    if(Ready){
        Print(D.CanPlace()?TEXT("装配体"):TEXT("基准件已固定"),1126,123,23,White);
        Print(D.CanPlace()?TEXT("点击下方零件可修改配合"):TEXT("从背包再选一件进行配合"),1126,163,17,Soft);
        Line({1126,191},{1398,191},Edge);
        Print(FString::Printf(TEXT("零件    %d / %d"),D.Sheet+1,(D.Parts.Num()+4)/5),1126,220,17,Mint);
        Button(PageLeft,TEXT("<"));Button(PageRight,TEXT(">"));
        for(int I=0;I<5;I++){
            int Index=D.Sheet*5+I;if(!D.Parts.IsValidIndex(Index)) break;
            auto Rect=Row(I);const auto& Part=D.Parts[Index];
            bool Hot=Ray.Valid() && Ray.Piece==Index;
            Fill(Rect,Hot?Selected:Rect.Has(Mouse) && Index>0?Hover:Ink);
            Print(FString::Printf(TEXT("%02d"),Index+1),1135,Rect.Y+20,17,Mint);
            Print(Dimensions(Part),1172,Rect.Y+20,16,White,0.,139.);
            Print(Index?FString::Printf(TEXT("接 %02d"),Part.Mate.Fixed.Piece+1):TEXT("基准"),1388,Rect.Y+20,16,Soft,1.);
        }
        Button(TurnX,TEXT("向前翻转"));Button(TurnY,TEXT("侧向翻转"));
        Button(Aux,D.Desk?TEXT("用途    工作桌"):TEXT("设为工作桌"),D.Desk);
        if(D.CanPlace()) Button(Secondary,TEXT("+   添加零件"));
        else Print(TEXT("确认放置后才会扣除木件"),1262,636,17,Soft,.5);
        Button(Confirm,D.CanPlace()?TEXT("去场景放置    F"):TEXT("+   添加零件    F"),false,true);
    }else if(D.Selecting()){
        Print(First?TEXT("选择活动面"):TEXT("选择配合面"),1126,125,23,White);
        Print(FString::Printf(TEXT("活动件    %02d"),D.Current()+1),1126,180,18,Amber);
        Print(Dimensions(Last)+TEXT(" mm"),1126,215,20,White);
        Line({1126,249},{1398,249},Edge);
        if(First){
            Print(TEXT("先选新零件的连接面"),1126,295,19,White);
            Print(TEXT("例如榫头最前端的小平面"),1126,334,17,Soft);
            Print(TEXT("当前只显示这个零件"),1126,389,17,Soft);
        }else{
            Print(TEXT("已选端面"),1126,288,17,Soft);
            Print(SizeOf(Last.Data->Faces[JointData.Moving]),1126,322,20,Amber);
            Print(TEXT("再选已有零件上的面"),1126,380,19,White);
            Print(D.UseSocket?TEXT("点孔口，定位到孔底或通孔末端"):TEXT("可直接点选孔壁或孔底"),1126,419,17,Soft,0.,268.);
            Print(TEXT("选中后可调整方向和间距"),1126,461,17,Soft);
            Button(Aux,D.UseSocket?TEXT("孔口定位   ·   开"):TEXT("孔口定位   ·   关"),D.UseSocket);
        }
        Button(Secondary,First?(D.Revision>=0?TEXT("取消修改    Z"):TEXT("移除活动件    Z")):TEXT("重选活动面    Z"));
        Print(TEXT("在模型上左键选面"),1262,699,19,Mint,.5);
    }else{
        auto& Fixed=D.Parts[JointData.Fixed.Piece];
        const auto& PlaneB=Fixed.Data->Faces[JointData.Fixed.Face];
        Print(TEXT("面配合"),1126,121,23,White);
        Print(FString::Printf(TEXT("活动件 %02d"),D.Current()+1),1126,167,17,Amber);
        Print(SizeOf(Last.Data->Faces[JointData.Moving]),1397,167,17,White,1.);
        Print(FString::Printf(TEXT("固定件 %02d"),JointData.Fixed.Piece+1),1126,204,17,Mint);
        Print(SizeOf(PlaneB),1397,204,17,White,1.);
        Line({1126,233},{1398,233},Edge);
        Button(FineButton,D.Fine?TEXT("收起"):TEXT("精调"),D.Fine);
        if(!D.Fine){
            Print(TEXT("拖动木件调整位置"),1126,285,19,White);
            Print(TEXT("需要精确尺寸时点「精调」"),1126,327,16,Soft);
            Print(D.Clash?TEXT("有重叠，请移开木件"):TEXT("确认后保留本次配合"),1126,396,17,D.Clash?Amber:Mint);
        }
        const TCHAR* Names[]={TEXT("U"),TEXT("V"),TEXT("间距"),TEXT("角度")};
        if(D.Fine) for(int I=0;I<4;I++){
            Area Box=Value(I);
            Print(Names[I],1126,Box.Y+20,17,I==0?Mint:I==1?Amber:White);
            Button(Minus(I),TEXT("–"));Button(Plus(I),TEXT("+"));Button(Sign(I),TEXT("±"));
            Fill(Box,Ink);Border(Box,D.Editing==I?Amber:Box.Has(Mouse)?Mint:Edge);
            Print(D.Editing==I?D.Buffer+TEXT("|"):FString::FromInt(JointData.Offset[I])+(I==3?TEXT("°"):TEXT("")),
                Box.Mid().X,Box.Mid().Y,18,White,.5,80.);
        }
        Button(Flip,JointData.Flip?TEXT("同向"):TEXT("反向贴合"),JointData.Flip);Button(Quarter,TEXT("旋转 90°"));
        Button(Center,TEXT("恢复居中"));
        Button(Aux,TEXT("重选两个面"));Button(Secondary,TEXT("重选固定面   Z"));
        Button(Confirm,D.Clash?TEXT("木料重叠"):TEXT("确认配合    F"),false,!D.Clash);
    }
    FString Hint=Ready && D.ShowLoad?TEXT("点选受力点    Shift + 滚轮微调 1 kg    试重只用于模拟，放置时自动卸载"):
        D.Page==Step::Adjust?TEXT("左键拖动    Shift 慢移    右键旋转    滚轮缩放"):
        Ready?TEXT("左键平移视图    右键旋转    滚轮缩放    点击右侧零件修改配合"):TEXT("左键选面    拖空白平移视图    右键旋转    滚轮缩放    连点视图查看背面");
    if(D.Editing>=0) Hint=TEXT("输入数值，回车确认，Esc 取消输入");
    else if(D.Grab.Kind!=Drag::None) Hint=TEXT("松开鼠标保留位置    按住 Shift 慢移    Esc 取消本次拖动");
    Print(D.Time>0?D.Info:Hint,23,783,17,D.Time>0?Amber:Soft,0.,1135.);
    if(D.Editing>=0 || D.Grab.Kind!=Drag::None || D.ClearPrompt) Print(TEXT("Esc   取消"),1414,783,17,White,1.);
    if(!Walker.GameMenu.Open) Arrow();
}

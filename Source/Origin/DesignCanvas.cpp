// SPDX-License-Identifier: MPL-2.0
#include "OriginPanel.h"
#include "Engine/Texture2D.h"
using namespace Joinery;
void AOriginHUD::DrawDraft(AOriginWalker& Walker){
    FOriginPanel(*this,Canvas,Walker.Sketch.Pointer).DraftView(Walker);
}
void FOriginPanel::DraftView(AOriginWalker& Walker){
    auto& D=Walker.Sketch;
    // Keep this palette local to the part document. The satchel and assembly
    // editor are separate HUD instances with their original colour scheme.
    Ink=RGB(0xffffff);Panel=RGB(0xf1f3f6);Edge=RGB(0xb9c4cf);White=RGB(0x1f3040);
    Soft=RGB(0x4e6072);Mint=RGB(0x1165ab);Amber=RGB(0x166ab4);AmberInk=Ink;
    Selected=RGB(0xd7e9fb);Hover=RGB(0xe7f2fc);Blueprint=RGB(0xf7f9fc);
    Hud.DrawRect(Panel,0,0,Canvas->SizeX,Canvas->SizeY);
    Fill({0,0,1440,810},Ink);
    FString Help;
    if(D.Sketching()){
        DrawGrid(D);Manager(D);ConfirmCorner();
        Help=D.Editing>=0?TEXT("输入毫米数值，回车确认，右键取消"):D.Dimensioning?TEXT("选择水平边、垂直边或圆，输入轮廓的总宽、总高或直径"):
          D.ToolIndex==LineTool?TEXT("单击绘制连续直线，回车闭合    右键撤销    中键平移    滚轮缩放"):
          TEXT("拖动画轮廓    单击尺寸修改    中键平移    滚轮缩放    F 整屏显示    空格 展开画布");
        if(D.DimDialog){
            auto A=DimBox;
            Fill({A.X+5,A.Y+5,A.W,A.H},Color(.08,.1,.16,.3));Fill(A,Panel);Border(A,Soft);
            Fill({A.X+1,A.Y+1,A.W-2,38},RGB(0x304357));
            Print(TEXT("修改尺寸"),A.X+14,A.Y+20,17,Ink);
            Print(D.Pending.Kind==Shape::Round?TEXT("直径"):D.Editing==0?TEXT("宽度"):TEXT("高度"),A.X+254,A.Y+20,16,Ink,1.);
            Fill({740,414,163,38},Ink);Border({740,414,163,38},Mint,1.8);
            Print(D.Buffer.IsEmpty()?FString::FromInt(D.Value(D.Editing)):D.Buffer+TEXT("|"),753,433,20,Mint);
            Print(TEXT("mm"),890,433,15,Soft,1.);
            Button(DimOK,TEXT("确定"),true);Button(DimBack,TEXT("取消"));
        }
    }else if(D.Page==Mode::Solid || D.Previewing()){
        ModelPanel(Walker);Manager(D);Direction(D);
        Help=D.Previewing()?TEXT("拖动箭头改变深度    回车确认    退格 返回草图    中键旋转"):
          TEXT("选择面后绘制草图    中键旋转    Ctrl + 中键平移    滚轮缩放    空格 视图定向    F 整屏显示");
    }else if(D.Layout()){
        PositionPanel(Walker);
        if(D.View!=Scene::Section) Direction(D);
        Help=D.Editing>=0?TEXT("输入相对木料起点的毫米数值，回车确认"):
            D.View==Scene::Position?TEXT("拖动彩色轴端移动木件    中键旋转    Q 选层    V 查看取料效果"):
            D.View==Scene::Section?TEXT("Shift 按住慢移    滚轮微调高度 1 毫米    右键取消拖动    Q 返回空间定位    V 预览取料"):
            TEXT("中键旋转查看切口，滚轮缩放    V 返回定位    Q 选层");
    }else if(D.Page==Mode::Start){
        PlaneStage(D);Manager(D);
        Help=TEXT("普通板材可直接填长、宽、厚    自定义草图请选择基准面    1 上视    2 前视    3 右视");
    }else{
        StudioHome(Walker);
        Help=D.Page==Mode::Templates?TEXT("模板保存模型及特征，导入后可以重新定位"):TEXT("设计不受工具限制，实际取料时会检查工具和工作桌");
    }
    Ribbon(D);
    Fill({0,780,1440,30},RGB(0xe8ebef));Line({0,780},{1440,780},Edge);
    Print(D.NoticeTime>0?D.Notice:Help,13,795,15,D.NoticeTime>0?RGB(0xa44712):White,0.,1020);
    if(D.Sketching()) Print(FString::Printf(TEXT("X  %d      Y  %d"),D.Tip.X,D.Tip.Y),1255,795,15,Mint,1.);
    else if(!D.Plan.Base.Empty()) Print(FString::Printf(TEXT("%d × %d × %d"),D.Plan.Base.W,D.Plan.Base.H,D.Plan.Thickness),1255,795,15,Soft,1.);
    Line({1273,785},{1273,805},Edge);Print(TEXT("毫米  /  mm"),1356,795,15,Soft,.5);
    if(Walker.GameMenu.Open) return;
    if(!D.Sketching() || !D.Grid().Has(Mouse) || D.DimDialog || Check.Has(Mouse) || Reject.Has(Mouse)){
        Poly({Mouse,Mouse+P(3,22),Mouse+P(8,15),Mouse+P(18,15)},Ink,White,true,1.25);
    }
}
void FOriginPanel::StudioHome(AOriginWalker& Walker){
    const auto& D=Walker.Sketch;
    Button(Back,TEXT("返回   Esc"));
    if(D.Page==Mode::Templates){
        Print(TEXT("我的模板"),55,130,31,White);
        for(int I=0;I<3;I++){
            Area A=SlotButton(I);auto& W=D.Saved[I];
            Fill(A,D.Slot==I?Selected:A.Has(Mouse)?Hover:Panel);Border(A,D.Slot==I?Mint:Edge,2.);
            Print(FString::Printf(TEXT("模板   0%d"),I+1),A.X+24,A.Y+36,20,White);
            if(W.Base.Empty()){Print(TEXT("未使用"),A.Mid().X,A.Mid().Y,21,Soft,.5);continue;}
            double K=FMath::Min(343./W.Base.W,194./W.Base.H);
            auto Draw=[&](const Shape& F,bool Inner){
                TArray<P> Path;
                for(auto Dot:F.Points()) Path.Add(A.Mid()-P(0,19)+P(Dot.X-W.Base.X-W.Base.W*.5,Dot.Y-W.Base.Y-W.Base.H*.5)*K);
                Poly(Path,Inner?Ink:RGB(0xd6e6f8),Inner?Amber:Mint,true,1.6);
            };
            Draw(W.Base,false);for(auto& Cut:W.Cuts) if(Cut.Side<2) Draw(Cut,true);
            Print(FString::Printf(TEXT("%d × %d × %d mm"),W.Base.W,W.Base.H,W.Thickness),A.Mid().X,A.Y+332,22,White,.5);
            Print(FString::Printf(TEXT("%s    ·    %d 处切削    ·    %s"),ViewName(W.Basis),int(W.Cuts.size()),GradeName(W.Required())),A.Mid().X,A.Y+382,17,Soft,.5);
        }
        Button(Store,D.Confirm==D.Slot?TEXT("确认覆盖"):TEXT("保存当前实体"),true);
        Button(Joinery::Load,TEXT("导入模板"),false,!D.Saved[D.Slot].Base.Empty());
        return;
    }
    Print(TEXT("木工工具"),55,132,32,White);
    Print(TEXT("按现有工具自动加工。石刻刀随身携带，机床固定在工作桌旁。"),55,181,19,Soft);
    auto& Bag=Walker.Pack;
    bool Knife=Bag.Has(Carver),Mill=Walker.TableBuild.Mill;
    for(int I=0;I<3;I++){
        Area A=I==0?Area{55,228,321,423}:I==1?Area{394,228,477,423}:Area{889,228,497,423};
        Fill(A,Panel);Border(A,Edge);
        Print(GradeName(WoodTool(I+1)),A.X+28,275,26,White);
        Print(I==0?TEXT("直边板材和简单多边形"):I==1?TEXT("圆件、单面刻花、开孔和浅槽"):TEXT("侧面钻铣、多面切削和精细零件"),A.X+28,326,18,Mint);
        Line({A.X+28,360},{A.X+A.W-28,360},Edge);
    }
    Print(TEXT("最多 6 个顶点"),83,402,18,White);
    Print(TEXT("尺寸均不小于 12 mm"),83,441,18,White);
    Print(TEXT("开局携带，收进背包也能用"),83,497,17,Soft);
    Print(Bag.Has(Hatchet)?TEXT("已携带"):TEXT("缺少石斧"),83,590,19,Mint);
    Print(TEXT("单面最多 4 刀，轮廓宽高至少 6 mm"),422,401,18,White);
    if(Knife){
        Print(TEXT("已携带，加工时自动使用"),422,452,18,Mint);
    }else{
    Print(FString::Printf(TEXT("木条   %d / 1      石斧   %s"),Bag.Bag[Slat],Bag.Has(Hatchet)?TEXT("有"):TEXT("缺少")),422,450,18,Soft);
    Print(D.RockDistance<=105.?TEXT("附近有岩石，可以敲取石片装柄"):FString::Printf(TEXT("走到岩石边，最近约 %.1f 米"),D.RockDistance/100.),422,499,18,Soft);
    Button(KnifeButton,Knife?TEXT("已携带"):TEXT("打制石刻刀"),Knife,!Knife && Bag.Bag[Slat] && D.RockDistance<=105.);
    }
    if(Mill){
        Print(TEXT("已安装在工作桌旁"),917,405,19,Mint);
        Print(Walker.AtTable?TEXT("可直接加工多面孔槽"):TEXT("靠近工作桌即可加工"),917,450,18,White);
    }else{
    Print(TEXT("装在完工的工作桌上，刻刀用作刀头"),917,401,18,White);
    Print(FString::Printf(TEXT("原木 %d / 1    木条 %d / 2    红砖 %d / 1"),Bag.Bag[Log],Bag.Bag[Slat],Bag.Bag[Brick]),917,450,18,Soft);
    Print(!Walker.AtTable?TEXT("请靠近已搭好的工作桌"):Bag.OnTable?TEXT("先用 G 收起桌上材料"):Knife?TEXT("刻刀已备好"):TEXT("先打制石刻刀"),917,499,18,Soft);
    Button(MillButton,Mill?TEXT("已安装"):TEXT("安装手摇机床"),Mill,!Mill && Knife && Walker.AtTable);
    }
    if(!Mill) Print(TEXT("木条可用石斧和一段木头按 F 劈出，红砖用干砖坯入窑烧制。"),1385,712,17,Soft,1.);
}
void FOriginPanel::DrawGrid(const Draft& D){
    const bool Carve=D.Page==Mode::Carve;
    const auto A=D.Grid();const auto L=D.Limits();
    auto Map=[&](int X,int Y){return D.Local({X,Y});};
    const double K=D.GridScale,Left=A.X+49,Top=A.Y+32,Right=A.X+A.W,Bottom=A.Y+A.H;
    Fill(A,Blueprint);
    const P First=Map(0,0),LastPoint=Map(L.X,L.Y);
    auto Draw=[&](const Shape& F,Color Face,Color Stroke,bool Solid=true){
        TArray<P> Path;
        for(auto Pt:F.Points()) Path.Add(D.Local(Pt));
        Poly(Path,Face,Stroke,Solid,2.);
    };
    Shape Sheet=Carve && D.Side<2?D.Plan.Base:Shape::Rect(0,0,L.X,L.Y);
    Draw(Sheet,Carve?RGB(0xd7e0e9):Ink,Carve?White:Edge);
    int StepMM=1;
    for(int Candidate:{1,2,5,10,20,50,100,200}){StepMM=Candidate;if(Candidate*K>=13) break;}
    for(int Axis:{0,1}){
        for(int X=0;X<=(Axis==0?L.X:L.Y);X+=StepMM){
            const double At=First[Axis]+X*K;
            bool Major=X%(5*StepMM)==0;
            Color Tint=Carve?(Major?RGB(0xb3c1ce):RGB(0xc9d4de)):(Major?RGB(0xd6dfe8):RGB(0xeef2f6));
            if(Axis==0 && At>=Left && At<=Right && LastPoint.Y>Top && First.Y<Bottom)
                Line({At,FMath::Max(Top,First.Y)},{At,FMath::Min(Bottom,LastPoint.Y)},Tint);
            if(Axis==1 && At>=Top && At<=Bottom && LastPoint.X>Left && First.X<Right)
                Line({FMath::Max(Left,First.X),At},{FMath::Min(Right,LastPoint.X),At},Tint);
        }
    }
    Draw(Sheet,Ink,Carve?Soft:Edge,false);
    if(Carve) for(int I=0;I<int(D.Plan.Cuts.size());I++){
        const auto& F=D.Plan.Cuts[I];
        if(F.Side==D.Side && I+1!=D.Active) Draw(F,Ink,Soft);
    }
    auto Plot=[&](Shape F){
        if(F.Empty()) return;
        if(D.Corner>=0 && D.Corner<int(F.Path.size())) F.Path[D.Corner]=D.Tip;
        Draw(F,Carve?RGB(0xffe6a8):RGB(0xc9dff9),RGB(0x1057c4),D.Corner<0);
        if(F.Kind!=Shape::Round) for(auto Pt:F.Points()){auto Q=D.Local(Pt);Fill({Q.X-4,Q.Y-4,8,8},Amber);}
        P A0=Map(F.X,F.Y),A1=Map(F.X+F.W,F.Y+F.H);
        if(A1.X<=Left || A0.X>=Right || A1.Y<=Top || A0.Y>=Bottom) return;
        auto Width=D.Dimension(0,F),Height=D.Dimension(1,F);
        double X=Height.Mid().X,Y=Width.Mid().Y;
        for(auto Q:{A0,A1}){
            Line({Q.X,Q.Y},{Q.X,Y+5},Soft);
            if(F.Kind!=Shape::Round) Line({Q.X,Q.Y},{X+5,Q.Y},Soft);
        }
        Line({A0.X,Y},{A1.X,Y},White,1.25);
        if(F.Kind!=Shape::Round) Line({X,A0.Y},{X,A1.Y},White,1.25);
        for(double Sign:{-1.,1.}){
            P Q=Sign<0?A1:A0;
            Poly({{Q.X,Y},{Q.X+Sign*8,Y-3},{Q.X+Sign*8,Y+3}},White,White,true,1.);
            if(F.Kind!=Shape::Round) Poly({{X,Q.Y},{X-3,Q.Y+Sign*8},{X+3,Q.Y+Sign*8}},White,White,true,1.);
        }
        for(int I=0;I<(F.Kind==Shape::Round?1:2);I++){
            auto Label=I?Height:Width;
            Fill(Label,Label.Has(Mouse)?Selected:Ink);
            if(Label.Has(Mouse)) Border(Label,Mint);
            auto Caption=F.Kind==Shape::Round?FString::Printf(TEXT("Ø%d"),F.W):FString::FromInt(I?F.H:F.W);
            Print(Caption,Label.Mid().X,Label.Mid().Y,18,Label.Has(Mouse)?Mint:White,.5);
        }
    };
    Plot(D.Drawing?D.RubberBand():D.Pending);
    for(int I=0;I<int(D.Nodes.size());I++){
        auto Q=D.Local(D.Nodes[I]);Fill({Q.X-4,Q.Y-4,8,8},Amber);
        if(I) Line(D.Local(D.Nodes[I-1]),Q,Amber,2);
    }
    if(!D.Nodes.empty()){Ring(D.Local(D.Nodes.front()),8,Mint);Line(D.Local(D.Nodes.back()),D.Local(D.Tip),Amber);}
    if(A.Has(Mouse) && !D.DimDialog && !Check.Has(Mouse) && !Reject.Has(Mouse)){
        P Q=D.Local(D.Tip);
        Line({Left,Q.Y},{Right,Q.Y},Color(.14,.36,.58,.23));Line({Q.X,Top},{Q.X,Bottom},Color(.14,.36,.58,.23));
        Ring(Q,4,Mint);
        for(int I:{1,-1}){
            Line(Mouse+P(I*4,0),Mouse+P(I*14,0),White,1.7);
            Line(Mouse+P(0,I*4),Mouse+P(0,I*14),White,1.7);
        }
    }
    // Clip the zoomed work surface to the rulers before painting any controls.
    Fill({0,0,1440,A.Y},Ink);Fill({0,Bottom,1440,810-Bottom},Ink);
    Fill({0,A.Y,A.X,A.H},Ink);Fill({Right,A.Y,1440-Right,A.H},Ink);
    Fill({A.X,A.Y,49,A.H},Panel);Fill({A.X,A.Y,A.W,32},Panel);Border(A,Edge);
    for(int Axis:{0,1}){
        for(int X=0;X<=(Axis==0?L.X:L.Y);X+=StepMM){
            double At=First[Axis]+X*K;
            bool Major=X%(5*StepMM)==0;
            if(Axis==0 && At>=Left && At<=Right){
                Line({At,Top},{At,Top-(Major?9:4)},Soft);
                if(Major && At<Right-14) Print(FString::FromInt(X),At,Top-20,14,Soft,.5);
            }
            if(Axis==1 && At>=Top && At<=Bottom){
                Line({Left,At},{Left-(Major?9:4),At},Soft);
                if(Major && At<Bottom-6) Print(FString::FromInt(X),Left-12,At,14,Soft,1.,33);
            }
        }
    }
    Print(TEXT("mm"),A.X+22,A.Y+15,15,Mint,.5);
    if(!D.Expanded) DrawingAxes({369.,690.},D,true);
}
void FOriginPanel::DrawCapture(AOriginWalker& Walker){
    const auto& D=Walker.Sketch;
    const bool Rendered=D.Layout() || (D.WoodFinish && !D.Previewing());
    Fill(Orbit,Blueprint);
    if(D.MeshOK){
        auto Q=XY({Orbit.X,Orbit.Y});
        if(Rendered && Walker.PreviewTexture){
            const double Span=(1368./852.)/(Orbit.W/Orbit.H);
            Hud.DrawTexture(Walker.PreviewTexture,Q.X,Q.Y,Orbit.W*S,Orbit.H*S,0,(1.-Span)*.5,1,Span,Color::White,BLEND_Opaque);
        }else if(Walker.DrawingTexture){
            Hud.DrawTexture(Walker.DrawingTexture,Q.X,Q.Y,Orbit.W*S,Orbit.H*S,0,0,1,1,Color::White,BLEND_Opaque);
        }
    }
    Border(Orbit,Edge);
}
void FOriginPanel::ModelPanel(AOriginWalker& Walker){
    const auto& D=Walker.Sketch;
    DrawCapture(Walker);
    Color Text=D.WoodFinish && !D.Previewing()?Ink:White;
    DrawingAxes({345,711},D,false);
    if(D.Previewing()){
        ConfirmCorner();
        auto Start=D.DepthBase(),Tip=D.DepthGrip(),Dir=D.DepthDir();
        P Side(-Dir.Y,Dir.X);
        if(Orbit.Has(Start)){Line(Start,Tip,Ink,5.);Line(Start,Tip,Mint,2.6);Ring(Start,4,Mint);}
        Poly({Tip+Dir*5,Tip-Dir*14+Side*8,Tip-Dir*14-Side*8},Mint,White,true,1.25);
        Ring(Tip,18,(Mouse-Tip).Size()<22.?RGB(0xdb7709):Mint);
        Area A=D.DepthLabel();
        auto Dim=A.Mid();
        Fill(A,A.Has(Mouse)?Selected:Ink);Border(A,Mint);
        Print(!D.Pull?TEXT("完全贯穿"):FString::Printf(TEXT("%d mm"),D.Pull),Dim.X,Dim.Y,17,Mint,.5);
        Print(D.Cutting()?TEXT("切除预览"):TEXT("凸台预览"),302,169,18,White);
        return;
    }
    if(D.FaceSelection>=0){
        Button(FaceSketch,TEXT("草图绘制"),false,true);Button(FaceNormal,TEXT("正视于"));
    }
    int Hit=D.Hovered>=0?D.Hovered:D.FaceSelection;
    if(Hit>=0 && D.WoodFinish && !D.Orbiting){
        TArray<FCanvasUVTri> Buffer;
        for(int I=0;I<D.Sides.Num();I++) if(D.Sides[I]==Hit){
            auto A=D.Project(D.Triangles[3*I]),B=D.Project(D.Triangles[3*I+1]),E=D.Project(D.Triangles[3*I+2]);
            if(Orbit.Has(A) && Orbit.Has(B) && Orbit.Has(E)) Buffer.Add(Triangle(A,B,E,Selected));
        }
        if(!Buffer.IsEmpty()) Canvas->K2_DrawTriangle(nullptr,MoveTemp(Buffer));
    }
    Print(Hit<0?TEXT("请选择加工面"):FString::Printf(TEXT("加工面    %s"),FaceName(D.Basis,Hit)),297,168,17,Text);
    Print(FString::Printf(TEXT("%s    /    %s"),D.WoodFinish?TEXT("木纹"):TEXT("着色并显示边线"),GradeName(D.Plan.Required())),1415,755,15,Text,1.);
}

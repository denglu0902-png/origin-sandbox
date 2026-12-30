// SPDX-License-Identifier: MPL-2.0
#include "OriginPanel.h"
using namespace Joinery;
void FOriginPanel::StockSection(const Draft& D){
    Fill(Orbit,Blueprint);Border(Orbit,Edge);
    const int Layer=D.Top();
    const auto& Plan=D.Plan;
    const bool Lack=!D.Room();
    const int Inset=D.Stock.EdgeAt(Layer,Layer+Plan.Thickness);
    if(!Plan.Fits(D.Size)){
        Print(TEXT("木件尺寸超过这块木料，旋转或更换木料"),856,425,24,Amber,.5);
        return;
    }
    const double K=D.SectionScale();
    const Area Board=D.SectionBounds();
    const P Centre=Board.Mid(),Zero(Board.X,Board.Y);
    const double AtX=Plan.Base.X+Plan.Base.W*.5;
    if(D.Size.Round){
        TArray<P> LogEdge;
        for(int I=0;I<80;I++) LogEdge.Add(Centre+P(cos(I*PI/40.),sin(I*PI/40.))*(EndView.W*.5));
        Poly(LogEdge,RGB(0x74513b),RGB(0xe6af74),true,2.2);
        for(int I=1;I<=8;I++) Ring(Centre,EndView.W*I/18.,RGB(0x896348));
    }else{
        Fill(Board,RGB(0x74513b));Border(Board,RGB(0xe6af74));
    }
    // Slice all contours at one longitudinal station. Disconnected spans
    // of a concave part stay separate, as do cuts in different layers.
    auto Section=[&](const Shape& Contour,int Offset,int Thick,bool Chosen){
        auto Points=Contour.Points();
        TArray<double> Crossings;
        for(size_t I=0;I<Points.size();I++){
            auto A=Points[I],B=Points[(I+1)%Points.size()];
            if((A.X>AtX)!=(B.X>AtX)) Crossings.Add(A.Y+(B.Y-A.Y)*(AtX-A.X)/(B.X-A.X));
        }
        Crossings.Sort();
        for(int I=1;I<Crossings.Num();I+=2){
            Area Span{Zero.X+K*Crossings[I-1],Zero.Y+Offset*K,K*(Crossings[I]-Crossings[I-1]),K*Thick};
            Fill(Span,Chosen?(Lack?RGB(0x8a3f39):RGB(0x227263)):Ink);
            Border(Span,Chosen?(Lack?RGB(0xff8367):Mint):RGB(0xe4bc91),1.8);
            if(Span.W>=50 && Span.H>=17)
                Print(Chosen?TEXT("待取"):TEXT("已取"),Span.X+Span.W*.5,Span.Y+Span.H*.5,14,Chosen?Ink:Soft,.5);
        }
    };
    for(auto& Cut:D.Stock.Pockets) Section(Cut,Cut.Top,Cut.Depth,false);
    const int SpanMM=FMath::Max(0,D.Size.Width-2*Inset);
    const Area Band{Zero.X+Inset*K,Zero.Y+Layer*K,K*SpanMM,K*Plan.Thickness};

    Border(Band,Amber,1.);
    Section(Plan.Base,Layer,Plan.Thickness,true);

    Line({983,216},{983,695},Edge);
    Print(TEXT("端面剖视"),1025,252,25,White);
    if(D.Detailed) Print(FString::Printf(TEXT("木件起点 X = %d mm"),Plan.Base.X),1025,304,18,Mint);
    if(D.Detailed){
    Print(FString::Printf(TEXT("木件中点剖面 X = %.1f mm"),AtX),1025,340,16,Soft);
    Print(FString::Printf(TEXT("横向     Y = %d mm"),Plan.Base.Y),1025,371,16,Soft);
    Print(FString::Printf(TEXT("距顶部   Z = %d mm"),Layer),1025,402,16,Soft);
    }
    Print(FString::Printf(TEXT("本层最宽   %d mm"),SpanMM),1025,D.Detailed?438:311,19,Amber);
    for(int I=0;I<3;I++){
        Area Chip{1025,462.+I*38.,18,18};
        Fill(Chip,I==0?RGB(0x74513b):I==1?Ink:RGB(0x227263));Border(Chip,I==2?RGB(0x168e7a):Soft);
        Print(I==0?TEXT("可用木料"):I==1?TEXT("已经取走"):TEXT("本次取料"),1061,Chip.Y+9,17,White);
    }
    Print(TEXT("按住左键拖动待取木件    左右调 Y    上下调 Z"),315,725,18,Soft);
}
void FOriginPanel::PositionPanel(AOriginWalker& Walker){
    const auto& D=Walker.Sketch;
    const auto& Plan=D.Plan;
    const auto& B=Plan.Base;
    auto Z=D.Size;
    const bool Fits=D.Room();
    if(D.View==Scene::Section) StockSection(D);
    else{
        DrawCapture(Walker);
        if(D.Placement()){
            auto Map=[&](double L,double W,double H){return D.Project(D.Relative(L,W,H));};
            auto Segment=[&](P U,P V,Color Tint,double Pen=1.3){
                if(Orbit.Has(U) && Orbit.Has(V)) Line(U,V,Tint,Pen);
            };
            const int Steps=Z.Round?64:4;
            auto End=[&](int I,int Side){
                double T=2.*PI*I/Steps;
                return Map(Side*Z.Length,Z.Round?.5*Z.Width*(1.+cos(T)):(I%4==1 || I%4==2?Z.Width:0),
                    Z.Round?.5*Z.Depth*(1.+sin(T)):(I%4>=2?Z.Depth:0));
            };
            for(int I=0;I<Steps;I++){
                for(int J=0;J<2;J++) Segment(End(I,J),End(I+1,J),RGB(0xd4a26c),1.8);
                if(!Z.Round || I%8==0) Segment(End(I,0),End(I,1),RGB(0x916e4b));
            }
            for(auto& Cut:D.Stock.Pockets){
                auto Loop=Cut.Points();
                for(size_t I=0;I<Loop.size();I++){
                    auto A=Loop[I],Q=Loop[(I+1)%Loop.size()];
                    for(int H:{Cut.Top,Cut.Top+Cut.Depth}) Segment(Map(A.X,A.Y,H),Map(Q.X,Q.Y,H),RGB(0x687689));
                    Segment(Map(A.X,A.Y,Cut.Top),Map(A.X,A.Y,Cut.Top+Cut.Depth),RGB(0x687689));
                }
            }
            P O=D.Project(D.Anchor());
            for(int I=0;I<3;I++){
                auto Q=D.Handle(I);
                Color Hue=I==0?RGB(0xff866e):I==1?RGB(0x19a677):RGB(0x328bf5);
                if(!Orbit.Has(Q)) continue;
                Segment(O,Q,Hue,3.);
                Fill({Q.X-16,Q.Y-16,32,32},Ink);
                Border({Q.X-16,Q.Y-16,32,32},Hue,(Mouse-Q).Size()<21?3:1.5);
                Print(I==0?TEXT("X"):I==1?TEXT("Y"):TEXT("Z"),Q.X,Q.Y,19,Hue,.5);
            }
            if(Orbit.Has(O)) Ring(O,6,White);
        }
        Print(D.Placement()?TEXT("琥珀色线框为毛坯，灰线为已有切口"):D.Cutaway?TEXT("余料剖视  /  成品已移出"):TEXT("完整余料  /  成品已移出"),306,747,17,Ink);
        if(D.View==Scene::Extract) Button(CrossToggle,D.Cutaway?TEXT("查看整料"):TEXT("查看剖面"));

    }
    Fill({0,140,271,640},Ink);
    Line({271,140},{271,780},Edge);
    Fill({0,140,270,37},Panel);
    Mark(Cmd::Material,{23,158},true,.72);
    Print(TEXT("毛坯与取料位置"),47,158,17,White);
    const auto& Source=D.Sources[D.StockIndex];
    Print(FString::Printf(TEXT("木料 %d / %d"),D.StockIndex+1,int(D.Sources.size())),13,199,16,Soft);
    Button(Precise,D.Detailed?TEXT("收起"):TEXT("精确定位"),D.Detailed);
    if(D.Sources.size()>1){Button(StockPrev,TEXT("<"));Button(StockNext,TEXT(">"));}
    Print(FString::Printf(TEXT("%s · %s"),Source.Hand<0?TEXT("背包"):Source.Hand?TEXT("右手"):TEXT("左手"),Walker.ItemLabel(Source.Kind)),135,228,16,Mint,.5,179);
    Print(Z.Round?FString::Printf(TEXT("长 %d    直径 %d mm"),Z.Length,Z.Width):
        FString::Printf(TEXT("%d × %d × %d mm"),Z.Length,Z.Width,Z.Depth),13,269,17,White);
    Line({13,290},{258,290},Edge);
    if(!D.Detailed){
        Print(FString::Printf(TEXT("距端头   %d mm"),Plan.Base.X),13,321,18,Mint);
        Print(D.View==Scene::Section?TEXT("拖动木件，按 Shift 慢移"):TEXT("拖动彩色轴调整取料位置"),13,358,16,Soft);
    }else for(int I=0;I<3;I++){
        auto A=Coord(I);
        Print(I==0?TEXT("X 起点"):I==1?TEXT("Y 横向"):TEXT("Z 距顶"),A.X,315,15,Soft);
        Fill(A,A.Has(Mouse)?Hover:Ink);Border(A,I==D.Editing?Amber:Edge);
        Print(I==D.Editing?D.Buffer+TEXT("|"):FString::FromInt(D.Value(I)),A.Mid().X,A.Mid().Y,19,White,.5);
    }
    Button(CentreBlank,TEXT("木件居中"));Button(Turn,TEXT("旋转 90°"));
    Button(Upper,TEXT("贴上沿"),D.Chosen==Plane::UpFace);Button(Middle,TEXT("中间层"),D.Chosen==Plane::Middle);
    Button(Lower,TEXT("贴下沿"),D.Chosen==Plane::DownFace);Button(AutoFace,TEXT("自动选层"),D.Chosen==Plane::Automatic);
    Print(!Plan.Fits(Z)?TEXT("毛坯太小，请换料或旋转"):!Fits?TEXT("选区超出边缘或碰到旧切口"):TEXT("当前区域可取料"),13,570,16,Fits?Mint:RGB(0xb04717),0.,246);
    Print(FString::Printf(TEXT("需要%s    ·    %s"),GradeName(Plan.Required()),D.Accessible()?TEXT("工具可用"):TEXT("未满足条件")),13,603,16,D.Accessible()?Soft:RGB(0xb04717),0.,246);
    Print(FString::Printf(TEXT("木件   %d × %d × %d mm"),B.W,B.H,Plan.Thickness),13,633,15,Soft,0.,246);
    Button(ReturnSolid,TEXT("返回实体修改"));
    Button(Process,TEXT("取下"),false,Fits && D.Accessible());
    Button(KeepCutting,TEXT("取下并继续"),Fits && D.Accessible());
}

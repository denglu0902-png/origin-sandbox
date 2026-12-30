// SPDX-License-Identifier: MPL-2.0
#include "OriginPanel.h"
using namespace Joinery;
void FOriginPanel::PlaneStage(const Draft& D){
    int Pick=D.DatumHit(Mouse);
    for(int I=0;I<64;I++){
        int V=215+(I*40/64);
        Fill({Orbit.X,Orbit.Y+I*10.,Orbit.W,10.5},Color::FromSRGBColor(FColor(V,FMath::Min(255,V+7),FMath::Min(255,V+15))));
    }
    Print(TEXT("选择草图基准面"),299,171,21,White);
    Print(TEXT("点选下方平面，或在左侧设计树中选择"),299,202,16,Soft);
    for(int K=0;K<2;K++) for(int I=0;I<3;I++){
        if((I==Pick)!=(K==1)) continue;
        auto Pt=[&](double X,double Y){return PlaneOrigin+DatumU(I)*X+DatumV(I)*Y;};
        auto FaceColor=K?RGB(0xd1e8fa):RGB(0xc7dfef);
        Color Stroke=K?RGB(0xdb7709):I==1?RGB(0x3679af):RGB(0x5693bb);
        Poly({Pt(-1,-1),Pt(1,-1),Pt(1,1),Pt(-1,1)},FaceColor,Stroke,K>0,K?2.5:1.6);
        for(double T:{-.75,-.5,-.25,.25,.5,.75}) if(K){
            Line(Pt(-1,T),Pt(1,T),RGB(0xb1cfe4));Line(Pt(T,-1),Pt(T,1),RGB(0xb1cfe4));
        }
    }
    for(int I=0;I<3;I++){
        Area A=PlaneName(I);
        Color Pen=I==Pick?RGB(0xb65a00):Mint;
        Line(A.Mid(),I==0?PlaneOrigin+DX:I==1?PlaneOrigin-DX+DZ:PlaneOrigin-DY+DZ,Pen,1.4);
        Fill(A,I==Pick?RGB(0xffedd5):RGB(0xf8fcff));Border(A,Pen);
        Print(FString::Printf(TEXT("%s   %d"),Datum(I),I+1),A.Mid().X,A.Mid().Y,17,Pen,.5);
    }
    for(int I=0;I<3;I++){
        P A=I==0?DX:I==1?DY:DZ;
        Color C=I==0?RGB(0xcb3e32):I==1?RGB(0x207f4a):RGB(0x1760aa);
        for(int J=-11;J<11;J++) Line(PlaneOrigin+A*(J*.1),PlaneOrigin+A*(J*.1+.058),C,1.25);
        P Tip=PlaneOrigin+A*.32;
        Line(PlaneOrigin,Tip,C,2.5);Ring(Tip,2.6,C);
        Print(I==0?TEXT("X"):I==1?TEXT("Y"):TEXT("Z"),Tip.X+10,Tip.Y-8,16,C);
    }
    Ring(PlaneOrigin,4,White);
    Print(TEXT("原点"),PlaneOrigin.X-17,PlaneOrigin.Y+24,15,Soft,.5);
}
void FOriginPanel::Manager(const Draft& D){
    if(D.Expanded) return;
    Fill({0,140,272,640},Ink);
    Line({271,140},{271,780},Edge,1.5);
    bool Tree=D.Page==Mode::Solid || D.Page==Mode::Start;
    Fill({0,140,270,37},Panel);
    Mark(Tree?Cmd::Wide:Cmd::Edit,{23,158},true,.72);
    Print(Tree?TEXT("特征设计树"):TEXT("属性管理器"),46,158,17,White);
    Line({0,177},{270,177},Edge);
    if(!Tree){DraftCard(D);return;}
    bool New=D.Page==Mode::Start;
    Print(TEXT("木件1"),42,202,19,White);
    Mark(Cmd::Iso,{22,201},true,.67);
    Line({22,220},{22,375},Edge);
    Fill({35,223,17,18},RGB(0xf5c778));Border({35,223,17,18},RGB(0x96783d));
    Print(TEXT("材料    木材"),65,233,16,Soft);
    int HoverPlane=New?D.DatumHit(Mouse):-1;
    for(int I=0;I<3;I++){
        Area A=PlaneButton(I);
        if(I==HoverPlane || A.Has(Mouse)) Fill(A,Hover);
        Line({22,A.Mid().Y},{35,A.Mid().Y},Edge);
        P Mid(47,A.Mid().Y);
        P X=I==2?P(6,-4):P(9,1),Y=I==0?P(-3,6):P(0,8);
        Poly({Mid-X-Y,Mid+X-Y,Mid+X+Y,Mid-X+Y},Selected,Mint,true,1.2);
        Print(Datum(I),66,A.Mid().Y,17,I==HoverPlane?Mint:White);
        if(New) Print(FString::FromInt(I+1),244,A.Mid().Y,15,Soft,1.);
    }
    Line({22,374},{37,374},Edge);Line({44,380},{44,365},RGB(0x298239),2.);
    Line({44,380},{57,380},RGB(0xcb4731),2.);
    Print(TEXT("原点"),66,374,17,White);
    if(New){
        Line({12,415},{256,415},Edge);
        Print(TEXT("快速板材   /   毫米"),14,442,18,Mint);
        for(int I=0;I<3;++I){
            const auto Box=BoardValue(I);
            Print(I==0?TEXT("长"):I==1?TEXT("宽"):TEXT("厚"),Box.Mid().X,475,16,Soft,.5);
            Fill(Box,Box.Has(Mouse)?Hover:Ink);Border(Box,I==D.Editing?Mint:Edge);
            Print(I==D.Editing?D.Buffer+TEXT("|"):FString::FromInt(D.BoardSize[I]),Box.Mid().X,Box.Mid().Y,18,White,.5);
        }
        Button(FastBoard,D.CanCut?TEXT("去木料上定位"):TEXT("生成板材"),false,true);
        Print(TEXT("自定义形状请先选基准面"),14,637,16,Soft);
        Print(TEXT("已有图纸可从「我的模板」导入"),14,665,16,Soft,0.,243);
        Print(FString::Printf(TEXT("可用木料   %d 组"),int(D.Sources.size())),17,704,17,White);
        Print(TEXT("没有木料时也能先画图。"),17,737,16,Soft);
        return;
    }
    if(D.Plan.Cuts.size()>4){Button(TreePrev,TEXT("‹"));Button(TreeNext,TEXT("›"));}
    for(int I=0;I<5;I++){
        int J=D.FirstFeature+I;
        if(J>int(D.Plan.Cuts.size())) break;
        auto A=FeatureNode(I);
        bool Chosen=J==D.Feature;
        if(Chosen || A.Has(Mouse)) Fill(A,Chosen?Selected:Hover);
        Line({22,A.Y-3},{22,A.Mid().Y},Edge);Line({22,A.Mid().Y},{34,A.Mid().Y},Edge);
        Mark(J==0?Cmd::Boss:Cmd::Cut,{47,A.Mid().Y},true,.63);
        int Depth=J?D.Plan.Cuts[J-1].Depth:D.Plan.Thickness;
        Print(J?FString::Printf(TEXT("切除-拉伸%d"),J):TEXT("凸台-拉伸1"),65,A.Mid().Y,16,Chosen?Mint:White);
        Print(Depth?FString::Printf(TEXT("%d mm"),Depth):TEXT("贯穿"),249,A.Mid().Y,15,Soft,1.);
    }
    Line({11,549},{257,549},Edge);
    for(int I=0;I<6;I++){
        auto A=FaceButton(I);bool Ready=D.Sides.Contains(int8(I));
        if(Ready) Button(A,FaceName(D.Basis,I),I==D.FaceSelection);
        else Print(FaceName(D.Basis,I),A.Mid().X,A.Mid().Y,16,Edge,.5);
    }
    Button(Cancel,TEXT("编辑所选特征"));
    Button(Main,TEXT("选择木料与位置"),false,true);
}
void FOriginPanel::DraftCard(const Draft& D){
    bool Preview=D.Previewing(),Cut=D.Cutting(),Round=D.Pending.Kind==Shape::Round;
    Print(Preview?(Cut?TEXT("切除-拉伸"):TEXT("凸台-拉伸")):Cut?TEXT("面上草图"):TEXT("草图绘制"),14,207,21,White);
    Print(Cut?FaceName(D.Basis,D.Side):Datum(D.Basis),256,208,15,Mint,1.,100);
    auto Label=[&](FString Text,double Y){
        Fill({1,Y-14,269,29},Panel);
        Print(Text,14,Y,16,Soft);
    };
    auto Number=[&](int I){
        auto A=Field(I);
        bool Focus=D.Editing==I && !D.DimDialog;
        Fill(A,A.Has(Mouse)?Hover:Ink);Border(A,Focus?Mint:Edge,Focus?2.:1.);
        Print(Focus?D.Buffer+TEXT("|"):D.Pending.Empty() && I!=2?TEXT("—"):I==2 && D.Cutting() && D.Pull==0?TEXT("完全贯穿"):FString::FromInt(D.Value(I)),
          A.X+10,A.Mid().Y,18,Focus?Mint:White);
        if(!Cut || I!=2 || D.Pull!=0) Print(TEXT("mm"),A.X+A.W-9,A.Mid().Y,14,Soft,1.);
    };
    Label(Preview?TEXT("所选轮廓"):TEXT("草图尺寸"),246);
    if(Preview){
        Mark(Cmd::Sketch,{31,285},true,.77);
        Print(FString::Printf(TEXT("草图%d"),D.Feature+1),55,285,18,Mint);
        Print(FString::Printf(TEXT("%d × %d mm"),D.Pending.W,D.Pending.H),16,320,18,White);
    }else{
        Print(Round?TEXT("直径"):TEXT("宽度"),14,278,15,Soft);Number(0);
        if(!Round){Print(TEXT("高度"),140,278,15,Soft);Number(1);}
        else Print(TEXT("圆形轮廓"),140,314,16,Soft);
    }
    Label(Cut?TEXT("方向 1   ·   切除深度"):TEXT("方向 1   ·   拉伸深度"),358);
    Line({25,390},{25,413},Mint,2.);Line({19,407},{25,413},Mint,2.);Line({31,407},{25,413},Mint,2.);
    Number(2);
    if(Cut) Button(Through,D.Pull?TEXT("完全贯穿"):TEXT("改为给定深度"),!D.Pull);
    if(Preview){
        Label(TEXT("预览"),498);
        Print(TEXT("拖动蓝色箭头调节深度。"),14,539,16,Soft);
        Print(TEXT("点对勾保留，叉号返回草图。"),14,568,16,Soft);
        Print(FString::Printf(TEXT("加工需要   %s"),GradeName(D.Plan.Required())),14,619,17,D.Accessible()?Mint:RGB(0xa55213));
    }else{
        Print(TEXT("起点 X"),14,489,15,Soft);Print(TEXT("起点 Y"),140,489,15,Soft);
        Number(3);Number(4);
        Button(FitShape,Cut?TEXT("在面上居中"):TEXT("缩放至草图"));
        Print(D.Dimensioning?TEXT("点选边线或尺寸"):TEXT("点击图上尺寸直接修改"),15,631,16,Mint);
    }
    Button(Cancel,Preview?TEXT("返回草图"):TEXT("取消草图"));
    Button(Main,Preview?TEXT("确定"):!D.Nodes.empty()?TEXT("闭合轮廓"):Cut?TEXT("预览拉伸切除"):TEXT("预览拉伸凸台"),false,true);
}

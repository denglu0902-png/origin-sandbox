// SPDX-License-Identifier: MPL-2.0
#include "OriginPanel.h"

using namespace Joinery;
void FOriginPanel::Mark(Cmd What,P Centre,bool Active,double Scale){
    const auto Blue=Active?RGB(0x1865af):RGB(0x8c9dab),Dark=Active?RGB(0x3c5066):RGB(0x96a3ad),
        Red=Active?RGB(0xc94432):RGB(0xb5bbc1),Gold=Active?RGB(0xf8bd57):RGB(0xc6ccd0),
        Sky=Active?RGB(0x9dc8ee):RGB(0xd4dadd),Pale=Active?RGB(0xddeefd):RGB(0xe6e8ea),
        Green=Active?RGB(0x267943):RGB(0x95a3ac);
    auto Pt=[&](double X,double Y){return Centre+P(X,Y)*Scale;};
    auto Stroke=[&](double X,double Y,double R,double B,Color Tint,double Weight=1.7){Line(Pt(X,Y),Pt(R,B),Tint,Weight*Scale);};
    auto Spot=[&](double X,double Y){
        auto At=Pt(X,Y);Fill({At.X-2.5*Scale,At.Y-2.5*Scale,5*Scale,5*Scale},Blue);
    };
    auto Solid=[&](bool Cut){
        Poly({Pt(-15,-7),Pt(2,-14),Pt(15,-7),Pt(-2,1)},Cut?Pale:Gold,Dark,true,1.25);
        Poly({Pt(-15,-7),Pt(-2,1),Pt(-2,14),Pt(-15,6)},Cut?Sky:Pale,Dark,true,1.25);
        Poly({Pt(-2,1),Pt(15,-7),Pt(15,6),Pt(-2,14)},Cut?Gold:Sky,Dark,true,1.25);
        if(Cut){
            Poly({Pt(-8,-6),Pt(1,-10),Pt(8,-6),Pt(-1,-2)},Dark,Blue,true,1.2);
            Stroke(0,-16,0,-5,Red,2.3);Stroke(-4,-10,0,-5,Red,2.);Stroke(0,-5,4,-10,Red,2.);
        }
    };
    auto Pencil=[&](){
        Poly({Pt(-8,8),Pt(9,-12),Pt(14,-8),Pt(-3,12)},Gold,Dark,true,1.3);
        Poly({Pt(-8,8),Pt(-3,12),Pt(-11,15)},Blue,Dark,true,1.);
        Stroke(9,-10,12,-7,Red,4.);
    };
    switch(What){
    case Cmd::Sketch:case Cmd::Edit:
        Poly({Pt(-15,8),Pt(-15,-11),Pt(4,-11),Pt(4,8)},Pale,Blue,true,1.4);
        Stroke(-11,2,-7,-5,Blue);Stroke(-7,-5,0,3,Blue);Pencil();break;
    case Cmd::Box:
        Poly({Pt(-13,-9),Pt(13,-9),Pt(13,9),Pt(-13,9)},Pale,Blue,true,1.8);
        Spot(-13,-9);Spot(13,9);Spot(-13,9);Spot(13,-9);break;
    case Cmd::Line:
        Stroke(-13,10,11,-12,Blue,2.1);Spot(-13,10);Spot(11,-12);break;
    case Cmd::Circle:
        Ring(Centre,12.5*Scale,Blue);Stroke(0,0,10,-8,Dark,1.);Spot(0,0);Spot(10,-8);break;
    case Cmd::Dimension:
        for(double X:{-12.,12.}){
            Stroke(X,-13,X,8,Dark,1.25);
            Stroke(X,-5,X*.55,-8,Blue,1.6);Stroke(X,-5,X*.55,-2,Blue,1.6);
        }
        Stroke(-12,-5,12,-5,Blue);Stroke(-12,10,12,10,Blue,2.2);Spot(-12,10);Spot(12,10);break;
    case Cmd::Snap:
        for(int I=-2;I<=2;I++){
            Stroke(I*6,-12,I*6,12,Sky,1.2);Stroke(-12,I*6,12,I*6,Sky,1.2);
        }
        Spot(0,0);Stroke(-8,0,8,0,Red);Stroke(0,-8,0,8,Red);break;
    case Cmd::Clear:case Cmd::Delete:
        Stroke(-11,-11,11,11,Red,3.5);Stroke(-11,11,11,-11,Red,3.5);break;
    case Cmd::Undo:case Cmd::Back:
        Poly({Pt(-14,-3),Pt(-3,-13),Pt(-3,-7),Pt(6,-7),Pt(13,-2),Pt(13,8),Pt(7,13),Pt(1,13),Pt(7,6),Pt(7,1),Pt(3,-1),Pt(-3,-1),Pt(-3,5)},Sky,Blue,true,1.35);break;
    case Cmd::Wide:
        Border({Centre.X-15*Scale,Centre.Y-11*Scale,30*Scale,22*Scale},Dark,1.6);
        Stroke(-13,-6,13,-6,Blue);Stroke(-5,-5,-5,10,Blue);for(int I=0;I<3;I++) Stroke(-12,I*5-3,-8,I*5-3,Blue);break;
    case Cmd::Fit:
        Ring(Pt(-2,-3),9*Scale,Blue);Stroke(4,4,13,13,Dark,3.5);
        for(double I:{-1.,1.}) for(double J:{-1.,1.}){
            Stroke(14*I,13*J,8*I,13*J,Dark,1.3);Stroke(14*I,13*J,14*I,8*J,Dark,1.3);
        }
        break;
    case Cmd::Cut:case Cmd::Section:Solid(true);break;
    case Cmd::Boss:case Cmd::Iso:case Cmd::View:case Cmd::Shading:Solid(false);
        if(What==Cmd::View || What==Cmd::Iso) Stroke(-1,0,-1,-15,Blue,2.);
        if(What==Cmd::Shading){Ring(Pt(5,4),10*Scale,Blue);Spot(5,4);}
        break;
    case Cmd::Normal:
        Poly({Pt(-15,5),Pt(0,-2),Pt(15,5),Pt(-1,13)},Sky,Blue,true,1.2);
        Stroke(0,6,0,-14,Red,2.4);Stroke(0,-14,4,-8,Red);Stroke(0,-14,-4,-8,Red);break;
    case Cmd::Material:case Cmd::Extract:case Cmd::Finish:case Cmd::Again:
        Poly({Pt(-15,1),Pt(6,-10),Pt(15,-4),Pt(-6,8)},Gold,Dark,true,1.4);
        Poly({Pt(-6,8),Pt(15,-4),Pt(15,2),Pt(-6,14)},Sky,Dark,true,1.3);
        Poly({Pt(-15,1),Pt(-6,8),Pt(-6,14),Pt(-15,7)},Pale,Dark,true,1.3);
        if(What==Cmd::Finish || What==Cmd::Again){Stroke(-4,-4,0,1,Green,3.);Stroke(0,1,12,-14,Green,3.);}
        if(What==Cmd::Again){Stroke(-12,-8,-4,-8,Blue);Stroke(-8,-12,-8,-4,Blue);}
        break;
    case Cmd::Turn:
        Ring(Centre,11*Scale,Blue);Stroke(-10,-6,-1,-5,Blue,3.);Stroke(-10,-6,-9,-15,Blue,3.);break;
    default:
        Ring(Centre,9*Scale,Blue);Stroke(-14,0,14,0,Red);Stroke(0,-14,0,14,Green);Spot(0,0);
    }
}
void FOriginPanel::Ribbon(const Draft& D){
    const auto Header=RGB(0x303e4d),Light=RGB(0xfcfdff);
    Fill({0,0,1440,36},Header);
    Poly({{13,18},{26,6},{39,18},{26,30}},RGB(0xeb693b),RGB(0xff985a),true,1.);
    Line({18,18},{26,12},Light,2.);Line({26,12},{34,18},Light,2.);
    Line({26,13},{26,25},Light,2.);
    Print(TEXT("起源"),49,18,21,Light);
    Line({111,8},{111,28},Soft);Print(TEXT("木工设计"),130,18,16,Light);
    FString Document=D.Layout()?TEXT("毛坯定位"):D.Sketching()?FString::Printf(TEXT("草图%d"),D.Active>=0?D.Active+1:D.Cutting()?int(D.Plan.Cuts.size())+2:1):
        D.Previewing()?(D.Cutting()?TEXT("切除-拉伸"):TEXT("凸台-拉伸")):D.Page==Mode::Tools?TEXT("工具与制作"):D.Page==Mode::Templates?TEXT("我的模板"):TEXT("零件设计");
    Print(Document+TEXT("   —   木件1"),708,18,17,Light,.5);
    auto HeaderItem=[&](Area A,FString Text){
        if(A.Has(Mouse)) Fill(A,RGB(0x52697d));
        Line({A.X,9},{A.X,27},RGB(0x596d81));
        Print(Text,A.Mid().X,18,16,Light,.5);
    };
    HeaderItem(MenuButton,TEXT("游戏菜单"));
    HeaderItem(LibraryButton,TEXT("我的模板"));HeaderItem(ToolsButton,TEXT("工具与制作"));HeaderItem(Joinery::Exit,TEXT("关闭 Esc"));
    if(D.Page==Mode::Templates || D.Page==Mode::Tools) return;
    Fill({0,36,1440,73},RGB(0xf6f7f9));Fill({0,109,1440,31},RGB(0xe5e9ee));
    Line({0,109},{1440,109},Edge);Line({0,139},{1440,139},Edge);
    auto List=Commands(D.ActiveTab());
    for(int I=0;I<List.Num();I++){
        const int Slot=D.CommandSlot(I);
        if(Slot<0) continue;
        Area A=Command(Slot);
        const auto& Item=List[I];const auto Id=Item.Id;
        bool Active=D.Enabled(Id);
        int DrawingTool=D.Sketching()?D.ToolIndex:D.ArmedTool;
        bool On=(Id==Cmd::Dimension && D.Dimensioning) || (Id==Cmd::Box && DrawingTool==BoxTool && !D.Dimensioning) ||
            (Id==Cmd::Line && DrawingTool==LineTool && !D.Dimensioning) || (Id==Cmd::Circle && DrawingTool==DiskTool && !D.Dimensioning) ||
            (Id==Cmd::Cut && (D.CutArmed || D.Cutting())) || (Id==Cmd::Boss && D.Previewing() && !D.Cutting()) ||
            (Id==Cmd::Shading && D.WoodFinish) || (D.Layout() && I==int(D.View)) || (Id==Cmd::Wide && D.Expanded);
        if(Active && (On || A.Has(Mouse))){Fill(A,On?Selected:Hover);Border(A,RGB(0x93bce2));}
        if(Slot==2 || Slot==5 || Slot==8 || Slot==10) Line({A.X-1,46},{A.X-1,99},Edge);
        Mark(Id,{A.Mid().X,59},Active);
        FString Label=Item.Name;
        if(Id==Cmd::Snap && D.Sketching()) Label=FString::Printf(TEXT("捕捉 %d mm"),D.Snap);
        if(Id==Cmd::Sketch && D.Sketching()) Label=TEXT("退出草图");
        if(Id==Cmd::Delete && !D.Feature) Label=D.Confirm==-2?TEXT("确认删除"):TEXT("删除零件");
        Print(Label,A.Mid().X,91,16,Active?White:RGB(0x85919b),.5,A.W-4);
    }
    for(int I=0;I<3;I++){
        Area A=Tab(I);bool Active=I==D.ActiveTab();
        if(Active || A.Has(Mouse)){
            Fill(A,Active?Ink:Hover);
            Line({A.X,109},{A.X+A.W,109},Active?Mint:Edge,Active?2.5:1.);
        }
        Line({A.X+A.W,110},{A.X+A.W,138},Edge);
        Print(I==0?TEXT("特征"):I==1?TEXT("草图"):TEXT("取料"),A.Mid().X,124,17,Active?Mint:White,.5);
    }
    Print(D.Page==Mode::Start?TEXT("选择草图基准面"):D.Sketching()?TEXT("编辑草图"):D.Layout()?TEXT("在毛坯上定位"):D.Previewing()?TEXT("特征预览"):TEXT("编辑零件"),
        295,124,15,Soft);
    Print(FString::Printf(TEXT("当前工具   %s"),GradeName(D.Grade)),1416,124,15,Soft,1.);
}
void FOriginPanel::ConfirmCorner(){
    for(auto A:{Check,Reject}){
        Fill(A,A.Has(Mouse)?Selected:Ink);Border(A,Edge);
    }
    P Q=Check.Mid();
    Line(Q+P(-11,0),Q+P(-4,8),RGB(0x168045),4.);
    Line(Q+P(-4,8),Q+P(12,-10),RGB(0x168045),4.);
    Mark(Cmd::Delete,Reject.Mid(),true,.86);
}
void FOriginPanel::DrawingAxes(P At,const Draft& D,bool Flat){
    const TCHAR* Labels[]={TEXT("X"),TEXT("Y"),TEXT("Z")};
    for(int I=0;I<3;I++){
        FVector V=FVector::ZeroVector;V[I]=1.;
        P Dir=Flat?(I==0?P(1,0):I==1?P(0,1):P::ZeroVector):P(V|D.Right,-(V|D.Up));
        if(Dir.SizeSquared()<.03) continue;
        Color Tint=I==0?RGB(0xd54036):I==1?RGB(0x268845):RGB(0x1463bc);
        P End=At+Dir*35.;
        Line(At,End,Tint,2.4);
        P Axis=Dir.GetSafeNormal(),Across(-Axis.Y,Axis.X);
        Poly({End,End-Axis*7+Across*3,End-Axis*7-Across*3},Tint,Tint,true,1.);
        P L=End+Axis*12.;
        Print(Labels[I],L.X,L.Y,14,Tint,.5);
    }
    Ring(At,3,Soft);
}
void FOriginPanel::Direction(const Draft& D){
    const TCHAR* Names[]={TEXT("整屏"),TEXT("定向"),TEXT("等轴测"),TEXT("正视于"),D.WoodFinish?TEXT("边线"):TEXT("木纹")};
    for(int I=0;I<(D.Page==Mode::Solid?5:3);I++){
        auto A=CameraButton(I);
        bool Active=I!=3 || D.FaceSelection>=0;
        Fill(A,A.Has(Mouse) && Active?Selected:Ink);Border(A,Edge);
        Mark(I==0?Cmd::Fit:I==1?Cmd::View:I==2?Cmd::Iso:I==3?Cmd::Normal:Cmd::Material,{A.X+15,A.Y+16},Active,.55);
        Print(Names[I],A.X+49,A.Y+16,14,Active?White:Edge,.5,46.);
    }
    if(D.ViewMenu){
        Area Frame{684,206,332,379};
        Fill({691,213,332,379},Color(.05,.07,.10,.22));Fill(Frame,Ink);Border(Frame,Soft);
        Print(TEXT("视图定向"),703,231,20,White);Print(TEXT("空格"),994,231,15,Soft,1.);
        for(int I=0;I<8;I++){
            auto A=ViewItem(I);
            bool Active=I!=7 || D.FaceSelection>=0;
            Fill(A,A.Has(Mouse) && Active?Selected:Panel);Border(A,Edge);
            Mark(I==7?Cmd::Normal:I==6?Cmd::Iso:Cmd::View,{A.X+28,A.Mid().Y},Active,.78);
            Print(StandardName(I),A.X+57,A.Y+23,17,Active?White:Soft);
            Print(FString::Printf(TEXT("Ctrl + %d"),I+1),A.X+57,A.Y+48,14,Soft);
        }
    }
}

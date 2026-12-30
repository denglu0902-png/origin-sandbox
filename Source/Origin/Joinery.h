// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "CoreMinimal.h"
#include "Furniture.h"

namespace Joinery {
using namespace Grove;
enum Tool {BoxTool,LineTool,DiskTool};
enum class Mode {Start,Outline,Solid,Carve,Layout,Tools,Templates,Preview};
enum class Scene {Position,Section,Extract};
enum class Plane {Automatic,UpFace,Middle,DownFace,Manual};
struct Area {
    double X,Y,W,H;
    bool Has(FVector2D P)const{return P.X>=X && P.X<X+W && P.Y>=Y && P.Y<Y+H;}
    FVector2D Mid()const{return {X+.5*W,Y+.5*H};}
};
// The assembly camera keeps its own aspect ratio. The part viewport, the
// sketch pad, picking and the command bar all use this shared layout.
inline constexpr Area AssemblyViewport{20,87,1072,668};
inline constexpr Area Orbit{272,140,1168,640},Pad=Orbit,Wide{0,140,1440,640};
inline constexpr Area MenuButton{910,2,136,32};
inline constexpr Area Exit{1336,2,98,32},LibraryButton{1050,2,130,32},ToolsButton{1185,2,145,32};
inline constexpr Area Main{13,714,245,47},Cancel{13,664,245,39},FitShape{13,566,245,39};
inline constexpr Area Back{50,706,175,48},Store{859,700,251,52},Load{1129,700,251,52};
inline constexpr Area Check{1331,154,42,40},Reject{1380,154,42,40},Through{13,429,245,36};
inline constexpr Area FastBoard{13,556,245,48},Precise{139,179,119,31};
inline constexpr Area BoardValue(int I){return {13.+83.*I,494.,79,45};}
inline constexpr Area StockPrev{13,211,35,34},StockNext{224,211,35,34},CentreBlank{13,396,119,38},Turn{139,396,119,38};
inline constexpr Area Upper{13,462,119,38},Middle{139,462,119,38},Lower{13,507,119,38},AutoFace{139,507,119,38};
inline constexpr Area Process{13,707,99,51},KeepCutting{119,707,139,51},ReturnSolid{13,658,245,39};
inline constexpr Area EndView{454,237,440,440},CrossToggle{1246,715,171,40};
inline constexpr Area KnifeButton{459,565,245,54},MillButton{1041,565,265,54};
inline constexpr Area Command(int I){return {10.+I*87.,39,85,68};}
inline constexpr Area Tab(int I){return {6.+I*89.,109,87,31};}
inline constexpr Area CameraButton(int I){return {674.+I*76.,151,76.,33.};}
inline constexpr Area EditFeature=Command(2),Remove=Command(3),Undo=Command(7),Clear=Command(6),Step=Command(5),Full=Command(8),Reset=Command(9),ResetView=CameraButton(0);
inline constexpr Area PlaneButton(int I){return {7.,260.+I*32.,257.,32};}
inline constexpr Area FeatureNode(int I){return {6.,393.+I*30.,259.,30.};}
inline constexpr Area FaceButton(int I){return {13.+(I%3)*83.,567.+(I/3)*40.,79,35};}
inline constexpr Area ToolButton(int I){return Command(I==0?3:I==1?2:4);}
inline constexpr Area SlotButton(int I){return {55.+I*448.,206,429,449};}
inline constexpr Area Field(int I){return I==2?Area{48,382,210,40}:Area{13.+(I%3)*126.,I<2?294.:508.,119,39};}
inline constexpr Area Coord(int I){return {13.+83.*I,334,79,42};}
inline constexpr Area ViewChoice(int I){return Command(I);}
inline constexpr Area ViewItem(int I){return {701.+(I%2)*154.,260.+(I/2)*78.,144,69};}
inline constexpr Area TreePrev{198,359,30,29},TreeNext{231,359,30,29};
inline constexpr Area FaceSketch{1039,203,149,39},FaceNormal{1191,203,119,39};
inline constexpr Area DimBox{727,354,274,121};
inline constexpr Area DimOK{911,414,36,38},DimBack{951,414,36,38};
inline const TCHAR* StandardName(int I){
    const TCHAR* Names[]={TEXT("前视"),TEXT("后视"),TEXT("左视"),TEXT("右视"),TEXT("上视"),TEXT("下视"),TEXT("等轴测"),TEXT("正视于")};
    return Names[I];
}
inline const TCHAR* Datum(int I){
    return I==0?TEXT("上视基准面"):I==1?TEXT("前视基准面"):TEXT("右视基准面");
}
inline const TCHAR* GradeName(WoodTool Level){
    switch(Level){
        case WoodTool::Axe:return TEXT("石斧");
        case WoodTool::Knife:return TEXT("石刻刀");
        case WoodTool::Mill:return TEXT("手摇机床");
        default:return TEXT("无工具");
    }
}
inline const TCHAR* ViewName(int Basis){
    return Basis==0?TEXT("俯视 · XY"):Basis==1?TEXT("正视 · XZ"):TEXT("右视 · YZ");
}
inline const TCHAR* FaceName(int Basis,int Side){
    if(Side>=6) return TEXT("轮廓侧面");
    static const TCHAR* Names[]={TEXT("上面"),TEXT("底面"),TEXT("前面"),TEXT("后面"),TEXT("左面"),TEXT("右面")};
    constexpr int Map[3][6]={{0,1,2,3,4,5},{2,3,0,1,5,4},{5,4,0,1,3,2}};
    return Names[Map[Basis][Side]];
}
inline const FVector2D PlaneOrigin(849,476),DX(220,87),DY(-179,97),DZ(0,-154);
inline FVector2D DatumU(int I){return I==2?DY:DX;}
inline FVector2D DatumV(int I){return I==0?DY:DZ;}
inline Area PlaneName(int I){return I==0?Area{1098,576,148,35}:I==1?Area{543,219,148,35}:Area{1020,213,148,35};}
enum class Cmd {Sketch,Dimension,Line,Box,Circle,Snap,Clear,Undo,Wide,Fit,Boss,Cut,Edit,Delete,
    View,Shading,Material,Normal,Iso,Position,Section,Extract,Turn,Centre,Auto,Finish,Again,Back,Library,Tools};
struct ToolItem {Cmd Id;const TCHAR* Name;};
inline TArrayView<const ToolItem> Commands(int I){
    static constexpr ToolItem SketchTools[]={
        {Cmd::Sketch,TEXT("草图绘制")},{Cmd::Dimension,TEXT("智能尺寸")},{Cmd::Line,TEXT("直线")},{Cmd::Box,TEXT("矩形")},{Cmd::Circle,TEXT("圆")},
        {Cmd::Snap,TEXT("网格捕捉")},{Cmd::Clear,TEXT("清空草图")},{Cmd::Undo,TEXT("撤销")},{Cmd::Wide,TEXT("设计树")},
        {Cmd::Fit,TEXT("整屏显示")},{Cmd::Boss,TEXT("拉伸凸台")},{Cmd::Cut,TEXT("拉伸切除")}};
    static constexpr ToolItem Features[]={
        {Cmd::Boss,TEXT("拉伸凸台")},{Cmd::Cut,TEXT("拉伸切除")},{Cmd::Edit,TEXT("编辑特征")},{Cmd::Delete,TEXT("删除特征")},
        {Cmd::Undo,TEXT("撤销")},{Cmd::View,TEXT("视图定向")},{Cmd::Normal,TEXT("正视于")},{Cmd::Iso,TEXT("等轴测")},
        {Cmd::Shading,TEXT("显示样式")},{Cmd::Fit,TEXT("整屏显示")},{Cmd::Material,TEXT("选择木料")}};
    static constexpr ToolItem Materials[]={
        {Cmd::Position,TEXT("空间定位")},{Cmd::Section,TEXT("端面剖视")},{Cmd::Extract,TEXT("取料预览")},{Cmd::Fit,TEXT("整屏显示")}};
    if(I==1) return MakeArrayView(SketchTools);
    if(I==2) return MakeArrayView(Materials);
    return MakeArrayView(Features);
}
struct Blank{
    Item Kind;
    int Hand; // 0 left, 1 right, -1 inventory
    WoodObject Wood;
};
struct Draft {
    int BoardSize[3]={300,100,30};
    bool Detailed=false;
    bool Open=false,CanCut=false,FromPart=false,MeshOK=false,Expanded=false;
    Mode Page=Mode::Start,Previous=Mode::Start;
    Scene View=Scene::Position;
    bool Orbiting=false,Drawing=false,Panning=false,SectionDrag=false,Cutaway=true;
    int DragAxis=-1,Corner=-1,Active=-1,ToolIndex=0,Snap=5,Slot=0,Editing=-1,Confirm=-1;
    int Side=0,Basis=0,Pull=30,StockIndex=0,Feature=0;
    FString Buffer,Notice;
    double NoticeTime=0,Rotation=231,Elevation=31,Zoom=1.,GridScale=1.;
    double DragLength=0.,RockDistance=0.;
    FVector2D Pointer{475,365},Origin{85,195},PressedAt{};
    FVector StartOffset=FVector::ZeroVector;
    StockSize Size;
    WoodObject Stock;
    std::vector<Blank> Sources;
    WoodTool Grade=WoodTool::None;
    Plane Chosen=Plane::Automatic,DragPlane=Plane::Automatic;
    double SectionScale()const{return EndView.W/FMath::Max(1,FMath::Max(Size.Width,Size.Depth));}
    Area SectionBounds()const{
        const double W=Size.Width*SectionScale(),H=Size.Depth*SectionScale();
        return {EndView.Mid().X-W*.5,EndView.Mid().Y-H*.5,W,H};
    }
    void MoveSection(FVector2D M);
    int Level=0,TabIndex=-1,FaceSelection=-1,FirstFeature=0,ArmedTool=-1,Hovered=-1;
    int DragDepth=0,PreviousFeature=0,LastDepth=8;
    bool ViewMenu=false,WoodFinish=false,MiddleOrbit=false,ModelPan=false,Dimensioning=false;
    bool DimDialog=false,Pulling=false,CutArmed=false;
    FVector2D ViewShift{0.,0.};
    Mode SourcePage=Mode::Outline;
    WoodPlan Before;
    bool Previewing()const{return Page==Mode::Preview;}
    bool Cutting()const{return Page==Mode::Carve || (Previewing() && SourcePage==Mode::Carve);}
    int ActiveTab()const{return TabIndex>=0?TabIndex:Layout()?2:(Sketching() || Page==Mode::Start)?1:0;}
    bool Enabled(Cmd Id)const;
    // Drawing and hit testing must agree when an unavailable command disappears.
    int CommandSlot(int Index)const{
        const auto List=Commands(ActiveTab());
        if(!List.IsValidIndex(Index) || !Enabled(List[Index].Id)) return -1;
        int VisibleIndex=0;
        for(int I=0;I<Index;++I) if(Enabled(List[I].Id)) ++VisibleIndex;
        return VisibleIndex;
    }
    void Orient(int I);
    int DatumHit(FVector2D M)const;
    Area Dimension(int Axis,const Shape& F)const;
    FVector2D DepthBase()const;
    FVector2D DepthDir()const;
    FVector2D DepthGrip()const;
    Area DepthLabel()const{
        auto Axis=DepthDir();
        auto At=DepthGrip()+FVector2D(-Axis.Y,Axis.X)*68.;
        return {FMath::Clamp(At.X,335.,1367.)-46.,FMath::Clamp(At.Y,215.,748.)-15.,92,30};
    }
    bool PreviewFeature(int Amount);
    void AcceptFeature();
    void ReturnToSketch();
    void Reveal(){FirstFeature=FMath::Clamp(Feature-4,0,FMath::Max(0,int(Plan.Cuts.size())-4));}
    WoodPlan Plan,DrawingPlan,Saved[3];
    Shape Pending;
    std::vector<Dot2> Nodes;
    std::vector<WoodPlan> History;
    std::vector<Shape> UndoShapes;
    Dot2 Start{},Tip{};
    bool Sketching()const{return Page==Mode::Outline || Page==Mode::Carve;}
    bool Layout()const{return Page==Mode::Layout;}
    bool Placement()const{return Layout() && View==Scene::Position;}
    bool Accessible()const{return Grade>=Plan.Required();}
    void Tell(FString S){Notice=MoveTemp(S);NoticeTime=3.5;}
    void ResetInput(){
        Orbiting=Drawing=Panning=SectionDrag=false;
        ViewMenu=MiddleOrbit=ModelPan=DimDialog=Pulling=Dimensioning=CutArmed=false;
        TabIndex=FaceSelection=ArmedTool=Hovered=-1;
        DragAxis=Corner=Editing=Confirm=-1;NoticeTime=0;Expanded=false;
    }
    int Top()const;
    bool Room()const{return CanCut && Plan.Valid(Size) && Stock.Available(Plan.Base,Top())>=Plan.Thickness;}
    void PickLevel(int Offset){
        Chosen=Plane::Manual;
        Level=FMath::Clamp(Offset,0,FMath::Max(0,Size.Depth-Plan.Thickness));
    }
    void PreviewAngle(){
        ViewShift=FVector2D::ZeroVector;
        bool Cut=Layout() && View==Scene::Extract && Cutaway;
        Rotation=Cut?211:Layout()?222:Basis==2?-28:236;Elevation=Cut?15:Placement()?27:31;Zoom=Cut?1.1:1.;
    }
    void SetBlank(int Index);
    void PlaceAt(int X,int Y);
    void StartSketch(int Which,int Face=-1,int Edit=-1);
    void FitGrid();
    Area Grid()const{return Expanded?Wide:Pad;}
    Dot2 Limits()const{return Page==Mode::Carve?Plan.FaceSize(Side):Dot2{2000,2000};}
    FVector2D Local(Dot2 P)const{return Origin+FVector2D(P.X,P.Y)*GridScale;}
    Dot2 SnapTo(FVector2D P)const{
        auto Axis=[&](double U,int Limit){return FMath::Clamp(int(FMath::RoundToInt(U/(GridScale*Snap)))*Snap,0,Limit);};
        Dot2 Limit=Limits();
        return {Axis(P.X-Origin.X,Limit.X),Axis(P.Y-Origin.Y,Limit.Y)};
    }
    int Value(int I)const{
        if(Layout()) return I==0?Plan.Base.X:I==1?Plan.Base.Y:Top();
        return I==0?Pending.W:I==1?Pending.H:I==2?Pull:I==3?Pending.X:Pending.Y;
    }
    Shape RubberBand()const;
    bool ApplyNumber();
    void AddShape(const Shape& S);
    void ClosePath();
    void UndoStep();
    void Library(bool Write);
    void ReadSlots();
    // Camera-relative points from the same frame used by the scene capture.
    FVector Eye{},Forward{},Right{},Up{};
    double Unit=1.;
    TArray<FVector> Triangles;
    TArray<int8> Sides,CutIDs;
    bool Orthogonal()const{return !Layout() && (!WoodFinish || Previewing());}
    double RefreshIn=0;
    FVector2D Project(FVector P)const;
    int PickFace(FVector2D Screen)const;
    double PixelUnit=1.;
    FVector Relative(double X,double Y,double Z)const{
        return FVector(X-Size.Length*.5,Y-Size.Width*.5,Size.Depth*.5-Z)*Unit;
    }
    FVector Anchor()const{return Relative(Plan.Base.X+Plan.Base.W*.5,Plan.Base.Y+Plan.Base.H*.5,Top()+Plan.Thickness*.5);}
    FVector2D Handle(int Axis)const;
};
}

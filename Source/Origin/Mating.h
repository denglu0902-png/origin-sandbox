// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "Joinery.h"
#include "GroveGeometry.h"

namespace WoodSurface {
bool Make(GroveArt::Geo& G,const Grove::WoodPlan& P,double Units,FVector Offset);
FVector CutPoint(const Grove::WoodPlan& P,int Side,double U,double Vt,double D);
}

namespace Mating {
using Joinery::Area;
using Grove::FormKey;
using Grove::WoodPlan;
using V=FVector;
using P2=FVector2D;
enum class Step {Ready,Moving,Fixed,Adjust};
inline constexpr Area LoadButton{702,20,174,43},ReturnBag{1234,20,186,43},UndoButton{888,20,153,43},ResetButton{1051,20,170,43},
    Confirm{1126,676,272,56},Secondary{1126,615,272,46},Aux{1126,558,272,43},
    TurnX{1126,490,131,43},TurnY{1267,490,131,43},Flip{1126,453,130,43},Quarter{1266,453,132,43},
    Center{1126,506,272,39},FitView{934,103,139,37},TopView{824,103,102,37},FrontView{714,103,102,37},
    EndView{604,103,102,37},PageLeft{1301,205,42,32},PageRight{1356,205,42,32};
inline constexpr Area FineButton{1290,100,108,43};
inline constexpr Area StepLabel{35,103,365,37},StatusBar{35,697,1041,43};
inline constexpr Area Decrease{35,148,63,36},Increase{105,148,63,36},Unload{176,148,95,36};
inline Area Value(int I){return {1218.,253.+I*49.,86.,39.};}
inline Area Minus(int I){return {1176.,253.+I*49.,36.,39.};}
inline Area Plus(int I){return {1310.,253.+I*49.,36.,39.};}
inline Area Sign(int I){return {1352.,253.+I*49.,46.,39.};}
inline Area Row(int I){return {1126.,248.+I*45.,272.,40.};}

struct Plane {
    V O=V::ZeroVector,N=V::UpVector,U=V::ForwardVector;
    double Width=0,Height=0;
    TArray<int> Tri;
    // The far plane of a through slot has no triangles. Only the opening
    // handles picking, and only while the socket option is active.
    int Cut=-1;
    double Depth=0.;
    TArray<V> Rim;
    V Across()const{return N^U;}
};
struct ShapeData {
    GroveArt::Geo Mesh;
    WoodPlan Plan;
    FormKey Key;
    TArray<Plane> Faces;
    double Volume=0;
    V Centroid=V::ZeroVector;
    bool Build(const Grove::Pile& Source);
};
struct Selection {
    int Piece=-1,Face=-1;
    bool Valid()const{return Piece>=0 && Face>=0;}
};
struct Joint {
    Selection Fixed;
    int Moving=-1;
    int Offset[4]={}; // along U, across, normal separation (mm), twist (degrees)
    bool Flip=false;
};
struct Member {
    TSharedPtr<const ShapeData> Data;
    Joint Mate;
    FQuat Rotation=FQuat::Identity;
    V Position=V::ZeroVector;
    V Point(V P)const{return Position+Rotation.RotateVector(P);}
    V Dir(V D)const{return Rotation.RotateVector(D);}
};
// All structural calculations use part-local millimetres and kg. The
// boundary to the map (centimetres) is in StructureWorld.cpp.
inline constexpr double Gravity=980.665;
struct Patch {
    double Area=0.;
    V Center=V::ZeroVector;
    double Span=0.;
};
struct Surface {
    int Piece=-1;
    P2 Corner[3];
};
struct Bearing {
    P2 Point{};
    double Area=0.;
    int Piece=-1,Base=-1,Foot=-1;
};
struct Weight {
    int Piece=-1;
    double Kg=0.;
    V Point{};
};
enum class Risk {Safe,Detached,Tipping,Joint,Column,Bending,Bearing};
struct Check {
    Risk Fault=Risk::Safe;
    int Weak=-1;
    double Mass=0.,Ratio=0.,Edge=0.,Fracture=.5;
    V Center{};
    P2 Pivot{},Outward{};
    bool Safe()const{return Fault==Risk::Safe;}
    FString Label()const;
    FString Utilization()const;
};
struct Build {
    TArray<Member> Parts;
    FBox Bounds{ForceInit};
    V GravityCentre=V::ZeroVector;
    double Kg=0.;
    bool Stable=false;
    TArray<P2> Support;
    TArray<Surface> Bottom,Top;
    TArray<Patch> Joints;
    TArray<Bearing> Floor;
    void GroundHull();
    TArray<int> Hull;
    Check EmptyLoad;
    V Datum()const{V O=Bounds.GetCenter();O.Z=Bounds.Min.Z;return O;}
    void Bearings();
    Check Test(const TArray<Bearing>& Feet,const TArray<Weight>& Loads,TArray<double>* Reactions=nullptr)const;
    Check Press(Weight Extra)const;
    double Limit(Weight Extra)const;
    int Count(const FormKey& Key)const;
    bool Take(Grove::Inventory& Bag)const;
    void Measure(bool WithLoads=true);
    int WorkTop()const;
};
struct Flight {
    double Floor=0.,Speed=0.,Clock=0.,Angle=0.,Omega=0.,Radius2=0.,Height=0.,Lever=0.;
    double Impact=UE_DOUBLE_PI*.5;
    V Axis{},At{};
    bool Alone=false,Guided=false;
    double Pulse=0.,TearAge=0.;
    Check Failure;
    bool Moving=false;
    // Exact constant-acceleration flight to a static stop in centimetres.
    bool Fall(double& Z,double Seconds);
    bool Tip(double Seconds);
};
struct Installed {
    Build Model;
    V Site=V::ZeroVector;
    FQuat Axes=FQuat::Identity;
    bool Desk=false;
    Flight Motion;
    V ToMap(V P)const{return Site+Axes.RotateVector((P-Model.Datum())*.1);}
    V ToLocal(V P)const{return Axes.UnrotateVector(P-Site)*10.+Model.Datum();}
    double Roof()const{return Site.Z+Model.Bounds.GetSize().Z*.1;}
    double Intersect(V From,V Direction)const;
    int Tread(V P)const;
    bool Covers(V P,double Padding)const;
};
// Clip the bearing faces and keep both member IDs for transferring reactions.
bool Overlaps(const Installed& A,const Installed& B);
void Contact(const Installed& Upper,const Installed& Lower,int Id,TArray<Bearing>& Out);
enum class Drag {None,Plane,U,VAxis,Pan};
struct DragState {
    Drag Kind=Drag::None;
    bool Middle=false;
    P2 Cursor{};
    FIntPoint Origin{};
    V Eye{},Anchor{},PreviousPan{};
};
struct Studio:Build {
    DragState Grab;
    V Pan=V::ZeroVector;
    Step Page=Step::Ready;
    bool Open=false,Fine=false,Placing=false,Desk=false,UseSocket=true,ShowLoad=false;
    bool ClearPrompt=false,Clash=false;
    Weight Probe;
    Check Reading;
    double Capacity=0.;
    void TestPoint(int Piece,V Point,double Kg);
    P2 Pointer{535,430};
    int Editing=-1,Sheet=0,Revision=-1;
    TArray<Member> BeforeEdit;
    int Current()const{return Revision>=0?Revision:Parts.Num()-1;}
    void Revise(int Index);
    void CancelChange();
    void ConfirmChange();
    FString Buffer,Info;
    double Time=0.,Pitch=28.,Yaw=-58.,Zoom=1.,Heading=0.;
    V Eye=V::ZeroVector,ViewX=V::ForwardVector,ViewY=V::RightVector,ViewZ=V::UpVector;
    FBox Display{ForceInit};
    void Say(const FString& Text){Info=Text;Time=3.2;}
    bool Add(const Grove::Pile& RowData);
    void Back();
    void Pick(Selection Hit);
    void Solve();
    void Turn(V Axis);
    void ResetView();
    void Camera();
    bool Visible(int I)const;
    P2 Project(V Point)const;
    V RayFor(P2 Screen)const;
    Selection Trace(P2 Screen,V* Contact=nullptr)const;
    V Pivot()const;
    V Along(int Index)const;
    bool Handle(int Index,P2& Root,P2& Tip)const;
    int HitAxis(P2 Cursor)const;
    void BeginDrag(bool PanOnly=false,bool Middle=false);
    bool MoveDrag(P2 Cursor);
    void Draw(GroveArt::Geo& Out,bool Preview)const;
    bool CanPlace()const{return Page==Step::Ready && Parts.Num()>1;}
    bool Selecting()const{return Page==Step::Moving || Page==Step::Fixed;}
};
}

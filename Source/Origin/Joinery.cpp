// SPDX-License-Identifier: MPL-2.0
#include "Joinery.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace Joinery {
namespace {
using Json=TSharedPtr<FJsonObject>;
using JsonValue=TSharedPtr<FJsonValue>;
FString SlotPath(int Index){
    FString Dir=FPaths::ProjectSavedDir()/TEXT("WoodTemplates");
    if(FParse::Param(FCommandLine::Get(),TEXT("OriginStructureLab"))) Dir=FPaths::ProjectSavedDir()/TEXT("Practice/WoodTemplates");
#if !UE_BUILD_SHIPPING
    if(FParse::Param(FCommandLine::Get(),TEXT("OriginSmoke"))) Dir=FPaths::ProjectSavedDir()/TEXT("Tests/WoodTemplates");
#endif
    return Dir/FString::Printf(TEXT("Template%d.json"),Index+1);
}
Json Encode(const Shape& S){
    Json Obj=MakeShared<FJsonObject>();
    Obj->SetNumberField(TEXT("type"),int(S.Kind));
    Obj->SetNumberField(TEXT("face"),S.Side);
    Obj->SetNumberField(TEXT("x"),S.X);
    Obj->SetNumberField(TEXT("y"),S.Y);
    Obj->SetNumberField(TEXT("width"),S.W);
    Obj->SetNumberField(TEXT("height"),S.H);
    Obj->SetNumberField(TEXT("depth"),S.Depth);
    TArray<JsonValue> Points;
    for(Dot2 P:S.Path){
        Points.Add(MakeShared<FJsonValueNumber>(P.X));
        Points.Add(MakeShared<FJsonValueNumber>(P.Y));
    }
    Obj->SetArrayField(TEXT("points"),Points);
    return Obj;
}
bool Decode(const Json& Obj,Shape& S){
    const TArray<JsonValue>* Points=nullptr;
    int Kind=0;
    if(!Obj || !Obj->TryGetNumberField(TEXT("type"),Kind) || Kind<0 || Kind>2 ||
       !Obj->TryGetNumberField(TEXT("x"),S.X) || !Obj->TryGetNumberField(TEXT("y"),S.Y) ||
       !Obj->TryGetNumberField(TEXT("width"),S.W) || !Obj->TryGetNumberField(TEXT("height"),S.H) ||
       !Obj->TryGetNumberField(TEXT("depth"),S.Depth) || !Obj->TryGetArrayField(TEXT("points"),Points) ||
       Points->Num()>96 || Points->Num()%2) return false;
    if(Obj->HasField(TEXT("face")) && !Obj->TryGetNumberField(TEXT("face"),S.Side)) return false;
    S.Kind=Shape::Type(Kind);
    for(int I=0;I<Points->Num();I+=2){
        Dot2 P;
        if(!(*Points)[I]->TryGetNumber(P.X) || !(*Points)[I+1]->TryGetNumber(P.Y)) return false;
        S.Path.push_back(P);
    }
    return S.Valid();
}
bool ReadPlan(int Slot,WoodPlan& Out){
    FString File=SlotPath(Slot),Data;
    const int64 FileSize=IFileManager::Get().FileSize(*File);
    if(FileSize<1 || FileSize>65536 || !FFileHelper::LoadFileToString(Data,*File)) return false;
    Json Root;
    const Json* Base=nullptr;
    const TArray<JsonValue>* Cuts=nullptr;
    int Version=0;
    WoodPlan Result;
    if(!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Data),Root) || !Root ||
       !Root->TryGetNumberField(TEXT("version"),Version) || (Version!=1 && Version!=2) ||
       (Version==2 && !Root->TryGetNumberField(TEXT("basis"),Result.Basis)) ||
       !Root->TryGetNumberField(TEXT("thickness_mm"),Result.Thickness) ||
       !Root->TryGetObjectField(TEXT("base"),Base) || !Decode(*Base,Result.Base) ||
       !Root->TryGetArrayField(TEXT("cuts"),Cuts) || Cuts->Num()>12) return false;
    for(const auto& Entry:*Cuts){
        const Json* ItemObject=nullptr;
        Shape S;
        if(!Entry->TryGetObject(ItemObject) || !Decode(*ItemObject,S)) return false;
        Result.Cuts.push_back(std::move(S));
    }
    if(!Result.Valid({2000,2000,150})) return false;
    Out=std::move(Result);
    return true;
}
bool WritePlan(int Slot,const WoodPlan& Plan){
    Json Root=MakeShared<FJsonObject>();
    Root->SetNumberField(TEXT("version"),2);
    Root->SetNumberField(TEXT("basis"),Plan.Basis);
    Root->SetNumberField(TEXT("thickness_mm"),Plan.Thickness);
    Root->SetObjectField(TEXT("base"),Encode(Plan.Base));
    TArray<JsonValue> Cuts;
    for(const auto& Cut:Plan.Cuts) Cuts.Add(MakeShared<FJsonValueObject>(Encode(Cut)));
    Root->SetArrayField(TEXT("cuts"),Cuts);
    FString Data;
    const FString File=SlotPath(Slot),Pending=File+TEXT(".tmp");
    auto& Files=IFileManager::Get();
    return Files.MakeDirectory(*FPaths::GetPath(File),true) &&
        FJsonSerializer::Serialize(Root.ToSharedRef(),TJsonWriterFactory<>::Create(&Data)) &&
        FFileHelper::SaveStringToFile(Data,*Pending,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM) &&
        Files.Move(*File,*Pending,true);
}
}
void Draft::ReadSlots(){
    for(int I=0;I<3;I++) ReadPlan(I,Saved[I]);
}
void Draft::Library(bool Write){
    if(Write){
        if(Plan.Base.Empty() || !MeshOK){Tell(TEXT("请先完成拉伸，生成实体后再保存"));return;}
        if(Confirm!=Slot && IFileManager::Get().FileExists(*SlotPath(Slot))){
            Confirm=Slot;Tell(TEXT("此位置已有模板，再按一次保存将覆盖原图"));return;
        }
        Confirm=-1;
        WoodPlan Copy=Plan;Copy.Move(-Copy.Base.X,-Copy.Base.Y);
        if(!WritePlan(Slot,Copy)){Tell(TEXT("无法写入模板，原图仍在"));return;}
        Saved[Slot]=Copy;
        Tell(TEXT("模板已保存，取料坐标只保留在当前木料上"));
    }else{
        WoodPlan Copy;
        if(!ReadPlan(Slot,Copy)){Tell(TEXT("此位置没有可用的模板"));return;}
        Copy.Move(-Copy.Base.X,-Copy.Base.Y);
        Plan=MoveTemp(Copy);History.clear();Basis=Plan.Basis;
        Page=Mode::Solid;Feature=int(Plan.Cuts.size());ResetInput();PreviewAngle();Reveal();
    }
}
int Draft::Top()const{
    const int T=Plan.Thickness,Mid=(Size.Depth-T)/2;
    if(Chosen==Plane::Manual) return Level;
    if(Chosen==Plane::Middle) return FMath::Max(0,Mid);
    if(Chosen==Plane::UpFace || Chosen==Plane::DownFace){
        const bool Above=Chosen==Plane::UpFace;
        int Limit=Above?Mid:Mid+T;
        bool Found=false;
        for(const auto& C:Stock.Pockets){
            if(!WoodObject::Overlap(Plan.Base,C)) continue;
            int Edge=Above?C.Top:C.Top+C.Depth;
            if(!Found || (Above?Edge<Limit:Edge>Limit)) Limit=Edge;
            Found=true;
        }
        return FMath::Clamp(Above?Limit-T:Limit,0,FMath::Max(0,Size.Depth-T));
    }
    return FMath::Max(0,Stock.Suggest(Plan.Base,T));
}
void Draft::MoveSection(FVector2D M){
    // Work from the original grip, in the same Y/Z plane as the section.
    // Rounding the total distance keeps sub-millimetre motion across frames.
    const FVector2D MM=(M-PressedAt)/SectionScale();
    const int Y=int(StartOffset.Y)+FMath::RoundToInt(MM.X);
    const int Z=int(StartOffset.Z)+FMath::RoundToInt(MM.Y);
    if(Y==Plan.Base.Y && Z==Top()) return;
    PickLevel(Z); // A sideways move must not ask automatic placement for a new layer.
    PlaceAt(int(StartOffset.X),Y);
}
void Draft::PlaceAt(int X,int Y){
    auto& B=Plan.Base;
    Plan.Move(FMath::Clamp(X,0,FMath::Max(0,Size.Length-B.W))-B.X,
              FMath::Clamp(Y,0,FMath::Max(0,Size.Width-B.H))-B.Y);
}
void Draft::SetBlank(int Index){
    StockIndex=Index;
    CanCut=Index>=0 && Index<int(Sources.size());
    if(!CanCut) return;
    Stock=Sources[Index].Wood;Size=Stock.Size;
    Chosen=Plane::Automatic;
    PlaceAt((Size.Length-Plan.Base.W)/2,(Size.Width-Plan.Base.H)/2);
    ResetInput();PreviewAngle();
}
void Draft::FitGrid(){
    auto Box=Grid();
    double W=1080.,H=540.;
    if(Page==Mode::Carve){W=Plan.FaceSize(Side).X;H=Plan.FaceSize(Side).Y;}
    else if(!Pending.Empty()){
        W=FMath::Max(120.,1.14*(Pending.X+Pending.W));
        H=FMath::Max(90.,1.14*(Pending.Y+Pending.H));
    }
    GridScale=FMath::Min((Box.W-112.)/W,(Box.H-94.)/H);
    Origin=Box.Mid()+FVector2D(14,7)-FVector2D(W,H)*GridScale*.5;
}
void Draft::StartSketch(int Which,int Face,int Edit){
    const int SelectedTool=ArmedTool;
    Basis=Which;Active=Edit;Side=FMath::Max(Face,0);ToolIndex=0;
    Page=Face<0?Mode::Outline:Mode::Carve;
    ResetInput();Nodes.clear();UndoShapes.clear();Pending={};
    Pull=Face<0?30:FMath::Min(8,Plan.FaceDepth(Face)-1);
    if(Edit>=0){
        Pending=Edit==0?Plan.Base:Plan.Cuts[Edit-1];
        Pull=Edit==0?Plan.Thickness:Pending.Depth;
        Pending.Depth=Pending.Side=0;
        ToolIndex=Pending.Kind==Shape::Round?DiskTool:Pending.Kind==Shape::Polygon?LineTool:BoxTool;
    }
    if(Edit<0 && SelectedTool>=0) ToolIndex=SelectedTool;
    LastDepth=Face<0?30:FMath::Min(8,Plan.FaceDepth(Face)-1);
    Snap=Face>=0?1:5;
    FitGrid();
}
Shape Draft::RubberBand()const{
    int W=std::abs(Start.X-Tip.X),H=std::abs(Start.Y-Tip.Y);
    if(ToolIndex==DiskTool){
        int R=int(std::lround(std::hypot(Start.X-Tip.X,Start.Y-Tip.Y)/Snap))*Snap;
        auto Limit=Limits();
        R=std::min({R,Start.X,Start.Y,Limit.X-Start.X,Limit.Y-Start.Y});
        Shape C=Shape::Rect(Start.X-R,Start.Y-R,R*2,R*2);
        C.Kind=Shape::Round;
        return C;
    }
    return Shape::Rect(std::min(Start.X,Tip.X),std::min(Start.Y,Tip.Y),W,H);
}
void Draft::AddShape(const Shape& S){
    if(!S.Valid() || S.X+S.W>Limits().X || S.Y+S.H>Limits().Y){
        Tell(TEXT("轮廓需闭合且不交叉，检查边缘与最小尺寸"));return;
    }
    if(UndoShapes.size()>=48) UndoShapes.erase(UndoShapes.begin());
    UndoShapes.push_back(Pending);
    Pending=S;Nodes.clear();NoticeTime=0;
}
void Draft::ClosePath(){
    if(Nodes.size()<3){Tell(TEXT("至少标出三个顶点，再按回车闭合"));return;}
    AddShape(Shape::Outline(Nodes));
}
void Draft::UndoStep(){
    ResetInput();
    if(Sketching()){
        if(!Nodes.empty()) Nodes.pop_back();
        else if(!UndoShapes.empty()){Pending=UndoShapes.back(); UndoShapes.pop_back();}
        else Tell(TEXT("没有可撤销的线条"));
    }else if(!History.empty()){
        Plan=std::move(History.back());History.pop_back();
        Feature=int(Plan.Cuts.size());Basis=Plan.Basis;Reveal();
        if(Plan.Base.Empty()) StartSketch(Basis);
    }else Tell(TEXT("没有可撤销的操作"));
}
bool Draft::ApplyNumber(){
    if(Editing<0) return true;
    const int I=Editing;
    Editing=-1;
    if(Buffer.IsEmpty()) return true;
    int N=FCString::Atoi(*Buffer);
    if(Layout()){
        const int Limit=I==0?Size.Length-Plan.Base.W:I==1?Size.Width-Plan.Base.H:Size.Depth-Plan.Thickness;
        if(N>Limit){Tell(TEXT("这个坐标会超出木料范围"));return false;}
        if(I==2) PickLevel(N);
        else PlaceAt(I==0?N:Plan.Base.X,I==1?N:Plan.Base.Y);
        return true;
    }
    if(I==2){
        const bool Base=Page==Mode::Outline || (Previewing() && SourcePage==Mode::Outline);
        int MaxDepth=Base?WoodPlan::MaxThickness:Plan.FaceDepth(Side)-1;
        if(N<(Base?2:0) || N>MaxDepth){
            Tell(Base?FString::Printf(TEXT("拉伸长度可设为 2 至 %d 毫米"),MaxDepth):FString::Printf(TEXT("深度可设为 0 至 %d 毫米，0 为贯穿"),MaxDepth));return false;
        }
        if(Previewing()) return PreviewFeature(N);
        Pull=N;if(!Base && N) LastDepth=N;return true;
    }
    if(Pending.Empty()){Tell(TEXT("先在画布上画出一个外形"));return false;}
    Shape S=Pending;
    if(I<2){
        if(N<4 || N>2000){Tell(TEXT("尺寸应为 4 至 2000 毫米"));return false;}
        S.Resize(I==0 || S.Kind==Shape::Round?N:S.W,I==1 || S.Kind==Shape::Round?N:S.H);
        S.Move(std::min(0,Limits().X-S.X-S.W),std::min(0,Limits().Y-S.Y-S.H));
    }else S.Move(I==3?N-S.X:0,I==4?N-S.Y:0);
    if(S.X<0 || S.Y<0 || S.X+S.W>Limits().X || S.Y+S.H>Limits().Y || !S.Valid()){
        Tell(TEXT("输入后轮廓超出画布或形状无效"));return false;
    }
    AddShape(S);return true;
}
bool Draft::PreviewFeature(int Amount){
    if(Pending.Empty() || !Nodes.empty()){Tell(TEXT("请先绘制并闭合草图"));return false;}
    const bool First=!Previewing();
    const bool Base=First?Page==Mode::Outline:SourcePage==Mode::Outline;
    WoodPlan NewPlan=First?Plan:Before;
    int Index=Active;
    if(Base){
        NewPlan.Base=Pending;NewPlan.Thickness=Amount;NewPlan.Basis=Basis;
        NewPlan.Base.Move(-Pending.X,-Pending.Y);
        Index=0;
    }else{
        Shape Recess=Pending;Recess.Depth=Amount;Recess.Side=Side;
        if(Active>0) NewPlan.Cuts[Active-1]=Recess;
        else {NewPlan.Cuts.push_back(Recess);Index=int(NewPlan.Cuts.size());}
    }
    if(!NewPlan.Valid({2000,2000,150})){
        Tell(NewPlan.Cuts.size()>12?TEXT("当前最多保留 12 个切削特征"):TEXT("轮廓或切深无效，请检查边缘、已有切口和拉伸长度"));return false;
    }
    if(First){
        Before=Plan;PreviousFeature=Feature;SourcePage=Page;
        Page=Mode::Preview;ResetInput();PreviewAngle();
    }
    Plan=std::move(NewPlan);Feature=Index;Pull=Amount;
    if(!Base && Amount) LastDepth=Amount;
    NoticeTime=0;
    return true;
}
void Draft::AcceptFeature(){
    if(!Previewing() || !MeshOK) return;
    if(History.size()>=40) History.erase(History.begin());
    History.push_back(std::move(Before));Page=Mode::Solid;ResetInput();Reveal();
}
void Draft::ReturnToSketch(){
    if(!Previewing()) return;
    Plan=std::move(Before);Page=SourcePage;Feature=PreviousFeature;ResetInput();FitGrid();
}
Area Draft::Dimension(int Axis,const Shape& F)const{
    const auto Box=Grid();
    const FVector2D A=Local({F.X,F.Y}),B=Local({F.X+F.W,F.Y+F.H});
    double X=Axis==0?(A.X+B.X)*.5:B.X+48.,Y=Axis==0?B.Y+37.:(A.Y+B.Y)*.5;
    if(Axis && X>Box.X+Box.W-42) X=A.X-45.;
    if(!Axis && Y>Box.Y+Box.H-27) Y=A.Y-32.;
    return {FMath::Clamp(X,Box.X+81.,Box.X+Box.W-40.)-34.,FMath::Clamp(Y,Box.Y+51.,Box.Y+Box.H-21.)-13.,68.,26.};
}
bool Draft::Enabled(Cmd Id)const{
    bool Solid=Page==Mode::Solid;
    bool Selecting=Solid || Page==Mode::Start;
    switch(Id){
    case Cmd::Sketch:case Cmd::Line:case Cmd::Circle:case Cmd::Box:return Selecting || Sketching();
    case Cmd::Snap:case Cmd::Clear:case Cmd::Dimension:case Cmd::Wide:return Sketching();
    case Cmd::Boss:return Page==Mode::Start || Page==Mode::Outline || (Previewing() && !Cutting());
    case Cmd::Cut:return Solid || Cutting();
    case Cmd::Edit:case Cmd::Delete:return Solid;
    case Cmd::Material:return Solid;
    case Cmd::Undo:return Solid || Sketching();
    case Cmd::View:case Cmd::Iso:return Solid || Previewing() || (Layout() && View!=Scene::Section);
    case Cmd::Shading:return Solid;
    case Cmd::Normal:return Solid && FaceSelection>=0;
    case Cmd::Fit:return Page!=Mode::Start;
    case Cmd::Position:case Cmd::Section:case Cmd::Extract:return Solid || Layout();
    default:return Layout();
    }
}
void Draft::Orient(int I){
    if(I==6){Rotation=Basis==2?-38:231;Elevation=32;Zoom=1.;}
    else if(I==7){
        int Hit=Sides.Find(int8(FaceSelection));
        if(Hit<0 || FaceSelection<0){Tell(TEXT("请先点选实体上的平面"));return;}
        auto N=((Triangles[Hit*3+1]-Triangles[Hit*3])^(Triangles[Hit*3+2]-Triangles[Hit*3])).GetSafeNormal();
        if((-Forward|N)>.999999) N=-N;
        auto Look=N.Rotation();
        Rotation=FMath::Abs(N.Z)>.99999?-90.:Look.Yaw;
        Elevation=FMath::Clamp(Look.Pitch,-89.99,89.99);
    }else{
        constexpr double Angles[]={-90.,90.,180.,0.,-90.,-90.};
        Rotation=Angles[I];Elevation=I==4?89.99:I==5?-89.99:0.;
    }
    ViewShift=FVector2D::ZeroVector;Zoom=1.;
}
int Draft::DatumHit(FVector2D M)const{
    for(int I=0;I<3;I++) if(PlaneButton(I).Has(M) || PlaneName(I).Has(M)) return I;
    if(!Orbit.Has(M)) return -1;
    const auto Delta=M-PlaneOrigin;
    // Camera ray is the null vector of the two projected basis rows.
    // Of the intersected squares choose the one nearest the camera.
    FVector Toward=FVector(DX.X,DY.X,DZ.X)^FVector(DX.Y,DY.Y,DZ.Y);
    double Score=-1.e12;int Result=-1;
    for(int I=0;I<3;I++){
        auto A=DatumU(I),B=DatumV(I);
        double X=FVector2D::CrossProduct(Delta,B)/FVector2D::CrossProduct(A,B);
        double Y=FVector2D::CrossProduct(A,Delta)/FVector2D::CrossProduct(A,B);
        double Dist=FMath::Max(FMath::Abs(X),FMath::Abs(Y));
        FVector Point=I==0?FVector(X,Y,0):I==1?FVector(X,0,Y):FVector(0,X,Y);
        double Nearness=Point|Toward;
        if(Dist<1.02 && Nearness>Score){Score=Nearness;Result=I;}
    }
    return Result;
}
FVector2D Draft::Project(FVector P)const{
    auto D=P-Eye;
    if(Orthogonal()) return Orbit.Mid()+FVector2D(D|Right,-(D|Up))/PixelUnit;
    double H=FMath::Max(.01,D|Forward);
    return Orbit.Mid()+FVector2D(D|Right,-(D|Up))*(Orbit.W*.5/(H*std::tan(16.*PI/180.)));
}
int Draft::PickFace(FVector2D Screen)const{
    if(!Orbit.Has(Screen)) return -1;
    FVector2D Delta=(Screen-Orbit.Mid())*(std::tan(16.*PI/180.)/(Orbit.W*.5));
    FVector Ray=Forward+Right*Delta.X-Up*Delta.Y;
    FVector Source=Eye;
    if(Orthogonal()){
        FVector2D Pixel=(Screen-Orbit.Mid())*PixelUnit;
        Source+=Right*Pixel.X-Up*Pixel.Y;Ray=Forward;
    }
    double Nearest=1.e12;
    int Hit=-1;
    for(int I=0;I<Sides.Num();I++){
        FVector A=Triangles[I*3],E=Triangles[I*3+1]-A,F=Triangles[I*3+2]-A;
        FVector P=Ray^F;
        double Det=E|P;
        if(std::abs(Det)<1.e-10) continue;
        FVector S=Source-A;
        double U=(S|P)/Det;
        if(U<0 || U>1) continue;
        FVector Q=S^E;
        double V=(Ray|Q)/Det;
        if(V<0 || V+U>1.) continue;
        double T=(F|Q)/Det;
        if(T>0 && T<Nearest){Nearest=T; Hit=Sides[I];}
    }
    return Hit;
}
FVector2D Draft::Handle(int Axis)const{
    FVector Begin=Anchor(),Dir=FVector::ZeroVector;
    Dir[Axis]=Axis==2?-1:1;
    return Project(Begin)+(Project(Begin+Dir)-Project(Begin)).GetSafeNormal()*105.;
}
}

// SPDX-License-Identifier: MPL-2.0
#include "MotorDesk.h"
#include "GroveGeometry.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/Csv/CsvParser.h"
#include <charconv>

namespace MotorLab {
namespace {
using V=FVector;
constexpr int MaxFaces=80000;
constexpr double LimitMM=1000000.;

bool ReadNumber(const TCHAR* Cell,double& Result){
    const FString Value=FString(Cell).TrimStartAndEnd();
    FTCHARToUTF8 Text(*Value);
    const char* Begin=Text.Get();
    const char* End=Begin+Text.Length();
    if(Begin!=End && *Begin=='+') ++Begin;
    const auto Parsed=std::from_chars(Begin,End,Result);
    return Parsed.ec==std::errc{} && Parsed.ptr==End && FMath::IsFinite(Result);
}
FString ReadPlate(const FString& Name,Desk& D){
    FString Data;
    const int64 Size=IFileManager::Get().FileSize(*Name);
    if(Size<=0 || Size>16384 || !FFileHelper::LoadFileToString(Data,*Name))
        return TEXT("请放入有效的 motor.csv（UTF-8，最多 16 KB）");
    FCsvParser CSV(MoveTemp(Data));
    const auto& Rows=CSV.GetRows();
    TArray<FString> Titles;
    FString(TEXT("型号,额定电压_V,空载转速_rpm,额定转速_rpm,额定扭矩_Nm,转动惯量_kgm2,轴心X_mm,轴心Y_mm,轴心Z_mm,轴向X,轴向Y,轴向Z")).ParseIntoArray(Titles,TEXT(","));
    if(Rows.Num()!=2 || Rows[0].Num()!=Titles.Num() || Rows[1].Num()!=Titles.Num())
        return TEXT("motor.csv 应有一行表头和一行数据，请使用示例表格");
    double Value[12]={};
    for(int I=0;I<Titles.Num();I++){
        if(Titles[I]!=FString(Rows[0][I]).TrimStartAndEnd())
            return FString::Printf(TEXT("第 %d 列应为「%s」，请用 UTF-8 保存"),I+1,*Titles[I]);
        if(I && !ReadNumber(Rows[1][I],Value[I]))
            return FString::Printf(TEXT("「%s」需填写数值，请去掉单位"),*Titles[I]);
    }
    const FString Model=FString(Rows[1][0]).TrimStartAndEnd();
    if(Model.IsEmpty() || Model.Len()>36 || Model.Contains(TEXT("\n")) || Model.Contains(TEXT("\r")))
        return TEXT("型号应为 1 至 36 个字符，不能换行");
    const Plate P{Value[1],Value[2],Value[3],Value[4],Value[5]};
    if(P.FreeRPM<=P.RatedRPM || P.RatedRPM<=0.)
        return TEXT("额定转速必须大于零，且小于空载转速");
    if(!P.Valid()) return TEXT("电压、转速、扭矩或惯量超出试转范围，请核对单位");
    // A reflected Y axis converts the right-handed STL frame to Unreal.
    D.Pivot=V(Value[6],-Value[7],Value[8]);
    D.Axis=V(Value[9],-Value[10],Value[11]);
    if(D.Pivot.GetAbsMax()>LimitMM || D.Axis.GetAbsMax()>LimitMM || !D.Axis.Normalize())
        return TEXT("轴心或轴向超出范围，轴向不能全为 0");
    D.Spec=P;
    D.Model=Model;
    return {};
}

struct Facets {
    TArray<V> Points;
    FBox Bounds{ForceInit};
    FString Parse(const FString& Path,const FString& Name){
        const FString File=Path/Name;
        const int64 Size=IFileManager::Get().FileSize(*File);
        if(Size<134) return TEXT("缺少或无法读取 ")+Name;
        if(Size>84+50*MaxFaces) return Name+TEXT(" 过大，每个二进制 STL 最多 8 万个三角面");
        TArray<uint8> Raw;
        if(!FFileHelper::LoadFileToArray(Raw,*File) || Raw.Num()!=Size)
            return Name+TEXT(" 读取失败，请保存文件后再试");
        uint32 Count=0;
        FMemory::Memcpy(&Count,Raw.GetData()+80,4);
        if(Count==0 || Count>MaxFaces || 84+50*int64(Count)!=Size)
            return Name+TEXT(" 格式不符，请重新导出为二进制 STL");
        Points.Reserve(3*Count);
        for(uint32 I=0;I<Count;I++){
            V Face[3];
            for(int J=0;J<3;J++){
                float XYZ[3];
                FMemory::Memcpy(XYZ,Raw.GetData()+84+50*I+12+J*12,12);
                for(float Q:XYZ) if(!FMath::IsFinite(Q) || FMath::Abs(Q)>LimitMM)
                    return Name+TEXT(" 中有无效坐标，请核对原点和毫米单位");
                Face[J]=V(XYZ[0],-XYZ[1],XYZ[2]);
            }
            if(((Face[1]-Face[0])^(Face[2]-Face[0])).SizeSquared()<1.e-16) continue;
            // Restore winding after reflecting Y. Recompute normals from geometry.
            Points.Append({Face[0],Face[2],Face[1]});
            for(V Q:Face) Bounds+=Q;
        }
        if(Points.IsEmpty() || Bounds.GetSize().GetAbsMin()<.001)
            return Name+TEXT(" 没有可显示的立体几何");
        return {};
    }
    void Show(UProceduralMeshComponent* Mesh,V Centre,double Scale,FLinearColor Tint)const{
        GroveArt::Geo Geo;
        for(int I=0;I<Points.Num();I+=3){
            const V A=(Points[I]-Centre)*Scale,B=(Points[I+1]-Centre)*Scale,C=(Points[I+2]-Centre)*Scale;
            Geo.Tri(A,B,C,Tint);
        }
        Geo.Push(Mesh);
        Mesh->SetVisibility(true);
    }
};

// Slab intersection of an infinite line with the rotor's box. The CSV
// can specify any point along the axis, even one outside the shaft.
bool HitsBox(V Point,V Direction,const FBox& Box){
    double Low=-1.e8,High=1.e8;
    for(int I=0;I<3;I++){
        if(FMath::Abs(Direction[I])<1.e-10){
            if(Point[I]<Box.Min[I] || Point[I]>Box.Max[I]) return false;
        }else{
            double A=(Box.Min[I]-Point[I])/Direction[I],B=(Box.Max[I]-Point[I])/Direction[I];
            Low=FMath::Max(Low,FMath::Min(A,B));High=FMath::Min(High,FMath::Max(A,B));
        }
    }
    return High>=Low;
}
}

FString Desk::Inbox(){
#if !UE_BUILD_SHIPPING
    if(FParse::Param(FCommandLine::Get(),TEXT("OriginSmoke"))){
        static const FString Test=FPaths::ProjectSavedDir()/TEXT("Automation/Motors")/FGuid::NewGuid().ToString();
        return Test;
    }
#endif
    return FPaths::ProjectSavedDir()/TEXT("Motors");
}
void Desk::Scan(){
    const FString Root=Inbox();
    const FString Selected=Folders.IsValidIndex(Index) && Index+1<Folders.Num()?Folders[Index]:FString();
    auto& Files=IFileManager::Get();
    Files.MakeDirectory(*Root,true);
    TArray<FString> Names;
    Files.FindFiles(Names,*(Root/TEXT("*")),false,true);
    Names.Sort();
    Folders.Reset();
    if(Files.FileExists(*(Root/TEXT("motor.csv")))) Folders.Add(Root);
    for(const FString& Name:Names) Folders.Add(Root/Name);
    Folders.Add(FPaths::ProjectContentDir()/TEXT("MotorExample"));
    Index=FMath::Max(0,Folders.Find(Selected));
}
bool Desk::Load(UProceduralMeshComponent* Body,UProceduralMeshComponent* Shaft){
    Isolate=Powered=Turning=false;Run={};Level=1;Zoom=1.;Yaw=55.;Pitch=22.;Pan=FVector2D::ZeroVector;
    CaseFaces=ShaftFaces=0;Model.Reset();Spec={};
    for(auto* Mesh:{Body,Shaft}){
        Mesh->SetVisibility(false);
        Mesh->ClearAllMeshSections();
    }
    if(!Folders.IsValidIndex(Index)){Problem=TEXT("请重新读取电机目录");return false;}
    const FString& Folder=Folders[Index];
    Problem=ReadPlate(Folder/TEXT("motor.csv"),*this);
    Facets Case,Axle;
    if(Problem.IsEmpty()) Problem=Case.Parse(Folder,TEXT("housing.stl"));
    if(Problem.IsEmpty()) Problem=Axle.Parse(Folder,TEXT("shaft.stl"));
    if(!Problem.IsEmpty()) return false;
    if(!HitsBox(Pivot,Axis,Axle.Bounds.ExpandBy(.01))){
        Problem=TEXT("轴线未穿过转轴包围盒，请检查轴心、轴向和导出原点");return false;
    }
    const FBox All=Case.Bounds+Axle.Bounds;
    const double Span=All.GetSize().GetMax();
    if(Span<1. || Span>10000.){
        Problem=TEXT("模型总长应在 1 至 10000 mm 之间，请检查 STL 单位");return false;
    }
    const double Scale=110./Span;
    const V Centre=All.GetCenter();
    Pivot+=Axis*((Axle.Bounds.GetCenter()-Pivot)|Axis);
    Case.Show(Body,Centre,Scale,FLinearColor(.065f,.35f,.42f));
    Axle.Show(Shaft,Pivot,Scale,FLinearColor(.98f,.5f,.095f));
    Pivot=(Pivot-Centre)*Scale;
    CaseFaces=Case.Points.Num()/3;ShaftFaces=Axle.Points.Num()/3;
    return true;
}
}

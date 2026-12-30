// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "Joinery.h"
#include "MotorDrive.h"

class UProceduralMeshComponent;
namespace MotorLab {
using Joinery::Area;
inline constexpr Area Launch{937,318,419,61},Back{1234,20,186,43},
    Copy{685,20,168,43},Browse{866,20,165,43},Reload{1044,20,176,43},
    View{21,90,1002,624},Solo{713,111,137,39},Reset{863,111,137,39},Power{1072,641,314,55},
    Prev{1072,169,48,41},Next{1338,169,48,41};
inline Area LoadButton(int I){return {1072.+I*107,557,100,46};}
struct Desk {
    bool Open=false,Turning=false,Powered=false,Isolate=false;
    FVector2D Pan=FVector2D::ZeroVector;
    int Index=0,Level=1,CaseFaces=0,ShaftFaces=0;
    double Yaw=55.,Pitch=22.,Zoom=1.;
    FString Model,Problem,Hint;
    double HintTime=0.;
    TArray<FString> Folders;
    Plate Spec;
    Drive Run;
    FVector Axis=FVector::ForwardVector,Pivot=FVector::ZeroVector;
    bool Ready()const{return Problem.IsEmpty() && Spec.Valid() && CaseFaces>0 && ShaftFaces>0;}
    double Resistance()const{return Level==0?0.:Level==1?Spec.RatedNm:Spec.StallNm()*1.05;}
    static FString Inbox();
    void Scan();
    bool CopyExample();
    bool Load(UProceduralMeshComponent* Body,UProceduralMeshComponent* Shaft);
};
}

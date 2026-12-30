// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "Furniture.h"
#include "Joinery.h"

namespace Satchel {
using namespace Grove;
using Joinery::Area;
constexpr int PageSize=12;
inline Area Slot(int I){return {56.+(I%4)*207.,145.+(I/4)*154.,196.,143.};}
inline Area Palm(int I){return {56.+I*415.,646.,403.,85.};}
inline constexpr Area Tools{1045,42,177,45},Design{865,42,163,45},WoodTools{937,239,419,61};
inline constexpr Area FreeFit{438,42,204,45},Resume{653,42,198,45};
inline constexpr Area Leave{1252,42,131,45},Back{755,97,54,35},Ahead{821,97,54,35},
    Inspect{913,99,224,45},Assemble{1140,99,242,45},Take{939,649,417,54},
    Preview{928,155,440,265},PickTop{936,431,205,69},PickLegs{1151,431,207,69},
    Less{935,514,42,36},More{1131,514,42,36},Install{936,652,422,54};
struct Page {
    bool Focused=false,Open=false,Assembly=false,Turning=false,ToolPage=false,ReturnDesign=false;
    FormKey Templates[3];
    int Selected=0,Index=0,Board=-1,Legs=-1,Margin=25,Joined=0;
    double Angle=121,Pitch=24,Zoom=1;
    FVector2D Pointer{481,405};
    std::vector<Pile> Rows;
    FitIssue Issue=FitIssue::NeedTop;
    FString Note;
    double Time=0;
    void Say(FString S){Note=MoveTemp(S);Time=3.;}
    int Pages()const{return FMath::Max(1,(int(Rows.size())+PageSize-1)/PageSize);}
    const Pile* Get(int At)const{return At>=0 && At<int(Rows.size())?&Rows[At]:nullptr;}
};
}

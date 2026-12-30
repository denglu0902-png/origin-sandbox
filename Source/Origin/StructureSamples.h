// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "Mating.h"

// Both the opt-in practice scene and the tests use ordinary cut boards.
// Give the draft real face IDs so the player can revise it like any model.
struct FOriginStructureSamples {
    using V=FVector;
    using Body=Mating::Installed;
    static Mating::Member Slab(int X,int Y,int Z,V CenterPoint,int Parent=-1){
        Grove::Pile Block;
        Block.Kind=Grove::Part;Block.Count=1;
        Block.Example.Plan.Base=Grove::Shape::Rect(0,0,X,Y);
        Block.Example.Plan.Thickness=Z;
        Block.Key=Grove::GeometryKey(Block.Example.Plan);
        Mating::Member Member;
        auto Data=MakeShared<Mating::ShapeData>();
        const bool Made=Data->Build(Block);
        check(Made);
        Member.Data=Data;Member.Position=CenterPoint;
        Member.Mate.Fixed.Piece=Parent;
        return Member;
    }
    static void Align(Mating::Build& B){
        auto& Joint=B.Parts[1].Mate;
        Joint.Fixed.Face=B.Parts[0].Data->Faces.IndexOfByPredicate([](const auto& F){return F.N.Z>.999;});
        Joint.Moving=B.Parts[1].Data->Faces.IndexOfByPredicate([](const auto& F){return F.N.Z<-.999;});
        Joint.Offset[0]=FMath::RoundToInt(B.Parts[1].Position.X);
        B.Measure();
    }
    static Body Pair(int X,int Y,int H,V Site={}){
        Body B;B.Site=Site;
        B.Model.Parts={Slab(X,Y,H,{0,0,0}),Slab(X,Y,H,{0,0,double(H)},0)};
        Align(B.Model);return B;
    }
    static Body Stand(double Offset){
        Body B;
        B.Model.Parts={Slab(160,110,50,{0,0,0}),Slab(500,90,55,{Offset,0,52.5},0)};
        Align(B.Model);return B;
    }
};

// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "CoreMinimal.h"
#include "Chop.h"
#include "LandGrid.h"

// Local distances in cm. The same stem owns the standing tree and every
// interval split from its trunk. An empty list means it has not landed.
struct FOriginStem {
    struct Piece {double Start=0.,Length=0.;bool Taken=false;};
    FIntVector Id=FIntVector::ZeroValue;
    bool Live=true;
    FVector Base=FVector::ZeroVector;
    Grove::Chop State;
    double Face=PI,GroundSince=0.;
    TArray<Piece> Pieces;
    bool Landed()const{return !Pieces.IsEmpty();}
    double Length()const{return State.Pine.Height-114.;}
    FVector Along()const{return FVector(-cos(Face),-sin(Face),0.);}
    double Radius(double S)const{return FMath::Lerp(State.Pine.Radius,State.Pine.TipRadius,S/Length());}
    double Range(FVector P,const Piece& Section,double& S)const{
        const FVector Axis=Along();
        const FVector Diff=P-Base;
        S=FMath::Clamp((Diff|Axis)-64.,Section.Start,Section.Start+Section.Length);
        return (Diff-Axis*(64.+S)).Size2D();
    }
    void RestoreStanding(){
        const auto Timber=State.Pine;
        State={};State.Pine=Timber;Face=PI;GroundSince=0.;Pieces.Reset();
    }
};

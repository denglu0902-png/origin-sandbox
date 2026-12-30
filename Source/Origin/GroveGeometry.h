// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "CoreMinimal.h"
#include "Ground.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInterface.h"
namespace GroveArt {
using V=FVector;
using C=FLinearColor;
inline const V Up(0,0,1);
inline const V BenchClearing(85,292,0),ClearSite(85,-292,0);
inline const V ClayBank(Grove::Terrain::BankX,Grove::Terrain::BankY,0);
inline V Rad(double A){return V(cos(A),sin(A),0);}
struct Geo {
    TArray<V> Points, Normals;
    TArray<int32> Indices;
    TArray<C> Colors;
    using UV=FVector2D;
    TArray<UV> UVs;
    TArray<FProcMeshTangent> Tangents;
    double Scale=90;
    void Reserve(int Vertices){
        Points.Reserve(Vertices);Normals.Reserve(Vertices);Tangents.Reserve(Vertices);
        UVs.Reserve(Vertices);Colors.Reserve(Vertices);Indices.Reserve(Vertices);
    }
    void Face(V A,V B,V D,C Color,UV U,UV W,UV Z) {
        V E=B-A,F=D-A,N=(E^F).GetSafeNormal();
        if(N.IsNearlyZero()) return;
        UV L=W-U,H=Z-U;
        double Det=L.X*H.Y-L.Y*H.X;
        V X=(E*H.Y-F*L.Y).GetSafeNormal()*(Det<0?-1.:1.);
        if(X.IsNearlyZero()) X=E.GetSafeNormal();
        int I=Points.Num();
        Points.Append({A,B,D}); Indices.Append({I,I+2,I+1});
        UVs.Append({U,W,Z});
        for(int K=0;K<3;K++){
            Normals.Add(N); Colors.Add(Color); Tangents.Emplace(X,Det<0);
        }
    }
    void Tri(V A,V B,V D,C Color){
        V N=((B-A)^(D-A)).GetAbs();
        auto Map=[&](V P){
            if(N.Z>FMath::Max(N.X,N.Y)) return UV(P.X,P.Y)/Scale;
            return UV(N.X>N.Y?P.Y:P.X,-P.Z)/Scale;
        };
        const UV U=Map(A);
        const UV Origin(std::floor(U.X),std::floor(U.Y));
        Face(A,B,D,Color,U-Origin,Map(B)-Origin,Map(D)-Origin);
    }
    void Strip(V A,V B,V D,V E,C Hue,double U,double W,double H,double J){
        Face(A,B,D,Hue,{U,H},{W,H},{U,J});
        Face(B,E,D,Hue,{W,H},{W,J},{U,J});
    }
    void Tube(V A,V B,double R,double S,C Color,int Count=8) {
        V X,Y;
        (B-A).GetSafeNormal().FindBestAxisVectors(X,Y);
        if ((V::CrossProduct(X,Y)|(B-A))<0) Y=-Y;
        for(int I=0;I<Count;I++){
            double T=2*PI*I/Count, U=2*PI*(I+1)/Count;
            V P=X*cos(T)+Y*sin(T),Q=X*cos(U)+Y*sin(U);
            Tri(A+P*R,A+Q*R,B+P*S,Color);
            Tri(B+P*S,A+Q*R,B+Q*S,Color);
            Tri(A,A+Q*R,A+P*R,Color);
            Tri(B,B+P*S,B+Q*S,Color);
        }
    }
    // Derive UVs in map space, then centre vertices before float upload.
    void PushLocal(UProceduralMeshComponent* Mesh,V Pivot,int Slot=0,const TCHAR* Name=nullptr){
        for(auto& Point:Points) Point-=Pivot;
        Push(Mesh,Slot,Name);
    }
    void Push(UProceduralMeshComponent* Mesh,int Slot=0,const TCHAR* Name=nullptr) {
        if(Name){
            FString Path=FString::Printf(TEXT("/Game/Surfaces/M_%s.M_%s"),Name,Name);
            Mesh->SetMaterial(Slot,LoadObject<UMaterialInterface>(nullptr,*Path));
        }
        Mesh->CreateMeshSection_LinearColor(Slot,Points,Indices,Normals,UVs,Colors,Tangents,false,false);
    }
};
inline void Box(Geo& G,V P,V R,C Hue){
    for(int Axis=0;Axis<3;Axis++) for(double Sign:{-1.,1.}){
        V X=V::ZeroVector,Y=X,Z=X;
        X[Axis]=Sign*R[Axis];
        Y[(Axis+1)%3]=Sign*R[(Axis+1)%3];
        Z[(Axis+2)%3]=R[(Axis+2)%3];
        G.Tri(P+X-Y-Z,P+X+Y-Z,P+X+Y+Z,Hue);
        G.Tri(P+X-Y-Z,P+X+Y+Z,P+X-Y+Z,Hue);
    }
}
}

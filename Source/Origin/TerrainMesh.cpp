// SPDX-License-Identifier: MPL-2.0
#include "Origin.h"
#include "GroveGeometry.h"

using namespace GroveArt;
using Bed=Grove::Terrain;
bool AOriginWalker::SoilCovered(double X,double Y)const{
    if(CargoNear(V(X,Y,0),4.) || TreeNear(V(X,Y,0),10.) || BenchCovers(V(X,Y,0),3.) || LooseNear(V(X,Y,0),5.)) return true;
    const auto Cell=Grove::ClayField::Snap(X,Y);
    if(Masonry.Height(Cell)>0 || Masonry.Locked(Cell)) return true;
    const V P(X,Y,0.);
    for(const auto& T:Stems) if(T.Live && T.Landed()){
        for(const auto& Segment:T.Pieces){
            if(Segment.Taken) continue;
            double Along;
            const double Distance=T.Range(P,Segment,Along);
            const double Axis=(P-T.Base)|T.Along();
            if(Axis-64.<Segment.Start-2 || Axis-64.>Segment.Start+Segment.Length+2) continue;
            if(Distance<T.Radius(Along)+4.) return true;
        }
    }
    return false;
}
void AOriginWalker::UpdateTerrain(){
    constexpr int N=Bed::Cells,Stride=N+1;
    TArray<V> Points,Normals;
    TArray<FProcMeshTangent> Tangents;
    TArray<FVector2D> UVs;
    TArray<C> Colors;
    TArray<int32> Ids;
    for(int Id=0;Id<Bed::Tiles*Bed::Tiles;Id++){
        if(!Soil.Dirty[Id]) continue;
        Soil.Dirty[Id]=false;
        Points.Reset(); Normals.Reset(); UVs.Reset(); Colors.Reset(); Tangents.Reset();
        const int X0=Id%Bed::Tiles*N,Y0=Id/Bed::Tiles*N;
        for(int Y=Y0;Y<=Y0+N;Y++) for(int X=X0;X<=X0+N;X++){
            double Z=Soil.At(X,Y);
            V P(Bed::World(X),Bed::World(Y),Z-.5);
            double DX=(Soil.At(X+1,Y)-Soil.At(X-1,Y))/(2*Bed::Spacing);
            double DY=(Soil.At(X,Y+1)-Soil.At(X,Y-1))/(2*Bed::Spacing);
            Points.Add(P);
            Normals.Add(V(-DX,-DY,1).GetSafeNormal());
            Tangents.Emplace(V(1,0,DX).GetSafeNormal(),false);
            UVs.Emplace(P.X/315,P.Y/315);
            C Tint=C(.82,.88,.76)*float(FMath::Max(.42,1.+.059*Z));
            if(Z<0) Tint*=FMath::Lerp(C::White,C(1,.73,.52),float(FMath::Min(1.,-Z)));
            double Clay=Bed::Richness(P.X,P.Y);
            if(Clay>0){
                float Wet=float(FMath::Clamp(-Z/30.,0.,1.));
                float Veins=float(.93+.065*sin(P.X*.28+P.Y*.15));
                C Rust=FMath::Lerp(C(1.,.37,.106),C(.66,.156,.043),Wet)*Veins;
                Tint=FMath::Lerp(Tint,Rust,float(FMath::Min(Clay,Soil.ClayLeft(X,Y)/6.)));
            }
            Colors.Add(Tint);
        }
        if(!Earth->GetProcMeshSection(Id)){
            if(Ids.IsEmpty()) for(int Y=0;Y<N;Y++) for(int X=0;X<N;X++){
                int A=Y*Stride+X;
                Ids.Append({A,A+Stride,A+1,A+1,A+Stride,A+Stride+1});
            }
            Earth->SetMaterial(Id,Forest->GetMaterial(1));
            Earth->CreateMeshSection_LinearColor(Id,Points,Ids,Normals,UVs,Colors,Tangents,false,false);
        }else Earth->UpdateMeshSection_LinearColor(Id,Points,Normals,UVs,Colors,Tangents,false);
    }
}
void AOriginWalker::BendPlants(){
    if(OriginalLeaves.IsEmpty()){
        const auto* Plants=Forest->GetProcMeshSection(0);
        OriginalLeaves.Reserve(Plants->ProcVertexBuffer.Num());
        for(const auto& Vertex:Plants->ProcVertexBuffer) OriginalLeaves.Add(Vertex.Position);
        return;
    }
    TArray<V>& Bent=OriginalLeaves;
    const auto& State=Stem().State;
    const V D=Stem().Along(),Side=Up^D;
    if(State.Fall>=1){
        const double L=State.Pine.Height-114;
        for(V& P:Bent){
            if(P.Z<0 || P.Z>135 || P.SizeSquared2D()>1250*1250) continue;
            const V Local=P-Stem().Base;
            double S=FMath::Clamp((Local|D)-64,0.,L);
            double R=FMath::Lerp(State.Pine.Radius,State.Pine.TipRadius,S/L);
            double Offset=Local|Side;
            double Dist=(Local-D*(64+S)).Size2D();
            double Weight=FMath::Clamp((R+30.-Dist)/26.,0.,1.);
            if(Weight<=0) continue;
            P+=Side*((Offset>0?1:-1)*Weight*P.Z*.38);
            P.Z=FMath::Lerp(P.Z,SoilOffset(P)-.65+P.Z*.014,Weight);
        }
    }
    Forest->UpdateMeshSection_LinearColor(0,Bent,{},{},{},{});
}

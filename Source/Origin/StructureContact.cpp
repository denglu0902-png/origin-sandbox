// SPDX-License-Identifier: MPL-2.0
#include "Mating.h"

namespace Mating {
namespace {
// Triangle intersection in the contact plane. Accept either winding.
// Virtual socket faces never contribute material, but their actual walls do.
using Polygon=TArray<P2,TInlineAllocator<8>>;
double Cross(P2 A,P2 B,P2 C){return P2::CrossProduct(B-A,C-A);}
double Clip(const P2* A,const P2* B,Polygon& Poly,P2& LoadCenter){
    Poly.Reset();Poly.Append(A,3);
    const double Sign=Cross(B[0],B[1],B[2])>0.?1.:-1.;
    for(int I=0;I<3 && Poly.Num()>=3;++I){
        Polygon Next;
        const P2 L=B[I],R=B[(I+1)%3];
        P2 Prev=Poly.Last();
        double Old=Sign*Cross(L,R,Prev);
        for(P2 Q:Poly){
            double D=Sign*Cross(L,R,Q);
            if((Old<0.)!=(D<0.)) Next.Add(Prev+(Q-Prev)*(Old/(Old-D)));
            if(D>=0.) Next.Add(Q);
            Prev=Q;Old=D;
        }
        Poly=MoveTemp(Next);
    }
    double Twice=0.;LoadCenter=P2::ZeroVector;
    for(int K=2;K<Poly.Num();++K){
        const double Mass=FMath::Abs(Cross(Poly[0],Poly[K-1],Poly[K]));
        LoadCenter+=(Poly[0]+Poly[K-1]+Poly[K])*(Mass/3.);
        Twice+=Mass;
    }
    if(Twice<.00001) return 0.;
    LoadCenter/=Twice;
    return .5*Twice;
}
Patch JointPatch(const Member& A,const Member& B){
    Patch Joint;
    for(const Plane& F:A.Data->Faces){
        if(F.Tri.IsEmpty()) continue;
        const V N=A.Dir(F.N),O=A.Point(F.O),U=A.Dir(F.U),W=A.Dir(F.Across());
        auto Project=[&](V Q){return P2((Q-O)|U,(Q-O)|W);};
        for(const Plane& G:B.Data->Faces){
            if(G.Tri.IsEmpty() || (N|B.Dir(G.N))>-.99999999 || FMath::Abs(N|(B.Point(G.O)-O))>.005) continue;
            for(int I:F.Tri){
                P2 T[3];
                for(int K=0;K<3;K++) T[K]=Project(A.Point(A.Data->Mesh.Points[I+K]));
                for(int J:G.Tri){
                    P2 S[3];
                    for(int K=0;K<3;K++) S[K]=Project(B.Point(B.Data->Mesh.Points[J+K]));
                    Polygon Intersection;
                    P2 C;
                    const double Area=Clip(T,S,Intersection,C);
                    if(Area<=0.) continue;
                    Joint.Center+=(O+U*C.X+W*C.Y)*Area;
                    Joint.Area+=Area;
                }
            }
        }
    }
    if(Joint.Area>0.){
        Joint.Center/=Joint.Area;
        // Equivalent square joint. It cannot be wider than either stock.
        auto Width=[](const Member& M){
            const auto& Plan=M.Data->Plan;
            return FMath::Min3(Plan.Thickness,Plan.Base.W,Plan.Base.H);
        };
        Joint.Span=FMath::Min(FMath::Sqrt(Joint.Area),double(FMath::Min(Width(A),Width(B))));
    }
    return Joint;
}
}
void Build::Bearings(){
    Joints.SetNum(Parts.Num());
    for(int I=0;I<Parts.Num();++I){
        const auto& M=Parts[I];
        int Parent=M.Mate.Fixed.Piece;
        if(Parent>=0 && Parent<I) Joints[I]=JointPatch(M,Parts[Parent]);
        auto& Pts=M.Data->Mesh.Points;
        for(int T=0;T<Pts.Num();T+=3){
            const double Z=M.Dir(M.Data->Mesh.Normals[T]).Z;
            if(FMath::Abs(Z)<.99999999) continue;
            const bool Down=Z<0.;
            const double Level=Down?Bounds.Min.Z:Bounds.Max.Z;
            Surface Face;Face.Piece=I;
            bool Flat=true;
            for(int K=0;K<3;++K){
                const V Q=M.Point(Pts[T+K]);
                if(FMath::Abs(Q.Z-Level)>.005){Flat=false;break;}
                Face.Corner[K]=P2(Q.X,Q.Y);
            }
            if(!Flat) continue;
            auto* P=Face.Corner;
            const double Area=FMath::Abs(Cross(P[0],P[1],P[2]))*.5;
            if(Area<.00001) continue;
            if(!Down){Top.Add(Face);continue;}
            Bottom.Add(Face);
            for(P2 Q:Face.Corner) Floor.Add({Q,Area/3.,I});
        }
    }
    if(Floor.IsEmpty()){
        // A tipped body can come to rest on two edges. Give them a narrow
        // 1 mm crush strip on soil, but never turn that strip into a deck.
        for(int I=0;I<Parts.Num();++I){
            TArray<P2> Touching;
            for(V Q:Parts[I].Data->Mesh.Points){
                const V R=Parts[I].Point(Q);
                if(R.Z<Bounds.Min.Z+.005) Touching.AddUnique(P2(R.X,R.Y));
            }
            if(Touching.IsEmpty()) continue;
            FBox2D Border(ForceInit);
            for(P2 P:Touching) Border+=P;
            const double Share=FMath::Max(1.,Border.GetSize().Size())/Touching.Num();
            for(P2 P:Touching) Floor.Add({P,Share,I});
        }
    }
    GroundHull();
}
int Installed::Tread(V P)const{
    if(Desk || !Covers(P,.001)) return -1;
    const V Local=ToLocal(P);
    const P2 Q(Local.X,Local.Y);
    for(const auto& Face:Model.Top){
        const P2* A=Face.Corner;
        const double X=Cross(A[0],A[1],Q),Y=Cross(A[1],A[2],Q),Z=Cross(A[2],A[0],Q);
        if(FMath::Min3(X,Y,Z)>=-1.e-6 || FMath::Max3(X,Y,Z)<=1.e-6) return Face.Piece;
    }
    return -1;
}
bool Overlaps(const Installed& A,const Installed& B){
    const V D=A.Site-B.Site;
    const V HA=A.Model.Bounds.GetExtent()*.1,HB=B.Model.Bounds.GetExtent()*.1;
    if(D.SizeSquared2D()>FMath::Square(HA.Size2D()+HB.Size2D())) return false;
    for(V Axis:{A.Axes.GetAxisX(),A.Axes.GetAxisY(),B.Axes.GetAxisX(),B.Axes.GetAxisY()}){
        const double RA=A.Axes.UnrotateVector(Axis).GetAbs()|HA;
        const double RB=B.Axes.UnrotateVector(Axis).GetAbs()|HB;
        if(FMath::Abs(D|Axis)>=RA+RB-.0001) return false;
    }
    return true;
}
void Contact(const Installed& Upper,const Installed& Lower,int Id,TArray<Bearing>& Out){
    if(!Overlaps(Upper,Lower)) return;
    const double Z=Lower.Model.Bounds.Max.Z;
    for(const auto& F:Lower.Model.Top){
        P2 T[3];
        for(int K=0;K<3;K++){
            const V P=Upper.ToLocal(Lower.ToMap(V(F.Corner[K],Z)));
            T[K]=P2(P.X,P.Y);
        }
        for(const auto& G:Upper.Model.Bottom){
            P2 C;
            Polygon Poly;
            const double Area=Clip(G.Corner,T,Poly,C);
            if(Area<=0.) continue;
            // Integrate by triangles to preserve the actual first moment.
            for(int K=2;K<Poly.Num();K++){
                const double Share=FMath::Abs(Cross(Poly[0],Poly[K-1],Poly[K]))/6.;
                if(Share<1.e-8) continue;
                for(int J:{0,K-1,K}) Out.Add({Poly[J],Share,G.Piece,Id,F.Piece});
            }
        }
    }
}
}

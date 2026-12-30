// SPDX-License-Identifier: MPL-2.0
#include "Origin.h"
#include "GroveGeometry.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "CompGeom/Delaunay2.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "Operations/MeshBoolean.h"

using namespace Grove;
using namespace GroveArt;

namespace WoodSurface {
using namespace UE::Geometry;
using Loop=TPolygon2<double>;

// Use the engine's constrained triangulation for both the display and the cut
// object. Top, underside, recess floors and side walls share exact boundary points.
bool MakeFlat(Geo& G,const WoodPlan& P,double Units,V Offset){
    if(P.Base.Empty()) return false;
    G.Scale=FMath::Max(1.,580.*Units);
    const FVector2D Centre(P.Base.X+P.Base.W*.5,P.Base.Y+P.Base.H*.5);
    auto Point=[&](FVector2D Q,int Height){
        return Offset+V(Q.X-Centre.X,Q.Y-Centre.Y,Height)*Units;
    };
    auto Contour=[](const Shape& F,bool Clockwise){
        TArray<FVector2D> Points;
        for(Dot2 D:F.Points()) Points.Add(FVector2D(D.X,D.Y));
        Loop L(Points);
        if(L.IsClockwise()!=Clockwise) L.Reverse();
        return L;
    };
    const Loop Outer=Contour(P.Base,false);
    TGeneralPolygon2<double> Top(Outer),Bottom(Outer);
    auto Walls=[&](const Loop& L,int Base,bool Inner){
        int N=L.VertexCount();
        for(int I=0;I<N;I++){
            FVector2D A=L.GetVertices()[I],B=L.GetVertices()[(I+1)%N];
            V U=Point(A,Base),W=Point(B,Base),R=Point(A,P.Thickness),S=Point(B,P.Thickness);
            C Shade=Inner?C(.57,.38,.24):C(.85,.69,.46);
            G.Tri(U,W,R,Shade);G.Tri(W,S,R,Shade);
        }
    };
    Walls(Outer,0,false);
    for(const Shape& F:P.Cuts){
        Loop L=Contour(F,true);
        if(!Top.AddHole(L,false,false)) return false;
        if(!F.Depth && !Bottom.AddHole(L,false,false)) return false;
        int Base=F.Depth?P.Thickness-F.Depth:0;
        Walls(L,Base,true);
        if(F.Depth){
            const auto& Border=L.GetVertices();
            V Mid=Point(FVector2D(F.X+F.W*.5,F.Y+F.H*.5),Base);
            for(int I=0;I<Border.Num();I++)
                G.Tri(Mid,Point(Border[(I+1)%Border.Num()],Base),Point(Border[I],Base),C(.75,.59,.39));
        }
    }
    auto Cap=[&](const TGeneralPolygon2<double>& Region,bool Upper){
        FDelaunay2 Builder;
        TArray<FIndex3i> Tri;
        TArray<FVector2D> Positions;
        if(!Builder.Triangulate(Region,&Tri,&Positions) || Tri.IsEmpty()) return false;
        const int Z=Upper?P.Thickness:0;
        for(auto T:Tri){
            V A=Point(Positions[T.A],Z),B=Point(Positions[T.B],Z),D=Point(Positions[T.C],Z);
            if((((B-A)^(D-A)).Z>0)!=Upper) Swap(B,D);
            G.Tri(A,B,D,Upper?C::White:C(.92,.74,.54));
        }
        return true;
    };
    return Cap(Top,true) && Cap(Bottom,false);
}
// The cutter and the assembly's socket planes must use the same face frame.
V CutPoint(const WoodPlan& P,int Side,double U,double Vt,double D){
    const double W=P.Base.W,H=P.Base.H,T=P.Thickness;
    if(P.EdgeFace(Side)){
        const auto& Path=P.Base.Path;
        auto A=Path[Side-6],E=Path[(Side-5)%Path.size()];
        V Tangent=V(E.X-A.X,E.Y-A.Y,0.).GetSafeNormal();
        double Area=0.;
        for(size_t I=0;I<Path.size();I++){
            auto L=Path[I],R=Path[(I+1)%Path.size()];
            Area+=double(L.X)*R.Y-double(L.Y)*R.X;
        }
        V Inward=(V(-Tangent.Y,Tangent.X,0.))*(Area>0?1.:-1.);
        return V(A.X-P.Base.X,A.Y-P.Base.Y,T-Vt)+Tangent*U+Inward*D;
    }
    switch(Side){
    case 0:return V(U-P.Base.X,Vt-P.Base.Y,T-D);
    case 1:return V(U-P.Base.X,Vt-P.Base.Y,D);
    case 2:return V(U,D,T-Vt);
    case 3:return V(U,H-D,T-Vt);
    case 4:return V(D,U,T-Vt);
    default:return V(W-D,U,T-Vt);
    }
}

// Identify the originating cut in part millimetres, before the display
// basis is rotated. Only the current cutter should be lit in the preview.
int FeatureAt(const WoodPlan& Plan,V P){
    for(int I=int(Plan.Cuts.size())-1;I>=0;--I){
        const auto& Cut=Plan.Cuts[I];
        auto Map=[&](double U,double W,double Depth){return CutPoint(Plan,Cut.Side,U,W,Depth);};
        V Begin=Map(0,0,0),Q=P-Begin;
        double Z=Q|(Map(0,0,1)-Begin);
        if(Z<-.0001 || (Cut.Depth && Z>Cut.Depth+.0001)) continue;
        double X=Q|(Map(1,0,0)-Begin),Y=Q|(Map(0,1,0)-Begin);
        if(X<Cut.X-.0001 || X>Cut.X+Cut.W+.0001 || Y<Cut.Y-.0001 || Y>Cut.Y+Cut.H+.0001) continue;
        auto Points=Cut.Points();
        bool Within=false;
        for(int J=0,K=int(Points.size())-1;J<int(Points.size());K=J++){
            auto A=Points[J],B=Points[K];
            FVector2D Edge(B.X-A.X,B.Y-A.Y),Delta(X-A.X,Y-A.Y);
            double Fraction=FMath::Clamp((Delta|Edge)/Edge.SizeSquared(),0.,1.);
            if((Delta-Edge*Fraction).SizeSquared()<1.e-8) return I+1;
            if((A.Y>Y)!=(B.Y>Y) && X<A.X+Edge.X*(Y-A.Y)/Edge.Y) Within=!Within;
        }
        if(Within && Cut.Depth && FMath::Abs(Z-Cut.Depth)<.0001) return I+1;
    }
    return 0;
}
// UE's dynamic meshes use clockwise triangles. Bake a closed profile once
// per operation and rotate each cutter into the coordinate frame of its face.
bool Make(Geo& G,const WoodPlan& P,double Units,V Offset){
    bool Complex=false;
    for(const auto& Cut:P.Cuts) if(Cut.Side || Cut.Kind==Shape::Polygon) Complex=true;
    if(!Complex) return MakeFlat(G,P,Units,Offset);
    const double W=P.Base.W,H=P.Base.H,T=P.Thickness;
    auto Prism=[&](FDynamicMesh3& Mesh,const WoodPlan& Profile,auto Map){
        const auto& S=Profile.Base;
        Geo Raw;
        if(!MakeFlat(Raw,Profile,1.,V(S.W*.5+S.X,S.H*.5+S.Y,0.))) return false;
        TMap<V,int> Id;
        auto Index=[&](int I){
            V Pt=Map(Raw.Points[Raw.Indices[I]]);
            if(auto* Prev=Id.Find(Pt)) return *Prev;
            int Vertex=Mesh.AppendVertex(Pt);
            Id.Add(Pt,Vertex);return Vertex;
        };
        V O=Map(V::ZeroVector),X=Map(V(1,0,0))-O,Y=Map(V(0,1,0))-O,Z=Map(V(0,0,1))-O;
        bool Reverse=((X^Y)|Z)<0;
        for(int I=0;I<Raw.Indices.Num();I+=3){
            int A=Index(I),B=Index(I+1),D=Index(I+2);
            if(Reverse) Swap(B,D);
            if(Mesh.AppendTriangle(A,B,D)<0) return false;
        }
        return Mesh.IsClosed();
    };
    auto Invalid=[&](int Side,const TCHAR* Reason){
        UE_LOG(LogTemp,Display,TEXT("Wood shape rejected on face %d (%s)"),Side,Reason);
        return false;
    };
    FDynamicMesh3 Solid;
    // Build all supported top pockets directly in the constrained profile.
    // A through circle then shares exact vertices with both caps and avoids
    // coplanar slivers where its wall crosses a triangulation diagonal.
    auto Flat=[](const Shape& S){return !S.Side && S.Kind!=Shape::Polygon;};
    WoodPlan Foundation{P.Base,P.Thickness,{}};
    for(auto& Cut:P.Cuts) if(Flat(Cut)) Foundation.Cuts.push_back(Cut);
    if(!Prism(Solid,Foundation,[&](V Q){return V(Q.X-P.Base.X,Q.Y-P.Base.Y,Q.Z);})) return Invalid(-1,TEXT("extrusion"));
    auto Volume=[](const FDynamicMesh3& Mesh){
        double Sum=0.;
        for(auto Id:Mesh.TriangleIndicesItr()){
            V A,B,D;Mesh.GetTriVertices(Id,A,B,D);Sum+=(A|(D^B));
        }
        return Sum/6.;
    };
    double Before=Volume(Solid);
    for(auto& Cut:P.Cuts){
        if(Flat(Cut)) continue;
        FDynamicMesh3 Cutter,Result;
        const double Reach=Cut.Depth?Cut.Depth:P.FaceDepth(Cut.Side)+1.;
        auto Project=[&](V Q){
            return CutPoint(P,Cut.Side,Q.X,Q.Y,Q.Z*(Reach+1.)-1.);
        };
        Shape Tool=Cut; Tool.Side=Tool.Depth=0;
        if(!Prism(Cutter,WoodPlan{Tool,1,{}},Project)) return Invalid(Cut.Side,TEXT("cutter"));
        FMeshBoolean Op(&Solid,&Cutter,&Result,FMeshBoolean::EBooleanOp::Difference);
        bool Done=Op.Compute();
        if(!Done || !Result.IsClosed() || !Result.TriangleCount()){
            UE_LOG(LogTemp,Display,TEXT("Boolean returned %d, closed %d, triangles %d"),Done,Result.IsClosed(),Result.TriangleCount());
            return Invalid(Cut.Side,TEXT("boolean"));
        }
        const double After=Volume(Result);
        if(After<=0. || After>=Before-.0001){
            UE_LOG(LogTemp,Display,TEXT("Boolean volume %.3f to %.3f"),Before,After);
            return Invalid(Cut.Side,TEXT("volume"));
        }
        Before=After; Solid=MoveTemp(Result);
    }
    G.Scale=FMath::Max(1.,580.*Units);
    const V Zero=Offset-V(W*.5,H*.5,0.)*Units;
    for(auto Id:Solid.TriangleIndicesItr()){
        V A,B,D;Solid.GetTriVertices(Id,A,B,D);
        auto Outside=[&](V Q){return Q.Z<.001 || Q.Z>T-.001 || Q.X<.001 || Q.Y<.001 || Q.X>W-.001 || Q.Y>H-.001;};
        G.Tri(Zero+A*Units,Zero+D*Units,Zero+B*Units,Outside((A+B+D)/3.)?C::White:C(.54,.36,.23));
    }
    return true;
}

}

namespace WoodSurface {
// Sweep transverse strips through the actual profile vertices. At a given
// X/Y cell each cut removes a Z interval, leaving the material on BOTH sides.
void Remainder(Geo& G,const WoodObject& Data,double Unit,V Shift,double SectionX=0.){
    struct Boundary{double A,B;int Cut;};
    const auto& S=Data.Size;
    std::vector<double> Y{0.,double(S.Width)};
    std::vector<std::vector<Dot2>> Loops;
    if(S.Round) for(int I=1;I<48;I++) Y.push_back(.5*S.Width*(1.-cos(PI*I/48.)));
    for(const auto& Pocket:Data.Pockets){
        Loops.push_back(Pocket.Points());
        for(auto Pt:Loops.back()) Y.push_back(Pt.Y);
    }
    // Two profiles on different levels can cross in plan. Add a strip at
    // every crossing so boundary order is constant throughout each strip.
    struct Edge2 {double X,Y,End,Slope;};
    std::vector<Edge2> Edges;
    if(SectionX>0) Edges.push_back({SectionX,0.,double(S.Width),0.});
    for(const auto& Loop:Loops) for(size_t I=0;I<Loop.size();I++){
        Dot2 U=Loop[I],W=Loop[(I+1)%Loop.size()];
        if(U.Y==W.Y) continue;
        if(U.Y>W.Y) std::swap(U,W);
        double Slope=double(W.X-U.X)/(W.Y-U.Y);
        for(auto& Other:Edges){
            if(Other.Y>=W.Y || U.Y>=Other.End || FMath::Abs(Slope-Other.Slope)<1.e-10) continue;
            const double Level=U.Y+(Other.X+(U.Y-Other.Y)*Other.Slope-U.X)/(Slope-Other.Slope);
            if(Level>U.Y && Level<W.Y && Level>Other.Y && Level<Other.End) Y.push_back(Level);
        }
        Edges.push_back({double(U.X),double(U.Y),double(W.Y),Slope});
    }
    std::sort(Y.begin(),Y.end());
    Y.erase(std::unique(Y.begin(),Y.end(),[](double A,double B){return FMath::Abs(A-B)<.00001;}),Y.end());
    G.Scale=580.*Unit;
    auto Cap=[&](double Span){
        const double R=S.Depth*.5;
        return S.Round?sqrt(FMath::Max(0.,R*R-FMath::Square(Span-R))):R;
    };
    for(size_t I=1;I<Y.size();I++){
        const double A=Y[I-1],B=Y[I];
        std::vector<Boundary> Lines{{0.,0.,-1},{double(S.Length),double(S.Length),-1}};
        for(int K=0;K<int(Loops.size());K++){
            const auto& Points=Loops[K];
            for(size_t J=0;J<Points.size();J++){
                auto U=Points[J],V2=Points[(J+1)%Points.size()];
                if(U.Y>V2.Y) std::swap(U,V2);
                if(U.Y>(A+B)*.5 || V2.Y<(A+B)*.5 || U.Y==V2.Y) continue;
                auto X=[&](double H){return U.X+(H-U.Y)*(V2.X-U.X)/(V2.Y-U.Y);};
                Lines.push_back({X(A),X(B),K});
            }
        }
        std::sort(Lines.begin(),Lines.end(),[](auto L,auto R){return L.A+L.B<R.A+R.B;});
        std::vector<int> Inside;
        for(size_t J=0;J+1<Lines.size();J++){
            auto L=Lines[J],R=Lines[J+1];
            if(L.Cut>=0){
                auto It=std::find(Inside.begin(),Inside.end(),L.Cut);
                if(It==Inside.end()){
                    Inside.push_back(L.Cut);
                    std::sort(Inside.begin(),Inside.end(),[&](int U,int W){return Data.Pockets[U].Top<Data.Pockets[W].Top;});
                }else Inside.erase(It);
            }
            if(SectionX>0){
                L.A=FMath::Max(SectionX,L.A);L.B=FMath::Max(SectionX,L.B);
                R.A=FMath::Max(SectionX,R.A);R.B=FMath::Max(SectionX,R.B);
            }
            if(R.A+R.B-L.A-L.B<.0001) continue;
            auto At=[&](double X,double Span,double Z){
                return Shift+V(X-.5*S.Length,Span-.5*S.Width,Z)*Unit;
            };
            auto Prism=[&](double HighA,double HighB,double LowA,double LowB,bool Outside){
                if(HighA+HighB<=LowA+LowB+.00001) return;
                V Roof[]={At(L.A,A,HighA),At(R.A,A,HighA),At(R.B,B,HighB),At(L.B,B,HighB)};
                V Floor[]={At(L.A,A,LowA),At(R.A,A,LowA),At(R.B,B,LowB),At(L.B,B,LowB)};
                C Tone=Outside?C(.9,.77,.56):C(.51,.32,.19);
                G.Tri(Roof[0],Roof[1],Roof[2],Tone); G.Tri(Roof[0],Roof[2],Roof[3],Tone);
                G.Tri(Floor[0],Floor[2],Floor[1],Tone); G.Tri(Floor[0],Floor[3],Floor[2],Tone);
                for(int K=0;K<4;K++){
                    int N=(K+1)%4;
                    G.Tri(Floor[K],Floor[N],Roof[K],C(.75,.52,.37));
                    G.Tri(Floor[N],Roof[N],Roof[K],C(.75,.52,.37));
                }
            };
            double CapA=Cap(A),CapB=Cap(B),HighA=CapA,HighB=CapB;
            bool Outside=true;
            for(int Index:Inside){
                const auto& Cut=Data.Pockets[Index];
                double Z=.5*S.Depth-Cut.Top;
                Prism(HighA,HighB,Z,Z,Outside);
                HighA=HighB=Z-Cut.Depth;
                Outside=false;
            }
            Prism(HighA,HighB,-CapA,-CapB,Outside);
        }
    }
}
}
void AOriginWalker::MakeOffcut(UProceduralMeshComponent* Mesh,int Slot,const WoodObject& Data){
    Geo G;WoodSurface::Remainder(G,Data,33./FMath::Max(Data.Size.Length,Data.Size.Width),V::ZeroVector);
    G.Push(Mesh,Slot,TEXT("cut_wood"));
}

void AOriginWalker::MakePart(UProceduralMeshComponent* Destination,int Slot,const WoodPlan& Plan,double Units,V Offset){
    Geo G;
    if(WoodSurface::Make(G,Plan,Units,Offset)) G.Push(Destination,Slot,TEXT("cut_wood"));
    else Destination->ClearMeshSection(Slot);
}

void AOriginWalker::PrepareCapture(){
    if(!PreviewTexture){
        PreviewTexture=NewObject<UTextureRenderTarget2D>(this);
        PreviewTexture->ClearColor=C(.012,.018,.025,1);
        PreviewTexture->RenderTargetFormat=RTF_RGBA8_SRGB;
        PreviewTexture->InitAutoFormat(1368,852);
        PreviewTexture->UpdateResourceImmediate(true);
        Lens->TextureTarget=PreviewTexture;
        Lens->CaptureSource=ESceneCaptureSource::SCS_FinalColorLDR;
        Lens->PrimitiveRenderMode=ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
        Lens->ShowOnlyComponent(Sample);
        Lens->ShowOnlyComponent(MotorCase);
        Lens->ShowOnlyComponent(MotorShaft);
        Lens->ShowFlags.SetAtmosphere(false);
        Lens->ShowFlags.SetFog(false);
        Lens->ShowFlags.SetMotionBlur(false);
        Lens->ShowFlags.SetBloom(false);
        Lens->ShowFlags.SetGrain(false);
        Lens->ShowFlags.SetLumenReflections(false);
        Lens->ShowFlags.SetLumenGlobalIllumination(false);
        Lens->ShowFlags.SetTemporalAA(false);
        Lens->FOVAngle=32;
        auto& Settings=Lens->PostProcessSettings;
        Settings.bOverride_AutoExposureMethod=true;
        Settings.AutoExposureMethod=AEM_Manual;
        Settings.bOverride_AutoExposureApplyPhysicalCameraExposure=true;
        Settings.AutoExposureApplyPhysicalCameraExposure=false;
        Settings.bOverride_AutoExposureBias=true;
        Settings.AutoExposureBias=1.2;
    }
}

void AOriginWalker::RefreshPreview(bool NewGeometry){
    auto& D=Sketch;
    if(D.Plan.Base.Empty()){D.MeshOK=false; Sample->SetVisibility(false);return;}
    PrepareCapture();
    const V Focus(0,0,6000);
    const auto& Plan=D.Plan;
    const bool Layout=D.Layout();
    const bool ShowCut=Layout && D.View==Joinery::Scene::Extract;
    const auto& B=Plan.Base;
    auto Rotate=[&](V P){
        if(!Layout && Plan.Basis==1) return V(-P.X,-P.Z,-P.Y);
        if(!Layout && Plan.Basis==2) return V(P.Z,-P.X,-P.Y);
        return P;
    };
    const V Dimensions=Layout?V(D.Size.Length,D.Size.Width,D.Size.Depth+(ShowCut?Plan.Thickness+80:0)):
        Rotate(V(B.W,B.H,Plan.Thickness)).GetAbs();
    const double Units=98./Dimensions.Size();D.Unit=Units;
    if(NewGeometry){
        D.Triangles.Reset();D.Sides.Reset();D.CutIDs.Reset();
        Geo G;
        V Offset(0,0,-.5*Plan.Thickness*Units);
        if(ShowCut){
            auto Rest=D.Stock;
            if(!Rest.Extract(Plan,D.Top())){D.View=Joinery::Scene::Position;RefreshPreview(true);return;}
            WoodSurface::Remainder(G,Rest,Units,-Up*((Plan.Thickness+80.)*.5*Units),
                D.Cutaway?B.X+.5*B.W:0.);
            Offset=V(B.X+.5*(B.W-D.Size.Length),B.Y+.5*(B.H-D.Size.Width),
                .5*(D.Size.Depth+80.-Plan.Thickness))*Units;
        }else if(Layout) Offset+=D.Anchor();
        const int First=G.Points.Num();
        D.MeshOK=Plan.Valid({2000,2000,150}) && WoodSurface::Make(G,Plan,Units,Offset);
        if(!D.MeshOK){D.Tell(TEXT("切口没有形成有效实体，试着调整位置或深度"));return;}
        if(!Layout){
            const V Half=V(B.W,B.H,Plan.Thickness)*(.5*Units);
            for(int I=First;I<G.Points.Num();I+=3){
                V Normal=G.Normals[I],P=G.Points[I];
                int Side=-1;
                if(Normal.Z>.99999 && FMath::Abs(P.Z-Half.Z)<.0001) Side=0;
                else if(Normal.Z<-.99999 && FMath::Abs(P.Z+Half.Z)<.0001) Side=1;
                else if(B.Kind!=Shape::Round){
                    if(Normal.Y<-.99999 && FMath::Abs(P.Y+Half.Y)<.0001) Side=2;
                    if(Normal.Y>.99999 && FMath::Abs(P.Y-Half.Y)<.0001) Side=3;
                    if(Normal.X<-.99999 && FMath::Abs(P.X+Half.X)<.0001) Side=4;
                    if(Normal.X>.99999 && FMath::Abs(P.X-Half.X)<.0001) Side=5;
                }
                if(Side<0 && B.Kind==Shape::Polygon && FMath::Abs(Normal.Z)<.001){
                    // Use the actual polygon boundary, not the bounding box,
                    // when picking the inner side of an L or a diagonal edge.
                    V Mid=(P+G.Points[I+1]+G.Points[I+2])/(3.*Units);
                    Mid+=V(B.X+B.W*.5,B.Y+B.H*.5,0.);Mid.Z=0.;
                    for(int J=0;J<int(B.Path.size());J++){
                        auto A=B.Path[J],E=B.Path[(J+1)%B.Path.size()];
                        V Edge(E.X-A.X,E.Y-A.Y,0.),Delta=Mid-V(A.X,A.Y,0.);
                        double U=(Delta|Edge)/Edge.SizeSquared();
                        if(U>0. && U<1. && (Delta-Edge*U).SizeSquared()<1.e-8){Side=J+6;break;}
                    }
                }
                D.Sides.Add(int8(Side));
                V MiddlePoint=(G.Points[I]+G.Points[I+1]+G.Points[I+2])/(3.*Units)+V(B.W*.5,B.H*.5,Plan.Thickness*.5);
                D.CutIDs.Add(Side<0?WoodSurface::FeatureAt(Plan,MiddlePoint):0);
                for(int J=I;J<I+3;J++){
                    G.Points[J]=Rotate(G.Points[J]);D.Triangles.Add(G.Points[J]);
                    G.Normals[J]=Rotate(G.Normals[J]);
                    G.Tangents[J].TangentX=Rotate(G.Tangents[J].TangentX);
                }
            }
        }else if(!ShowCut && !D.Room()){
            for(auto& Color:G.Colors) Color*=C(1.,.17,.13);
        }
        Sample->SetWorldLocation(Focus);
        Sample->SetVisibility(true);
        G.Push(Sample,0,TEXT("cut_wood"));
    }
    if(!D.MeshOK) return;
    const V Out=FRotator(D.Elevation,D.Rotation,0).Vector();
    const FRotator Look=(-Out).Rotation();
    D.Forward=-Out;D.Right=Look.RotateVector(V::RightVector);D.Up=Look.RotateVector(V::UpVector);
    auto Radius=[&](V Dir){return .5*Units*(Dimensions|Dir.GetAbs());};
    const double Aspect=Joinery::Orbit.W/Joinery::Orbit.H;
    const double Distance=(FMath::Max(Radius(D.Right),Radius(D.Up)*Aspect)*4.22+Radius(Out))/D.Zoom;
    D.Eye=Out*FMath::Max(Distance,Radius(Out)+15.);
    D.PixelUnit=2.*D.Eye.Size()*std::tan(16.*PI/180.)/Joinery::Orbit.W;
    D.Eye+=(D.Up*D.ViewShift.Y-D.Right*D.ViewShift.X)*D.PixelUnit;
    if(D.Orthogonal()){
        D.PixelUnit=2.38*FMath::Max(Radius(D.Right),Radius(D.Up)*Aspect)/(Joinery::Orbit.W*D.Zoom);
        D.Eye=Out*190.+(D.Up*D.ViewShift.Y-D.Right*D.ViewShift.X)*D.PixelUnit;
        D.RefreshIn=0.;
        ShadePart();return;
    }
    if(NewGeometry || D.RefreshIn==0.) D.RefreshIn=.085;
    Lens->SetWorldLocationAndRotation(Focus+D.Eye,Look);
    Lens->CaptureScene();
}

bool AOriginWalker::DrawSet(UProceduralMeshComponent* Mesh,int Joined,double Units)const{
    const auto& A=Furniture;
    Geo G;
    const double Shoulder=(A.Height-A.Top.Thickness)*Units;
    if(!WoodSurface::Make(G,A.Top,Units,Up*Shoulder)) return false;
    // Rotate each profiled leg onto its long axis. The cut shoulder meets the
    // underside; the rectangular through tenon finishes flush with the top.
    for(int I=0;I<4;I++){
        const Shape& Slot=A.Holes[I];
        const double Spread=I<Joined?0.:1.;
        V Anchor(Slot.X+.5*Slot.W-.5*A.Length,Slot.Y+.5*Slot.H-.5*A.Breadth,0.);
        Anchor+=V(I&1?60:-60,I&2?54:-54,-(A.Top.Thickness+105))*Spread;
        Anchor*=Units;
        const int First=G.Points.Num();
        if(!WoodSurface::Make(G,A.Leg,Units,V(0.,0.,-.5*A.Leg.Thickness*Units))) return false;
        const FQuat R(V(0,1,0),PI/2);
        for(int J=First;J<G.Points.Num();J++){
            G.Points[J]=Anchor+Up*(.5*Shoulder)+R.RotateVector(G.Points[J]);
            G.Normals[J]=R.RotateVector(G.Normals[J]);
            G.Tangents[J].TangentX=R.RotateVector(G.Tangents[J].TangentX);
            G.Colors[J]*=C(.78,.64,.51);
        }
        const V PinCentre=Anchor+Up*(Shoulder+(A.Top.Thickness*.5+.18)*Units);
        Box(G,PinCentre,V(Slot.W*.5,Slot.H*.5,A.Top.Thickness*.5+.18)*Units,
            I==Joined?C(1.,.76,.22):C(.40,.31,.19));
    }
    G.Push(Mesh,0,TEXT("cut_wood"));
    return true;
}

void AOriginWalker::InspectSet(bool Rebuild){
    auto& Page=Pocket;
    if(Page.Issue!=FitIssue::Ok) return;
    PrepareCapture();
    const V Focus(0,0,6000);
    const auto& A=Furniture;
    const double Gap=Page.Joined==4?0.:A.Top.Thickness+105;
    const double Unit=100./FMath::Max(A.Length,A.Height);
    if(Rebuild){
        if(!DrawSet(Sample,Page.Joined,Unit)){Page.Issue=FitIssue::Clash;return;}
        Sample->SetWorldLocation(Focus-Up*((A.Height-Gap)*.5*Unit));
        Sample->SetVisibility(true);
    }
    V Out=FRotator(Page.Pitch,Page.Angle,0).Vector();
    FRotator Look=(-Out).Rotation();
    auto Radius=[&](V D){
        return .5*Unit*((A.Length+(Gap?100.:0.))*FMath::Abs(D.X)+
            (A.Breadth+(Gap?88.:0.))*FMath::Abs(D.Y)+(A.Height+Gap)*FMath::Abs(D.Z));
    };
    const double D=FMath::Max(Radius(Look.RotateVector(V::RightVector)),
        Radius(Look.RotateVector(Up))*1.61)*3.79+Radius(Out)*.8;
    Lens->SetWorldLocationAndRotation(Focus+Out*(D/Page.Zoom),Look);
    Lens->CaptureScene();
}

void AOriginWalker::CaptureIcons(){
    if(!IconSheet){
        IconSheet=NewObject<UTextureRenderTarget2D>(this);
        IconSheet->RenderTargetFormat=RTF_RGBA8_SRGB;
        IconSheet->InitAutoFormat(1536,960);
        IconSheet->UpdateResourceImmediate(true);
        IconCamera->TextureTarget=IconSheet;
        IconCamera->CaptureSource=ESceneCaptureSource::SCS_FinalColorLDR;
        IconCamera->PrimitiveRenderMode=ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
        IconCamera->ShowOnlyComponent(Album);
        IconCamera->ProjectionType=ECameraProjectionMode::Orthographic;
        IconCamera->OrthoWidth=512.f;
        IconCamera->ShowFlags.SetAtmosphere(false);
        IconCamera->ShowFlags.SetFog(false);
        IconCamera->ShowFlags.SetBloom(false);
        IconCamera->ShowFlags.SetGrain(false);
        IconCamera->ShowFlags.SetMotionBlur(false);
        IconCamera->ShowFlags.SetTemporalAA(false);
        IconCamera->ShowFlags.SetLumenReflections(false);
        IconCamera->ShowFlags.SetLumenGlobalIllumination(false);
        auto& PP=IconCamera->PostProcessSettings;
        PP.bOverride_AutoExposureMethod=true;PP.AutoExposureMethod=AEM_Manual;
        PP.bOverride_AutoExposureApplyPhysicalCameraExposure=true;PP.AutoExposureApplyPhysicalCameraExposure=false;
        PP.bOverride_AutoExposureBias=true;PP.AutoExposureBias=1.66;
    }
    Album->ClearAllMeshSections();
    Album->SetVisibility(true);
    const V Focus(0,0,8000);
    Album->SetWorldLocationAndRotation(Focus,FRotator(0,180,0));
    IconCamera->SetWorldLocationAndRotation(Focus-V(0,400,0),FRotator(0,90,0));
    int SectionIndex=0;
    auto Render=[&](int Cell,Item Type,const WoodObject& Data){
        if(Type==Empty) return;
        const V Centre((Cell%4-1.5)*128,0,(1.5-Cell/4)*80);
        auto Fit=[&](Geo& G,FQuat R,FBox& Bounds,bool Measure){
            if(Measure){
                for(auto P:G.Points) Bounds+=R.RotateVector(P);
                return;
            }
            V Dim=Bounds.GetSize();
            const double Scale=FMath::Min(105./FMath::Max(1.,Dim.X),57./FMath::Max(1.,Dim.Z));
            for(int I=0;I<G.Points.Num();I++){
                G.Points[I]=Centre+(R.RotateVector(G.Points[I])-Bounds.GetCenter())*Scale;
                G.Normals[I]=R.RotateVector(G.Normals[I]);
                G.Tangents[I].TangentX=R.RotateVector(G.Tangents[I].TangentX);
            }
        };
        FBox Bounds(ForceInit);
        if(Type==Hatchet || Type==Shovel || Type==Clay){
            auto* Source=Type==Hatchet?Axe.Get():Type==Shovel?Spade.Get():WorkingClay.Get();
            FQuat R=(Type==Hatchet?FRotator(-53,12,0):Type==Shovel?FRotator(22,0,57):FRotator(20,0,0)).Quaternion();
            TArray<Geo> PiecesOfTool;
            PiecesOfTool.SetNum(Source->GetNumSections());
            for(int S=0;S<Source->GetNumSections();S++){
                FProcMeshSection* Original=Source->GetProcMeshSection(S);
                if(!Original) continue;
                auto& G=PiecesOfTool[S];
                for(const auto& Vert:Original->ProcVertexBuffer){
                    G.Points.Add(Vert.Position);G.UVs.Add(Vert.UV0);
                    G.Normals.Add(Vert.Normal);G.Tangents.Add(Vert.Tangent);
                    G.Colors.Add(Vert.Color.ReinterpretAsLinear());
                }
                for(uint32 J:Original->ProcIndexBuffer) G.Indices.Add(int(J));
                Fit(G,R,Bounds,true);
            }
            for(int I=0;I<PiecesOfTool.Num();I++){
                auto& Chunk=PiecesOfTool[I];
                if(Chunk.Points.IsEmpty()) continue;
                Fit(Chunk,R,Bounds,false);
                // Vertex colours keep the tool edge legible at thumbnail size.
                if(Type!=Clay){
                    for(auto& Tint:Chunk.Colors) Tint*=I==0?C(.81,.58,.30):I==1?C(.83,.92,1.):C(.36,.21,.12);
                }
                Album->SetMaterial(SectionIndex,Chips->GetMaterial(0));
                Chunk.Push(Album,SectionIndex++);
            }
            return;
        }
        Geo G;
        const TCHAR* Mat=nullptr;
        FQuat Pose=FRotator(0,0,39).Quaternion()*FRotator(0,26,0).Quaternion();
        switch(Type){
        case Offcut:{
            const auto& Last=Data.Pockets;
            const double Plane=Last.empty()?0.:Last.back().X+.5*Last.back().W;
            WoodSurface::Remainder(G,Data,.1,V::ZeroVector,Plane);
            Pose=FRotator(0,0,18).Quaternion()*FRotator(0,-54,0).Quaternion();
            Mat=TEXT("cut_wood");break;
        }
        case Part:
            if(!WoodSurface::Make(G,Longways(Data.Plan),.1,V::ZeroVector)) return;
            Mat=TEXT("cut_wood");break;
        case Log:{
            const double Radius=Data.Size.Width/20.;
            G.Tube(V(-Data.Size.Length*.05,0,0),V(Data.Size.Length*.05,0,0),Radius*1.1,Radius,C::White,26);
            Mat=TEXT("pine_bark");break;
        }
        case Plank: Box(G,V::ZeroVector,V(40,10,2),C::White);Mat=TEXT("cut_wood");break;
        case Carver:{
            G.Tube(V(-16,0,0),V(0,0,0),1.7,1.45,C(.54,.26,.12),16);
            G.Tube(V(-3,0,0),V(.4,0,0),1.93,1.9,C(.22,.12,.052),10);
            for(double Sign:{-1.,1.}){
                V A(-1,0,-2.3),B(-1,0,2.3),P(15,0,1.4),R(5,Sign*1.15,.2);
                G.Tri(A,R,P,C(.74,.83,.86));G.Tri(B,R,P,C(.37,.44,.49));G.Tri(A,B,R,C(.33,.38,.42));
            }
            break;
        }
        case Slat: Box(G,V::ZeroVector,V(16.4,4.7,1.4),C(.8,.58,.4));Mat=TEXT("cut_wood");break;
        case Crate:
            Box(G,V::ZeroVector,V(15,12,12),C(.6,.41,.3));
            for(double Z:{-10.,10.}) Box(G,Up*Z,V(15.7,12.6,1.5),C::White);
            Mat=TEXT("cut_wood");break;
        case Charcoal: case Ash:
            for(int I=-1;I<=1;I++){
                V P(I*6,0,0);
                G.Tube(P+V(-1,0,-3),P+V(2,0,4+I*2),4,3,Type==Ash?C(.72,.67,.61):C(.065,.08,.11),7);
            }
            break;
        default:
            Box(G,V::ZeroVector,V(14,7,4),Type==Dry?C(.72,.46,.27):Type==Brick?C(.59,.15,.07):C(.42,.18,.11));break;
        }
        Fit(G,Pose,Bounds,true);Fit(G,Pose,Bounds,false);
        if(!Mat) Album->SetMaterial(SectionIndex,Chips->GetMaterial(0));
        G.Push(Album,SectionIndex++,Mat);
    };
    for(int I=0;I<Satchel::PageSize;I++){
        const auto* Row=Pocket.Get(Pocket.Index*Satchel::PageSize+I);
        if(Row) Render(I,Row->Kind,Row->Example);
    }
    Render(12,Pack.Left,Pack.HandWood[0]);
    Render(13,Pack.Right,Pack.HandWood[1]);
    IconCamera->CaptureScene();
}

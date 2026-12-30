// SPDX-License-Identifier: MPL-2.0
#include "Origin.h"
#include "Engine/Texture2D.h"
#include "RHI.h"

using namespace Joinery;
namespace {
FVector DisplayAxis(const Draft& D,FVector P){
    return D.Basis==1?FVector(-P.X,-P.Z,-P.Y):D.Basis==2?FVector(P.Z,-P.X,-P.Y):P;
}
FVector ExtrusionStart(const Draft& D,double Depth){
    auto& Plan=D.Plan;
    FVector Half(Plan.Base.W*.5,Plan.Base.H*.5,Plan.Thickness*.5);
    FVector At=D.Cutting()?WoodSurface::CutPoint(Plan,D.Side,D.Pending.X+D.Pending.W*.5,D.Pending.Y+D.Pending.H*.5,Depth)-Half:
        FVector(0.,0.,Depth-Half.Z);
    return DisplayAxis(D,At)*D.Unit;
}
}
FVector2D Draft::DepthBase()const{return Project(ExtrusionStart(*this,0.));}
FVector2D Draft::DepthDir()const{
    auto Dir=Project(ExtrusionStart(*this,1.))-DepthBase();
    return Dir.SizeSquared()<.0001?FVector2D(0.,-1.):Dir.GetSafeNormal();
}
FVector2D Draft::DepthGrip()const{
    double ValueMM=Cutting() && !Pull?Plan.FaceDepth(Side):Pull;
    auto Pos=DepthBase()+DepthDir()*(FVector2D::Distance(Project(ExtrusionStart(*this,ValueMM)),DepthBase())+68.);
    return {FMath::Clamp(Pos.X,Orbit.X+70.,Orbit.X+Orbit.W-70.),FMath::Clamp(Pos.Y,Orbit.Y+92.,Orbit.Y+Orbit.H-60.)};
}

// Cache a depth-tested shaded-with-edges view of the actual cut mesh. It
// shares projection and triangle IDs with selection. A hidden edge stays
// hidden even through a concave profile. Only camera, geometry or hover
// changes invalidate this texture. The optional wood view uses the scene.
void AOriginWalker::ShadePart(){
    auto& D=Sketch;
    if(!D.MeshOK || D.Triangles.IsEmpty()) return;
    constexpr int W=1460,H=800;
    if(!DrawingTexture){
        DrawingTexture=UTexture2D::CreateTransient(W,H,PF_B8G8R8A8);
        DrawingTexture->SRGB=true;DrawingTexture->Filter=TF_Bilinear;
        DrawingTexture->NeverStream=true;DrawingTexture->UpdateResource();
    }
    using V=FVector;using P=FVector2D;
    const int Total=D.Sides.Num();
    TArray<float> Depth;Depth.SetNumZeroed(W*H);
    TArray<int> Index;Index.Init(-1,W*H);
    TArray<V> Normal;Normal.SetNumUninitialized(Total);
    TArray<FColor> Paint;Paint.SetNumUninitialized(Total);
    const V Sun=(D.Up*.76-D.Forward*.85-D.Right*.47).GetSafeNormal();
    const int Lit=D.Hovered>=0?D.Hovered:D.FaceSelection;
    for(int I=0;I<Total;I++){
        const auto* T=D.Triangles.GetData()+I*3;
        V N=((T[1]-T[0])^(T[2]-T[0])).GetSafeNormal();
        Normal[I]=N;
        if((N|D.Forward)>=0.) continue;
        double Shade=.66+.30*(Sun|N)+.07*(D.Up|N);
        V Color=D.Sides[I]<0?V(163,180,197):V(194,209,222);
        if(D.Previewing() && (!D.Cutting() || D.CutIDs[I]==D.Feature)) Color=V(255,208,91);
        else if(Lit>=0 && D.Sides[I]==Lit) Color=D.Hovered>=0?V(255,179,82):V(102,189,252);
        Color*=Shade;
        Paint[I]=FColor(uint8(FMath::Min(255.,Color.X)),uint8(FMath::Min(255.,Color.Y)),uint8(FMath::Min(255.,Color.Z)));
        auto Screen=[&](V Pt){return (D.Project(Pt)-P(Orbit.X,Orbit.Y))*1.25;};
        P A=Screen(T[0]),B=Screen(T[1]),E=Screen(T[2]);
        const P U=B-A,V2=E-A;
        double Det=P::CrossProduct(U,V2);
        if(FMath::Abs(Det)<.00001) continue;
        const int X0=FMath::Max(0,FMath::FloorToInt(FMath::Min3(A.X,B.X,E.X)));
        const int Y0=FMath::Max(0,FMath::FloorToInt(FMath::Min3(A.Y,B.Y,E.Y)));
        const int X1=FMath::Min(W-1,FMath::CeilToInt(FMath::Max3(A.X,B.X,E.X)));
        const int Y1=FMath::Min(H-1,FMath::CeilToInt(FMath::Max3(A.Y,B.Y,E.Y)));
        // The parallel view has affine depth, including after panning.
        double Z0=128.-(T[0]|D.Forward),Z1=128.-(T[1]|D.Forward),Z2=128.-(T[2]|D.Forward);
        for(int Y=Y0;Y<=Y1;Y++){
            P Delta=P(X0+.5,Y+.5)-A;
            double S=P::CrossProduct(Delta,V2)/Det,R=P::CrossProduct(U,Delta)/Det;
            for(int X=X0;X<=X1;++X,S+=V2.Y/Det,R-=U.Y/Det){
                if(S<-.0000001 || R<-.0000001 || S+R>1.0000001) continue;
                int K=Y*W+X;
                double InvZ=Z0+(Z1-Z0)*S+(Z2-Z0)*R;
                if(InvZ>Depth[K]){Depth[K]=float(InvZ);Index[K]=I;}
            }
        }
    }
    FColor* Pixels=new FColor[W*H];
    for(int Y=0;Y<H;Y++){
        int Light=216+Y*39/H;
        FColor Sky(Light,FMath::Min(255,Light+6),FMath::Min(255,Light+13));
        for(int X=0;X<W;X++){
            int K=Y*W+X,I=Index[K];
            if(I<0){Pixels[K]=Sky;continue;}
            bool Edge=false;
            if(X && X<W-1 && Y && Y<H-1) for(int Offset:{1,-1,W,-W}){
                int J=Index[K+Offset];
                if(I==J) continue;
                if(J<0 || (Normal[I]|Normal[J])<.925 || FMath::Abs(Depth[K]-Depth[K+Offset])>Depth[K]*.025){
                    Edge=true;break;
                }
            }
            Pixels[K]=Edge?(D.Sides[I]==Lit && Lit>=0?FColor(202,97,9):FColor(44,55,68)):Paint[I];
        }
    }
    auto* Region=new FUpdateTextureRegion2D(0,0,0,0,W,H);
    DrawingTexture->UpdateTextureRegions(0,1,Region,W*4,4,reinterpret_cast<uint8*>(Pixels),
        [](uint8* Data,const FUpdateTextureRegion2D* Rect){delete[] reinterpret_cast<FColor*>(Data);delete Rect;});
}

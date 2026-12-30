// SPDX-License-Identifier: MPL-2.0
#include "Origin.h"
#include "GroveGeometry.h"
#include "Camera/CameraComponent.h"

using namespace GroveArt;
using namespace Grove;

namespace {
// Elliptic cross-sections in the hand's local frame, from forearm to fingertips.
void SkinBand(Geo& G,V A,V B,FVector2D R,FVector2D S,C Tint){
    auto Ring=[](V P,FVector2D Radius,double T){return P+V(0,Radius.X*cos(T),Radius.Y*sin(T));};
    for(int K=0;K<18;K++){
        double T=K*PI/9,U=(K+1)*PI/9;
        G.Strip(Ring(A,R,T),Ring(A,R,U),Ring(B,S,T),Ring(B,S,U),Tint,T,U,0,1);
    }
}
void HandMesh(UProceduralMeshComponent* Mesh,double Side){
    Geo Skin,SoilFilm;
    C Hue(.57,.305,.18);
    const V Profile[]={{-31,5.4,4.3},{-12,3.75,2.9},{-4,3.05,2.2},{0,2.96,2.0},{2,3.5,1.86},{5,4.22,1.7},{8,4.14,1.45},{9,4.02,1.28},{10,3.78,.9},{10.5,3.55,.15}};
    for(int I=0;I+1<int(UE_ARRAY_COUNT(Profile));I++){
        V A=Profile[I],B=Profile[I+1];
        SkinBand(Skin,V(A.X,0,0),V(B.X,0,0),{A.Y,A.Z},{B.Y,B.Z},Hue);
    }
    for(int I=0;I<5;I++){
        bool Thumb=I==4;
        const double Lengths[]={7.45,8.15,7.68,6.1,6.5};
        double L=Lengths[I],Y=Side*(I*1.98-3.02),R=Thumb?1.22:(I==3?.88:1.0);
        auto Joint=[&](double F){
            if(Thumb) return V(2.1+L*F,-Side*(2.7+3.35*sin(F*1.6)),-.46-1.2*F);
            return V(8.8+L*F,Y*(1+.36*F),.2-.7*F*F-.82*F*F*F);
        };
        const double Stages[]={0,.18,.36,.45,.6,.7,.84,.91,.97,1};
        const double Width[]={1.09,1,.89,.97,.82,.83,.74,.67,.45,.02};
        for(int K=0;K<9;K++){
            double A=Stages[K],B=Stages[K+1],P=R*Width[K],Q=R*Width[K+1];
            SkinBand(Skin,Joint(A),Joint(B),{P,P*.89},{Q,Q*.89},Hue*(K==2?.93f:1.f));
        }
        SkinBand(Skin,Joint(.726)+Up*(.71*R),Joint(.94)+Up*(.54*R),{R*.51,.12},{R*.44,.1},C(.65,.39,.26));
        for(int K=0;K<7;K++){
            double A=.36+.06*cos(I)+K*.086;
            double P=R*(1.04-.52*(A-.34));
            SkinBand(SoilFilm,Joint(A),Joint(A+.09),{P,P*.94},{P*.95,P*.89},C(.59,.35,.19));
        }
    }
    for(int I=0;I<31;I++){
        double X=4.+5.6*(.5+.5*sin(I*7.8)),Y=3.25*sin(I*43);
        double Z=(1.88-.1*(X-4))*sqrt(1-Y*Y/17.);
        SkinBand(SoilFilm,V(X,Y,Z-.15),V(X+.25+.9*FMath::Abs(cos(I)),Y+.08,Z-.2),{.24,.19},{.09,.18},C(.62,.42,.23));
    }
    Skin.Push(Mesh); SoilFilm.Scale=12;
    SoilFilm.Push(Mesh,1,TEXT("forest_ground_04"));
    Mesh->SetMeshSectionVisible(1,false);
}
}

void AOriginWalker::BuildEquipment(){
    HandMesh(LeftPalm,-1);
    HandMesh(RightPalm,1);
    Geo Handle,Blade,Collar;
    Handle.Scale=32; Blade.Scale=25;
    Handle.Tube(V(-65,0,-16),V(3,0,0),1.8,1.6,C(.84,.65,.42),20);
    for(int K=0;K<7;K++){
        V P(-12+K,0,(-15+K)*.235);
        Collar.Tube(P,P+V(1,0,.24),1.96,1.94,C(.95,.76,.6),16);
    }
    Blade.Tube(V(-6,0,-2),V(7,0,0),1.9,1.1,C(.55,.6,.66),18);
    auto Plate=[](int I,int J){
        double U=I/12.,V1=(J-9)/9.;
        double Width=8.7*(1-.32*pow(U,5));
        return V(22*U+1.9*pow(FMath::Abs(V1),4)*(1-U)-3*V1*V1*U,Width*V1,2.5*V1*V1*(1-.72*U)-2.5*U);
    };
    for(int I=0;I<12;I++)for(int J=0;J<18;J++){
        V A=Plate(I,J),B=Plate(I+1,J),D=Plate(I,J+1),E=Plate(I+1,J+1);
        C Tint=C(.72,.79,.84)*(I==11?1.72f:1.f);
        Blade.Tri(A,B,D,Tint); Blade.Tri(B,E,D,Tint);
        if(I==11) Blade.Tube(B,E,.1,.1,C(1,.96,.95),6);
    }
    Geo Clod;
    Clod.Scale=27;
    auto Chunk=[](double T,double H){
        V P=Rad(T)*cos(H)+Up*sin(H);
        return P*V(7.8,8.,5.7)*(1.+.098*sin(P.X*4.+P.Y*3.6)*cos(P.Z*5.)+.052*sin(8.*P.Y+P.Z));
    };
    for(int I=0;I<32;I++) for(int J=-9;J<9;J++){
        double A=I*PI/16,B=(I+1)*PI/16,H=J*PI/18,U=(J+1)*PI/18;
        C Mud(.98,.366,.134);
        Clod.Tri(Chunk(A,H),Chunk(B,H),Chunk(A,U),Mud);
        Clod.Tri(Chunk(B,H),Chunk(B,U),Chunk(A,U),Mud);
    }
    Clod.Push(WorkingClay,0,TEXT("mossy_rock"));
    WorkingClay->SetVisibility(false);
    Handle.Push(Spade,0,TEXT("fine_grained_wood"));
    Blade.Push(Spade,1,TEXT("dark_rock_02"));
    Collar.Push(Spade,2,TEXT("brown_leather"));
    LeftPalm->SetVisibility(false); RightPalm->SetVisibility(false);
}
void AOriginWalker::AnimateTools(double Dt){
    double T=Stem().State.Age<0?0:(Stem().State.Age<Stem().State.Contact?Stem().State.Age/Stem().State.Contact:1-(Stem().State.Age-Stem().State.Contact)/.36);
    T=T*T*(3-2*T);
    if(Building && Working) T=.83*FMath::Square(sin(Pass*PI*2.));
    V End(Stem().State.Reach-61,0,Stem().State.Lift);
    if(Stem().State.Age>=0 && SplitReach>0.){
        const V EdgePoint=StrokeBase+StrokeAxis.GetSafeNormal()*SplitReach;
        End=View->GetComponentTransform().InverseTransformPosition(ScenePoint(EdgePoint))-V(44,0,-16.3);
    }
    Axe->SetRelativeLocationAndRotation(FMath::Lerp(V(37,-26,-51),End,T),FRotator(-8-82*T,32*(1-T),-5+5*T));
    bool Bare=Pack.Left==Empty && Pack.Right==Empty;
    const double F=Working?pow(sin(Pass*PI),2):0;
    double Aim=Working?FMath::Min(1.,Pass*5):0;
    PullBack=FMath::FInterpTo(PullBack,Aim,Dt,15.);
    Spade->SetRelativeLocationAndRotation(V(47+15*F,26-19*F,-15+8*F),
        FRotator(24-7*F,-22+5*F,-22+22*F));
    if(Intent.Motion){
        if(Intent.Pose.Left.Valid){
            const auto& H=Intent.Pose.Left.Contact;
            Axe->SetWorldLocationAndRotation(ScenePoint(H.TransformPosition(V(-16,0,-44))),H.GetRotation());
        }
        if(Intent.Pose.Right.Valid){
            const auto& H=Intent.Pose.Right.Contact;
            Spade->SetWorldLocationAndRotation(ScenePoint(H.TransformPosition(V(-22,0,2.5))),H.GetRotation());
        }
    }
    const bool Scooping=!Intent.Motion && Working && Digging && Pass>=.66;
    WorkingClay->SetVisibility(Scooping || (Laying && !Intent.Motion));
    const double Lift=FMath::SmoothStep(0.,.34,Pass);
    const double Press=FMath::SmoothStep(.45,.95,Pass);
    const V ClayCentre(42.+6.*Lift+19.*Press,0,-30.+19.*Lift-2.*Press);
    if(Scooping){
        const auto& Shaft=Spade->GetRelativeTransform();
        WorkingClay->SetRelativeLocationAndRotation(Shaft.TransformPosition(V(11,0,1.7)),Shaft.GetRotation());
        WorkingClay->SetRelativeScale3D(V(.97,.8,.64)*FMath::SmoothStep(.66,.76,Pass));
    }else if(Laying && !Intent.Motion){
        WorkingClay->SetRelativeLocationAndRotation(ClayCentre,FRotator(6.*Lift-15.*Press,7,12.*sin(Pass*PI)));
        WorkingClay->SetRelativeScale3D(V(1.+.23*Press,1.+.31*Press,1.-.63*Press));
    }
    Axe->SetVisibility(Pack.Left==Hatchet && (!Intent.Motion || Intent.Pose.Left.Valid));
    Spade->SetVisibility(Pack.Right==Shovel && (!Intent.Motion || Intent.Pose.Right.Valid));
    for(int I=0;I<2;I++){
        auto* Mesh=I?RightPalm.Get():LeftPalm.Get();
        auto* Held=I?HeldRight.Get():HeldLeft.Get();
        Mesh->SetMeshSectionVisible(1,Body.Grime[I]>0);
        if(Intent.Motion){
            const auto& H=I?Intent.Pose.Right:Intent.Pose.Left;
            Mesh->SetVisibility(H.Valid && (I?Pack.Right:Pack.Left)==Empty);
            Held->SetVisibility(H.Valid);
            if(H.Valid){
                auto Palm=H.Palm;
                Palm.SetLocation(ScenePoint(Palm.GetLocation()));
                Mesh->SetWorldTransform(Palm);
                Held->SetWorldTransform(Palm);
            }
        }else{
            Held->SetVisibility(true);
            Held->SetRelativeTransform(FTransform(V(49,I?29:-29,-17)));
            Mesh->SetRelativeScale3D(V::OneVector);
            bool Inspect=Intent.Held(EOriginAction::Inspect);
            Mesh->SetVisibility(Bare && (Working || Inspect || HandLinger>0 || PullBack>.1));
            double Side=I?1.:-1.;
            if(Laying){
                V Wrist=ClayCentre+V(-7.,Side*(10.2+1.7*Press),-2.4+3.3*Press);
                Mesh->SetRelativeLocationAndRotation(Wrist,FRotator(12-19*Press,-Side*8,Side*(66-38*Press)));
                continue;
            }
            double Push=F*((I==WorkSide)==(Pass<.66)?1.:.3);
            double Height=Inspect?-14.:-26.+PullBack*7+HandLinger*8;
            Mesh->SetRelativeLocationAndRotation(V(34+13*Push,Side*(16-9*Push),Height+13*Push),
                FRotator(26-19*Push,-Side*(10+7*Push),-Side*(24-10*Push)));
        }
    }
    Crumbs->SetVisibility(CrumbAge<.29);
    if(CrumbAge<.29){
        Geo Bits; FRandomStream Random(43);
        double S=CrumbAge/.29;
        for(int J=0;J<16;J++){
            V D=Rad(2.4*J);
            V P=CrumbOrigin+D*((1.-S)*Random.FRandRange(10,30));
            P.Z=SoilOffset(P)+S*(1.-S)*Random.FRandRange(15,50);
            double R=Random.FRandRange(.6,2.1)*(1.-S);
            Bits.Tube(P,P+D*R*1.5,R,.5*R,Digging?C(.38,.126,.045):C(.092,.046,.017),5);
        }
        Crumbs->SetRelativeLocation(CrumbOrigin);
        Bits.PushLocal(Crumbs,CrumbOrigin);
    }
}

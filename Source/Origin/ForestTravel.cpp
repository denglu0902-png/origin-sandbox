// SPDX-License-Identifier: MPL-2.0
#include "Origin.h"
#include "GroveGeometry.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundWaveProcedural.h"
#include "Kismet/GameplayStatics.h"

using namespace GroveArt;
namespace {

void ContactNoise(UWorld* World,int Sequence,bool Swing,bool Mud,double Force){
    if(!World || !World->GetAudioDevice().IsValid()) return;
    constexpr int Rate=16000;
    auto* Wave=NewObject<USoundWaveProcedural>();
    Wave->SetSampleRate(Rate);Wave->NumChannels=1;
    Wave->Duration=Swing?.16f:Mud?.23f:.18f;
    FRandomStream Noise(813+Sequence*13);
    TArray<int16> Samples;
    const int Count=int(Rate*Wave->Duration);
    Samples.Reserve(Count);
    double Slow=0.,Rapid=0.;
    const double Pitch=Noise.FRandRange(460.,630.);
    for(int I=0;I<Count;I++){
        const double T=double(I)/Rate,U=double(I)/Count;
        const double N=Noise.FRandRange(-1.,1.);
        Slow+=.08*(N-Slow);Rapid+=.44*(N-Rapid);
        double S=0.;
        if(Swing) S=(Rapid-Slow)*.28*sin(PI*U)*sin(PI*U);
        else{
            const double Touch=exp(-T*32.)+.53*exp(-FMath::Abs(T-.063)*48.);
            S=Touch*(Slow*.64+sin(Pitch*T)*.22+(Mud?.01:.12)*N);
            if(Mud) S+=.25*Slow*sin(PI*U)*sin((T*850+1800)*T);
        }
        Samples.Add(int16(FMath::Clamp(S*Force,-1.,1.)*24000*(1.-U)));
    }
    Wave->QueueAudio(reinterpret_cast<const uint8*>(Samples.GetData()),Samples.Num()*sizeof(int16));
    if(auto* Voice=UGameplayStatics::SpawnSound2D(World,Wave)) Voice->StopDelayed(Wave->Duration);
}
}
double AOriginWalker::CarryKg()const{
    double Kg=Hauling && !Transit.Box.Wheels?Transit.Box.Gross():0.;
    for(int I=1;I<Grove::ItemCount;I++){
        const auto Kind=Grove::Item(I);
        const auto& Group=Pack.Lumber[I];
        for(const auto& W:Group) Kg+=Grove::ItemKg(Kind,&W);
        Kg+=Grove::ItemKg(Kind)*FMath::Max(0,Pack.Bag[I]-int(Group.size()));
    }
    for(int I=0;I<2;I++){
        const auto Kind=I?Pack.Right:Pack.Left;
        Kg+=Grove::ItemKg(Kind,&Pack.HandWood[I]);
    }
    return Kg;
}
double AOriginWalker::Pace()const{
    const double PaceFactor=!Hauling?1.:Transit.Box.Wheels?.94-.36*Transit.Box.Net()/Grove::Freight::MaxKg:.84;
    return Grove::Land::Slower(CarryKg())*PaceFactor;
}
void AOriginWalker::Footfall(V P,double Distance){
    StepTravel+=FMath::Min(19.,Distance);
    if(StepTravel<77.) return;
    StepTravel-=77.;
    const FIntPoint Foot(FMath::RoundToInt(P.X/Grove::Land::Grid),FMath::RoundToInt(P.Y/Grove::Land::Grid));
    const bool Mud=Grove::Terrain::Richness(P.X,P.Y)>.1 || Soil.Height(P.X,P.Y)<-2. ||
        Grove::Land::RedClay(Foot.X,Foot.Y) || Dents.FindRef(Foot)<-2.f;
    ContactNoise(GetWorld(),++StepIndex,false,Mud,.55+(1.-Pace())*.55);
}
void AOriginWalker::SwingSound(){
    ContactNoise(GetWorld(),++StepIndex,true,false,1.);
}

bool AOriginWalker::SafeFeet(V P,double TopLimit)const{
    if(CargoNear(P,18.) || TreeNear(P,19.) || TableCovers(P,18.)) return false;
    for(int Id:LocalProps){
        const auto& O=Objects[Id];
        if((O.Desk || O.Roof()>TopLimit || O.Model.Top.IsEmpty()) && O.Covers(P,18.)) return false;
    }
    bool Blocked=false;
    Masonry.Nearby(Grove::ClayField::Snap(P.X,P.Y),3,[&](Grove::Spot Cell,int H){
        const V Q=SpotPosition(Cell);
        if((Q-P).SizeSquared2D()<31.*31. && (Q.Z+H*Grove::ClayField::Rise>TopLimit || Masonry.Locked(Cell))) Blocked=true;
    });
    if(Blocked) return false;
    for(const auto& T:Stems) if(T.Live && T.Landed()){
        for(const auto& Sec:T.Pieces) if(!Sec.Taken){
            double Along;
            const double Dist=T.Range(P,Sec,Along),R=T.Radius(Along);
            if(R>16. && Dist<R+16.) return false;
        }
    }
    return true;
}
V AOriginWalker::SafeStart(V P)const{
    double Deck=0.;
    if(PlatformAt(P,P.Z-120.+.1,Deck)>=0 && SafeFeet(P,Deck+.01)){
        P.Z=Deck+164.;return P;
    }
    if(!SafeFeet(P)){
        for(double R=32.;R<768.;R+=32.) for(int I=0;I<24;I++){
            V Q=P+R*Rad(PI*I/12.);
            if(SafeFeet(Q)){Q.Z=SoilOffset(Q)+164.;return Q;}
        }
        P=V(-120,0,164.);
    }
    P.Z=SoilOffset(P)+164.;
    return P;
}
void AOriginWalker::WalkAround(V& P,V From)const{
    auto Avoid=[&](V Centre,double R){
        V D=P-Centre;D.Z=0.;
        if(D.SizeSquared2D()>=R*R) return;
        if(D.IsNearlyZero()) D=(From-Centre).GetSafeNormal2D();
        if(D.IsNearlyZero()) D=V::ForwardVector;
        P=Centre+D.GetSafeNormal2D()*R;
    };
    for(int PassId=0;PassId<2;PassId++){
        for(const auto& T:Stems) if(T.Live){
            Avoid(T.Base,T.State.Pine.Radius+20.);
            for(auto& Segment:T.Pieces) if(!Segment.Taken){
                double S;
                T.Range(P,Segment,S);
                double R=T.Radius(S);
                if(R>16.) Avoid(T.Base+T.Along()*(64.+S),R+17.);
            }
        }
        Masonry.Nearby(Grove::ClayField::Snap(P.X,P.Y),3,[&](Grove::Spot Cell,int H){
            const V Q=SpotPosition(Cell);
            if(Q.Z+H*Grove::ClayField::Rise>FootPlane+(Airborne?.02:StepHeight) || Masonry.Locked(Cell)) Avoid(Q,32.);
        });
        AvoidBench(P);
    }
    double MaxZ=FootPlane+(Airborne?.02:StepHeight);
    if(!SafeFeet(P,MaxZ) && SafeFeet(From,MaxZ)) P=From;
}

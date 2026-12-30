// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "Wood.h"
#include <array>
#include <cstdint>

namespace Grove::Fracture {
// Cohesive strip approximation. The long axis of the blank stands in for
// missing growth-ring scans. Adjacent fibres share load when a bond fails.
// All band positions are in stock millimetres and independent of map origin.
struct FibreBreak {
    static constexpr int Max=18;
    int Count=0;
    std::array<int,Max> Offset{},Order{};
    std::array<double,Max> FailedAt{};
    double Seconds=0.;
};
inline FibreBreak Tear(int Length,int Width,int Thick,int Split,double Overload=1.){
    FibreBreak R;
    const int Pull=std::min({(Length-Split)/3,Split/3,std::max(3,Thick*2),std::max(3,Width/3),72});
    if(Pull<2 || Width<12) return R;
    const int N=R.Count=std::clamp(Width/6,4,FibreBreak::Max);
    // Spatially correlated early/late wood and short-scale fibre variation.
    std::uint32_t Seed=0xa8f5u+std::uint32_t(Length*251+Width*101+Thick*193+Split);
    auto Noise=[&](){Seed=1664525u*Seed+1013904223u;return double(Seed>>8)/16777216.;};
    double Strength[FibreBreak::Max]{},Load[FibreBreak::Max]{},Grain[FibreBreak::Max]{};
    const double Bias=Noise()-.5;
    const double Drive=std::clamp(Overload,1.,8.);
    for(int I=0;I<N;++I){
        const double Y=(I+.5)/N;
        Grain[I]=.62*std::sin(5.*Y+Bias*7.)+.38*(2.*Noise()-1.);
        Strength[I]=.77+.3*Noise()+.12*Grain[I];
        Load[I]=Drive*(1.+Bias*(Y-.5));
    }
    for(int Step=0;Step<N;Step++){
        int Weak=-1;double Ratio=0.;
        for(int I=0;I<N;++I) if(Load[I]>Ratio*Strength[I]){
            Weak=I;Ratio=Load[I]/Strength[I];
        }
        R.Order[Step]=Weak;
        R.Seconds+=.19/(N*std::sqrt(Ratio));
        R.FailedAt[Weak]=R.Seconds;
        int A=Weak-1,B=Weak+1;
        while(A>=0 && !Load[A]) --A;
        while(B<N && !Load[B]) ++B;
        const double Transfer=Load[Weak]/((A>=0 && B<N)?2.:1.);
        if(A>=0) Load[A]+=Transfer;
        if(B<N) Load[B]+=Transfer;
        // Fibre bridges pull out further under slow separation. Short
        // brittle splinters appear at larger overloads.
        const double Tail=(.32+.68*double(Step+1)/N)/std::sqrt(Drive);
        const double BiasAlong=(A<0?1.:B>=N?-1.:Noise()<.5?-1.:1.);
        R.Offset[Weak]=int(std::lround(Pull*std::clamp(.42*Grain[Weak]+BiasAlong*Tail,-1.,1.)));
        Load[Weak]=0.;
    }
    return R;
}
// Both new ends sample the same fracture field in the same material
// coordinates. The perimeter meets the bark and the centre stays closed.
struct EndGrain {
    FibreBreak Bands;
    explicit EndGrain(int Diameter):Bands(Tear(1000,Diameter,30,500,2.8)){}
    double Relief(double Y,double Z)const{
        if(!Bands.Count) return 0.;
        const double P=std::clamp(.5+.49*Y+.018*Z,0.,.999);
        const int I=int(P*Bands.Count);
        return Bands.Offset[I]*.037+.22*std::sin(Y*27.+Z*11.)+.11*std::sin(32.*Z);
    }
};
// A broken length is still an ordinary editable wood profile. Only commit
// a pair if both halves are legal and together contain all the original wood.
inline bool Divide(const WoodPlan& Source,double Fraction,std::array<WoodPlan,2>& Parts,double Overload=1.){
    const auto& S=Source.Base;
    // A narrow upright can be extruded along its length. Split the
    // extrusion there, keeping cap cuts and re-basing side sketches.
    if(Source.Thickness>std::max(S.W,S.H)){
        const int T=Source.Thickness;
        if(T<10) return false;
        const int Want=std::clamp(int(std::lround(T*Fraction)),2,T-2);
        for(int K=0;K<=T;++K){
            const int Split=Want+((K+1)/2)*(K%2?1:-1);
            if(Split<2 || Split>T-2) continue;
            std::array<WoodPlan,2> Pair{Source,Source};
            Pair[0].Thickness=Split;Pair[1].Thickness=T-Split;
            for(auto& P:Pair) P.Cuts.clear();
            bool Across=false;
            for(auto C:Source.Cuts){
                if(C.Side<2){
                    if(!C.Depth){for(auto& P:Pair) P.Cuts.push_back(C);}
                    else Pair[C.Side==0?1:0].Cuts.push_back(C);
                }else if(C.Y+C.H<T-Split) Pair[1].Cuts.push_back(C);
                else if(C.Y>T-Split){C.Move(0,-(T-Split));Pair[0].Cuts.push_back(C);}
                else{Across=true;break;}
            }
            if(Across) continue;
            for(auto& P:Pair) P.Move(-P.Base.X,-P.Base.Y);
            if(!Pair[0].Valid({4000,4000,150}) || !Pair[1].Valid({4000,4000,150})) continue;
            Parts=std::move(Pair);return true;
        }
        return false;
    }
    const bool AlongY=S.H>S.W;
    const int Length=AlongY?S.H:S.W,Width=AlongY?S.W:S.H;
    if(Length<10) return false;
    auto U=[&](Dot2 P){return AlongY?P.Y-S.Y:P.X-S.X;};
    auto XY=[&](int X,int Y){return Dot2{S.X+(AlongY?Y:X),S.Y+(AlongY?X:Y)};};
    auto Outline=S.Points();
    auto Try=[&](int Split,bool Splinters){
        if(Split<5 || Split>Length-5) return false;
        std::vector<Dot2> A,B;
        int Jag=0;
        if(Splinters){
            if(S.Kind!=Shape::Rectangle) return false;
            const auto Fibres=Tear(Length,Width,Source.Thickness,Split,Overload);
            if(!Fibres.Count) return false;
            std::vector<Dot2> Seam;
            for(int I=0;I<Fibres.Count;++I){
                const int X=Split+Fibres.Offset[I];
                const int Y0=Width*I/Fibres.Count,Y1=Width*(I+1)/Fibres.Count;
                Jag=std::max(Jag,std::abs(X-Split));
                // Vary the width of the pulled fibres and taper the ends.
                for(auto Point:{XY(X,Y0),XY(X,Y1-(I+1<Fibres.Count?1:0))}){
                    while(Seam.size()>1 && !Shape::Cross(Seam[Seam.size()-2],Seam.back(),Point)) Seam.pop_back();
                    Seam.push_back(Point);
                }
            }
            A.push_back(XY(0,0));A.insert(A.end(),Seam.begin(),Seam.end());A.push_back(XY(0,Width));
            B.push_back(XY(Length,Width));B.insert(B.end(),Seam.rbegin(),Seam.rend());B.push_back(XY(Length,0));
            if(AlongY){std::reverse(A.begin(),A.end());std::reverse(B.begin(),B.end());}
        }else{
            // A concave outline cut into more than two islands cannot be
            // represented by one profile per half. Reject that cut.
            int Crossings=0;
            for(size_t N=0;N<Outline.size();N++){
                Dot2 L=Outline[N],R=Outline[(N+1)%Outline.size()];
                const int X=U(L)-Split,Y=U(R)-Split;
                if(!X || !Y) return false;
                (X<0?A:B).push_back(L);
                if((X<0)==(Y<0)) continue;
                int DX=X*(R.X-L.X),DY=X*(R.Y-L.Y);
                if(DX%(X-Y) || DY%(X-Y)) return false;
                Dot2 Edge{L.X+DX/(X-Y),L.Y+DY/(X-Y)};
                A.push_back(Edge);B.push_back(Edge);++Crossings;
            }
            if(Crossings!=2) return false;
        }
        std::array<WoodPlan,2> Pair;
        Pair[0].Base=Shape::Outline(A);Pair[1].Base=Shape::Outline(B);
        if(WoodObject::AreaTwice(Pair[0].Base)+WoodObject::AreaTwice(Pair[1].Base)!=WoodObject::AreaTwice(S)) return false;
        for(auto C:Source.Cuts){
            int Start=0,End=0;
            if(C.Side<2){
                Start=AlongY?C.Y-S.Y:C.X-S.X;End=Start+(AlongY?C.H:C.W);
            }else if(C.Side>=6) return false;
            else if((C.Side<4)!=AlongY){Start=C.X;End=C.X+C.W;}
            else{
                const int Depth=C.Depth?C.Depth:Length;
                Start=C.Side%2?Length-Depth:0;End=Start+Depth;
            }
            if(End>=Split-Jag && Start<=Split+Jag) return false;
            auto& P=Pair[Start>Split?1:0];
            if(C.Side>=2){
                // The machined face must keep its original origin and depth.
                if(S.Kind!=Shape::Rectangle || Splinters) return false;
                C.Move(C.Side<4?S.X-P.Base.X:S.Y-P.Base.Y,0);
            }
            P.Cuts.push_back(C);
        }
        for(auto& P:Pair){
            P.Thickness=Source.Thickness;P.Basis=Source.Basis;
            P.Move(-P.Base.X,-P.Base.Y);
            if(!P.Valid({4000,4000,150})) return false;
        }
        Parts=std::move(Pair);return true;
    };
    const int Desired=std::clamp(int(std::lround(Length*Fraction)),Length/5,Length-Length/5);
    for(int K=0;K<=24;K++){
        const int Split=Desired+((K+1)/2)*(K%2?1:-1)*std::max(1,Length/32);
        if(Try(Split,true) || Try(Split,false)) return true;
    }
    return false;
}
// Effective dynamic force divided by static load, based on the energy
// dissipated over a stopping distance. All distances are centimetres.
inline double Shock(double Speed,double Stop,double Gravity){
    return std::clamp(Speed*Speed/(2.*Stop*Gravity),0.,24.);
}
}

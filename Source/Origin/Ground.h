// SPDX-License-Identifier: MPL-2.0
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace Grove {
// Displacements in cm, with shared samples across tile edges. Only changed tiles are uploaded.
struct Terrain {
    static constexpr int Extent=800, Spacing=4, Cells=50, Tiles=8, Width=Tiles*Cells+1;
    std::vector<float> Z=std::vector<float>(Width*Width,0.f);
    // The seam is finite. Packing loose earth changes height, never the amount already mined.
    static constexpr int BankX=-240,BankY=-292;
    std::vector<float> Removed=std::vector<float>(Width*Width,0.f);
    static double Richness(double X,double Y){
        double A=X-BankX,B=Y-BankY;
        if(std::abs(A)>120 || std::abs(B)>100) return 0;
        double R=std::hypot((A+.18*B)/100.,B/82.);
        return std::clamp((1.-R+.057*std::sin(A*.15+B*.076)+.043*std::cos(B*.18-A*.02))*4.5,0.,1.);
    }
    std::array<bool,Tiles*Tiles> Dirty{};
    Terrain(){Dirty.fill(true);}
    static double World(int I){return I*Spacing-Extent;}
    static int Index(double P){return std::clamp(int((P+Extent)/Spacing),0,Width-1);}
    double At(int X,int Y)const{
        return Z[std::clamp(Y,0,Width-1)*Width+std::clamp(X,0,Width-1)];
    }
    double Height(double X,double Y)const{
        if(std::abs(X)>=Extent || std::abs(Y)>=Extent) return 0;
        int A=Index(X),B=Index(Y);
        double U=(X-World(A))/Spacing,V=(Y-World(B))/Spacing;
        double P=At(A+1,B),Q=At(A,B+1);
        return U+V<=1?At(A,B)*(1-U-V)+P*U+Q*V:At(A+1,B+1)*(U+V-1)+P*(1-V)+Q*(1-U);
    }
    void Set(int X,int Y,double H){
        if(X<=0 || Y<=0 || X>=Width-1 || Y>=Width-1) return;
        float& Cell=Z[Y*Width+X];
        if(std::abs(Cell-H)<.00001) return;
        Cell=float(H);
        // Include neighbours whose normal depends on this sample.
        for(int B=(Y-2<0?0:Y-2)/Cells; B<=std::min(Tiles-1,(Y+1)/Cells);B++)
            for(int A=(X-2<0?0:X-2)/Cells; A<=std::min(Tiles-1,(X+1)/Cells);A++)
                Dirty[B*Tiles+A]=true;
    }
    double ClayLeft(int I,int J)const{
        return std::max(0.,32.*Richness(World(I),World(J))-Removed[J*Width+I]);
    }
    template<class IsCovered>
    bool Dig(double X,double Y,bool Apply,IsCovered Covered){
        constexpr double Radius=29.,Scoop=2800.; // cubic cm per gathered portion
        if(Richness(X,Y)<.2 || ClayLeft(Index(X),Index(Y))<.5 || Covered(X,Y)) return false;
        struct Sample {int I,J; double Cut;};
        std::array<Sample,16*16> Samples;
        int Count=0;
        double Available=0;
        for(int J=Index(Y-Radius);J<=Index(Y+Radius);J++)
            for(int I=Index(X-Radius);I<=Index(X+Radius);I++){
                double DX=World(I)-X,DY=World(J)-Y;
                double F=1.-(DX*DX+DY*DY)/(Radius*Radius);
                if(F<=0 || Covered(World(I),World(J))) continue;
                double Cut=std::min({3.9*F*F,ClayLeft(I,J),At(I,J)+40.});
                if(Cut<=0) continue;
                Available+=Cut*Spacing*Spacing;
                if(!Apply && Available>=Scoop) return true;
                Samples[Count++]={I,J,Cut};
            }
        if(Available<Scoop) return false;
        for(int K=0;K<Count;K++){
            auto [I,J,Cut]=Samples[K];
            double Depth=Cut*Scoop/Available;
            Removed[J*Width+I]+=float(Depth);
            Set(I,J,At(I,J)-Depth);
        }
        return true;
    }
    void Fall(double DX,double DY,double Length,double Base,double Tip,double StartX=0.,double StartY=0.){
        const double X=StartX+64*DX,Y=StartY+64*DY,EndX=X+Length*DX,EndY=Y+Length*DY;
        const double Margin=Base+16;
        for(int J=Index(std::min(Y,EndY)-Margin);J<=Index(std::max(Y,EndY)+Margin)+1 && J<Width;J++)
            for(int I=Index(std::min(X,EndX)-Margin);I<=Index(std::max(X,EndX)+Margin)+1 && I<Width;I++){
                double U=World(I)-X,V=World(J)-Y;
                double S=std::clamp(U*DX+V*DY,0.,Length),T=S/Length;
                double R=Base+(Tip-Base)*T;
                double D=std::hypot(U-DX*S,V-DY*S);
                if(D>R+14) continue;
                double Depth=R*(.27+.12*T);
                double Press=R-std::sqrt(std::max(0.,R*R-D*D))-Depth;
                double Edge=std::sqrt(Depth*(2*R-Depth));
                double Rim=std::clamp(1.-std::abs(D-Edge-6)/7.,0.,1.);
                double Old=At(I,J);
                // On raised soil the contact depth is relative to the slope.
                // Preserve any deeper hole rather than filling it with a trunk.
                if(Press<0) Set(I,J,std::min(Old,std::max(0.,Old)+Press));
                else if(Old>=0 && Rim>0) Set(I,J,std::max(Old,Rim*Rim*Depth*.32*(1+.21*std::sin(S*.21))));
            }
    }
    // A pass levels only a local patch. Probe uses the same eligibility checks as Apply.
    template<class IsCovered>
    bool Level(double X,double Y,bool Spade,bool Apply,IsCovered Covered){
        const double Radius=Spade?55.:36.,Amount=Spade?5.8:2.65;
        bool Changed=false;
        if(Covered(X,Y)) return false;
        for(int J=Index(Y-Radius);J<=Index(Y+Radius);J++)
            for(int I=Index(X-Radius);I<=Index(X+Radius);I++){
                const double H=At(I,J);
                if(H==0) continue;
                double D=std::hypot(World(I)-X,World(J)-Y);
                if(D>=Radius || Covered(World(I),World(J))) continue;
                if(!Apply) return true;
                double Weight=std::clamp((1.-D/Radius)*2.6,0.,1.);
                double Remainder=std::abs(H)-Amount*Weight*(H>0?.43:1.);
                Set(I,J,Remainder<.05?0.:std::copysign(Remainder,H));
                Changed=true;
            }
        return Changed;
    }
};

struct Effort {
    double Capacity=100,Cost=10,Delay=1.4,Recovery=15;
    double Energy=100,Wait=0,Grime[2]={};
    bool Ready()const{return Energy>=Cost;}
    bool Spend(int Hand){
        if(!Ready()) return false;
        Energy-=Cost; Wait=Delay;
        Grime[Hand]=std::min(1.,Grime[Hand]+.24);
        return true;
    }
    void Rest(double Dt){
        double Resume=std::max(0.,Dt-Wait);
        Wait=std::max(0.,Wait-Dt);
        Energy=std::min(Capacity,Energy+Recovery*Resume);
    }
};
}

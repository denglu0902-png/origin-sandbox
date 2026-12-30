// SPDX-License-Identifier: MPL-2.0
#pragma once
#include <algorithm>
#include <cmath>

namespace Grove {
// Playing time, never wall time. A real second advances one game minute.
// Bounded weather intervals are shared by machines and lazy ground items.
enum class Weather {Clear,Rain,Wind};
struct WorldTime {
    double Seconds=0.;
    static constexpr double Cycle=240.;
    static constexpr double MaxSeconds=1.e10;
    static Weather At(double T){
        const double P=std::fmod(T,Cycle);
        return P<120.?Weather::Clear:P<150.?Weather::Rain:Weather::Wind;
    }
    static double Next(double T){
        const double P=std::fmod(T,Cycle);
        return T-P+(P<120.?120.:P<150.?150.:Cycle);
    }
    Weather Current()const{return At(Seconds);}
    int Day()const{return 1+int((Seconds+480.)/1440.);}
    int Minute()const{return int(std::fmod(Seconds+480.,1440.));}
    template<class Visit>
    static void Intervals(double Start,double End,Visit Tick){
        while(Start<End){
            const double Stop=std::min(End,Next(Start));
            Tick(At(Start),Stop-Start);
            Start=Stop;
        }
    }
    template<class Visit>
    void Advance(double Dt,Visit Tick){
        if(!(Dt>0.) || !std::isfinite(Dt)) return;
        const double End=std::min(MaxSeconds,Seconds+Dt);
        Intervals(Seconds,End,Tick);
        Seconds=End;
    }
    // Moisture in percent, a gameplay approximation for unprocessed logs.
    // The driest bound is reached from any initial value after two full
    // cycles aligned to phase zero. Avoid updating inactive regions per tick.
    static constexpr double Fresh=35.;
    double Exposed(double Since,double Value=Fresh)const{
        Since=std::max(Since,Seconds-3.*Cycle);
        Intervals(Since,Seconds,[&](Weather State,double Dt){
            const double Rate=State==Weather::Rain?.7:State==Weather::Wind?-.30:-.18;
            Value=std::clamp(Value+Rate*Dt,12.,65.);
        });
        return Value;
    }
};
}

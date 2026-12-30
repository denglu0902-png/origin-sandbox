// SPDX-License-Identifier: MPL-2.0
#pragma once
#include <algorithm>
#include <cmath>

// SI internally. No UI, meshes or input devices in the torque calculation.
namespace MotorLab {
struct Plate {
    double Volts=0.,FreeRPM=0.,RatedRPM=0.,RatedNm=0.,Inertia=0.;
    bool Valid() const {
        return Volts>=.1 && Volts<=2000. && FreeRPM>=1. && FreeRPM<=120000. &&
            RatedRPM>0. && RatedRPM<=FreeRPM*.999 && RatedNm>0. && RatedNm<=1.e5 &&
            Inertia>=1.e-9 && Inertia<=1.e5;
    }
    double StallNm()const{return RatedNm/(1.-RatedRPM/FreeRPM);}
    double FreeRad()const{return FreeRPM*.10471975511965977;}
    double Slowdown()const{return std::ceil(FreeRPM/60.);}
};
struct Drive {
    double Omega=0.,PreviewAngle=0.;
    double RPM()const{return Omega*9.54929658551372;}
    // A constant opposing load cannot drive the shaft backwards. Integrate
    // the linear torque law analytically, including the instant it stops.
    void Step(const Plate& P,double SupplyV,double LoadNm,double Dt){
        if(!P.Valid() || !(Dt>0.) || !std::isfinite(Dt) ||
           !std::isfinite(SupplyV) || !std::isfinite(LoadNm)) return;
        const double Ratio=std::clamp(SupplyV/P.Volts,0.,1.);
        const double Drag=P.StallNm()/P.FreeRad()*(Ratio>0.?1.:.12);
        const double Limit=(P.StallNm()*Ratio-std::max(0.,LoadNm))/Drag;
        const double Tau=P.Inertia/Drag;
        const double Time=Limit<0.?std::min(Dt,Tau*std::log1p(Omega/-Limit)):Dt;
        const double Blend=-std::expm1(-Time/Tau);
        const double Angle=Limit*Time+(Omega-Limit)*Tau*Blend;
        Omega=Time<Dt?0.:std::max(0.,Omega+(Limit-Omega)*Blend);
        if(Ratio==0. && Omega<.01) Omega=0.;
        PreviewAngle=std::fmod(PreviewAngle+std::max(0.,Angle)/P.Slowdown(),6.283185307179586);
    }
};
}

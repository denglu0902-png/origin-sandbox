// SPDX-License-Identifier: MPL-2.0
#pragma once
#include <cmath>
namespace Grove {
// Prototype pine. Distances in cm, density in kg/m³. Grain follows the trunk.
struct Timber {
    double Radius = 32, Height = 820, TipRadius = 6, Density = 490;
    double Grain[3] = {0,0,1};
    double TrunkMassKg() const {
        return 3.141592653589793 * Height * (Radius*Radius + Radius*TipRadius + TipRadius*TipRadius)
               * Density / 3000000.;
    }
};
struct Chop {
    Timber Pine;
    double Angles[5] = {};
    double Notch(double Angle) const {
        double Sum = 0;
        for(int I=0;I<Cuts;++I) {
            const double Weight=std::cos(Angle-Angles[I])*1.8-.8;
            if(Weight>0) Sum+=Weight;
        }
        return Sum;
    }
    double CutSide() const {
        double X=0,Y=0;
        for(int I=0;I<Cuts;++I) { X+=std::cos(Angles[I]); Y+=std::sin(Angles[I]); }
        return X*X+Y*Y<.0001 ? Angles[0] : std::atan2(Y,X);
    }
    int Cuts = 0;
    double Age = -1, Fall = 0, Reach = 112, Lift = 0, Contact = .19;
    bool Resolved = false;

    bool Start(double Extra = 0, double Height = 0, double Duration = .19) {
        if (Age >= 0 || Cuts >= 5) return false;
        Age = 0;
        Resolved = false;
        Reach = 112 + Extra;
        Lift = Height;
        Contact = Duration;
        return true;
    }
    // Horizontal distance along the view ray to a 32 cm radius trunk.
    // Return -1 for a miss, including glancing blows above the cut band.
    double Target(double X, double Y, double Z, double Yaw, double Pitch) const {
        if (Cuts >= 5) return -1;
        const double Along = -X*std::cos(Yaw)-Y*std::sin(Yaw);
        const double Side = X*std::sin(Yaw)-Y*std::cos(Yaw);
        if (Along <= 0 || std::abs(Side) > Pine.Radius) return -1;
        const double Dist = Along - std::sqrt(Pine.Radius*Pine.Radius-Side*Side);
        const double Height = Z + Dist*std::tan(Pitch) + Lift;
        if (Dist < 0 || Dist > Reach*std::cos(Pitch) || Height < 86 || Height > 142) return -1;
        return Dist;
    }
    // Test an entering cutting edge in world cm, independent of view direction.
    // The returned fraction locates the contact along the swept segment.
    double Strike(double X,double Y,double Z,double DX,double DY,double DZ) {
        if(Cuts>=5) return -1;
        const double A=DX*DX+DY*DY,B=X*DX+Y*DY,C=X*X+Y*Y-Pine.Radius*Pine.Radius;
        if(A<.00001 || B>=0 || C<0 || B*B<A*C) return -1;
        const double T=(-B-std::sqrt(B*B-A*C))/A;
        if(T<0 || T>1 || Z+DZ*T<86 || Z+DZ*T>142) return -1;
        Angles[Cuts++]=std::atan2(Y+DY*T,X+DX*T);
        return T;
    }
    bool Advance(double Dt) {
        if (Cuts == 5) {
            Fall += Dt / 1.85;
            if (Fall > 1) Fall = 1;
        }
        if (Age < 0) return false;
        Age += Dt;
        if (Age > Contact + .36) Age = -1;
        if (Resolved || (Age >= 0 && Age < Contact)) return false;
        Resolved = true;
        return true;
    }
    double Step(double Dt, double X, double Y, double Z, double Yaw, double Pitch) {
        if(!Advance(Dt)) return -1;
        const double R=Reach*std::cos(Pitch);
        double T=Strike(X,Y,Z+Lift,R*std::cos(Yaw),R*std::sin(Yaw),Reach*std::sin(Pitch));
        return T<0?-1:T*R;
    }
};
}

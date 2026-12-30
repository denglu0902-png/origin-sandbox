// SPDX-License-Identifier: MPL-2.0
#include "../Source/Origin/MotorDrive.h"
#include <cassert>
#include <limits>

using namespace MotorLab;
static void closeTo(double actual,double expected){
    assert(std::abs(actual-expected)<1.e-6);
}
int main(){
    const Plate p{24.,3000.,2400.,.2,.0008};
    assert(p.Valid());
    closeTo(p.StallNm(),1.);
    for(int hz:{15,30,60,144}){
        Drive run;
        for(int frame=0;frame<10*hz;frame++) run.Step(p,24.,.2,1./hz);
        closeTo(run.RPM(),2400.);
        closeTo(run.Omega*.2,50.265482457);
        Drive once;
        once.Step(p,24.,.2,10.);
        closeTo(run.PreviewAngle,once.PreviewAngle);
        run.Step(p,24.,0.,10.);
        closeTo(run.RPM(),3000.);
        run.Step(p,24.,1.05,2.);
        assert(run.Omega==0.);
        run.Step(p,12.,0.,10.);
        closeTo(run.RPM(),1500.);
        const double before=run.Omega;
        run.Step(p,0.,0.,.1);
        assert(run.Omega>0. && run.Omega<before);
        run.Step(p,0.,0.,30.);
        assert(run.Omega==0.);
        run.Step(p,0.,.2,1.);
        assert(run.Omega==0.);
    }
    Plate bad=p;
    bad.RatedRPM=p.FreeRPM;
    assert(!bad.Valid());
    bad=p;bad.Inertia=0.;
    assert(!bad.Valid());
    bad=p;bad.Volts=std::numeric_limits<double>::quiet_NaN();
    assert(!bad.Valid());
    Drive run;
    run.Step(bad,24.,0.,1.);
    assert(run.Omega==0.);
}

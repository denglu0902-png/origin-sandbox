// SPDX-License-Identifier: MPL-2.0
#include "../Source/Origin/Chop.h"
#include <cassert>
int main() {
    Grove::Chop g;
    assert(g.Target(-120,0,164,0,-.49)==88);
    assert(g.Target(-120,0,120,0,0)==88);
    assert(g.Target(-170,0,164,0,-.49)<0);
    assert(g.Target(-120,0,164,0,.25)<0);
    assert(g.Cuts==0);
    auto strike = [&](double x,double y,double yaw,double pitch,double extra=0.) {
        assert(g.Start(extra));
        assert(!g.Start());
        assert(g.Step(.08,x,y,164,yaw,pitch)<0);
        double d=g.Step(.12,x,y,164,yaw,pitch);
        assert(g.Step(.4,x,y,164,yaw,pitch)<0);
        return d;
    };
    assert(strike(-120,0,3.14,-.5)<0);
    assert(strike(-120,33,0,-.5)<0);
    assert(strike(-120,0,0,0)<0);
    assert(strike(-160,0,0,-.5)<0);
    assert(strike(-120,0,0,-.5,-40)<0);
    assert(g.Cuts==0);
    for(int i=1;i<=5;++i) {
        assert(std::abs(strike(-120,0,0,-.5)-88)<1e-9);
        assert(g.Cuts==i);
    }
    assert(!g.Start());
    assert(g.Target(-120,0,164,0,-.49)<0);
    g.Step(3,0,0,0,0,0);
    assert(g.Fall==1);
    g={};
    assert(g.Start() && g.Step(.8,0,-120,164,1.57079632679,-.5)>0);
    assert(g.Pine.TrunkMassKg()>500 && g.Pine.TrunkMassKg()<550);
    assert(g.Notch(-1.57079632679)>.99 && g.Notch(1.57079632679)==0);
    assert(std::abs(strike(-120,0,0,-.5)-88)<1e-9);
    assert(g.Notch(-1.57079632679)>.99 && g.Notch(3.14159265)>.99);
    assert(std::abs(g.CutSide()+2.35619449)<.00001);
}

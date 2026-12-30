// SPDX-License-Identifier: MPL-2.0
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace Grove::Land {
inline constexpr int Side=800,Grid=20,Count=Side/Grid,Home=800;
// Cell identity uses floor division, including on the negative half axes.
// Tree positions depend on world coordinates only, never on load order.
// Rendering is local, map IDs and saves remain absolute centimetres. A wider
// trigger than half a step prevents oscillation at the edge of an anchor.
inline constexpr int AnchorStep=Side*16,AnchorLimit=AnchorStep*3/2;
inline double Anchor(double position,double current){
    if(std::abs(position)<AnchorStep*.5) return 0.;
    if(std::abs(position-current)<=AnchorLimit) return current;
    return std::round(position/AnchorStep)*AnchorStep;
}
inline int Cell(double cm){return int(std::floor(cm/Side));}
// Keep texture coordinates small on half-precision vertex streams. Wrap
// only the tile origin so neighbouring vertices retain a uniform slope.
inline double Texture(int tile,int sample){
    constexpr int period=315;
    return (int((std::int64_t(tile)*Side)%period)+sample*Grid)/double(period);
}
inline bool Camp(int x,int y){return (x==-1||x==0) && (y==-1||y==0);}
inline bool Inner(double x,double y){return std::max(std::abs(x),std::abs(y))<=Home;}
inline std::uint32_t Sample(int x,int y,int lane){
    std::uint32_t seed=0x592776b1u ^ (std::uint32_t(x)*0x9e3779b9u) ^
        (std::uint32_t(y)*0x85ebca6bu) ^ (std::uint32_t(lane)*0xc2b2ae35u);
    seed^=seed>>16;seed*=0x7feb352du;seed^=seed>>15;seed*=0x846ca68bu;
    return seed^(seed>>16);
}
// One red clay bank per 32 m square. Grid IDs are shared by rendering,
// contact, depletion and restoring a save, even west/south of the camp.
inline int Region(int cell){return int(std::floor(cell/4.));}
struct BankSite {int X,Y;};
inline BankSite Bank(int u,int v){
    const auto seed=Sample(u,v,83);
    const int x=u*4+1+(seed&1),y=v*4+1+((seed>>1)&1);
    return {x*Count+Count/2,y*Count+Count/2};
}
inline BankSite LocalBank(double x,double y){return Bank(Region(Cell(x)),Region(Cell(y)));}
inline bool RedClay(int x,int y){
    const auto b=LocalBank(double(x)*Grid,double(y)*Grid);
    const int dx=x-b.X,dy=y-b.Y;
    if(std::abs(dx)>5 || std::abs(dy)>5) return false;
    return dx*dx+dy*dy<=17+int(Sample(x,y,93)%9u);
}
struct TreeSite {double X,Y,Radius,Height;};
inline TreeSite Site(int x,int y,int id){
    auto R=[&](int lane){return Sample(x,y,8*id+lane);};
    return {x*double(Side)+200.+400.*(id%2)+int(R(0)%181)-90,
            y*double(Side)+200.+400.*(id/2)+int(R(1)%181)-90,
            20.+R(2)%16,684.+R(3)%333};
}
inline double Ground(double x,double y){
    double blend=std::clamp((std::max(std::abs(x),std::abs(y))-Home)/1500.,0.,1.);
    return blend*blend*(3.-2.*blend)*(32.+41.*std::sin(x*.0017)*std::sin(y*.0012)+
        27.*std::sin(.0021*x+.0007*y)+16.*std::cos(.0015*y-.0037*x));
}
// Reserve 1 to 2 GiB for the system. Require another 768 MiB free before
// increasing range again, so a fluctuating reading doesn't churn components.
inline bool NeedsLowMemory(std::uint64_t totalMiB,std::uint64_t freeMiB,bool alreadyLow){
    if(!totalMiB) return false;
    const auto reserve=std::clamp<std::uint64_t>(totalMiB/8,1024,2048);
    return freeMiB<reserve+(alreadyLow?768:0);
}
// Hard pressure overrides a manual preset only until memory recovers.
inline bool CriticalMemory(std::uint64_t totalMiB,std::uint64_t freeMiB,bool wasCritical){
    return totalMiB && freeMiB<(wasCritical?1152u:640u);
}
inline bool ModestDevice(std::uint64_t totalMiB,int cores){
    return (totalMiB && totalMiB<=8192) || (cores>0 && cores<=4);
}
inline double Slower(double kg){
    return std::clamp(1./(1.+.0038*std::max(0.,kg-14.)),.52,1.);
}
}

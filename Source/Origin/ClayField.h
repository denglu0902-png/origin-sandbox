// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "Craft.h"
#include <cmath>
#include <map>
#include <set>
#include <utility>

namespace Grove {
// Horizontal addressing is independent of input hardware and the render mesh.
struct Spot {
    int X=0,Y=0;
    bool operator<(Spot B)const{return X<B.X || (X==B.X && Y<B.Y);}
    bool operator==(Spot B)const{return X==B.X && Y==B.Y;}
    bool operator!=(Spot B)const{return !(*this==B);}
};

struct Chamber {
    std::set<Spot> Floor,Rim;
    Kiln Oven;
    int Area()const{return int(Floor.size());}
    bool Contains(Spot P)const{return Floor.count(P) || Rim.count(P);}
};

struct ClayField {
    static constexpr int Step=24,Rise=14,Limit=10,MaxArea=25,Bound=333400,MaxColumns=65536;
    std::map<Spot,int> Columns;
    std::map<Spot,Chamber> Chambers;
    std::set<Spot> LowEdges;
    static Spot Snap(double X,double Y){return {int(std::round(X/Step)),int(std::round(Y/Step))};}
    int Height(Spot P)const{
        auto I=Columns.find(P);
        return I==Columns.end()?0:I->second;
    }
    bool Locked(Spot P)const{
        for(const auto& Pair:Chambers)
            if(Pair.second.Oven.Locked() && Pair.second.Contains(P)) return true;
        return false;
    }
    bool CanAdd(Spot P)const{
        return std::abs(P.X)<=Bound && std::abs(P.Y)<=Bound && (Height(P)>0 || Columns.size()<MaxColumns) && Height(P)<Limit && !Locked(P);
    }
    bool Deposit(Spot P,Inventory& Pack){
        if(!CanAdd(P) || !Pack.Bare() || !Pack.Bag[Clay]) return false;
        --Pack.Bag[Clay];
        ++Columns[P];
        Rebuild();
        return true;
    }
    bool Lift(Spot P,Inventory& Pack){
        auto I=Columns.find(P);
        if(!Pack.Bare() || I==Columns.end() || Locked(P)) return false;
        if(--I->second==0) Columns.erase(I);
        ++Pack.Bag[Clay];
        Rebuild();
        return true;
    }
    // A free-standing mud column supports four lifts. The two highest
    // edge neighbours brace the upper courses. Only disturbed columns and
    // the neighbours which lose bracing enter the collapse queue.
    struct Fallen {Spot Cell;int Layer;};
    int Supported(Spot P)const{
        int A=0,B=0;
        for(auto Q:{Spot{P.X-1,P.Y},Spot{P.X+1,P.Y},Spot{P.X,P.Y-1},Spot{P.X,P.Y+1}}){
            int H=Height(Q);
            if(H>A){B=A;A=H;}else B=std::max(B,H);
        }
        return std::min(Limit,4+(A+B)/2);
    }
    std::vector<Fallen> Collapse(Spot Origin,int Keep){
        std::vector<Fallen> Lost;
        std::vector<Spot> Pending{Origin};
        for(size_t I=0;I<Pending.size();++I){
            const Spot P=Pending[I];
            const int H=Height(P);
            if(!H) continue;
            const int Cap=Supported(P);
            int N=I==0?std::clamp(Keep,0,H):H;
            if(N>Cap) N=std::max(1,Cap-2);
            if(N>=H || Locked(P)) continue;
            for(int Level=N;Level<H;Level++) Lost.push_back({P,Level});
            if(N) Columns[P]=N;else Columns.erase(P);
            Pending.push_back({P.X-1,P.Y});Pending.push_back({P.X+1,P.Y});
            Pending.push_back({P.X,P.Y-1});Pending.push_back({P.X,P.Y+1});
        }
        if(!Lost.empty()) Rebuild();
        return Lost;
    }
    std::vector<Fallen> CheckBraces(Spot P){
        auto Lost=Collapse(P,Height(P));
        for(auto Q:{Spot{P.X-1,P.Y},Spot{P.X+1,P.Y},Spot{P.X,P.Y-1},Spot{P.X,P.Y+1}}){
            if(Height(Q)<=Supported(Q)) continue;
            auto More=Collapse(Q,Height(Q));
            Lost.insert(Lost.end(),More.begin(),More.end());
        }
        return Lost;
    }
    // Search only air adjacent to a wall. Any component bigger than a kiln
    // can be discarded immediately, even if the next wall is 100 km away.
    template<class Fn>
    void Nearby(Spot Centre,int Radius,Fn Visit)const{
        const int LimitX=Centre.X+Radius;
        for(auto It=Columns.lower_bound({Centre.X-Radius,-Bound});It!=Columns.end() && It->first.X<=LimitX;++It)
            if(std::abs(It->first.Y-Centre.Y)<=Radius) Visit(It->first,It->second);
    }
    void Rebuild(){
        std::map<Spot,Chamber> Found;
        LowEdges.clear();
        std::set<Spot> Seen;
        std::vector<Spot> Queue;
        Queue.reserve(MaxArea+1);
        for(const auto& Wall:Columns) for(int DY=-1;DY<=1;DY++) for(int DX=-1;DX<=1;DX++){
            const Spot Origin{Wall.first.X+DX,Wall.first.Y+DY};
            if(Height(Origin) || Seen.count(Origin)) continue;
            Chamber C;
            C.Floor.insert(Origin);
            Queue.clear();Queue.push_back(Origin);
            bool Outside=false;
            for(size_t I=0;I<Queue.size() && !Outside;I++){
                const Spot P=Queue[I];
                for(int Y=-1;Y<=1 && !Outside;Y++) for(int X=-1;X<=1;X++){
                    Spot Q{P.X+X,P.Y+Y};
                    if(Height(Q)) C.Rim.insert(Q);
                    else if(Seen.count(Q)){Outside=true;break;}
                    else if(C.Floor.insert(Q).second){
                        Queue.push_back(Q);
                        if(Queue.size()>MaxArea){Outside=true;break;}
                    }
                }
            }
            Seen.insert(C.Floor.begin(),C.Floor.end());
            if(Outside) continue;
            bool Tall=true;
            for(Spot P:C.Rim) if(Height(P)<2){LowEdges.insert(P); Tall=false;}
            if(!Tall) continue;
            Spot Key=*C.Floor.begin();
            auto Prior=Chambers.find(Key);
            if(Prior!=Chambers.end() && Prior->second.Floor==C.Floor) C.Oven=Prior->second.Oven;
            Found.emplace(Key,std::move(C));
        }
        Chambers.swap(Found);
    }
};
}

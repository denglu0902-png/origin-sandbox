// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "Cargo.h"

namespace Grove::Workshop {
inline constexpr int RackCost=8;
enum class Action {Feed,Alternative,Start,Coal,Unload,Refund,Cover,Pass,PressNow,FireLog,FireCoal};
enum class Result {Ok,Occupied,Missing,NoSpace,NotReady,Closed,Invalid,NeedFuel,NoKiln};

// One explicit endpoint per operation. Never fall back to hands, another
// container, or the player's bag if the selected crate is short of material.
class Stock {
    Inventory* Bag=nullptr;
    Freight* Box=nullptr;
public:
    explicit Stock(Inventory& P):Bag(&P){}
    explicit Stock(Freight& C):Box(&C){}
    int Count(Item Kind)const{
        if(!Freight::Accepts(Kind)) return 0;
        if(Bag) return Bag->Bag[Kind];
        int N=0;
        for(const auto& U:Box->Goods) if(U.Kind==Kind) ++N;
        return N;
    }
    // Last in, first out, as with G on a crate. The actual log, including
    // moisture, moves into the kiln. Multi-unit debits are homogeneous.
    bool Draw(Item Kind,int N=1,WoodObject* Data=nullptr){
        if(N<1 || Count(Kind)<N || (Inventory::Wooden(Kind) && (N!=1 || !Data))) return false;
        if(Bag){
            if(Inventory::Wooden(Kind) && Bag->Lumber[Kind].empty()) return false;
            if(Data) *Data=Bag->Pop(Kind);
            Bag->Bag[Kind]-=N;
        }else for(int I=Box->Count()-1;I>=0 && N;--I){
            auto& U=Box->Goods[I];
            if(U.Kind!=Kind) continue;
            if(Data) *Data=std::move(U.Data);
            Box->Goods.erase(Box->Goods.begin()+I);
            --N;
        }
        return true;
    }
    bool Put(Item Kind,int N=1,const WoodObject& Data={}){
        if(!Freight::Accepts(Kind) || N<1 || N>1000000 || (Inventory::Wooden(Kind) && N!=1)) return false;
        if(Bag){
            if(Bag->Bag[Kind]>(Inventory::Wooden(Kind)?65536:1000000)-N) return false;
            if(Inventory::Wooden(Kind)) Bag->Store(Kind,Data);
            else Bag->Bag[Kind]+=N;
        }else{
            if(Box->Count()+N>Freight::Slots || Box->Net()+N*ItemKg(Kind,&Data)>Freight::MaxKg+1.e-7) return false;
            for(int I=0;I<N;I++) Box->Goods.push_back({Kind,Data});
        }
        return true;
    }
};

// Covers and clay lids are paid for once and can be reclaimed only in full.
inline Result Toggle(Stock From,bool& Installed,Item Material,int N){
    if(Installed){
        if(!From.Put(Material,N)) return Result::NoSpace;
    }else if(!From.Draw(Material,N)) return Result::Missing;
    Installed=!Installed;
    return Result::Ok;
}
inline Result Operate(BrickBench& F,const Book& Rules,Action A,Stock From,Stock To,Kiln* Next=nullptr){
    switch(A){
    case Action::PressNow:{
        if(F.Board!=Empty || F.InFrame!=Empty) return Result::Occupied;
        auto Staged=F;
        Staged.InFrame=Clay;
        if(Staged.Release(Rules)!=BrickBench::Result::Released) return Result::Invalid;
        if(!From.Draw(Clay)) return Result::Missing;
        F=Staged;break;
    }
    case Action::FireLog:case Action::FireCoal:{
        if(F.Board!=Dry) return Result::NotReady;
        if(!Next || Next->Locked() || Next->Busy()) return Result::NoKiln;
        Kiln Staged=*Next;
        Staged.Load=Dry;
        // LightFrom validates the recipe before its single fuel debit.
        const auto R=Staged.LightFrom(Rules,A==Action::FireCoal,[&](Item Fuel,WoodObject& W){
            return From.Draw(Fuel,1,&W);
        });
        if(R==Kiln::Result::NoFuel) return Result::NeedFuel;
        if(R!=Kiln::Result::Started) return Result::Invalid;
        *Next=std::move(Staged);F.Board=Empty;break;
    }
    case Action::Feed:case Action::Alternative:{
        if(F.InFrame!=Empty) return Result::Occupied;
        const Item Input=A==Action::Feed?Clay:Wet;
        if(!From.Draw(Input)) return Result::Missing;
        F.InFrame=Input;
        break;
    }
    case Action::Refund:
        if(F.InFrame==Empty) return Result::NotReady;
        if(!From.Put(F.InFrame)) return Result::NoSpace;
        F.InFrame=Empty;break;
    case Action::Start:
        if(F.Board!=Empty) return Result::Occupied;
        if(F.InFrame==Empty) return Result::NotReady;
        if(F.Release(Rules)!=BrickBench::Result::Released) return Result::Invalid;
        break;
    case Action::Unload:case Action::Pass:
        if(F.Board!=Dry) return Result::NotReady;
        if(A==Action::Pass){
            if(!Next || Next->Locked() || Next->Busy()) return Result::NoKiln;
            Next->Load=Dry;
        }else if(!To.Put(Dry)) return Result::NoSpace;
        F.Board=Empty;break;
    case Action::Cover:return Toggle(From,F.Covered,Slat,2);
    default:return Result::Invalid;
    }
    return Result::Ok;
}
inline Result Operate(Kiln& K,int Area,const Book& Rules,Action A,Stock From,Stock To){
    if(K.Busy()) return Result::Occupied;
    if(A==Action::Cover) return Toggle(From,K.Limited,Clay,Area);
    if(A==Action::Start || A==Action::Coal){
        if(K.Load==Empty) return Result::NotReady;
        const auto Status=K.LightFrom(Rules,A==Action::Coal,[&](Item Fuel,WoodObject& W){
            return From.Draw(Fuel,1,&W);
        });
        if(Status==Kiln::Result::NoFuel) return Result::NeedFuel;
        return Status==Kiln::Result::Started?Result::Ok:Result::Invalid;
    }
    if(K.Limited) return Result::Closed;
    if(A==Action::Feed || A==Action::Alternative){
        if(K.Load!=Empty) return Result::Occupied;
        const Item Input=A==Action::Feed?Dry:Log;
        if(!From.Draw(Input,1,&K.Wood)) return Result::Missing;
        K.Load=Input;
    }else if(A==Action::Unload || A==Action::Refund){
        const bool Unprocessed=K.Load==Dry || K.Load==Log;
        if(K.Load==Empty || (A==Action::Refund)!=Unprocessed) return Result::NotReady;
        if(!(Unprocessed?From:To).Put(K.Load,1,K.Wood)) return Result::NoSpace;
        K.Load=Empty;K.Wood={};
    }else return Result::Invalid;
    return Result::Ok;
}

// The last persisted rack sample plus the saved world clock is enough to
// reconstruct progress when a region returns. Integrate whole cycles once.
struct RackJob {
    BrickBench Form;
    double Sampled=0.;
    bool AdvanceTo(double Now){
        if(Now<=Sampled || Form.Board!=Wet) return false;
        const double Period=WorldTime::Cycle;
        const double Cycles=std::floor((Now-Sampled)/Period);
        if(Cycles>=1.){
            double Work=0.;
            WorldTime::Intervals(0.,Period,[&](Weather W,double Dt){Work+=Dt*Form.DryRate(W);});
            Form.Advance(Work*Cycles,Weather::Clear);
        }
        if(Form.Board==Wet)
            WorldTime::Intervals(Sampled+Cycles*Period,Now,[&](Weather W,double Dt){Form.Advance(Dt,W);});
        Sampled=Now;
        return Form.Board==Dry;
    }
};
}

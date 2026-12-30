// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "Craft.h"

namespace Grove {
// Inventory, hand carriage, bridges and the cart use the same item mass.
inline double ItemKg(Item Kind,const WoodObject* W=nullptr){
    if(Kind==Part && W && !W->Plan.Base.Empty()){
        double Solid=WoodObject::AreaTwice(W->Plan.Base)*.5*W->Plan.Thickness;
        for(const auto& Pocket:W->Plan.Cuts){
            const double H=Pocket.Depth?Pocket.Depth:W->Plan.FaceDepth(Pocket.Side);
            Solid-=WoodObject::AreaTwice(Pocket)*.5*H;
        }
        return std::max(.01,Solid*.0000006);
    }
    if(W && Inventory::Wooden(Kind))
        return std::max(.01,W->VolumeTwice()*(W->Size.Round?245.e-9:300.e-9));
    switch(Kind){
        case Hatchet:return 1.8;
        case Shovel:return 2.1;
        case Carver:return .25;
        case Charcoal:return 1.2;
        case Ash:return .3;
        case Slat:return .46;
        case Crate:return 10.;
        case Wet:case Clay:return 4.;
        case Dry:return 3.4;
        case Brick:return 3.1;
        case Plank:case Offcut:case Part:return 3.84;
        case Log:return 14.;
        default:return 0.;
    }
}

// A crate is either a placed world record or in transit. Only empty crates
// without running gear can be converted back to an inventory item.
struct Freight {
    struct Unit { Item Kind=Empty; WoodObject Data; };
    enum class Result {Ok,Missing,Excluded,Full,Heavy,Limit};
    static constexpr int Slots=24,WheelCost=6;
    static constexpr double MaxKg=250.,LiftKg=50.;
    bool Wheels=false;
    std::vector<Unit> Goods;
    static bool Accepts(Item I){
        return Inventory::Wooden(I) || I==Slat || I==Clay || I==Wet || I==Dry ||
            I==Brick || I==Charcoal || I==Ash;
    }
    int Count()const{return int(Goods.size());}
    double Net()const{
        double N=0.;
        for(auto& U:Goods) N+=ItemKg(U.Kind,&U.Data);
        return N;
    }
    double Gross()const{return Net()+ItemKg(Crate)+(Wheels?WheelCost*ItemKg(Slat):0.);}
    bool CanMove()const{return Wheels || Gross()<=LiftKg+1.e-7;}
    bool Valid()const{
        if(Count()>Slots) return false;
        for(auto& U:Goods) if(!Accepts(U.Kind)) return false;
        return Net()<=MaxKg+1.e-7;
    }
    bool Kit(Inventory& P){
        if((!Wheels && P.Bag[Slat]<WheelCost) || (Wheels && P.Bag[Slat]>1000000-WheelCost)) return false;
        P.Bag[Slat]+=Wheels?WheelCost:-WheelCost;
        Wheels=!Wheels;
        return true;
    }
    bool CanRecover(const Inventory& P)const{
        return !Wheels && !Count() && P.Bag[Crate]<1000000;
    }
    Result Room(Item I,const WoodObject* W)const{
        if(!Accepts(I)) return Result::Excluded;
        if(Count()>=Slots) return Result::Full;
        if(Net()+ItemKg(I,W)>MaxKg+1.e-7) return Result::Heavy;
        return Result::Ok;
    }
    Result FromHand(Inventory& P,bool Left){
        Item& Hand=Left?P.Left:P.Right;
        if(Hand==Empty) return Result::Missing;
        auto& W=P.InHand(Hand);
        auto R=Room(Hand,&W);
        if(R!=Result::Ok) return R;
        Goods.push_back({Hand,std::move(W)});
        W={}; Hand=Empty;
        return Result::Ok;
    }
    // An explicit index distinguishes logs of the same size with different
    // moisture and cut stock with different pockets. Never consume a hand.
    Result FromBag(Inventory& P,Item I,int At=0){
        if(!Accepts(I)) return Result::Excluded;
        if(P.Bag[I]<=0) return Result::Missing;
        auto& List=P.Lumber[I];
        const bool Wood=Inventory::Wooden(I);
        if(Wood && (At<0 || At>=int(List.size()))) return Result::Missing;
        auto R=Room(I,Wood?&List[At]:nullptr);
        if(R!=Result::Ok) return R;
        Goods.push_back({I,{}});
        if(Wood){
            Goods.back().Data=std::move(List[At]);
            List.erase(List.begin()+At);
        }
        --P.Bag[I];
        return Result::Ok;
    }
    Result ToBag(Inventory& P,int At){
        if(At<0 || At>=Count()) return Result::Missing;
        auto& U=Goods[At];
        if(P.Bag[U.Kind]>=(Inventory::Wooden(U.Kind)?65536:1000000)) return Result::Limit;
        P.Store(U.Kind,std::move(U.Data));
        Goods.erase(Goods.begin()+At);
        return Result::Ok;
    }
};
}

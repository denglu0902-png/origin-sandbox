// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "Wood.h"
#include "WorldTime.h"
#include <algorithm>
#include <array>
#include <vector>

namespace Grove {
enum Item {Empty,Hatchet,Log,Plank,Crate,Shovel,Clay,Wet,Dry,Charcoal,Ash,Brick,Slat,BrickMold,Part,Offcut,Carver,ItemCount};
enum class StationType {Hands,Table,Rack,LowAir,OpenAir,Hew,Mold};
struct Recipe {
    StationType Site=StationType::Hands;
    std::array<Item,4> Inputs{};
    Item Result=Empty,Fuel=Empty;
    double Seconds=0;
    bool Matches(StationType S,std::array<Item,4> In)const{
        if(S!=Site) return false;
        std::sort(In.begin(),In.end());
        auto Sorted=Inputs;
        std::sort(Sorted.begin(),Sorted.end());
        return In==Sorted;
    }
};
using Book=std::vector<Recipe>;
inline const Recipe* FindRecipe(const Book& Rules,StationType S,std::array<Item,4> In){
    for(const auto& R:Rules) if(R.Matches(S,In)) return &R;
    return nullptr;
}
struct Inventory {
    Item Left=Hatchet,Right=Empty;
    std::array<int,ItemCount> Bag{};
    std::array<Item,4> Table{};
    int OnTable=0;
    WoodObject HandWood[2],TableWood[4];
    std::array<std::vector<WoodObject>,ItemCount> Lumber;
    static bool Wooden(Item I){return I==Log || I==Part || I==Plank || I==Offcut;}
    WoodObject& InHand(Item& Hand){return HandWood[&Hand==&Right?1:0];}
    void Store(Item I,WoodObject Data={}){
        if(Wooden(I)) Lumber[I].push_back(std::move(Data));
        ++Bag[I];
    }
    WoodObject Pop(Item I){
        if(!Wooden(I) || Lumber[I].empty()) return {};
        auto Data=std::move(Lumber[I].back());Lumber[I].pop_back();
        return Data;
    }
    bool Has(Item I)const{return Left==I || Right==I || Bag[I]>0;}
    WoodTool Grade(bool AtMill=false)const{
        return AtMill?WoodTool::Mill:Has(Carver)?WoodTool::Knife:Has(Hatchet)?WoodTool::Axe:WoodTool::None;
    }
    bool MakeKnife(bool AtRock){
        if(Has(Carver) || !AtRock || !Has(Hatchet) || Bag[Slat]<1) return false;
        --Bag[Slat]; ++Bag[Carver];
        return true;
    }
    bool Cut(Item& Hand,const WoodPlan& Plan,int Top=-1,bool KeepStock=false,bool AtMill=false){
        if(Grade(AtMill)<Plan.Required()) return false;
        if(Hand!=Log && Hand!=Plank && Hand!=Offcut) return false;
        WoodObject Remainder=InHand(Hand);
        if(!Remainder.Extract(Plan,Top)) return false;
        if(Remainder.VolumeTwice()>0){
            if(KeepStock){
                Store(Part,WoodObject{Remainder.Size,Plan});
                InHand(Hand)=std::move(Remainder);
                Hand=Offcut;
                return true;
            }
            Store(Offcut,std::move(Remainder));
        }
        InHand(Hand).Pockets.clear(); InHand(Hand).Plan=Plan;
        Hand=Part;
        return true;
    }
    Inventory(){Bag[Shovel]=1;}
    bool Stow(Item& Hand){
        if(Hand==Empty) return false;
        Store(Hand,std::move(InHand(Hand))); InHand(Hand)={}; Hand=Empty;
        return true;
    }
    bool Equip(Item I,Item& Hand){
        if(Hand!=Empty || I==Empty || !Bag[I]) return false;
        --Bag[I]; Hand=I; InHand(Hand)=Pop(I);
        return true;
    }
    bool Consume(Item I,WoodObject* Saved=nullptr){
        if(I==Empty) return false;
        WoodObject Data;
        if(Right==I || Left==I){
            Item& Hand=Right==I?Right:Left;
            Data=std::move(InHand(Hand));
            InHand(Hand)={}; Hand=Empty;
        }else if(Bag[I]>0){--Bag[I]; Data=Pop(I);}
        else return false;
        if(Saved) *Saved=std::move(Data);
        return true;
    }
    bool Bare()const{return Left==Empty && Right==Empty;}
    bool Place(){
        if(OnTable>=4 || Table[0]==Part) return false;
        // Holding a log selects the crate recipe even with spare slats in the pack.
        Item Material=OnTable?Table[0]:(Left==Part || Right==Part)?Part:
            (Left==Log || Right==Log)?Log:Bag[Slat]>0?Slat:Log;
        if(!Consume(Material,&TableWood[OnTable])) return false;
        Table[OnTable++]=Material;
        return true;
    }
    bool ReturnOne(){
        if(!OnTable) return false;
        --OnTable;
        Store(Table[OnTable],std::move(TableWood[OnTable]));
        TableWood[OnTable]={}; Table[OnTable]=Empty;
        return true;
    }
    bool Hew(const Book& Rules){
        if(Left!=Hatchet || (Right!=Log && Right!=Plank)) return false;
        const Recipe* R=FindRecipe(Rules,StationType::Hew,{Right});
        if(!R || R->Result!=Slat) return false;
        Right=Empty; HandWood[1]={};
        Bag[Slat]+=4;
        return true;
    }
    Item Craft(const Book& Rules,bool AtTable){
        if(AtTable && OnTable==4){
            if(const auto* R=FindRecipe(Rules,StationType::Table,Table)){
                Table={}; for(auto& Data:TableWood) Data={}; OnTable=0; ++Bag[R->Result]; return R->Result;
            }
            return Empty;
        }
        if(const auto* R=FindRecipe(Rules,StationType::Hands,{Left,Right})){
            Left=Empty; Right=R->Result;
            HandWood[0]={}; HandWood[1]={};
            return R->Result;
        }
        return Empty;
    }
};

// The first work surface is assembled on the ground, before four-part recipes exist.
struct Workbench {
    enum class Stage {EmptySite,Supports,Finished};
    Stage Progress=Stage::EmptySite;
    bool Mill=false;
    bool InstallMill(Inventory& Bag,bool InReach){
        // The carving blade stays in the tool roll and can be fitted to the crank.
        if(!InReach || !Ready() || Mill || Bag.OnTable || !Bag.Has(Carver) ||
           Bag.Bag[Log]<1 || Bag.Bag[Slat]<2 || Bag.Bag[Brick]<1) return false;
        Bag.Pop(Log);--Bag.Bag[Log];Bag.Bag[Slat]-=2;--Bag.Bag[Brick];
        Mill=true;return true;
    }
    bool Started()const{return Progress!=Stage::EmptySite;}
    bool Ready()const{return Progress==Stage::Finished;}
    bool CanFit(const Inventory& Pack)const{
        return !Ready() && Pack.Left==Hatchet &&
            (Pack.Right==Log || (Pack.Right==Empty && Pack.Bag[Log]>0));
    }
    bool Fit(Inventory& Pack){
        if(!CanFit(Pack) || !Pack.Consume(Log)) return false;
        Progress=Started()?Stage::Finished:Stage::Supports;
        return true;
    }
};

// The wooden frame stays on the bench. A single drying board holds the demoulded blank.
struct BrickBench {
    Item InFrame=Empty,Board=Empty,Pending=Empty;
    double Left=0;
    bool Covered=false;
    bool ToggleCover(Inventory& Pack){
        if(!Covered && Pack.Bag[Slat]<2) return false;
        Pack.Bag[Slat]+=Covered?2:-2;
        Covered=!Covered;
        return true;
    }
    double DryRate(Weather State)const{
        if(State==Weather::Rain) return Covered?1.:0.;
        return State==Weather::Wind?1.35:1.;
    }
    enum class Result {NoMold,NoClay,HandsFull,BoardFull,Filled,Released};
    Result Press(const Book& Rules,Inventory& Pack){
        if(!Pack.Bag[BrickMold]) return Result::NoMold;
        if(!Pack.Bare() || Pack.OnTable) return Result::HandsFull;
        if(InFrame==Empty){
            const Recipe* R=FindRecipe(Rules,StationType::Mold,{Clay});
            if(!R || !Pack.Consume(Clay)) return Result::NoClay;
            InFrame=R->Result;
            return Result::Filled;
        }
        return Release(Rules);
    }
    // The workshop can stage raw clay without pressing it. Until release
    // it is fully refundable. The original hand workflow already has wet clay.
    Result Release(const Book& Rules){
        if(Board!=Empty) return Result::BoardFull;
        Item Blank=InFrame;
        if(Blank==Clay){
            const Recipe* M=FindRecipe(Rules,StationType::Mold,{Clay});
            if(!M) return Result::NoMold;
            Blank=M->Result;
        }
        if(Blank!=Wet) return Result::NoClay;
        const Recipe* R=FindRecipe(Rules,StationType::Rack,{Blank});
        if(!R || R->Seconds<=0. || R->Result!=Dry) return Result::NoMold;
        Board=Blank; InFrame=Empty; Left=R->Seconds; Pending=R->Result;
        return Result::Released;
    }
    bool Advance(double Dt,Weather State=Weather::Clear){
        if(Board!=Wet || !(Dt>0.)) return false;
        Left=std::max(0.,Left-Dt*DryRate(State));
        if(Left>0) return false;
        Board=Pending; Pending=Empty;
        return true;
    }
    bool Take(Inventory& Pack){
        if(Board!=Dry) return false;
        ++Pack.Bag[Dry]; Board=Empty;
        return true;
    }
};

// A loaded workpiece has one owner. Fuel is charged only when starting a valid job.
struct Kiln {
    Item Load=Empty,Pending=Empty;
    WoodObject Wood;
    double Elapsed=0,Duration=0;
    bool Limited=false;
    bool Busy()const{return Pending!=Empty;}
    Item Fuel=Empty;
    double FuelMoisture=WorldTime::Fresh;
    enum class Phase {Idle,Heating,Soaking,Cooling};
    Phase Stage()const{
        if(!Busy()) return Phase::Idle;
        if(Elapsed<Duration*.30) return Phase::Heating;
        return Elapsed<Duration*.85?Phase::Soaking:Phase::Cooling;
    }
    bool Burning()const{return Busy() && Stage()!=Phase::Cooling;}
    bool Locked()const{return Limited || Load!=Empty;}
    bool Toggle(Inventory& Pack,int Area){
        if(Busy() || Area<1 || (!Limited && Pack.Bag[Clay]<Area)) return false;
        Pack.Bag[Clay]+=Limited?Area:-Area;
        Limited=!Limited; return true;
    }
    void Begin(const Recipe& R){Pending=R.Result; Duration=R.Seconds; Elapsed=0;}
    bool Place(Inventory& Pack){
        if(Load!=Empty || Limited) return false;
        // Explicit choices in hand take priority over the backpack.
        for(Item I:{Pack.Right,Pack.Left,Dry,Log}){
            if(I!=Dry && I!=Log) continue;
            if(Pack.Consume(I,&Wood)){Load=I; return true;}
        }
        return false;
    }
    enum class Result {Started,Occupied,WrongInput,NoFuel};
    template<class DrawFuel>
    Result LightFrom(const Book& Rules,bool UseCoal,DrawFuel Draw){
        if(Busy()) return Result::Occupied;
        const auto* R=FindRecipe(Rules,Limited?StationType::LowAir:StationType::OpenAir,{Load});
        if(!R || R->Seconds<=0. || (UseCoal && Load!=Dry)) return Result::WrongInput;
        const Item Charge=UseCoal?Charcoal:R->Fuel;
        WoodObject Used;
        if(!Draw(Charge,Used)) return Result::NoFuel;
        Fuel=Charge;
        FuelMoisture=Charge==Log?Used.Moisture:0.;
        Begin(*R);return Result::Started;
    }
    Result Light(const Book& Rules,Inventory& Pack,bool UseCoal=false){
        return LightFrom(Rules,UseCoal,[&](Item Charge,WoodObject& W){return Pack.Consume(Charge,&W);});
    }
    double Rate(Weather Conditions)const{
        if(Stage()==Phase::Cooling) return 1.;
        double Power=1.;
        if(Stage()==Phase::Heating){
            Power=Fuel==Charcoal?1.7:1./(1.+.012*(FuelMoisture-WorldTime::Fresh));
            if(Load==Log) Power/=1.+.008*(Wood.Moisture-WorldTime::Fresh);
        }
        if(!Limited && Conditions==Weather::Rain) Power*=.72;
        return Power;
    }
    // Work units come from the recipe. A time slice may cross several
    // phases. Only the wall-clock fraction used by each phase is charged.
    bool Advance(double Dt,Weather Conditions=Weather::Clear){
        if(!Busy() || !(Dt>0.) || Duration<=0.) return false;
        while(Dt>0.){
            const Phase P=Stage();
            const double End=Duration*(P==Phase::Heating?.30:P==Phase::Soaking?.85:1.);
            const double Speed=Rate(Conditions),Need=(End-Elapsed)/Speed;
            if(Dt+1.e-10<Need){Elapsed+=Dt*Speed;return false;}
            Dt-=Need;Elapsed=End;
            if(P!=Phase::Cooling) continue;
            Load=Pending; Wood={}; Pending=Fuel=Empty; Elapsed=Duration=0.;
            FuelMoisture=WorldTime::Fresh;
            return true;
        }
        return false;
    }
    bool Collect(Inventory& Pack){
        if(Busy() || Limited || Load==Empty) return false;
        Pack.Store(Load,std::move(Wood)); Wood={}; Load=Empty; return true;
    }
};
}

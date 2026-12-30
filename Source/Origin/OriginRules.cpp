// SPDX-License-Identifier: MPL-2.0
#include "Origin.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

bool AOriginWalker::LoadRules(){
    using namespace Grove;
    static const TCHAR* Ids[]={TEXT("empty"),TEXT("axe"),TEXT("log"),TEXT("board"),TEXT("crate"),TEXT("shovel"),
        TEXT("clay"),TEXT("wet_blank"),TEXT("dry_blank"),TEXT("charcoal"),TEXT("ash"),TEXT("brick"),TEXT("slat"),TEXT("brick_mold"),TEXT("shaped_wood"),TEXT("offcut"),TEXT("carving_knife")};
    static_assert(UE_ARRAY_COUNT(Ids)==ItemCount);
    auto Lookup=[](const FString& Id){
        for(int I=1;I<ItemCount;I++) if(Id==Ids[I]) return Item(I);
        return Empty;
    };
    const FString Path=FPaths::ProjectContentDir()/TEXT("Rules/Origin.json");
    FString Data;
    TSharedPtr<FJsonObject> Root;
    if(!FFileHelper::LoadFileToString(Data,*Path) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Data),Root) || !Root) return false;
    const TSharedPtr<FJsonObject>* Params=nullptr;
    const TArray<TSharedPtr<FJsonValue>>* Rows=nullptr;
    if(!Root->TryGetObjectField(TEXT("stamina"),Params) || !Root->TryGetArrayField(TEXT("recipes"),Rows)) return false;
    Effort Costs;
    if(!(*Params)->TryGetNumberField(TEXT("stamina_capacity_points"),Costs.Capacity)
        || !(*Params)->TryGetNumberField(TEXT("minimum_action_stamina_points"),Costs.Cost)
        || !(*Params)->TryGetNumberField(TEXT("stamina_regen_delay_ms"),Costs.Delay)
        || !(*Params)->TryGetNumberField(TEXT("regen_points_per_second"),Costs.Recovery)
        || Costs.Cost<=0 || Costs.Capacity<Costs.Cost || Costs.Recovery<=0 || Costs.Delay<0) return false;
    Costs.Delay/=1000.; Costs.Energy=Costs.Capacity;
    Book Parsed;
    TSet<FString> Unique;
    for(const auto& Row:*Rows){
        const TSharedPtr<FJsonObject>* Entry=nullptr;
        if(!Row->TryGetObject(Entry)) return false;
        const auto& Obj=**Entry;
        FString Id,Site,Out,Fuel;
        const TArray<TSharedPtr<FJsonValue>>* Parts=nullptr;
        if(!Obj.TryGetStringField(TEXT("recipe_id"),Id) || Id.IsEmpty() || Unique.Contains(Id)
            || !Obj.TryGetStringField(TEXT("station"),Site) || !Obj.TryGetStringField(TEXT("output_item_id"),Out)
            || !Obj.TryGetArrayField(TEXT("ingredient_item_ids"),Parts) || Parts->Num()<1 || Parts->Num()>4) return false;
        Unique.Add(Id);
        Recipe R;
        if(Site=="hands") R.Site=StationType::Hands;
        else if(Site=="table") R.Site=StationType::Table;
        else if(Site=="hew") R.Site=StationType::Hew;
        else if(Site=="mold") R.Site=StationType::Mold;
        else if(Site=="rack") R.Site=StationType::Rack;
        else if(Site=="kiln_low_air") R.Site=StationType::LowAir;
        else if(Site=="kiln_open") R.Site=StationType::OpenAir;
        else return false;
        R.Result=Lookup(Out);
        if(R.Result==Empty) return false;
        for(int J=0;J<Parts->Num();J++){
            FString Part;
            if(!(*Parts)[J]->TryGetString(Part) || (R.Inputs[J]=Lookup(Part))==Empty) return false;
        }
        if(R.Site==StationType::Table && Parts->Num()!=4) return false;
        if(R.Site==StationType::Hands && Parts->Num()>2) return false;
        if(R.Site==StationType::Hew && (Parts->Num()!=1 || R.Result!=Slat)) return false;
        if(R.Site==StationType::Mold && (Parts->Num()!=1 || R.Inputs[0]!=Clay || R.Result!=Wet)) return false;
        if(R.Site==StationType::Rack && (R.Inputs[0]!=Wet || R.Result!=Dry)) return false;
        if(R.Site==StationType::Rack || R.Site==StationType::LowAir || R.Site==StationType::OpenAir){
            if(Parts->Num()!=1 || !Obj.TryGetNumberField(TEXT("seconds"),R.Seconds) || R.Seconds<=0) return false;
            if(R.Site!=StationType::Rack && (!Obj.TryGetStringField(TEXT("fuel"),Fuel) || (R.Fuel=Lookup(Fuel))==Empty)) return false;
        }
        if(FindRecipe(Parsed,R.Site,R.Inputs)) return false;
        Parsed.push_back(R);
    }
    if(!FindRecipe(Parsed,StationType::Rack,{Wet}) || !FindRecipe(Parsed,StationType::Mold,{Clay})) return false;
    Recipes=MoveTemp(Parsed);
    Body=Costs;
    UE_LOG(LogTemp,Display,TEXT("Origin loaded %d crafting rules"),int(Recipes.size()));
    return true;
}

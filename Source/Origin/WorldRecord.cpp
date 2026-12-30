// SPDX-License-Identifier: MPL-2.0
#include "WorldRecord.h"
#include "HAL/FileManager.h"
#include "Misc/Crc.h"
#include "Misc/FileHelper.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"

namespace OriginWorld {
namespace {
using namespace Grove;
constexpr uint32 Tag=0x4749524f;
constexpr uint32 Format=8,CargoFormat=7,ProductionFormat=6,RollingFormat=5,DropFormat=4,RegionFormat=3,OldFormat=2,AreaTag=0x4152474f;
constexpr int LimitBytes=64*1024*1024;
constexpr int MaxWorld=8004000;
struct Fields {
    FArchive& Ar;
    uint32 Version=Format;
    bool Ok=true;
    bool Reading()const{return Ar.IsLoading();}
    void Need(bool Condition){Ok=Ok && Condition && !Ar.IsError();}
    template<typename T> void Number(T& Value,T Min,T Max){
        if(!Ok) return;
        Ar<<Value;
        Need(Value>=Min && Value<=Max);
    }
    void Whole(int& Value,int Min=0,int Max=1000000){Number(Value,Min,Max);}
    void Real(double& Value,double Min=0.,double Max=1.e6){Number(Value,Min,Max);}
    void Flag(bool& Value){
        uint8 Byte=Value?1:0;
        if(Ok){Ar<<Byte;Need(Byte<2);Value=Byte==1;}
    }
    template<typename T> void Choice(T& Value,int Max){
        int Index=int(Value);Whole(Index,0,Max);if(Ok) Value=T(Index);
    }
    void Vector(FVector& Point,double Max=MaxWorld){
        Real(Point.X,-Max,Max);Real(Point.Y,-Max,Max);Real(Point.Z,-Max,Max);
    }
    void Turn(FQuat& Rotation){
        for(double* N:{&Rotation.X,&Rotation.Y,&Rotation.Z,&Rotation.W}) Real(*N,-1.001,1.001);
        Need(Rotation.IsNormalized());
    }
    template<class T,class F> void Sequence(std::vector<T>& List,int Cap,F Serialize){
        int N=int(List.size());
        Whole(N,0,Cap);
        if(!Ok) return;
        if(Reading()) List.resize(N);
        for(auto& Elem:List){Serialize(Elem);if(!Ok) return;}
    }
    void Outline(Shape& S){
        Choice(S.Kind,int(Shape::Round));Whole(S.X,0,2000);Whole(S.Y,0,2000);
        Whole(S.W,0,2000);Whole(S.H,0,2000);Whole(S.Depth,0,2000);Whole(S.Side,0,54);
        Sequence(S.Path,48,[&](Dot2& P){Whole(P.X,0,4000);Whole(P.Y,0,4000);});
        Need(S.Valid());
    }
    void Plan(WoodPlan& P){
        Outline(P.Base);Whole(P.Thickness,2,WoodPlan::MaxThickness);Whole(P.Basis,0,2);
        Sequence(P.Cuts,12,[&](Shape& S){Outline(S);});
        if(Ok) Need(P.Valid({4000,4000,150}));
    }
    void Wood(Item Kind,WoodObject& Data){
        if(!Inventory::Wooden(Kind)) return;
        auto& S=Data.Size;
        Whole(S.Length,1,4000);Whole(S.Width,1,4000);Whole(S.Depth,1,4000);Flag(S.Round);
        if(Kind==Part) Plan(Data.Plan);
        if(Version>=6 && Kind==Log) Real(Data.Moisture,12.,65.);
        Sequence(Data.Pockets,4096,[&](Slice& P){
            Outline(P);Whole(P.Top,0,S.Depth);
            Need(P.Depth>0 && P.Top+P.Depth<=S.Depth && P.X+P.W<=S.Length && P.Y+P.H<=S.Width);
        });
        if(Ok) Need(Data.VolumeTwice()>=0);
    }
    void Bag(Inventory& Inv){
        Choice(Inv.Left,ItemCount-1);Choice(Inv.Right,ItemCount-1);
        Wood(Inv.Left,Inv.HandWood[0]);Wood(Inv.Right,Inv.HandWood[1]);
        Whole(Inv.OnTable,0,4);
        for(int I=0;I<4;I++){
            Choice(Inv.Table[I],ItemCount-1);
            Need((I<Inv.OnTable)==(Inv.Table[I]!=Empty));
            Wood(Inv.Table[I],Inv.TableWood[I]);
        }
        for(int I=0;I<ItemCount && Ok;I++){
            Whole(Inv.Bag[I]);
            if(Inventory::Wooden(Item(I))){
                Sequence(Inv.Lumber[I],65536,[&](WoodObject& D){Wood(Item(I),D);});
                Need(int(Inv.Lumber[I].size())==Inv.Bag[I]);
            }
        }
    }
    void Progress(Record& W){
        Real(W.Body.Energy,0.,10000.);Real(W.Body.Wait,0.,1000.);
        for(auto& G:W.Body.Grime) Real(G,0.,1.);
        Choice(W.Table.Progress,2);Flag(W.Table.Mill);Flag(W.BuiltSet);
        Need(W.Table.Ready() || (!W.Table.Mill && !W.BuiltSet && W.Pack.OnTable==0));
        if(W.Table.Started()){
            Vector(W.Station);Real(W.TableAngle,-361.,361.);
        }
        if(W.BuiltSet){
            auto& D=W.Furniture;
            Whole(D.Length,1,4000);Whole(D.Breadth,1,4000);Whole(D.Height,1,4000);
            Flag(D.Ready);
            if(D.Ready){
                Plan(D.Top);Plan(D.Leg);Whole(D.Inset,0,1000);
                Whole(D.PinX,1,1000);Whole(D.PinY,1,1000);
                for(auto& Hole:D.Holes) Outline(Hole);
            }
        }
        if(Version>=6) Real(W.Clock.Seconds,0.,WorldTime::MaxSeconds);
        auto& F=W.Forms;
        if(Version>=6){
            Flag(F.Covered);
            Need(!F.Covered || W.Table.Ready());
        }
        BenchState(F);
    }
    void BenchState(BrickBench& F){
        Choice(F.InFrame,ItemCount-1);Choice(F.Board,ItemCount-1);Choice(F.Pending,ItemCount-1);Real(F.Left);
        Need((F.InFrame==Empty || F.InFrame==Wet || (Version>=8 && F.InFrame==Clay)) &&
            (F.Board==Empty || F.Board==Wet || F.Board==Dry));
        Need(F.Board==Wet?F.Pending==Dry && F.Left>0.:F.Pending==Empty && F.Left==0.);
    }
    void TerrainData(Record& W){
        auto& T=W.Soil;
        const int Size=int(T.Z.size());
        int Total=0;
        if(!Reading()) for(int I=0;I<Size;I++) if(T.Z[I]!=0.f || T.Removed[I]!=0.f) ++Total;
        Whole(Total,0,Size);
        int Prev=-1;
        for(int J=0;J<Total && Ok;J++){
            int At=Prev+1;
            if(!Reading()) while(At<Size && T.Z[At]==0.f && T.Removed[At]==0.f) ++At;
            Whole(At,Prev+1,Size-1);
            if(!Ok) break;
            Number(T.Z[At],-100.f,100.f);Number(T.Removed[At],0.f,64.f);Prev=At;
        }
        Changes(W);
    }
    void Changes(Area& W){
        int N=W.Dents.Num();Whole(N,0,2000000);
        auto Entry=[&](FIntPoint P,float H){
            Whole(P.X,-401000,401000);Whole(P.Y,-401000,401000);
            Number(H,-100.f,1.f);
            if(Ok && Reading()) W.Dents.Add(P,H);
        };
        if(Reading()){
            for(int I=0;I<N && Ok;I++) Entry({0,0},0.f);
            Need(W.Dents.Num()==N);
        }else for(auto& Pair:W.Dents) Entry(Pair.Key,Pair.Value);
        int Taken=W.Quarried.Num();Whole(Taken,0,2000000);
        auto Portion=[&](FIntPoint P){
            Whole(P.X,-400000,400000);Whole(P.Y,-400000,400000);
            if(Ok) Need(Land::RedClay(P.X,P.Y));
            if(Ok && Reading()) W.Quarried.Add(P);
        };
        if(Reading()){
            for(int I=0;I<Taken && Ok;I++) Portion({0,0});
            Need(W.Quarried.Num()==Taken);
        }else for(FIntPoint P:W.Quarried) Portion(P);
    }
    void ClayData(ClayField& Field){
        int N=int(Field.Columns.size());Whole(N,0,ClayField::MaxColumns);
        auto Column=[&](Spot P,int H){
            Whole(P.X,-ClayField::Bound,ClayField::Bound);Whole(P.Y,-ClayField::Bound,ClayField::Bound);
            Whole(H,1,ClayField::Limit);
            if(Reading() && Ok) Field.Columns.emplace(P,H);
        };
        if(Reading()){
            for(int I=0;I<N && Ok;I++) Column({},0);
            Need(int(Field.Columns.size())==N);
            if(Ok) Field.Rebuild();
        }else for(auto& Pair:Field.Columns) Column(Pair.first,Pair.second);
        int Count=int(Field.Chambers.size());Whole(Count,0,ClayField::MaxColumns);
        Need(Count==int(Field.Chambers.size()));
        for(auto& Pair:Field.Chambers){
            Spot P=Pair.first;
            Whole(P.X,-ClayField::Bound,ClayField::Bound);Whole(P.Y,-ClayField::Bound,ClayField::Bound);
            Need(P==Pair.first);
            auto& K=Pair.second.Oven;
            Choice(K.Load,ItemCount-1);Choice(K.Pending,ItemCount-1);
            Wood(K.Load,K.Wood);
            Flag(K.Limited);Real(K.Elapsed);Real(K.Duration);
            if(K.Busy()){
                if(Version>=6){
                    Choice(K.Fuel,ItemCount-1);Real(K.FuelMoisture,0.,65.);
                }else K.Fuel=Log;
                Need(K.Elapsed<K.Duration && (K.Load==Log || K.Load==Dry));
                Need((K.Fuel==Log && K.FuelMoisture>=12.) || (K.Fuel==Charcoal && K.FuelMoisture==0. && K.Load==Dry));
            }
        }
    }
    void Stand(FOriginStem& T){
        auto& Id=T.Id;
        Whole(Id.X,-10020,10020);Whole(Id.Y,-10020,10020);Whole(Id.Z,0,3);
        if(!Ok) return;
        if(Id!=FIntVector::ZeroValue){
            Need(!Land::Camp(Id.X,Id.Y));
            if(Reading()){
                auto P=Land::Site(Id.X,Id.Y,Id.Z);
                T.Base=FVector(P.X,P.Y,Land::Ground(P.X,P.Y));
                T.State.Pine.Height=P.Height;T.State.Pine.Radius=P.Radius;
            }
        }
        auto& S=T.State;
        Whole(S.Cuts,1,5);Real(S.Fall,0.,1.);Real(T.Face,-12.,12.);
        for(double& Angle:S.Angles) Real(Angle,-7.,7.);
        int N=T.Pieces.Num();
        Whole(N,0,32);
        Need((S.Cuts==5 || S.Fall==0.) && (N>0)==(S.Fall==1.));
        if(!Ok) return;
        if(Version>=6 && N) Real(T.GroundSince,0.,WorldTime::MaxSeconds);
        if(Reading()) T.Pieces.SetNum(N);
        double End=0.;
        for(auto& Part:T.Pieces){
            Real(Part.Start,0.,1200.);Real(Part.Length,39.99,1200.);Flag(Part.Taken);
            Need(FMath::Abs(Part.Start-End)<.001);
            End=Part.Start+Part.Length;
        }
        if(N) Need(FMath::Abs(End-T.Length())<.001);
    }
    void Trees(Area& W){
        int N=W.Trees.Num();Whole(N,0,100000);
        if(Reading()){
            for(int I=0;I<N && Ok;I++){
                FOriginStem T;Stand(T);
                if(Ok) W.Trees.Add(T.Id,MoveTemp(T));
            }
            Need(W.Trees.Num()==N);
        }else for(auto& Pair:W.Trees) Stand(Pair.Value);
    }
    void Builds(Area& W,bool HasDesk){
        int N=W.Objects.Num();Whole(N,0,4096);
        if(!Ok) return;
        if(Reading()) W.Objects.SetNum(N);
        int Total=0,Desks=0;
        for(auto& Object:W.Objects){
            Vector(Object.Site);Turn(Object.Axes);Flag(Object.Desk);
            if(Object.Desk) ++Desks;
            auto& Build=Object.Model;
            int Count=Build.Parts.Num();Whole(Count,2,512);
            if(!Ok) return;
            Total+=Count;Need(Total<=16384);
            if(!Ok) return;
            if(Reading()) Build.Parts.SetNum(Count);
            for(auto& Member:Build.Parts){
                Vector(Member.Position,500000.);Turn(Member.Rotation);
                auto& Joint=Member.Mate;
                Whole(Joint.Fixed.Piece,-1,Count-1);Whole(Joint.Fixed.Face,-1,20000);
                Whole(Joint.Moving,-1,20000);Flag(Joint.Flip);
                for(auto& V:Joint.Offset) Whole(V,-9999,9999);
                if(Reading()){
                    Grove::Pile P;
                    P.Kind=Part;P.Count=1;
                    Plan(P.Example.Plan);
                    if(!Ok) return;
                    P.Key=GeometryKey(P.Example.Plan);
                    auto Data=MakeShared<Mating::ShapeData>();
                    Need(Data->Build(P));
                    Member.Data=Data;
                }else{
                    if(!Member.Data){Ok=false;return;}
                    auto P=Member.Data->Plan;Plan(P);
                }
                if(!Ok) return;
            }
            if(Reading()) Build.Measure();
        }
        Need(Desks==(HasDesk?1:0));
    }
    void Dropped(Area& W,FIntPoint Region){
        int N=W.Drops.Num();Whole(N,0,1000000);
        if(Reading()) Need(int64(N)*34<=Ar.TotalSize()-Ar.Tell());
        if(!Ok) return;
        if(Reading()) W.Drops.Reserve(N);
        for(int I=0;I<N && Ok;I++){
            auto& D=Reading()?W.Drops.AddDefaulted_GetRef():W.Drops[I];
            Vector(D.Site);Real(D.Yaw,-UE_DOUBLE_PI,UE_DOUBLE_PI);
            Flag(D.Mud);Flag(D.Snapped);
            Need(SiteRegion(D.Site)==Region && !(D.Mud && D.Snapped) && !D.Active);
            if(Version>=5){
                Real(D.Roll,-UE_DOUBLE_PI,UE_DOUBLE_PI);Vector(D.Normal,1.001);
                Need(D.Normal.Z>.05 && D.Normal.IsNormalized());
                Whole(D.Length,0,12000);
                if(D.Round()){
                    Need(!D.Mud && !D.Snapped);
                    Whole(D.Diameter,1,4000);Whole(D.Tip,1,D.Diameter);Whole(D.Riven,0,3);
                    if(Version>=6){Real(D.Moisture,12.,65.);Real(D.GroundSince,0.,WorldTime::MaxSeconds);}
                }
            }
            if(!D.Mud && !D.Round()) Plan(D.Plan);
        }
    }
    void Container(Carrier& C){
        Vector(C.Site);
        Real(C.Angle,-180.,180.);
        Flag(C.Box.Wheels);
        Sequence(C.Box.Goods,Freight::Slots,[&](Freight::Unit& U){
            Choice(U.Kind,ItemCount-1);Need(Freight::Accepts(U.Kind));
            if(Ok) Wood(U.Kind,U.Data);
        });
        if(Ok) Need(C.Box.Valid());
    }
    void Storage(Area& W,FIntPoint Region){
        int N=W.Cargo.Num();Whole(N,0,65536);
        for(int I=0;I<N && Ok;I++){
            auto& C=Reading()?W.Cargo.AddDefaulted_GetRef():W.Cargo[I];
            Container(C);
            if(Ok) Need(SiteRegion(C.Site)==Region);
        }
    }
    void Workplaces(Area& W,FIntPoint Region){
        int N=W.Racks.Num();Whole(N,0,65536);
        for(int I=0;I<N && Ok;I++){
            auto& R=Reading()?W.Racks.AddDefaulted_GetRef():W.Racks[I];
            Vector(R.Site);Real(R.Angle,-180.,180.);
            Real(R.Job.Sampled,0.,WorldTime::MaxSeconds);
            Flag(R.Job.Form.Covered);BenchState(R.Job.Form);
            if(Ok) Need(SiteRegion(R.Site)==Region);
        }
    }
    bool Run(Record& W){
        Vector(W.Eye);Real(W.Yaw,-1.e9,1.e9);Real(W.Pitch,-90.,90.);
        Bag(W.Pack);
        Progress(W);
        TerrainData(W);
        Trees(W);
        ClayData(W.Clay);
        Builds(W,W.BuiltSet && !W.Furniture.Ready);
        if(Version>=7 && Ok){
            Flag(W.Hauling);
            if(W.Hauling){
                Container(W.Transit);
                Need(W.Pack.Bare() && W.Transit.Box.CanMove() && (W.Transit.Site-W.Eye).Size2D()<350.);
            }
        }
        return Ok && !Ar.IsError();
    }
};
uint32 Checksum(const TArray<uint8>& Bytes){
    return FCrc::MemCrc32(Bytes.GetData(),Bytes.Num()-4);
}
// The main file is the commit point. It contains player state, global jobs
// and a small directory. Only changed regions are encoded on the next save.
bool IndexFields(FArchive& Ar,Directory& Entries,int64 Generation){
    Fields Codec{Ar};
    int Count=Entries.Num();
    Codec.Whole(Count,0,1000000);
    auto Item=[&](FIntPoint Key,Page Data){
        Codec.Whole(Key.X,-1260,1260);Codec.Whole(Key.Y,-1260,1260);
        Codec.Number<int64>(Data.Modified,1,Generation);
        Codec.Whole(Data.Bytes,24,LimitBytes);Codec.Whole(Data.Taken,0,8192);
        if(!Codec.Ok) return;
        Ar<<Data.Check;
        if(Ar.IsLoading()) Entries.Add(Key,Data);
    };
    if(Ar.IsLoading()){
        for(int I=0;I<Count && Codec.Ok;I++) Item({},Page{});
    }else for(const auto& Pair:Entries) Item(Pair.Key,Pair.Value);
    return Codec.Ok && Count==Entries.Num() && !Ar.IsError();
}
bool AreaFields(FArchive& Ar,FIntPoint Key,Area& Data){
    uint32 Magic=AreaTag,Version=Format;
    FIntPoint At=Key;
    Ar<<Magic<<Version<<At.X<<At.Y;
    if(Ar.IsError() || Magic!=AreaTag || (Version!=Format && Version!=CargoFormat && Version!=ProductionFormat && Version!=RollingFormat && Version!=DropFormat && Version!=RegionFormat) || At!=Key) return false;
    Fields Codec{Ar,Version};
    Codec.Changes(Data);
    Codec.Trees(Data);
    Codec.Builds(Data,false);
    if(Version>=4 && Codec.Ok) Codec.Dropped(Data,Key);
    if(Version>=7 && Codec.Ok) Codec.Storage(Data,Key);
    if(Version>=8 && Codec.Ok) Codec.Workplaces(Data,Key);
    if(!Codec.Ok || Ar.IsError() || Data.Empty()) return false;
    for(const auto& Pair:Data.Dents) if(SampleRegion(Pair.Key)!=Key) return false;
    for(FIntPoint Sample:Data.Quarried) if(SampleRegion(Sample)!=Key) return false;
    for(const auto& Pair:Data.Trees)
        if(Pair.Key==FIntVector::ZeroValue || TreeRegion(Pair.Key)!=Key) return false;
    for(const auto& Object:Data.Objects) if(!Regional(Object) || SiteRegion(Object.Site)!=Key) return false;
    return true;
}
int TakenCount(const Area& Data){
    int Taken=0;
    for(const auto& Pair:Data.Trees) for(const auto& Part:Pair.Value.Pieces) Taken+=int(Part.Taken);
    return Taken;
}
bool Contents(const FString& Name,const Page& Expected,TArray<uint8>& Bytes){
    return Expected.Bytes>=24 && Expected.Bytes<=LimitBytes &&
        IFileManager::Get().FileSize(*Name)==Expected.Bytes && FFileHelper::LoadFileToArray(Bytes,*Name) &&
        Bytes.Num()==Expected.Bytes && FCrc::MemCrc32(Bytes.GetData(),Bytes.Num())==Expected.Check;
}
bool PutArea(const FString& Name,const Page& Expected,const TArray<uint8>& Bytes){
    const FString Temp=Name+TEXT(".tmp");
    TArray<uint8> Check;
    return FFileHelper::SaveArrayToFile(Bytes,*Temp) && Contents(Temp,Expected,Check) && Check==Bytes &&
        IFileManager::Get().Move(*Name,*Temp,true,false,false,true);
}
bool Inspect(const FString& Name,TArray<uint8>& Data,int64& Generation,bool& Unsupported,uint32& Version){
    int64 Length=IFileManager::Get().FileSize(*Name);
    if(Length<24 || Length>LimitBytes || !FFileHelper::LoadFileToArray(Data,*Name) || Length!=Data.Num()) return false;
    uint32 Magic=0,Stored=0;
    FMemoryReader Reader(Data);
    Reader<<Magic<<Version<<Generation;
    Reader.Seek(Data.Num()-4);Reader<<Stored;
    if(Reader.IsError() || Magic!=Tag || Stored!=Checksum(Data)) return false;
    if(Version!=Format && Version!=CargoFormat && Version!=ProductionFormat && Version!=RollingFormat && Version!=DropFormat && Version!=RegionFormat && Version!=OldFormat){Unsupported=true;return false;}
    return Generation>0 && Generation<MAX_int64-1;
}
}

FString Slots::File(int Side)const{return Path/(Side?TEXT("WorldB.bin"):TEXT("WorldA.bin"));}
FString Slots::AreaFile(const FString& Folder,int Side,FIntPoint Key){
    return Folder/TEXT("Regions")/FString::Printf(TEXT("%d_%d_%c.bin"),Key.X,Key.Y,Side?'B':'A');
}
bool Slots::Fetch(const FString& Folder,int Side,FIntPoint Key,const Page& Expected,Area& Out){
    TArray<uint8> Bytes;
    if(!Contents(AreaFile(Folder,Side,Key),Expected,Bytes)) return false;
    FMemoryReader Reader(Bytes);
    return AreaFields(Reader,Key,Out) && Reader.Tell()==Bytes.Num() && Expected.Taken==TakenCount(Out);
}
bool Slots::Read(Record& World){
    Current=-1;Revision=0;Protected=Recovered=Legacy=RepairAll=false;Index.Reset();
    if(Path.IsEmpty()) return false;
    TArray<uint8> Data[2];
    int64 Gens[2]={};
    uint32 Versions[2]={};
    bool Found=false;
    auto& Files=IFileManager::Get();
    for(int I=0;I<2;I++){
        if(!Files.FileExists(*File(I))) continue;
        Found=true;
        if(!Inspect(File(I),Data[I],Gens[I],Protected,Versions[I])){
            Gens[I]=0;Recovered=true;
        }
    }
    const int Recent=Gens[1]>Gens[0]?1:0;
    for(int I:{Recent,1-Recent}){
        if(!Gens[I]) continue;
        FMemoryReader Reader(Data[I]);
        Reader.Seek(16);
        Record Temp;
        Directory Entries;
        Fields Codec{Reader,Versions[I]};
        const bool Old=Versions[I]==OldFormat;
        if(!Codec.Run(Temp) || (!Old && !IndexFields(Reader,Entries,Gens[I])) ||
           Reader.Tell()!=Data[I].Num()-4){Recovered=true;continue;}
        const FIntPoint Cell(Grove::Land::Cell(Temp.Eye.X),Grove::Land::Cell(Temp.Eye.Y));
        bool Complete=true;
        // A leftover manifest signals an interrupted transaction. Verify the
        // affected generation fully before accepting it as a recovery source.
        const bool Unfinished=Files.FileExists(*(File(I)+TEXT(".tmp")));
        for(const auto& Pair:Entries){
            if(RadiusTo(Cell,Pair.Key)<=RequiredCells){
                if(!Fetch(Path,I,Pair.Key,Pair.Value,Temp.Updates.Add(Pair.Key))){Complete=false;break;}
            }else if(Unfinished){
                TArray<uint8> Raw;
                if(!Contents(AreaFile(Path,I,Pair.Key),Pair.Value,Raw)){Complete=false;break;}
            }
        }
        if(!Complete){Recovered=true;continue;}
        Current=I;Revision=Gens[I];Legacy=Old;Index=MoveTemp(Entries);
        RepairAll=Recovered || Gens[1-I]!=Revision-1 || Versions[1-I]!=Format;
        World=MoveTemp(Temp);
        return true;
    }
    Protected=Found;return false;
}
bool Slots::Store(Record& World){
    if(Path.IsEmpty() || Protected) return false;
    auto& Files=IFileManager::Get();
    const int Destination=Current==0?1:0;
    const FString Target=File(Destination),Temp=Target+TEXT(".tmp");
    if(!Files.MakeDirectory(*(Path/TEXT("Regions")),true)) return false;
    const bool SyncAll=RepairAll || Files.FileExists(*Temp) || !Files.FileExists(*Target);
    TArray<uint8> Check;
    int64 Seen=0;bool Newer=false;uint32 Version=0;
    int64 Next=Revision+1;
    if(Files.FileExists(*Target)){
        const bool Valid=Inspect(Target,Check,Seen,Newer,Version);
        if(Newer || (Valid && Seen>=Next && !Recovered)) return false;
    }
    TArray<uint8> Data;
    FMemoryWriter Writer(Data);
    uint32 Magic=Tag,VersionOut=Format,Sum=0;
    Writer<<Magic<<VersionOut<<Next;
    Fields Codec{Writer};
    if(!Codec.Run(World) || Data.Num()>LimitBytes-4) return false;
    Directory Entries=Index;
    Written=Mirrored=0;
    // The live generation is never modified. The marker survives interrupted
    // writes and forces a complete repair of the inactive slot on retry.
    const TArray<uint8> Marker{0x54,0x4D,0x50};
    if(!FFileHelper::SaveArrayToFile(Marker,*Temp)) return false;
    for(auto& Pair:World.Updates){
        const FIntPoint Key=Pair.Key;
        if(Pair.Value.Empty()){Entries.Remove(Key);continue;}
        TArray<uint8> Raw;
        FMemoryWriter Payload(Raw);
        if(!AreaFields(Payload,Key,Pair.Value) || Raw.Num()>LimitBytes) return false;
        const Page Info{Next,Raw.Num(),FCrc::MemCrc32(Raw.GetData(),Raw.Num()),TakenCount(Pair.Value)};
        if(!PutArea(AreaFile(Path,Destination,Key),Info,Raw)) return false;
        Entries.Add(Key,Info);++Written;
    }
    for(const auto& Pair:Index){
        if(World.Updates.Contains(Pair.Key) || (!SyncAll && Pair.Value.Modified<Revision)) continue;
        TArray<uint8> Raw;
        if(!Contents(AreaFile(Path,Current,Pair.Key),Pair.Value,Raw) ||
           !PutArea(AreaFile(Path,Destination,Pair.Key),Pair.Value,Raw)) return false;
        ++Mirrored;
    }
    if(!IndexFields(Writer,Entries,Next) || Data.Num()>LimitBytes-4) return false;
    Writer<<Sum;
    Sum=Checksum(Data);
    Writer.Seek(Data.Num()-4);Writer<<Sum;
    if(!FFileHelper::SaveArrayToFile(Data,*Temp) || !Inspect(Temp,Check,Seen,Newer,Version) ||
       Seen!=Next || Check!=Data || !Files.Move(*Target,*Temp,true,false,false,true)) return false;
    Current=Destination;Revision=Next;Index=MoveTemp(Entries);
    Recovered=Legacy=RepairAll=false;
    return true;
}
}

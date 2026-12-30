// SPDX-License-Identifier: MPL-2.0
#pragma once
#if !UE_BUILD_SHIPPING
// Exercises map space, rendering and the actual scheduler inside an isolated
// game, with the same game thread and component updates used during play.
struct FOriginTravelTrial {
    using V=FVector;
    static bool Local(const AOriginWalker& W){
        return W.GetActorLocation().GetAbsMax()<=Grove::Land::AnchorLimit &&
            W.MapPosition().Equals(W.EyesOnMap(),.001) &&
            W.MapLayer->GetComponentLocation().Equals(-W.SceneOrigin,.001);
    }
    static bool Placed(const AOriginWalker& W){
        if(W.LocalProps.Num()!=1 || W.Objects.Num()!=1 || W.Props.Num()!=1 || !W.Props[0]) return false;
        return W.Props[0]->GetComponentLocation().Equals(W.ScenePoint(W.Objects[0].Site),.001) &&
            W.Bench->GetComponentLocation().Equals(W.ScenePoint(W.Station),.001);
    }
    static bool Walls(const AOriginWalker& W){
        const auto* Wall=W.Furnace->GetProcMeshSection(1);
        if(!Wall || Wall->ProcVertexBuffer.IsEmpty() ||
            !W.Furnace->GetComponentLocation().Equals(W.ScenePoint(W.ClayPivot),.001)) return false;
        double Peak=0.,Absolute=0.;
        for(const auto& Vertex:Wall->ProcVertexBuffer){
            const V P=Vertex.Position;
            const V Map=P+W.ClayPivot;
            if(P.GetAbsMax()>4000.) return false;
            Peak=FMath::Max(Peak,(P-V(FVector3f(P))).GetAbsMax());
            Absolute=FMath::Max(Absolute,(Map-V(FVector3f(Map))).GetAbsMax());
        }
        UE_LOG(LogTemp,Display,TEXT("World precision wallVertices=%d absoluteFloatErrorCm=%.6f localFloatErrorCm=%.6f"),
            Wall->ProcVertexBuffer.Num(),Absolute,Peak);
        return Peak<.001 && Absolute>.1;
    }
    template<class Trial,class Input,class Check>
    static bool Far(AOriginWalker& W,Input Key,Check Verify,int N,double& Wait,bool Read){
        using namespace Grove;
        const FIntVector Id(9995,-9997,0);
        const V Tree=Trial::Place(Id);
        const auto Red=Land::Bank(-2499,2498);
        const V Bank(double(Red.X)*Land::Grid,double(Red.Y)*Land::Grid,0.);
        const V Stop=Bank+V(.125,.875,0.);
        W.GameMenu.StreamMode=1;W.SaveClock=-10000.;
        auto Notch=[&](){
            const int I=Trial::At(W,Id);
            return I>0 && W.Stems[I].State.Cuts==1 && W.Roots[I] &&
                W.Roots[I]->GetComponentLocation().Equals(W.ScenePoint(Tree),.001);
        };
        if(Read){
            Verify(W.Saves.Revision==1 && !W.ReadOnlyWorld && Local(W) &&
                (W.MapPosition()-Stop).Size2D()<.001 && W.SafeFeet(W.MapPosition()),TEXT("far save restores fractional position"));
            Verify(Placed(W) && Walls(W) && W.Masonry.Chambers.size()==2 && W.Quarried.Num()==1 &&
                !W.DigOut(Bank,false),TEXT("far assembly bench kiln and clay after restart"));
            Trial::Goto(W,Tree-V(104,0,0));
            Verify(Local(W) && Notch() && W.Objects.IsEmpty() && !W.HasClayMesh(),TEXT("far notch restored on opposite side"));
            Trial::Goto(W,V(-120.,0.,0.));
            Verify(W.SceneOrigin.IsZero() && Local(W) && W.Objects.Num()==1 && W.HasClayMesh(),TEXT("camp after far restart"));
            Trial::Goto(W,Stop);
            Verify(Local(W) && Placed(W) && Walls(W) && !W.DigOut(Bank,false),TEXT("distant structures after round trip"));
            return true;
        }
        if(N==0){
            bool Stable=true;
            for(double Sign:{1.,-1.}){
                Trial::Goto(W,V(-120.,0.,0.));
                V Before(Sign*(Land::AnchorLimit-.125),Sign*1120.,0.);
                Trial::Goto(W,Before);
                const FIntPoint Cell(Land::Cell(Before.X),Land::Cell(Before.Y));
                auto* Patch=W.Tiles.Find(Cell);
                if(!Patch){Stable=false;break;}
                auto* Mesh=Patch->Mesh;
                V Origin=Mesh->GetComponentLocation()+W.SceneOrigin;
                const int Count=W.AnchorChanges;
                for(int J=0;J<128;++J){
                    V P=Before+V(J%2?0.:Sign*.25,0.,0.);
                    P.Z=164.+W.SoilOffset(P);
                    W.MoveOnMap(P);W.Stream(.016);
                    Stable&=W.MapPosition().Equals(P,.0001) && Local(W) &&
                        W.AnchorChanges==Count+1 && (Mesh->GetComponentLocation()+W.SceneOrigin).Equals(Origin,.0001);
                }
                Stable&=Trial::Solid(W,Cell);
            }
            Verify(Stable,TEXT("stable origin while crossing both seams repeatedly"));
            Trial::Goto(W,Tree-V(104,0,0));W.TestAim(Tree+V(0,0,107));
            Verify(Local(W) && Trial::At(W,Id)>0 && Trial::Solid(W,{Id.X,Id.Y}),TEXT("tree reachable near southeast boundary"));
        }else if(N<=2){
            Key(EKeys::LeftMouseButton,N==1);
            Wait=N==1?.12:.78;
        }else{
            Verify(Notch(),TEXT("mouse chop at distant tree"));
            Trial::Goto(W,Stop);
            const auto P=ClayField::Snap(Bank.X,Bank.Y+265.);
            for(int X=-1;X<=1;++X) for(int Y=-1;Y<=1;++Y)
                if(X || Y) W.Masonry.Columns[{P.X+X,P.Y+Y}]=2;
            W.Masonry.Rebuild();
            if(!Trial::SetCamp(W)){Verify(false,TEXT("distant workshop fixtures"));return true;}
            W.Station=Bank-V(380.,0.,0.);
            W.Station.Z=W.SoilOffset(W.Station);W.Bench->SetRelativeLocation(W.Station);
            auto Object=W.Objects[0];
            Object.Site=Bank+V(342.25,0.,0.);
            Object.Site.Z=W.SoilOffset(Object.Site);
            W.MarkRegion(OriginWorld::SiteRegion(Object.Site));W.Objects.Add(MoveTemp(Object));
            W.SortStructures();W.DrawStructure();
            const auto H=W.SoilOffset(Bank);
            Verify(Local(W) && W.DigOut(Bank,true) && W.SoilOffset(Bank)<H-6.9 &&
                Trial::Solid(W,{Land::Cell(Bank.X),Land::Cell(Bank.Y)}),TEXT("remote clay edit matches mesh"));
            W.MoveOnMap(Stop+V(0.,0.,164.+W.SoilOffset(Stop)));
            Verify(Walls(W) && W.SafeFeet(W.MapPosition()),TEXT("far kiln uses small local vertices"));
            Verify(W.SaveWorld() && W.Saves.Revision==1,TEXT("distant absolute save"));
            Trial::Goto(W,Tree-V(104,0,0));
            Verify(Notch() && Local(W),TEXT("remote cut survives unload"));
            Trial::Goto(W,Stop);
            Verify(Placed(W) && Local(W) && !W.DigOut(Bank,false),TEXT("reloaded object agrees with map"));
            UE_LOG(LogTemp,Display,TEXT("World origin shifts=%d x=%.3f y=%.3f localX=%.3f localY=%.3f"),
                W.AnchorChanges,W.MapPosition().X,W.MapPosition().Y,W.GetActorLocation().X,W.GetActorLocation().Y);
            return true;
        }
        return false;
    }

    struct Stats {
        int Trees=0,Ground=0,Vertices=0;
        int64 Bytes=0;
    };
    template<class Trial>
    static bool Sample(AOriginWalker& W,FIntPoint Centre,int Radius,bool Reduced,Stats& Data){
        Data={};
        for(int X=-Radius;X<=Radius;++X) for(int Y=-Radius;Y<=Radius;++Y){
            const auto Key=Centre+FIntPoint(X,Y);
            const auto* Patch=W.Tiles.Find(Key);
            if(!Patch || Patch->Reduced!=Reduced || !Trial::Solid(W,Key)) return false;
            Data.Trees+=Patch->Slots.Num();
            for(int I=0;I<3;++I){
                const auto* Section=Patch->Mesh->GetProcMeshSection(I);
                if(!Section) return false;
                const auto& Vertices=Section->ProcVertexBuffer;
                if(!I) Data.Ground+=Vertices.Num();
                Data.Vertices+=Vertices.Num();
                Data.Bytes+=Vertices.GetAllocatedSize()+Section->ProcIndexBuffer.GetAllocatedSize();
            }
        }
        return true;
    }
    template<class Trial,class Check>
    static bool Device(AOriginWalker& W,Check Verify,int N,double& Wait){
        static int Phase=0;
        static Stats Full,Lite,Emergency;
        static int Slot=-1;
        const FIntPoint Centre(53,-41);
        const FIntVector Id(Centre.X,Centre.Y,0);
        const V Tree=Trial::Place(Id);
        W.NextMemoryCheck=FPlatformTime::Seconds()+60.;
        W.SaveClock=-10000.;Wait=0.;
        if(N>1400){Verify(false,TEXT("detail transition timeout"));return true;}
        if(!N){
            W.GameMenu.StreamMode=2;
            W.DeviceSample(16384,8000,8);
            Trial::Goto(W,Tree-V(104,0,0));
            Slot=Trial::At(W,Id);
            if(Slot<=0){Verify(false,TEXT("fixture missing"));return true;}
            W.FocusTree=Slot;
            W.HitStem(Tree+V(-104.,0.,107.),V(201.,0.,0.));
            Verify(W.Stems[Slot].State.Cuts==1,TEXT("notch before detail change"));
            return false;
        }
        auto Same=[&](){return Trial::At(W,Id)==Slot && W.Stems[Slot].State.Cuts==1 && W.Roots[Slot] &&
            W.Roots[Slot]->GetComponentLocation().Equals(W.ScenePoint(Tree),.001);};
        if(Phase==0 && Sample<Trial>(W,Centre,3,false,Full)){
            W.GameMenu.StreamMode=0;W.DeviceSample(8192,3600,4);W.Stream(.016);
            Verify(W.RadiusTiles==3 && W.Reduced && !W.GameMenu.MemoryLimited && Same(),TEXT("automatic 8 GiB profile"));
            Phase=1;
        }else if(Phase==1 && Sample<Trial>(W,Centre,3,true,Lite)){
            Verify(Full.Ground==Lite.Ground && Full.Trees==Lite.Trees && Lite.Trees==196 &&
                Lite.Bytes*3<Full.Bytes*2 && W.Tiles.Num()==49 && W.SpareMeshes.Num()<=10 && Same(),
                TEXT("smaller buffers with identical ground and tree slots"));
            W.GameMenu.StreamMode=2;
            W.DeviceSample(8192,480,4);W.Stream(.016);
            Verify(W.RadiusTiles==2 && W.GameMenu.MemoryLimited && W.Tiles.Num()==25 &&
                W.SpareMeshes.Num()<=4 && Sample<Trial>(W,Centre,2,true,Emergency) && Same(),
                TEXT("critical memory clamps even long range"));
            W.DeviceSample(8192,890,4);W.Stream(.016);
            Verify(W.RadiusTiles==2 && W.Critical,TEXT("memory hysteresis"));
            W.DeviceSample(16384,8192,8);W.Stream(.016);
            Verify(W.GameMenu.StreamMode==2 && W.RadiusTiles==6 && !W.Reduced && Same(),TEXT("manual range restored"));
            Phase=2;
        }else if(Phase==2){
            Stats Back;
            if(!Sample<Trial>(W,Centre,3,false,Back)) return false;
            Verify(Back.Vertices==Full.Vertices && Back.Bytes==Full.Bytes && Same(),TEXT("original detail and cut after recovery"));
            W.GameMenu.StreamMode=1;W.Stream(.016);
            W.GameMenu.StreamMode=2;W.Stream(.016);
            W.GameMenu.StreamMode=1;W.Stream(.016);
            Phase=3;
        }else if(Phase==3){
            Stats Back;
            if(!Sample<Trial>(W,Centre,3,true,Back)) return false;
            Verify(Back.Vertices==Lite.Vertices && Same(),TEXT("stale jobs cannot undo detail change"));
            UE_LOG(LogTemp,Display,TEXT("World buffers full=%lld low=%lld critical=%lld vertices=%d/%d ground=%d trees=%d frames=%d"),
                Full.Bytes,Lite.Bytes,Emergency.Bytes,Full.Vertices,Lite.Vertices,Lite.Ground,Lite.Trees,N);
            return true;
        }
        return false;
    }
};
#endif

// Development only, -DenRegression -CampaignQA. Use the test save and live world.
// Follow the flow grid with swept steps. Accelerate time and damage for route coverage.
static int TrialFrame=0, Problems=0, CellsWalked=0, PriorKills=0, PriorScore=0;
const int N=TrialFrame++, StageNo=N/24, K=N%24, Realm=StageNo/5, Depth=StageNo%5;
auto Check=[&](bool Pass,const TCHAR* What){
    if(!Pass){ ++Problems; UE_LOG(LogTemp,Error,TEXT("CAMPAIGN floor=%d step=%d %s"),StageNo,K,What); }
};
auto Snap=[&](const TCHAR* Name){
    FScreenshotRequest::RequestScreenshot(FPaths::Combine(FPaths::ProjectSavedDir(),Name),false,false);
};
auto Tap=[&](FKey Key){TestPress=Key;ReadControls(.033f);TestPress=FKey();};
auto Walk=[&](FIntPoint Goal){
    RebuildFlow();
    TArray<FIntPoint> Route;
    auto Cost=[&](FIntPoint C){return IsWalkable(C)?Flow[C.Y*Layout->Width+C.X]:-1;};
    if(Cost(Goal)<0){Check(false,TEXT("unreachable goal"));return;}
    while(Cost(Goal)>0){
        Route.Add(Goal);
        const int Prev=Cost(Goal)-1;
        for(auto D:{FIntPoint(1,0),FIntPoint(-1,0),FIntPoint(0,1),FIntPoint(0,-1)})
            if(Cost(Goal+D)==Prev){Goal+=D;break;}
        if(Cost(Goal)!=Prev){Check(false,TEXT("broken flow"));return;}
    }
    while(!Route.IsEmpty()){
        const FVector Dest=Center(Route.Pop());
        const FVector Move=(Dest-HeroPosition)/12;
        for(int J=0;J<12;++J)HeroPosition=Slide(HeroPosition,Move,46);
        if(!HeroPosition.Equals(Dest,.5f)){Check(false,TEXT("collision on route"));return;}
        ++CellsWalked;
    }
    Hero.Actor->SetActorLocation(HeroPosition);
    UpdateCamera(0,true);
};
if(N==0){
    FoundSave=false;
    Tap(EKeys::Enter);
    Check(InHall,TEXT("new run"));
}
if(N>=360){
    if(N==360){
        HeroPosition=Portal(3);Tap(EKeys::R);
        auto* Disk=Cast<UDenRunSave>(UGameplayStatics::LoadGameFromSlot(SaveSlot,0));
        Check(Screen==5 && Relics==63 && RunSlain>0 && Disk && Disk->Complete && Disk->RunSlain==RunSlain && Disk->TopScore>=RunScore,TEXT("victory save"));
    }
    if(N==363)Snap(TEXT("CampaignWin.png"));
    if(N==366){
        UE_LOG(LogTemp,Display,TEXT("CAMPAIGN END floors=15 cells=%d kills=%d score=%d relics=%d failures=%d"),CellsWalked,RunSlain,RunScore,Relics,Problems);
        FPlatformMisc::RequestExit(false);
    }
    return;
}
if(K==0){
    if(Depth==0){
        HeroPosition=Portal(Realm)+FVector(0,110,0);
        if(Realm>0)Tap(EKeys::R);
        Tap(EKeys::R);
    }
    Check(!InHall && IsExpedition() && Level==Realm && FloorIndex==Depth && Keys==0 && !GateOpen,TEXT("floor entry"));
    if(InHall || !IsExpedition() || Nests.Num()<NestGoal()){UE_LOG(LogTemp,Error,TEXT("CAMPAIGN stopped on entry"));FPlatformMisc::RequestExit(false);return;}
    Invulnerable=100;
    if(!StageNo){
        Tap(EKeys::F9);Check(!ShowPops,TEXT("numbers off"));Tap(EKeys::F9);
        Tap(EKeys::F10);Check(ReducedFlash,TEXT("reduced flash"));Tap(EKeys::F10);
        Tap(EKeys::Tab);Check(Screen==3,TEXT("map"));Tap(EKeys::Tab);
    }
}
if(K==1){
    Walk(Layout->VaultEntry);Interact();Check(IsWalkable(Layout->VaultDoor),TEXT("treasury wall"));
    Walk(Layout->Vault);Interact();Check(Gold>=20,TEXT("treasury loot"));
}
if(K==2){
    Walk(Layout->SecretEntry);Interact();Check(SecretOpen,TEXT("secret"));
    Walk(Layout->Cache);Interact();Check(CacheOpen && (Relics&(1<<(Realm*2))),TEXT("relic"));
}
if(K==3){
    for(int J=0;J<2;++J){Walk(ObjectiveCell());Interact();}
    Check(Keys==2 && !GateOpen,TEXT("keys"));
}
if(K>=4 && K<=9){
    for(int J=0;J<2 && !GateOpen;++J){
        const FIntPoint Target=ObjectiveCell();
        Walk(Target);
        for(auto& Nest:Nests)if(Tile(Nest.Center)==Target && Nest.Health>0){DamageNest(Nest,9999);break;}
    }
}
if(K==10){
    Check(GateOpen && ObjectiveCell()==Layout->Boss,TEXT("arena compass"));
    Walk(Layout->Boss);
    ExpeditionTick(.1f);
}
if(K>=11 && K<=16 && !Finale()){
    for(int J=0;J<32 && PendingRaid>0;++J)ExpeditionTick(.1f);
    if(K%2==0){
        for(auto& Enemy:Foes)if(Enemy.InRush && Enemy.Health>0)DamageEnemy(Enemy,9999);
        ExpeditionTick(.1f);
    }
}
if(K==12 && Finale()){
    for(auto& Enemy:Foes)if(Enemy.Type==3 && Enemy.Health>0)DamageEnemy(Enemy,99999);
    Check(IsValid(DropActor),TEXT("boss drop"));
    if(IsValid(DropActor)){Walk(ObjectiveCell());HeroPosition=DropActor->GetActorLocation();HeroPosition.Z=0;Fight(.033f);}
    Check(HasSeal(Realm),TEXT("guardian seal"));
}
if(K==13 && Depth==0)Snap(*FString::Printf(TEXT("CampaignRush%d.png"),Realm));
if(K==17){
    Check(BossDefeated && ObjectiveCell()==Layout->Exit && RunSlain>PriorKills && RunScore>PriorScore,TEXT("clear and tally"));
    PriorKills=RunSlain; PriorScore=RunScore;
}
if(K==18){
    Walk(Layout->Exit);Fight(.033f);
    Check(RunSlain==PriorKills && Fallen==0 && RunScore==PriorScore && Saved && Saved->RunSlain==PriorKills,TEXT("checkpoint tally"));
    if(StageNo==0){
        Tap(EKeys::Escape);Check(Screen==2,TEXT("pause"));
        Tap(EKeys::M);Check(Screen==0 && RunSlain==0,TEXT("title reset"));
        Saved=Cast<UDenRunSave>(UGameplayStatics::LoadGameFromSlot(SaveSlot,0));
        if(Saved)Tap(EKeys::Enter);
        Check(InHall && RunSlain==PriorKills && RunScore==PriorScore && TopStreak>0,TEXT("continue score"));
        HeroPosition=Portal(0);Tap(EKeys::R);
    }
    UE_LOG(LogTemp,Display,TEXT("CAMPAIGN cleared %d score=%d kills=%d"),StageNo+1,RunScore,RunSlain);
}
if(!InHall && IsExpedition()){
    RunTime+=.033f;
    Rehearse(.033f);UpdateEffects(.033f);
}
UpdateCamera(.033f);
return;

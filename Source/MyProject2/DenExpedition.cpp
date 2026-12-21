#include "GoblinDen.h"
#include "Components/PointLightComponent.h"
#include "Camera/CameraActor.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/Engine.h"
#include "UnrealClient.h"
#include "RenderTimer.h"
#include "HAL/IConsoleManager.h"
#include "RHIGlobals.h"
#include "Misc/FileHelper.h"

const TCHAR* AGoblinDenMode::FloorTitle() const
{
    if(Gauntlet) return TEXT("The Gauntlet");
    if(Crypt) return TEXT("The Forgotten Crypt");
    static const TCHAR* Titles[][5]={
        {TEXT("Forgotten Abbey"), TEXT("Goblin Warrens"), TEXT("Drowned Crypt"), TEXT("Fungal Cathedral"), TEXT("Heart of Rootvein")},
        {TEXT("Forsaken Village"), TEXT("Whispering Woods"), TEXT("Hanging Gardens"), TEXT("Kingdom in Ruins"), TEXT("Briar Throne")},
        {TEXT("Ashen Approach"), TEXT("Black Foundry"), TEXT("River of Embers"), TEXT("The Citadel"), TEXT("Last Furnace")}
    };
    return Titles[Level][FloorIndex];
}

// A connected spine with independently rolled lateral links. The two western
// vaults and the eastern gate have one entrance each, outside the random cuts.
void AGoblinDenMode::PlanExpedition()
{
    auto& D=Expedition;
    D=FDenLayout{};
    D.Width=80; D.Height=60;
    D.Cells.Init(0,D.Width*D.Height);
    FRandomStream R(3571+Level*3217+FloorIndex*131);
    if(Gauntlet) { PlanGauntlet(); return; }
    if(Crypt) { PlanCrypt(); return; }
    if(Level==0 && FloorIndex==0) { PlanAbbey(); PartitionRooms(); return; }
    // Per-run luck: which corner hides the reliquary, where the waystones stand, whether a chest bites.
    FRandomStream Luck(RunSeed*31+Level*977+FloorIndex*131+7);
    D.Zones.Init(DenZone::None,D.Cells.Num());
    auto TileAt=[&](int X,int Y)->uint8& { return D.Cells[Y*D.Width+X]; };
    auto Rect=[&](int X,int Y,int W,int H,uint8 Kind=1)
    {
        for(int J=Y-H;J<=Y+H;++J) for(int I=X-W;I<=X+W;++I) TileAt(I,J)=Kind;
    };
    const int GateRow[]={1,0,2,0,1};
    const int Lane=GateRow[FloorIndex]*20+10;
    D.Start={8,30}; D.Gate={63,Lane}; D.Boss={71,Lane}; D.Exit={76,Lane};
    D.Oath={26,30}; D.Crossing={17,30};
    // Vary the route itself: column loops, a winding switchback, a central
    // crossing, then a ring. Every pattern keeps a route to both key wings.
    const int TopLinks[]={15,8,5,6,9}, BottomLinks[]={15,1,10,6,9};
    for(int Row=0;Row<3;++Row)
    {
        for(int Col=0;Col<4;++Col)
        {
            const int Id=Row*4+Col;
            const int X=Col==3?56:10+Col*16, Y=10+Row*20;
            D.Rooms.Add({X,Y});
            const int W=Col==0?4:R.RandRange(4,5), H=R.RandRange(4,7);
            Rect(X,Y,W,H);
            const int Form=(Id+FloorIndex+Level)%4;
            if(Form==0 || Form==2)
                for(int I:{-1,1}) for(int J:{-1,1})
                {
                    if(Form==0) TileAt(X+I*3,Y+J*3)=0;
                    else Rect(X+W*I,Y+H*J,1,1,0);
                }
            if(Form==3) for(int J:{-1,1}) Rect(X,Y+J*3,1,0,0);
            if(Id!=4) D.Nests.Add({X+R.RandRange(-1,1),Y-1});
            if(Id==5 || Id==6 || Id==7) D.Nests.Add({X+3,Y+1});
            // Every column connects north to south. Additional links form loops.
            if(Row<2 && ((Row==0?TopLinks[FloorIndex]:BottomLinks[FloorIndex]) & (1<<Col)))
            {
                int Offset=R.RandRange(-2,2);
                Rect(X+Offset,Y+10,FloorIndex==1?0:1,8);
                D.Traps.Add({{X+Offset,Y+10},int32((Id+FloorIndex+Level)%4)});
            }
            if(Col<3 && (Row==1 || FloorIndex>0 || R.FRand()<.65f))
            {
                int Offset=Row==1?0:R.RandRange(-2,2);
                const bool Bridge=(Row==1 && Col==0) || FloorIndex==1 || (FloorIndex==2 && Col!=1);
                Rect(X+8,Y+Offset,6,Bridge?0:1);
                if(Bridge && Col>0)
                    for(int U=X+6;U<=X+10;++U)
                    {
                        D.Zones[(Y+Offset)*D.Width+U]=DenZone::Bridge;
                        for(int J:{-2,-1,1,2}) if(!TileAt(U,Y+Offset+J))
                            D.Zones[(Y+Offset+J)*D.Width+U]=DenZone::Chasm;
                    }
                if(Col!=0) D.Traps.Add({{X+8,Y+Offset},int32((Row+Col+Level)%4)});
            }
        }
    }
    const bool Swap=(Luck.RandRange(0,1)==1);
    const int SY=Swap?50:10, VY=Swap?10:50;
    D.Secret={5,SY}; D.Cache={2,SY}; D.SecretEntry={6,SY};
    D.Vault={2,VY}; D.VaultDoor={5,VY}; D.VaultEntry={6,VY};
    Rect(2,SY,1,2,3); TileAt(4,SY)=3; TileAt(5,SY)=4;
    Rect(2,VY,1,2,7); TileAt(4,VY)=7; TileAt(5,VY)=6;
    Rect(71,Lane,6,6); Rect(63,Lane,2,0); TileAt(63,Lane)=2;
    for(int X=17;X<19;++X) for(int Sign:{-1,1}) TileAt(X,30+Sign)=5;

    auto Put=[&](int X,int Y,EFindKind Kind){ Finds.Add({{X,Y},Kind}); };
    Put(D.VaultDoor.X,D.VaultDoor.Y,EFindKind::Wall); Put(D.Vault.X,D.Vault.Y,EFindKind::Gold);
    Put(26,32,EFindKind::Shrine);
    const FIntPoint WayN=(Luck.RandRange(0,1)==1)?FIntPoint(10,12):FIntPoint(13,11), WayS=(Luck.RandRange(0,1)==1)?FIntPoint(10,52):FIntPoint(13,51);
    Put(WayN.X,WayN.Y,EFindKind::Waystone); Put(WayS.X,WayS.Y,EFindKind::Waystone);
    const int North=1+R.RandRange(0,2), South=9+R.RandRange(0,2);
    for(int Id=0;Id<12;++Id)
    {
        const auto P=D.Rooms[Id];
        Put(P.X-2,P.Y+2,Id==North || Id==South ? EFindKind::Key :
            Id==4 ? EFindKind::Supplies : Id%3==0 ? EFindKind::Cursed : EFindKind::Gold);
        if(Id%2) Put(P.X+2,P.Y-2,EFindKind::Rations);
    }
    // One ordinary chest in three runs is a mimic.
    TArray<int32> Plain;
    for(int I=0;I<Finds.Num();++I) if(Finds[I].Kind==EFindKind::Gold && Finds[I].Cell!=D.Vault) Plain.Add(I);
    if(Plain.Num() && Luck.FRand()<.34f) Finds[Plain[Luck.RandRange(0,Plain.Num()-1)]].Kind=EFindKind::Mimic;
    StampSolids();
    PartitionRooms();
}

void AGoblinDenMode::DressExpedition()
{
    for(auto& F:Finds)
    {
        const FVector P=Center(F.Cell);
        auto* A=F.Actor=Group(TEXT("Expedition treasure"),P);
        if(F.Kind==EFindKind::Wall)
        {
            const int Face=Layout->VaultEntry.X>F.Cell.X?1:-1;
            for(int J=-3;J<=3;++J)
                Piece(A,TEXT("Cylinder"),TEXT("Iron"),P+FVector(0,J*46,96),FVector(15,15,192));
            for(int Z:{19,155,192})
                Piece(A,TEXT("Block"),TEXT("Rust"),P+FVector(0,0,Z),FVector(32,323,17));
            Piece(A,TEXT("Block"),TEXT("Iron"),P+FVector(Face*24,0,99),FVector(50,71,139));
            for(int Side:{-1,1})
            {
                const FVector Corner=Center(Layout->Vault)+FVector(-Face*203,Side*205,0);
                Piece(A,TEXT("PChains"),NAME_None,Corner,FVector(82));
            }
            for(int I=0;I<6;++I) Piece(A,TEXT("Block"),TEXT("Gold"),P+FVector(Face*51,(I%2)*12,21+I*26),FVector(4,5,36),FRotator(0,0,I%2?24:-24));
            continue;
        }
        if(F.Kind==EFindKind::Waystone || F.Kind==EFindKind::Shrine)
        {
            Piece(A,TEXT("VesperDais"),NAME_None,P,FVector(70));
            Piece(A,F.Kind==EFindKind::Shrine?TEXT("VigilSaint"):TEXT("FloorRose"),NAME_None,P+FVector(0,0,3),FVector(82),FRotator(0,90,0));
            for(int S:{-1,1}) Piece(A,TEXT("Votive"),NAME_None,P+FVector(95*S,0,6),FVector(74));
            Lamp(A,P+FVector(0,0,100),FLinearColor(.09,.65,1),2300,418,false);
            continue;
        }
        if(F.Kind==EFindKind::Hoard)
        {
            Piece(A,Shapes.Contains(TEXT("PGold"))?TEXT("PGold"):TEXT("VesperChest"),NAME_None,P,FVector(62),FRotator(0,F.Cell.X*37.f+F.Cell.Y*11.f,0));
            Lamp(A,P+FVector(0,0,90),FLinearColor(1,.62,.16),1500,330,false);
            continue;
        }
        const bool Key=F.Kind==EFindKind::Key, Curse=F.Kind==EFindKind::Cursed, Gild=F.Kind==EFindKind::Gilded;
        Piece(A,TEXT("VesperChest"),NAME_None,P,FVector(F.Kind==EFindKind::Rations?67:Gild?128:107));
        if(Key || Curse || Gild) Piece(A,TEXT("Crystal"),Curse?TEXT("BloodGlow"):TEXT("Gold"),P+FVector(0,0,Gild?160:135),FVector(47,47,Gild?110:85));
        // A mimic's glow runs a shade redder than an honest chest's: the only tell.
        const FLinearColor Glow=Curse?FLinearColor(1,.03,.01):F.Kind==EFindKind::Mimic?FLinearColor(1,.42,.08):FLinearColor(1,.61,.09);
        Lamp(A,P+FVector(0,0,115),Glow,Key?2900:Gild?4200:990,Gild?520:370,false);
    }
    AddEnemy(5,Center(Layout->Rooms[6]));
    AddEnemy(4,Center(Layout->Rooms[7]));
    AddEnemy(4,Center(Layout->Rooms[2]));
    Pack(Layout->FirstPack,4);
    Reinforcements=3+Level;
    RallyTime=2.4f;
}

int32 AGoblinDenMode::NearbyFind() const
{
    if(!IsExpedition()) return INDEX_NONE;
    for(int I=0;I<Finds.Num();++I)
    {
        const auto& F=Finds[I];
        if(!F.Taken && FVector::Dist2D(HeroPosition,Center(F.Cell))<(F.Kind==EFindKind::Wall?385:219)) return I;
    }
    return INDEX_NONE;
}

const TCHAR* AGoblinDenMode::FindPrompt() const
{
    const int I=NearbyFind();
    if(I==INDEX_NONE) return nullptr;
    switch(Finds[I].Kind)
    {
        case EFindKind::Wall: return TEXT("Strike or R / A   Break the lock");
        case EFindKind::Key: return TEXT("R / A   Take gate key");
        case EFindKind::Shrine: return TEXT("R / A   Buy a tonic   25 gold");
        case EFindKind::Waystone: return TEXT("R / A   Cross to opposite wing");
        case EFindKind::Cursed: return TEXT("R / A   Cursed hoard   /   Wake its guards");
        case EFindKind::Rations: return TEXT("R / A   Eat provisions");
        case EFindKind::Hoard: return TEXT("R / A   Gather the hoard");
        case EFindKind::Gilded: return TEXT("R / A   Open gilded chest");
        default: return TEXT("R / A   Open chest");
    }
}

void AGoblinDenMode::BreakSeam()
{
    for(int I=0;I<Finds.Num();++I)
    {
        const auto& F=Finds[I];
        if(F.Kind!=EFindKind::Wall || F.Taken) continue;
        const FVector To=Center(F.Cell)-HeroPosition;
        if(Tile(HeroPosition)==Layout->VaultEntry && To.Size2D()<385 &&
           FVector::DotProduct(To.GetSafeNormal2D(),StrikeAim)>.65) ClaimFind(I);
    }
}

void AGoblinDenMode::ClaimFind(int32 I)
{
    auto& F=Finds[I];
    const FVector P=Center(F.Cell);
    const int32 GoldBefore = Gold;
    if(F.Kind==EFindKind::Waystone)
    {
        FIntPoint To=F.Cell;
        for(const FDenFind& O:Finds) if(&O!=&F && O.Kind==EFindKind::Waystone) To=O.Cell;
        HeroPosition=Center(To);
        FlowOrigin={-1,-1};
        Invulnerable=1.5f;
        UpdateCamera(0,true);
        Sound(TEXT("stairs"),HeroPosition);
        return;
    }
    if(F.Kind==EFindKind::Shrine)
    {
        if(Gold<25){ SendNotice(TEXT("Need 25 gold")); return; }
        Gold-=25; ++Tonics;
        SendNotice(TEXT("Tonic purchased"));
    }
    else
    {
        if(F.Kind==EFindKind::Rations && Health>=MaxHealth) { SendNotice(TEXT("Already at full health")); return; }
        F.Taken=true;
        if(F.Kind==EFindKind::Wall)
        {
            F.Actor->Destroy(); FlowOrigin={-1,-1};
            for(auto& Kind:Expedition.Cells) if(Kind==6 || Kind==7) Kind=1;
            Burst(P+FVector(0,0,113),TEXT("Spark"),22,310);
            Sound(TEXT("nest_collapse"),P,.65f);
            if((RunSeed&1)!=0)
            {
                Pack(Layout->Vault,3);
                SendNotice(TEXT("Prison break   /   Defeat the guards"));
            }
            else SendNotice(TEXT("The buried treasury opens"));
        }
        else
        {
            F.Actor->SetActorRotation(FRotator(-19,0,0));
            if(F.Kind==EFindKind::Key)
            {
                ++Keys; SendNotice(FString::Printf(TEXT("Gate key   %d / 2"),Keys));
                CheckGate();
            }
            else if(F.Kind==EFindKind::Rations)
            {
                const float HealthBefore=Health;
                Health=FMath::Min(MaxHealth,Health+45); SendNotice(TEXT("Provisions restore health"));
                if(Health>HealthBefore) Pop(P+FVector(0,0,150),FString::Printf(TEXT("+%d"),FMath::RoundToInt(Health-HealthBefore)),FLinearColor(.30f,.82f,.55f));
            }
            else if(F.Kind==EFindKind::Cursed)
            {
                Gold+=55; Pack(F.Cell,8); SendNotice(TEXT("+55 gold   /   Tomb guards awoken"));
            }
            else if(F.Kind==EFindKind::Hoard)
            {
                const int Coins=24+(F.Cell.X*7+F.Cell.Y*13+RunSeed)%17;
                Gold+=Coins; F.Actor->Destroy(); F.Actor=nullptr;
                SendNotice(FString::Printf(TEXT("+%d gold"),Coins));
            }
            else if(F.Kind==EFindKind::Mimic)
            {
                // The lid was a jaw. Its keeper climbs out with two guards; the gold inside is real.
                Gold+=45; Shake=FMath::Max(Shake,.6f);
                AddEnemy(4,P+FVector(260,0,0)); Pack(F.Cell,2);
                Sound(TEXT("stairs"),P);
                SendNotice(TEXT("Mimic!   /   +45 gold"));
            }
            else if(F.Kind==EFindKind::Gilded)
            {
                Gold+=90; Tonics+=2; Fury=100; Health=MaxHealth; Shake=FMath::Max(Shake,.35f);
                SendNotice(TEXT("Gilded chest   /   +90 gold   +2 tonics   /   Fury and health restored"),2.5f);
                Burst(P+FVector(0,0,120),TEXT("Spark"),40,420);
            }
            else
            {
                Gold+=20; ++Tonics; SendNotice(TEXT("+20 gold   /   +1 tonic"));
            }
        }
    }
    if(Gold>GoldBefore) Pop(P+FVector(0,0,168),FString::Printf(TEXT("+%d"),Gold-GoldBefore),FLinearColor(.98f,.70f,.31f),1.15f);
    Sound(TEXT("coin"),HeroPosition);
    // Opening anything is a moment: a heavier burst and a small kick of the camera.
    const bool Big=F.Kind==EFindKind::Gilded || F.Kind==EFindKind::Hoard || F.Kind==EFindKind::Cursed;
    Burst(P+FVector(0,0,88),TEXT("Gold"),Big?44:30,Big?420:330);
    if(F.Kind!=EFindKind::Shrine && F.Kind!=EFindKind::Rations) Shake=FMath::Max(Shake,.18f);
}

void AGoblinDenMode::CheckGate()
{
    int Broken=0;
    for(const auto& N:Nests) if(N.Health<=0) ++Broken;
    if(GateOpen || Broken<NestGoal() || (IsExpedition() && !Crypt && Keys<2)) return;
    GateOpen=true;
    FlowOrigin={-1,-1};
    if(GateActor) GateActor->Destroy();
    Sound(TEXT("stairs"),HeroPosition);
    SendNotice(Crypt ? TEXT("The nest is dead   /   the shrine portcullis rises") : TEXT("Eastern gate opened"));
}

void AGoblinDenMode::Pack(FIntPoint Cell,int32 Count,bool Trial)
{
    const FVector Origin=Center(Cell);
    for(int I=0;I<Count;++I)
    {
        FVector P=Origin;
        for(int J=0;J<18;++J)
        {
            const FVector V=FVector::ForwardVector.RotateAngleAxis(137*I+J*39,FVector::UpVector);
            const FVector Try=Origin+V*(Trial?1030:400+J*19);
            if(CanStand(Try,50) && FVector::Dist2D(Try,HeroPosition)>405){ P=Try; break; }
        }
        AddEnemy(I%8==7?2:I%5==4?1:0,P);
        auto& E=Foes.Last();
        E.Alert=true; E.Recovery=.65f; E.InRush=Trial;
        if(Trial) ++RushAlive;
    }
}

// One short second wave. Use the entrance route rather than spawning on the player.
void AGoblinDenMode::Rally(float Delta)
{
    if(!Reinforcements || GateOpen || Fallen<2) return;
    const FVector Camp=Center(Layout->FirstPack);
    if(FVector::Dist2D(Camp,HeroPosition)>1850) {Reinforcements=0;return;}
    if((RallyTime-=Delta)>0) return;
    RallyTime=.36f;
    const FVector Forward=(Camp-Center(Layout->Start)).GetSafeNormal2D();
    for(float Angle:{0.f,45.f,-45.f,90.f,-90.f,180.f})
    {
        const FVector Point=Camp+Forward.RotateAngleAxis(Angle,FVector::UpVector)*710;
        if(!CanStand(Point,55) || FVector::Dist2D(Point,HeroPosition)<580 || OpenFraction(Camp,Point)<1) continue;
        AddEnemy(Reinforcements==1?1:0,Point);
        Foes.Last().Alert=true;
        Foes.Last().Recovery=.45f;
        if(Reinforcements==3+Level) SendNotice(TEXT("Reinforcements at the entrance"),1.6f);
        break;
    }
    --Reinforcements;
}

void AGoblinDenMode::ExpeditionTick(float Delta)
{
    Rally(Delta);
    if(Gauntlet) return;   // exploration only
    if(Crypt)
    {
        // The slice ends at the shrine: the exit wakes as soon as the portcullis is up.
        if(GateOpen && !BossDefeated)
        {
            BossDefeated=true;
            Lamp(FireGate,Center(Layout->Exit)+FVector(0,0,150),FLinearColor(1,.45,.16),1850,660);
        }
        return;
    }
    if(!GateOpen || BossDefeated) return;
    if(Finale())
    {
        if(!RushWave && FVector::Dist2D(HeroPosition,Center(Layout->Boss))<950)
        {
            Pack(Layout->Boss,6+Level*2); ++RushWave;
        }
        return;
    }
    if(!RushWave && HeroPosition.X<Center(Layout->Gate).X+520) return;
    // Deliver reinforcements over several frames. Pending raiders count
    // toward the objective before their skeletal components are created.
    if(PendingRaid>0)
    {
        Arrival-=Delta;
        if(Arrival<=0)
        {
            Arrival=.085f;
            const FVector Ray=FVector::ForwardVector.RotateAngleAxis(PendingRaid*137+RushWave*43,FVector::UpVector);
            const FVector P=Center(Layout->Boss)+Ray*1050;
            const int Type=PendingRaid%8==0?2:PendingRaid%5==0?1:0;
            AddEnemy(Type,P);
            auto& E=Foes.Last();
            E.Alert=E.InRush=true; E.Recovery=.52f;
            ++RushAlive; --PendingRaid;
        }
        return;
    }
    if(RushWave==3 && !RushAlive)
    {
        BossDefeated=true;
        Lamp(FireGate,Center(Layout->Exit)+FVector(0,0,130),FLinearColor(1,.36,.08),1850,660);
        SendNotice(TEXT("Vault secured   /   Take the eastern stairs"));
        return;
    }
    RushClock-=Delta;
    if(RushWave<3 && (RushAlive<=2 || RushClock<=0))
    {
        ++RushWave; RushClock=13;
        PendingRaid=7+RushWave*2+FloorIndex+Level;
        SendNotice(FString::Printf(TEXT("Hold the vault   /   Wave %d of 3"),RushWave));
        if(RushWave>1) { Health=FMath::Min(MaxHealth,Health+20); Fury=FMath::Min(100.f,Fury+25); }
    }
}

// Development-only route and encounter smoke test. No player save writes.
#if !UE_BUILD_SHIPPING
void AGoblinDenMode::ExpeditionQA()
{
    static int Frame=0;
    static int Errors=0;
    ++Frame;
    auto Verify=[](bool Pass,const TCHAR* Test)
    {
        if(!Pass)
        {
            ++Errors;
            UE_LOG(LogTemp,Error,TEXT("EXPEDITION FAIL %s"),Test);
        }
    };
    auto Capture=[](const TCHAR* Name)
    {
        FScreenshotRequest::RequestScreenshot(FPaths::Combine(FPaths::ProjectSavedDir(),Name),false,false);
    };
    if(Frame==1)
    {
        Layout=&Expedition;
        for(Level=0;Level<3;++Level) for(FloorIndex=0;FloorIndex<5;++FloorIndex) for(RunSeed=1;RunSeed<=(Level+FloorIndex==0?8:3);++RunSeed)
        {
            Finds.Reset(); PlanExpedition();
            HeroPosition=Center(Layout->Start);
            GateOpen=SecretOpen=false;
            FlowOrigin={-1,-1}; RebuildFlow();
            auto Reach=[&](FIntPoint C){return Flow[C.Y*Layout->Width+C.X]>=0;};
            Verify(!Reach(Layout->Exit) && !Reach(Layout->Cache) && !Reach(Layout->Vault),TEXT("locks"));
            for(auto C:Layout->Nests) Verify(Reach(C),TEXT("nest route"));
            for(auto& F:Finds)
            {
                const uint8 K=Layout->Cells[F.Cell.Y*Layout->Width+F.Cell.X];
                if(K==1) Verify(Reach(F.Cell),TEXT("pickup route"));
                else if(K!=6 && K!=7 && K!=3 && K!=4) { Verify(false,TEXT("pickup on blocked cell")); UE_LOG(LogTemp,Error,TEXT("  find %d at %d,%d kind %d"),int(F.Kind),F.Cell.X,F.Cell.Y,K); }
            }
            int Interior=0;
            for(int I=0;I<Layout->Cells.Num();++I) if(Layout->Cells[I]==9)
            {
                ++Interior;
                Verify(!IsWalkable({I%Layout->Width,I/Layout->Width}),TEXT("partition collision"));
            }
            Verify(Interior>45,TEXT("interior coverage"));
            if(RunSeed==1) UE_LOG(LogTemp,Display,TEXT("PARTITIONS floor %d cells %d"),Level*5+FloorIndex,Interior);
            for(const auto& T:Layout->Traps) Verify(Reach(T.Cell),TEXT("trap path"));
            Verify(Reach(Layout->Oath) && Reach(Layout->FirstPack),TEXT("oath and entrance"));
            Verify(Reach(Layout->SecretEntry) && Reach(Layout->VaultEntry),TEXT("secret entrances"));
            GateOpen=SecretOpen=true; FlowOrigin={-1,-1}; RebuildFlow();
            Verify(Reach(Layout->Exit) && Reach(Layout->Cache),TEXT("exit route"));
            for(int Wave=1;Wave<=3;++Wave) for(int N=1;N<=7+Wave*2+FloorIndex+Level;++N)
            {
                const FVector P=Center(Layout->Boss)+FVector::ForwardVector.RotateAngleAxis(N*137+Wave*43,FVector::UpVector)*1050;
                Verify(CanStand(P,50) && Reach(Tile(P)),TEXT("wave landing"));
            }
            if(RunSeed==1) UE_LOG(LogTemp,Display,TEXT("EXPEDITION plan %d solids %d finds %d"),Level*5+FloorIndex,Layout->Solids.Num(),Finds.Num());
            if(RunSeed==1 && Level+FloorIndex==0) // ASCII atlas of the handmade Abbey for review
                for(int Y=0;Y<Layout->Height;++Y)
                {
                    FString Row;
                    for(int X=0;X<Layout->Width;++X)
                    {
                        const uint8 K=Layout->Cells[Y*Layout->Width+X];
                        TCHAR C=TEXT(" .G?SPVv#")[FMath::Min<int>(K,8)];
                        if(K==1 && Layout->Zones.Num() && Layout->Zones[Y*Layout->Width+X]==DenZone::Bridge) C='=';
                        for(const FDenFind& F:Finds) if(F.Cell==FIntPoint(X,Y)) C='$';
                        for(const FIntPoint& N:Layout->Nests) if(N==FIntPoint(X,Y)) C='N';
                        if(FIntPoint(X,Y)==Layout->Start) C='@';
                        if(FIntPoint(X,Y)==Layout->Boss) C='B';
                        Row.AppendChar(C);
                    }
                    UE_LOG(LogTemp,Display,TEXT("ABBEY|%s|"),*Row);
                }
        }
        LoadStage(0,false);
        RebuildFlow();
        UE_LOG(LogTemp,Display,TEXT("EXPEDITION 15 plans tested, %d nests, %d sites"),Nests.Num(),Finds.Num());
    }
    if(Frame==16) Capture(TEXT("Abbey.png"));
    if(Frame==18) Screen=3;
    if(Frame==22) Capture(TEXT("ExpeditionAtlas.png"));
    if(Frame==24)
    {
        Screen=1;
        HeroPosition=Center(Layout->VaultEntry); Interact();
        Verify(IsWalkable(Layout->VaultDoor),TEXT("vault"));
        HeroPosition=Center(Layout->Vault); Interact();
        Verify(Gold==20 && Tonics==3,TEXT("treasure"));
        for(auto& F:Finds) if(F.Kind==EFindKind::Key){ HeroPosition=Center(F.Cell); Interact(); }
        Verify(Keys==2 && !GateOpen,TEXT("two keys"));
        for(int I=0;I<NestGoal();++I) DamageNest(Nests[I],9999);
        Verify(GateOpen,TEXT("open gate"));
        HeroPosition=Center(Layout->Boss);
        Hero.Actor->SetActorLocation(HeroPosition);
        if(GearActor) GearActor->SetActorLocation(HeroPosition);
        RebuildFlow(); UpdateCamera(0,true);
    }
    if(Frame>=24 && Frame<=63)
    {
        ExpeditionTick(.1f); UpdateEnemies(1.f/20);
        Rehearse(1.f/30); UpdateEffects(1.f/30); UpdateCamera(1.f/30);
        if(Frame==38) RushClock=0;
        if(Frame==60) Capture(TEXT("VaultRush.png"));
    }
    if(Frame==64)
    {
        for(int Wave=0;Wave<3;++Wave)
        {
            while(PendingRaid>0) ExpeditionTick(.1f);
            for(auto& E:Foes) if(E.InRush && E.Health>0) DamageEnemy(E,9999);
            ExpeditionTick(.04f);
        }
        Verify(BossDefeated && RushWave==3 && RushAlive==0,TEXT("wave completion"));
        HeroPosition=Center(Layout->Exit);
        Fight(.02f);
        Verify(FloorIndex==1 && !GateOpen && Keys==0,TEXT("floor change"));
        Checkpoints[0]=4; LoadStage(0,false);
        Verify(Foes.ContainsByPredicate([](const FDenFoe& E){return E.Type==3;}),TEXT("boss"));
        HeroPosition=Nests[0].Center+FVector(340,0,0);
        RebuildFlow();
        Nests[0].Spawn=0;
        const int Before=Foes.Num();
        for(int I=0;I<70;++I)
        {
            const int Previous=Foes.Num();
            UpdateNests(.04f);
            Verify(Foes.Num()-Previous<=1,TEXT("nest frame budget"));
        }
        Verify(Foes.Num()>=Before+2,TEXT("nest pack"));
        UE_LOG(LogTemp,Display,TEXT("EXPEDITION QA completed with %d errors"),Errors);
    }
    if(Frame>=67) FPlatformMisc::RequestExit(false);
}

// Art review of one expedition floor: -FloorQA=N (0..14) captures the real gameplay camera at fixed
// waypoints plus two raised overviews into Saved/FloorN_k.png. No save data is read or written.
void AGoblinDenMode::FloorQA()
{
    static int Frame=0, Floor=0;
    static TArray<FVector> Spots;
    ++Frame;
    if(Frame==1)
    {
        FParse::Value(FCommandLine::Get(),TEXT("FloorQA="),Floor);
        Floor=FMath::Clamp(Floor,0,14);
        ClassIndex=1; Relics=0;
        Checkpoints[Floor/5]=Floor%5;
        LoadStage(Floor/5,false,false);
        const auto Room=[&](int I){ return Center(Layout->Rooms[I]); };
        const auto Cover=[&](int Pct){ const int N=Layout->Solids.Num(); return N ? Center(Layout->Solids[FMath::Clamp(N*Pct/100,0,N-1)])+FVector(660,330,0) : Room(1); };
        Spots={Center(Layout->Start),Cover(5),Center(Layout->Oath),Cover(30),Cover(55),Cover(80),Center(Layout->Boss),Center({Layout->Crossing.X+4,Layout->Crossing.Y})};
        // The handmade Abbey: one shot per place (entrance, barracks, camp, catacombs, island, treasury, vault, cathedral),
        // overviews of the courtyard and the chasm.
        if(Layout->Handmade) Spots={Center({9,29}),Center({12,7}),Center({41,9}),Center({12,50}),Center({47,31}),Center({32,48}),Center({43,52}),Center({69,25}),Room(5),Room(6)};
        if(Layout->Handmade)
        {
            Spots.Add(Center({8,19})); Spots.Add(Center({25,30}));
            Spots.Add(Center({36,11})); Spots.Add(Center({26,51}));
        }
        for(auto& Spot:Spots)
            if(!IsWalkable(Tile(Spot)))
            {
                const FIntPoint C=Tile(Spot);
                for(auto Offset:{FIntPoint(0,1),FIntPoint(0,-1),FIntPoint(1,0),FIntPoint(-1,0)})
                    if(IsWalkable(C+Offset)) { Spot=Center(C+Offset); break; }
            }
        for(FDenFoe& E : Foes) E.Body.Actor->SetActorHiddenInGame(true);
    }
    const int Slot=(Frame-2)/14, Step=(Frame-2)%14;
    if(Frame<2) return;
    if(Slot>=Spots.Num()+2) { FPlatformMisc::RequestExit(false); return; }
    const FString Name=FString::Printf(TEXT("Floor%d_%d.png"),Floor,Slot);
    if(Slot<Spots.Num())
    {
        if(Step==0)
        {
            HeroPosition=Spots[Slot];
            Hero.Actor->SetActorLocation(HeroPosition);
            if(GearActor) GearActor->SetActorLocation(HeroPosition);
        }
        UpdateCamera(0,true);
    }
    else if(Step==0)
    {
        // Raised overviews: the middle hall and the start wing, looking along the long axis.
        const FVector At=Slot==Spots.Num() ? Spots[3] : Spots[4];
        const FVector Eye=At+FVector(-900,2200,3000);
        View->SetActorLocationAndRotation(Eye,(At+FVector(0,0,50)-Eye).Rotation());
    }
    if(Step==12) FScreenshotRequest::RequestScreenshot(FPaths::Combine(FPaths::ProjectSavedDir(),Name),false,false);
}
#endif

// Reproducible camera stress pass. Use real time for throughput, fixed time
// for the same direction reversals, attacks and pressure on every GPU.
void AGoblinDenMode::MotionQA()
{
    static int Frame=0;
    static double StartTime=0, MaxAimDrift=0, LastTime=0;
    static TArray<double> Samples;
    static int Horde=0;
    static int MinNear=999;
    static double Work=0, GameMs=0, RenderMs=0, GpuMs=0;
    ++Frame;
    constexpr float Dt=1.f/30.f;
    if(Frame==1)
    {
        LoadStage(0,false);
        HeroPosition=Center(Layout->Boss);
        Hero.Actor->SetActorLocation(HeroPosition);
        GateOpen=true;
        FParse::Value(FCommandLine::Get(),TEXT("HordeQA="),Horde);
        Horde=FMath::Clamp(Horde,0,80);
        Pack(Layout->Boss,Horde?Horde:12);
        if(Horde)
        {
            for(int I=Foes.Num()-Horde;I<Foes.Num();++I)
                Foes[I].Health=Foes[I].Maximum=100000;
        }
        UpdateCamera(0,true);
        for(float Rate:{15.f,30.f,60.f,120.f})
        {
            UpdateCamera(0,true);
            const FVector Origin=CameraFocus;
            for(int I=0;I<int(Rate);++I)
            {
                Facing=I%2?FVector::RightVector:-FVector::RightVector;
                UpdateCamera(1.f/Rate);
                MaxAimDrift=FMath::Max(MaxAimDrift,FVector::Dist(CameraFocus,Origin));
            }
        }
    }
    if(Horde && Frame>330)
    {
        if(Frame==333) FPlatformMisc::RequestExit(false);
        return;
    }
    if(Frame==30) StartTime=LastTime=FPlatformTime::Seconds();
    if(Frame>30)
    {
        const double Now=FPlatformTime::Seconds();
        Samples.Add((Now-LastTime)*1000);
        GameMs+=FPlatformTime::ToMilliseconds(GGameThreadTime);
        RenderMs+=FPlatformTime::ToMilliseconds(GRenderThreadTime);
        GpuMs+=FPlatformTime::ToMilliseconds(GGPUFrameTime);
        LastTime=Now;
    }
    if(Frame==(Horde?330:150))
    {
        Samples.Sort();
        if(!Horde) UE_LOG(LogTemp,Display,TEXT("DEN MOTION 120 frames: %.1f fps, median %.1f ms, p95 %.1f ms, aim drift %.4f cm"),
            120/(LastTime-StartTime),Samples[60],Samples[113],MaxAimDrift);
        if(Horde)
        {
            int Slow=0;
            for(double Ms:Samples) if(Ms>16.7) ++Slow;
            FString Summary=FString::Printf(TEXT("Enemies %d, min nearby %d, FPS %.1f, median %.2f ms, p95 %.2f ms, slow %d/300, simulation %.2f ms, game %.2f ms, render %.2f ms, GPU %.2f ms"),
                Horde,MinNear,300/(LastTime-StartTime),Samples[150],Samples[284],Slow,Work*1000/300,GameMs/300,RenderMs/300,GpuMs/300);
            if(auto* Percent=IConsoleManager::Get().FindConsoleVariable(TEXT("r.ScreenPercentage")))
                Summary+=FString::Printf(TEXT(", scene %.0f%%"),Percent->GetFloat());
            FFileHelper::SaveStringToFile(Summary,*FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("HordeBenchmark.txt")));
            UE_LOG(LogTemp,Display,TEXT("DEN HORDE %d enemies (%d min within 16 m), %.1f fps, median %.2f ms, p95 %.2f ms, slow %d/300, sim %.2f ms"),
                Horde,MinNear,300/(LastTime-StartTime),Samples[150],Samples[284],Slow,Work*1000/300);
        }
        if(MaxAimDrift>.01) UE_LOG(LogTemp,Error,TEXT("DEN MOTION unexpected aim pan"));
        if(Horde)
        {
            Ring(HeroPosition+FVector(315,0,0),145,TEXT("BloodGlow"),.3f);
            FScreenshotRequest::RequestScreenshot(FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("HordeCombat.png")),false,false);
        }
        else FPlatformMisc::RequestExit(false);
        return;
    }
    const double SimStart=FPlatformTime::Seconds();
    Facing=Frame%16<8?FVector::ForwardVector:-FVector::ForwardVector;
    Hero.MoveVelocity=FVector(0,Frame%60<30?405:-405,0);
    HeroPosition=Slide(HeroPosition,Hero.MoveVelocity*Dt,46);
    Hero.Actor->SetActorLocationAndRotation(HeroPosition,Facing.Rotation());
    if(GearActor) GearActor->SetActorLocationAndRotation(HeroPosition,Facing.Rotation());
    Invulnerable=10;
    if(Frame%14==0){ Strike=1; StrikeAim=Facing; Combo=(Frame/14)%3; ResolveStrike(); }
    Shake=FMath::Max(0.f,Shake-Dt*108);
    RebuildFlow(); UpdateEnemies(Dt); UpdateBolts(Dt);
    Rehearse(Dt); UpdateEffects(Dt); UpdateCamera(Dt);
    if(Horde && Frame>=30)
    {
        Work+=FPlatformTime::Seconds()-SimStart;
        int Near=0;
        for(const auto& E:Foes) if(E.Health>0 && FVector::DistSquared2D(E.Position,HeroPosition)<FMath::Square(1600.)) ++Near;
        MinNear=FMath::Min(MinNear,Near);
    }
    if(Frame==(Horde?26:91)) FScreenshotRequest::RequestScreenshot(FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("MotionCheck.png")),false,false);
}

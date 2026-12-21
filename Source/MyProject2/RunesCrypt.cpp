#include "GoblinDen.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"

// Runes Forgotten - The Forgotten Crypt vertical slice (-ForgottenCrypt only).
// Art direction: D:/RunesForgetten/Documentation/ArtDirection/StyleGuide.md
// Kit: /Game/RunesForgotten/Kit (D:/RunesForgetten/Tools/Blender/crypt_kit.py, Tools/Unreal/import_crypt.py)
//
// The slice reuses every gameplay system of an expedition floor (enemies, nest, secret wall, reliquary,
// finds, oath fire, gate, exit). Only the floor plan, the dressing, the light rig and the camera differ.
// Nothing here runs unless the game was launched with -ForgottenCrypt.
//
//   West -> east along row 30:
//   Entrance stair + narrow corridor (3-8)  ->  Burial chamber (9-13)  ->  two round archways (14)
//   ->  Central hall (15-23, nest in the north-west corner)  ->  portcullis (24)  ->  Underground shrine (25-29)
//   North of the hall: side passage (19, 21-24)  ->  Collapsed hall (14-19, 18-21)
//   West of the collapsed hall: cracked wall (13,20) -> hidden treasure chamber (9-12, 19-21)
//   Shrine north wall: exit arch (27,26)

namespace
{
    constexpr float CryptStep = 330;
    // The FBX pipeline lands crypt_kit.py pieces in UE with their front (+X piece) on +Y and their length
    // (piece Y) on X. KitYaw turns a piece-space yaw into the UE yaw that faces the intended direction.
    constexpr float KitYaw = -90.f;
    // Camera-facing directions: the art camera sits toward +X/+Y, so walls whose room face points
    // +X or +Y are seen face-on (full height) and walls between the camera and the room are parapets.
    enum ECryptZone : uint8 { CZNone, CZEntrance, CZBurial, CZHall, CZCollapsed, CZTreasure, CZShrine };
}

void AGoblinDenMode::PlanCrypt()
{
    auto& D=Expedition;               // Width 80, Height 60, cells cleared by PlanExpedition
    D.Handmade=false;
    D.Zones.Init(DenZone::None,D.Width*D.Height);
    const auto Idx=[&](int X,int Y){ return Y*D.Width+X; };
    const auto Fill=[&](int X0,int Y0,int X1,int Y1,uint8 Kind=1)
    {
        for(int Y=Y0;Y<=Y1;++Y) for(int X=X0;X<=X1;++X) D.Cells[Idx(X,Y)]=Kind;
    };
    Fill(3,30,8,30);                  // narrow entrance corridor below the stair
    D.Cells[Idx(2,30)]=9;             // the stair itself: open (no wall drawn), never walkable
    Fill(9,27,13,33);                 // burial chamber
    Fill(14,28,14,28); Fill(14,32,14,32);   // the two archways
    Fill(15,25,23,35);                // central hall
    for(int X:{17,21}) for(int Y:{28,32}) D.Cells[Idx(X,Y)]=5;   // hall columns
    Fill(19,21,19,24);                // side passage
    Fill(14,18,19,21);                // collapsed hall
    D.Cells[Idx(16,19)]=5;            // a broken column
    Fill(9,19,11,21,3); D.Cells[Idx(12,20)]=3; D.Cells[Idx(13,20)]=4;   // hidden treasure chamber + cracked wall
    D.Cells[Idx(24,30)]=2;            // shrine portcullis
    Fill(25,27,29,33);                // underground shrine
    for(int Y:{28,32}) D.Cells[Idx(26,Y)]=5;
    Fill(27,26,27,26);                // exit niche in the shrine's north wall

    D.Start={4,30}; D.FirstPack={11,30}; D.Crossing={19,30}; D.Oath={27,30};
    // -CryptX=N -CryptY=N start the hero elsewhere (visual QA only)
    FParse::Value(FCommandLine::Get(),TEXT("CryptX="),D.Start.X);
    FParse::Value(FCommandLine::Get(),TEXT("CryptY="),D.Start.Y);
    D.Gate={24,30}; D.Boss={28,31}; D.Exit={27,26};
    D.Secret={13,20}; D.SecretFace=1; D.SecretEntry={14,20}; D.Cache={10,20};
    // Rooms 2, 6 and 7 receive the elites (DressExpedition); the first pack waits in the burial chamber.
    D.Rooms={{11,30},{19,30},{22,34},{16,20},{6,30},{27,30},{22,26},{15,20}};
    D.Nests={{16,26}};                // brood opening at (17,26)
    D.Traps={{{19,22},0}};

    const auto Put=[&](int X,int Y,EFindKind Kind){ Finds.Add({{X,Y},Kind}); };
    Put(29,28,EFindKind::Gold); Put(9,27,EFindKind::Supplies); Put(11,21,EFindKind::Hoard); Put(9,19,EFindKind::Hoard);
    Put(18,21,EFindKind::Rations);

    // Solid props become value-8 cells so they block movement and enemy routing.
    const auto Prop=[&](int X,int Y,const TCHAR* Shape,float Yaw,float Scale,bool Solid,bool Lit=false)
    {
        D.Props.Add({{X,Y},Shape,Yaw,Scale,Solid,Lit});
        if(Solid && D.Cells[Idx(X,Y)]==1) { D.Cells[Idx(X,Y)]=8; D.Solids.Add({X,Y}); }
    };
    Prop(9,28,TEXT("SM_RF_Sarcophagus"),0,1.f,true);
    Prop(9,32,TEXT("SM_RF_Sarcophagus_Open"),0,1.f,true);
    Prop(12,27,TEXT("SM_RF_Sarcophagus"),90,1.f,true);
    Prop(18,20,TEXT("SM_RF_Rubble"),25,1.1f,true);
    Prop(14,21,TEXT("SM_RF_Rubble"),-40,.8f,false);
    Prop(20,26,TEXT("SM_RF_Rubble"),70,.6f,false);
    Prop(27,30,TEXT("SM_RF_Platform"),0,.62f,false);
}

void AGoblinDenMode::MakeCrypt()
{
    const FDenLayout& L=*Layout;
    const float S=CryptStep;
    const auto CellAt=[&](int X,int Y)->int
    {
        if(X<0||Y<0||X>=L.Width||Y>=L.Height) return 0;
        return L.Cells[Y*L.Width+X];
    };
    // 9 = open void (stair): no floor, no wall.  0 = solid rock: walls face it.
    const auto IsRoom=[&](int X,int Y){ const int V=CellAt(X,Y); return V!=0 && V!=9; };
    const auto Zone=[&](int X,int Y)->uint8
    {
        if(X<=8 && Y==30) return CZEntrance;
        if(X>=9 && X<=14 && Y>=27 && Y<=33) return CZBurial;
        if(X>=9 && X<=13 && Y>=19 && Y<=21) return CZTreasure;
        if(X>=14 && X<=19 && Y>=18 && Y<=24) return CZCollapsed;
        if(X>=24) return CZShrine;
        return CZHall;
    };

    // ---- kit meshes join the Shapes map so Piece()/MakeNest() style helpers can use them
    static const TCHAR* KitNames[]={
        TEXT("SM_RF_Floor_A"),TEXT("SM_RF_Floor_B"),TEXT("SM_RF_Floor_C"),TEXT("SM_RF_Floor_D"),
        TEXT("SM_RF_Wall_A"),TEXT("SM_RF_Wall_B"),TEXT("SM_RF_Wall_Niche"),TEXT("SM_RF_Wall_Broken"),TEXT("SM_RF_Wall_Low"),
        TEXT("SM_RF_Arch_Gothic"),TEXT("SM_RF_Arch_Round"),TEXT("SM_RF_Corner"),TEXT("SM_RF_Column"),TEXT("SM_RF_Column_Broken"),
        TEXT("SM_RF_Sarcophagus"),TEXT("SM_RF_Sarcophagus_Open"),TEXT("SM_RF_Brazier"),TEXT("SM_RF_Stairs"),TEXT("SM_RF_Portcullis"),
        TEXT("SM_RF_Door"),TEXT("SM_RF_Platform"),TEXT("SM_RF_Rubble"),TEXT("SM_RF_Drain")};
    for(const TCHAR* Name:KitNames)
    {
        if(Shapes.Contains(Name)) continue;
        if(UStaticMesh* Mesh=LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Game/RunesForgotten/Kit/%s.%s"),Name,Name)))
            Shapes.Add(Name,Mesh);
        else UE_LOG(LogTemp,Warning,TEXT("RUNES missing kit mesh %s"),Name);
    }

    AActor* Floors=Group(TEXT("RF Crypt floor"),FVector::ZeroVector);
    AActor* Walls=Group(TEXT("RF Crypt walls"),FVector::ZeroVector);
    AActor* Fore=Group(TEXT("RF Crypt foreground walls (fade)"),FVector::ZeroVector);
    Fore->Tags.Add(TEXT("RF_Fade"));
    AActor* Dress=Group(TEXT("RF Crypt dressing"),FVector::ZeroVector);
    TMap<FString,UInstancedStaticMeshComponent*> Batches;
    const auto Put=[&](AActor* Parent,const TCHAR* Name,FVector At,float Yaw,float Scale=1.f,bool Shadow=true)
    {
        UStaticMesh* Mesh=Shapes.FindRef(Name);
        if(!Mesh) return;
        UInstancedStaticMeshComponent*& C=Batches.FindOrAdd(Parent->GetName()+Name);
        if(!C)
        {
            C=NewObject<UInstancedStaticMeshComponent>(Parent);
            Parent->AddInstanceComponent(C);
            C->SetupAttachment(Parent->GetRootComponent());
            C->SetStaticMesh(Mesh);
            C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            C->SetGenerateOverlapEvents(false);
            C->SetCastShadow(Shadow);
            C->SetCullDistances(0,0);
        }
        C->AddInstance(FTransform(FRotator(0,Yaw+KitYaw,0),At,FVector(Scale)),true);
    };
    FRandomStream R(9173);

    // ---- bedrock under the crypt: everything outside the rooms falls to black
    Prop(TEXT("Block"),TEXT("Void"),FVector(16*S,30*S,-140),FVector(S*44,S*30,40),FRotator::ZeroRotator,false);

    // ---- floors
    for(int Y=0;Y<L.Height;++Y) for(int X=0;X<L.Width;++X)
    {
        if(!IsRoom(X,Y)) continue;
        const uint8 Z=Zone(X,Y);
        static const TCHAR* Clean[]={TEXT("SM_RF_Floor_A"),TEXT("SM_RF_Floor_D"),TEXT("SM_RF_Floor_B"),TEXT("SM_RF_Floor_A")};
        static const TCHAR* Worn[]={TEXT("SM_RF_Floor_B"),TEXT("SM_RF_Floor_C"),TEXT("SM_RF_Floor_C"),TEXT("SM_RF_Floor_A")};
        const TCHAR* Name=(Z==CZCollapsed||Z==CZTreasure) ? Worn[R.RandRange(0,3)] : Z==CZShrine ? TEXT("SM_RF_Floor_D") : Clean[R.RandRange(0,3)];
        if(Z==CZHall && R.FRand()<.25f) Name=TEXT("SM_RF_Floor_C");
        Put(Floors,Name,FVector((X+.5f)*S,(Y+.5f)*S,0),90.f*R.RandRange(0,3),1.f,false);
        const int V=CellAt(X,Y);
        if(V==5) Put(Dress,Z==CZCollapsed ? TEXT("SM_RF_Column_Broken") : TEXT("SM_RF_Column"),FVector((X+.5f)*S,(Y+.5f)*S,0),R.FRandRange(0,360));
    }

    // ---- walls on every room edge that faces solid rock
    struct FEdge { FIntPoint V0, V1; };
    const FVector CamSide=CryptCameraOffset().GetSafeNormal2D();   // horizontal direction toward the camera
    TMap<FIntPoint,int32> VertexWalls;    // grid vertex -> bitmask of incident wall directions
    const auto Mark=[&](FIntPoint A,FIntPoint B,int Bit){ VertexWalls.FindOrAdd(A)|=Bit; VertexWalls.FindOrAdd(B)|=Bit; };
    for(int Y=0;Y<L.Height;++Y) for(int X=0;X<L.Width;++X)
    {
        if(!IsRoom(X,Y)) continue;
        const uint8 Z=Zone(X,Y);
        const auto Back=[&](FVector At,float Yaw)
        {
            const float Roll=R.FRand();
            const TCHAR* Name=TEXT("SM_RF_Wall_A");
            if(Z==CZBurial) Name=Roll<.5f?TEXT("SM_RF_Wall_Niche"):Roll<.75f?TEXT("SM_RF_Wall_B"):TEXT("SM_RF_Wall_A");
            else if(Z==CZCollapsed||Z==CZTreasure) Name=Roll<.45f?TEXT("SM_RF_Wall_Broken"):Roll<.7f?TEXT("SM_RF_Wall_B"):TEXT("SM_RF_Wall_A");
            else if(Z==CZHall) Name=Roll<.18f?TEXT("SM_RF_Arch_Gothic"):Roll<.3f?TEXT("SM_RF_Wall_Niche"):Roll<.65f?TEXT("SM_RF_Wall_B"):TEXT("SM_RF_Wall_A");
            else if(Z==CZShrine) Name=Roll<.4f?TEXT("SM_RF_Wall_Niche"):TEXT("SM_RF_Wall_B");
            Put(Walls,Name,At,Yaw);
        };
        // Each edge that faces rock gets a wall turned into the room. Edges on the camera's side of the room
        // (outward direction toward the camera) become low parapets so they never hide the champion.
        struct FSide { FIntPoint D; FVector At; float Yaw; FIntPoint V0, V1; int Bit; };
        const FSide Sides[]={
            {{-1,0},FVector(X*S,(Y+.5f)*S,0),0,{X,Y},{X,Y+1},1},
            {{1,0},FVector((X+1)*S,(Y+.5f)*S,0),180,{X+1,Y},{X+1,Y+1},1},
            {{0,-1},FVector((X+.5f)*S,Y*S,0),90,{X,Y},{X+1,Y},2},
            {{0,1},FVector((X+.5f)*S,(Y+1)*S,0),270,{X,Y+1},{X+1,Y+1},2}};
        for(const FSide& Side:Sides)
        {
            if(CellAt(X+Side.D.X,Y+Side.D.Y)) continue;
            const bool Foreground=(FVector(Side.D.X,Side.D.Y,0)|CamSide)>.15f;
            if(Foreground) Put(Fore,TEXT("SM_RF_Wall_Low"),Side.At,Side.Yaw);
            else if(FIntPoint(X,Y)==L.Exit && Side.D==FIntPoint(0,-1)) Put(Walls,TEXT("SM_RF_Arch_Gothic"),Side.At,Side.Yaw);
            else Back(Side.At,Side.Yaw);
            Mark(Side.V0,Side.V1,Side.Bit);
        }
    }
    // piers at corners and wall ends (a straight run already carries its own pier)
    for(const auto& V:VertexWalls)
    {
        const int X=V.Key.X, Y=V.Key.Y;
        const bool A=IsRoom(X-1,Y-1), B=IsRoom(X,Y-1), C=IsRoom(X-1,Y), D=IsRoom(X,Y);
        const int N=A+B+C+D;
        const bool Straight=N==2 && !((A&&D)||(B&&C));   // two rooms sharing an edge: a plain wall run
        if(Straight) continue;                            // the module's own pier serves
        Put(Walls,TEXT("SM_RF_Corner"),FVector(X*S-49,Y*S,0),0);
    }
    // the two round archways between the burial chamber and the hall, and the stair down into the corridor
    for(int Y:{28,32}) Put(Walls,TEXT("SM_RF_Arch_Round"),FVector(15*S,(Y+.5f)*S,0),0);
    Put(Walls,TEXT("SM_RF_Stairs"),FVector(2.5f*S,30.5f*S,176),270);

    // ---- light: braziers in pools, cold everywhere else
    const FLinearColor Torch(1.f,.5f,.19f);
    struct FFire { float X,Y; bool Shadow; };
    const FFire Fires[]={
        {6.5f,30.2f,false},                                   // corridor
        {9.35f,30.9f,true},{13.6f,27.4f,false},{13.6f,33.6f,false},   // burial chamber
        {15.4f,27.3f,true},{19.f,25.35f,false},{23.6f,29.f,false},{19.f,35.6f,false},{23.6f,34.6f,false},   // hall
        {18.6f,18.4f,false},                                  // collapsed hall (one survivor)
        {25.4f,27.4f,false},{25.4f,33.6f,false},{29.6f,30.f,true}};    // shrine
    for(const FFire& F:Fires)
    {
        const FVector At(F.X*S,F.Y*S,0);
        Put(Dress,TEXT("SM_RF_Brazier"),At,R.FRandRange(0,360));
        Lamp(Dress,At+FVector(0,0,165),Torch,5200,980,F.Shadow);
    }
    // a faint draught of cold light seeps through the cracked wall: the only hint of the treasure chamber
    Lamp(Dress,FVector(14.1f*S,20.5f*S,90),FLinearColor(.25,.6,.62),420,260,false);

    // ---- authored props from the plan
    for(const FDenProp& P:L.Props)
        Put(Dress,*P.Shape.ToString(),FVector((P.Cell.X+.5f)*S,(P.Cell.Y+.5f)*S,0),P.Yaw,P.Scale);

    // ---- gameplay actors that MakeDungeon would normally create
    const FVector Gate=Center(L.Gate);
    GateActor=Group(TEXT("Shrine portcullis"),Gate);
    Piece(GateActor,TEXT("SM_RF_Portcullis"),NAME_None,Gate+FVector(-S*.5f+20,0,0),FVector(100),FRotator(0,90,0));
    Put(Walls,TEXT("SM_RF_Arch_Gothic"),FVector(25*S,30.5f*S,0),0);
    const FVector Secret=Center(L.Secret);
    SecretActor=Group(TEXT("Cracked crypt wall"),Secret);
    Piece(SecretActor,TEXT("SM_RF_Wall_Broken"),NAME_None,Secret+FVector(S*.5f,0,0),FVector(100),FRotator(0,KitYaw,0));
    const FVector Cache=Center(L.Cache);
    ChestActor=Group(TEXT("Hidden reliquary"),Cache);
    Piece(ChestActor,TEXT("VesperChest"),NAME_None,Cache,FVector(100));
    Lamp(ChestActor,Cache+FVector(0,0,113),FLinearColor(.72,.46,.24),1000,445);
    const FVector Oath=Center(L.Oath);
    AActor* Altar=Group(TEXT("Oath fire"),Oath);
    Piece(Altar,TEXT("SM_RF_Brazier"),NAME_None,Oath+FVector(0,0,27),FVector(130));
    Lamp(Altar,Oath+FVector(0,0,190),FLinearColor(.21,.74,.71),1500,560);   // bioluminescent shrine flame

    for(const FDenTrapCell& Trap:L.Traps) MakeTrap(Trap);
    for(FIntPoint Coordinates:L.Nests) MakeNest(Coordinates,TEXT("Moss"));
    DressExpedition();
    const FVector Exit=Center(L.Exit);
    FireGate=Group(TEXT("Crypt exit"),Exit);
    for(auto& B:Batches) B.Value->RegisterComponent();
    UE_LOG(LogTemp,Display,TEXT("RUNES Forgotten Crypt built: %d mesh batches, %d props, %d finds"),Batches.Num(),L.Props.Num(),Finds.Num());
}

void AGoblinDenMode::LightCrypt()
{
    AActor* Rig=Group(TEXT("RF Crypt light rig"),FVector::ZeroVector);
    const auto Direct=[&](const TCHAR* Name,float Intensity,FLinearColor Color,FRotator Aim)
    {
        UDirectionalLightComponent* Light=NewObject<UDirectionalLightComponent>(Rig,Name);
        Rig->AddInstanceComponent(Light);
        Light->SetupAttachment(Rig->GetRootComponent());
        Light->SetMobility(EComponentMobility::Movable);
        Light->SetIntensity(Intensity);
        Light->SetLightColor(Color);
        Light->SetCastShadows(false);
        Light->SetIndirectLightingIntensity(.3f);
        Light->SetWorldRotation(Aim);
        Light->RegisterComponent();
    };
    // No sun underground. A dim cold fill from the camera side keeps the floor readable, a cold rim from the
    // back separates silhouettes from the dark, and the braziers do the rest.
    Direct(TEXT("LGT_CryptFill"),2.3f,FLinearColor(.38f,.43f,.46f),FRotator(-62,-135,0));
    Direct(TEXT("LGT_CryptRim"),.8f,FLinearColor(.24f,.46f,.5f),FRotator(-24,45,0));
    AExponentialHeightFog* Fog=GetWorld()->SpawnActor<AExponentialHeightFog>();
    StageActors.Add(Fog);
    UExponentialHeightFogComponent* Haze=Fog->GetComponent();
    Haze->SetFogDensity(.035f);
    Haze->SetFogHeightFalloff(.2f);
    Haze->SetFogInscatteringColor(FLinearColor(.006f,.016f,.018f));   // #091416
    Haze->SetDirectionalInscatteringColor(FLinearColor::Black);
    Haze->SetStartDistance(950.f);
    // Teal shadows, warm highlights, a touch less saturation: matches the concept's grade.
    auto& Grade=View->GetCameraComponent()->PostProcessSettings;
    Grade.bOverride_ColorGainShadows=true;     Grade.ColorGainShadows=FVector4(.93f,1.f,1.04f,1);
    Grade.bOverride_ColorGainHighlights=true;  Grade.ColorGainHighlights=FVector4(1.07f,1.f,.9f,1);
    Grade.bOverride_ColorSaturation=true;      Grade.ColorSaturation=FVector4(.9f,.9f,.9f,1);
    Grade.bOverride_ColorContrast=true;        Grade.ColorContrast=FVector4(1.08f,1.08f,1.08f,1);
}

FVector AGoblinDenMode::CryptCameraOffset() const
{
    // Art-evaluation preset (Documentation/ArtDirection/Camera.md): behind the champion (west, looking east down
    // the crypt) on a 30 degree diagonal, pitch 45, FOV 40, 1600 uu.
    const float Pitch=FMath::DegreesToRadians(45.f), Dist=1600.f*CryptZoom;
    return FVector(0,Dist*FMath::Cos(Pitch),Dist*FMath::Sin(Pitch)).RotateAngleAxis(CryptYaw,FVector::UpVector);
}

// -ForgottenCrypt -CryptQA: walks the slice's objective chain and writes Saved/CryptQA.txt.
// Checks reachability on the cell grid, then drives the real game code: nest -> portcullis -> cracked wall ->
// reliquary -> oath fire -> exit (the slice restarts). Each failed step is logged as an error.
void AGoblinDenMode::CryptQA()
{
    static int Frame=0;
    static TArray<FString> Report;
    static int Failures=0;
    ++Frame;
    const auto Check=[&](bool Ok,const FString& What)
    {
        Report.Add(FString::Printf(TEXT("%s  %s"),Ok?TEXT("PASS"):TEXT("FAIL"),*What));
        if(!Ok) { ++Failures; UE_LOG(LogTemp,Error,TEXT("CRYPTQA FAIL %s"),*What); }
        else UE_LOG(LogTemp,Display,TEXT("CRYPTQA PASS %s"),*What);
    };
    const auto Go=[&](FVector At)
    {
        HeroPosition=At; Hero.Actor->SetActorLocation(At);
        if(GearActor) GearActor->SetActorLocation(At);
    };
    const auto Reach=[&](FIntPoint From,FIntPoint To)
    {
        TSet<FIntPoint> Seen{From}; TArray<FIntPoint> Open{From};
        while(Open.Num())
        {
            const FIntPoint C=Open.Pop();
            if(C==To) return true;
            for(FIntPoint D:{FIntPoint(1,0),FIntPoint(-1,0),FIntPoint(0,1),FIntPoint(0,-1)})
            {
                const FIntPoint N=C+D;
                if(!Seen.Contains(N) && (N==To || IsWalkable(N))) { Seen.Add(N); Open.Add(N); }
            }
        }
        return false;
    };
    const FDenLayout& L=*Layout;
    switch(Frame)
    {
    case 5:
    {
        CryptGod=true;
        int Alive=0; for(const FDenFoe& F:Foes) if(F.Health>0) ++Alive;
        Check(Alive>=6 && Alive<=16,FString::Printf(TEXT("%d enemies at start (target 6-12 visible, + nest brood)"),Alive));
        Check(L.Nests.Num()==1 && Nests.Num()==1,TEXT("one nest built"));
        Check(Reach(L.Start,L.Nests[0]+FIntPoint(1,0)),TEXT("nest reachable from the entrance"));
        Check(!Reach(L.Start,L.Exit),TEXT("exit sealed before the nest falls"));
        Check(!Reach(L.Start,L.Cache),TEXT("treasure chamber hidden before the wall opens"));
        break;
    }
    case 20:
        Go(Center(L.Nests[0]+FIntPoint(1,0)));
        DamageNest(Nests[0],100000,true);
        break;
    case 40:
        Check(Nests[0].Health<=0,TEXT("nest destroyed"));
        Check(GateOpen,TEXT("portcullis opened by the nest"));
        Check(Reach(L.Start,L.Exit),TEXT("exit reachable once the portcullis is up"));
        Go(Center(L.SecretEntry));
        Interact();
        break;
    case 50:
        Check(SecretOpen,TEXT("cracked wall opens from the collapsed hall"));
        Check(Reach(L.Start,L.Cache),TEXT("treasure chamber reachable"));
        Go(Center(L.Cache)+FVector(150,0,0));
        for(int I=0;I<5 && !CacheOpen;++I) Interact();   // finds nearby are claimed first
        break;
    case 60:
        Check(CacheOpen,TEXT("hidden reliquary opened"));
        Go(Center(L.Oath)+FVector(0,160,0));
        for(int I=0;I<4 && !OathLit;++I) Interact();
        break;
    case 70:
        Check(OathLit,TEXT("shrine oath fire lit"));
        Check(BossDefeated,TEXT("exit awake after the portcullis"));
        Go(Center(L.Exit));
        break;
    case 90:
    {
        Check(!GateOpen && Nests.Num()==1 && Nests[0].Health>0,TEXT("leaving through the exit restarts the slice"));
        Report.Insert(FString::Printf(TEXT("Forgotten Crypt QA: %d failure(s)"),Failures),0);
        FFileHelper::SaveStringArrayToFile(Report,*FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("CryptQA.txt")));
        UE_LOG(LogTemp,Display,TEXT("CRYPTQA DONE %d failure(s)"),Failures);
        FPlatformMisc::RequestExit(false);
        break;
    }
    default: break;
    }
}

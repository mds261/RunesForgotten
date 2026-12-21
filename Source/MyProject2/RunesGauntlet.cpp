#include "GoblinDen.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

namespace { constexpr float Step = 330; }

// Runes Forgotten - "The Gauntlet": the user-supplied Gauntlet_DarkFantasy_Dungeon.fbx as a walkable world,
// reached through the fourth portal in the Hall of Three Fires. Exploration only (no enemies yet).
//
// Pipeline: Tools/Blender/gauntlet_prep.py bakes the FBX into 16 m chunks (/Game/RunesForgotten/Gauntlet) and
// Content/RunesForgotten/Gauntlet/GauntletWorld.txt (25 cm walk mask, markers, lights, material colours, all in
// Blender metres). Unreal imports Blender (x, y, z) m as (x, -y, z) cm; GauntletOffset moves the dungeon so it
// sits on positive cells of the expedition grid.

FVector AGoblinDenMode::GauntletPoint(double X,double Y,double Z) const
{
    return FVector(X*100,-Y*100,Z*100)+GauntletOffset;
}

bool AGoblinDenMode::GauntletFree(FVector P) const
{
    const FVector Local=P-GauntletOffset;
    const int32 I=FMath::FloorToInt((Local.X/100-GauntletMin.X)/GauntletRes);
    const int32 J=FMath::FloorToInt((-Local.Y/100-GauntletMin.Y)/GauntletRes);
    return I>=0 && J>=0 && I<GauntletW && J<GauntletH && GauntletMask[J*GauntletW+I];
}

void AGoblinDenMode::PlanGauntlet()
{
    auto& D=Expedition;
    D.Handmade=false;
    D.Zones.Init(DenZone::None,D.Width*D.Height);
    GauntletMask.Reset(); GauntletLights.Reset(); GauntletChunks.Reset();
    TArray<FString> Lines;
    const FString File=FPaths::Combine(FPaths::ProjectContentDir(),TEXT("RunesForgotten/Gauntlet/GauntletWorld.txt"));
    if(!FFileHelper::LoadFileToStringArray(Lines,*File)) { UE_LOG(LogTemp,Error,TEXT("RUNES Gauntlet world missing: %s"),*File); return; }
    FVector2D Start(0,0);
    float Floor=0;
    for(const FString& Line:Lines)
    {
        TArray<FString> P;
        Line.ParseIntoArrayWS(P);
        if(P.Num()<2) continue;
        if(P[0]==TEXT("grid") && P.Num()>=6)
        {
            GauntletRes=FCString::Atof(*P[1]); GauntletMin=FVector2D(FCString::Atof(*P[2]),FCString::Atof(*P[3]));
            GauntletW=FCString::Atoi(*P[4]); GauntletH=FCString::Atoi(*P[5]);
            GauntletMask.Reserve(GauntletW*GauntletH);
        }
        else if(P[0]==TEXT("floor")) Floor=FCString::Atof(*P[1]);
        else if(P[0]==TEXT("marker") && P[1]==TEXT("PLAYER_START") && P.Num()>=5) Start=FVector2D(FCString::Atof(*P[2]),FCString::Atof(*P[3]));
        else if(P[0]==TEXT("light") && P.Num()>=9)
            GauntletLights.Add({FVector(FCString::Atof(*P[2]),FCString::Atof(*P[3]),FCString::Atof(*P[4])),
                FLinearColor(FCString::Atof(*P[5]),FCString::Atof(*P[6]),FCString::Atof(*P[7])),FCString::Atof(*P[8])});
        else if(P[0]==TEXT("chunk")) GauntletChunks.Add(P[1]);
        else if(P[0]==TEXT("m")) for(TCHAR C:P[1]) GauntletMask.Add(C==TEXT('1'));
    }
    if(GauntletMask.Num()!=GauntletW*GauntletH) { UE_LOG(LogTemp,Error,TEXT("RUNES Gauntlet mask size mismatch")); GauntletW=GauntletH=0; return; }
    // Two empty cells of margin on the low side; the dungeon's +Y (north, Blender) runs toward Unreal -Y.
    const double MaxY=GauntletMin.Y+GauntletH*GauntletRes;
    GauntletOffset=FVector(-GauntletMin.X*100+2*Step,MaxY*100+2*Step,-Floor*100);

    // Coarse cells for the atlas, flow fields and line checks: open where most of the cell is walkable.
    for(int Y=0;Y<D.Height;++Y) for(int X=0;X<D.Width;++X)
    {
        int Open=0;
        for(int SY=0;SY<4;++SY) for(int SX=0;SX<4;++SX)
            Open+=GauntletFree(FVector((X+(SX+.5f)/4)*Step,(Y+(SY+.5f)/4)*Step,0));
        D.Cells[Y*D.Width+X]=Open>=7 ? 1 : 0;
    }
    GauntletStart=GauntletPoint(Start.X,Start.Y,0);
    GauntletExit=GauntletPoint(Start.X,Start.Y-2.6,0);   // the way back stands just behind the arrival point
    const FIntPoint Far(D.Width-2,D.Height-2);           // objectives this world doesn't use
    D.Start=Tile(GauntletStart); D.FirstPack=D.Crossing=D.Start;
    D.Gate=D.Boss=D.Oath=D.Secret=D.SecretEntry=D.Cache=D.Exit=Far; D.SecretFace=1;
    D.Rooms={D.Start};
    UE_LOG(LogTemp,Display,TEXT("RUNES Gauntlet planned: mask %dx%d @%.2f m, %d lights, %d chunks"),GauntletW,GauntletH,GauntletRes,GauntletLights.Num(),GauntletChunks.Num());
}

void AGoblinDenMode::MakeGauntlet()
{
    AActor* World=Group(TEXT("The Gauntlet (user FBX)"),GauntletOffset);
    int Placed=0;
    for(const FString& Name:GauntletChunks)
    {
        UStaticMesh* Mesh=LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Game/RunesForgotten/Gauntlet/%s.%s"),*Name,*Name));
        if(!Mesh) { UE_LOG(LogTemp,Warning,TEXT("RUNES Gauntlet chunk missing %s"),*Name); continue; }
        UStaticMeshComponent* C=NewObject<UStaticMeshComponent>(World);
        World->AddInstanceComponent(C);
        C->SetupAttachment(World->GetRootComponent());
        C->SetStaticMesh(Mesh);
        C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        C->SetGenerateOverlapEvents(false);
        C->RegisterComponent();
        ++Placed;
    }
    // The FBX's own lights: braziers, chandeliers and the violet generator glows (Blender watts -> lamp units).
    for(const FGauntletLight& L:GauntletLights)
    {
        const bool Big=L.Energy>120;
        Lamp(World,GauntletPoint(L.At.X,L.At.Y,L.At.Z),L.Color,L.Energy*(Big?62.f:70.f),Big?1350.f:950.f,false);
    }
    // The way back: a small portal behind the arrival point, in the hall portals' style.
    AActor* Back=Group(TEXT("Gauntlet return portal"),GauntletExit);
    const FVector Core=GauntletExit+FVector(0,0,120);
    Piece(Back,TEXT("Cylinder"),TEXT("BlackSlate"),GauntletExit,FVector(230,180,18));
    Piece(Back,TEXT("GateCrown"),NAME_None,Core,FVector(58));
    Piece(Back,TEXT("Orb"),TEXT("Void"),Core,FVector(152,11,152));
    Piece(Back,TEXT("VigilSpiral"),TEXT("Cold"),Core+FVector(0,12,0),FVector(21),FRotator::ZeroRotator,false);
    Lamp(Back,Core+FVector(0,70,0),FLinearColor(.3f,.55f,1.f),3200,520);
    HeroPosition=GauntletStart;
    Facing=FVector(0,-1,0);
    UE_LOG(LogTemp,Display,TEXT("RUNES Gauntlet built: %d chunks, %d lights"),Placed,GauntletLights.Num());
}

void AGoblinDenMode::EnterGauntlet()
{
    Gauntlet=true;
    Sound(TEXT("stairs"),HeroPosition);
    LoadStage(Level,false);
    if(Hero.Actor) Hero.Actor->SetActorLocation(HeroPosition);
    UpdateCamera(0,true);
    SendNotice(TEXT("The Gauntlet   /   the return portal stands behind you"),4.5f);
}

void AGoblinDenMode::LeaveGauntlet()
{
    Gauntlet=false;
    Sound(TEXT("stairs"),HeroPosition);
    LoadStage(Lit,false,true);
    HeroPosition=Portal(4)+FVector(0,150,0);
    if(Hero.Actor) Hero.Actor->SetActorLocation(HeroPosition);
    UpdateCamera(0,true);
}

void AGoblinDenMode::MakeGauntletPortal(AActor* Hall)
{
    // Fourth hall portal: lower and smaller than the three realm gates so it never hides the hall.
    const FVector Base=Portal(4), Core=Base+FVector(0,0,128);
    Piece(Hall,TEXT("Cylinder"),TEXT("BlackSlate"),Base,FVector(250,195,22));
    Piece(Hall,TEXT("GateCrown"),NAME_None,Core,FVector(62));
    Piece(Hall,TEXT("Orb"),TEXT("Void"),Core,FVector(162,12,162));
    Piece(Hall,TEXT("VigilEye"),TEXT("VigilRealm0"),Core+FVector(0,9,0),FVector(62),FRotator::ZeroRotator,false);
    Piece(Hall,TEXT("VigilSpiral"),TEXT("Spark"),Core+FVector(0,14,0),FVector(23),FRotator::ZeroRotator,false);
    Lamp(Hall,Core+FVector(0,80,0),FLinearColor(.62f,.25f,1.f),4200,560);
}

// -GauntletQA: hall -> fourth portal -> dungeon tour -> return portal -> hall, with checks and screenshots
// (Saved/GauntletQA_*.png, Saved/GauntletQA.txt).
void AGoblinDenMode::GauntletQA()
{
    static int Frame=0, Failures=0;
    static TArray<FString> Report;
    ++Frame;
    const auto Check=[&](bool Ok,const FString& What)
    {
        Report.Add(FString::Printf(TEXT("%s  %s"),Ok?TEXT("PASS"):TEXT("FAIL"),*What));
        if(!Ok) ++Failures;
        UE_LOG(LogTemp,Display,TEXT("GAUNTLETQA %s %s"),Ok?TEXT("PASS"):TEXT("FAIL"),*What);
    };
    const auto Go=[&](FVector At){ HeroPosition=At; if(Hero.Actor) Hero.Actor->SetActorLocation(At); UpdateCamera(0,true); };
    const auto Shot=[&](const TCHAR* Name){ FScreenshotRequest::RequestScreenshot(FPaths::Combine(FPaths::ProjectSavedDir(),FString::Printf(TEXT("GauntletQA_%s.png"),Name)),false,false); };
    struct FStop { int At; double X, Y; const TCHAR* Name; };
    static const FStop Tour[]={{260,0,-36,TEXT("entry")},{340,0,-6,TEXT("greathall")},{420,0,13,TEXT("trapgallery")},{500,0,47,TEXT("bosssanctum")},{580,-24,-11,TEXT("ossuary")}};
    if(Frame==10) { LoadStage(0,false,true); Go(Portal(4)+FVector(0,110,0)); }
    if(Frame==90) { Check(InHall && NearPortal()==4,TEXT("hero beside the fourth hall portal")); Shot(TEXT("hall")); }
    if(Frame==140) UsePortal();
    if(Frame==200)
    {
        Check(Gauntlet && IsExpedition() && !InHall,TEXT("portal loads the Gauntlet"));
        Check(CanStand(HeroPosition,40),TEXT("arrival point is walkable"));
        Check(FVector::Dist2D(HeroPosition,GauntletExit)>150,TEXT("arrival is clear of the return portal"));
        Shot(TEXT("arrival"));
    }
    for(const FStop& S:Tour)
    {
        if(Frame==S.At) Go(GauntletPoint(S.X,S.Y,0));
        if(Frame==S.At+60) { Check(CanStand(HeroPosition,40),FString::Printf(TEXT("%s walkable"),S.Name)); Shot(S.Name); }
    }
    if(Frame==660) Go(GauntletStart);
    if(Frame==700) Go(GauntletExit+FVector(0,-60,0));
    if(Frame==780)
    {
        Check(InHall && !Gauntlet,TEXT("return portal leads back to the hall"));
        Check(FVector::Dist2D(HeroPosition,Portal(4))<300,TEXT("hero arrives beside the fourth portal"));
        Shot(TEXT("returned"));
    }
    if(Frame==820)
    {
        Report.Insert(FString::Printf(TEXT("Gauntlet QA: %d failure(s)"),Failures),0);
        FFileHelper::SaveStringArrayToFile(Report,*FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("GauntletQA.txt")));
        FPlatformMisc::RequestExit(false);
    }
}

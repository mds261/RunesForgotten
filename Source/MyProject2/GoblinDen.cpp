
#include "GoblinDen.h"
#include "HAL/IConsoleManager.h"
#include "Fonts/CompositeFont.h"
#include "Styling/CoreStyle.h"

#include "Animation/AnimationAsset.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/AudioComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "GameFramework/ForceFeedbackEffect.h"
#include "GameFramework/PlayerInput.h"
#include "Misc/CoreDelegates.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Modules/ModuleManager.h"
#include "Sound/SoundBase.h"
#include "UnrealClient.h"

// Some engine installs are missing Slate's own font files; every text draw then retries the load and logs a warning.
// Point Slate's default font at Windows fonts only in that case, so a repaired install behaves normally.
class FDenGameModule : public FDefaultGameModuleImpl
{
    virtual void StartupModule() override
    {
        if (FPaths::FileExists(FPaths::EngineContentDir()/TEXT("Slate/Fonts/Roboto-Regular.ttf"))) return;
        const FString Dir = FPlatformMisc::GetEnvironmentVariable(TEXT("WINDIR"))/TEXT("Fonts");
        const auto Face = [&](const TCHAR* File) { return FFontData(Dir/File,EFontHinting::Default,EFontLoadingPolicy::LazyLoad); };
        if (!FPaths::FileExists(Dir/TEXT("segoeui.ttf"))) return;
        FCompositeFont& Font = const_cast<FCompositeFont&>(*FCoreStyle::GetDefaultFont());
        for (FTypefaceEntry& Entry : Font.DefaultTypeface.Fonts)
        {
            const FString Name = Entry.Name.ToString();
            Entry.Font = Face(Name.Contains(TEXT("Bold")) ? TEXT("segoeuib.ttf") : Name.Contains(TEXT("Italic")) ? TEXT("segoeuii.ttf") : TEXT("segoeui.ttf"));
        }
        for (FTypefaceEntry& Entry : Font.FallbackTypeface.Typeface.Fonts) Entry.Font = Face(TEXT("seguisym.ttf"));
#if WITH_EDITOR
        Font.MakeDirty();
#endif
    }
};
IMPLEMENT_PRIMARY_GAME_MODULE(FDenGameModule, MyProject2, "MyProject2");

#include "DenLayout.inl"

namespace
{
    constexpr float Step = 330;
    constexpr float ClassHealth[] = {155, 112, 120, 105};
    constexpr float ClassSpeed[] = {490, 620, 555, 505};
    constexpr float MeleeReach[] = {268, 218, 0, 0};
    constexpr float AttackDamage[] = {32, 27, 27, 34};
    constexpr float Charge[] = {.19f, .105f, .215f, .29f};
    constexpr float Cadence[] = {.45f, .29f, .43f, .57f};

    const TCHAR* Models[] = {TEXT("Knight"), TEXT("Blade"), TEXT("Archer"), TEXT("Mage"), TEXT("Stalker"), TEXT("Spitter"), TEXT("Cyclops"), TEXT("Broodmother"), TEXT("Crown"), TEXT("Ember")};

    float Distance(FVector A, FVector B) { return FVector::Dist2D(A,B); }
    FVector Direction(FVector A, FVector B) { return (B-A).GetSafeNormal2D(); }
    FVector Turn(FVector V, float Angle) { return V.RotateAngleAxis(Angle, FVector::UpVector); }
}

AGoblinDenMode::AGoblinDenMode()
{
    PrimaryActorTick.bCanEverTick = true;
    HUDClass = ADenHUD::StaticClass();
    DefaultPawnClass = nullptr;
}

const TCHAR* AGoblinDenMode::StageName(int32 Index)
{
    static const TCHAR* Names[] = {TEXT("Rootvein Grotto"), TEXT("Thornveil"), TEXT("Cinder Orchard")};
    return Names[FMath::Clamp(Index,0,2)];
}

const TCHAR* AGoblinDenMode::ClassName(int32 Index)
{
    static const TCHAR* Names[] = {TEXT("Ashen Knight"), TEXT("Grave Blade"), TEXT("Thorn Archer"), TEXT("Hollow Mage")};
    return Names[FMath::Clamp(Index,0,3)];
}

const TCHAR* AGoblinDenMode::RelicName(int32 Class, int32 Slot)
{
    static const TCHAR* Names[4][6] =
    {
        {TEXT("Silkbound Plate"),TEXT("Broodslayer"),TEXT("Briar Greatsword"),TEXT("Crownforged Plate"),TEXT("Kilnkeeper's Mantle"),TEXT("Last Light")},
        {TEXT("Veil of Silk"),TEXT("Widow's Teeth"),TEXT("Hedge Knives"),TEXT("Poacher's Leathers"),TEXT("Ashen Shroud"),TEXT("Cinder Fangs")},
        {TEXT("Webweaver Mail"),TEXT("Widowwood Bow"),TEXT("Huntsman's Yew"),TEXT("Crownleaf Harness"),TEXT("Emberweave"),TEXT("Kilnstring")},
        {TEXT("Silken Cowl"),TEXT("Webfire Crook"),TEXT("Blackthorn Staff"),TEXT("Regent's Vestments"),TEXT("Ash Oracle Robe"),TEXT("Ember Scepter")}
    };
    return Names[FMath::Clamp(Class,0,3)][FMath::Clamp(Slot,0,5)];
}

FVector AGoblinDenMode::Center(FIntPoint Cell) { return FVector((Cell.X+.5f)*Step,(Cell.Y+.5f)*Step,0); }
FIntPoint AGoblinDenMode::Tile(FVector P) { return FIntPoint(FMath::FloorToInt(P.X/Step), FMath::FloorToInt(P.Y/Step)); }

void AGoblinDenMode::BeginPlay()
{
    Super::BeginPlay();
    // Standalone only. Never alter the editor viewport or saved user scalability settings.
    const bool Iris=FPlatformMisc::GetPrimaryGPUBrand().Contains(TEXT("Iris"));
    if(!GIsEditor && (Iris || FParse::Param(FCommandLine::Get(),TEXT("DenFast"))) &&
        !FParse::Param(FCommandLine::Get(),TEXT("DenNative")))
    {
        const auto Set=[](const TCHAR* Name,int Value)
        {
            if(auto* Variable=IConsoleManager::Get().FindConsoleVariable(Name))
                Variable->Set(Value,ECVF_SetByCode);
        };
        FastProfile=true;
        Set(TEXT("r.ScreenPercentage"),72);
        Set(TEXT("r.AntiAliasingMethod"),1);
        Set(TEXT("r.FXAA.Quality"),2);
        if(auto* Sharp=IConsoleManager::Get().FindConsoleVariable(TEXT("r.Tonemapper.Sharpen")))
            Sharp->Set(.4f,ECVF_SetByCode);
        Set(TEXT("r.MotionBlurQuality"),0);
        // The dungeon has three authored direct lights. Keep their colour and
        // use local contact patches on Iris in place of per-skeleton shadow passes.
        Set(TEXT("r.DynamicGlobalIlluminationMethod"),0);
        Set(TEXT("r.ReflectionMethod"),0);
        Set(TEXT("r.ShadowQuality"),0);
        Set(TEXT("r.Shadow.Virtual.Enable"),0);
        Set(TEXT("r.DistanceFieldAO"),0);
        Set(TEXT("r.DepthOfFieldQuality"),0);
        Set(TEXT("r.LensFlareQuality"),0);
        Set(TEXT("r.ContactShadows"),0);
        Set(TEXT("r.SSR.Quality"),0);
        Set(TEXT("r.AmbientOcclusionLevels"),0);
        Set(TEXT("r.VolumetricFog"),0);
        // Keep the authored bloom and vignette. Reduce the 3D light grid for translucent effects.
        Set(TEXT("r.TranslucencyLightingVolumeDim"),32);
        Set(TEXT("r.Tonemapper.Quality"),2);
        Set(TEXT("r.BloomQuality"),1);
        UE_LOG(LogTemp,Display,TEXT("DEN Iris performance profile enabled"));
    }
    Trailer = FParse::Param(FCommandLine::Get(), TEXT("Trailer"));
    Reel = Trailer || FParse::Param(FCommandLine::Get(), TEXT("Reel"));
    View = GetWorld()->SpawnActor<ACameraActor>();
    View->GetCameraComponent()->SetFieldOfView(47);
    View->GetCameraComponent()->PostProcessBlendWeight = 1;
    auto& Exposure = View->GetCameraComponent()->PostProcessSettings;
    Exposure.bOverride_AutoExposureMinBrightness = true;
    Exposure.bOverride_AutoExposureMaxBrightness = true;
    Exposure.AutoExposureMinBrightness = 0;
    Exposure.AutoExposureMaxBrightness = 0;
    Exposure.bOverride_BloomIntensity = true;
    Exposure.BloomIntensity = .46;
    Exposure.bOverride_MotionBlurAmount = true;
    Exposure.MotionBlurAmount = .075f;
    Exposure.bOverride_AmbientOcclusionIntensity = true;
    Exposure.AmbientOcclusionIntensity = 1.16f;
    Exposure.bOverride_AmbientOcclusionRadius = true;
    Exposure.AmbientOcclusionRadius = 85;
    Exposure.bOverride_ColorSaturation = true;
    Exposure.ColorSaturation = FVector4(.96,.92,.96,1);
    Exposure.bOverride_ColorGain = true;
    Exposure.ColorGain = FVector4(1.04,.99,1.035,1);
    Exposure.bOverride_VignetteIntensity = true;
    Exposure.VignetteIntensity = .4;
    Exposure.bOverride_ColorContrast = true;
    Exposure.ColorContrast = FVector4(1.06,1.03,1.0,1);
    ConfigureAssets();
#if !UE_BUILD_SHIPPING
    Regression=FParse::Param(FCommandLine::Get(),TEXT("DenRegression"));
    if(Regression) SaveSlot=TEXT("DenAutomatedRegression");
#endif
    if(FParse::Param(FCommandLine::Get(),TEXT("MotionQA"))) SaveSlot=TEXT("DenBenchmarkOnly");
    // Runes Forgotten slice: never read or write the campaign save.
    Crypt=FParse::Param(FCommandLine::Get(),TEXT("ForgottenCrypt"));
    if(Crypt) SaveSlot=TEXT("RunesForgottenCryptDev");
    CryptGod=Crypt && FParse::Param(FCommandLine::Get(),TEXT("CryptGod"));
    if(Crypt) FParse::Value(FCommandLine::Get(),TEXT("CryptZoom="),CryptZoom);
    Saved = Cast<UDenRunSave>(UGameplayStatics::LoadGameFromSlot(SaveSlot,0));
    FoundSave = Saved && !Saved->Complete;
    TopScore = Saved ? Saved->TopScore : 0;
    // Pause when the window loses focus mid-run, but never during captures or QA.
    DeactivateHandle = FCoreDelegates::ApplicationWillDeactivateDelegate.AddUObject(this,&AGoblinDenMode::OnApplicationDeactivated);
    LoadStage(0, true);
    UE_LOG(LogTemp, Display, TEXT("DEN SESSION READY - native dungeon, %d staged enemies"), Foes.Num());
}

void AGoblinDenMode::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    FCoreDelegates::ApplicationWillDeactivateDelegate.Remove(DeactivateHandle);
    Super::EndPlay(EndPlayReason);
}

void AGoblinDenMode::OnApplicationDeactivated()
{
    // Never interrupt the reel, captures or automated runs.
    if (Screen != 1 || Reel || Trailer) return;
#if !UE_BUILD_SHIPPING
    if (Regression || FParse::Param(FCommandLine::Get(),TEXT("ExpeditionQA")) || FParse::Param(FCommandLine::Get(),TEXT("MotionQA")) ||
        FParse::Param(FCommandLine::Get(),TEXT("RootveinQA")) || FParse::Param(FCommandLine::Get(),TEXT("DenShot")) ||
        FParse::Param(FCommandLine::Get(),TEXT("DenRegression"))) return;
    int32 QAFloor = -1;
    if (FParse::Value(FCommandLine::Get(),TEXT("FloorQA="),QAFloor)) return;
#endif
    Screen = 2;
}

void AGoblinDenMode::Tick(float Delta)
{
    Super::Tick(Delta);
    if (!View || !Layout) return;
    Clock += Delta;
    if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
    {
        if (PC->GetViewTarget() != View)
        {
            PC->SetViewTarget(View);
            PC->bShowMouseCursor = true;
            FInputModeGameAndUI Mode;
            Mode.SetHideCursorDuringCapture(false);
            Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
            PC->SetInputMode(Mode);
        }
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("MotionQA"))) { MotionQA(); return; }
    if(FParse::Param(FCommandLine::Get(),TEXT("GauntletQA"))) GauntletQA();
    if(Crypt && !CryptStarted)
    {
        CryptStarted=true; ClassIndex=0; Relics=0; Checkpoints[0]=0;
        LoadStage(0,false,false);
        SendNotice(TEXT("The Forgotten Crypt"),4.f);
        return;
    }
    if(Crypt && FParse::Param(FCommandLine::Get(),TEXT("CryptQA"))) CryptQA();
    if (Reel)
    {
        PlayReel(Delta);
        return;
    }
#if !UE_BUILD_SHIPPING
    if(Regression)
    {
        if(FParse::Param(FCommandLine::Get(),TEXT("CampaignQA")))
        {
#include "DenCampaignQA.inl"
        }
        else
        {
#include "DenRegression.inl"
        }
    }

    if(FParse::Param(FCommandLine::Get(),TEXT("ExpeditionQA"))) { ExpeditionQA(); return; }
    { int32 QAFloor=-1; if(FParse::Value(FCommandLine::Get(),TEXT("FloorQA="),QAFloor)) { FloorQA(); return; } }
    // A deterministic art review in the real level. No save data or normal input is touched.
    if (FParse::Param(FCommandLine::Get(), TEXT("RootveinQA")))
    {
        static int32 Shot = 0;
        static int32 QAStage = 0;
        static FVector QAAt = FVector::ZeroVector;
        ++Shot;
        if (Shot == 1)
        {
            // -QAStage=N reviews another depth; its boss (phase 4) is framed for its larger size.
            FParse::Value(FCommandLine::Get(), TEXT("QAStage="), QAStage);
            ClassIndex = 1;
            LoadStage(QAStage, false, false);
            if (Nests.IsEmpty() && QAStage == 0) { FPlatformMisc::RequestExit(false); return; }
            QAAt = Nests.IsEmpty() ? Hero.Actor->GetActorLocation() : Nests[0].Center;
            Hero.Actor->SetActorHiddenInGame(true);
            for (FDenFoe& E : Foes) E.Body.Actor->SetActorHiddenInGame(true);
        }
        const FVector At = QAAt;
        const int32 Phase = (Shot-1)/34;
        const int32 Frame = (Shot-1)%34;
        if (Frame == 0)
        {
            if (!Nests.IsEmpty()) Nests[0].Actor->SetActorHiddenInGame(Phase != 0);
            for (FDenFoe& E : Foes) E.Body.Actor->SetActorHiddenInGame(true);
            const bool Wide = Phase == 0;
            if (!Wide) for (FDenFoe& E : Foes)
            {
                if (E.Type != Phase-1) continue;
                E.Body.Actor->SetActorHiddenInGame(false);
                E.Body.Actor->SetActorLocationAndRotation(At, FRotator(0, 64, 0));
                break;
            }
            const float Scale = QAStage > 0 && Phase == 4 ? 1.8f : 1.f;
            const FVector Eye = At + (Wide ? FVector(0,915,1040) : FVector(-72,Phase==4 ? 704 : 474,Phase==3 ? 290 : 220))*Scale;
            const FVector Focus = At + FVector(0,0,Wide ? 60 : Phase==3 ? 119 : 81)*Scale;
            View->SetActorLocationAndRotation(Eye, (Focus-Eye).Rotation());
        }
        Rehearse(1.f/30.f);
        if (Frame == 29)
            FScreenshotRequest::RequestScreenshot(FPaths::Combine(FPaths::ProjectSavedDir(),(QAStage ? FString::Printf(TEXT("Depth%d_%d.png"),QAStage,Phase) : FString::Printf(TEXT("Rootvein%d.png"),Phase))), false, false);
        if (Shot >= 170) FPlatformMisc::RequestExit(false);
        return;
    }
#endif
    if (FParse::Param(FCommandLine::Get(), TEXT("DenShot")))
    {
        static int32 Frame = 0;
        ++Frame;
        if (Frame == 1)
        {
            ClassIndex = 1;
            Relics = 0;
            LoadStage(0, false, false);
        }
        if (Frame == 12)
        {
            FDenFoe* Jaw = nullptr;
            for (FDenFoe& Foe : Foes) if (Foe.Type == 4) Jaw = &Foe;
            if (Jaw)
            {
                FVector Best(0, -1, 0);
                float BestLen = 0;
                for (int32 I = 0; I < 8; ++I)
                {
                    const FVector Dir = FVector::ForwardVector.RotateAngleAxis(I * 45.f, FVector::UpVector);
                    float Len = 0;
                    while (Len < 720 && CanStand(Jaw->Position + Dir * (Len + 40), 55)) Len += 40;
                    if (Len > BestLen) { BestLen = Len; Best = Dir; }
                }
                Jaw->Alert = true;
                Jaw->Aim = Best;
                Jaw->Phase = .9f;
                Jaw->RushLeft = FMath::Min(BestLen, 640.f);
                HeroPosition = Jaw->Position + Best * 260.f;
                Facing = -Best;
                if (Hero.Actor) Hero.Actor->SetActorLocation(HeroPosition);
                if (Jaw->Body.Actor)
                {
                    Jaw->Body.Actor->SetActorLocation(Jaw->Position);
                    Jaw->Body.Actor->SetActorRotation(Best.Rotation());
                }
                UpdateChargeMark(*Jaw);
            }
            UpdateCamera(0, true);
        }
        if (Frame == 24)
            FScreenshotRequest::RequestScreenshot(FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("ChargeLane.png")), false, false);
        if (Frame == 28 && Nests.Num() > 0)
        {
            HeroPosition = Nests[0].Center + FVector(0, -240, 0);
            Facing = FVector(0, 1, 0);
            if (Hero.Actor) Hero.Actor->SetActorLocation(HeroPosition);
            if (Nests[0].Health > 0) DamageNest(Nests[0], 99999.f, true);
            UpdateCamera(0, true);
        }
        if (Frame > 28 && Frame < 48) StepFalls(1.f / 30.f);
        if (Frame == 46)
            FScreenshotRequest::RequestScreenshot(FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("NestFall.png")), false, false);
        if (Frame > 54) FPlatformMisc::RequestExit(false);
        return;
    }
    // Adaptive score: swell with nearby danger, duck behind menus and pauses.
    {
        float Threat = 0;
        if (Screen == 1)
            for (const FDenFoe& E : Foes)
                if (E.Health > 0 && E.Alert)
                    Threat += 1.f-FMath::SmoothStep(600.f,1700.f,Distance(E.Position,HeroPosition));
        const float Heat = FMath::SmoothStep(0.f,3.5f,Threat);
        // Keep the authored .31 bed. Danger only lifts it a little, and menus duck under it.
        const float Bed = .31f;
        MusicLevel = FMath::FInterpTo(MusicLevel, Screen == 1 ? Bed+Bed*.28f*Heat : Screen == 6 ? Bed*.55f : Bed*.5f, Delta, 1.7f);
        MusicPitch = FMath::FInterpTo(MusicPitch, 1.f+.015f*Heat, Delta, 1.7f);
        if (Ambient) { Ambient->SetVolumeMultiplier(MusicLevel); Ambient->SetPitchMultiplier(MusicPitch); }
    }
    const float CameraDelta=Delta;
    if (Screen == 1)
    {
        NoticeTime = FMath::Max(0.f, NoticeTime-Delta);
        Shake = FMath::Max(0.f, Shake-Delta*108.f);
        CounterTime=FMath::Max(0.f,CounterTime-Delta);
        // Only slow the part of a frame covered by a heavy impact.
        const float ImpactTime=FMath::Min(Delta,HitStop);
        HitStop-=ImpactTime;
        Delta-=ImpactTime*.32f;
        AttackWait = FMath::Max(0.f, AttackWait-Delta);
        Skill = FMath::Max(0.f, Skill-Delta);
        Dash = FMath::Max(0.f, Dash-Delta);
        OathPower = FMath::Max(0.f, OathPower-Delta);
        Invulnerable = FMath::Max(0.f, Invulnerable-Delta);
        DamagePulse = FMath::Max(0.f, DamagePulse-Delta);
        StreakClock = FMath::Max(0.f, StreakClock-Delta);
        if (StreakClock <= 0) Streak = 0;
        HurtMark = FMath::Max(0.f, HurtMark-Delta);
        if (!InHall) RunTime += Delta;

        AttackBuffer = FMath::Max(0.f, AttackBuffer-Delta);
        ComboGrace = FMath::Max(0.f, ComboGrace-Delta);
        if (AttackBuffer <= 0) QueuedStrike = 0;
    }
    if(Screen==6)
    {
        FallHero(Delta);
        Rehearse(Delta);
        UpdateEffects(Delta);
        UpdateCamera(Delta);
        return;
    }
    ReadControls(Delta);
    if (Screen==0 || Screen==1) UpdateArmPose(Delta);
    if (Screen == 1 && !InHall)
    {
        Fight(Delta);
        if(InHall) return;
        if(Screen==1 && IsExpedition()) ExpeditionTick(Delta);
        if (Screen == 1) UpdateTraps(Delta);
        if (Screen == 1) UpdateNests(Delta);
        if (Screen == 1) UpdateEnemies(Delta);
        if (Screen == 1) UpdateBolts(Delta);
    }
    if(Screen==1 && !InHall) Rehearse(Delta);
    if (Screen == 1 || Screen == 0) UpdateEffects(Delta);
    UpdateCamera(CameraDelta);
}

// Only the Iris/DenFast preset owns these values. Keep native UI resolution.
// Separate thresholds prevent toggling detail when a pack crosses the camera edge.
static void DenCrowdResolution(int32 Nearby)
{
    static IConsoleVariable* Percent=IConsoleManager::Get().FindConsoleVariable(TEXT("r.ScreenPercentage"));
    if(!Percent) return;
    const float Current=Percent->GetFloat();
    if(Nearby>=48 && Current==72.f) Percent->Set(62.f,ECVF_SetByCode);
    else if(Nearby<=40 && Current==62.f) Percent->Set(72.f,ECVF_SetByCode);
}

void AGoblinDenMode::LoadStage(int32 Stage, bool InMenu, bool Hall)
{
    if(FastProfile) DenCrowdResolution(0);
    FuryAge=-1; Struck.Reset(); Recoil.Reset(); Sigil.Reset(); TrainRig.Reset(); Performers.Reset();
    DustColumns.Reset(); Censers.Reset(); CounterMark.Reset();
    CounterTime=0; CounterStrike=false;
    Fields.Reset(); Hatch=0; SlowTime=RaidTimer=0;
    InHall=Hall; Reinforcements=0; RallyTime=0;
    if(Hall || InMenu) Gauntlet=false;
    OathPower=Shake=0;
    if (Ambient) { Ambient->Stop(); Ambient->DestroyComponent(); Ambient = nullptr; }
    for (AActor* Actor : StageActors) if (IsValid(Actor)) Actor->Destroy();
    ResetFalls();
    StageActors.Reset(); Foes.Reset(); Nests.Reset(); Traps.Reset(); Lamps.Reset(); Motes.Reset(); Bolts.Reset(); Explored.Reset(); Pops.Reset();
    GateActor = SecretActor = ChestActor = DropActor = GearActor = FireGate = nullptr;
    Level = FMath::Clamp(Stage,0,2);
    Layout = &DenLayouts[Level];
    Finds.Reset(); Gold=Keys=RushWave=RushAlive=PendingRaid=0; RushClock=Arrival=0;
    FloorIndex=Checkpoints[Level];
    // Keep the selection diorama and legacy single-room art captures lightweight.
    if(!Hall && !InMenu && (!Reel || Trailer) && !FParse::Param(FCommandLine::Get(),TEXT("RootveinQA")) && !FParse::Param(FCommandLine::Get(),TEXT("DenShot")))
    {
        Layout=&Expedition;
        RunSeed=FMath::Rand();
        PlanExpedition();
    }
    Art.Initialize(1729+Level*91);
    HeroPosition = InMenu ? Center(Layout->Boss) + FVector(0,0,5) : Center(Layout->Start);
    Facing = InMenu ? FVector(-.24,.97,0) : FVector(0,-1,0);
    FlowOrigin = FIntPoint(-1,-1);
    GateOpen = SecretOpen = CacheOpen = BossDefeated = OathLit = false;
    MaxHealth = ClassHealth[ClassIndex] + 12 * FMath::CountBits(static_cast<uint64>(Relics & 0b011001));
    Health = MaxHealth;
    Tonics = 2;
    Fallen = 0;
    Streak = 0; StreakClock = 0; HurtMark = 0;
    if (InMenu) { RunSlain = 0; RunScore = 0; TopStreak = 0; RunTime = 0; }
    Fury = Dash = Skill = AttackWait = AttackPhase = Invulnerable = DashTime = DamagePulse = HitStop = 0;
    AttackBuffer = ComboGrace = BowDraw = ShotPower = 0;
    QueuedStrike = Strike = Combo = 0;
    ImpactPending = DrawingBow = DodgeRewarded = false;
    if (InHall) { HeroPosition=FVector(0,315,0); MakeHall(); }
    else MakeDungeon();
    if (InMenu) for (FDenFoe& Foe : Foes) Foe.Body.Actor->SetActorHiddenInGame(true);
    LightScene(InMenu);
    Screen = InMenu ? 0 : 1;
    MakeHero();
    const TCHAR* Music[] = {TEXT("music_descent"),TEXT("music_thornveil"),TEXT("music_woodland")};
    if (USoundBase* Audio = Sounds.FindRef(FString(Music[Level])))
        Ambient = UGameplayStatics::SpawnSound2D(this, Audio, .31f);
    UpdateCamera(0,true);
    NoticeTime=0; // The objective panel already names this floor.
    Fate.Reset();
}

void AGoblinDenMode::PlayReel(float Delta)
{
    Delta = FMath::Min(Delta, 0.05f);
    HitStop = 0;
    AttackWait = FMath::Max(0.f, AttackWait - Delta);
    Skill = FMath::Max(0.f, Skill - Delta);
    Dash = FMath::Max(0.f, Dash - Delta);
    ComboGrace = FMath::Max(0.f, ComboGrace - Delta);
    Shake = FMath::Max(0.f, Shake - Delta * 28.f);
    DamagePulse = FMath::Max(0.f, DamagePulse - Delta);

    static int32 Shot = -1;
    static float T = 0;
    static int32 Fired = 0;
    static FVector RunDir = FVector(0, -1, 0);
    static FVector Eye = FVector(0, 1700, 1440);
    static FVector Look = FVector(0, 80, 90);
    static bool Dashed = false;
    static float NextSwing = 0;
    static int32 Lock = -1;
    static bool Planted = false;
    static bool UsedHeavy = false;
    static bool UsedFury = false;
    static int32 Veil = 2;
    static float Shade = 1.f;
    static int32 Pending = -1;

    auto Cut = [&](FVector AtEye, FVector AtLook)
    {
        Eye = AtEye;
        Look = AtLook;
        if (View) View->SetActorLocationAndRotation(Eye, (Look - Eye).Rotation());
    };
    auto RightOf = [](FVector Forward)
    {
        return FVector::CrossProduct(FVector::UpVector, Forward.GetSafeNormal2D());
    };
    auto Longest = [&](FVector From)
    {
        FVector Best = FVector(0, -1, 0);
        float BestLen = 0;
        for (int32 I = 0; I < 8; ++I)
        {
            const FVector Dir = FVector::ForwardVector.RotateAngleAxis(I * 45.f, FVector::UpVector);
            float Len = 0;
            while (Len < 1600 && CanStand(From + Dir * (Len + 50), 46)) Len += 50;
            if (Len > BestLen) { BestLen = Len; Best = Dir; }
        }
        return Best;
    };
    auto Swing = [&](int32 Kind)
    {
        if (InHall || AttackWait > 0 || ImpactPending || DashTime > 0) return;
        Strike = Kind;
        CounterStrike = false;
        QueuedStrike = 0;
        Combo = Kind == 1 && ComboGrace > 0 ? (Combo + 1) % 3 : 0;
        const float Finisher = Combo == 2 ? 1.36f : 1.f;
        AttackPhase = Charge[ClassIndex] * (Kind == 1 ? Finisher : Kind == 2 ? 1.40f : 1.8f);
        DrawTime = AttackPhase;
        DrawStart = Pull;
        AttackWait = AttackPhase + (Cadence[ClassIndex] - Charge[ClassIndex]) * (Kind == 1 ? Finisher : 1.75f);
        ComboGrace = Kind == 1 ? AttackWait + .37f : 0;
        StrikeAim = Facing;
        ImpactPending = true;
        Hero.Motion = -1;
        if (ClassIndex == 2)
        {
            ShotPower = FMath::Clamp(BowDraw / .72f, .55f, 1.f);
            DrawingBow = false;
            BowDraw = 0;
        }
        else
        {
            SetMotion(Hero, Combo == 2 ? 3 : Kind + 1);
            Sound(ClassIndex == 3 ? TEXT("magic") : TEXT("swing"), HeroPosition, Combo == 2 ? .88f : .64f);
        }
    };
    auto Dodge = [&](FVector Dir)
    {
        if (DashTime > 0) return;
        DashTime = .19f;
        DodgeAim = Dir.GetSafeNormal2D();
        if (DodgeAim.IsNearlyZero()) DodgeAim = Facing;
        Facing = DodgeAim;
        ImpactPending = false;
        AttackPhase = AttackWait = 0;
        Invulnerable = .35f;
        Burst(HeroPosition + FVector(0, 0, 16), TEXT("Dust"), 7, 210);
        Sound(TEXT("dodge"), HeroPosition, .72f);
    };
    auto MoveHero = [&](FVector Wish, FVector Aim = FVector::ZeroVector)
    {
        if (DashTime > 0)
        {
            const float Before = DashTime / .19f;
            DashTime = FMath::Max(0.f, DashTime - Delta);
            const float After = DashTime / .19f;
            const float Length[] = {268, 316, 291, 278};
            Hero.MoveVelocity = FVector::ZeroVector;
            HeroPosition = SweepStep(HeroPosition, DodgeAim * (Length[ClassIndex] * (Before * Before - After * After)), 46);
            SetMotion(Hero, 1, .91f + .86f * Before);
        }
        else
        {
            const FVector Old = HeroPosition;
            float Weight = ImpactPending ? (ClassIndex == 1 ? .76f : .62f) : AttackWait > 0 ? .81f : 1.f;
            if (DrawingBow) Weight = .54f;
            const FVector Desired = Wish.GetClampedToMaxSize(1) * Weight * ClassSpeed[ClassIndex];
            const bool Turning = FVector::DotProduct(Hero.MoveVelocity, Desired) < 0.f;
            const float Drive[] = {4300, 8250, 6200, 4650};
            const float Acceleration = Drive[ClassIndex] * (Desired.IsNearlyZero() ? 1.53f : Turning ? 1.77f : 1.f);
            Hero.MoveVelocity = FMath::VInterpConstantTo(Hero.MoveVelocity, Desired, Delta, Acceleration);
            HeroPosition = Slide(HeroPosition, Hero.MoveVelocity * Delta, 46);
            const FVector Travel = HeroPosition - Old;
            const FVector Want = Aim.SizeSquared() > .05f ? Aim.GetSafeNormal2D() : Wish.GetSafeNormal2D();
            if (Want.SizeSquared() > .05f) Facing = FMath::VInterpNormalRotationTo(Facing, Want, Delta, 460.f);
            if (ImpactPending) StrikeAim = Facing;
            if (AttackWait <= 0 || ClassIndex == 2)
            {
                const float Speed = Travel.Size2D() / FMath::Max(Delta, .001f);
                const float WalkLimit = Hero.Motion == 1 ? 205.f : 255.f;
                if (Speed < 18.f) SetMotion(Hero, 0);
                else
                {
                    const bool Walk = Speed < WalkLimit;
                    const float Pace[] = {.91f, 1.09f, 1.01f, .96f};
                    const float NormalSpeed = (Walk ? 127.f : 478.f) * Pace[ClassIndex] * Hero.RigScale;
                    const float Forward = FVector::DotProduct(Facing, Travel.GetSafeNormal2D());
                    ReverseStride = Forward < (ReverseStride ? .06f : -.13f);
                    SetMotion(Hero, Walk ? 5 : 1, (ReverseStride ? -1.f : 1.f) * FMath::Clamp(Speed / NormalSpeed, .20f, 1.70f));
                }
            }
        }
        if (Hero.Actor)
        {
            Hero.Actor->SetActorLocation(HeroPosition);
            FRotator Stance = Facing.Rotation();
            const FVector LocalVelocity = Stance.UnrotateVector(Hero.MoveVelocity);
            const float Plant = FMath::Clamp(Hero.MoveVelocity.Size2D() / ClassSpeed[ClassIndex], 0.f, 1.f);
            const float Turn = FMath::FindDeltaAngleDegrees(Hero.Actor->GetActorRotation().Yaw, Stance.Yaw);
            Stance.Roll = FMath::Clamp(-Turn * .14f + float(LocalVelocity.Y) * .007f, -7.f, 7.f) * Plant;
            Stance.Pitch = -FMath::Clamp(LocalVelocity.X / ClassSpeed[ClassIndex], -.5f, 1.f) * (ClassIndex == 1 ? 5.f : 3.f);
            const bool Aiming = ClassIndex == 2 && (DrawingBow || ImpactPending || ReleaseAge < .09f);
            if (DashTime > 0)
            {
                const float Root = FMath::Sin(PI * FMath::Max(DashTime, 0.f) / .19f);
                Stance.Yaw = DodgeAim.Rotation().Yaw;
                Stance.Pitch = -Root * (ClassIndex == 0 ? 13.f : ClassIndex == 1 ? 22.f : 16.f);
                Stance.Roll = Root * (ClassIndex == 1 ? -14.f : 5.f);
            }
            else if (ClassIndex != 2 && AttackWait > 0)
            {
                const float Wind = ImpactPending ? FMath::SmoothStep(0.f, 1.f, 1.f - AttackPhase / FMath::Max(.001f, DrawTime)) : 0.f;
                const float Recover = ImpactPending ? 0.f : FMath::Min(1.f, AttackWait * 6.f);
                Stance.Pitch += ClassIndex == 3 ? 5.f * Wind - 3.f * Recover : 4.f * Wind - 7.f * Recover;
                Stance.Roll += (Combo % 2 ? -1.f : 1.f) * (Wind - Recover) * (ClassIndex == 1 ? 7.f : 3.f);
            }
            if (Aiming) Stance.Pitch = Stance.Roll = 0;
            Hero.Actor->SetActorRotation(Aiming ? Stance : FMath::RInterpTo(Hero.Actor->GetActorRotation(), Stance, Delta, 20));
        }
        if (GearActor && Hero.Actor)
            GearActor->SetActorLocationAndRotation(HeroPosition, Hero.Actor->GetActorRotation());
    };
    auto Open = [&](int32 Next)
    {
        Shot = Next;
        T = 0;
        Fired = 0;
        Dashed = false;
        NextSwing = .45f;
        Lock = -1;
        Planted = false;
        UsedHeavy = false;
        UsedFury = false;
    };

    auto Pair = [&]()
    {
        const FVector Right = RightOf(RunDir);
        auto StandNear = [&](FVector Spot)
        {
            if (CanStand(Spot, 46)) return Spot;
            for (int32 I = 0; I < 8; ++I)
            {
                const FVector Try = Spot + FVector::ForwardVector.RotateAngleAxis(I * 45.f, FVector::UpVector) * 90.f;
                if (CanStand(Try, 46)) return Try;
            }
            return HeroPosition;
        };
        FVector Spot = StandNear(HeroPosition + RunDir * 360.f);
        AddEnemy(0, StandNear(Spot + Right * 110.f));
        AddEnemy(ClassIndex == 3 ? 1 : 2, StandNear(Spot - Right * 80.f + RunDir * 70.f));
        for (FDenFoe& Foe : Foes) if (Foe.Health > 0) Foe.Alert = true;
    };
    auto NearLive = [&](float Radius)
    {
        int32 Count = 0;
        for (const FDenFoe& Foe : Foes)
            if (Foe.Health > 0 && Foe.Type != 4 && FVector::Dist2D(Foe.Position, HeroPosition) < Radius) ++Count;
        return Count;
    };
    auto Steer = [&](FVector Goal)
    {
        const FVector Want = (Goal - HeroPosition).GetSafeNormal2D();
        FVector Best = RunDir;
        float BestScore = -1.e9f;
        for (int32 I = 0; I < 16; ++I)
        {
            const FVector Dir = FVector::ForwardVector.RotateAngleAxis(I * 22.5f, FVector::UpVector);
            if (!CanStand(HeroPosition + Dir * 130.f, 46)) continue;
            const float Score = FVector::DotProduct(Dir, Want) + .4f * FVector::DotProduct(Dir, Facing);
            if (Score > BestScore) { BestScore = Score; Best = Dir; }
        }
        RunDir = Best;
        return Best;
    };
    auto ClearWish = [&](FVector Wish)
    {
        FVector Heading = Wish.SizeSquared2D() > .05f ? Wish.GetSafeNormal2D() : Facing.GetSafeNormal2D();
        if (Heading.IsNearlyZero()) Heading = RunDir;
        FVector Around = Heading;
        float Block = 0.f;
        FVector Shove = FVector::ZeroVector;
        for (const FDenFoe& Foe : Foes)
        {
            if (!Foe.Body.Actor || Foe.Body.Actor->IsHidden() || Foe.Health <= 0) continue;
            const FVector To = Foe.Position - HeroPosition;
            const float D = To.Size2D();
            const float Body = Foe.Type == 4 ? 460.f : Foe.Type == 3 ? 340.f : Foe.Type == 2 ? 240.f : 170.f;
            if (D < 1.f || D > Body) continue;
            const FVector Dir = To / D;
            const float Ahead = FVector::DotProduct(Heading, Dir);
            if (D < Body * .4f) Shove -= Dir * ((Body * .4f - D) / (Body * .4f));
            if (Ahead < .08f) continue;
            const float Urgency = FMath::Clamp((Body - D) / (Body * .7f), 0.f, 1.f) * FMath::Clamp(Ahead, 0.f, 1.f);
            FVector Side = RightOf(Dir);
            float Left = 0.f, Right = 0.f;
            for (float Probe = 90.f; Probe <= 320.f; Probe += 70.f)
            {
                if (CanStand(HeroPosition + Side * Probe, 46)) Left = Probe;
                if (CanStand(HeroPosition - Side * Probe, 46)) Right = Probe;
            }
            if (Right > Left + 20.f) Side *= -1.f;
            Around = (Around * (1.f - Urgency) + Side * (Urgency + .2f)).GetSafeNormal2D();
            Block = FMath::Max(Block, Urgency);
        }
        FVector Next = Block > .12f ? Around * FMath::Max(Wish.Size2D(), .82f) : Wish;
        Next += Shove * 1.8f;
        static float Still = 0.f;
        if (Next.SizeSquared2D() < .04f && Shot != 0)
        {
            Still += Delta;
            if (Still > .5f)
            {
                FVector Side = RightOf(Facing.IsNearlyZero() ? RunDir : Facing);
                if (!CanStand(HeroPosition + Side * 110.f, 46)) Side *= -1.f;
                if (CanStand(HeroPosition + Side * 90.f, 46)) Next = Side * .62f;
            }
        }
        else Still = 0.f;
        if (Next.SizeSquared2D() > .02f)
        {
            const FVector Dir = Next.GetSafeNormal2D();
            if (!CanStand(HeroPosition + Dir * 120.f, 46))
            {
                FVector Best = Dir;
                float BestScore = -2.f;
                for (int32 I = 0; I < 12; ++I)
                {
                    const FVector Try = Dir.RotateAngleAxis(I * 30.f - 165.f, FVector::UpVector);
                    if (!CanStand(HeroPosition + Try * 140.f, 46)) continue;
                    const float Score = FVector::DotProduct(Try, Dir);
                    if (Score > BestScore) { BestScore = Score; Best = Try; }
                }
                if (BestScore > -1.5f) Next = Best * FMath::Max(Next.Size2D(), .45f);
                else Next = FVector::ZeroVector;
            }
        }
        return Next.GetClampedToMaxSize(1.f);
    };
    auto Mark = [&]()
    {
        if (Lock < 0 || Lock >= Foes.Num() || Foes[Lock].Health <= 0 || Foes[Lock].Type == 4)
        {
            Lock = -1;
            float BestD = 1.e9f;
            for (int32 I = 0; I < Foes.Num(); ++I)
            {
                if (Foes[I].Health <= 0 || Foes[I].Type == 4) continue;
                const float D = FVector::Dist2D(Foes[I].Position, HeroPosition);
                if (D < BestD) { BestD = D; Lock = I; }
            }
        }
        return Lock >= 0 ? Foes[Lock].Position : HeroPosition + Facing * 220.f;
    };
    auto FightNow = [&]()
    {
        const FVector Target = Mark();
        const float Dist = FVector::Dist2D(Target, HeroPosition);
        const FVector Aim = Dist > 8.f ? (Target - HeroPosition).GetSafeNormal2D() : Facing;
        const bool Boss = Lock >= 0 && Lock < Foes.Num() && Foes[Lock].Type == 3;
        const bool Caster = ClassIndex >= 2;
        const float Hold = ClassIndex == 3 ? 560.f : ClassIndex == 2 ? 520.f : Boss ? 280.f : ClassIndex == 1 ? 168.f : 196.f;
        if (Dist < Hold) Planted = true;
        if (Dist > Hold + 110.f) Planted = false;
        FVector Wish = FVector::ZeroVector;
        if (Caster)
        {
            const float Far = ClassIndex == 3 ? 760.f : 680.f;
            const float Near = ClassIndex == 3 ? 500.f : 360.f;
            if (Dist > Far) Wish = Aim * .85f;
            else if (Dist < Near) Wish = -Aim * .72f;
            else
            {
                FVector Side = RightOf(Aim.IsNearlyZero() ? Facing : Aim);
                if (FMath::Sin(T * 1.35f) < 0.f) Side *= -1.f;
                if (!CanStand(HeroPosition + Side * 120.f, 46)) Side *= -1.f;
                Wish = Side * .5f;
            }
        }
        else if (!Planted) Wish = Aim;
        else if (!ImpactPending)
        {
            FVector Side = RightOf(Aim.IsNearlyZero() ? Facing : Aim);
            if (FMath::Sin(T * 1.6f) < 0.f) Side *= -1.f;
            if (!CanStand(HeroPosition + Side * 110.f, 46)) Side *= -1.f;
            Wish = Side * .42f;
        }
        bool Threat = false;
        for (const FDenFoe& Foe : Foes)
            if (Foe.Health > 0 && Foe.Phase > .05f && FVector::Dist2D(Foe.Position, HeroPosition) < 280.f) Threat = true;
        if (!Dashed && Threat && T > .55f)
        {
            FVector Side = RightOf(Aim.IsNearlyZero() ? Facing : Aim);
            auto OpenDash = [&](FVector Side)
            {
                const FVector Land = HeroPosition + Side * 180.f;
                if (!CanStand(Land, 46)) return false;
                for (const FDenFoe& Foe : Foes)
                    if (Foe.Health > 0 && FVector::Dist2D(Foe.Position, Land) < (Foe.Type >= 3 ? 160.f : 100.f)) return false;
                return true;
            };
            if (!OpenDash(Side)) Side *= -1.f;
            if (OpenDash(Side)) { Dodge(Side); Dashed = true; }
        }
        const float Face = FVector::DotProduct(Facing, Aim);
        if (ClassIndex == 2)
        {
            if (!UsedFury && Fury >= 100.f && Dist < 820.f && Face > .62f)
            {
                Swing(3);
                UsedFury = true;
            }
            else if (!UsedHeavy && T > 2.4f && Dist < 740.f && Face > .62f)
            {
                DrawingBow = false;
                Swing(2);
                UsedHeavy = true;
            }
            else if (AttackWait <= 0 && !ImpactPending && Dist < 760.f && Face > .68f)
            {
                DrawingBow = true;
                BowAim = Aim;
                BowDraw = FMath::Min(.72f, BowDraw + Delta);
                if (BowDraw >= .7f) Swing(1);
            }
        }
        else if (ClassIndex == 3)
        {
            if (Dist < 880.f && Face > .58f && T >= NextSwing)
            {
                int32 Kind = 1;
                if (!UsedFury && Fury >= 100.f) { Kind = 3; UsedFury = true; }
                else if (!UsedHeavy && T > 2.f) { Kind = 2; UsedHeavy = true; }
                Swing(Kind);
                NextSwing = T + .22f;
            }
        }
        else if (Dist < (Boss ? 310.f : ClassIndex == 1 ? 210.f : 250.f) && Face > .7f && T >= NextSwing)
        {
            int32 Kind = 1;
            if (!UsedFury && Fury >= 100.f) { Kind = 3; UsedFury = true; }
            else if (!UsedHeavy && T > 2.1f) { Kind = 2; UsedHeavy = true; }
            else if (ClassIndex == 1 && Dist < 155.f && T > 1.1f) Kind = 2;
            Swing(Kind);
            NextSwing = T + .18f;
        }
        MoveHero(ClearWish(Wish), Dist < 1100.f ? Aim : FVector::ZeroVector);
    };
#include "DenTrailer.inl"

    if (Shot < 0)
    {
        ClassIndex = 0;
        Relics = 0;
        QuietCamera = true;
        if (View)
        {
            View->GetCameraComponent()->SetFieldOfView(47);
            View->GetCameraComponent()->PostProcessSettings.MotionBlurAmount = .075f;
        }
        LoadStage(0, false, true);
        Cut(FVector(0, 1860, 1420), FVector(0, 80, 40));
        Open(0);
        UE_LOG(LogTemp, Display, TEXT("REEL LIVE"));
    }

    T += Delta;
    Invulnerable = FMath::Max(Invulnerable, .2f);

    auto PlantHero = [&](FVector At, FVector Look)
    {
        HeroPosition = At;
        Facing = Look.GetSafeNormal2D();
        if (Facing.IsNearlyZero()) Facing = FVector(0, -1, 0);
        RunDir = Facing;
        Hero.MoveVelocity = FVector::ZeroVector;
        if (Hero.Actor) Hero.Actor->SetActorLocationAndRotation(HeroPosition, Facing.Rotation());
        if (GearActor) GearActor->SetActorLocationAndRotation(HeroPosition, Facing.Rotation());
        UpdateCamera(0, true);
    };
    auto StandOff = [&](FVector From, float Dist)
    {
        for (int32 I = 0; I < 8; ++I)
        {
            const FVector Dir = FVector::ForwardVector.RotateAngleAxis(I * 45.f, FVector::UpVector);
            if (CanStand(From + Dir * Dist, 46)) return Dir;
        }
        return FVector(0, -1, 0);
    };
    auto Arrive = [&](int32 To)
    {
        if (To == 1)
        {
            ClassIndex = 0;
            LoadStage(0, false, false);
            PlantHero(HeroPosition, Longest(HeroPosition));
        }
        else if (To == 2)
        {
            ClassIndex = 1;
            LoadStage(1, false, false);
            PlantHero(HeroPosition, Longest(HeroPosition));
            if (NearLive(1200) < 2) Pair();
        }
        else if (To == 3 || To == 5)
        {
            if (To == 5)
            {
                ClassIndex = 3;
                LoadStage(2, false, false);
            }
            GateOpen = true;
            Fury = 100.f;
            for (int32 I = 0; I < Foes.Num(); ++I) if (Foes[I].Type == 3 && Foes[I].Health > 0)
            {
                Foes[I].Alert = true;
                const float Gap = To == 5 ? 680.f : 420.f;
                const FVector Dir = StandOff(Foes[I].Position, Gap);
                PlantHero(Foes[I].Position + Dir * Gap, -Dir);
                Open(To);
                Lock = I;
                UE_LOG(LogTemp, Display, TEXT("REEL SHOT %d"), Shot);
                return;
            }
        }
        else if (To == 4)
        {
            ClassIndex = 2;
            LoadStage(2, false, false);
            PlantHero(HeroPosition, Longest(HeroPosition));
            if (NearLive(1200) < 2) Pair();
        }
        else if (To == 6)
        {
            ClassIndex = 3;
            LoadStage(0, false, false);
            if (Nests.Num() > 0)
            {
                const FVector Dir = StandOff(Nests[0].Center, 500.f);
                PlantHero(Nests[0].Center + Dir * 500.f, -Dir);
            }
        }
        else if (To == 7)
        {
            for (FDenFoe& Foe : Foes) if (Foe.Type == 4 && Foe.Health > 0)
            {
                Foe.Alert = true;
                const FVector Ahead = Foe.Aim.IsNearlyZero() ? FVector(1, 0, 0) : Foe.Aim.GetSafeNormal2D();
                const FVector Side = RightOf(Ahead);
                FVector At = Foe.Position + Side * 300.f - Ahead * 40.f;
                if (!CanStand(At, 46)) At = Foe.Position + StandOff(Foe.Position, 360.f) * 360.f;
                PlantHero(At, -Side);
                break;
            }
        }
        Open(To);
        UE_LOG(LogTemp, Display, TEXT("REEL SHOT %d"), Shot);
    };
    auto BeginFade = [&](int32 To)
    {
        if (Veil != 0) return;
        Pending = To;
        Veil = 1;
    };
    const bool NestFallen = [&]()
    {
        if (Nests.Num() == 0) return false;
        for (const FDenNest& Nest : Nests) if (Nest.Health > 0) return false;
        return true;
    }();

    if (Veil == 0)
    {
        if (Shot == 0 && T >= 5.4f) BeginFade(1);
        else if (Shot == 1 && T >= 5.6f && (UsedFury || T >= 8.8f)) BeginFade(2);
        else if (Shot == 2 && T >= 5.2f && (UsedHeavy || T >= 8.2f)) BeginFade(3);
        else if (Shot == 3 && T >= 6.6f) BeginFade(4);
        else if (Shot == 4 && T >= 5.f && (UsedHeavy || T >= 7.8f)) BeginFade(5);
        else if (Shot == 5 && T >= 6.8f) BeginFade(6);
        else if (Shot == 6 && T >= 2.4f && (NestFallen || T >= 8.f)) BeginFade(7);
        else if (Shot == 7 && T >= 5.2f) BeginFade(8);
    }
    else if (Veil == 1)
    {
        Shade = FMath::Min(1.f, Shade + Delta / .62f);
        if (Shade >= 1.f)
        {
            if (Pending >= 8)
            {
                UE_LOG(LogTemp, Display, TEXT("REEL END"));
                FPlatformMisc::RequestExit(false);
            }
            else
            {
                const int32 To = Pending;
                Pending = -1;
                Arrive(To);
                Veil = 2;
            }
        }
    }
    else
    {
        Shade = FMath::Max(0.f, Shade - Delta / .78f);
        if (Shade <= 0.f) Veil = 0;
    }

    if (Shot == 0)
    {
        const FVector Home(40, 280, 0);
        const FVector To = Home - HeroPosition;
        MoveHero(To.Size2D() > 36.f ? To.GetSafeNormal2D() * .32f : FVector::ZeroVector);
    }
    else if (Shot == 1 || Shot == 2 || Shot == 4)
    {
        if (Shot == 1 && UsedHeavy && T > 3.6f) Fury = FMath::Max(Fury, 100.f);
        if (NearLive(T < 1.35f ? 260.f : 560.f) > 0) FightNow();
        else
        {
            if (!CanStand(HeroPosition + RunDir * 200.f, 46)) Steer(HeroPosition + RunDir * 480.f);
            MoveHero(ClearWish(RunDir));
        }
    }
    else if (Shot == 3 || Shot == 5)
        FightNow();
    else if (Shot == 6)
    {
        FDenNest* Nest = nullptr;
        float Best = 1.e9f;
        for (FDenNest& Candidate : Nests) if (Candidate.Health > 0)
        {
            const float D = FVector::Dist2D(Candidate.Center, HeroPosition);
            if (D < Best) { Best = D; Nest = &Candidate; }
        }
        if (!Nest) MoveHero(FVector::ZeroVector);
        else
        {
            const FVector Aim = (Nest->Center - HeroPosition).GetSafeNormal2D();
            FVector Wish = FVector::ZeroVector;
            if (Best > 520.f) Wish = Steer(Nest->Center);
            else if (Best < 380.f) Wish = -Aim * .6f;
            else
            {
                FVector Side = RightOf(Aim);
                if (FMath::Sin(T * 1.25f) < 0.f) Side *= -1.f;
                if (!CanStand(HeroPosition + Side * 120.f, 46)) Side *= -1.f;
                Wish = Side * .45f;
            }
            if (Best < 720.f && FVector::DotProduct(Facing, Aim) > .6f && T >= NextSwing)
            {
                Swing(!UsedHeavy && T > 1.6f ? 2 : 1);
                if (T > 1.6f) UsedHeavy = true;
                NextSwing = T + .22f;
            }
            MoveHero(ClearWish(Wish), Aim);
        }
    }
    else if (Shot == 7)
    {
        FDenFoe* Jaw = nullptr;
        for (FDenFoe& Foe : Foes) if (Foe.Type == 4 && Foe.Health > 0) Jaw = &Foe;
        if (!Jaw) MoveHero(FVector::ZeroVector);
        else
        {
            const FVector Aim = (Jaw->Position - HeroPosition).GetSafeNormal2D();
            const float Dist = FVector::Dist2D(Jaw->Position, HeroPosition);
            if (!Dashed && Jaw->Phase > .05f && Dist < 480.f)
            {
                FVector Side = RightOf(Aim.IsNearlyZero() ? Facing : Aim);
                if (!CanStand(HeroPosition + Side * 160.f, 46)) Side *= -1.f;
                if (CanStand(HeroPosition + Side * 120.f, 46)) { Dodge(Side); Dashed = true; }
            }
            FVector Wish = FVector::ZeroVector;
            if (Dist > 640.f) Wish = Aim * .75f;
            else if (Dist < 260.f) Wish = -Aim * .45f;
            else Wish = RightOf(Aim) * .4f;
            MoveHero(ClearWish(Wish), Aim);
        }
    }

    UpdateArmPose(Delta);
    if (!InHall)
    {
        Fight(Delta);
        UpdateTraps(Delta);
        UpdateNests(Delta);
        UpdateEnemies(Delta);
        UpdateBolts(Delta);
        Rehearse(Delta);
    }
    UpdateEffects(Delta);
    if (Ambient) Ambient->SetVolumeMultiplier(0.f);
    UpdateCamera(Delta);
    if (View)
    {
        const float Iris = FMath::SmoothStep(0.f, .7f, Shade);
        const float Black = FMath::SmoothStep(.22f, 1.f, Shade);
        auto& Grade = View->GetCameraComponent()->PostProcessSettings;
        Grade.bOverride_ColorGain = true;
        const float Gain = FMath::Lerp(1.04f, 0.f, Black);
        Grade.ColorGain = FVector4(Gain, Gain * .96f, Gain, 1.f);
        Grade.bOverride_VignetteIntensity = true;
        Grade.VignetteIntensity = FMath::Lerp(.4f, 1.4f, Iris);
        Grade.bOverride_BloomIntensity = true;
        Grade.BloomIntensity = FMath::Lerp(.46f, 0.f, Black);
    }
}

void AGoblinDenMode::UpdateCamera(float Delta, bool Snap)
{
    if(InHall)
    {
        const FVector Eye(0,1700,1440);
        View->SetActorLocationAndRotation(Eye,(FVector(0,0,94)-Eye).Rotation());
        return;
    }
    FVector Focus = HeroPosition;
    if (Screen == 0) Focus += FVector(-106,-68,19);
    else
    {
        // Aim can reverse instantly during a swing. Anticipate travel only.
        if(IsExpedition())
        {
            const FVector Lead=QuietCamera ? FVector::ZeroVector : Hero.MoveVelocity.GetClampedToMaxSize2D(620)*.115;
            CameraLead=Snap?FVector::ZeroVector:FMath::Lerp(CameraLead,Lead,1.f-FMath::Exp(-6.f*Delta));
            Focus+=CameraLead;
        }
        else Focus+=Facing*68;
        for (const FDenFoe& Foe : Foes)
        {
            if (Foe.Type != 3 || Foe.Health <= 0 || (IsExpedition() && (!GateOpen || QuietCamera))) continue;
            const float Near = 1.f-FMath::SmoothStep(390.f,1040.f,Distance(HeroPosition,Foe.Position));
            const FVector Midpoint = (HeroPosition+Foe.Position)*.5f + FVector(0,0,Level==0 ? 20 : 77);
            Focus = FMath::Lerp(Focus,Midpoint,Near*(IsExpedition()?.46f:.82f));
            break;
        }
    }
    if(Snap)
    {
        CameraFocus=Focus;
        FollowVelocity=FVector::ZeroVector;
    }
    else
    {
        // Exact critically damped step. Keep velocity through reversals and
        // bound the step after a long stall so a hitch cannot snap to target.
        const float Dt=FMath::Clamp(Delta,0.f,.09f);
        constexpr float Omega=16.f;
        const FVector Error=CameraFocus-Focus;
        const FVector Term=FollowVelocity+Error*Omega;
        const float Decay=FMath::Exp(-Omega*Dt);
        CameraFocus=Focus+(Error+Term*Dt)*Decay;
        FollowVelocity=(FollowVelocity-Term*(Omega*Dt))*Decay;
    }
    float Target=1;
    if(IsExpedition())
    {
        float Pressure=0;
        if(!QuietCamera)
            for(const auto& E:Foes) if(E.Health>0)
                Pressure+=1.f-FMath::SmoothStep(800.f,1650.f,Distance(E.Position,HeroPosition));
        const float Pullback=.16f*FMath::SmoothStep(3.f,16.f,Pressure);
        EncounterZoom=Snap?Pullback:FMath::Lerp(EncounterZoom,Pullback,1.f-FMath::Exp(-Delta*1.45f));
        Target=FMath::Clamp(1.f+ZoomBias+EncounterZoom,.79f,1.46f);
    }
    CameraScale=Snap?Target:FMath::Lerp(CameraScale,Target,1.f-FMath::Exp(-Delta*4.f));
    const float ImpactFOV = QuietCamera ? 0.f : FMath::Min(2.4f,Shake*.12f);
    View->GetCameraComponent()->SetFieldOfView((Crypt&&Screen!=0?40.f:IsExpedition()?55.f:47.f)+ImpactFOV);
    FVector At = CameraFocus + (Screen == 0 ? FVector(201,524,291) :
        Crypt?CryptCameraOffset()*CameraScale:IsExpedition()?FVector(0,1200,1500)*CameraScale:FVector(0,922,1060));
    const float Kick=QuietCamera ? 0.f : FMath::Square(FMath::Max(0.f,Shake-8.f))*.018f;
    At+=FVector(Kick*(FMath::Sin(Clock*27)*.73+FMath::Cos(Clock*34)*.27),0,Kick*FMath::Cos(Clock*25)*.52);
    View->SetActorLocationAndRotation(At, (CameraFocus + FVector(0,0,62) - At).Rotation());
}

void AGoblinDenMode::ReadControls(float Delta)
{
    APlayerController* PC = GetWorld()->GetFirstPlayerController();
    if (!PC) return;
    const auto Press = [&](FKey A, FKey B) {
#if !UE_BUILD_SHIPPING
        if(Regression && TestPress==A) return true;
#endif
        return PC->WasInputKeyJustPressed(A) || (A!=B && PC->WasInputKeyJustPressed(B));
    };
    const auto Down = [&](FKey A, FKey B) { return PC->IsInputKeyDown(A) || PC->IsInputKeyDown(B); };
    if(PC->WasInputKeyJustPressed(EKeys::F8))
    {
        QuietCamera=!QuietCamera;
        SendNotice(QuietCamera ? TEXT("Reduced camera motion") : TEXT("Standard camera motion"),1.5f);
    }
    if(Press(EKeys::F9,EKeys::F9))
    {
        ShowPops=!ShowPops;
        if(!ShowPops) Pops.Reset();
        SendNotice(ShowPops ? TEXT("Damage numbers on") : TEXT("Damage numbers off"),1.5f);
    }
    if(Press(EKeys::F10,EKeys::F10))
    {
        ReducedFlash=!ReducedFlash;
        SendNotice(ReducedFlash ? TEXT("Reduced screen flash on") : TEXT("Reduced screen flash off"),1.5f);
    }
    const bool Confirm = Press(EKeys::Enter,EKeys::Gamepad_FaceButton_Bottom);
    const bool Cancel = Press(EKeys::Escape,EKeys::Gamepad_Special_Right);
    const bool Atlas = Press(EKeys::Tab,EKeys::Gamepad_Special_Left);

    if (Screen == 0)
    {
        const int32 Previous = ClassIndex;
        bool StartClick = false, ResumeClick = false;
        float MouseX, MouseY;
        if (PC->WasInputKeyJustPressed(EKeys::LeftMouseButton) && PC->GetMousePosition(MouseX,MouseY))
        {
            int32 Width, Height;
            PC->GetViewportSize(Width,Height);
            const float Scale = FMath::Min(Width/1440.f,Height/810.f);
            if (Scale>0)
            {
                const float X = MouseX/Scale-FMath::Clamp(Width/Scale*.056f,52.f,122.f);
                const float Y = MouseY/Scale-(Height/Scale-810.f)*.5f;
                if (X>=0 && X<440)
                {
                    if (Y>=268 && Y<=356) ClassIndex = FMath::FloorToInt(X/110);
                    StartClick = Y>=542 && Y<=601;
                    ResumeClick = Y>=615 && Y<=665;
                }
            }
        }
        if (Press(EKeys::A,EKeys::Gamepad_DPad_Left) || PC->WasInputKeyJustPressed(EKeys::Left)) ClassIndex = (ClassIndex+3)%4;
        if (Press(EKeys::D,EKeys::Gamepad_DPad_Right) || PC->WasInputKeyJustPressed(EKeys::Right)) ClassIndex = (ClassIndex+1)%4;
        if (Previous != ClassIndex)
        {
            if (Hero.Actor) Hero.Actor->Destroy();
            if (GearActor) GearActor->Destroy();
            MakeHero();
            Sound(TEXT("coin"), HeroPosition, .5f);
        }
        const bool NewRequest=ResumeClick || Press(EKeys::N,EKeys::Gamepad_FaceButton_Top);
        const bool Replace=ConfirmNew && (StartClick || Press(EKeys::Y,EKeys::Gamepad_RightShoulder));
        if(ConfirmNew && !Replace)
        {
            if(Cancel || ResumeClick || Press(EKeys::BackSpace,EKeys::Gamepad_FaceButton_Right)) ConfirmNew=false;
            return;
        }
        if(FoundSave && !Replace && NewRequest) { ConfirmNew=true; return; }
        if (Replace || (!FoundSave && (Confirm || StartClick)))
        {
            ConfirmNew=false;
            Relics = 0;
            RunSlain = 0; RunScore = 0; Streak = 0; TopStreak = 0; RunTime = 0;
            Checkpoints.Init(0,3); Lit=0; LoadStage(0,false,true);
            Save();
        }
        else if (FoundSave && (StartClick || Confirm || Press(EKeys::C,EKeys::Gamepad_FaceButton_Left)))
        {
            ClassIndex = FMath::Clamp(Saved->Champion,0,3);
            Relics = Saved->Relics;
            RunScore = Saved->RunScore;
            RunSlain = Saved->RunSlain;
            TopStreak = Saved->TopStreak;
            RunTime = Saved->RunTime;
            Checkpoints.Init(0,3);
            for(int I=0;I<3 && I<Saved->Checkpoints.Num();++I)
                Checkpoints[I]=FMath::Clamp(Saved->Checkpoints[I],0,4);
            Lit=FMath::Clamp(Saved->Stage,0,2);
            LoadStage(Lit,false,true);
        }
        return;
    }
    if (Screen == 4 || Screen == 5)
    {
        if (Confirm)
        {
            if (Screen == 4) LoadStage(Level,false);
            else LoadStage(0,true);
        }
        else if (Cancel) { if (Screen == 4) Save(); LoadStage(0,true); }
        return;
    }
    if (Screen == 2 || Screen == 3)
    {
        if (Cancel || (Screen == 3 && Atlas) || Confirm || (Screen == 3 && Press(EKeys::BackSpace,EKeys::Gamepad_FaceButton_Right))) Screen = 1;
        else if (Screen == 2 && Atlas) Screen = 3;
        else if (Screen == 2 && Press(EKeys::M,EKeys::Gamepad_FaceButton_Top)) { Save(); LoadStage(0,true); }
        return;
    }
    if (Cancel || Atlas) { Screen = Atlas ? 3 : 2; return; }

    FVector Move(
        static_cast<int32>(Down(EKeys::D,EKeys::Right))-static_cast<int32>(Down(EKeys::A,EKeys::Left)),
        static_cast<int32>(Down(EKeys::S,EKeys::Down))-static_cast<int32>(Down(EKeys::W,EKeys::Up)),0);
    FVector Analog(PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftX), -PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftY),0);
    if (Analog.SizeSquared() > .06f) Move += Analog;
    Move = Move.GetClampedToMaxSize(1);
    FVector Aim(PC->GetInputAnalogKeyState(EKeys::Gamepad_RightX), -PC->GetInputAnalogKeyState(EKeys::Gamepad_RightY),0);
    if(Crypt) { Move=Move.RotateAngleAxis(CryptYaw,FVector::UpVector); Aim=Aim.RotateAngleAxis(CryptYaw,FVector::UpVector); }
    FVector MouseOrigin, MouseDirection;
    const bool Mouse = PC->IsInputKeyDown(EKeys::LeftMouseButton);
    if (Mouse && PC->DeprojectMousePositionToWorld(MouseOrigin, MouseDirection) && FMath::Abs(MouseDirection.Z) > KINDA_SMALL_NUMBER)
    {
        const FVector Target = MouseOrigin + MouseDirection * ((6 - MouseOrigin.Z) / MouseDirection.Z);
        Aim = Direction(HeroPosition,Target);
    }
    if (DashTime <= 0 && !ImpactPending)
    {
        if (Aim.SizeSquared() > .08f) Facing = Aim.GetSafeNormal2D();
        else if (Move.SizeSquared() > .05f) Facing = Move.GetSafeNormal2D();
    }

    if (Press(EKeys::SpaceBar,EKeys::Gamepad_FaceButton_Right) && Dash <= 0)
    {
        CounterStrike=false;
        DashTime = .19f;
        Dash = (ClassIndex == 1 ? .58f : .84f) * ((Relics & (1<<3)) ? .77f : 1.f);
        Invulnerable = .25f;
        DodgeRewarded = false;
        DodgeAim = Move.SizeSquared() > .05f ? Move.GetSafeNormal2D() : Facing;
        Facing = DodgeAim;
        ImpactPending = DrawingBow = false;
        AttackPhase = AttackWait = BowDraw = ComboGrace = 0;
        Burst(HeroPosition+FVector(0,0,16), TEXT("Dust"), 7, 210);
        Sound(TEXT("dodge"), HeroPosition,.72f);
    }

    if(IsExpedition())
    {
        if(PC->WasInputKeyJustPressed(EKeys::MouseScrollUp)) ZoomBias=FMath::Max(-.21f,ZoomBias-.07f);
        if(PC->WasInputKeyJustPressed(EKeys::MouseScrollDown)) ZoomBias=FMath::Min(.24f,ZoomBias+.07f);
    }
    if (InHall && Press(EKeys::R,EKeys::Gamepad_FaceButton_Bottom)) { UsePortal(); return; }
    if (!InHall && Press(EKeys::E,EKeys::Gamepad_LeftShoulder) && Tonics > 0 && Health < MaxHealth-2)
    {
        Tonics--;
        const float BeforeTonic = Health;
        Health = FMath::Min(MaxHealth, Health+MaxHealth*.48f);
        Pop(HeroPosition+FVector(0,0,172), FString::Printf(TEXT("+%d"),FMath::RoundToInt(Health-BeforeTonic)), FLinearColor(.30f,.82f,.55f), 1.1f);
        Burst(HeroPosition+FVector(0,0,53), TEXT("Jade"), 13, 190);
        Sound(TEXT("potion"), HeroPosition);
    }
    if (Press(EKeys::R,EKeys::Gamepad_FaceButton_Bottom)) Interact();
    if (Screen != 1) return;

    const bool BasicHeld = Mouse || Down(EKeys::J,EKeys::Gamepad_FaceButton_Left)
        || PC->GetInputAnalogKeyState(EKeys::Gamepad_RightTriggerAxis) > .4f;
    int32 Requested = 0;
    if (Press(EKeys::Q,EKeys::Gamepad_FaceButton_Top) && Fury>=100 && FuryAge<0) Requested = 3;
    else if (Press(EKeys::F,EKeys::Gamepad_RightShoulder) && Skill<=0) Requested = 2;
    else if (ClassIndex != 2 && (PC->WasInputKeyJustPressed(EKeys::LeftMouseButton) ||
        Press(EKeys::J,EKeys::Gamepad_FaceButton_Left))) Requested = 1;
    if (InHall) Requested=0;
    if (Requested > 0 && Requested >= QueuedStrike)
    {
        QueuedStrike = Requested;
        AttackBuffer = .24f;
    }

    if (DashTime > 0)
    {
        const float Before=DashTime/.19f;
        DashTime=FMath::Max(0.f,DashTime-Delta);
        const float After=DashTime/.19f;
        const float Length[]={268,316,291,278};
        Hero.MoveVelocity = FVector::ZeroVector;
        HeroPosition = SweepStep(HeroPosition,DodgeAim*(Length[ClassIndex]*(Before*Before-After*After)),46);
        SetMotion(Hero, 1, .91f+.86f*Before);
    }
    else
    {
        float Weight = ImpactPending ? (ClassIndex == 1 ? .76f : .62f) : AttackWait > 0 ? .81f : 1.f;
        if (DrawingBow) Weight = .54f;
        if (Relics & (1<<4)) Weight *= 1.10f;
        const FVector OldPosition = HeroPosition;
        const FVector Desired = Move * (Weight * ClassSpeed[ClassIndex] * (SlowTime>0 ? .38f : 1.f));
        const bool Turning = FVector::DotProduct(Hero.MoveVelocity, Desired) < 0.f;
        const float Drive[]={4300,8250,6200,4650};
        const float Acceleration = Drive[ClassIndex]*(Desired.IsNearlyZero() ? 1.53f : Turning ? 1.77f : 1.f);
        Hero.MoveVelocity = FMath::VInterpConstantTo(Hero.MoveVelocity, Desired, Delta, Acceleration);
        HeroPosition = Slide(HeroPosition, Hero.MoveVelocity * Delta, 46);
        const FVector Travel = HeroPosition - OldPosition;
        if (!InHall && ClassIndex == 2 && AttackWait <= 0 && !ImpactPending && QueuedStrike < 2)
        {
            if (BasicHeld || PC->WasInputKeyJustPressed(EKeys::LeftMouseButton) ||
                Press(EKeys::J,EKeys::Gamepad_FaceButton_Left))
            {
                if (!DrawingBow) BowDraw = 0;
                DrawingBow = true;
                BowDraw = FMath::Min(.72f,BowDraw+Delta);
                BowAim = Facing;
            }
            else if (DrawingBow)
            {
                QueuedStrike = 1;
                AttackBuffer = .24f;
            }
        }
        const bool BasicRepeat = !InHall && ClassIndex != 2 && BasicHeld;
        if (AttackWait <= 0 && !ImpactPending && (QueuedStrike > 0 || BasicRepeat))
        {
            Strike = FMath::Max(1,QueuedStrike);
            CounterStrike=CounterTime>0 && Strike==1;
            if(CounterStrike) CounterTime=0;
            QueuedStrike = 0;
            AttackBuffer = 0;
            ShotPower = BowDraw/.72f;
            if (DrawingBow && Strike == 1) Facing = BowAim;
            DrawingBow = false;
            BowDraw = 0;
            Combo = Strike == 1 && ClassIndex < 2 && ComboGrace > 0 ? (Combo+1)%3 : 0;
            // A tap still needs a readable raise. A held shot has already done the work.
            const float Windup = ClassIndex == 2 && Strike == 1 ? FMath::Lerp(.21f,.055f,ArmLift) : Charge[ClassIndex];
            const float Finisher = Combo == 2 ? 1.36f : 1.f;
            AttackPhase = Windup * (Strike == 1 ? Finisher : Strike == 2 ? 1.40f : 1.8f);
            DrawTime = AttackPhase;
            DrawStart = Pull;
            AttackWait = AttackPhase + (Cadence[ClassIndex]-Charge[ClassIndex]) * (Strike == 1 ? Finisher : 1.75f);
            ComboGrace = Strike == 1 && ClassIndex < 2 ? AttackWait+.37f : 0.f;
            StrikeAim = Facing;
            ImpactPending = true;
            if (ClassIndex!=2)
            {
                Hero.Motion = -1;
                SetMotion(Hero, Combo == 2 ? 3 : Strike+1);
            }
            if (ClassIndex < 2) Sound(TEXT("swing"),HeroPosition,Combo == 2 ? .88f : .64f);
            else if (ClassIndex == 3) Sound(TEXT("magic"),HeroPosition,.62f);
        }
        if (AttackWait <= 0 || ClassIndex==2)
        {
            const float Speed = Travel.Size2D() / FMath::Max(Delta, .001f);
            const float WalkLimit = Hero.Motion == 1 ? 205.f : 255.f;
            if (Speed < 18.f) SetMotion(Hero, 0);
            else
            {
                const bool Walk = Speed < WalkLimit;
                const float Pace[] = {.91f, 1.09f, 1.01f, .96f};
                const float NormalSpeed = (Walk ? 127.f : 478.f) * Pace[ClassIndex] * Hero.RigScale;
                const float Forward=FVector::DotProduct(Facing,Travel.GetSafeNormal2D());
                ReverseStride=Forward<(ReverseStride ? .06f : -.13f);
                SetMotion(Hero, Walk ? 5 : 1, (ReverseStride ? -1.f : 1.f)*FMath::Clamp(Speed / NormalSpeed, .20f, 1.70f));
            }
        }
    }

    if (Hero.Actor)
    {
        Hero.Actor->SetActorLocation(HeroPosition);
        FRotator Stance = Facing.Rotation();
        const FVector LocalVelocity = Stance.UnrotateVector(Hero.MoveVelocity);
        const float Plant = FMath::Clamp(Hero.MoveVelocity.Size2D()/ClassSpeed[ClassIndex],0.f,1.f);
        const float Turn = FMath::FindDeltaAngleDegrees(Hero.Actor->GetActorRotation().Yaw,Stance.Yaw);
        Stance.Roll = FMath::Clamp(-Turn*.14f+float(LocalVelocity.Y)*.007f,-7.f,7.f)*Plant;
        Stance.Pitch = -FMath::Clamp(LocalVelocity.X/ClassSpeed[ClassIndex],-.5f,1.f)*(ClassIndex==1 ? 5.f : 3.f);
        const bool Aiming = ClassIndex==2 && (DrawingBow || ImpactPending || ReleaseAge < .09f);
        if(DashTime>0)
        {
            const float Root=FMath::Sin(PI*DashTime/.19f);
            Stance.Yaw=DodgeAim.Rotation().Yaw;
            Stance.Pitch=-Root*(ClassIndex==0 ? 13 : ClassIndex==1 ? 22 : 16);
            Stance.Roll=Root*(ClassIndex==1 ? -14 : 5);
        }
        else if(ClassIndex!=2 && AttackWait>0)
        {
            const float Wind=ImpactPending ? FMath::SmoothStep(0.f,1.f,1.f-AttackPhase/FMath::Max(.001f,DrawTime)) : 0;
            const float Recover=ImpactPending ? 0 : FMath::Min(1.f,AttackWait*6);
            Stance.Pitch+=ClassIndex==3 ? 5*Wind-3*Recover : 4*Wind-7*Recover;
            Stance.Roll+=(Combo%2 ? -1 : 1)*(Wind-Recover)*(ClassIndex==1 ? 7 : 3);
        }
        if (Aiming) Stance.Pitch = Stance.Roll = 0;
        Hero.Actor->SetActorRotation(FMath::Lerp(Hero.Actor->GetActorQuat(),Stance.Quaternion(),1.f-FMath::Exp(-Delta*(Aiming?32.f:19.f))));
    }
    if (GearActor && Hero.Actor)
    {
        GearActor->SetActorLocationAndRotation(HeroPosition, Hero.Actor->GetActorRotation());
        GearActor->SetActorRelativeScale3D(FVector(1));
    }
}

bool AGoblinDenMode::IsWalkable(FIntPoint C) const
{
    if (C.X<0 || C.Y<0 || C.X>=Layout->Width || C.Y>=Layout->Height) return false;
    const int32 Value = Layout->Cells[C.Y*Layout->Width+C.X];
    return Value == 1 || (Value == 2 && GateOpen) || ((Value == 3 || Value == 4) && SecretOpen);
}

bool AGoblinDenMode::CanStand(FVector P, float Radius) const
{
    if(InHall) return FMath::Abs(P.X)<801-Radius && P.Y>-275+Radius && P.Y<453-Radius;
    if(Gauntlet && IsExpedition())
        return GauntletFree(P+FVector(Radius,0,0)) && GauntletFree(P-FVector(Radius,0,0)) &&
               GauntletFree(P+FVector(0,Radius,0)) && GauntletFree(P-FVector(0,Radius,0));
    return IsWalkable(Tile(P+FVector(Radius,0,0))) && IsWalkable(Tile(P-FVector(Radius,0,0))) &&
           IsWalkable(Tile(P+FVector(0,Radius,0))) && IsWalkable(Tile(P-FVector(0,Radius,0)));
}

float AGoblinDenMode::OpenFraction(FVector From,FVector To) const
{
    const int32 Steps = FMath::Max(1,FMath::CeilToInt(Distance(From,To)/28.f));
    for (int32 StepIndex=1; StepIndex<=Steps; ++StepIndex)
    {
        const float T = StepIndex/static_cast<float>(Steps);
        if (!IsWalkable(Tile(FMath::Lerp(From,To,T)))) return (StepIndex-1)/static_cast<float>(Steps);
    }
    return 1.f;
}

FVector AGoblinDenMode::Slide(FVector Origin, FVector Delta, float Radius) const
{
    const FVector X = Origin+FVector(Delta.X,0,0);
    if (CanStand(X,Radius)) Origin = X;
    const FVector Y = Origin+FVector(0,Delta.Y,0);
    return CanStand(Y,Radius) ? Y : Origin;
}

void AGoblinDenMode::RebuildFlow()
{
    const FIntPoint Here = Tile(HeroPosition);
    if (FlowOrigin == Here) return;
    FlowOrigin = Here;
    Flow.Init(-1,Layout->Cells.Num());
    TArray<FIntPoint> Queue{Here};
    Flow[Here.Y*Layout->Width+Here.X] = 0;
    const FIntPoint Neighbors[] = {{1,0},{-1,0},{0,1},{0,-1}};
    for (int32 Index=0; Index<Queue.Num(); Index++)
    {
        const FIntPoint Cell = Queue[Index];
        for (FIntPoint Offset : Neighbors)
        {
            const FIntPoint Next = Cell+Offset;
            if (!IsWalkable(Next) || Flow[Next.Y*Layout->Width+Next.X]>=0) continue;
            Flow[Next.Y*Layout->Width+Next.X] = Flow[Cell.Y*Layout->Width+Cell.X]+1;
            Queue.Add(Next);
        }
    }
    for (int32 Y=-4;Y<=4;Y++)
        for (int32 X=-5;X<=5;X++)
            if (FMath::Abs(X)+FMath::Abs(Y)<=6 && IsWalkable(Here+FIntPoint(X,Y)))
                Explored.Add(Here+FIntPoint(X,Y));
}

FVector AGoblinDenMode::DesiredRoute(FVector From) const
{
    const FIntPoint C = Tile(From);
    const FVector Aim = Direction(From, HeroPosition);
    // Fixed fractional probes used to skip a whole wall on a long chase.
    const float Gap=Distance(From,HeroPosition);
    bool Straight=Gap<1550;
    if(Straight)
    {
        const int Steps=FMath::Max(1,FMath::CeilToInt(Gap/65.f));
        for(int I=1;I<Steps;++I)
            if(!CanStand(FMath::Lerp(From,HeroPosition,float(I)/Steps),44)) { Straight=false; break; }
    }
    if (Straight || Flow.IsEmpty() || !IsWalkable(C)) return Aim;
    int32 Best = Flow[C.Y*Layout->Width+C.X];
    FIntPoint Choice = C;
    const FIntPoint Neighbors[] = {{1,0},{-1,0},{0,1},{0,-1}};
    for (FIntPoint N : Neighbors)
    {
        const FIntPoint P = C+N;
        if (!IsWalkable(P)) continue;
        const int32 Value = Flow[P.Y*Layout->Width+P.X];
        if (Value>=0 && (Best<0 || Value<Best)) { Best = Value; Choice = P; }
    }
    return Direction(From,Center(Choice));
}

FVector AGoblinDenMode::SweepStep(FVector Start, FVector Travel, float Radius) const
{
    const int32 Count = FMath::Max(1,FMath::CeilToInt(Travel.Size2D()/16.));
    for (int32 I=0; I<Count; ++I) Start=Slide(Start,Travel/Count,Radius);
    return Start;
}

void AGoblinDenMode::PushFoe(FDenFoe& Foe, FVector Force)
{
    if (Foe.Health<=0 || Foe.Type>=3) return;
    // BraceTime protects the attack state. Heavy blows still move the body.
    FVector& V=Recoil.FindOrAdd(int32(&Foe-Foes.GetData()),FVector::ZeroVector);
    V=(V+Force*(Foe.Type==2 ? .48f : 1.f)).GetClampedToMaxSize(1550);
}

void AGoblinDenMode::BeginFury(float Power)
{
    FuryPower=Power;
    FuryAge=0;
    FuryBeat=0;
    FuryAim=StrikeAim;
    FuryCenter=HeroPosition;
    Struck.Reset();
    Sigil.Reset();
    if (ClassIndex==1)
    {
        Invulnerable=FMath::Max(Invulnerable,.59f);
        AttackWait=FMath::Max(AttackWait,.60f);
        return;
    }
    if (ClassIndex>=2)
    {
        // Lock a point on the floor once. Projectiles cannot track around corners.
        const float Length=ClassIndex==2 ? 840.f : 495.f;
        FuryCenter=HeroPosition+StrikeAim*Length*OpenFraction(HeroPosition,HeroPosition+StrikeAim*Length);
        float Best=Length*1.22f;
        auto Consider=[&](FVector P)
        {
            FVector Offset=P-HeroPosition;
            const float Along=FVector::DotProduct(Offset,StrikeAim);
            const float Cost=FMath::Abs(Along-Length*.68f)+(Offset-StrikeAim*Along).Size2D()*1.6;
            if (Along>=0 && Offset.Size2D()<=Length+150 && Cost<Best && OpenFraction(HeroPosition,P)>=1)
            {
                FuryCenter=P;
                Best=Cost;
            }
        };
        for (const auto& E:Foes) if (E.Health>0) Consider(E.Position);
        for (const auto& N:Nests) if (N.Health>0) Consider(N.Center);
        if (ClassIndex==2)
        {
            ReleaseAge=0;
            if(HeldFlight) HeldFlight->SetVisibility(false);
        }
    }
    const float Life=ClassIndex==0 ? .52f : ClassIndex==2 ? 1.04f : .90f;
    const FName Hue=ClassIndex==0 ? TEXT("GoldThread") : ClassIndex==2 ? TEXT("Jade") : TEXT("Cold");
    AActor* Seal=Group(TEXT("Fury seal"),FuryCenter+FVector(0,0,9));
    Sigil=Piece(Seal,TEXT("RegentWave"),Hue,Seal->GetActorLocation(),FVector(62),FRotator::ZeroRotator,false);
    const FLinearColor Radiance=ClassIndex==0 ? FLinearColor(1,.38,.09) :
        ClassIndex==2 ? FLinearColor(.055,.81,.36) : FLinearColor(.17,.34,1);
    Lamp(Seal,FuryCenter+FVector(0,0,142),Radiance,6500,635,false);
    Motes.Add({Seal,FVector::ZeroVector,FVector::ZeroVector,Life,Life});
}

void AGoblinDenMode::StepFury(float Delta)
{
    // Integrate the exact exponential decay, so a heavy hit travels the same distance at low FPS.
    for (auto It=Recoil.CreateIterator();It;++It)
    {
        FDenFoe& E=Foes[It.Key()];
        const float Decay=FMath::Exp(-10.f*Delta);
        if(E.Health>0) E.Position=SweepStep(E.Position,It.Value()*((1-Decay)*.1f),44);
        It.Value()*=Decay;
        if(E.Health<=0 || It.Value().Size2D()<8) It.RemoveCurrent();
    }
    if (FuryAge<0) return;
    FuryAge+=Delta;
    const float MeterBeforeBeat=Fury;
    const auto InReach=[&](FVector P,float Reach)
    {
        return Distance(P,FuryCenter)<=Reach && OpenFraction(FuryCenter,P)>=1;
    };
    const auto Pulse=[&](float Reach,float Scale,bool Once,bool Heavy)
    {
        for(int32 I=0;I<Foes.Num();++I)
        {
            auto& E=Foes[I];
            if(E.Health<=0 || (Once && Struck.Contains(I)) || !InReach(E.Position,Reach)) continue;
            Struck.Add(I);
            const bool Shatter=ClassIndex==3 && Heavy && E.HexTime>0;
            DamageEnemy(E,FuryPower*Scale,Heavy,Shatter);
            if(Heavy) PushFoe(E,Direction(FuryCenter,E.Position)*(Shatter ? 1530 : 1180));
        }
        for(int32 I=0;I<Nests.Num();++I)
        {
            auto& N=Nests[I];
            if(N.Health<=0 || (Once && Struck.Contains(-1-I)) || !InReach(N.Center,Reach)) continue;
            DamageNest(N,FuryPower*Scale,Heavy);
            Struck.Add(-1-I);
        }
    };
    const auto Rune=[&](float Radius,float Spin)
    {
        if(auto* C=Sigil.Get())
        {
            C->SetWorldScale3D(FVector(Radius*.01f));
            C->SetWorldRotation(FRotator(0,FuryAge*Spin,0));
        }
    };
    if(ClassIndex==0)
    {
        const float Radius=80+580*FMath::Min(1.f,FuryAge/.46f);
        Rune(Radius,69);
        Pulse(Radius,1.18f,true,true);
        if(FuryBeat==0) SweepLight(FuryCenter,FuryAim,275,80,TEXT("Spark"),-17);
        if(FuryAge>=FuryBeat*.10f)
        {
            for(int32 I=0;I<14;++I)
            {
                const FVector P=FuryCenter+Turn(FuryAim,I*(360.f/14)+12*FuryBeat)*Radius;
                if(InReach(P,Radius+1))
                {
                    Burst(P+FVector(0,0,16),I%2 ? TEXT("Dust") : TEXT("Spark"),3,340);
                    if(I%2==0)
                    {
                        const FRotator Tilt(-44,Direction(FuryCenter,P).Rotation().Yaw,0);
                        auto* Splinter=Prop(TEXT("RegentShard"),TEXT("GoldThread"),P,FVector(116,116,77),Tilt,false);
                        Motes.Add({Splinter,FVector::ZeroVector,FVector(0,0,21),.24f,.24f});
                    }
                }
            }
            ++FuryBeat;
        }
        if(FuryAge>=.46f) FuryAge=-1;
    }
    else if(ClassIndex==1)
    {
        if (DashTime>0) FuryAge=-1;
        else if (FuryAge>=FuryBeat*.119f)
        {
            // Visit a new victim on each beat before returning to a lone elite.
            int32 Target=INDEX_NONE;
            float Best=5000;
            for(int32 I=0;I<Foes.Num();++I)
            {
                const auto& E=Foes[I];
                if(E.Health<=0 || !InReach(E.Position,720) || OpenFraction(HeroPosition,E.Position)<1) continue;
                float Score=Distance(E.Position,HeroPosition)+(Struck.Contains(I) ? 1600 : 0)
                    -155*FVector::DotProduct(FuryAim,Direction(HeroPosition,E.Position));
                if(Score<Best){Best=Score;Target=I;}
            }
            if(Target!=INDEX_NONE)
            {
                auto& E=Foes[Target];
                const FVector From=HeroPosition;
                const FVector Ray=Direction(From,E.Position);
                const float Gap=E.Type>=3 ? 136 : 83;
                const FVector End=E.Position+Ray*Gap;
                const FVector Land=CanStand(End,46) && OpenFraction(From,End)>=1 ? End : E.Position-Ray*Gap;
                HeroPosition=SweepStep(From,Land-From,46);
                const FVector TraceDir=Direction(From,HeroPosition);
                if(Distance(From,HeroPosition)>75)
                {
                    const FVector PathPoint=From+FVector(0,0,68);
                    const float DashLen=Distance(From,HeroPosition);
                    const FRotator R=FRotationMatrix::MakeFromZ(TraceDir).Rotator();
                    auto* LineFX=Prop(TEXT("RegentThorn"),TEXT("BloodGlow"),PathPoint+TraceDir*DashLen,FVector(124,124,DashLen*.52f),R,false);
                    Motes.Add({LineFX,FVector::ZeroVector,FVector::ZeroVector,.091f,.091f});
                }
                Facing=Direction(HeroPosition,E.Position);
                Hero.MoveVelocity=FVector::ZeroVector;
                Hero.Actor->SetActorLocationAndRotation(HeroPosition,FRotator(-13,Facing.Rotation().Yaw,FuryBeat%2 ? 15 : -15));
                if(GearActor) GearActor->SetActorLocationAndRotation(HeroPosition,Facing.Rotation());
                if(Distance(HeroPosition,E.Position)<225 && OpenFraction(HeroPosition,E.Position)>=1)
                {
                    DamageEnemy(E,FuryPower*(Struck.Contains(Target) ? .25f : 1.f),true);
                    Struck.Add(Target);
                }
                for(int32 I=0;I<9;I++) Burst(FMath::Lerp(From,HeroPosition,I/9.f)+FVector(0,0,62),TEXT("BloodGlow"),1,85);
            }
            SweepLight(HeroPosition,Facing,213,59,TEXT("Spark"),32);
            SweepLight(HeroPosition,Facing,209,59,TEXT("BloodGlow"),-32);
            Sound(TEXT("swing"),HeroPosition,.59f);
            for(auto& N:Nests) if(FuryBeat==0 && N.Health>0 && InReach(N.Center,570)) DamageNest(N,FuryPower,true);
            if(++FuryBeat>=5 || Target==INDEX_NONE) FuryAge=-1;
        }
    }
    else if(ClassIndex==2)
    {
        Rune(374,-64);
        if(FuryAge>=FuryBeat*.19f)
        {
            if(FuryBeat>0) Pulse(374,.30f,false,false);
            if(FuryBeat<5)
            {
                Sound(TEXT("bow"),FuryCenter,.58f);
                for(int32 I=0;I<15;++I)
                {
                    FVector P=FuryCenter+Turn(FuryAim,137.5f*I+FuryBeat*41)*(92*FMath::Sqrt(float(I)));
                    if(!InReach(P,375)) continue;
                    const FVector V=FuryAim*675+Turn(FuryAim,90)*410-FVector(0,0,2080);
                    AActor* Arrow=Prop(TEXT("RegentThorn"),I%3 ? TEXT("Briar") : TEXT("Spark"),P-V*.18f,FVector(160,160,110),FRotationMatrix::MakeFromZ(V).Rotator(),false);
                    Motes.Add({Arrow,V,FVector::ZeroVector,.208f,.208f});
                    if(FuryBeat>0 && I%2==0) Burst(P+FVector(0,0,17),TEXT("Jade"),3,186);
                }
            }
            if(++FuryBeat>5) FuryAge=-1;
        }
    }
    else
    {
        Rune(526-200*FMath::Min(1.f,FuryAge/.78f),-226);
        if(FuryAge>=FuryBeat*.15f && FuryBeat<5)
        {
            for(int32 I=0;I<12;I++)
            {
                const FVector P=FuryCenter+Turn(FuryAim,30*I-24*FuryBeat)*(460-76*FuryBeat);
                if(!InReach(P,510)) continue;
                auto* Spire=Prop(TEXT("RegentShard"),I%3 ? TEXT("Rime") : TEXT("Cold"),P,FVector(157,157,148+19*FuryBeat),FRotator(-43,Direction(FuryCenter,P).Rotation().Yaw,0),false);
                Motes.Add({Spire,FVector::ZeroVector,FVector(0,0,111),.31f,.31f});
            }
            ++FuryBeat;
        }
        for(auto& E:Foes) if(E.Health>0 && E.Type<3 && InReach(E.Position,525))
        {
            const float Dist=Distance(FuryCenter,E.Position);
            const FVector PullDir=Direction(E.Position,FuryCenter);
            E.Position=SweepStep(E.Position,(PullDir*FMath::Clamp((Dist-80)*3.4f,0.f,630.f)+Turn(PullDir,90)*143)*Delta,44);
        }
        if(FuryAge>=.78f)
        {
            Pulse(530,1.31f,true,true);
            for(int32 K=0;K<6;++K)
                SweepLight(FuryCenter,Turn(FuryAim,60*K),322,52,TEXT("Rime"),38);
            Burst(FuryCenter+FVector(0,0,97),TEXT("Cold"),35,655);
            Sound(TEXT("frost_skill"),FuryCenter);
            FuryAge=-1;
        }
    }
    Fury=MeterBeforeBeat; // A cast cannot fund itself. Preserve meter earned between beats.
}




void AGoblinDenMode::Fight(float Delta)
{
    StepFury(Delta);
    if(IsExpedition() && Finale()) UpdateFields(Delta);
    if(Screen!=1) return;
    RebuildFlow();
    if (ImpactPending)
    {
        AttackPhase -= Delta;
        if (AttackPhase <= 0) { ImpactPending = false; ResolveStrike(); }
    }
    if (DropActor && Distance(HeroPosition, DropActor->GetActorLocation()) < 125)
    {
        DropActor->Destroy(); DropActor = nullptr;
        CollectRelic(Level*2+1);
    }
    if (Gauntlet && IsExpedition() && Distance(HeroPosition,GauntletExit) < 120) { LeaveGauntlet(); return; }
    if (BossDefeated && Distance(HeroPosition,Center(Layout->Exit)) < 113)
    {
        if(Crypt)
        {
            Sound(TEXT("stairs"),HeroPosition);
            LoadStage(0,false);
            SendNotice(TEXT("The Forgotten Crypt cleared   /   the slice restarts"),5.f);
            return;
        }
        if(!Finale())
        {
            Checkpoints[Level]=FloorIndex+1;
            Sound(TEXT("stairs"),HeroPosition);
            LoadStage(Level,false); Save();
            SendNotice(FString(TEXT("Checkpoint   /   "))+FloorTitle());
            return;
        }
        if (!HasSeal(Level)) { SendNotice(TEXT("Collect the guardian artifact first"),1.5f); return; }
        Sound(TEXT("stairs"),HeroPosition);
        LoadStage(Lit,false,true); Save();
    }
}

void AGoblinDenMode::ResolveStrike()
{
    if(IsExpedition()) BreakSeam();
    const bool Counter=CounterStrike && Strike==1;
    CounterStrike=false;
    if(Counter)
    {
        Burst(HeroPosition+StrikeAim*65+FVector(0,0,82),TEXT("Spark"),10,330);
        Sound(TEXT("swing"),HeroPosition,.71f);
    }
    const bool Wide = Strike > 1;
    const bool Ultimate = Strike == 3;
    const bool Finisher = Strike == 1 && Combo == 2 && ClassIndex < 2;
    const bool Ranged = ClassIndex >= 2;
    if (Ultimate) Fury = 0;
    else if (Wide) Skill = (Relics&(1<<2) ? 3.25f : 5.2f) * (OathPower > 0 ? .76f : 1);
    const float Reward = FMath::CountBits(static_cast<uint64>(Relics & 0b100110));
    const float Damage = AttackDamage[ClassIndex]*(Counter ? 1.38f : 1.f)*(1+Reward*.20f) *
        (Ultimate ? 2.85f : Wide ? 1.45f : Finisher ? (ClassIndex == 0 ? 1.60f : 1.43f) : 1.f);
    const FName Style = ClassIndex == 3 ? TEXT("Cold") : ClassIndex == 1 ? TEXT("Ivory") : TEXT("Spark");
    if (Ultimate) BeginFury(Damage);
    else if (!Ranged)
    {
        const FVector Start=HeroPosition;
        if (ClassIndex == 1 && (Wide || Finisher || Counter))
        {
            HeroPosition = SweepStep(HeroPosition,StrikeAim*(Wide ? 221 : Counter ? 96 : 63),46);
            Hero.Actor->SetActorLocation(HeroPosition);
            if (GearActor) GearActor->SetActorLocation(HeroPosition);
        }
        const float Reach = Wide ? (ClassIndex == 1 ? 223.f : 322.f) : MeleeReach[ClassIndex]+(Finisher ? 24.f : 0.f);
        const float Angle = Counter && ClassIndex==0 ? 103.f : Wide ? (ClassIndex == 1 ? 48.f : 81.f) : Finisher ? 67.f : ClassIndex == 1 ? 48.f : 59.f;
        StrikeArc(HeroPosition,StrikeAim,Reach,Angle,Style);
        const auto Within = [&](FVector Where)
        {
            const float Dist = Distance(Where,HeroPosition);
            const FVector Toward = Direction(HeroPosition,Where);
            if(ClassIndex==1 && Wide && FVector::Dist2D(Where,FMath::ClosestPointOnSegment(Where,Start,HeroPosition))<89
                && OpenFraction(Start,Where)>=1) return true;
            return Dist<=Reach && (Dist<48.f || FVector::DotProduct(StrikeAim,Toward)>=FMath::Cos(FMath::DegreesToRadians(Angle)))
                && OpenFraction(HeroPosition,Where)>=1.f;
        };
        for (FDenFoe& Foe : Foes)
        {
            if (Foe.Health<=0 || !Within(Foe.Position)) continue;
            const bool Backstab = ClassIndex == 1
                && FVector::DotProduct(Foe.Aim, Direction(HeroPosition,Foe.Position)) > .58f;
            DamageEnemy(Foe,Damage*(Backstab ? 1.42f : 1.f),Wide || Finisher || Backstab || Counter);
            PushFoe(Foe,Direction(HeroPosition,Foe.Position)*(ClassIndex==0 ? (Wide ? 1280 : Finisher || Counter ? 815 : 212) : Backstab ? 525 : 96));
        }
        for (FDenNest& Nest : Nests)
            if (Nest.Health>0 && Within(Nest.Center)) DamageNest(Nest,Damage,Wide || Finisher || Counter);
    }
    else if (ClassIndex == 2)
    {
        ReleaseAge = 0;
        if (HeldFlight) HeldFlight->SetVisibility(false);
        if(Counter) ShotPower=1.f;
        const bool FullDraw = !Wide && ShotPower >= .82f;
        const int32 Count = Wide ? 5 : Relics&(1<<5) ? 3 : 1;
        const float Power = Wide ? .62f : FMath::Lerp(.65f,1.66f,ShotPower) * (Count>1 ? .72f : 1.f);
        Sound(TEXT("bow"),HeroPosition,FullDraw ? 1.f : .70f);
        for (int32 I=0;I<Count;I++)
            MakeBolt(HeroPosition,Turn(StrikeAim,(I-(Count-1)*.5f)*(Wide ? 13.f : 8.f)),Damage*Power,
                false,FullDraw ? 2740.f : 1960.f,2,FullDraw && I==Count/2 ? 2 : Wide ? 1 : 0,Wide || (FullDraw && I==Count/2));
    }
    else
    {
        const int32 Count = !Wide && (Relics&(1<<5)) ? 3 : 1;
        for (int32 I=0;I<Count;++I)
            MakeBolt(HeroPosition,Turn(StrikeAim,(I-(Count-1)*.5f)*9.f),Damage*(Count>1 ? .72f : 1.f),
                false,Wide ? 1790.f : 1480.f,3,Wide || Counter ? 2 : 0,Wide || Counter,true);
    }
    if (Wide)
    {
        const TCHAR* SoundsByClass[] = {TEXT("shield_skill"),TEXT("shadow_skill"),TEXT("fan_skill"),TEXT("frost_skill")};
        Sound(Ultimate ? TEXT("oath_fury") : SoundsByClass[ClassIndex], HeroPosition);
        Burst(HeroPosition+StrikeAim*95+FVector(0,0,55), Style, Ultimate ? 30 : 12, Ultimate ? 530 : 260);
        Shake = Ultimate ? 16 : 6;
    }
}

void AGoblinDenMode::AddEnemy(int32 Type, FVector Position, bool Spiderling)
{
    if(Type==5)
    {
        if(!CanStand(Position,45)) return;
        FDenFoe& W=Foes.AddDefaulted_GetRef();
        W.Position=W.Origin=Position;
        W.Health=W.Maximum=78+Level*13;
        W.Type=Type;
        W.Body.Actor=Group(TEXT("Ash Cantor"),Position);
        W.Body.Model=TEXT("Cantor");
        W.Body.Posed=DressRig(W.Body.Actor,TEXT("AstraCantor"));
        W.Body.Mesh=W.Body.Posed;
        if(W.Body.Posed) W.Body.Posed->SetRelativeScale3D(FVector(.96));
        else W.Body.Mesh=Piece(W.Body.Actor,TEXT("ChoirCantor"),NAME_None,Position,FVector(96));
        Performers.FindOrAdd(W.Body.Actor).Offset=Foes.Num()*2.39996f;
        W.Seal=Piece(W.Body.Actor,TEXT("ChoirSeal"),TEXT("BloodGlow"),Position,FVector(1),FRotator::ZeroRotator,false);

        W.Seal->SetVisibility(false);
        Lamp(W.Body.Actor,Position+FVector(46,0,107),FLinearColor(.12,.53,1),1090,285);
        return;
    }
    const int32 Model = Type == 3 ? 7+Level : 4+Type;
    const float Size = Type == 4 ? 216 : Type == 3 ? (Level==0 ? 165 : 310) : Type==2 ? 229 : Type==1 ? 153 : 143;
    const float HP = Type == 4 ? 122+Level*22.f : Type == 3 ? 305+Level*130.f : Type==2 ? 106+Level*17.f : Type==1 ? 49+Level*12.f : 39+Level*10.f;
    FDenFoe& Foe = Foes.AddDefaulted_GetRef();
    Foe.Body = Body(Spiderling ? TEXT("Broodmother") : Type == 4 ? TEXT("Ironjaw") : Models[Model],Position,Spiderling?52.f:Size,Type == 3 ? TEXT("Blood") : TEXT("Iron"));
    Foe.Position = Foe.Origin = Position;
    Foe.Flank=(Type==0 || Type==2) ? (Foes.Num()%3)-1 : Type==1 ? ((Foes.Num()%2)*2-1) : 0;
    Foe.Type = Type; Foe.Health = Foe.Maximum = IsExpedition() && Type==0 ? 24+Level*4 : HP;
    Performers.FindOrAdd(Foe.Body.Actor).Offset=Foes.Num()*2.39996f;
    SetMotion(Foe.Body,0);
}

// Capture the actual attacker at contact or launch, even if it dies before impact.
static FName DenAttacker(const FDenFoe& Enemy,int32 Realm)
{
    static const FName Enemies[]={TEXT("a Stalker"),TEXT("a Spitter"),TEXT("a Cyclops"),NAME_None,TEXT("the Ironjaw"),TEXT("an Ash Cantor")};
    static const FName Guardians[]={TEXT("the Rootvein Broodmother"),TEXT("the Bramble Crown"),TEXT("the Last Ember")};
    if(Enemy.Type==3) return Guardians[FMath::Clamp(Realm,0,2)];
    if(Enemy.Type==0 && Enemy.Body.Model==TEXT("Broodmother")) return TEXT("a spiderling");
    return Enemies[FMath::Clamp(int32(Enemy.Type),0,5)];
}

void AGoblinDenMode::ResolveCrowd()
{
    // Spatial hash keeps neighbour checks local. Two light passes unstack bodies without all-pairs tests.
    constexpr float Cell = 210.f;
    auto Key = [](const FVector& P) -> int32
    {
        const int32 X = FMath::FloorToInt(P.X / Cell) + 512;
        const int32 Y = FMath::FloorToInt(P.Y / Cell) + 512;
        return (X & 1023) | ((Y & 1023) << 10);
    };
    for (int32 Pass = 0; Pass < 2; ++Pass)
    {
        TMap<int32, TArray<int32, TInlineAllocator<8>>> Grid;
        for (int32 I = 0; I < Foes.Num(); ++I)
            if (Foes[I].Health > 0) Grid.FindOrAdd(Key(Foes[I].Position)).Add(I);
        for (int32 I = 0; I < Foes.Num(); ++I)
        {
            FDenFoe& Foe = Foes[I];
            if (Foe.Health <= 0 || Foe.Type == 3 || Foe.Type == 4) continue;
            const float Radius = Foe.Type == 2 ? 142.f : Foe.Type == 1 || Foe.Type == 5 ? 124.f : 118.f;
            FVector Push = FVector::ZeroVector;
            const int32 CX = FMath::FloorToInt(Foe.Position.X / Cell);
            const int32 CY = FMath::FloorToInt(Foe.Position.Y / Cell);
            for (int32 OY = -1; OY <= 1; ++OY)
                for (int32 OX = -1; OX <= 1; ++OX)
                {
                    const int32 BucketKey = ((CX + OX + 512) & 1023) | (((CY + OY + 512) & 1023) << 10);
                    const TArray<int32, TInlineAllocator<8>>* Bucket = Grid.Find(BucketKey);
                    if (!Bucket) continue;
                    for (int32 J : *Bucket)
                    {
                        if (J == I || Foes[J].Health <= 0) continue;
                        const FVector Delta = Foe.Position - Foes[J].Position;
                        const float GapSq = Delta.SizeSquared2D();
                        const float Need = Radius + (Foes[J].Type == 2 || Foes[J].Type >= 3 ? 18.f : 0.f);
                        if (GapSq >= Need * Need) continue;
                        if (GapSq <= 1.f)
                        {
                            const float Side = ((I + J) & 1) ? 1.f : -1.f;
                            Push += Turn(FVector::ForwardVector, (I * 47 + J * 19) % 360) * (Need * .35f * Side);
                            continue;
                        }
                        const float Gap = FMath::Sqrt(GapSq);
                        Push += Delta * ((Need - Gap) / Gap);
                    }
                }
            if (Push.IsNearlyZero()) continue;
            const bool Narrow = !CanStand(Foe.Position + FVector(86.f,0,0), 44) || !CanStand(Foe.Position - FVector(86.f,0,0), 44)
                || !CanStand(Foe.Position + FVector(0,86.f,0), 44) || !CanStand(Foe.Position - FVector(0,86.f,0), 44);
            if (Narrow)
            {
                const FVector Route = DesiredRoute(Foe.Position);
                Push = Route * FVector::DotProduct(Push, Route);
            }
            const float Body = Foe.Type == 2 ? 50.f : 44.f;
            Foe.Position = Slide(Foe.Position, Push.GetClampedToMaxSize2D(Radius) * (Pass ? .42f : .58f), Body);
            if (Foe.Body.Actor)
            {
                FVector At = Foe.Body.Actor->GetActorLocation();
                At.X = Foe.Position.X; At.Y = Foe.Position.Y;
                Foe.Body.Actor->SetActorLocation(At);
            }
        }
    }
}

void AGoblinDenMode::UpdateEnemies(float Delta)
{
    int32 NearbyCount=0;
    int32 MeleeCommit=0;
    int32 Sector[8] = {};
    for (const FDenFoe& Scout : Foes)
    {
        if (Scout.Health <= 0 || Scout.Type == 3 || Scout.Type == 4) continue;
        const float Dist = Distance(Scout.Position, HeroPosition);
        if (Scout.Phase > 0 && Dist < 340.f && Scout.Type != 1 && Scout.Type != 5) ++MeleeCommit;
        if (Dist < 540.f)
        {
            const FVector Rel = Scout.Position - HeroPosition;
            const int32 S = FMath::FloorToInt((FMath::Atan2(Rel.Y, Rel.X) + PI) / (PI * .25f)) & 7;
            ++Sector[S];
        }
    }
    for (FDenFoe& Foe : Foes)
    {
        if (Foe.Health <= 0) continue;
        const bool Boss = Foe.Type == 3;
        const bool Spitter = Foe.Type == 1;
        const bool Heavy = Foe.Type == 2;
        const float Dist = Distance(Foe.Position,HeroPosition);
        if(Dist<1600) ++NearbyCount;
        const FVector Aim = Direction(Foe.Position,HeroPosition);
        const float Range = Boss && IsExpedition() ? 940 : Boss ? (Foe.Pattern%3==1 ? 990 : Foe.Pattern%3==2 ? 540 : 340) : Spitter ? 720 : Heavy ? 220 : 175;
        Foe.HexTime = FMath::Max(0.f,Foe.HexTime-Delta);
        Foe.BraceTime = FMath::Max(0.f,Foe.BraceTime-Delta);
        if (Boss && !GateOpen) continue;
        if (Boss && !Foe.Alert && Dist<925) { SendNotice(Level==0 ? TEXT("Rootvein Broodmother") : Level==1 ? TEXT("Bramble Crown") : TEXT("The Last Ember")); Sound(TEXT("boss"),Foe.Position); }
        if(IsExpedition() && !Boss && !Foe.Alert && Dist>1900) continue;
        if (Dist < (Boss ? 925 : IsExpedition()?1530:980)) Foe.Alert = true;
        Foe.Flinch=FMath::Max(0.f,Foe.Flinch-Delta);
        if(Foe.Type==5)
        {
            // A locked target, independent of later dodges. An interrupt cancels the seal.
            const float Beat=Clock*3.1f+Foe.Origin.X*.01f+Performers.FindChecked(Foe.Body.Actor).Offset;
            if(Foe.Alert && Foe.Phase>0)
            {
                Foe.Phase-=Delta;
                if(Foe.Phase<=0)
                {
                    for(int32 Ray=0; Ray<16 && Motes.Num()<200; ++Ray)
                    {
                        const FVector Radial=Turn(FVector::ForwardVector,Ray*22.5f);
                        const FVector Drift=Radial*65+FVector(0,0,Ray%2 ? 455 : 675);
                        AActor* Filament=Prop(TEXT("Orb"),Ray%2 ? TEXT("Cold") : TEXT("Spark"),
                            Foe.TollPoint+Radial*141+FVector(0,0,21),FVector(46,2.7,2.7),Drift.Rotation(),false);
                        Motes.Add({Filament,Drift,FVector::ZeroVector,.27f,.27f});
                    }
                    Burst(Foe.TollPoint,TEXT("Cold"),12,390);
                    Sound(TEXT("magic"),Foe.TollPoint,.86f);
                    if(Distance(Foe.TollPoint,HeroPosition)<157 && OpenFraction(Foe.TollPoint,HeroPosition)>=1)
                        Hurt(20+Level*3,Foe.Position,DenAttacker(Foe,Level));
                    Foe.Recovery=1.68f;
                    ++Foe.Pattern;
                }
            }
            else if(Foe.Alert)
            {
                Foe.Recovery=FMath::Max(0.f,Foe.Recovery-Delta);
                const bool Clear=OpenFraction(Foe.Position,HeroPosition)>=1;
                Foe.Aim=Clear ? Aim : DesiredRoute(Foe.Position);
                if(Clear && Dist<675 && Foe.Recovery<=0)
                {
                    Foe.TollPoint=HeroPosition;
                    Foe.Phase=1.04f;
                    BeginGesture(Foe,EGesture::Chant,Foe.Phase,.59f);
                    Sound(TEXT("trap_wind"),Foe.Position,.65f);
                }
                else
                {
                    const FVector Glide=!Clear || Dist>640 ? Foe.Aim :
                        Dist<430 ? (Direction(HeroPosition,Foe.Position)+Turn(Aim,(Foe.Pattern%2 ? -1 : 1)*62.f)).GetSafeNormal2D() :
                        Turn(Aim,(Foe.Pattern%2 ? -1 : 1)*(Dist<520 ? 118.f : 78.f));
                    Foe.Position=Slide(Foe.Position,Glide*Delta*(Clear ? 182 : 240),45);
                }
            }
            const float Choir=Foe.Phase>0 ? FMath::SmoothStep(0.f,.84f,1.04f-Foe.Phase) : 0;
            const float Rise=41+FMath::Sin(Beat)*7+Choir*39;
            Foe.Body.Actor->SetActorLocationAndRotation(Foe.Position+FVector(0,0,Rise),
                FMath::RInterpTo(Foe.Body.Actor->GetActorRotation(),FRotator(Foe.Flinch*62,Foe.Aim.Rotation().Yaw,3*FMath::Sin(Beat)),Delta,10));
            if(auto* Seal=Foe.Seal.Get())
            {
                Seal->SetVisibility(Foe.Phase>0);
                if(Foe.Phase>0)
                {
                    Seal->SetWorldLocationAndRotation(Foe.TollPoint+FVector(0,0,5),FRotator(0,Clock*32,0));
                    Seal->SetWorldScale3D(FVector(1,1,.8));
                }
            }
            continue;
        }
        if (!Foe.Alert) continue;

        const bool Near = Dist<=Range && OpenFraction(Foe.Position,HeroPosition)>=1.f;
        if (Foe.Type == 4)
        {
            const bool Enraged = Foe.Health < Foe.Maximum*.4f;
            if (Foe.Recovery > 0)
            {
                Foe.Recovery -= Delta;
                if (Foe.Recovery <= 0) SetMotion(Foe.Body,0);
            }
            else if (Foe.Phase > 0)
            {
                Foe.Phase -= Delta;
                if (Foe.Phase <= 0)
                {
                    Sound(TEXT("swing"),Foe.Position,.78f);
                    if (Foe.RushLeft > 0)
                    {
                        SetMotion(Foe.Body,1,1.65f);
                        Burst(Foe.Position,TEXT("Dust"),8,230);
                    }
                    else
                    {
                        StrikeArc(Foe.Position,Foe.Aim,247,72,TEXT("BloodGlow"));
                        if (Dist < 232 && FVector::DotProduct(Foe.Aim,Aim)>.3f && OpenFraction(Foe.Position,HeroPosition)>=1)
                            Hurt(22+Level*3.f,Foe.Position,DenAttacker(Foe,Level));
                        Foe.Recovery = Enraged ? .61f : .87f;
                    }
                }
            }
            else if (Foe.RushLeft > 0)
            {
                // Substep the locked line so low frame rates cannot skip a wall or player.
                float Budget = FMath::Min(Foe.RushLeft,Delta*(Enraged ? 1510.f : 1250.f));
                bool Wall = false, Contact = false;
                while (Budget > 0)
                {
                    const float Travel = FMath::Min(Budget,20.f);
                    const FVector Next = Foe.Position + Foe.Aim*Travel;
                    if (!CanStand(Next,55)) { Wall = true; break; }
                    Foe.Position = Next;
                    Foe.RushLeft -= Travel;
                    Budget -= Travel;
                    if (Distance(Next,HeroPosition)<97 && OpenFraction(Next,HeroPosition)>=1)
                    {
                        Hurt(29+Level*4.f,Next,DenAttacker(Foe,Level));
                        Contact = true;
                        break;
                    }
                }
                if (Wall || Contact || Foe.RushLeft < .01f)
                {
                    Foe.RushLeft = 0;
                    Foe.Recovery = Wall ? 1.65f : Contact ? .78f : 1.18f;
                    SetMotion(Foe.Body,0);
                    Performers.FindChecked(Foe.Body.Actor).Gesture=EGesture::None;
                    if(Wall) HitPose(Foe,true);
                    Sound(TEXT("hit"),Foe.Position,Wall ? .95f : .55f);
                    Burst(Foe.Position+Foe.Aim*52+FVector(0,0,47),Wall ? TEXT("Spark") : TEXT("Dust"),14,310);
                    if (Wall) Shake = FMath::Max(Shake,12.f);
                }
            }
            else if (Dist < 780 && OpenFraction(Foe.Position,HeroPosition)>=1.f)
            {
                Foe.Aim = Dist>1 ? Aim : Foe.Aim;
                const bool Rush = Dist>210;
                Foe.RushLeft = Rush ? Dist+145 : 0;
                Foe.Phase = (Rush ? .88f : .58f) * (Enraged ? .78f : 1.f);
                BeginGesture(Foe,Rush ? EGesture::Rush : EGesture::Cleave,Foe.Phase,.48f);
                Sound(Rush ? TEXT("boss") : TEXT("trap_wind"),Foe.Position,.53f);
                if (!Rush) Ring(Foe.Position+Foe.Aim*112,128,TEXT("BloodGlow"),Foe.Phase);
            }
            else
            {
                Foe.Aim = DesiredRoute(Foe.Position);
                Foe.Position = Slide(Foe.Position,Foe.Aim*Delta*(Enraged ? 345 : 264),55);
                SetMotion(Foe.Body,1);
            }
        }
        else if (Foe.Phase > 0)
        {
            Foe.Phase -= Delta;
            if (Foe.Phase <= 0)
            {
                if(Boss && IsExpedition() && (Level!=0 || Foe.Pattern%3!=1))
                {
                    // The telegraphed field resolves independently of the casting animation.
                }
                else if (Spitter || (Boss && Foe.Pattern%3==1))
                {
                    const int32 Count = Boss ? (Foe.Health < Foe.Maximum*.45f ? 9 : 5) : 3;
                    for (int32 I=0;I<Count;I++)
                        MakeBolt(Foe.Position,Turn(Foe.Aim,(I-(Count-1)*.5f)*(Boss ? 10 : 12)),Boss ? 21+Level*4.f : 14,true,Boss ? 1100 : 850,0,0,false,false,DenAttacker(Foe,Level));
                }
                else if (Boss && Foe.Pattern%3==2)
                {
                    Ring(Foe.Position, 540, TEXT("Spark"), .22f);
                    if (Dist < 540 && OpenFraction(Foe.Position,HeroPosition)>=1.f) Hurt(31+Level*7.f,Foe.Position,DenAttacker(Foe,Level));
                    Shake = 18;
                }
                else
                {
                    const FVector Former = Foe.Position;
                    if (!Heavy) Foe.Position = Slide(Former, Foe.Aim*(Boss ? 270 : 112), Boss ? 75 : 44);
                    const FVector Behind = Direction(Former,HeroPosition);
                    if ((Distance(Former,HeroPosition) < Range+55 || Distance(Foe.Position,HeroPosition)<166) &&
                        FVector::DotProduct(Foe.Aim,Behind) > (Heavy ? .24f : .38f) &&
                        OpenFraction(Former,HeroPosition)>=1.f)
                        Hurt(Boss ? 34+Level*6.f : Heavy ? 27 : IsExpedition()?9:16,Former,DenAttacker(Foe,Level));
                }
                Sound(TEXT("hit"),Foe.Position,Boss ? .85f : .4f);
                Foe.Recovery = Boss ? (Foe.Health<Foe.Maximum*.45f ? .70f : 1.16f) : Heavy ? .95f : .62f;
                ++Foe.Pattern;
            }
        }
        else if (Foe.Recovery > 0)
        {
            Foe.Recovery -= Delta;
            if(Spitter && Foe.Recovery>.08f && Foe.BraceTime<1.f)
            {
                const FVector StepAway=Turn(Aim,(Foe.Pattern%2 ? -1 : 1)*(Dist<385 ? 145.f : 83.f));
                const FVector Next=Slide(Foe.Position,StepAway*(232*Delta),44);
                if(Distance(Next,Foe.Position)>1) { Foe.Aim=StepAway; SetMotion(Foe.Body,1,.94f); }
                Foe.Position=Next;
            }
            else if (!Boss && !Spitter && Dist<210.f)
            {
                const FVector Back = Direction(HeroPosition, Foe.Position);
                Foe.Position = Slide(Foe.Position, Back*(Heavy ? 120.f : 168.f)*Delta, Heavy ? 50.f : 44.f);
                Foe.Aim = Back;
                SetMotion(Foe.Body,1,Heavy ? .81f : 1.05f);
            }
            if (Foe.Recovery <= 0) SetMotion(Foe.Body,0);
        }
        else if (Near && !(!Boss && !Heavy && !Spitter && MeleeCommit>=3))
        {
            Foe.Aim = Aim;
            Foe.Phase = Boss && IsExpedition() ? (Foe.Health<Foe.Maximum*.5f ? .82f : 1.05f) : Boss ? (Foe.Pattern%3==2 ? 1.12f : .85f) : Heavy ? .75f : Spitter ? .60f : .31f;
            if (!Boss && !Heavy && !Spitter) ++MeleeCommit;
            const EGesture Style=Boss ? (Foe.Pattern%3==1 ? EGesture::Chant : Foe.Pattern%3==2 ? EGesture::Slam : EGesture::Rake)
                : Heavy ? EGesture::Slam : Spitter ? EGesture::Spit : EGesture::Bite;
            if(!Boss) Foe.Phase*=1.f+.086f*FMath::Sin(Performers.FindChecked(Foe.Body.Actor).Offset);
            BeginGesture(Foe,Style,Foe.Phase,Heavy || Boss ? .51f : Spitter ? .36f : .265f);
            if(Boss && IsExpedition()) GuardianCast(Foe);
            else if (Boss && Foe.Pattern%3!=2)
            {
                Ring(Foe.Position + Aim * (Foe.Pattern%3==1 ? 195 : 235), Foe.Pattern%3==1 ? 160 : 205, TEXT("BloodGlow"), Foe.Phase);
                SendNotice(Foe.Pattern%3==1 ? TEXT("Venom fan  /  Move sideways") : TEXT("Raking charge  /  Dodge across"), Foe.Phase+.35f);
            }
            else if (Boss)
            {
                Ring(Foe.Position,540,TEXT("BloodGlow"),Foe.Phase);
                SendNotice(TEXT("Ground rupture  /  Clear the ring"),Foe.Phase+.35f);
            }
            else if (!Spitter)
                Ring(Foe.Position+Aim*110,Heavy ? 145 : 105,TEXT("BloodGlow"),Foe.Phase);
            if (Boss || Heavy) Sound(TEXT("swing"),Foe.Position,.56f);
        }
        else
        {
            FVector Route = DesiredRoute(Foe.Position);
            const bool Clear = OpenFraction(Foe.Position,HeroPosition)>=1;
            const FVector Perp = Turn(Route, 90.f);
            const bool Narrow = !CanStand(Foe.Position+Perp*78.f,44) || !CanStand(Foe.Position-Perp*78.f,44);
            if (Narrow)
            {
                // Queue through doors and corridors instead of fanning into the walls.
                Route = DesiredRoute(Foe.Position);
            }
            else if (Spitter && Clear)
            {
                if (Dist<430) Route = (Direction(HeroPosition,Foe.Position)+Turn(Aim,Foe.Flank*68.f)).GetSafeNormal2D();
                else if (Dist<700) Route = Turn(Aim, Foe.Flank*74.f);
            }
            else if (!Boss && Clear && Dist<560)
            {
                const FVector Rel = Foe.Position-HeroPosition;
                int32 Slot = FMath::FloorToInt((FMath::Atan2(Rel.Y,Rel.X)+PI)/(PI*.25f)) & 7;
                if (Sector[Slot] > 2)
                {
                    const int32 Left=(Slot+7)&7, Right=(Slot+1)&7;
                    Slot = Sector[Left] <= Sector[Right] ? Left : Right;
                }
                --Sector[FMath::FloorToInt((FMath::Atan2(Rel.Y,Rel.X)+PI)/(PI*.25f)) & 7];
                ++Sector[Slot];
                const float Ring = Heavy ? 268.f : 238.f;
                const float SlotAng = -PI + (Slot+.5f)*(PI*.25f) + Foe.Flank*.14f;
                const FVector Hold = HeroPosition + FVector(FMath::Cos(SlotAng), FMath::Sin(SlotAng), 0.f)*Ring;
                const bool Waiting = !Heavy && MeleeCommit>=3 && Foe.Recovery<=0;
                if (Waiting || Dist > Ring+28.f) Route = Direction(Foe.Position, Hold);
                else Route = Direction(Foe.Position, HeroPosition);
                if (!Waiting && Dist <= Ring+28.f && Dist > 168.f)
                    Route = (Route + Turn(Direction(HeroPosition, Foe.Position), Foe.Flank*48.f)).GetSafeNormal2D();
            }
            else if(Foe.Type==0 && Dist>245 && Dist<860 && Clear)
            {
                // Keep a central attacker while the wings intercept moving targets.
                const FVector Lead=Hero.MoveVelocity.GetClampedToMaxSize2D(440)*.22;
                const FVector Intercept=Direction(Foe.Position,HeroPosition+Lead);
                const FVector Flank=Turn(Intercept,Foe.Flank*FMath::Min(62.f,(Dist-220)*.24f));
                if(CanStand(Foe.Position+Flank*110,44) && CanStand(Foe.Position+Flank*55,44)) Route=Flank;
            }
            float Speed = Boss ? 310+Level*16 : Heavy ? 198 : Spitter ? 252 : 378;
            if (!Boss && !Narrow && Clear && Dist<620)
                Speed *= Heavy ? .92f : Spitter ? 1.f : (Foe.Flank ? 1.06f : .94f);
            Foe.Aim = Route;
            Foe.Position = Slide(Foe.Position, Route*(Speed*Delta), Boss ? 75 : 44);
            SetMotion(Foe.Body,1,Heavy ? .81f : Boss ? 1.f : Spitter ? .91f : 1.18f);
        }
        if (Foe.Body.Actor)
        {
            FRotator Heading=Foe.Body.Actor->GetActorRotation();
            if (!Foe.Aim.IsNearlyZero())
            {
                FRotator Pose=Foe.Aim.Rotation();
                Pose.Pitch=Foe.Flinch*(Heavy || Boss ? 34 : 78) +
                    (Foe.Phase>0 ? (Spitter ? 9 : Heavy ? 6 : -5) : Foe.RushLeft>0 ? -11 : 0);
                Heading=FMath::RInterpTo(Heading,Pose,Delta,16);
            }
            Foe.Body.Actor->SetActorLocationAndRotation(Foe.Position,Heading);
        }
        if (Foe.Type == 4) UpdateChargeMark(Foe);
    }
    ResolveCrowd();
    if(FastProfile) DenCrowdResolution(NearbyCount);
}

void AGoblinDenMode::DamageEnemy(FDenFoe& Foe,float Amount,bool Heavy,bool Hex)
{
    if(Foe.Health<=0) return;
    if (Hex)
    {
        if (Foe.HexTime > 0)
        {
            Foe.HexTime = 0;
            Amount *= 1.52f;
            Heavy = true;
            Burst(Foe.Position+FVector(0,0,80),TEXT("Cold"),12,290);
        }
        else
        {
            Foe.HexTime = 3.8f;
            Burst(Foe.Position+FVector(0,0,85),TEXT("Cold"),5,135);
        }
    }
    Foe.Flinch=Heavy ? .19f : .113f;
    const float Applied = Amount * ((Foe.Type == 3 || Foe.Type == 4) && Foe.Recovery>0 ? 1.35f : 1.f);
    Foe.Health -= Applied;
    if (Amount < 5000) Pop(Foe.Position+FVector(0,0,Foe.Type == 3 ? 215 : 148),
        FString::Printf(TEXT("%d"),FMath::Max(1,FMath::RoundToInt(Applied))),
        Heavy ? FLinearColor(.98f,.70f,.31f) : FLinearColor(.95f,.91f,.82f), Heavy ? 1.3f : 1.f, .8f);
    Fury = FMath::Min(100.f,Fury+(Foe.Type == 3 ? 9 : Heavy ? 13 : 10));
    Sound(TEXT("hit"),Foe.Position,Heavy ? 1.f : .74f);
    Burst(Foe.Position+FVector(0,0,Foe.Type == 3 ? 120 : 75),TEXT("Blood"),Foe.Type == 3 ? 14 : 9,295);
    Shake = FMath::Max(Shake,Heavy ? 12.f : 0.f);
    HitStop = FMath::Max(HitStop, Heavy ? .027f : 0.f);
    HitPose(Foe,Heavy);
    if (Heavy) Rumble(.55f,TEXT("Hit"));
    if (Foe.Health>0)
    {
        Foe.Alert = true;
        if (Heavy && Foe.Type != 3 && Foe.BraceTime<=0)
        {
            if(Foe.Seal.IsValid()) Foe.Seal->SetVisibility(false);
            Foe.Phase = Foe.RushLeft = 0;
            Foe.Recovery = FMath::Max(Foe.Recovery,Foe.Type==2 ? .34f : .43f);
            Foe.BraceTime = 1.24f;
            Performers.FindChecked(Foe.Body.Actor).Gesture=EGesture::None;
            if(Foe.Type!=5) SetMotion(Foe.Body,0);
            Burst(Foe.Position+FVector(0,0,103),TEXT("Spark"),6,170);
        }
        return;
    }
    if(Foe.InRush) --RushAlive;
    if(IsExpedition()) ++Gold;
    ++Fallen; // Floor-local reinforcement trigger.
    ++RunSlain;
    ++Streak;
    StreakClock = 6.f;
    TopStreak = FMath::Max(TopStreak,Streak);
    const int32 Worth[] = {90,140,220,2500,320,260};
    const int32 Gained = FMath::RoundToInt(Worth[FMath::Clamp(Foe.Type,0,5)]*(1.f+FMath::Min(3.f,(Streak-1)*.25f)));
    RunScore += Gained;
    TopScore = FMath::Max(TopScore,RunScore);
    if (Streak >= 2) Pop(Foe.Position+FVector(0,0,190),FString::Printf(TEXT("%d CHAIN   +%d"),Streak,Gained),FLinearColor(.98f,.70f,.31f),1.12f,.95f);
    if (Streak == 5) SendNotice(TEXT("RELENTLESS   /   five in a row"),2.2f);
    else if (Streak == 10) SendNotice(TEXT("SLAUGHTER   /   ten in a row"),2.2f);
    else if (Streak == 20) SendNotice(TEXT("UNSTOPPABLE   /   twenty in a row"),2.2f);
    Rumble(Foe.Type == 3 ? 1.f : .45f, TEXT("Kill"));
    Shake = FMath::Max(Shake,Foe.Type == 3 ? 18.f : 0.f);
    HitStop = FMath::Max(HitStop, Foe.Type == 3 ? .065f : 0.f);
    // Collision and rewards end on this frame. Rehearse retires the visual after landing.
    Sound(TEXT("death"),Foe.Position,.65f);
    if (Foe.Type != 3) return;
    BossDefeated = true;
    DropActor = Prop(TEXT("Crystal"),TEXT("Gold"),Foe.Position+FVector(0,0,78),FVector(59,59,125));
    Lamp(DropActor,Foe.Position+FVector(0,0,100),FLinearColor(.94,.44,.12),1550,440);
    if (FireGate) Lamp(FireGate,Center(Layout->Exit)+FVector(0,0,130),FLinearColor(1,.36,.08),1850,660);
    SendNotice(TEXT("Guardian fallen  /  Collect the artifact and return to the hall"));
}

void AGoblinDenMode::DamageNest(FDenNest& Nest,float Amount,bool Heavy)
{
    const bool Exposed = Nest.Exposed > 0;
    const float Applied = Amount * (Exposed ? 1.64f : .78f);
    Nest.Health -= Applied;
    if (Amount < 5000) Pop(Nest.Center+FVector(0,0,170),FString::Printf(TEXT("%d"),FMath::Max(1,FMath::RoundToInt(Applied))),
        Exposed ? FLinearColor(.98f,.70f,.31f) : FLinearColor(.95f,.91f,.82f), Exposed ? 1.3f : 1.f, .8f);
    Nest.Flinch = .15f;
    if (Exposed && Heavy)
    {
        Nest.Exposed = 0;
        Nest.Spawn = FMath::Max(Nest.Spawn,3.4f);
        Burst(Nest.Center+FVector(0,0,102),TEXT("Blood"),14,305);
    }
    Burst(Nest.Center+FVector(0,0,87),Exposed ? TEXT("Blood") : TEXT("Dust"),8,230);
    Sound(TEXT("hit"),Nest.Center,Exposed ? .88f : .65f);
    HitStop = FMath::Max(HitStop,Exposed && Heavy ? .022f : 0.f);
    if (Nest.Health>0) return;
    StartCollapse(Nest);
    if (Nest.Light) Nest.Light->SetIntensity(0);
    Sound(TEXT("nest_collapse"),Nest.Center);
    Burst(Nest.Center+FVector(0,0,80),TEXT("Blood"),17,420);
    Burst(Nest.Center+FVector(0,0,65),TEXT("Dust"),13,340);
    Fury = FMath::Min(100.f,Fury+20);
    CheckGate();
}

void AGoblinDenMode::UpdateChargeMark(FDenFoe& Foe)
{
    const bool Show = Foe.Health > 0 && Foe.Phase > 0 && Foe.RushLeft > 0 && Foe.Body.Actor && Shapes.Contains(TEXT("EmberLane"));
    if (!Show)
    {
        for (UStaticMeshComponent* Mark : Foe.Lane) if (Mark) Mark->SetVisibility(false);
        return;
    }
    float Length = 0;
    while (Length < Foe.RushLeft && CanStand(Foe.Position + Foe.Aim * (Length + 20.f), 55)) Length += 20.f;
    Length = FMath::Min(Length, Foe.RushLeft);
    const int32 Need = FMath::Clamp(FMath::CeilToInt(Length / 159.f), 1, 12);
    const float Span = Length / Need;
    while (Foe.Lane.Num() < Need)
        Foe.Lane.Add(Piece(Foe.Body.Actor, TEXT("EmberLane"), NAME_None, Foe.Position, FVector(100), FRotator::ZeroRotator, false));
    for (int32 Index = 0; Index < Foe.Lane.Num(); ++Index)
    {
        UStaticMeshComponent* Mark = Foe.Lane[Index];
        if (!Mark) continue;
        Mark->SetAbsolute(true, true, true);
        if (Index >= Need) { Mark->SetVisibility(false); continue; }
        Mark->SetVisibility(true);
        Mark->SetWorldLocation(Foe.Position + Foe.Aim * (Index * Span) + FVector(0, 0, 5));
        Mark->SetWorldRotation(Foe.Aim.Rotation());
        // Keep the bounds locked while a pulse travels along the projected path.
        const float Wave = FMath::Pow(FMath::Max(0.f,FMath::Cos(Clock*12.f-Index*1.3f)),4.f);
        Mark->SetWorldScale3D(FVector(Span/107.f,.93f+.07f*Wave,1.f+.52f*Wave));
    }
}

void AGoblinDenMode::Hurt(float Amount, FVector Source, FName DamageSource)
{
    if(Screen!=1) return;
    if(CryptGod) return;   // -CryptGod: visual QA captures only
    if (Invulnerable>0)
    {
        if (DashTime>0 && !DodgeRewarded)
        {
            DodgeRewarded = true;
            Fury = FMath::Min(100.f,Fury+18);
            CounterTime=1.45f;
            Burst(HeroPosition+FVector(0,0,56),TEXT("Spark"),12,300);
            Sound(TEXT("shield_skill"),HeroPosition,.47f);
        }
        return;
    }
    if (ClassIndex == 0 && ImpactPending && Strike == 2 &&
        FVector::DotProduct(StrikeAim,Direction(HeroPosition,Source)) > .35f)
    {
        if(AttackPhase<=.115f)
        {
            CounterTime=1.45f;
            Fury=FMath::Min(100.f,Fury+22);
            Invulnerable=.23f;
            Sound(TEXT("shield_skill"),HeroPosition);
            Burst(HeroPosition+StrikeAim*74+FVector(0,0,90),TEXT("Spark"),21,390);
            Shake=FMath::Min(20.f, Shake+8.f);
            HitStop=.035f;
            Rumble(.6f,TEXT("Parry"));
            return;
        }
        Amount *= .25f;
        Sound(TEXT("hit"),HeroPosition,.86f);
        Burst(HeroPosition+StrikeAim*63+FVector(0,0,101),TEXT("Spark"),11,290);
    }
    const float HealthBefore = Health;
    Health = FMath::Max(0.f, Health-Amount*((Relics&(1<<3)) ? .78f : 1.f));
    Pop(HeroPosition+FVector(0,0,175),FString::Printf(TEXT("-%d"),FMath::Max(1,FMath::RoundToInt(HealthBefore-Health))),FLinearColor(.93f,.14f,.11f),1.15f,.9f);
    HurtMark = .9f;
    HurtFrom = Source;
    Streak = 0;
    StreakClock = 0;
    Invulnerable = .38f;
    DamagePulse = .38f;
    Shake = 20;
    Sound(TEXT("hurt"), HeroPosition,.87f);
    Rumble(.95f,TEXT("Hurt"));
    Burst(HeroPosition+FVector(0,0,80),TEXT("Blood"),14,340);
    Champion.Side=FVector::CrossProduct(Facing,Direction(HeroPosition,Source)).Z>0 ? 1 : -1;
    Champion.Hit=.34f;
    Champion.Force=FMath::Clamp(Amount/22.f,.52f,1.16f);
    if(Health<=0)
    {
        Screen=6;
        Fate = DamageSource.ToString();
        Champion.Death=0;
        Champion.Duration=ClassIndex==0 ? 1.25f : ClassIndex==1 ? .91f : 1.08f;
        // Pick a clear landing arc away from the impact, including near a wall.
        const FVector Away=Direction(Source,HeroPosition);
        FVector BestDir=Away.IsNearlyZero() ? -Facing : Away;
        float BestClear=-100;
        for(float Angle : {0.f,38.f,-38.f,78.f,-78.f,115.f,-115.f,180.f})
        {
            const FVector Ray=Turn(Away.IsNearlyZero() ? -Facing : Away,Angle);
            const float Clear=OpenFraction(HeroPosition,HeroPosition+Ray*255)*255-FMath::Abs(Angle)*.51f;
            if(Clear>BestClear) { BestClear=Clear; BestDir=Ray; }
        }
        Champion.Anchor=HeroPosition+BestDir*86;
        Champion.Heading=Hero.Actor->GetActorRotation();
        if(Hero.Posed) Champion.Captured=Hero.Posed->BoneSpaceTransforms;
        Hero.MoveVelocity=FVector::ZeroVector;
        CounterTime=DashTime=0;
        CounterStrike=false;
        FuryAge=-1;
        Sound(TEXT("death"),HeroPosition,.81f);
    }
}

void AGoblinDenMode::MakeBolt(FVector Origin,FVector Dir,float Damage,bool Hostile,float Speed,int32 Style,int32 Pierce,bool Heavy,bool Hex,FName DamageSource)
{
    const bool Arrow = Style == 2 || Style == 4;
    const float Height = Style==4 ? 51.f : 88.f;
    const FName Color = Style==4 ? TEXT("OldSteel") : Hostile ? TEXT("BloodGlow") : Style==3 ? TEXT("Cold") : TEXT("Ivory");
    FDenBolt B;
    B.DamageSource=DamageSource;
    // Keep the collision sweep at the champion, even against point-blank targets.
    const bool Thorn = Style==2 && Crescent && HeldFlight;
    const FVector At = Thorn ? FVector(Origin.X,Origin.Y,FlightOrigin.Z) : Origin+FVector(0,0,Height);
    B.Actor = Group(Arrow ? TEXT("Fletched projectile") : TEXT("Spell projectile"),At);
    if (Thorn)
    {
        Piece(B.Actor,TEXT("ThornFlight"),NAME_None,FlightOrigin,FVector(100*Hero.RigScale),Dir.Rotation(),false);
    }
    else if (Arrow)
    {
        Piece(B.Actor,TEXT("Block"),TEXT("Timber"),At-Dir*19,FVector(103,4,4),Dir.Rotation(),false);
        Piece(B.Actor,TEXT("ForgedSpike"),Color,At+Dir*25,FVector(11,9,26),
            FRotator(-90,Dir.Rotation().Yaw,0),false);
        Piece(B.Actor,TEXT("Block"),Heavy ? TEXT("Gold") : TEXT("Ivory"),At-Dir*63,
            FVector(26,Heavy ? 6 : 4,10),Dir.Rotation(),false);
    }
    else
    {
        Piece(B.Actor,TEXT("Membrane"),Color,At-Dir*23,Heavy ? FVector(16,21,116) : FVector(17,20,76),
            FRotator(-90,Dir.Rotation().Yaw,0),false);
        Piece(B.Actor,TEXT("Orb"),Hostile ? TEXT("Blood") : TEXT("OldSteel"),At+Dir*8,
            FVector(23,14,16),Dir.Rotation(),false);
    }
    B.Velocity = Dir*Speed;
    B.Damage = Damage;
    B.Hostile = Hostile;
    B.Heavy = Heavy;
    B.Hex = Hex;
    B.Pierce = Pierce;
    B.Life = Style==4 ? .218f : 1.65f;
    B.HitRadius = Style==4 ? 25.f : 56.f;
    Bolts.Add(MoveTemp(B));
}

void AGoblinDenMode::UpdateBolts(float Delta)
{
    for (int32 I=Bolts.Num()-1;I>=0;I--)
    {
        FDenBolt& B = Bolts[I];
        const FVector A = B.Actor->GetActorLocation();
        const FVector Travel = B.Velocity*FMath::Min(Delta,B.Life);
        const float Open = OpenFraction(A,A+Travel);
        const FVector Where = A+Travel*Open;
        B.Actor->SetActorLocation(Where);
        B.Life -= Delta;
        bool Spent = false;
        if (B.Hostile && FMath::PointDistToSegment(HeroPosition+FVector(0,0,Where.Z),A,Where)<B.HitRadius
            && OpenFraction(A,HeroPosition)>=1.f)
        { Hurt(B.Damage,A,B.DamageSource); Spent = true; }
        if (!B.Hostile)
        {
            const auto Contact = [&](FVector Target,float Radius)
            {
                Target.Z = A.Z;
                if (OpenFraction(A,Target)<1.f) return TNumericLimits<float>::Max();
                const FVector Path = Where-A;
                const float Length = Path.Size();
                if (Length < UE_SMALL_NUMBER) return TNumericLimits<float>::Max();
                const FVector Along = Path/Length;
                const FVector Offset = Target-A;
                const float Projection = FVector::DotProduct(Along,Offset);
                const float LateralSquared = (Offset-Along*Projection).SizeSquared();
                if (LateralSquared>Radius*Radius) return TNumericLimits<float>::Max();
                const float HalfChord = FMath::Sqrt(Radius*Radius-LateralSquared);
                const float Entry = Projection-HalfChord;
                return Projection+HalfChord>=0.f && Entry<=Length ? FMath::Max(0.f,Entry) : TNumericLimits<float>::Max();
            };
            while (!Spent)
            {
                float Best = TNumericLimits<float>::Max();
                int32 HitFoe = INDEX_NONE, HitNest = INDEX_NONE;
                for (int32 Index=0; Index<Foes.Num(); ++Index)
                {
                    const FDenFoe& Foe = Foes[Index];
                    if (Foe.Health<=0 || B.HitFoes.Contains(Index)) continue;
                    const float Time = Contact(Foe.Position,Foe.Type == 3 ? 112.f : Foe.Type == 4 ? 81.f : 63.f);
                    if (Time<Best) { Best = Time; HitFoe = Index; }
                }
                for (int32 Index=0; Index<Nests.Num(); ++Index)
                {
                    const FDenNest& Nest = Nests[Index];
                    if (Nest.Health<=0) continue;
                    const float Time = Contact(Nest.Center,105.f);
                    if (Time<Best) { Best = Time; HitNest = Index; }
                }
                if (HitNest!=INDEX_NONE) { DamageNest(Nests[HitNest],B.Damage,B.Heavy); Spent = true; }
                else if (HitFoe!=INDEX_NONE)
                {
                    auto& Victim=Foes[HitFoe];
                    const bool Chain=B.Hex && B.Heavy && Victim.HexTime>0;
                    DamageEnemy(Victim,B.Damage,B.Heavy,B.Hex);
                    if(B.Heavy && !B.Hex) PushFoe(Victim,Travel.GetSafeNormal2D()*730);
                    if(Chain)
                    {
                        float BestGap=345;
                        FDenFoe* Next=nullptr;
                        for(auto& Other:Foes)
                        {
                            const float Gap=Distance(Victim.Position,Other.Position);
                            if(&Other!=&Victim && Other.Health>0 && Gap<BestGap && OpenFraction(Victim.Position,Other.Position)>=1)
                            { BestGap=Gap; Next=&Other; }
                        }
                        if(Next)
                        {
                            for(int32 K=1;K<10;++K) Burst(FMath::Lerp(Victim.Position,Next->Position,K*.1f)+FVector(0,0,80),TEXT("Cold"),2,65);
                            DamageEnemy(*Next,B.Damage*.67f,false,true);
                        }
                    }
                    B.HitFoes.Add(HitFoe);
                    B.Damage *= .80f;
                    Spent = B.Pierce-- <= 0;
                }
                else break;
            }
        }
        if (Open<1.f && !Spent) Burst(Where,B.Hostile ? TEXT("Dust") : TEXT("Spark"),4,130);
        if (Spent || Open<1.f || B.Life<=0) { B.Actor->Destroy(); Bolts.RemoveAtSwap(I); }
    }
}

int32 AGoblinDenMode::NearPortal() const
{
    for(int32 I=0;I<5;I++) if(Distance(HeroPosition,Portal(I))<(I==4 ? 150 : I==3 ? 117 : 253)) return I;
    return -1;
}

void AGoblinDenMode::UsePortal()
{
    const int32 I=NearPortal();
    if(I<0) return;
    if(I==4) { EnterGauntlet(); return; }
    if(I==3)
    {
        if(Lit==2 && HasSeal(2))
        {
            Sound(TEXT("oath_fury"),HeroPosition);
            Screen=5; Save(true);
        }
        else SendNotice(TEXT("The final seal awaits the Ember Star"),2);
        return;
    }
    if(I<=Lit)
    {
        if(HasSeal(I) && Checkpoints[I]==4) Checkpoints[I]=0;
        Sound(TEXT("stairs"),HeroPosition);
        LoadStage(I,false);
        SendNotice(TEXT("Find both keys   /   TAB for the atlas"),4);
        return;
    }
    if(I!=Lit+1 || !HasSeal(Lit))
    {
        SendNotice(FString(TEXT("Sealed   /   Requires the "))+Artifact(I-1),2);
        return;
    }
    ++Lit;
    const FVector Here=HeroPosition;
    LoadStage(Lit,false,true);
    HeroPosition=Here;
    Hero.Actor->SetActorLocation(Here);
    if(GearActor) GearActor->SetActorLocation(Here);
    Save();
    Sound(TEXT("oath_fury"),Here);
    Burst(Portal(I)+FVector(0,40,158),TEXT("Spark"),38,335);
    SendNotice(FString(StageName(I))+TEXT("   /   Portal awakened"),2.5f);
}

void AGoblinDenMode::Interact()
{
    const int Find=NearbyFind();
    if(Find!=INDEX_NONE) { ClaimFind(Find); return; }
    if (!SecretOpen && Distance(HeroPosition,Center(Layout->Secret))<385)
    {
        SecretOpen = true; FlowOrigin = FIntPoint(-1,-1);
        if (SecretActor) SecretActor->Destroy();
        Sound(TEXT("stairs"),HeroPosition);
        SendNotice(TEXT("A hidden chamber opens"));
        return;
    }
    if (SecretOpen && !CacheOpen && Distance(HeroPosition,Center(Layout->Cache))<225)
    {
        CacheOpen = true;
        Burst(Center(Layout->Cache)+FVector(0,0,75),TEXT("Gold"),24,300);
        if (ChestActor) ChestActor->SetActorRotation(FRotator(-12,0,0));
        CollectRelic(Level*2);
        return;
    }
    if (!OathLit && Distance(HeroPosition,Center(Layout->Oath))<208)
    {
        OathLit = true; OathPower = 45;
        Fury = 100;
        SendNotice(TEXT("Oath fire lit  /  Full Fury, quicker skills for 45 seconds"));
        Ring(Center(Layout->Oath), 216, TEXT("Gold"),.52f);
        Sound(TEXT("oath_fury"),HeroPosition,.73f);
    }
}

void AGoblinDenMode::CollectRelic(int32 Slot)
{
    if (Relics & (1<<Slot)) { SendNotice(TEXT("Relic already claimed")); return; }
    const float Old = MaxHealth;
    Relics |= 1<<Slot;
    MaxHealth = ClassHealth[ClassIndex] + 12 * FMath::CountBits(static_cast<uint64>(Relics & 0b011001));
    Health = FMath::Min(MaxHealth,Health+(MaxHealth-Old)+15);
    UpdateGear();
    SendNotice((Slot%2 ? FString(Artifact(Level))+TEXT(" claimed   /   ") : FString(TEXT("Relic attuned  /  ")))+RelicName(ClassIndex,Slot),5.5f);
    Sound(TEXT("coin"),HeroPosition);
    Save();
}

void AGoblinDenMode::Save(bool Complete)
{
    if(Trailer || FParse::Param(FCommandLine::Get(),TEXT("ExpeditionQA")) || FParse::Param(FCommandLine::Get(),TEXT("MotionQA"))) return;
    if (!Saved) Saved = Cast<UDenRunSave>(UGameplayStatics::CreateSaveGameObject(UDenRunSave::StaticClass()));
    // Stage stores the highest awakened gate, including while revisiting a dungeon.
    Saved->Checkpoints=Checkpoints;
    Saved->Stage = Lit;
    Saved->Champion = ClassIndex;
    Saved->Relics = Relics;
    Saved->Complete = Complete;
    Saved->TopScore = FMath::Max(Saved->TopScore,RunScore);
    Saved->RunScore = RunScore;
    Saved->RunSlain = RunSlain;
    Saved->TopStreak = TopStreak;
    Saved->RunTime = RunTime;
    FoundSave = UGameplayStatics::SaveGameToSlot(Saved,SaveSlot,0) && !Complete;
}

void AGoblinDenMode::Pop(const FVector& World, const FString& Text, FLinearColor Color, float Scale, float Life)
{
    if (!ShowPops || Text.IsEmpty()) return;
    if (Pops.Num() >= 40) Pops.RemoveAt(0);
    // Deterministic jitter, independent of the art stream used for layout.
    PopSeed = PopSeed*1664525u+1013904223u;
    const float J = ((PopSeed>>16)&0xFFFF)/65535.f-.5f;
    PopSeed = PopSeed*1664525u+1013904223u;
    const float K = ((PopSeed>>16)&0xFFFF)/65535.f-.5f;
    FDenPop& Entry = Pops.AddDefaulted_GetRef();
    Entry.World = World;
    Entry.Velocity = FVector(K*46,J*46,118);
    Entry.Life = Entry.Total = Life;
    Entry.Text = Text;
    Entry.Color = Color;
    Entry.Scale = Scale;
}

void AGoblinDenMode::Rumble(float Intensity, FName Tag)
{
    APlayerController* PC = GetWorld()->GetFirstPlayerController();
    if (!PC) return;
    if (!RumbleEffect)
    {
        // One runtime envelope: a short punch that rises in 40ms and settles by 300ms.
        RumbleEffect = NewObject<UForceFeedbackEffect>(this);
        RumbleEffect->Duration = .3f;
        RumbleEffect->ChannelDetails.SetNum(1);
        FForceFeedbackChannelDetails& Channel = RumbleEffect->ChannelDetails[0];
        Channel.bAffectsLeftLarge = true;
        Channel.bAffectsRightLarge = true;
        Channel.bAffectsLeftSmall = true;
        Channel.bAffectsRightSmall = true;
    }
    // Parameters carry no intensity, so scale the envelope itself per call.
    const float Peak = FMath::Clamp(Intensity,0.f,1.f);
    FRichCurve* Curve = RumbleEffect->ChannelDetails[0].Curve.GetRichCurve();
    Curve->UpdateOrAddKey(0.f,0.f);
    Curve->UpdateOrAddKey(.04f,Peak);
    Curve->UpdateOrAddKey(.15f,Peak*.55f);
    Curve->UpdateOrAddKey(.3f,0.f);
    FForceFeedbackParameters Params;
    Params.Tag = Tag;
    PC->ClientPlayForceFeedback(RumbleEffect,Params);
}

void AGoblinDenMode::SendNotice(const FString& Text,float Seconds) { Notice = Text; NoticeTime = Seconds; }

FIntPoint AGoblinDenMode::ObjectiveCell() const
{
    if (!Layout) return FIntPoint::ZeroValue;
    if (BossDefeated)
    {
        // Finale floors drop a seal. Vault clears on earlier expedition floors do not.
        if (Finale() && !HasSeal(Level) && IsValid(DropActor)) return Tile(DropActor->GetActorLocation());
        return Layout->Exit;
    }
    auto NearestFind = [&](EFindKind Kind, bool& Found)
    {
        Found = false;
        FIntPoint Best = FIntPoint::ZeroValue;
        float BestDistance = 1.e12f;
        for (const FDenFind& Find : Finds)
            if (!Find.Taken && Find.Kind == Kind)
            {
                const float D = FVector::DistSquared2D(HeroPosition,Center(Find.Cell));
                if (D < BestDistance) { BestDistance = D; Best = Find.Cell; Found = true; }
            }
        return Best;
    };
    auto NearestNest = [&](bool& Found)
    {
        Found = false;
        FIntPoint Best = FIntPoint::ZeroValue;
        float BestDistance = 1.e12f;
        for (const FDenNest& Nest : Nests)
            if (Nest.Health > 0)
            {
                const float D = FVector::DistSquared2D(HeroPosition,Nest.Center);
                if (D < BestDistance) { BestDistance = D; Best = Tile(Nest.Center); Found = true; }
            }
        return Best;
    };
    bool Found = false;
    if (IsExpedition())
    {
        if (!GateOpen)
        {
            if (Keys < 2)
            {
                const FIntPoint Key = NearestFind(EFindKind::Key,Found);
                if (Found) return Key;
            }
            const FIntPoint Nest = NearestNest(Found);
            if (Found) return Nest;
            return Layout->Gate;
        }
        // Waves spawn in the eastern arena. Vault is the optional side treasury.
        return Layout->Boss;
    }
    if (GateOpen) return Layout->Boss;
    const FIntPoint Nest = NearestNest(Found);
    if (Found) return Nest;
    return Layout->Gate;
}

FString AGoblinDenMode::Objective() const
{
    if(Gauntlet && IsExpedition()) return TEXT("Explore the Gauntlet   /   the portal behind the start leads home");
    if(Crypt)
    {
        if(!GateOpen) return TEXT("Investigate the crypt   /   Destroy the nest 0/1");
        return SecretOpen ? TEXT("Leave through the shrine") : TEXT("Leave through the shrine   /   something stirs behind a cracked wall");
    }
    if(IsExpedition())
    {
        if(!GateOpen)
        {
            int Broken=0;
            for(const auto& N:Nests) if(N.Health<=0) ++Broken;
            return FString::Printf(TEXT("Nests %d/%d    Keys %d/2    Gold %d"),FMath::Min(Broken,NestGoal()),NestGoal(),Keys,Gold);
        }
        if(!Finale())
        {
            if(BossDefeated) return TEXT("Descend through the east gate");
            if(!RushWave) return TEXT("Enter the eastern vault");
            return FString::Printf(TEXT("Wave %d/3    Guards %d"),RushWave,RushAlive+PendingRaid);
        }
    }
    if (BossDefeated) return !HasSeal(Level) ? FString(TEXT("Collect the "))+Artifact(Level) : FString(TEXT("Return through the fire gate"));
    if (GateOpen) return TEXT("Slay the guardian");
    int32 Count = 0;
    for (const FDenNest& Nest : Nests) if (Nest.Health>0) Count++;
    return FString::Printf(TEXT("Destroy the nests   %d / %d"),Nests.Num()-Count,Nests.Num());
}

void AGoblinDenMode::Sound(const FString& Key,FVector Position,float Volume)
{
    if (USoundBase* S = Sounds.FindRef(Key))
    {
        const float Attenuation = FMath::Clamp(1.f-Distance(Position,HeroPosition)/1860.f,0.f,1.f);
        if (Attenuation > .02f)
        {
            // A deterministic pitch wobble keeps repeated hits from stacking into one mechanical tone.
            AudioSeed = AudioSeed*1664525u+1013904223u;
            const float Pitch = .955f+.09f*((AudioSeed>>16)&0xFFFF)/65535.f;
            UGameplayStatics::PlaySoundAtLocation(this,S,Position,Attenuation*Volume,Pitch);
        }
        if (Trailer && Attenuation > .02f) UE_LOG(LogTemp,Display,TEXT("TRAILERSFX %d %s %.3f"),TrailerFrame,*Key,Attenuation*Volume);
    }
}



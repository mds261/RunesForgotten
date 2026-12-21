
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "GameFramework/SaveGame.h"
#include "Components/MeshComponent.h"
#include "GoblinDen.generated.h"

class ACameraActor; class UAnimationAsset; class UAudioComponent; class UForceFeedbackEffect;
class UPointLightComponent; class UStaticMeshComponent; class UMaterialInstanceDynamic;
class USoundBase; class UStaticMesh; class UMaterialInterface;

struct FDenTrapCell { FIntPoint Cell; int32 Type; };
// A hand-placed prop on a handmade floor. Solid props stand on a value-8 cell.
struct FDenProp { FIntPoint Cell; FName Shape; float Yaw=0; float Scale=1; bool Solid=false; bool Lit=false; };
// Handmade floor zones (FDenLayout::Zones, per cell, void cells included).
namespace DenZone { enum : uint8 { None, Entrance, Courtyard, Barracks, Catacombs, Chasm, Bridge, Camp, Treasury, Cathedral }; }
struct FDenLayout
{
    TArray<uint8> Cells;
    FIntPoint Start, Gate, Boss, Exit, Secret, Cache, Oath, Crossing;
    TArray<FIntPoint> Nests;
    TArray<FDenTrapCell> Traps;
    int32 Width=27, Height=16;
    TArray<FIntPoint> Rooms;
    TArray<FIntPoint> Solids; // cells holding free-standing cover (value 8)
    // Secret reliquary door faces (+1 floor to the east, -1 to the west), the treasury vault and its door,
    // the floor cells in front of both, and the first enemy pack. Generated floors move these per run.
    int32 SecretFace=1;
    FIntPoint SecretEntry=FIntPoint(6,10), Vault=FIntPoint(2,50), VaultDoor=FIntPoint(5,50), VaultEntry=FIntPoint(6,50), FirstPack=FIntPoint(12,30);
    bool Handmade=false;
    TArray<uint8> Zones;
    TArray<FDenProp> Props;
};

// Per-floor look: stone multiplier, banner cloth, lamp, key light, fog inscatter and density scale.
struct FDenMood { FLinearColor Stone, Cloth, Lamp, Key, Fog; float Density; };

enum class EFindKind : uint8 { Gold, Key, Wall, Shrine, Waystone, Cursed, Supplies, Rations, Hoard, Mimic, Gilded };
struct FDenFind
{
    FIntPoint Cell;
    EFindKind Kind;
    AActor* Actor=nullptr;
    bool Taken=false;
};

struct FDenBody
{
    AActor* Actor = nullptr;
    UMeshComponent* Mesh = nullptr;
    int32 Motion = -1;
    float RigScale = 1.f;
    TArray<FTransform> Transition;
    float BlendLeft = 0, BlendLength = 0;
    FVector MoveVelocity = FVector::ZeroVector;
    FString Model; class UPoseableMeshComponent* Posed = nullptr;
};

struct FDenFoe
{
    FDenBody Body;
    FVector Position = FVector::ZeroVector;
    FVector Origin = FVector::ZeroVector;
    FVector Aim = FVector::ForwardVector;
    float Health = 0, Maximum = 0, Phase = 0, Recovery = 0, BraceTime = 0, HexTime = 0, RushLeft = 0;
    int32 Type = 0, Pattern = 0;
    bool Alert = false, InRush=false;
    int Flank=0;
    float Flinch = 0;
    FVector TollPoint = FVector::ZeroVector;
    TWeakObjectPtr<UStaticMeshComponent> Wings[2];
    TWeakObjectPtr<UStaticMeshComponent> Seal;
    TArray<UStaticMeshComponent*> Lane;
};

// Runes Forgotten: a light baked from the Gauntlet FBX (Blender metres and watts).
struct FGauntletLight { FVector At; FLinearColor Color; float Energy; };

struct FDenNest
{
    int32 Breed=0, PendingPack=0;
    float PackDelay=0;
    AActor* Actor = nullptr;
    UStaticMeshComponent* Heart = nullptr;
    UMaterialInstanceDynamic* Veins = nullptr;
    UPointLightComponent* Light = nullptr;
    TArray<UStaticMeshComponent*> Ribs;
    TArray<FRotator> ClosedRibs;
    FVector Center = FVector::ZeroVector;
    FVector Opening = FVector::ForwardVector;
    float Health = 0, Maximum = 0, Spawn = 0, Exposed = 0, Flinch = 0, FallTime = 0;
    bool Falling = false;
};
struct FDenTrap
{
    FVector Center = FVector::ZeroVector;
    FVector Axis = FVector::ForwardVector;
    TArray<UStaticMeshComponent*> Moving;
    UMaterialInstanceDynamic* Signal = nullptr;
    int32 Type = 0, Phase = 0;
    float Time = 0, SweepOffset = 0;
    bool Struck = false;
};
struct FDenBolt
{
    AActor* Actor = nullptr;
    FVector Velocity = FVector::ZeroVector;
    float Damage = 0, Life = 0, HitRadius = 56;
    int32 Pierce = 0;
    FName DamageSource = NAME_None;
    bool Hostile = false, Heavy = false, Hex = false;
    TSet<int32> HitFoes;
};
struct FDenMote { AActor* Actor; FVector Velocity, Spin; float Life, Total; };
// Floating combat text: a world point that rises and fades while the HUD projects it.
struct FDenPop
{
    FVector World = FVector::ZeroVector, Velocity = FVector::ZeroVector;
    float Life = 0, Total = 1;
    FString Text;
    FLinearColor Color = FLinearColor::White;
    float Scale = 1;
};
struct FDenLamp { UPointLightComponent* Light; float Power, Phase; };

UCLASS()
class UDenRunSave : public USaveGame
{
    GENERATED_BODY()
public:
    UPROPERTY() TArray<int32> Checkpoints;
    UPROPERTY() int32 Stage = 0;
    UPROPERTY() int32 Champion = 0;
    UPROPERTY() int32 Relics = 0;
    UPROPERTY() bool Complete = false;
    UPROPERTY() int32 TopScore = 0;
    UPROPERTY() int32 RunScore = 0;
    UPROPERTY() int32 RunSlain = 0;
    UPROPERTY() int32 TopStreak = 0;
    UPROPERTY() float RunTime = 0;
};

UCLASS()
class ADenHUD : public AHUD
{
    GENERATED_BODY()
public:
    virtual void DrawHUD() override;
};

UCLASS()
class AGoblinDenMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    AGoblinDenMode();
    virtual void BeginPlay() override;
    virtual void Tick(float Delta) override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    const FDenLayout* Layout = nullptr;
    FDenLayout Expedition;
    TArray<FDenFind> Finds;
    TArray<int32> Checkpoints{0,0,0};
    int32 FloorIndex=0, Gold=0, Keys=0, RushWave=0, RushAlive=0;
    int32 PendingRaid=0;
    float Arrival=0, RushClock=0, CameraScale=1, ZoomBias=0;
    bool IsExpedition() const { return Layout==&Expedition; }
    bool Finale() const { return !IsExpedition() || FloorIndex==4; }
    void PlanExpedition();
    void PlanAbbey();
    void PartitionRooms();
    int32 RunSeed=0; // rolled each time a floor is planned; moves secrets, waystones and mimics
    void DressExpedition();
    void ExpeditionTick(float Delta);
    void CheckGate();
    void ExpeditionQA();
    void FloorQA();
    const FDenMood& Mood() const;
    void StampSolids();
    FName Tinted(FName Source,const TCHAR* Key,FLinearColor Mul);
    void DressRealm(TFunctionRef<void(AActor*,FName,FName,FVector,FVector,FRotator,bool)> Put,AActor* Parent);
    int32 NearbyFind() const;
    const TCHAR* FindPrompt() const;
    const TCHAR* FloorTitle() const;
    void ClaimFind(int32 Index);
    void Pack(FIntPoint Cell,int32 Count,bool Trial=false);
    int32 NestGoal() const { return Crypt ? Nests.Num() : IsExpedition() ? 7+FloorIndex : Nests.Num(); }
    // Runes Forgotten: -ForgottenCrypt runs the isolated Forgotten Crypt vertical slice (RunesCrypt.cpp).
    bool Crypt=false;
    void PlanCrypt();
    // Runes Forgotten: the Gauntlet world (user FBX) behind the fourth hall portal (RunesGauntlet.cpp).
    bool Gauntlet=false;
    void PlanGauntlet();
    void EnterGauntlet();
    void LeaveGauntlet();
    FDenBody Hero;
    FVector HeroPosition = FVector::ZeroVector;
    FVector Facing = FVector(0,-1,0);
    TArray<FDenFoe> Foes;
    int Reinforcements=0;
    float RallyTime=0;
    void Rally(float Delta);
    struct FField { FVector P; float Wait,Life,Radius; int Kind; AActor* Visual=nullptr; };
    TArray<FField> Fields;
    float SlowTime=0, RaidTimer=0;
    int Hatch=0;
    void Field(FVector P,int Kind,float Wait,float Life,float Radius);
    void UpdateFields(float Delta);
    void GuardianCast(FDenFoe& E);
    void BreakSeam();
    TArray<FDenNest> Nests;
    int32 Level = 0, ClassIndex = 0, Screen = 0, Relics = 0, Tonics = 2, Fallen = 0;
    float Health = 100, MaxHealth = 100, Fury = 0, Skill = 0, Dash = 0, NoticeTime = 0, Clock = 0;
    // Run tally: kill chain, score and best results for the summary panels.
    int32 RunSlain = 0, RunScore = 0, Streak = 0, TopStreak = 0, TopScore = 0;
    float RunTime = 0, StreakClock = 0;
    bool GateOpen = false, SecretOpen = false, CacheOpen = false, BossDefeated = false, FoundSave = false, ConfirmNew = false;
    FString SaveSlot=TEXT("GoblinDenThreeFires");
#if !UE_BUILD_SHIPPING
    bool Regression=false;
    FKey TestPress;
#endif
    FString Notice;
    FString Fate; // what landed the killing blow, named on the death panel
    TSet<FIntPoint> Explored;

    static const TCHAR* StageName(int32 Index);
    static const TCHAR* ClassName(int32 Index);
    static const TCHAR* RelicName(int32 Class, int32 Slot);
    static FVector Center(FIntPoint Cell);
    static FIntPoint Tile(FVector Position);
    FString Objective() const;
    FIntPoint ObjectiveCell() const;

private:
    UPROPERTY() TObjectPtr<ACameraActor> View;
    UPROPERTY() TObjectPtr<UDenRunSave> Saved;
    UPROPERTY() TObjectPtr<UAudioComponent> Ambient;
    UPROPERTY() TMap<FName,TObjectPtr<UStaticMesh>> Shapes;
    UPROPERTY() TMap<FName,TObjectPtr<UMaterialInterface>> Surfaces;
    UPROPERTY() TArray<TObjectPtr<AActor>> StageActors;
    UPROPERTY() TMap<FString,TObjectPtr<USoundBase>> Sounds;
    UPROPERTY() TMap<FString,TObjectPtr<UAnimationAsset>> Animations;
    AActor* GateActor = nullptr;
    AActor* SecretActor = nullptr;
    AActor* ChestActor = nullptr;
    AActor* DropActor = nullptr;
    AActor* GearActor = nullptr;
    AActor* FireGate = nullptr;
    TArray<FDenBolt> Bolts;
    TArray<FDenTrap> Traps;
    TArray<FDenMote> Motes;
    TArray<FDenLamp> Lamps;
    TArray<int32> Flow;
    FRandomStream Art;
    FIntPoint FlowOrigin = FIntPoint(-1,-1);
    FVector CameraFocus = FVector::ZeroVector;
    FVector FollowVelocity=FVector::ZeroVector, CameraLead=FVector::ZeroVector;
    float EncounterZoom=0;
    void MotionQA();
    float AttackWait = 0, AttackPhase = 0, Invulnerable = 0, DashTime = 0, DamagePulse = 0, Shake = 0, HitStop = 0;
    float AttackBuffer = 0, ComboGrace = 0, BowDraw = 0, ShotPower = 0;
    FVector StrikeAim = FVector::ForwardVector, DodgeAim = FVector::ForwardVector, BowAim = FVector::ForwardVector;
    int32 Strike = 0, Combo = 0, QueuedStrike = 0;
    bool ImpactPending = false, OathLit = false, DrawingBow = false, DodgeRewarded = false;
    float OathPower = 0;

    void LoadStage(int32 Stage, bool InMenu, bool Hall = false);
    bool InHall = false;
    int32 Lit = 0;
    UStaticMeshComponent* Runes[3] = {};
    UStaticMeshComponent* Tides[3] = {};
    void MakeHall();
    void UsePortal();
    int32 NearPortal() const;
    static FVector Portal(int32 I) { return I==4 ? FVector(600,240,0) : I==3 ? FVector(0,165,0) : FVector((I-1)*550,-300,0); }
    static const TCHAR* Artifact(int32 I)
    {
        static const TCHAR* Names[]={TEXT("Silk Heart"),TEXT("Briar Crown"),TEXT("Ember Star")};
        return Names[FMath::Clamp(I,0,2)];
    }
    bool HasSeal(int32 I) const { return (Relics & (1<<(2*I+1)))!=0; }
    void MakeDungeon();
    void LightScene(bool InMenu);
    void Beam(AActor* Fixture, FVector At, FRotator Aim, FLinearColor Color, float Intensity);
    void UpdateCamera(float Delta, bool Snap = false);
    void PlayReel(float Delta);
    void ConfigureAssets();
    void ReadControls(float Delta);
    void Fight(float Delta);
    void UpdateEnemies(float Delta);
    void UpdateBolts(float Delta);
    void UpdateTraps(float Delta);
    void UpdateNests(float Delta);
    void ConfigureHazards();
    void MakeTrap(const FDenTrapCell& Cell);
    void MakeNest(FIntPoint Cell, FName Ground);
    void UpdateEffects(float Delta);
    void Save(bool Complete = false);
    void SendNotice(const FString& Text, float Seconds = 3.6f);
    void Sound(const FString& Key, FVector Position, float Volume = 1);
    void Pop(const FVector& World, const FString& Text, FLinearColor Color, float Scale = 1.f, float Life = .95f);
    void Rumble(float Intensity, FName Tag);
    void OnApplicationDeactivated();
    void MakeHero();
    void UpdateArmPose(float Delta);
    UStaticMeshComponent *Crescent = nullptr, *HeldFlight = nullptr, *UpperThread = nullptr, *LowerThread = nullptr;
    UStaticMeshComponent* Fists[2] = {};
    UStaticMeshComponent* Pauldrons[2] = {};
    float ArmLift = 0, Pull = 0, ReleaseAge = 1, GaitPhase = 0, DrawStart = 0, DrawTime = 0;
    FVector FlightOrigin = FVector::ZeroVector;
    void UpdateGear();
    void AddEnemy(int32 Type, FVector Position, bool Spiderling=false);
    void ResolveStrike();
    void DamageEnemy(FDenFoe& Foe, float Amount, bool Heavy = false, bool Hex = false);
    void DamageNest(FDenNest& Nest, float Amount, bool Heavy = false);
    void UpdateChargeMark(FDenFoe& Foe);
    struct FFallPiece
    {
        UStaticMeshComponent* Mesh = nullptr;
        int32 Id = -1;
        FVector Origin = FVector::ZeroVector;
        FVector Velocity = FVector::ZeroVector;
        FQuat Rot = FQuat::Identity;
    };
    TArray<FFallPiece> Falls;
    void* DropWorld = nullptr;
    void ResetFalls();
    void StartCollapse(FDenNest& Nest);
    void StepFalls(float Delta);
    void Hurt(float Amount, FVector Source, FName DamageSource);
    void MakeBolt(FVector Origin, FVector Direction, float Damage, bool Hostile, float Speed, int32 Style,
        int32 Pierce = 0, bool Heavy = false, bool Hex = false, FName DamageSource = NAME_None);
    void Interact();
    void CollectRelic(int32 Slot);
    void Ring(FVector Position, float Radius, FName Surface, float Duration);
    void StrikeArc(FVector Origin, FVector Aim, float Reach, float Angle, FName Surface);
    void Burst(FVector Position, FName Surface, int32 Count, float Force);
    void SetMotion(FDenBody& Body, int32 Motion, float PlayRate = 1.f);
    FDenBody Body(const FString& Folder, FVector Position, float Height, FName Fallback);
    AActor* Group(const FString& Label, FVector Position);
    UStaticMeshComponent* Piece(AActor* Parent, FName Shape, FName Surface, FVector At, FVector Size, FRotator Rotation = FRotator::ZeroRotator, bool Shadow = true);
    AActor* Prop(FName Shape, FName Surface, FVector At, FVector Size, FRotator Rotation = FRotator::ZeroRotator, bool Shadow = true);
    UMaterialInterface* Tint(FName Name, FLinearColor Color, float Glow = 0, float Metal = 0);
    void Lamp(AActor* Fixture, FVector At, FLinearColor Color, float Intensity, float Radius, bool Shadows = false);
    bool CanStand(FVector Position, float Radius) const;
    bool IsWalkable(FIntPoint Cell) const;
    float OpenFraction(FVector From, FVector To) const;
    FVector Slide(FVector Origin, FVector Delta, float Radius) const;
    FVector DesiredRoute(FVector From) const;
    void RebuildFlow();
    void ResolveCrowd();
    float CounterTime=0;
    bool CounterStrike=false, QuietCamera=false;
    TWeakObjectPtr<UStaticMeshComponent> CounterMark;
    // Feedback pass: floating combat text, hit direction, accessibility and rumble.
    TArray<FDenPop> Pops;
    uint32 PopSeed = 7, AudioSeed = 13;
    float HurtMark = 0, MusicLevel = .31f, MusicPitch = 1;
    FVector HurtFrom = FVector::ZeroVector;
    bool ShowPops = true, ReducedFlash = false;
    FDelegateHandle DeactivateHandle;
    UPROPERTY() TObjectPtr<UForceFeedbackEffect> RumbleEffect = nullptr;
    TArray<TWeakObjectPtr<UStaticMeshComponent>> DustColumns;
    TArray<TWeakObjectPtr<UStaticMeshComponent>> Censers;
    float LastHeading = 0, HipTurn = 0;
    bool ReverseStride = false;
    FVector FuryCenter = FVector::ZeroVector, FuryAim = FVector::ForwardVector;
    float FuryAge = -1, FuryPower = 0;
    int32 FuryBeat = 0;
    TSet<int32> Struck;
    TMap<int32,FVector> Recoil;
    TWeakObjectPtr<UStaticMeshComponent> Sigil;
    void BeginFury(float Power);
    void StepFury(float Delta);
    void PushFoe(FDenFoe& Foe, FVector Force);
    FVector SweepStep(FVector Start, FVector Travel, float Radius) const;
    void SweepLight(FVector Origin, FVector Aim, float Reach, float Angle, FName Surface, float Tilt);


    enum class EGesture : uint8 { None, Bite, Spit, Slam, Rush, Cleave, Chant, Rake };
    struct FAct
    {
        float Offset=0, Hit=0, Force=0, Side=1, Age=0, Wind=0, Follow=0, Death=-1, Duration=0;
        bool NativeFall=false, Landed=false;
        EGesture Gesture=EGesture::None;
        TArray<FTransform> Captured;
        FVector Anchor=FVector::ZeroVector;
        FRotator Heading=FRotator::ZeroRotator;
    };
    TMap<AActor*,FAct> Performers;
    FAct Champion;
    TWeakObjectPtr<class UPoseableMeshComponent> TrainRig;
    FVector FoldAngle[5]{}, FoldSpeed[5]{};
    float ShoulderLead=0;
    void BeginGesture(FDenFoe& E, EGesture Gesture, float Wind, float Follow);
    void Rehearse(float Delta);
    void HitPose(FDenFoe& E,bool Heavy);
    void HeroPose(float Delta);
    void FallHero(float Delta);
    void Cloth(float Delta);
    class UPoseableMeshComponent* DressRig(AActor* HostActor,const FString& Name);
    bool FastProfile = false;
    // Runes Forgotten slice: dressing, light rig and the diagonal art camera (yaw in degrees).
    void MakeCrypt();
    void LightCrypt();
    FVector CryptCameraOffset() const;
    void CryptQA();
    void MakeGauntlet();
    void GauntletQA();
    void MakeGauntletPortal(AActor* Hall);
    FVector GauntletPoint(double X,double Y,double Z) const;
    bool GauntletFree(FVector P) const;
    TArray<uint8> GauntletMask;
    TArray<FGauntletLight> GauntletLights;
    TArray<FString> GauntletChunks;
    int32 GauntletW = 0, GauntletH = 0;
    float GauntletRes = .25f;
    FVector2D GauntletMin = FVector2D::ZeroVector;
    FVector GauntletOffset = FVector::ZeroVector, GauntletStart = FVector::ZeroVector, GauntletExit = FVector::ZeroVector;
    float CryptYaw = 60.f;   // camera west of the hero (the crypt runs west to east), 30 degrees toward the south
    bool CryptStarted = false;
    bool CryptGod = false;   // -CryptGod: no damage, for screenshot runs
    float CryptZoom = 1.f;   // -CryptZoom=N: pull the art camera back for layout review
    bool Reel = false;
    bool Trailer = false; // -Trailer: scripted frame-by-frame capture (DenTrailer.inl)
    int32 TrailerFrame = 0;

    friend class ADenHUD;
};


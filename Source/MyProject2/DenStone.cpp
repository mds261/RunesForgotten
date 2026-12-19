
#include "GoblinDen.h"

#include "Animation/AnimationAsset.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundBase.h"

namespace
{
    constexpr float Step = 330;
    FString Content(const TCHAR* Category, const TCHAR* Asset)
    {
        return FString::Printf(TEXT("/Game/GoblinDen/%s/%s.%s"),Category,Asset,Asset);
    }
    const FLinearColor FireColor[] = {FLinearColor(.68,.29,.095),FLinearColor(.37,.66,.37),FLinearColor(1,.25,.075)};
    const FLinearColor ColdColor[] = {FLinearColor(.25,.49,.65),FLinearColor(.23,.43,.36),FLinearColor(.32,.43,.56)};
}

void AGoblinDenMode::ConfigureAssets()
{
    FAssetRegistryModule& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry"));
    Registry.Get().ScanPathsSynchronous({TEXT("/Game/GoblinDen/Art"),TEXT("/Game/GoblinDen/Combat"),TEXT("/Game/GoblinDen/Forge")});
    struct FShape { const TCHAR* Name; const TCHAR* Asset; };
    const FShape Primitives[] = {{TEXT("Block"),TEXT("Cube")},{TEXT("Orb"),TEXT("Sphere")},{TEXT("Cylinder"),TEXT("Cylinder")},{TEXT("Crystal"),TEXT("Cone")}};
    for (const FShape& Shape : Primitives)
        Shapes.Add(Shape.Name, LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"),Shape.Asset,Shape.Asset)));
    for (const TCHAR* Name : {TEXT("VaultFloor"),TEXT("BlackSlate"),TEXT("AshSlate"),TEXT("ThornSlate"),TEXT("DenTint")})
        Surfaces.Add(Name,LoadObject<UMaterialInterface>(nullptr,*Content(TEXT("Stone"),Name)));
    Tint(TEXT("Briar"),FLinearColor(.095,.72,.43),2.6f,0);
    Tint(TEXT("Rime"),FLinearColor(.22,.45,.96),1.85f,.1f);
    Tint(TEXT("GoldThread"),FLinearColor(.63,.26,.075),.62f,.27f);
    Tint(TEXT("Iron"),FLinearColor(.11,.126,.132),0,.80f);
    Tint(TEXT("Bronze"),FLinearColor(.24,.137,.057),0,.64f);
    Tint(TEXT("Chert"),FLinearColor(.041,.065,.067),0,0);
    Tint(TEXT("Ash"),FLinearColor(.095,.064,.057),0,0);
    Tint(TEXT("Timber"),FLinearColor(.087,.049,.029),0,0);
    Tint(TEXT("Moss"),FLinearColor(.044,.086,.067),0,0);
    Tint(TEXT("Blood"),FLinearColor(.22,.030,.030),0,0);
    Tint(TEXT("BloodGlow"),FLinearColor(.79,.16,.095),1.05f,0);
    Tint(TEXT("Gold"),FLinearColor(.96,.54,.21),1.3f,.46f);
    Tint(TEXT("Jade"),FLinearColor(.26,.85,.71),1.25f,0);
    Tint(TEXT("Cold"),FLinearColor(.25,.49,.65),.78f,.13f);
    Tint(TEXT("Spark"),FLinearColor(.95,.55,.29),2.15f,0);
    Tint(TEXT("Dust"),FLinearColor(.19,.161,.13),0,0);
    Tint(TEXT("Ivory"),FLinearColor(.28,.25,.20),.04f,0);
    Tint(TEXT("DarkWater"),FLinearColor(.018,.044,.049),.015f,.48f);
    Tint(TEXT("Void"),FLinearColor(.009,.014,.019),0,0);
    ConfigureHazards();
    Surfaces.Add(TEXT("OrcHide"),LoadObject<UMaterialInterface>(nullptr,*Content(TEXT("Cathedral"),TEXT("Cast_Mire"))));
    Shapes.Add(TEXT("VigilGround"),LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane")));
    for(const TCHAR* Paver : {TEXT("VigilPaver0"),TEXT("VigilPaver1"),TEXT("VigilPaver2"),TEXT("VigilRealm0"),TEXT("VigilRealm1"),TEXT("VigilRealm2")})
        Surfaces.Add(Paver,LoadObject<UMaterialInterface>(nullptr,*Content(TEXT("Cathedral"),Paver)));
    const TCHAR* Castings[] = {
        TEXT("RegentBoot"),TEXT("RegentCollar0"),TEXT("RegentCollar1"),TEXT("RegentCollar2"),TEXT("RegentCollar3"),TEXT("RegentCrest0"),TEXT("RegentCrest1"),TEXT("RegentCrest2"),TEXT("RegentCrest3"),TEXT("RegentCut"),TEXT("RegentShard"),TEXT("RegentTasset1"),TEXT("RegentTasset2"),TEXT("RegentTasset3"),TEXT("RegentThorn"),TEXT("RegentTrain0"),TEXT("RegentTrain1"),TEXT("RegentTrain2"),TEXT("RegentTrain3"),TEXT("RegentWave"),
        TEXT("VigilEye"),TEXT("VigilSaint"),TEXT("VigilThurible"),TEXT("VigilChain"),TEXT("VigilSpiral"),TEXT("VigilDust"),TEXT("VigilRiposte"),
        TEXT("ThornCrescent"), TEXT("ThornFlight"), TEXT("ArcherGripL"), TEXT("ArcherGripR"), TEXT("BladeGripL"), TEXT("BladeGripR"),
        TEXT("BladeCorselet"), TEXT("BladeGreave"), TEXT("BladeCuffL"), TEXT("BladeCuffR"), TEXT("BladeVeil"),
        TEXT("ArcherCorselet"), TEXT("ArcherGreave"), TEXT("ArcherCuffL"), TEXT("ArcherCuffR"),
        TEXT("MageCorselet"), TEXT("MageGreave"), TEXT("MageCuffL"), TEXT("MageCuffR"), TEXT("IronjawCuff"),
        TEXT("ArcherGuard"), TEXT("ArcherMantle"), TEXT("ArcherBelt"),
        TEXT("BladeGuard"), TEXT("BladeMantle"), TEXT("BladeBelt"),
        TEXT("MageGuard"), TEXT("MageMantle"), TEXT("MageBelt"),
        TEXT("Ironjaw"), TEXT("IronjawHarness"), TEXT("IronjawGuard"),
        TEXT("GateCrown"), TEXT("GateTide"), TEXT("GateRunes"), TEXT("CathedralPier"), TEXT("FloorRose"), TEXT("Lancet"), TEXT("Votive"),
        TEXT("PlatePauldron"), TEXT("LeatherPauldron"), TEXT("WardenPauldron"),
        TEXT("DiademKnight"), TEXT("DiademBlade"), TEXT("DiademArcher"), TEXT("DiademMage"),
        TEXT("DiademStalker"), TEXT("DiademSpitter"), TEXT("DiademCyclops"),
        TEXT("DiademBroodmother"), TEXT("DiademCrown"), TEXT("DiademEmber"),
        TEXT("BroodRoots"), TEXT("BroodRib"), TEXT("BroodHeart"),
        TEXT("EmberLane"), TEXT("RootSpur"),
        TEXT("VesperLamp"), TEXT("VesperFern"), TEXT("VesperDrain"), TEXT("VesperChest"),
        TEXT("AbbeyStone0"), TEXT("AbbeyStone1"), TEXT("AbbeyStone2"), TEXT("AbbeyStone3"), TEXT("AutumnDrift"), TEXT("ShaleFall"), TEXT("SunPennant"), TEXT("VesperSpoor"), TEXT("VesperDais"),
        TEXT("ChoirCoping"),TEXT("ChoirSeal"),TEXT("ChoirBier"),TEXT("ChoirThorn"),TEXT("ChoirBell"),TEXT("ChoirCantor"),TEXT("ChoirPinion0"),TEXT("ChoirPinion1")
    };
    for (const TCHAR* Name : Castings)
        if (auto* CastMesh = LoadObject<UStaticMesh>(nullptr,*Content(TEXT("Cathedral"),Name)))
            Shapes.Add(Name,CastMesh);
    for (const TCHAR* Name : {TEXT("RVBank0"), TEXT("RVBank1"), TEXT("RVDrift"), TEXT("RVFemur"), TEXT("RVTibia"), TEXT("RVValve"), TEXT("RVBower"), TEXT("RVClutch"),
        TEXT("RVBlindSkull"), TEXT("RVBlindMantle"), TEXT("RVTideFrill"), TEXT("RVTideGlands"),
        TEXT("RVCairnBrow"), TEXT("RVCairnYoke"), TEXT("RVMatronFace"), TEXT("RVMatronBrood")})
        if (auto* Part = LoadObject<UStaticMesh>(nullptr,*Content(TEXT("Rootvein"),Name)))
            Shapes.Add(Name,Part);
    for (const TCHAR* Name : {TEXT("BCWreath"), TEXT("BCYoke"), TEXT("BCGirdle"), TEXT("BCWrist"), TEXT("BCShin"),
        TEXT("LECrown"), TEXT("LEYoke"), TEXT("LEGirdle"), TEXT("LEShackle"), TEXT("LEFetter"), TEXT("LECrust")})
        if (auto* Part = LoadObject<UStaticMesh>(nullptr,*Content(TEXT("Bosses"),Name)))
            Shapes.Add(Name,Part);
    if(FastProfile)
    {
        if(auto* Shade=LoadObject<UMaterialInterface>(nullptr,*Content(TEXT("Crowd"),TEXT("M_FootprintShade"))))
            Surfaces.Add(TEXT("FootprintShade"),Shade);
        for(const TCHAR* Name:{TEXT("RVBlindSkull"),TEXT("RVBlindMantle"),TEXT("RVTideFrill"),
                               TEXT("RVTideGlands"),TEXT("RVCairnBrow"),TEXT("RVCairnYoke")})
            if(auto* Part=LoadObject<UStaticMesh>(nullptr,*Content(TEXT("Crowd"),Name)))
                Shapes.Add(FName(*(FString(TEXT("Crowd_"))+Name)),Part);
    }
    // Per-dungeon architecture: Thornveil (TV) and Cinder Orchard (CE) kits and stone.
    for (const TCHAR* Name : {TEXT("TVBriarFall0"), TEXT("TVBriarFall1"), TEXT("TVCrown"), TEXT("TVSnag"), TEXT("TVPierWrap"),
        TEXT("CESeam0"), TEXT("CESeam1"), TEXT("CERafter"), TEXT("CETree"), TEXT("CEPierCollar"),
        TEXT("OathBrazier"), TEXT("TVNestRoots"), TEXT("TVNestRib"), TEXT("TVNestHeart"),
        TEXT("CENestBase"), TEXT("CENestRib"), TEXT("CENestHeart"), TEXT("TVElder"), TEXT("CEChimney")})
        if (auto* Part = LoadObject<UStaticMesh>(nullptr,*Content(TEXT("Depths"),Name)))
            Shapes.Add(Name,Part);
    // Modular reliefs and props share the scan materials with the realm kits.
    for(const TCHAR* Name:{TEXT("CloisterBays"),TEXT("ThornPalisade"),TEXT("KilnVents"),TEXT("VaultSpring"),TEXT("Cooperage"),TEXT("PilgrimHoard")})
        if(auto* Part=LoadObject<UStaticMesh>(nullptr,*Content(TEXT("Passages"),Name)))
            Shapes.Add(Name,Part);
    // Expedition set dressing and its materials (tinted per floor in DressRealm).
    for (const TCHAR* Name : {TEXT("PCrate"),TEXT("PBarrel"),TEXT("PUrn"),TEXT("PBones"),TEXT("PColumn"),TEXT("PBrazier"),TEXT("PBanner"),
        TEXT("PSarcophagus"),TEXT("PPew"),TEXT("PForge"),TEXT("PCart"),TEXT("PCottage"),TEXT("PStones"),TEXT("PMushroom"),TEXT("PWell"),
        TEXT("PObelisk"),TEXT("PLavaRun"),TEXT("PPool"),TEXT("PArbor"),TEXT("PThrone"),TEXT("PFurnace")})
        if (auto* Part = LoadObject<UStaticMesh>(nullptr,*Content(TEXT("Realm"),Name)))
            Shapes.Add(Name,Part);
    if(UStaticMesh* Cooperage=Shapes.FindRef(TEXT("Cooperage"))) Shapes.Add(TEXT("PBarrel"),Cooperage);
    // Forgotten Abbey showcase props (Tools/Blender/abbey_props.py).
    for (const TCHAR* Name : {TEXT("PTent"),TEXT("PCage"),TEXT("PRack"),TEXT("PBunk"),TEXT("PGold"),TEXT("PChains"),TEXT("PPlank"),TEXT("PGateRuin"),
        TEXT("PGlass"),TEXT("PCampfire"),TEXT("PArmour"),TEXT("PFountain"),TEXT("PFall"),TEXT("PStatue"),TEXT("PAltar")})
        if (auto* Part = LoadObject<UStaticMesh>(nullptr,*Content(TEXT("Abbey"),Name)))
            Shapes.Add(Name,Part);
    // Poly Haven CC0 furniture (Tools/Unreal/import_polyhaven.py).
    for (const TCHAR* Name : {TEXT("PHCrate"),TEXT("PHBucket"),TEXT("PHCandle"),TEXT("PHLantern"),TEXT("PHCabinet")})
        if (auto* Part = LoadObject<UStaticMesh>(nullptr,*Content(TEXT("PolyHaven"),Name)))
            Shapes.Add(Name,Part);
    if(UStaticMesh* Treasure=Shapes.FindRef(TEXT("PilgrimHoard"))) Shapes.Add(TEXT("PGold"),Treasure);
    if (auto* Mat = LoadObject<UMaterialInterface>(nullptr,*Content(TEXT("Abbey"),TEXT("MI_AbbeyWater"))))
        Surfaces.Add(TEXT("MI_AbbeyWater"),Mat);
    for (const TCHAR* Name : {TEXT("MI_PStone"), TEXT("MI_PCloth"), TEXT("MI_PWater")})
        if (auto* Mat = LoadObject<UMaterialInterface>(nullptr,*Content(TEXT("Realm"),Name)))
            Surfaces.Add(Name,Mat);
    for (const TCHAR* Name : {TEXT("MI_TVWall"), TEXT("MI_TVFloor"), TEXT("MI_CEWall"), TEXT("MI_CEFloor")})
        if (auto* Mat = LoadObject<UMaterialInterface>(nullptr,*Content(TEXT("Depths"),Name)))
            Surfaces.Add(Name,Mat);
    for (const TCHAR* Name : {TEXT("MI_Grotto"), TEXT("MI_Obsidian"), TEXT("MI_Chitin"), TEXT("MI_Amber"), TEXT("MI_Peat")})
        if (auto* Mat = LoadObject<UMaterialInterface>(nullptr,*Content(TEXT("Rootvein"),Name)))
            Surfaces.Add(Name,Mat);
    for (const TCHAR* Key : {TEXT("hit"),TEXT("swing"),TEXT("bow"),TEXT("magic"),TEXT("hurt"),TEXT("dodge"),TEXT("coin"),
         TEXT("potion"),TEXT("boss"),TEXT("death"),TEXT("stairs"),TEXT("nest_collapse"),TEXT("shield_skill"),TEXT("shadow_skill"),
         TEXT("fan_skill"),TEXT("frost_skill"),TEXT("oath_fury"),TEXT("music_descent"),TEXT("music_thornveil"),TEXT("music_woodland")})
        if (USoundBase* Audio = LoadObject<USoundBase>(nullptr,*Content(TEXT("Audio"),Key))) Sounds.Add(Key,Audio);
    Sounds.Add(TEXT("trap_wind"),Sounds.FindRef(TEXT("bow")));
    Sounds.Add(TEXT("trap_release"),Sounds.FindRef(TEXT("hit")));
    Sounds.Add(TEXT("nest_open"),Sounds.FindRef(TEXT("nest_collapse")));
}

UMaterialInterface* AGoblinDenMode::Tint(FName Name,FLinearColor Color,float Glow,float Metal)
{
    if (UMaterialInterface* Base = Surfaces.FindRef(TEXT("DenTint")))
    {
        UMaterialInstanceDynamic* Mat = UMaterialInstanceDynamic::Create(Base,this);
        Mat->SetVectorParameterValue(TEXT("Color"),Color);
        Mat->SetVectorParameterValue(TEXT("Emissive"),Color*Glow);
        Mat->SetScalarParameterValue(TEXT("Roughness"),Metal>.25f ? .35f : .72f);
        Mat->SetScalarParameterValue(TEXT("Metallic"),Metal);
        Surfaces.Add(Name,Mat);
        return Mat;
    }
    return nullptr;
}

AActor* AGoblinDenMode::Group(const FString& Label,FVector Position)
{
    AActor* Actor = GetWorld()->SpawnActor<AActor>();
    USceneComponent* Root = NewObject<USceneComponent>(Actor);
    Actor->AddInstanceComponent(Root);
    Actor->SetRootComponent(Root);
    Root->RegisterComponent();
    Actor->SetActorLocation(Position);
#if WITH_EDITOR
    Actor->SetActorLabel(Label,false);
#endif
    StageActors.Add(Actor);
    return Actor;
}

UStaticMeshComponent* AGoblinDenMode::Piece(AActor* Parent,FName Shape,FName Surface,FVector At,FVector Size,FRotator Rotation,bool Shadow)
{
    UStaticMeshComponent* Mesh = NewObject<UStaticMeshComponent>(Parent);
    Parent->AddInstanceComponent(Mesh);
    Mesh->SetupAttachment(Parent->GetRootComponent());
    Mesh->SetStaticMesh(Shapes.FindRef(Shape));
    if (UMaterialInterface* Mat = Surfaces.FindRef(Surface)) Mesh->SetMaterial(0,Mat);
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Mesh->SetGenerateOverlapEvents(false);
    Mesh->SetCastShadow(Shadow);
    Mesh->RegisterComponent();
    Mesh->SetWorldLocationAndRotation(At,Rotation);
    Mesh->SetWorldScale3D(Size/100);
    return Mesh;
}

AActor* AGoblinDenMode::Prop(FName Shape,FName Surface,FVector At,FVector Size,FRotator Rotation,bool Shadow)
{
    AActor* Actor = Group(Surface.ToString(), At);
    Piece(Actor,Shape,Surface,At,Size,Rotation,Shadow);
    return Actor;
}

void AGoblinDenMode::Lamp(AActor* Fixture,FVector At,FLinearColor Color,float Intensity,float Radius,bool Shadows)
{
    UPointLightComponent* Light = NewObject<UPointLightComponent>(Fixture);
    Fixture->AddInstanceComponent(Light);
    Light->SetupAttachment(Fixture->GetRootComponent());
    Light->SetMobility(EComponentMobility::Movable);
    Light->SetLightColor(Color);
    Light->SetIntensity(Intensity);
    Light->SetAttenuationRadius(Radius);
    Light->SetCastShadows(Shadows);
    Light->RegisterComponent();
    Light->SetWorldLocation(At);
    Lamps.Add({Light,Intensity,(float)Art.FRandRange(0,18)});
}

void AGoblinDenMode::Beam(AActor* Fixture, FVector At, FRotator Aim, FLinearColor Color, float Intensity)
{
    USpotLightComponent* Spot = NewObject<USpotLightComponent>(Fixture);
    Fixture->AddInstanceComponent(Spot);
    Spot->SetupAttachment(Fixture->GetRootComponent());
    Spot->SetMobility(EComponentMobility::Movable);
    Spot->SetLightColor(Color);
    Spot->SetIntensity(Intensity);
    Spot->SetAttenuationRadius(920.f);
    Spot->SetInnerConeAngle(14.f);
    Spot->SetOuterConeAngle(34.f);
    Spot->SetCastShadows(false);
    Spot->SetIndirectLightingIntensity(1.6f);
    Spot->RegisterComponent();
    Spot->SetWorldLocation(At);
    Spot->SetWorldRotation(Aim);
}

void AGoblinDenMode::LightScene(bool InMenu)
{
    AActor* Rig = Group(TEXT("Three point"), FVector::ZeroVector);
    auto Direct = [&](const TCHAR* Name, float Intensity, FLinearColor Color, FRotator Aim, bool Shadows)
    {
        UDirectionalLightComponent* Light = NewObject<UDirectionalLightComponent>(Rig, Name);
        Rig->AddInstanceComponent(Light);
        Light->SetupAttachment(Rig->GetRootComponent());
        Light->SetMobility(EComponentMobility::Movable);
        Light->SetIntensity(Intensity);
        Light->SetLightColor(Color);
        Light->SetCastShadows(Shadows);
        Light->ContactShadowLength = Shadows ? .18f : 0.f;
        Light->SetIndirectLightingIntensity(Shadows ? 2.4f : .4f);
        Light->SetWorldRotation(Aim);
        Light->RegisterComponent();
    };
    // Candle key from the upper left, cool fill opposite, warm rim behind the figure.
    const bool Grotto = Level==0 && !InHall && !InMenu;
    // Cinder Orchard: a low, blood-orange sun through kiln smoke, embers glowing in volumetric haze.
    const bool Cinder = Level==2 && !InHall && !InMenu;
    const FDenMood& Look = Mood(); // neutral outside expeditions
    Direct(TEXT("LGT_Key"), Grotto ? 3.25f : Cinder ? 2.5f : 4.4f,
        (Grotto ? FLinearColor(.95f,.79f,.62f) : Cinder ? FLinearColor(1.f,.52f,.3f) : FLinearColor(1.f, .58f, .28f)) * Look.Key,
        Cinder ? FRotator(-31, 52, 0) : FRotator(-50, 38, 0), true);
    Direct(TEXT("LGT_Fill"), Cinder ? .8f : 1.15f, ColdColor[Level] * 1.8f * Look.Key, FRotator(-28, -142, 0), false);
    Direct(TEXT("LGT_Rim"), Grotto ? 1.68f : Cinder ? 3.1f : 2.6f, Cinder ? FLinearColor(1.f,.3f,.08f) : FLinearColor(1.f, .74f, .42f), FRotator(-14, 168, 0), false);
    AExponentialHeightFog* Fog = GetWorld()->SpawnActor<AExponentialHeightFog>();
    StageActors.Add(Fog);
    UExponentialHeightFogComponent* Haze = Fog->GetComponent();
    Haze->SetFogDensity((Cinder ? .05f : .018f) * Look.Density);
    Haze->SetFogHeightFalloff(Cinder ? .16f : .22f);
    Haze->SetFogInscatteringColor((Cinder ? FLinearColor(.05f, .036f, .03f) : FLinearColor(.16f, .075f, .038f)) * Look.Fog);
    Haze->SetDirectionalInscatteringColor(Cinder ? FLinearColor(.5f, .16f, .04f) : FLinearColor(.95f, .48f, .18f));
    Haze->SetDirectionalInscatteringExponent(Cinder ? 5.f : 10.f);
    Haze->SetDirectionalInscatteringStartDistance(240.f);
    Haze->SetStartDistance(Cinder ? 380.f : 720.f);
    if (Cinder)
    {
        Haze->SetVolumetricFog(true);
        Haze->SetVolumetricFogScatteringDistribution(.55f);
        Haze->SetVolumetricFogAlbedo(FColor(140, 138, 136));
        Haze->SetVolumetricFogExtinctionScale(1.f);
        Haze->SetVolumetricFogDistance(5200.f);
    }
}

void AGoblinDenMode::MakeHall()
{
    AActor* Hall=Group(TEXT("Hall of Three Fires"),FVector::ZeroVector);
    for(int32 X=-4;X<=4;X++)
        for(int32 Y=-2;Y<=3;Y++)
            Piece(Hall,TEXT("Block"),TEXT("VaultFloor"),FVector(X*240,Y*240,-18),FVector(240,240,36),FRotator(0,90*Art.RandRange(0,3),0));
    Piece(Hall,TEXT("VigilGround"),TEXT("VigilPaver0"),FVector(0,55,.55),FVector(1670,1290,100));
    for(float Side : {-1.f,1.f})
    {
        const FVector Shrine(Side*747,-235,0);
        Piece(Hall,TEXT("VigilSaint"),NAME_None,Shrine,FVector(134),FRotator(0,90+Side*36,0));
        Lamp(Hall,Shrine+FVector(-Side*107,154,194),FLinearColor(1,.52,.17),7400,567);
        Beam(Hall, Shrine+FVector(0,40,310), FRotator(-58, 90, 0), FLinearColor(1,.55,.22), 14000);
        for(float X:{255.f,620.f})
            Censers.Add(Piece(Hall,TEXT("VigilThurible"),NAME_None,FVector(Side*X,-213,286),FVector(94)));
    }
    Piece(Hall,TEXT("Block"),TEXT("BlackSlate"),FVector(0,-524,215),FVector(2350,145,570));
    for(int32 I=-4;I<=4;I++)
    {
        const FVector At(275*I,-425,0);
        Piece(Hall,TEXT("CathedralPier"),NAME_None,At,FVector(126,126,173));
        if(I%2)
        {
            Piece(Hall,TEXT("Votive"),NAME_None,At+FVector(0,120,103),FVector(140));
            Lamp(Hall,At+FVector(0,159,167),FLinearColor(1,.37,.1),4300,630,false);
        }
    }
    for(int32 S : {-1,1})
    {
        Piece(Hall,TEXT("Block"),TEXT("BlackSlate"),FVector(S*913,70,92),FVector(204,1170,191));
        for(int32 J=0;J<4;J++)
        {
            const FVector Post(S*889,-250+J*253,0);
            Piece(Hall,TEXT("CathedralPier"),NAME_None,Post,FVector(103,103,124));
            Piece(Hall,TEXT("Votive"),NAME_None,Post+FVector(-S*93,0,52),FVector(115));
            Lamp(Hall,Post+FVector(-S*115,0,117),FLinearColor(.87,.32,.09),1850,430,false);
        }
        for(int32 K=0;K<2;K++) Piece(Hall,TEXT("Block"),TEXT("Bronze"),FVector(S*(762+K*18),116,1),FVector(5,821,2));
    }
    for (int32 Side : {-1,1}) for (int32 J=0;J<4;J++)
    {
        Piece(Hall,TEXT("VesperFern"),NAME_None,FVector(Side*777,-253+J*243,2),FVector(104),FRotator(0,Side>0?180:0,0));
        Piece(Hall,TEXT("AbbeyStone0"),NAME_None,FVector(Side*550,-84+J*202,1),FVector(74,61,100));
    }
    for(int32 Side : {-1,1})
    {
        Piece(Hall,TEXT("SunPennant"),NAME_None,FVector(Side*275,-321,388),FVector(127),FRotator(0,90,0));
        for(int32 K=0;K<3;K++)
            Piece(Hall,TEXT("AutumnDrift"),NAME_None,FVector(Side*704,260*K-210,3),FVector(125),FRotator(0,83,0));
    }
    Piece(Hall,TEXT("VesperDais"),NAME_None,Portal(3)+FVector(0,0,1),FVector(103));
    Piece(Hall,TEXT("FloorRose"),NAME_None,Portal(3)+FVector(0,0,2),FVector(141));
    for(int32 I=0;I<3;I++)
    {
        const bool Active=I<=Lit;
        const FName Tones[]={TEXT("Cold"),TEXT("Jade"),TEXT("Spark")};
        const FLinearColor Hues[]={{.2f,.58f,1.f},{.09f,1.f,.54f},{1.f,.29f,.05f}};
        const FVector Base=Portal(I), Core=Base+FVector(0,0,180);
        Piece(Hall,TEXT("Cylinder"),TEXT("BlackSlate"),Base,FVector(408,313,28));
        Piece(Hall,TEXT("GateCrown"),NAME_None,Core,FVector(100));
        Piece(Hall,TEXT("Orb"),TEXT("Void"),Core,FVector(262,19,262));
        Runes[I]=Piece(Hall,TEXT("GateRunes"),Active ? Tones[I] : FName(TEXT("Bronze")),Core+FVector(0,15,0),FVector(100),FRotator::ZeroRotator,false);
        Tides[I]=nullptr;
        if(Active)
        {
            DustColumns.Add(Piece(Hall,TEXT("VigilDust"),Tones[I],Core+FVector(0,63,-123),FVector(104),FRotator::ZeroRotator,false));
            const FName Realms[]={TEXT("VigilRealm0"),TEXT("VigilRealm1"),TEXT("VigilRealm2")};
            Tides[I]=Piece(Hall,TEXT("VigilEye"),Realms[I],Core+FVector(0,13,0),FVector(100),FRotator::ZeroRotator,false);
            Piece(Hall,TEXT("VigilSpiral"),Tones[I],Core+FVector(0,21,0),FVector(36),FRotator::ZeroRotator,false);
            Lamp(Hall,Core+FVector(0,113,0),Hues[I],8300,680,false);
        }
        else for(float Angle : {-46.f,46.f})
            Piece(Hall,TEXT("VigilChain"),NAME_None,Core+FVector(0,37,21),FVector(128),FRotator(Angle,0,0));

        for(int32 J=0;J<3;J++)
        {
            const FVector P=Base+FVector(0,172+J*34,3);
            Piece(Hall,TEXT("Block"),Active ? Tones[I] : FName(TEXT("Bronze")),P,FVector(12,12,3),FRotator(0,45,0));
        }
        const FVector Seal=Portal(3)+FVector((I-1)*49,0,8);
        Piece(Hall,TEXT("Block"),HasSeal(I) ? Tones[I] : FName(TEXT("Bronze")),Seal,FVector(27,27,5),FRotator(0,45,0));
    }
    Lamp(Hall,FVector(0,155,405),FLinearColor(.44,.65,1),7200,1010,false);
}

void AGoblinDenMode::MakeDungeon()
{
    const auto Either = [&](const TCHAR* Kit,const TCHAR* Old) { return Surfaces.Contains(Kit) ? FName(Kit) : FName(Old); };
    FName Slate = Level==1 ? Either(TEXT("MI_TVWall"),TEXT("ThornSlate")) : Level==2 ? Either(TEXT("MI_CEWall"),TEXT("AshSlate")) : FName(TEXT("BlackSlate"));
    const FName Organic = Level==2 ? TEXT("Ash") : TEXT("Moss");
    const FName Warm = Level==1 ? TEXT("Jade") : TEXT("Gold");
    const FName Pavement[]={Either(TEXT("MI_Grotto"),TEXT("VigilPaver0")),Either(TEXT("MI_TVFloor"),TEXT("VigilPaver1")),Either(TEXT("MI_CEFloor"),TEXT("VigilPaver2"))};
    // Each expedition floor tints its walls and ground from its mood; the three depth looks stay the base.
    FName Ground = Pavement[Level];
    if (IsExpedition())
    {
        // Each floor has its own scanned ground and wall (Tools/Unreal/import_scans.py); only this floor's pair loads.
        const int32 Floor = FMath::Clamp(Level*5+FloorIndex,0,14);
        const auto Scan = [&](const TCHAR* Kind,FName& Into)
        {
            const FString Name = FString::Printf(TEXT("MI_%s%02d"),Kind,Floor);
            if (UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr,*FString::Printf(TEXT("/Game/GoblinDen/Scans/%s.%s"),*Name,*Name)))
            {
                Surfaces.Add(*Name,Mat);
                Into = *Name;
                return true;
            }
            return false;
        };
        if (!Scan(TEXT("Wall"),Slate)) Slate = Tinted(Slate,TEXT("MoodWall"),Mood().Stone);
        if (!Scan(TEXT("Floor"),Ground)) Ground = Tinted(Ground,TEXT("MoodGround"),Mood().Stone);
    }
    const FLinearColor Fire = IsExpedition() ? Mood().Lamp : FireColor[Level];
    // The void under and around the maze is a dark, mood-tinted bed that melts into the fog.
    // Void is already a dynamic instance. Use it directly if the scan is unavailable.
    FName VoidBed(TEXT("Void"));
    if (IsExpedition())
        if (UMaterialInterface* Rock = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/GoblinDen/Scans/MI_Bedrock.MI_Bedrock")))
        {
            Surfaces.Add(TEXT("MI_Bedrock"),Rock);
            VoidBed = Tinted(TEXT("MI_Bedrock"),TEXT("MoodBedrock"),Mood().Fog*.55f);
        }
    // Depth 2 and 3 dressing keys; NAME_None when the kit is not imported.
    const auto Kit = [&](const TCHAR* Name) { return Shapes.Contains(Name) ? FName(Name) : FName(NAME_None); };
    const FName Spur = Level==1 ? Kit(TEXT("TVSnag")) : Level==2 ? Kit(TEXT("CETree")) : FName(NAME_None);
    const FName Coping = Level==1 ? Kit(TEXT("TVCrown")) : Level==2 ? Kit(TEXT("CERafter")) : FName(NAME_None);
    const FName PierDress = Level==1 ? Kit(TEXT("TVPierWrap")) : Level==2 ? Kit(TEXT("CEPierCollar")) : FName(NAME_None);
    AActor* Bed = Group(TEXT("Dungeon floor and foundation"),FVector::ZeroVector);
    AActor* Masonry = Group(TEXT("Hand-laid masonry"),FVector::ZeroVector);
    AActor* Detail = Group(TEXT("Dungeon dressing"),FVector::ZeroVector);
    TMap<FName,UInstancedStaticMeshComponent*> Batches;
    const auto Place = [&](AActor* Parent,FName Shape,FName Surface,FVector At,FVector Size,
        FRotator Rotation = FRotator::ZeroRotator,bool Shadows = true)
    {
        const FName Key(*FString::Printf(TEXT("%s_%s_%s_%d"),
            *Parent->GetName(),*Shape.ToString(),*Surface.ToString(),Shadows));
        UInstancedStaticMeshComponent*& Mesh = Batches.FindOrAdd(Key);
        if (!Mesh)
        {
            Mesh = NewObject<UInstancedStaticMeshComponent>(Parent);
            Parent->AddInstanceComponent(Mesh);
            Mesh->SetupAttachment(Parent->GetRootComponent());
            Mesh->SetStaticMesh(Shapes.FindRef(Shape));
            if (UMaterialInterface* Mat = Surfaces.FindRef(Surface)) Mesh->SetMaterial(0,Mat);
            else if (UStaticMesh* Source = Shapes.FindRef(Shape))
            {
                // Set dressing re-tints stone and cloth slots by name.
                const TArray<FStaticMaterial>& Slots = Source->GetStaticMaterials();
                for (int32 S=0;S<Slots.Num();++S)
                    if (UMaterialInterface* Skin = Surfaces.FindRef(FName(*FString::Printf(TEXT("Skin_%s"),*Slots[S].MaterialSlotName.ToString())))) Mesh->SetMaterial(S,Skin);
            }
            Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Mesh->SetGenerateOverlapEvents(false);
            Mesh->SetCastShadow(Shadows);
            if(IsExpedition() && Parent!=Bed) Mesh->SetCullDistances(4000,4900);
        }
        Mesh->AddInstance(FTransform(Rotation,At,Size/100),true);
    };
    Place(Bed,TEXT("Block"),VoidBed,Center({Layout->Width/2,Layout->Height/2})-FVector(0,0,130),FVector(Step*(Layout->Width+6),Step*(Layout->Height+6),53),FRotator::ZeroRotator,false);
    const auto Cell = [&](int32 X,int32 Y)
    {
        if(X<0 || X>=Layout->Width || Y<0 || Y>=Layout->Height) return 0;
        const int Value=Layout->Cells[Y*Layout->Width+X];
        return Value==9?0:Value;
    };
    // Handmade floors tag every cell with a zone: chasm void is open drop, bridges are plank decks, catacombs flood.
    const auto ZoneAt = [&](int32 X,int32 Y)->uint8
    {
        return Layout->Zones.Num() && X>=0 && Y>=0 && X<Layout->Width && Y<Layout->Height ? Layout->Zones[Y*Layout->Width+X] : uint8(DenZone::None);
    };
    const FName Water = Layout->Handmade ? (Surfaces.Contains(TEXT("MI_AbbeyWater")) ? FName(TEXT("MI_AbbeyWater")) : Tinted(TEXT("MI_PWater"),TEXT("AbbeyWater"),FLinearColor(.2,.27,.26))) : FName(NAME_None);
    const FName Abyss = IsExpedition() ? Tinted(TEXT("MI_Bedrock"),TEXT("AbbeyAbyss"),FLinearColor(.025,.025,.03)) : FName(TEXT("Void"));
    int32 Hung = 0;
    // Use a separate stream so dressing never changes enemy or trap rolls.
    FRandomStream Wear(1751+Level*571);
    for (int32 Y=0;Y<Layout->Height;Y++)
    {
        for (int32 X=0;X<Layout->Width;X++)
        {
            const FVector At = Center(FIntPoint(X,Y));
            const int32 Type = Cell(X,Y);
            if (Type && ZoneAt(X,Y)==DenZone::Bridge)
            {
                const bool Span = Cell(X-1,Y)!=0 && Cell(X+1,Y)!=0;
                for(int Side:{-1,1})
                {
                    const FVector Bank=At+(Span?FVector(0,Side*151,0):FVector(Side*151,0,0));
                    Place(Detail,TEXT("Cylinder"),TEXT("Timber"),Bank,FVector(24,24,165),FRotator::ZeroRotator,false);
                    Place(Detail,TEXT("Block"),TEXT("Iron"),Bank+FVector(0,0,53),Span?FVector(330,8,9):FVector(8,330,9),FRotator::ZeroRotator,false);
                }
                Place(Detail,TEXT("PPlank"),NAME_None,At+FVector(0,0,2),FVector(100,100*Wear.FRandRange(.94f,1.04f),100),FRotator(0,Span?0.f:90.f,Wear.FRandRange(-1.5f,1.5f)),false);
                continue;
            }
            if (Type)
            {
                if (Water!=NAME_None && Type!=5 && ZoneAt(X,Y)==DenZone::Catacombs)
                    Place(Bed,TEXT("VigilGround"),Water,At+FVector(0,0,11),FVector(330.02,330.02,100),FRotator(0,90*Wear.RandRange(0,3),0),false);
                Place(Bed,TEXT("Block"),Type==5 ? TEXT("VaultFloor") : TEXT("Void"),At-FVector(0,0,19),FVector(Step,Step,35),FRotator(0,90*Art.RandRange(0,3),0));
                if (Type!=5)
                {
                    Place(Bed,TEXT("VigilGround"),Ground,At,FVector(330.02,330.02,100),FRotator::ZeroRotator,false);
                    if (Wear.FRand()<(Level==1?.59f:.31f))
                        Place(Detail,TEXT("AutumnDrift"),NAME_None,At+FVector(Wear.FRandRange(-105,105),Wear.FRandRange(-105,105),1),FVector(Wear.FRandRange(69,146)),FRotator(0,Wear.FRandRange(0,360),0),false);
                    if (Wear.FRand()<.085f && FIntPoint(X,Y)!=Layout->Start && FIntPoint(X,Y)!=Layout->Oath)
                        Place(Detail,TEXT("VesperDrain"),NAME_None,At+FVector(Wear.FRandRange(-60,60),Wear.FRandRange(-65,65),.6),FVector(64),FRotator::ZeroRotator,false);
                    if (Level!=2)
                        for(const FIntPoint D : {FIntPoint(-1,0),FIntPoint(1,0),FIntPoint(0,-1),FIntPoint(0,1)})
                        {
                            if(Cell(X+D.X,Y+D.Y) || Wear.FRand()>(Level==1?.84f:.56f)) continue;
                            const FVector Ray(D.X,D.Y,0);
                            Place(Detail,TEXT("VesperFern"),NAME_None,At+Ray*142,FVector(Wear.FRandRange(72,108)),(-Ray).Rotation());
                        }
                }
                if (Shapes.Contains(TEXT("RootSpur")) && (IsExpedition() ?
                    (Type==1 && (!Cell(X-1,Y) || !Cell(X+1,Y) || !Cell(X,Y-1) || !Cell(X,Y+1)) && Wear.FRand()<.32f) :
                    (X + Y * 3) % (Level == 2 ? 11 : 5) == 0))
                {
                    const FRotator Lean(0,Art.FRandRange(0,359),0);
                    const float Spread=Art.FRandRange(78,118);
                    const FVector Origin=At+FVector(Art.FRandRange(-48,48),Art.FRandRange(-48,48),1);
                    const FVector Foot=Origin-Lean.Vector()*Spread*1.09;
                    Place(Detail,Level==0 && Shapes.Contains(TEXT("RVDrift")) ? FName(TEXT("RVDrift")) : !Spur.IsNone() ? Spur : FName(TEXT("RootSpur")),NAME_None,Origin,FVector(Spread),Lean);
                    Place(Detail,TEXT("ShaleFall"),NAME_None,Foot,FVector(112,119,95),Lean);
                    Place(Detail,TEXT("AutumnDrift"),NAME_None,Foot+FVector(0,0,2),FVector(137),Lean,false);
                    if(Level!=2) Place(Detail,TEXT("VesperFern"),NAME_None,Foot,FVector(72,38,59),Lean);
                }
                if (Type==5)
                {
                    Place(Masonry,TEXT("CathedralPier"),NAME_None,At,FVector(100));
                    if (!PierDress.IsNone()) Place(Detail,PierDress,NAME_None,At,FVector(100),FRotator(0,90*((X+Y)%4),0));
                }
                const bool Outer = !Cell(X-1,Y) || !Cell(X+1,Y) || !Cell(X,Y-1) || !Cell(X,Y+1);
                if (Type==1 && Outer && Art.FRand()<.24f)
                {
                    for (int32 S=0;S<Art.RandRange(2,5);S++)
                    {
                        const float Size = Art.FRandRange(13,52);
                        Place(Detail,TEXT("ShaleFall"),NAME_None,
                            At+FVector(Art.FRandRange(-145,145),Art.FRandRange(-145,145),1),
                            FVector(Size*1.52f),FRotator(Art.FRandRange(-18,18),Art.FRandRange(0,360),Art.FRandRange(-15,15)));
                    }
                }
                continue;
            }
            const bool Partition=Layout->Cells[Y*Layout->Width+X]==9;
            if (!Partition && ZoneAt(X,Y)==DenZone::Chasm)
            {
                // The Great Chasm: a black abyss, a cliff lip wherever floor meets it, chains and roots in the dark.
                Place(Bed,TEXT("Block"),Abyss,At-FVector(0,0,92),FVector(Step,Step,8),FRotator::ZeroRotator,false);
                for (const FIntPoint Dir : {FIntPoint(1,0),FIntPoint(-1,0),FIntPoint(0,1),FIntPoint(0,-1)})
                {
                    if (!Cell(X+Dir.X,Y+Dir.Y) || ZoneAt(X+Dir.X,Y+Dir.Y)==DenZone::Bridge) continue;
                    const FVector Toward(Dir.X,Dir.Y,0);
                    Place(Masonry,TEXT("Block"),Slate,At+Toward*140-FVector(0,0,52),Dir.X ? FVector(50,330,100) : FVector(330,50,100));
                    if (Wear.FRand()<.5f)
                        Place(Detail,TEXT("ShaleFall"),NAME_None,At+Toward*118+FVector(Wear.FRandRange(-120,120)*FMath::Abs(Dir.Y),Wear.FRandRange(-120,120)*FMath::Abs(Dir.X),-34),
                            FVector(Wear.FRandRange(45,90)),FRotator(Wear.FRandRange(-20,20),Wear.FRandRange(0,360),0),false);
                }
                bool Deep = true;
                for (int32 J=-1;J<=1;++J) for (int32 I=-1;I<=1;++I) if (Cell(X+I,Y+J)) Deep = false;
                const float Roll = Wear.FRand();
                if (Deep && Roll<.1f && Hung<14 && Shapes.Contains(TEXT("PChains")))
                {
                    Place(Detail,TEXT("PChains"),NAME_None,At-FVector(0,0,480),FVector(100),FRotator(0,Wear.FRandRange(-30,30)+90*Wear.RandRange(0,1),0),false);
                    ++Hung;
                }
                else if (Deep && Roll<.17f)
                    Place(Detail,Shapes.Contains(TEXT("RVDrift")) ? FName(TEXT("RVDrift")) : FName(TEXT("RootSpur")),NAME_None,At-FVector(0,0,70),
                        FVector(Wear.FRandRange(260,380)),FRotator(Wear.FRandRange(-25,25),Wear.FRandRange(0,360),0),false);
                continue;
            }
            const bool North = Cell(X,Y-1)!=0;
            const bool South = Cell(X,Y+1)!=0;
            const bool East = Cell(X+1,Y)!=0;
            const bool West = Cell(X-1,Y)!=0;
            if (!(North || South || East || West)) continue;
            // Cut the camera-facing edge down to waist height. Only solid
            // masonry enters the collision grid, never the decorative ribs.
            const float WallHeight = North && (!South || Partition) ? 104 : Art.FRandRange(214,265);
            if(IsExpedition() && (Partition || ((X+Y*3)%3!=0 && WallHeight>150)))
            {
                const int Side=South?1:East?2:West?3:0;
                const FVector Out=Side==1?FVector::RightVector:Side==2?FVector::ForwardVector:
                    Side==3?-FVector::ForwardVector:-FVector::RightVector;
                const FVector Face=At+Out*159;
                const bool Timber=Level==1 || ZoneAt(X,Y)==DenZone::Camp;
                const FName Panel=Timber?TEXT("ThornPalisade"):Level==2?TEXT("KilnVents"):TEXT("CloisterBays");
                if(Side && Shapes.Contains(Panel))
                    Place(Masonry,Panel,NAME_None,Face,FVector(92,96,WallHeight/(Timber?2.04:2.26)),Out.Rotation(),false);
                if(Side && WallHeight>150 && (X+Y)%3==0 && Shapes.Contains(TEXT("VaultSpring")))
                    Place(Detail,TEXT("VaultSpring"),NAME_None,Face+Out*13,FVector(93,102,86),Out.Rotation(),false);
                Place(Masonry,TEXT("Block"),Slate,At+FVector(0,0,WallHeight*.5f-5),FVector(329,329,WallHeight));
                // Broken coping, with staggered joints and an exposed central channel.
                const bool AlongX=North || South;
                const FRotator FacingWall(0,AlongX?0:90,0);
                const int Hash=X*31+Y*13+X*Y;
                for(int S:{-1,1})
                {
                    const int Split=137+((Hash+S*13)%57);
                    for(int Half:{0,1})
                    {
                        const int Span=Half?330-Split:Split;
                        const float Z=WallHeight+4+((Hash+Half*11+S*3)%9);
                        const FVector Shift(Half?Split*.5f:(Split-330)*.5f,S*102,Z);
                        Place(Masonry,TEXT("Block"),Slate,At+FacingWall.RotateVector(Shift),
                            FVector(Span-4,135,27),FacingWall+FRotator(0,(Hash+Half)%3-1,0),false);
                    }
                }
                if(!Coping.IsNone() && Hash%5==1)
                    Place(Detail,Coping,NAME_None,At+FVector(0,0,WallHeight+14),FVector(99),FacingWall,false);
                else if(Hash%3!=0)
                {
                    const FVector Top=At+FVector(Hash%125-62,Hash%147-73,WallHeight+21);
                    Place(Detail,TEXT("ShaleFall"),NAME_None,Top,FVector(111+Hash%88),FRotator(0,Hash%360,0),false);
                    if(Level!=2 && Hash%2==0)
                        Place(Detail,TEXT("AutumnDrift"),NAME_None,Top,FVector(150),FRotator(0,Hash%180,0),false);
                }
                continue;
            }
            Place(Masonry,TEXT("Block"),Slate,At+FVector(0,0,WallHeight*.5f-8),FVector(318,318,WallHeight));
            for (int32 Row=0;Row<(WallHeight<130 ? 2 : 3);Row++)
            {
                const int32 FaceCount = 2;
                for (int32 Face=0;Face<FaceCount;Face++)
                {
                    const float Offset = (Face-.5f)*151 + (Row%2 ? 8 : -5);
                    const float Z = 34+Row*68;
                    const FVector Size(Art.FRandRange(141,152),47,Art.FRandRange(60,66));
                    if (North) Place(Masonry,TEXT("Block"),Slate,At+FVector(Offset,-143,Z),Size);
                    if (South) Place(Masonry,TEXT("Block"),Slate,At+FVector(Offset,143,Z),Size);
                    if (East) Place(Masonry,TEXT("Block"),Slate,At+FVector(143,Offset,Z),Size,FRotator(0,90,0));
                    if (West) Place(Masonry,TEXT("Block"),Slate,At+FVector(-143,Offset,Z),Size,FRotator(0,90,0));
                }
            }
            Place(Masonry,TEXT("Block"),Slate,At+FVector(0,0,WallHeight),FVector(327,327,22));
            const bool KitTop = !Coping.IsNone() && (X*7+Y*3)%3!=0;
            if (IsExpedition())
            {
                // Expedition wall tops: the scanned cap with moss or ash, broken by rubble and the odd kit crown,
                // instead of a grid of panelled squares.
                if (KitTop && (X*5+Y*11)%4==0) Place(Masonry,Coping,NAME_None,At+FVector(0,0,WallHeight+10),FVector(100),FRotator(0,90*((X*13+Y)%4),0),false);
                for (int32 S=0,N=Art.RandRange(0,3);S<N;S++)
                {
                    const float Size = Art.FRandRange(22,58);
                    Place(Detail,TEXT("ShaleFall"),NAME_None,At+FVector(Art.FRandRange(-120,120),Art.FRandRange(-120,120),WallHeight+10),
                        FVector(Size*1.5f),FRotator(Art.FRandRange(-12,12),Art.FRandRange(0,360),Art.FRandRange(-10,10)),false);
                }
            }
            else
            Place(Masonry,KitTop ? Coping : FName(TEXT("ChoirCoping")),NAME_None,At+FVector(0,0,WallHeight+(KitTop ? 10 : 11)),FVector(100),FRotator(0,90*((X*13+Y)%4),0),KitTop);
            // Thornveil briars and Cinder Orchard lava seams hang down the faces that border the floor.
            if (Level>0 && WallHeight>150 && (South || East || West))
            {
                const int32 Hash = (X*23 + Y*41 + X*Y*7) % 89;
                const FName Face = Level==1 ? Kit(Hash%2 ? TEXT("TVBriarFall0") : TEXT("TVBriarFall1")) : Kit(Hash%2 ? TEXT("CESeam0") : TEXT("CESeam1"));
                const FVector Out = South ? FVector::RightVector : East ? FVector::ForwardVector : -FVector::ForwardVector;
                const FVector Side = FVector::CrossProduct(FVector::UpVector,Out);
                if (!Face.IsNone() && Hash%(Level==1 ? 3 : 4)!=0)
                {
                    const float Z = Level==1 ? WallHeight/240.f : WallHeight/245.f;
                    Place(Detail,Face,NAME_None,At+Out*(Level==1 ? 170 : 168)+Side*((Hash%2 ? 1.f : -1.f)*(Hash%40)),FVector(100,100*(1+Hash%3*.08f),100*Z),Out.Rotation());
                }
            }
            if (WallHeight > 200 && (X+Y)%3 != 1 && (!IsExpedition() || Level==0))
            {
                const FVector Front = South ? FVector::RightVector : East ? FVector::ForwardVector : -FVector::ForwardVector;
                Place(Masonry,TEXT("Lancet"),NAME_None,At+Front*166,FVector(100,100,WallHeight*.443f),Front.Rotation());
            }
            // Water seeps along vertical seams. No gameplay RNG consumption or blocking collision.
            if (Level==0 && (South || East || West) && WallHeight>150)
            {
                const int32 Hash = (X*17 + Y*37 + X*Y*11) % 97;
                const FName Bank = Hash%2 ? TEXT("RVBank0") : TEXT("RVBank1");
                const FVector Out = South ? FVector::RightVector : East ? FVector::ForwardVector : -FVector::ForwardVector;
                const FVector Side = FVector::CrossProduct(FVector::UpVector,Out);
                const float Lateral = (Hash%2 ? 1.f : -1.f)*(65.f+Hash%74);
                if (Hash%5!=0 && Shapes.Contains(Bank))
                    Place(Detail,Bank,NAME_None,At+Out*164+Side*Lateral,FVector(82+Hash%27,73+Hash%40,WallHeight*(Hash%3 ? .37f : .23f)),Out.Rotation());
            }
            if (South && WallHeight>200 && (X+Y)%3==1 && (X+3*Y)%7!=0)
                Place(Detail,TEXT("SunPennant"),NAME_None,At+FVector(0,176,WallHeight-14),FVector(100),FRotator(0,90,0));
            if ((X+3*Y)%7==0 && WallHeight>150)
            {
                const FVector FacingOut = South ? FVector(0,1,0) : East ? FVector(1,0,0) : West ? FVector(-1,0,0) : FVector(0,-1,0);
                const FVector Bowl = At+FacingOut*192+FVector(0,0,180);
                Place(Detail,TEXT("VesperLamp"),NAME_None,Bowl,FVector(100),FacingOut.Rotation());
                Lamp(Detail,Bowl+FacingOut*54+FVector(0,0,19),Fire,3200,670,false);
            }
        }
    }

    const FVector Launch = Center(Layout->Start);
    const FIntPoint Apses[][3]={
        {{2,6},{5,1},{13,6}},
        {{1,5},{7,1},{14,7}},
        {{1,11},{6,4},{14,5}}
    };
    for(const FIntPoint& C : Apses[Level])
    {
        if(!IsWalkable(C) || Cell(C.X,C.Y-1)) continue;
        const FVector Altar=Center(C)+FVector(0,-104,2);
        Place(Detail,TEXT("VigilSaint"),NAME_None,Altar,FVector(89),FRotator(0,90,0));
        Lamp(Detail,Altar+FVector(0,110,154),FLinearColor(1,.48,.19),3800,443);
        Beam(Detail, Altar+FVector(0,20,280), FRotator(-62, 90, 0), FLinearColor(1,.5,.18), 11000);
        for(float Sign:{-1.f,1.f})
        {
            Censers.Add(Piece(Detail,TEXT("VigilThurible"),NAME_None,Altar+FVector(Sign*125,52,206),FVector(65)));
            Place(Detail,TEXT("VesperFern"),NAME_None,Altar+FVector(Sign*88,33,0),FVector(65,44,81),FRotator(0,90,0));
        }
        DustColumns.Add(Piece(Detail,TEXT("VigilDust"),TEXT("Gold"),Altar+FVector(0,115,42),FVector(103),FRotator::ZeroRotator,false));
    }
    for (float X : {-110.f,110.f})
    {
        const FVector Sconce = Launch+FVector(X,74,0);
        Place(Detail,TEXT("Votive"),NAME_None,Sconce,FVector(90));
        Lamp(Detail,Sconce+FVector(0,0,100),Fire,2500,1040);
    }

    Place(Detail,TEXT("VesperDais"),NAME_None,Launch,FVector(70));
    Place(Detail,TEXT("FloorRose"),NAME_None,Launch+FVector(0,0,1),FVector(94));
    const FVector Crossing = Center(Layout->Crossing);
    const int32 Planks = Level==1 ? 11 : 16;
    AActor* Bridge = Group(TEXT("Ironbound crossing"),Crossing);
    for (int32 I=0;I<Planks;I++)
    {
        FVector At = Crossing+FVector(I*58-124,0,9);
        Piece(Bridge,TEXT("Block"),TEXT("Timber"),At,FVector(53,251,18),FRotator(0,Art.FRandRange(-2.5,2.5),0));
        for (float Side : {-1,1})
        {
            Piece(Bridge,TEXT("Block"),TEXT("Iron"),At+FVector(0,Side*108,15),FVector(47,11,8),FRotator::ZeroRotator,false);
            if (I%4==0) Piece(Bridge,TEXT("Cylinder"),TEXT("Iron"),At+FVector(0,Side*137,37),FVector(16,16,73));
        }
    }

    const FVector Gate = Center(Layout->Gate);
    GateActor = Group(TEXT("Guardian portcullis"),Gate);
    for (int32 I=-3;I<=3;I++)
    {
        Piece(GateActor,TEXT("Cylinder"),TEXT("Iron"),Gate+FVector(0,I*46,93),FVector(13,13,179));
        Piece(GateActor,TEXT("Crystal"),TEXT("Bronze"),Gate+FVector(0,I*46,10),FVector(24,24,35),FRotator(180,0,0));
    }
    for (float Z : {52,141,186}) Piece(GateActor,TEXT("Block"),TEXT("Iron"),Gate+FVector(0,0,Z),FVector(25,327,12));
    for (float Side : {-1,1})
    {
        Place(Masonry,TEXT("Block"),Slate,Gate+FVector(0,Side*150,148),FVector(76,57,290));
        Place(Masonry,TEXT("Block"),Slate,Gate+FVector(0,Side*143,280),FVector(98,91,35));
    }

    const FVector Secret = Center(Layout->Secret);
    SecretActor = Group(TEXT("Fractured secret passage"),Secret);
    Piece(SecretActor,TEXT("Block"),Slate,Secret+FVector(0,0,100),FVector(125,326,196));
    for (int32 I=0;I<5;I++)
        Piece(SecretActor,TEXT("Block"),TEXT("Cold"),Secret+FVector(66*Layout->SecretFace,-47+I*18,29+I*29),FVector(3,5,39),FRotator(0,0,-24+I*13),false);
    const FVector Cache = Center(Layout->Cache);
    ChestActor = Group(TEXT("Hidden reliquary"),Cache);
    for (float Side : {-1.f,1.f})
    {
        const FVector Offering=Cache+FVector(106*Side,-60,2);
        Place(Detail,TEXT("Votive"),NAME_None,Offering,FVector(54));
        Place(Detail,TEXT("AutumnDrift"),NAME_None,Offering,FVector(132));
        Lamp(Detail,Offering+FVector(0,0,62),FLinearColor(.96,.42,.1),825,301,false);
    }
    Piece(ChestActor,TEXT("VesperChest"),NAME_None,Cache,FVector(100));
    Lamp(ChestActor,Cache+FVector(0,0,113),FLinearColor(.72,.46,.24),1000,445);

    const FVector Oath = Center(Layout->Oath);
    AActor* Altar = Group(TEXT("Oath fire"),Oath);
    if (Shapes.Contains(TEXT("OathBrazier")))
        Piece(Altar,TEXT("OathBrazier"),NAME_None,Oath,FVector(100));
    else
    {
        Piece(Altar,TEXT("Cylinder"),Slate,Oath+FVector(0,0,18),FVector(111,111,36));
        Piece(Altar,TEXT("Cylinder"),TEXT("Bronze"),Oath+FVector(0,0,78),FVector(80,80,20));
        Piece(Altar,TEXT("Cylinder"),TEXT("Iron"),Oath+FVector(0,0,51),FVector(44,44,35));
        Piece(Altar,TEXT("Crystal"),TEXT("Cold"),Oath+FVector(0,0,110),FVector(23,24,53),FRotator(0,19,8),false);
    }
    Lamp(Altar,Oath+FVector(0,0,138),FLinearColor(.18,.45,.70),1400,530);

    // Distant skyline: giants beyond the maze so the horizon is never empty. Own random stream, shadows off.
    const FName Giant = Level==1 ? Kit(TEXT("TVElder")) : Level==2 ? Kit(TEXT("CEChimney")) : FName(NAME_None);
    if(IsExpedition())
    {
        // Landmarks sit in the unwalkable void between corridors, below the near wall.
        FRandomStream Scatter(741+Level*17+FloorIndex);
        for(int Y=1;Y<Layout->Height;Y+=3) for(int X=1;X<Layout->Width;X+=3)
        {
            bool Empty=true;
            for(int J=-1;J<=1;++J) for(int I=-1;I<=1;++I) if(Cell(X+I,Y+J)) Empty=false;
            if(!Empty || ZoneAt(X,Y)==DenZone::Chasm) continue;
            if(Level==1 && !Giant.IsNone() && ((X/3+Y/3)&1)) continue; // fewer giants, so the skyline reads as trees rather than tangles
            const FVector Base=Center({X,Y})-FVector(0,0,101);
            const float Size=Scatter.FRandRange(110,185);
            const FRotator Spin(0,Scatter.FRandRange(0,360),0);
            Place(Detail,Giant.IsNone()?FName(TEXT("CathedralPier")):Giant,NAME_None,Base,FVector(Size,Size,92),Spin,false);
            if(Level==0)
            {
                Place(Detail,TEXT("ShaleFall"),NAME_None,Base,FVector(458),Spin,false);
                if(Shapes.Contains(TEXT("RootSpur"))) Place(Detail,TEXT("RootSpur"),NAME_None,Base+FVector(0,0,104),FVector(247),Spin,false);
            }
        }
        DressRealm(Place,Detail);
        for(int Id=0;!Layout->Handmade && Id<Layout->Rooms.Num();++Id)
        {
            const FVector P=Center(Layout->Rooms[Id]);
            if(Id!=4 && Id%2==0) Place(Detail,TEXT("FloorRose"),NAME_None,P+FVector(0,0,2),FVector(157),FRotator::ZeroRotator,false);
            if(Id==4)
            {
                for(int Side:{-1,1})
                {
                    const FVector EntryStatue=Launch+FVector(427,Side*333,1);
                    Place(Detail,Level==0?TEXT("VigilSaint"):Level==1?TEXT("PArbor"):TEXT("PForge"),
                        NAME_None,EntryStatue,FVector(105),FRotator(0,144,0));
                    Place(Detail,TEXT("VesperFern"),NAME_None,EntryStatue+FVector(46,18,0),FVector(112));
                    Lamp(Detail,EntryStatue+FVector(-90,24,115),FireColor[Level],3200,435);
                }
            }
            for(int Side:{-1,1})
            {
                const FVector Site=P+FVector(Side*947,-1070,0);
                Place(Detail,Id%3==0?TEXT("VigilSaint"):Id%3==1?TEXT("ChoirBier"):TEXT("ChoirBell"),NAME_None,Site,FVector(110),FRotator(0,90,0));
                Place(Detail,TEXT("Votive"),NAME_None,Site+FVector(0,115,0),FVector(70));
            }
        }
    }
    else if (!Giant.IsNone())
    {
        AActor* Far = Group(TEXT("Distant skyline"),FVector::ZeroVector);
        FRandomStream Sky(9100+Level*37);
        const FName Lesser = Level==2 ? Kit(TEXT("CETree")) : FName(NAME_None);
        Place(Bed,TEXT("Block"),TEXT("Void"),Center(FIntPoint(13,8))-FVector(0,0,131),FVector(34000,26000,53),FRotator::ZeroRotator,false);
        for (int32 I=0;I<52;I++)
        {
            FVector P;
            do { P = FVector(Sky.FRandRange(-3800,12700),Sky.FRandRange(-3200,8600),-125); }
            while (P.X>-650 && P.X<9560 && P.Y>-650 && P.Y<5930);
            const bool Small = !Lesser.IsNone() && I%3==0;
            const float Scale = Small ? Sky.FRandRange(1.6f,2.6f) : Sky.FRandRange(1.5f,3.1f);
            Place(Far,Small ? Lesser : Giant,NAME_None,P,FVector(Scale*100),FRotator(0,Sky.FRandRange(0,360),0),false);
        }
    }
    for (const FDenTrapCell& Trap : Layout->Traps) MakeTrap(Trap);
    for (FIntPoint Coordinates : Layout->Nests) MakeNest(Coordinates,Organic);

    const FVector Boss = Center(Layout->Boss);
    Place(Bed,TEXT("Cylinder"),Slate,Boss-FVector(0,0,8),FVector(470,470,19));
    Place(Bed,TEXT("Cylinder"),TEXT("VaultFloor"),Boss-FVector(0,0,3),FVector(390,390,12));
    for (int32 I=0;I<12;I++)
    {
        const FVector Ray = FVector::ForwardVector.RotateAngleAxis(I*30.f,FVector::UpVector);
        Place(Detail,TEXT("Block"),TEXT("Bronze"),Boss+Ray*197+FVector(0,0,4),FVector(34,7,4),Ray.Rotation(),false);
    }
    for (float Side : {-1,1})
    {
        FVector At = Boss + FVector(260*Side,-355,0);
        Place(Masonry,TEXT("CathedralPier"),NAME_None,At,FVector(87,87,78));
        if (!PierDress.IsNone()) Place(Detail,PierDress,NAME_None,At,FVector(87,87,78),FRotator(0,Side>0 ? 0 : 180,0));
        Place(Detail,TEXT("Votive"),NAME_None,At+FVector(0,0,247),FVector(120));
        Lamp(Masonry,At+FVector(0,0,318),FireColor[Level],4800,1000,true);
    }
    Place(Detail,TEXT("VesperDais"),NAME_None,Boss+FVector(0,0,3.6),FVector(101));
    Place(Detail,TEXT("FloorRose"),NAME_None,Boss+FVector(0,0,4),FVector(130));
    // Inner choir behind the selection dais, well outside the playable encounter.
    if(HeroPosition.Equals(Boss+FVector(0,0,5),1))
    {
        for(int32 J=-3;J<=3;J++)
        {
            const FVector Choir=Boss+FVector(J*174,-399,0);
            Place(Masonry,TEXT("Block"),Slate,Choir+FVector(0,0,190),FVector(176,48,393));
            Place(Detail,TEXT("Lancet"),NAME_None,Choir+FVector(0,30,0),FVector(120),FRotator(0,90,0));
            if(J%2==0) Place(Detail,TEXT("SunPennant"),NAME_None,Choir+FVector(0,72,287),FVector(119),FRotator(0,90,0));
            Place(Detail,TEXT("VesperFern"),NAME_None,Choir+FVector(0,119,0),FVector(106),FRotator(0,90,0));
            Place(Detail,TEXT("AutumnDrift"),NAME_None,Choir+FVector(0,171,2),FVector(120));
            if(J%2) Lamp(Detail,Choir+FVector(0,121,99),FLinearColor(1,.36,.09),2300,391,false);
        }
    }
    const FIntPoint Camps[] = {{6,8},{6,7},{6,12}};
    // One broken procession. Keep scenic props in the wall margin, outside the walking line.
    const FName Remains[]={TEXT("ChoirBier"),TEXT("ChoirThorn"),TEXT("ChoirBell")};
    const FIntPoint ChoirRoute[][4]={
        {{3,6},{9,5},{11,12},{15,1}},
        {{3,5},{9,1},{13,7},{14,13}},
        {{2,11},{3,4},{9,1},{16,5}}
    };
    for(const FIntPoint& C : ChoirRoute[Level])
    {
        FVector Wall=FVector::ZeroVector;
        for(const FIntPoint& D : {FIntPoint(0,-1),FIntPoint(1,0),FIntPoint(-1,0),FIntPoint(0,1)})
            if(!Cell(C.X+D.X,C.Y+D.Y)) { Wall=FVector(D.X,D.Y,0); break; }
        if(Wall.IsNearlyZero() || !IsWalkable(C)) continue;
        const FVector Site=Center(C)+Wall*114+FVector(0,0,2);
        const FVector Across=FVector::CrossProduct(Wall,FVector::UpVector);
        const FRotator Rot=(-Wall).Rotation();
        Place(Detail,Remains[Level],NAME_None,Site,FVector(92),Rot);
        for(int32 Side : {-1,1})
        {
            const FVector Edge=Site+Across*Side*108;
            Place(Detail,TEXT("AutumnDrift"),NAME_None,Edge-Wall*48,FVector(97),Rot,false);
            Place(Detail,TEXT("ShaleFall"),NAME_None,Edge,FVector(69),Rot);
            Place(Detail,TEXT("Votive"),NAME_None,Edge-Wall*19,FVector(48),Rot);
        }
        Lamp(Detail,Site-Wall*72+FVector(0,0,124),FireColor[Level],1800,426);
    }
    const FIntPoint Watch[]={{11,12},{13,7},{5,4}};
    if(IsExpedition()) DressExpedition();
    else
    {
        AddEnemy(5,Center(Watch[Level])+FVector(0,52,0));
        if(Level>0) AddEnemy(5,Center(Level==1 ? FIntPoint(6,2) : FIntPoint(14,11)));
        AddEnemy(4,Center(Camps[Level]));
    }
    if(Finale()) AddEnemy(3,Boss);
    const FVector Exit = Center(Layout->Exit);
    FireGate = Group(TEXT("Fire gate"),Exit);
    Piece(FireGate,TEXT("Cylinder"),TEXT("Iron"),Exit+FVector(0,0,21),FVector(199,199,39));
    for (int32 I=0;I<10;I++)
    {
        const FVector Ray = FVector::ForwardVector.RotateAngleAxis(I*36,FVector::UpVector);
        Piece(FireGate,TEXT("Block"),TEXT("Bronze"),Exit+Ray*83+FVector(0,0,43),FVector(23,9,7),Ray.Rotation());
    }
    Piece(FireGate,TEXT("Crystal"),Warm,Exit+FVector(0,0,93),FVector(29,29,91),FRotator(6,39,-7),false);
    for (const auto& Entry : Batches) Entry.Value->RegisterComponent();
}

// All pose keys below use the actor's forward, right and up axes. Convert each
// delta through the animated parent so retargeted bone rolls do not flip limbs.
namespace
{
    struct FDenPose
    {
        UPoseableMeshComponent* P;
        const FReferenceSkeleton& S;
        TArray<FTransform>& B;
        explicit FDenPose(UPoseableMeshComponent* In) :
            P(In), S(In->GetSkinnedAsset()->GetRefSkeleton()), B(In->BoneSpaceTransforms) {}
        FQuat ParentFrame(int32 Bone) const
        {
            FQuat Q=FQuat::Identity;
            for(int32 I=S.GetParentIndex(Bone);I>=0;I=S.GetParentIndex(I))
                Q=B[I].GetRotation()*Q;
            return (P->GetRelativeRotation().Quaternion()*Q).GetNormalized();
        }
        void Bend(FName Joint,double Pitch,double Yaw=0,double Roll=0)
        {
            int32 I=P->GetBoneIndex(Joint);
            if(!B.IsValidIndex(I)) return;
            const FQuat Frame=ParentFrame(I);
            B[I].SetRotation((Frame.Inverse()*FRotator(Pitch,Yaw,Roll).Quaternion()*Frame*B[I].GetRotation()).GetNormalized());
        }
        void Both(const TCHAR* Left,const TCHAR* Right,float Pitch,float Yaw,float Roll)
        {
            Bend(Left,Pitch,-Yaw,-Roll);
            Bend(Right,Pitch,Yaw,Roll);
        }
        void Restore() { B=S.GetRefBonePose(); }
        void Publish(){ P->RefreshBoneTransforms(); P->UpdateChildTransforms(); }
    };
    float Ramp(float T,float Start,float End){return FMath::SmoothStep(Start,End,T);}
    float Accent(float T,float Peak,float End){return Ramp(T,0,Peak)*(1-Ramp(T,Peak,End));}
}

UPoseableMeshComponent* AGoblinDenMode::DressRig(AActor* HostActor,const FString& Name)
{
    const FString Path=TEXT("/Game/GoblinDen/Cathedral/")+Name+TEXT(".")+Name;
    auto* Asset=LoadObject<USkeletalMesh>(nullptr,*Path);
    if(!Asset) return nullptr;
    auto* P=NewObject<UPoseableMeshComponent>(HostActor);
    HostActor->AddInstanceComponent(P);
    P->SetupAttachment(HostActor->GetRootComponent());
    P->SetSkinnedAssetAndUpdate(Asset);
    P->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    P->RegisterComponent();
    FDenPose Pose(P);
    Pose.Restore(); Pose.Publish();
    UE_LOG(LogTemp,Display,TEXT("DEN SKIN %s bones %d"),*Name,Pose.B.Num());
    return P;
}

void AGoblinDenMode::Cloth(float Delta)
{
    auto* C=TrainRig.Get();
    if(!C || !Hero.Actor) return;
    FDenPose Pose(C);
    Pose.Restore();
    const FRotator R=Hero.Actor->GetActorRotation();
    const FVector Local=R.UnrotateVector(Hero.MoveVelocity);
    const float Spin=FMath::Clamp(FMath::FindDeltaAngleDegrees(LastHeading,float(R.Yaw))/FMath::Max(.009f,Delta),-710.f,710.f);
    LastHeading=R.Yaw;
    const float Air=FMath::Clamp(Local.X/500.,0.,1.);
    const float BurstSpeed=DashTime>0 ? FMath::Sin(PI*DashTime/.19f) : 0;
    const float Wave=FMath::Sin(Clock*3.1f)+.45f*FMath::Sin(Clock*6.15f);
    const float Flex[]={15,22,18,12};
    const float Collapse=Champion.Death>=0 ? Ramp(Champion.Death,.13f,.9f) : 0;
    // Anchor at the spine, propagate angular momentum toward the hem. The
    // rear cone limits leg penetration when stopping or running backwards.
    const FVector Goal=FVector(-4-19*Air-30*BurstSpeed+Wave*1.7+FMath::Min(0.,R.Pitch)*.55,
        -.035*Spin, FMath::Clamp(Local.Y*.046,-22.,22.)+.012*Spin+Wave*2)*(1-Collapse);
    for(float Remain=FMath::Min(.12f,Delta);Remain>0;Remain-=1.f/120)
    {
        const float H=FMath::Min(1.f/120,Remain);
        for(int32 I=0;I<5;++I)
        {
            const float W=Flex[ClassIndex]+12-I*2.5f;
            FVector Aim=I==0 ? Goal*.64 : FoldAngle[I-1]*.69+Goal*(.37+.032*I);
            Aim.X+=I*.63*FMath::Sin(Clock*5.4-I*.72)*(1-Collapse);
            FoldSpeed[I]+=((Aim-FoldAngle[I])*(W*W)-FoldSpeed[I]*(1.52*W))*H;
            FoldAngle[I]+=FoldSpeed[I]*H;
            FoldAngle[I].X=FMath::Clamp(FoldAngle[I].X,-61.,2.);
        }
    }
    for(int32 I=0;I<5;++I)
    {
        const FVector A=FoldAngle[I]-(I>0 ? FoldAngle[I-1] : FVector::ZeroVector);
        Pose.Bend(FName(*FString::Printf(TEXT("Fold%d"),I)),A.X,A.Y,A.Z);
    }
    // A small amount of collar motion follows the gait without doubling the rig's tilt.
    const float Collar=ClassIndex==0 ? 159 : 146;
    // The train hangs from the actor root. A run cycle moves the spine inside
    // that actor, so follow the whole spine delta or the collar stays in the air.
    FVector Ride = FVector::ZeroVector;
    if(Hero.Posed)
    {
        const FName Joint=ClassIndex==1 || ClassIndex==2 ? TEXT("Spine02") : TEXT("spine_03");
        const int32 JointId=Hero.Posed->GetBoneIndex(Joint);
        if(JointId!=INDEX_NONE && Hero.Posed->GetSkinnedAsset())
        {
            const auto& Ref=Hero.Posed->GetSkinnedAsset()->GetRefSkeleton();
            FTransform Bind=Ref.GetRefBonePose()[JointId];
            for(int32 Parent=Ref.GetParentIndex(JointId); Parent>=0; Parent=Ref.GetParentIndex(Parent))
                Bind*=Ref.GetRefBonePose()[Parent];
            const FVector Rest=Hero.Posed->GetRelativeTransform().TransformPosition(Bind.GetTranslation());
            const FVector Live=Hero.Posed->GetSocketTransform(Joint,RTS_Actor).GetLocation();
            Ride=Live-Rest;
            ShoulderLead=Ride.Z;
        }
    }
    const float Press=Champion.Death>=0 ? Ramp(Champion.Death/Champion.Duration,.35,.78) : 0;
    C->SetRelativeScale3D(FVector(1-.65f*Press,1,1));
    C->SetRelativeLocation(FVector(-.9f,0.f,Collar+2*Champion.Hit)+Ride);
    Pose.Publish();
}

void AGoblinDenMode::BeginGesture(FDenFoe& E,EGesture Gesture,float Wind,float Follow)
{
    FAct& A=Performers.FindOrAdd(E.Body.Actor);
    A.Gesture=Gesture; A.Wind=Wind; A.Follow=Follow; A.Age=0;
    // Keep the legs under the anticipation. The authored upper body curve
    // reaches contact on the same tick as the attack's actual damage.
    if(E.Type!=5) SetMotion(E.Body,0);
}

void AGoblinDenMode::HitPose(FDenFoe& E,bool Heavy)
{
    if(!E.Body.Actor) return;
    FAct& A=Performers.FindOrAdd(E.Body.Actor);
    const FVector HitRay=E.Body.Actor->GetActorRotation().UnrotateVector(E.Position-HeroPosition);
    A.Side=FMath::Abs(HitRay.Y)>9 ? FMath::Sign(HitRay.Y) : FMath::Sin(A.Offset)>0 ? 1 : -1;
    A.Hit=Heavy ? .37f : .235f;
    A.Force=(Heavy ? 1.f : .63f)*(E.Type==3 ? .58f : E.Type==2 ? .78f : 1.f);
    if(E.Health>0) return;
    E.Phase=E.RushLeft=0;
    if(E.Type==4) UpdateChargeMark(E);
    if(E.Seal.IsValid()) E.Seal->SetVisibility(false);
    A.Death=0; A.Anchor=E.Body.Actor->GetActorLocation(); A.Heading=E.Body.Actor->GetActorRotation();
    if(E.Body.Posed) A.Captured=E.Body.Posed->BoneSpaceTransforms;
    auto* Player=Cast<USkeletalMeshComponent>(E.Body.Mesh);
    UAnimationAsset* Clip=Animations.FindRef(E.Body.Model+TEXT("6"));
    A.NativeFall=(Player && Clip);
    A.Duration=E.Type==3 ? 1.58f : E.Type==4 ? 1.29f : E.Type==5 ? 1.16f : E.Type==2 ? 1.08f : .88f;
    if(A.NativeFall)
    {
        Player->PlayAnimation(Clip,false);
        Player->SetPlayRate(0);
    }
    A.Gesture=EGesture::None;
}




void AGoblinDenMode::Rehearse(float Delta)
{
    for(auto& E:Foes)
    {
        FDenBody& B=E.Body;
        if(!B.Actor) continue;
        FAct* State=Performers.Find(B.Actor);
        if(!State) continue;
        FAct& A=*State;
        const bool Down=A.Death>=0;
        if(!Down && E.Health<=0) continue;
        if(IsExpedition())
        {
            const bool Remote=!Down && FVector::DistSquared2D(E.Position,HeroPosition)>FMath::Square(2200.f);
            if(auto* Gait=Cast<USkeletalMeshComponent>(B.Mesh); Gait && Gait->IsComponentTickEnabled()==Remote)
                Gait->SetComponentTickEnabled(!Remote);
            if(Remote) continue;
        }
        if(Down)
        {
            A.Death+=Delta;
            if(A.Death>A.Duration+(E.Type==3 ? 1.55f : .82f))
            {
                Performers.Remove(B.Actor);
                B.Actor->Destroy();
                B=FDenBody{};
                continue;
            }
        }
        if(!B.Posed) continue;
        const bool Hymn=E.Type==5;
        const bool Spider=B.Model==TEXT("Broodmother");
        const float Fall=Down ? FMath::Min(A.Death/A.Duration,1.f) : 0;
        const float Settle=Ramp(Fall,.25f,.78f);
        const float Wave=Clock*3.23f+A.Offset;
        const float Sway=FMath::Sin(Wave);
        FDenPose P(B.Posed);
        auto* Driver=Cast<USkeletalMeshComponent>(B.Mesh);
        if(Down && A.NativeFall && Driver)
        {
            if(auto* Inst=Driver->GetSingleNodeInstance())
            {
                Inst->SetPosition(Inst->GetLength()*FMath::Min(.995f,Fall),false);
                Driver->RefreshBoneTransforms();
            }
        }
        if(Driver && Driver->GetBoneSpaceTransforms().Num()==P.B.Num()) P.B=Driver->GetBoneSpaceTransforms();
        else P.Restore();
        if(!Down && B.BlendLeft>0 && B.Transition.Num()==P.B.Num())
        {
            B.BlendLeft=FMath::Max(0.f,B.BlendLeft-Delta);
            const float Alpha=Ramp(B.BlendLength-B.BlendLeft,0,B.BlendLength);
            for(int32 J=0;J<P.B.Num();++J) P.B[J].Blend(B.Transition[J],P.B[J],Alpha);
            if(B.BlendLeft<=0) B.Transition.Reset();
        }
        if(Down)
        {
            if(A.Captured.Num()==P.B.Num())
            {
                const float Blend=Ramp(Fall,0,.17f);
                for(int32 J=0;J<P.B.Num();++J) P.B[J].Blend(A.Captured[J],P.B[J],Blend);
            }
            const float Fade=Ramp(A.Death,A.Duration+(E.Type==3 ? .86f : .36f),A.Duration+(E.Type==3 ? 1.53f : .8f));
            FVector Land=A.Anchor;
            FRotator FacingDown=A.Heading;
            if(Spider)
            {
                P.Bend(TEXT("Thorax"),18*Accent(Fall,.18,.51),0,A.Side*18*Settle);
                P.Bend(TEXT("Abdomen_1"),-32*Settle);
                for(int32 J=1;J<=4;J++) for(int32 K:{-1,1})
                {
                    const float Fold=Ramp(Fall,J*.048f,.52f+J*.075f);
                    const FString Key=FString::Printf(TEXT("Leg_%d_%c"),J,K<0 ? 'L' : 'R');
                    P.Bend(FName(*(Key+TEXT("a"))),0,K*19*Fold,-K*55*Fold);
                    P.Bend(FName(*(Key+TEXT("b"))),0,-K*36*Fold,K*85*Fold);
                    P.Bend(FName(*(Key+TEXT("c"))),0,K*58*Fold,K*72*Fold);
                }
                Land.Z-=46*Settle;
            }
            else if(Hymn)
            {
                const float Fold=Ramp(Fall,.04,.59);
                P.Both(TEXT("Wing_L"),TEXT("Wing_R"),-30*Fold,56*Fold,64*Fold);
                P.Both(TEXT("Pinion_L"),TEXT("Pinion_R"),0,41*Settle,45*Settle);
                P.Both(TEXT("Arm_L"),TEXT("Arm_R"),-55*Fold,16*Fold,0);
                P.Bend(TEXT("Head"),-38*Settle);
                P.Bend(TEXT("Chest"),-29*Settle);
                P.Bend(TEXT("Halo"),25*Settle,0,177*Fall);
                Land.Z=FMath::Lerp(A.Anchor.Z,E.Position.Z+27.,double(Ramp(Fall,0,.63)));
                FacingDown.Pitch=-64*Settle;
                FacingDown.Roll=A.Side*24*Settle;
            }
            else if(!A.NativeFall)
            {
                P.Bend(TEXT("Spine"),-27*Settle);
                P.Both(TEXT("Shin_L"),TEXT("Shin_R"),-49*Settle,0,0);
                FacingDown.Pitch=-84*Settle;
                Land.Z+=19*Settle;
            }
            Land.Z-=Fade*(E.Type==3 ? 185 : 103);
            B.Actor->SetActorLocationAndRotation(Land,FacingDown);
            if(!A.Landed && Fall>=.68f)
            {
                A.Landed=true;
                Burst(E.Position+FVector(0,0,19),TEXT("Dust"),E.Type==3 ? 22 : 7,E.Type==3 ? 260 : 115);
                Sound(TEXT("hit"),E.Position,E.Type==3 ? .71f : .26f);
            }
            P.Publish();
            continue;
        }

        const bool Rush=E.Type==4 && E.Phase<=0 && E.RushLeft>0;
        const float Loaded=E.Phase>0 && A.Wind>0 ? 1-FMath::Clamp(E.Phase/A.Wind,0.f,1.f) : 1;
        const float Wind=A.Gesture!=EGesture::None ? Ramp(Loaded,0,.76f)*(1-Ramp(Loaded,.8f,1.f)) : 0;
        if(E.Phase>0) A.Age=0; else A.Age+=Delta;
        const float Blow=A.Gesture!=EGesture::None ? Ramp(Loaded,.78f,1.f)*(1-Ramp(A.Age,.045f,A.Follow)) : 0;
        if(E.Phase<=0 && A.Age>A.Follow && !Rush) A.Gesture=EGesture::None;
        const float HitLength=A.Force>(E.Type==3 ? .45f : E.Type==2 ? .6f : .78f) ? .37f : .235f;
        const float Rebound=HitLength-A.Hit;
        const float Hit=A.Force*(Accent(Rebound,.064f,HitLength*.77f)-.17f*Accent(Rebound,HitLength*.77f,HitLength));
        A.Hit=FMath::Max(0.f,A.Hit-Delta);
        const float Side=A.Side;
        const float Variation=FMath::Sin(A.Offset);
        if(Hymn)
        {
            const float Rise=Wind*.84f+Blow;
            P.Bend(TEXT("Spine"),Sway*4-8*Wind+19*Hit,7*Variation,6*Hit);
            P.Bend(TEXT("Chest"),5*Wind-26*Blow+13*Hit,9*Hit*Side,3*Sway);
            P.Bend(TEXT("Head"),16*Wind-19*Blow+12*Hit,9*FMath::Cos(Wave*.53f));
            P.Bend(TEXT("Halo"),-8*Wind,0,FMath::Fmod(Clock*16+A.Offset*24+63*Rise,360.f));
            P.Bend(TEXT("Robe"),7*Sway-20*Blow,0,5*FMath::Cos(Wave));
            P.Bend(TEXT("Hem"),9*FMath::Sin(Wave-.89f)-12*Wind,0,6*Sway);
            P.Both(TEXT("Arm_L"),TEXT("Arm_R"),24*Wind+12*Blow-20*Hit,17*Wind-18*Blow,-13*Wind);
            P.Both(TEXT("Elbow_L"),TEXT("Elbow_R"),16*Wind+22*Blow,4*Wind,0);
            P.Both(TEXT("Hand_L"),TEXT("Hand_R"),-15*Blow,12*Rise,0);
            const int32 Orb=P.P->GetBoneIndex(TEXT("Votive"));
            if(Orb>=0) P.B[Orb].AddToTranslation(P.ParentFrame(Orb).UnrotateVector(FVector(31*Wind+42*Blow,0,31*Wind+22*Blow+3*Sway)));
            for(int32 K:{-1,1})
            {
                const float Beat=Wave+.17f*K;
                P.Bend(K<0 ? TEXT("Wing_L") : TEXT("Wing_R"),6*Wind,K*(20+16*Sway-41*Wind+27*Blow),K*(18*FMath::Cos(Beat)-35*Wind+24*Hit));
                P.Bend(K<0 ? TEXT("Pinion_L") : TEXT("Pinion_R"),0,K*17*FMath::Sin(Beat-.76f),K*(21*FMath::Cos(Beat-.65f)-18*Wind));
                P.Bend(K<0 ? TEXT("Tip_L") : TEXT("Tip_R"),0,K*8*Sway,K*19*FMath::Cos(Beat-1.17f));
            }
        }
        else if(Spider)
        {
            const bool Slam=A.Gesture==EGesture::Slam;
            P.Bend(TEXT("Thorax"),(Slam ? 29 : 13)*Wind-14*Blow+24*Hit,Side*14*Hit,5*Sway);
            P.Bend(TEXT("Head"),13*Wind-31*Blow+27*Hit);
            P.Bend(TEXT("Abdomen_1"),19*Blow-11*Wind);
            P.Both(TEXT("Palp_La"),TEXT("Palp_Ra"),18*Wind,36*Wind-24*Blow,0);
            P.Both(TEXT("Leg_1_La"),TEXT("Leg_1_Ra"),43*Wind-23*Blow,12*Wind,0);
            P.Both(TEXT("Leg_2_La"),TEXT("Leg_2_Ra"),(Slam ? 44 : 8)*Wind,0,15*Hit);
        }
        else
        {
            const float Gait=(B.Motion==1 || B.Motion==5) ? 1 : 0;
            const float Stride=FMath::Sin(Clock*(E.Type==0 ? 13 : 8.4f)+A.Offset);
            const float Mass=E.Type==2 || E.Type==3 ? .58f : 1.f;
            const float Coil=E.Type==0 ? -15-11*Gait : E.Type==1 ? -8 : -3;
            P.Bend(TEXT("Spine"),Coil+2*Sway+Hit*29,Variation*5+Side*Hit*23,Stride*Gait*4*Mass+Hit*Side*12);
            P.Bend(TEXT("Chest"),Hit*15-4*Sway,4*Variation-9*Hit*Side);
            P.Bend(TEXT("Head"),-Coil*.69-17*Hit,9*Variation+4*Sway,Hit*Side*28);
            P.Both(TEXT("Arm_L"),TEXT("Arm_R"),-22*Hit,0,-21*Hit);
            if(E.Type==1)
            {
                P.Bend(TEXT("Tail1"),0,19*Sway);
                P.Bend(TEXT("Tail2"),0,21*FMath::Sin(Wave-.74f));
                P.Both(TEXT("Frill_L"),TEXT("Frill_R"),0,16*Wind,9*Sway);
            }
            switch(A.Gesture)
            {
            case EGesture::Bite:
                P.Bend(TEXT("Chest"),27*Wind-41*Blow,Wind*11*Variation);
                P.Bend(TEXT("Neck"),19*Wind+24*Blow);
                P.Bend(TEXT("Jaw"),-44*Wind-8*Blow);
                P.Both(TEXT("Arm_L"),TEXT("Arm_R"),-34*Wind+53*Blow,0,-22*Wind);
                break;
            case EGesture::Spit:
                // Coil the throat, lead with a single claw and counterbalance with the tail.
                P.Bend(TEXT("Spine"),22*Wind-29*Blow,15*Wind-13*Blow);
                P.Bend(TEXT("Neck"),16*Wind+17*Blow);
                P.Bend(TEXT("Head"),6*Wind-4*Blow,-17*Wind+12*Blow);
                P.Bend(TEXT("Jaw"),-24*Wind-43*Blow);
                P.Bend(TEXT("Arm_L"),63*Wind+47*Blow,12*Wind,-5);
                P.Bend(TEXT("Arm_R"),-21*Wind+13*Blow,-8*Wind,6);
                P.Bend(TEXT("Forearm_L"),31*Wind,-17*Wind);
                P.Bend(TEXT("Tail2"),17*Wind,31*Wind-37*Blow);
                break;
            case EGesture::Chant:
                P.Bend(TEXT("Spine"),19*Wind-22*Blow);
                P.Bend(TEXT("Head"),26*Wind-9*Blow);
                P.Bend(TEXT("Jaw"),-18*Wind-36*Blow);
                P.Both(TEXT("Arm_L"),TEXT("Arm_R"),48*Wind+66*Blow,28*Wind,-39*Wind);
                P.Both(TEXT("Forearm_L"),TEXT("Forearm_R"),27*Wind,0,-18*Blow);
                break;
            case EGesture::Slam:
                P.Bend(TEXT("Spine"),17*Wind-34*Blow);
                P.Bend(TEXT("Chest"),11*Wind-23*Blow,13*Wind*Variation);
                P.Both(TEXT("Arm_L"),TEXT("Arm_R"),120*Wind+75*Blow,0,-22*Wind);
                P.Both(TEXT("Forearm_L"),TEXT("Forearm_R"),42*Wind-8*Blow,-15*Wind,0);
                P.Bend(TEXT("Head"),-22*Wind+32*Blow);
                break;
            case EGesture::Rush:
                P.Bend(TEXT("Chest"),-30*Wind-(Rush ? 23 : 0),-16*Wind);
                P.Bend(TEXT("Head"),-16*Wind+(Rush ? 14 : 0));
                P.Bend(TEXT("Arm_R"),-35*Wind+(Rush ? 26 : 0),-21*Wind);
                P.Bend(TEXT("Arm_L"),54*Wind+(Rush ? 49 : 0),18*Wind);
                break;
            case EGesture::Rake:
            case EGesture::Cleave:
                P.Bend(TEXT("Spine"),-12*Blow,44*Wind-49*Blow);
                P.Bend(TEXT("Arm_R"),77*Wind+64*Blow,37*Wind-59*Blow,-11*Wind);
                P.Bend(TEXT("Arm_L"),-16*Blow,-22*Wind);
                break;
            default:break;
            }
        }
        P.Publish();
    }
}


void AGoblinDenMode::HeroPose(float Delta)
{
    FDenPose P(Hero.Posed);
    const bool Scout=ClassIndex==1 || ClassIndex==2;
    const float Speed=FMath::Clamp(Hero.MoveVelocity.Size2D()/520.,0.,1.);
    const float Stride=Speed*FMath::Sin(GaitPhase);
    const float T=.34f-Champion.Hit;
    const float Hit=Champion.Force*(Accent(T,.058f,.24f)-.16f*Accent(T,.246f,.34f));
    Champion.Hit=FMath::Max(0.f,Champion.Hit-Delta);
    const float Wind=ImpactPending ? Ramp(1-AttackPhase/FMath::Max(.001f,DrawTime),0,.86f) : 0;
    const float Lead=(AttackWait>0 && !ImpactPending) ? Ramp(AttackWait,0,.21f) : 0;
    const float DashLean=DashTime>0 ? FMath::Sin(PI*DashTime/.19f) : 0;
    const float Breath=FMath::Sin(Clock*(ClassIndex==1 ? 3.67f : 2.1f));
    const float H=Hit*(ClassIndex==0 ? .67f : 1);
    const float S=Champion.Side;
    const FName Spine=Scout ? TEXT("Spine01") : TEXT("spine_01");
    const FName Chest=Scout ? TEXT("Spine02") : TEXT("spine_03");
    P.Bend(Spine,H*22,H*S*18,H*S*13);
    P.Bend(Chest,11*H,-H*S*5,-H*S*6);
    P.Bend(TEXT("Head"),-11*H,6*H*S,11*H*S);
    if(ClassIndex==0)
    {
        const float Hand=Combo==1 ? -1 : 1;
        const float Guard=Strike==2 ? Wind : 0;
        P.Bend(Spine,-6*Speed-9*DashLean+Breath*1.4,Stride*7+Hand*(18*Wind-23*Lead),-8*Guard);
        P.Bend(Chest,-13*Guard+4*Wind-8*Lead,Hand*(9*Wind-12*Lead));
        P.Bend(TEXT("upperarm_r"),13*Wind+18*Guard,-9*Lead,-10*H);
        P.Bend(TEXT("upperarm_l"),23*Guard-18*H,12*Guard,9*H);
        P.Bend(TEXT("Head"),6*Speed+6*Guard,-Hand*13*(Wind-Lead));
    }
    if(ClassIndex==1)
    {
        const float Cross=Combo==1 ? 1 : -1;
        const float Twist=Strike==3 && Lead>0 ? 19*FMath::Sin(AttackWait*26) : Cross*(21*Wind-22*Lead);
        P.Bend(Spine,-6-12*Speed-14*DashLean+4*Wind-9*Lead,11*Stride+Twist,6*Stride);
        P.Bend(TEXT("Head"),8+9*Speed,-Twist*.69f);
    }
    if(ClassIndex==2)
    {
        const float Relax=1-ArmLift;
        P.Bend(Spine,-5*Speed*Relax-9*DashLean,9*Stride*Relax,3*Stride*Relax);
        P.Bend(Chest,Strike==3 ? 14*Wind : ReleaseAge<.11f ? 4*Lead : 0);
    }
    if(ClassIndex==3)
    {
        const float Cast=Strike==3 ? 1 : .63;
        P.Bend(Spine,4*Speed+2*Breath+Wind*8-Lead*12,-9*Stride-21*Wind+19*Lead,6*Wind);
        P.Bend(Chest,7*Wind-8*Lead,-11*Wind);
        P.Bend(TEXT("Head"),9*Wind-4*Speed,19*Wind-11*Lead);
        P.Bend(TEXT("upperarm_l"),Cast*(44*Wind+34*Lead)+7*Breath-21*H,-22*Wind,32*Wind);
        P.Bend(TEXT("lowerarm_l"),19*Wind+11*Lead);
        P.Bend(TEXT("upperarm_r"),14*Wind-13*Lead,10*Wind-18*Lead);
    }
}

void AGoblinDenMode::FallHero(float Delta)
{
    FAct& A=Champion;
    A.Death+=Delta;
    const float T=FMath::Min(1.f,A.Death/A.Duration);
    const float Kneel=Ramp(T,.06f,.42f), Fall=Ramp(T,.31f,.78f);
    const float Bounce=Accent(T-.78f,.065f,.20f);
    const bool Scout=ClassIndex==1 || ClassIndex==2;
    const float S=A.Side;
    if(Hero.Posed && Hero.Posed->BoneSpaceTransforms.Num()==A.Captured.Num())
    {
        FDenPose P(Hero.Posed);
        P.B=A.Captured;
        const float Knee=Kneel*(1-.77f*Fall);
        P.Bend(Scout ? TEXT("LeftUpLeg") : TEXT("thigh_l"),49*Knee,0,12*Kneel);
        P.Bend(Scout ? TEXT("RightUpLeg") : TEXT("thigh_r"),31*Knee,0,-9*Kneel);
        P.Bend(Scout ? TEXT("LeftLeg") : TEXT("calf_l"),-89*Knee);
        P.Bend(Scout ? TEXT("RightLeg") : TEXT("calf_r"),-72*Knee);
        P.Bend(Scout ? TEXT("Spine01") : TEXT("spine_01"),-21*Knee+7*Bounce,7*S*Fall);
        P.Bend(TEXT("Head"),-27*Kneel+12*Fall,S*22*Fall);
        if(!Scout) P.Both(TEXT("upperarm_l"),TEXT("upperarm_r"),-22*Kneel,0,-24*Fall);
        P.Publish();
    }
    const float Arc=Fall*86-6*Bounce;
    const FVector Away=(A.Anchor-HeroPosition).GetSafeNormal2D();
    const FVector Axis=FVector::CrossProduct(FVector::UpVector,Away);
    const FQuat Drop(Axis,FMath::DegreesToRadians(Arc));
    const FRotator R=(Drop*FRotator(0,A.Heading.Yaw+S*Fall*12,0).Quaternion()).Rotator();
    const FVector SlideTo=SweepStep(HeroPosition,Away*(86*Ramp(T,0,.4f)),46);
    const FVector At=SlideTo+FVector(0,0,-23*Kneel*(1-Fall)+19*Fall+4*Bounce);
    Hero.Actor->SetActorLocationAndRotation(At,R);
    if(GearActor) GearActor->SetActorLocationAndRotation(At,R);
    if(!A.Landed && T>=.75f)
    {
        A.Landed=true;
        Burst(At+Away*97,TEXT("Dust"),14,207);
        Sound(TEXT("hit"),At,.79f);
    }
    if(A.Death>=A.Duration+.32f) Screen=4;
}


FDenBody AGoblinDenMode::Body(const FString& Folder,FVector Position,float Height,FName Fallback)
{
    FDenBody Result;
    Result.Model = Folder;
    Result.Actor = Group(Folder,Position);
    if(FastProfile && IsExpedition() && Surfaces.Contains(TEXT("FootprintShade")))
    {
        const float Width=Height*(Folder==TEXT("Broodmother") ? 2.4f : .96f);
        Piece(Result.Actor,TEXT("VigilGround"),TEXT("FootprintShade"),Position+FVector(0,0,4),
              FVector(Width,Width*.86f,100),FRotator::ZeroRotator,false)->SetAbsolute(false,true,false);
    }
    const bool Orc = Folder == TEXT("Ironjaw");
    const FString ArtFolder = FString(TEXT("/Game/GoblinDen/Art/"))+(Orc ? FString(TEXT("Cyclops")) : Folder);
    const FString CombatFolder = FString(TEXT("/Game/GoblinDen/Combat/"))+Folder;
    const FString ForgeFolder = FString(TEXT("/Game/GoblinDen/Forge/"))+Folder;
    TArray<FAssetData> Assets;
    FAssetRegistryModule& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry"));
    const auto IsRig = [](const FAssetData& Row)
    {
        return Row.AssetClassPath == USkeletalMesh::StaticClass()->GetClassPathName();
    };
    if (Folder == TEXT("Knight") || Folder == TEXT("Mage"))
        Registry.Get().GetAssetsByPath(FName(*(ForgeFolder+TEXT("/Darkplates"))),Assets,true);
    else if (Folder == TEXT("Blade") || Folder == TEXT("Archer"))
        Registry.Get().GetAssetsByPath(FName(*(ForgeFolder+TEXT("/Grab3D"))),Assets,true);
    const bool Detailed = Assets.ContainsByPredicate(IsRig);
    if (!Detailed)
    {
        Assets.Reset();
        Registry.Get().GetAssetsByPath(FName(*ForgeFolder),Assets,true);
    }
    const bool Forged = Assets.ContainsByPredicate(IsRig);
    if (!Forged)
    {
        Assets.Reset();
        Registry.Get().GetAssetsByPath(FName(*CombatFolder),Assets,true);
    }
    if (Assets.IsEmpty()) Registry.Get().GetAssetsByPath(FName(*ArtFolder),Assets,true);
    USkeletalMesh* Winner = nullptr;
    for (const FAssetData& Row : Assets)
    {
        if (Row.AssetClassPath != USkeletalMesh::StaticClass()->GetClassPathName()) continue;
        USkeletalMesh* Candidate = Cast<USkeletalMesh>(Row.GetAsset());
        if (Candidate && (!Winner || Candidate->GetBounds().SphereRadius > Winner->GetBounds().SphereRadius)) Winner = Candidate;
    }
    const bool Crowd=FastProfile && IsExpedition() && Winner &&
        (Folder==TEXT("Stalker") || Folder==TEXT("Spitter") || Folder==TEXT("Cyclops") || Orc);
    if(Crowd)
    {
        const FString Name=Winner->GetName();
        const FString Path=FString::Printf(TEXT("/Game/GoblinDen/Crowd/%s.%s"),*Name,*Name);
        if(auto* Lean=LoadObject<USkeletalMesh>(nullptr,*Path); Lean && Lean->GetSkeleton()==Winner->GetSkeleton())
            Winner=Lean;
    }
    if (Winner)
    {
        auto* Mesh = NewObject<USkeletalMeshComponent>(Result.Actor);
        Result.Actor->AddInstanceComponent(Mesh);
        Mesh->SetupAttachment(Result.Actor->GetRootComponent());
        Mesh->SetSkeletalMesh(Winner);
        // The glTF rigs face Unreal +Y after import. The gameplay actor faces +X.
        Mesh->SetRelativeRotation(FRotator(0,-90,0));
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);
        Mesh->RegisterComponent();
        const FBoxSphereBounds Bounds = Winner->GetBounds();
        double BodyHeight = 2*Bounds.BoxExtent.Z;
        if (Forged)
        {
            // Preserve body height when a forged weapon extends above the head.
            if (Folder == TEXT("Knight")) BodyHeight = Detailed ? 186 : 194;
            else if (Folder == TEXT("Blade")) BodyHeight = Detailed ? 178 : 171;
            else if (Folder == TEXT("Archer")) BodyHeight = Detailed ? 172 : 182;
            else if (Folder == TEXT("Mage")) BodyHeight = Detailed ? 172 : 183;
        }
        const float Ratio = Height / FMath::Max(1.0, BodyHeight);
        Result.RigScale = Ratio;
        Mesh->SetRelativeScale3D(FVector(Ratio));
        Mesh->SetRelativeLocation(FVector(0,0,-(Bounds.Origin.Z-Bounds.BoxExtent.Z)*Ratio));
        Result.Mesh = Mesh;
        // The original single-node player drives the captured gait and torso.
        // Only the final, corrected pose and its bone-mounted equipment are visible.
        USkinnedMeshComponent* DisplayRig = Mesh;
        {
            auto* Posed = NewObject<UPoseableMeshComponent>(Result.Actor);
            Result.Actor->AddInstanceComponent(Posed);
            Posed->SetupAttachment(Result.Actor->GetRootComponent());
            Posed->SetSkinnedAssetAndUpdate(Winner);
            if(Crowd) Posed->SetForcedLOD(Winner->GetLODNum());
            Posed->SetRelativeTransform(Mesh->GetRelativeTransform());
            Posed->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Posed->RegisterComponent();
            Mesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
            Mesh->SetVisibility(false);
            Mesh->SetCastShadow(false);
            Result.Posed = Posed;
            DisplayRig = Posed;
            if (Folder==TEXT("Blade") || Folder==TEXT("Archer"))
            {
            for(int32 I=0;I<2;I++)
                Fists[I]=Piece(Result.Actor,FName(*(Folder+(I ? TEXT("GripR") : TEXT("GripL")))),NAME_None,Position,FVector(100*Ratio));
            if (Fists[0]->GetStaticMesh() && Fists[1]->GetStaticMesh())
            {
                // Use the animated props in place of the embedded rigid extras.
                for (int32 Id=0;Id<Winner->GetMaterials().Num();++Id)
                {
                    const FSkeletalMaterial& Slot = Winner->GetMaterials()[Id];
                    const FString Key = Slot.MaterialSlotName.ToString()+GetNameSafe(Slot.MaterialInterface.Get());
                    if (Key.Contains(TEXT("Blackened_Steel")) || Key.Contains(TEXT("Honed_Steel")) ||
                        Key.Contains(TEXT("Stained_Yew")) || Key.Contains(TEXT("Waxed_Linen")) ||
                        Key.Contains(TEXT("Oxhide")) || Key.Contains(TEXT("Tarnished_Bronze")))
                        for (int32 LOD=0;LOD<Winner->GetLODNum();++LOD)
                            Posed->ShowMaterialSection(Id,Id,false,LOD);
                }
            }
            if (Folder==TEXT("Archer") && Shapes.FindRef(TEXT("ThornCrescent")))
            {
                Crescent = Piece(Result.Actor,TEXT("ThornCrescent"),NAME_None,Position,FVector(100*Ratio));
                HeldFlight = Piece(Result.Actor,TEXT("ThornFlight"),NAME_None,Position,FVector(100*Ratio));
                UpperThread = Piece(Result.Actor,TEXT("Cylinder"),TEXT("Cold"),Position,FVector(1),FRotator::ZeroRotator,false);
                LowerThread = Piece(Result.Actor,TEXT("Cylinder"),TEXT("Cold"),Position,FVector(1),FRotator::ZeroRotator,false);
            }
            }
        }
        // Align in the reference pose, then let the bone drive each rigid piece during animation.
        const auto Fit = [&](FName Shape, FName Bone, float Scale, FVector Offset, FName Tip = NAME_None)
        {
            const int32 Index = Mesh->GetBoneIndex(Bone);
            if (Index == INDEX_NONE || !Shapes.Contains(Shape))
            {
                UE_LOG(LogTemp, Warning, TEXT("Unmatched fitting %s / %s"),*Shape.ToString(),*Bone.ToString());
                return;
            }
            const FReferenceSkeleton& Skeleton = Winner->GetRefSkeleton();
            FTransform Bind = Skeleton.GetRefBonePose()[Index];
            for (int32 Parent = Skeleton.GetParentIndex(Index); Parent != INDEX_NONE; Parent = Skeleton.GetParentIndex(Parent))
                Bind *= Skeleton.GetRefBonePose()[Parent];
            FQuat Local = Bind.GetRotation().Inverse() * Mesh->GetRelativeRotation().Quaternion().Inverse();
            if (!Tip.IsNone())
            {
                const int32 End = Mesh->GetBoneIndex(Tip);
                if (End == INDEX_NONE || Skeleton.GetParentIndex(End) != Index) return;
                const FVector Span = Mesh->GetRelativeRotation().RotateVector(
                    Bind.TransformVector(Skeleton.GetRefBonePose()[End].GetTranslation())) * Ratio;
                if (Span.IsNearlyZero()) return;
                Scale = Span.Size() * .01f;
                Local = Local * FRotationMatrix::MakeFromXZ(Span,FVector::UpVector).ToQuat();
            }
            const FName Reduced=Crowd ? FName(*(TEXT("Crowd_")+Shape.ToString())) : NAME_None;
            const bool ReducedPart=Shapes.Contains(Reduced);
            auto* Part = Piece(Result.Actor,ReducedPart?Reduced:Shape,NAME_None,Position,FVector(100));
            if(ReducedPart) Part->SetForcedLodModel(2);
            Part->AttachToComponent(DisplayRig,FAttachmentTransformRules::SnapToTargetNotIncludingScale,Bone);
            Part->SetAbsolute(false,false,true);
            Part->SetWorldScale3D(FVector(Scale));
            Part->SetRelativeRotation(Local);
            Part->SetRelativeLocation(Bind.InverseTransformVector(Mesh->GetRelativeRotation().UnrotateVector(Offset)/Ratio));
        };
        const bool Heavy = Folder == TEXT("Knight") || Folder == TEXT("Mage");
        const bool Scout = Folder == TEXT("Archer") || Folder == TEXT("Blade");
        if (Heavy || Scout)
        {
            Fit(FName(*FString::Printf(TEXT("RegentCrest%d"),ClassIndex)),TEXT("Head"),Ratio,FVector(0,0,ClassIndex==2 ? 6 : 0));
            Fit(FName(*FString::Printf(TEXT("RegentCollar%d"),ClassIndex)),Scout ? TEXT("Spine02") : TEXT("spine_03"),Ratio,FVector(0,0,5));
            if (Scout || ClassIndex==3)
            {
                const FName Plate(*FString::Printf(TEXT("RegentTasset%d"),ClassIndex));
                Fit(Plate,Scout ? TEXT("LeftUpLeg") : TEXT("thigh_l"),Ratio,FVector::ZeroVector);
                Fit(Plate,Scout ? TEXT("RightUpLeg") : TEXT("thigh_r"),Ratio,FVector::ZeroVector);
                Fit(TEXT("RegentBoot"),Scout ? TEXT("LeftFoot") : TEXT("foot_l"),Ratio,FVector::ZeroVector);
                Fit(TEXT("RegentBoot"),Scout ? TEXT("RightFoot") : TEXT("foot_r"),Ratio,FVector::ZeroVector);
            }
        }
        if (!Forged)
        {
            // Creature body detailing: MI_<Folder>_<Slot> in /Game/GoblinDen/Creatures replaces the plain glTF slot material.
            TArray<FAssetData> Skins;
            Registry.Get().GetAssetsByPath(FName(TEXT("/Game/GoblinDen/Creatures")),Skins,false);
            const FString Prefix = FString(TEXT("MI_"))+(Orc ? FString(TEXT("Cyclops")) : Folder)+TEXT("_");
            for (const FAssetData& Row : Skins)
            {
                const FString Name = Row.AssetName.ToString();
                if (!Name.StartsWith(Prefix)) continue;
                const FName Slot(*Name.RightChop(Prefix.Len()));
                if (DisplayRig->GetMaterialIndex(Slot)!=INDEX_NONE)
                    if (auto* Skin=Cast<UMaterialInterface>(Row.GetAsset())) DisplayRig->SetMaterialByName(Slot,Skin);
            }
        }
        const bool Beast = Folder == TEXT("Cyclops") || Folder == TEXT("Crown") || Folder == TEXT("Ember");
        if (Orc)
        {
            for (const FName Slot : Mesh->GetMaterialSlotNames())
            {
                const FString Key = Slot.ToString();
                if (Key.Contains(TEXT("Skin")) || Key.Contains(TEXT("Cyclops_Eye")) || Key.Contains(TEXT("Eye_Cyclops")))
                    Mesh->SetMaterialByName(Slot,Surfaces.FindRef(TEXT("OrcHide")));
            }
            Lamp(Result.Actor,Position+FVector(144,54,239),FLinearColor(.96,.42,.19),2400,378,false);
            Lamp(Result.Actor,Position+FVector(-78,-116,267),FLinearColor(.45,.65,1),2700,357,false);
            for (const TCHAR* Wrist : {TEXT("Forearm_L"),TEXT("Forearm_R")})
                Fit(TEXT("IronjawCuff"),Wrist,Ratio,FVector::ZeroVector);
            Fit(TEXT("Ironjaw"),TEXT("Head"),Ratio,FVector::ZeroVector);
            Fit(TEXT("IronjawHarness"),TEXT("Chest"),Ratio,FVector::ZeroVector);
            for (const TCHAR* Arm : {TEXT("Arm_L"),TEXT("Arm_R")})
                Fit(TEXT("IronjawGuard"),Arm,Ratio,FVector::ZeroVector);
        }
        else if (Folder==TEXT("Stalker") && Shapes.Contains(TEXT("RVBlindSkull")))
        {
            Fit(TEXT("RVBlindSkull"),TEXT("Head"),Ratio,FVector::ZeroVector);
            Fit(TEXT("RVBlindMantle"),TEXT("Chest"),Ratio,FVector::ZeroVector);
        }
        else if (Folder==TEXT("Spitter") && Shapes.Contains(TEXT("RVTideFrill")))
        {
            Fit(TEXT("RVTideFrill"),TEXT("Head"),Ratio,FVector::ZeroVector);
            Fit(TEXT("RVTideGlands"),TEXT("Chest"),Ratio,FVector::ZeroVector);
        }
        else if (Folder==TEXT("Cyclops") && Shapes.Contains(TEXT("RVCairnBrow")))
        {
            Fit(TEXT("RVCairnBrow"),TEXT("Head"),Ratio,FVector::ZeroVector);
            Fit(TEXT("RVCairnYoke"),TEXT("Chest"),Ratio,FVector::ZeroVector);
        }
        else if (Folder==TEXT("Broodmother") && Shapes.Contains(TEXT("RVMatronFace")))
        {
            Fit(TEXT("RVMatronFace"),TEXT("Head"),Height/165.f,FVector::ZeroVector);
            if(Height>100) Fit(TEXT("RVMatronBrood"),TEXT("Abdomen_1"),1.f,FVector::ZeroVector);
            for (int32 Pair=1; Pair<=4; ++Pair)
                for (const TCHAR* Side : {TEXT("L"),TEXT("R")})
                {
                    const FString Leg = FString::Printf(TEXT("Leg_%d_%s"),Pair,Side);
                    const FName Knee(*(Leg+TEXT("b")));
                    Fit(TEXT("RVFemur"),FName(*(Leg+TEXT("a"))),1.f,FVector::ZeroVector,Knee);
                    Fit(TEXT("RVTibia"),Knee,1.f,FVector::ZeroVector,FName(*(Leg+TEXT("c"))));
                }
            for (FName Slot : Mesh->GetMaterialSlotNames())
            {
                const FName Key = Slot==TEXT("Eye") ? TEXT("MI_Amber") : Slot==TEXT("Shell") ? TEXT("MI_Chitin")
                    : Slot==TEXT("Hair") ? TEXT("MI_Peat") : TEXT("MI_Obsidian");
                if (auto* Mat=Surfaces.FindRef(Key).Get()) DisplayRig->SetMaterialByName(Slot,Mat);
            }
        }
        else if (Folder==TEXT("Crown") && Shapes.Contains(TEXT("BCWreath")))
        {
            // Bramble Crown: briar crown, collar and girdle; vines on both forearms and shins.
            Fit(TEXT("BCWreath"),TEXT("Head"),Ratio,FVector::ZeroVector);
            Fit(TEXT("BCYoke"),TEXT("Chest"),Ratio,FVector::ZeroVector);
            Fit(TEXT("BCGirdle"),TEXT("Hips"),Ratio,FVector::ZeroVector);
            for (const TCHAR* Side : {TEXT("L"),TEXT("R")})
            {
                Fit(TEXT("BCWrist"),FName(*FString::Printf(TEXT("Forearm_%s"),Side)),Ratio,FVector::ZeroVector);
                Fit(TEXT("BCShin"),FName(*FString::Printf(TEXT("Shin_%s"),Side)),Ratio,FVector::ZeroVector);
            }
        }
        else if (Folder==TEXT("Ember") && Shapes.Contains(TEXT("LECrown")))
        {
            // The Last Ember: iron crown under its great horns, collar and girdle; fetters and basalt crust on both sides.
            Fit(TEXT("DiademEmber"),TEXT("Head"),1.f,FVector::ZeroVector);
            Fit(TEXT("LECrown"),TEXT("Head"),Ratio,FVector::ZeroVector);
            Fit(TEXT("LEYoke"),TEXT("Chest"),Ratio,FVector::ZeroVector);
            Fit(TEXT("LEGirdle"),TEXT("Hips"),Ratio,FVector::ZeroVector);
            for (const TCHAR* Side : {TEXT("L"),TEXT("R")})
            {
                Fit(TEXT("LEShackle"),FName(*FString::Printf(TEXT("Forearm_%s"),Side)),Ratio,FVector::ZeroVector);
                Fit(TEXT("LEFetter"),FName(*FString::Printf(TEXT("Shin_%s"),Side)),Ratio,FVector::ZeroVector);
                Fit(TEXT("LECrust"),FName(*FString::Printf(TEXT("Arm_%s"),Side)),Ratio,FVector::ZeroVector);
            }
        }
        else Fit(FName(*(TEXT("Diadem")+Folder)),TEXT("Head"),Heavy || Scout ? Ratio : 1.f,FVector(0,0,Folder==TEXT("Archer") ? 5 : 0));
        const bool Tailored = Scout || Folder == TEXT("Mage");
        if (Tailored)
        {
            if (Folder==TEXT("Blade")) Fit(TEXT("BladeVeil"),TEXT("Head"),Ratio,FVector(0,0,1));
            Fit(FName(*(Folder+TEXT("Corselet"))),Scout ? TEXT("Spine02") : TEXT("spine_02"),Ratio,FVector::ZeroVector);
            for (int32 Side : {-1,1})
            {
                const FName LowerArm = Scout ? (Side<0 ? TEXT("RightForeArm") : TEXT("LeftForeArm"))
                    : (Side<0 ? TEXT("lowerarm_r") : TEXT("lowerarm_l"));
                const FName Leg = Scout ? (Side<0 ? TEXT("RightLeg") : TEXT("LeftLeg"))
                    : (Side<0 ? TEXT("calf_r") : TEXT("calf_l"));
                Fit(FName(*(Folder+(Side<0 ? TEXT("CuffR") : TEXT("CuffL")))),LowerArm,Ratio,FVector::ZeroVector);
                Fit(FName(*(Folder+TEXT("Greave"))),Leg,Ratio,FVector::ZeroVector);
            }
            Fit(FName(*(Folder+TEXT("Mantle"))),Scout ? TEXT("Spine01") : TEXT("spine_03"),Ratio,FVector(0,0,-2));
            Fit(FName(*(Folder+TEXT("Belt"))),Scout ? TEXT("Hips") : TEXT("pelvis"),Ratio,FVector(0,0,6));
        }
        const bool Kitted = (Folder==TEXT("Cyclops") && Shapes.Contains(TEXT("RVCairnYoke")))
            || (Folder==TEXT("Crown") && Shapes.Contains(TEXT("BCWreath"))) || (Folder==TEXT("Ember") && Shapes.Contains(TEXT("LECrown")));
        if (Heavy || Scout || (Beast && !Kitted))
        {
            const FName Armor = Tailored ? FName(*(Folder+TEXT("Guard"))) : FName(Beast ? TEXT("WardenPauldron") : TEXT("PlatePauldron"));
            const float Width = Beast ? Height*.178f : Height*.119f;
            const float Size = Beast ? Height/151.f : Folder == TEXT("Knight") ? 1.12f : Ratio;
            for (int32 Side : {-1,1})
            {
                const FName Joint = Heavy ? (Side<0 ? TEXT("upperarm_l") : TEXT("upperarm_r"))
                    : Scout ? (Side<0 ? TEXT("LeftArm") : TEXT("RightArm"))
                    : (Side<0 ? TEXT("UpperArm_L") : TEXT("UpperArm_R"));
                if (Scout)
                    Pauldrons[Side<0 ? 0 : 1] = Piece(Result.Actor,Armor,NAME_None,Position,FVector(100*Ratio));
                else if (Mesh->GetBoneIndex(Joint) != INDEX_NONE)
                    Fit(Armor,Joint,Size,FVector(0,0,3));
                else
                    Fit(Armor,Beast ? TEXT("Chest") : TEXT("Spine02"),Size,FVector(0,Side*Width,Height*.066f));
            }
        }
        UE_LOG(LogTemp, Display, TEXT("DEN RIG %s %s"),*Folder,*Winner->GetName());
        if (!Animations.Contains(Folder+TEXT("0")))
        {
            UAnimationAsset* Choices[7] = {};
            for (const FAssetData& Row : Assets)
            {
                if (Row.AssetClassPath != UAnimSequence::StaticClass()->GetClassPathName()) continue;
                UAnimationAsset* Clip = Cast<UAnimationAsset>(Row.GetAsset());
                if (!Clip || Clip->GetSkeleton()!=Winner->GetSkeleton()) continue;
                const FString Name = Row.AssetName.ToString().ToLower();
                if(Name==TEXT("die") || Name==TEXT("death")) { Choices[6]=Clip; continue; }
                if (Name.Contains(TEXT("idle")) || Name.Contains(TEXT("stand"))) Choices[0]=Clip;
                else if (Name.Contains(TEXT("run"))) Choices[1]=Clip;
                else if (Name.Contains(TEXT("walk")) || Name.Contains(TEXT("move"))) Choices[5]=Clip;
                else if (Name.Contains(TEXT("denskill")) || (Orc && Name.Contains(TEXT("roar")))) Choices[3]=Clip;
                else if (Name.Contains(TEXT("denfury"))) Choices[4]=Clip;
                else if (Name.Contains(TEXT("attack")) || Name.Contains(TEXT("slash")) || Name.Contains(TEXT("cast")) || Name.Contains(TEXT("bite"))) Choices[2]=Clip;
            }
            if (!Choices[1]) Choices[1] = Choices[5];
            if (!Choices[5]) Choices[5] = Choices[1];
            for (int32 I=0;I<UE_ARRAY_COUNT(Choices);I++)
                Animations.Add(Folder+FString::FromInt(I),Choices[I]);
        }
    }
    else
    {
        UE_LOG(LogTemp, Warning, TEXT("DEN RIG FALLBACK %s (%d related assets)"),*Folder,Assets.Num());
        Result.Mesh = Piece(Result.Actor,TEXT("Orb"),Fallback,Position+FVector(0,0,Height*.38f),FVector(74,83,Height*.67f));
        Piece(Result.Actor,TEXT("Orb"),TEXT("Ivory"),Position+FVector(0,0,Height*.82f),FVector(47,49,Height*.29f));
    }
    return Result;
}

void AGoblinDenMode::SetMotion(FDenBody& B,int32 Motion,float PlayRate)
{
    if (!B.Mesh) return;
    USkeletalMeshComponent* Rig = Cast<USkeletalMeshComponent>(B.Mesh);
    const bool Gait = Motion == 1 || Motion == 5;
    if (B.Motion == Motion)
    {
        if (Gait && Rig)
        {
            const FAct* Act=Performers.Find(B.Actor);
            Rig->SetPlayRate(PlayRate*(Act ? 1.f+.085f*FMath::Sin(Act->Offset) : 1.f));
        }
        return;
    }
    float Phase = 0.f;
    if (Gait && Rig && (B.Motion == 1 || B.Motion == 5))
        if (UAnimSingleNodeInstance* Previous = Rig->GetSingleNodeInstance())
            Phase = FMath::Fmod(Previous->GetCurrentTime() / FMath::Max(.01f, Previous->GetLength()), 1.f);
    // Crossfade from the last displayed pose even if another transition was interrupted.
    if (B.Posed && B.Posed->BoneSpaceTransforms.Num() && (B.Motion>=0 || AttackWait>0))
    {
        B.Transition = B.Posed->BoneSpaceTransforms;
        B.BlendLeft = B.BlendLength = &B!=&Hero ? .108f : DashTime>0 ? .055f : Motion>=2 && Motion<=4 ?
            FMath::Clamp(AttackPhase*.58f,.045f,.115f) : Motion==0 ? .155f : .105f;
    }
    B.Motion = Motion;
    if (Rig)
    {
        if (UAnimationAsset* Anim = Animations.FindRef(B.Model+FString::FromInt(Motion)))
        {
            Rig->PlayAnimation(Anim, Motion == 0 || Gait);
            const float Rate = &B == &Hero && Motion >= 2 && Motion <= 4 && AttackWait > 0
                ? Anim->GetPlayLength() / AttackWait : PlayRate;
            Rig->SetPlayRate(Rate);
            if (&B!=&Hero && (Gait || Motion==0))
                if(const FAct* Act=Performers.Find(B.Actor))
                {
                    Rig->SetPlayRate(Rate*(1.f+.085f*FMath::Sin(Act->Offset)));
                    if(Phase<=0) Phase=FMath::Frac(Act->Offset*.231f);
                }
            if (Phase<=0 && Rate<0) Phase=.999f;
            if (Phase > 0.f)
                if (UAnimSingleNodeInstance* Playback = Rig->GetSingleNodeInstance())
                    Playback->SetPosition(Phase * Playback->GetLength(), false);
        }
        else if (Motion!=0)
            if (UAnimationAsset* Idle = Animations.FindRef(B.Model+TEXT("0"))) Rig->PlayAnimation(Idle,true);
    }
}


// Animate the two scout rigs in actor space, layered over the sampled gait.
// Reference-space swing rotations preserve the twist axes of each imported bone.
void AGoblinDenMode::UpdateArmPose(float Delta)
{
    UPoseableMeshComponent* P = Hero.Posed;
    auto* Driver = Cast<USkeletalMeshComponent>(Hero.Mesh);
    if (!P || !Driver || !Driver->GetSkeletalMeshAsset()) return;
    const auto& Skel = Driver->GetSkeletalMeshAsset()->GetRefSkeleton();
    const auto& Rest = Skel.GetRefBonePose();
    auto& Bones = P->BoneSpaceTransforms;
    const auto& Input = Driver->GetBoneSpaceTransforms();
    if (Input.Num()!=Rest.Num() || Bones.Num()!=Rest.Num()) return;
    Bones = Input;
    if (Hero.BlendLeft>0 && Hero.Transition.Num()==Bones.Num())
    {
        Hero.BlendLeft=FMath::Max(0.f,Hero.BlendLeft-Delta);
        const float Alpha=FMath::SmoothStep(0.f,1.f,1.f-Hero.BlendLeft/Hero.BlendLength);
        for(int32 Id=0;Id<Bones.Num();++Id)
            Bones[Id].Blend(Hero.Transition[Id],Input[Id],Alpha);
        if(Hero.BlendLeft<=0) Hero.Transition.Reset();
    }
    // Steer the lower body into the travel vector without dragging the hands off target.
    const FVector Travel = Hero.Actor->GetActorRotation().UnrotateVector(Hero.MoveVelocity);
    const float Heading = ReverseStride ? (-Travel).Rotation().Yaw : Travel.Rotation().Yaw;
    const float Desired = (Hero.Motion==1 || Hero.Motion==5) && Travel.Size2D()>40 && DashTime<=0
        ? FMath::Clamp(Heading,-64.f,64.f) : 0.f;
    HipTurn+=FMath::Clamp(Desired-HipTurn,-585.f*Delta,585.f*Delta);
    if (FMath::Abs(HipTurn)>.05f)
    {
        const int32 Waist = P->GetBoneIndex(ClassIndex==0 || ClassIndex==3 ? TEXT("spine_01") : TEXT("Spine01"));
        const int32 Hips = Waist>0 ? Skel.GetParentIndex(Waist) : -1;
        if (Hips>=0)
        {
            FQuat Parent=FQuat::Identity;
            for(int32 I=Skel.GetParentIndex(Hips);I>=0;I=Skel.GetParentIndex(I))
                Parent=Bones[I].GetRotation()*Parent;
            const FQuat Old=Bones[Hips].GetRotation();
            const FQuat TwistLegs(Parent.UnrotateVector(FVector::UpVector),FMath::DegreesToRadians(HipTurn));
            const FQuat New=(TwistLegs*Old).GetNormalized();
            Bones[Hips].SetRotation(New);
            Bones[Waist].SetRotation((New.Inverse()*Old*Bones[Waist].GetRotation()).GetNormalized());
        }
    }

    if(auto* Gait=Driver->GetSingleNodeInstance();Gait && (Hero.Motion==1 || Hero.Motion==5))
        GaitPhase=Gait->GetCurrentTime()/FMath::Max(.001f,Gait->GetLength())*2*PI;
    HeroPose(Delta);
    if(ClassIndex==0 || ClassIndex==3)
    {
        P->RefreshBoneTransforms();
        return;
    }
    const FTransform Frame(P->GetRelativeRotation().Quaternion());
    auto Absolute = [&](int32 Index, const TArray<FTransform>& Source)
    {
        FTransform T = Source[Index];
        for(int32 J=Skel.GetParentIndex(Index);J>=0;J=Skel.GetParentIndex(J)) T*=Source[J];
        return T*Frame;
    };
    auto At = [&](int32 Index) { return Absolute(Index,Bones).GetTranslation(); };
    auto Ref = [&](int32 Index) { return Absolute(Index,Rest); };
    auto Orient = [&](int32 Index, FQuat Rotation)
    {
        const FQuat Parent = Absolute(Skel.GetParentIndex(Index),Bones).GetRotation();
        Bones[Index].SetRotation((Parent.Inverse()*Rotation).GetNormalized());
    };
    auto IndexOf = [&](FName N){return P->GetBoneIndex(N);};
    auto Ease = [](float V){return FMath::SmoothStep(0.f,1.f,V);};
    const int32 Spine = IndexOf(TEXT("Spine01")), Neck = IndexOf(TEXT("neck"));
    if (Spine<0 || Neck<0) return;
    const bool Archer = ClassIndex==2;
    const float Speed = FMath::Clamp(Hero.MoveVelocity.Size2D()/550.f,0.,1.);
    if (auto* Playback=Driver->GetSingleNodeInstance(); Playback && (Hero.Motion==1 || Hero.Motion==5))
        GaitPhase = Playback->GetCurrentTime()/FMath::Max(.001f,Playback->GetLength())*2*PI;
    const float Breath = FMath::Sin(Clock*2.45f);
    const float Stride = FMath::Sin(GaitPhase)*Speed;
    ReleaseAge += Delta;
    const bool Drawing = Archer && (DrawingBow || ImpactPending);
    const float Commit = ImpactPending ? Ease(1-(AttackPhase-Delta)/FMath::Max(.001f,DrawTime)) : 0;
    if (Drawing)
    {
        ReleaseAge = 1;
        const float Wind = Ease(BowDraw/.24f);
        ArmLift = DrawingBow ? Wind : FMath::Max(ArmLift,Commit);
        Pull = DrawingBow ? Ease((BowDraw-.045f)/.58f) : FMath::Lerp(DrawStart,1.f,Commit);
    }
    else
    {
        ArmLift = ReleaseAge<.085f ? 1.f : FMath::Max(0.f,ArmLift-Delta*5.4f);
        Pull = FMath::Max(0.f,Pull-Delta*6.8f);
    }
    const float Follow = (1-Ease((ReleaseAge-.045f)/.185f))*Ease(ReleaseAge/.045f);
    const float Lift = Ease(ArmLift);
    const float Extension = Lift*(ReleaseAge<.27f ? 1.f : Pull);
    const float Attack = !Archer && AttackWait>0 ? (ImpactPending ? Commit : Ease(AttackWait/.17f)) : 0;
    const float Slash = !Archer && !ImpactPending && AttackWait>0 ? 1-Ease(AttackWait/.16f) : 0;
    const float Sky = Archer && Strike==3 && (ImpactPending || ReleaseAge<.17f) ? Lift : 0.f;
    const float Twist = 52*Lift;
    const FQuat NeckBefore = Absolute(Neck,Bones).GetRotation();
    if (Archer && Lift>0)
    {
        // Keep leg motion while turning the upper body into a side stance.
        Orient(Spine,FQuat(FVector::UpVector,FMath::DegreesToRadians(Twist))*
            FQuat::Slerp(Absolute(Spine,Bones).GetRotation(),Ref(Spine).GetRotation(),Lift));
        Orient(Neck,FQuat::Slerp(NeckBefore,Ref(Neck).GetRotation(),Lift));
    }
    const FVector Chin=At(Neck)+FVector(4,7,6);
    FVector Grip=FVector::ZeroVector, Fingers=FVector::ZeroVector;
    for (int32 Side : {-1,1})
    {
        const bool Left = Side<0;
        const int32 Collar=IndexOf(Left ? TEXT("LeftShoulder") : TEXT("RightShoulder"));
        const int32 Arm=IndexOf(Left ? TEXT("LeftArm") : TEXT("RightArm"));
        const int32 Fore=IndexOf(Left ? TEXT("LeftForeArm") : TEXT("RightForeArm"));
        const int32 Hand=IndexOf(Left ? TEXT("LeftHand") : TEXT("RightHand"));
        if (Collar<0 || Arm<0 || Fore<0 || Hand<0) return;
        Bones[Collar]=Rest[Collar];
        Bones[Arm]=Rest[Arm]; Bones[Fore]=Rest[Fore]; Bones[Hand]=Rest[Hand];
        const FVector Shoulder=At(Arm);
        const FVector Upper=Ref(Fore).GetLocation()-Ref(Arm).GetLocation();
        const FVector Lower=Ref(Hand).GetLocation()-Ref(Fore).GetLocation();
        const double A=Upper.Size(), B=Lower.Size();
        const float Swing=Stride*Side;
        FVector Goal=Shoulder+FVector(15+Swing*21+Breath,Side*(17+Speed*2),-41+Speed*15+Breath*1.3f);
        FVector Pole(-.53,Side*.85,-.53);
        FVector Direction(1,Side*.23,-.47);
        if (Archer)
        {
            const FVector Carry = Shoulder+(Left ? FVector(26+Swing*8,-18,-32+Speed*8+Breath)
                : FVector(9+Swing*20,16,-39+Speed*16+Breath));
            const FVector Draw=Left ? FVector(48+Extension*13,3,Chin.Z-4+Follow*2)
                : Chin+FVector(24-25*Extension-Follow*8,6-Extension*2,Follow*2-6*(1-Extension));
            Goal=FMath::Lerp(Carry,Draw,Lift)+FVector(Left ? -11 : 2,0,Left ? 34 : -4)*Sky;
            Pole=FMath::Lerp(Pole,Left ? FVector(-.2,-.75,-1) : FVector(-.8,.98,-.24),Lift);
            Direction=FMath::Lerp(Direction,Left ? FVector(1,.08,.06+Sky*.75) : FVector(1,-.26,0),Lift);
        }
        else
        {
            const bool Active=Strike!=1 || Combo==2 || (Left==(Combo==1));
            const float Reach=Active ? Attack : 0;
            const float Flurry=Strike==3 && !ImpactPending ? FMath::Sin(AttackWait*26.f+Side*1.4f) : 0;
            const FVector Cut(48-18*Slash+Flurry*14,Side*(23-34*Slash+Flurry*24),Shoulder.Z+6-24*Slash+Flurry*14);
            Goal=FMath::Lerp(Goal,Cut,Reach);
            Direction=FMath::Lerp(Direction,FVector(1,-Side*(.22+Slash),.15-Slash),Reach);
            if (!Active) Goal+=FVector(4,Side*4,8)*Attack;
        }
        // Absorb contact through the elbows while preserving the two-handed bow draw.
        const float Brace=Champion.Hit>0 ? FMath::Sin(PI*Champion.Hit/.34f)*(1-Lift)*Champion.Force : 0;
        Goal+=FVector(-15,Side*11,13)*Brace;
        Pole+=FVector(-.21,Side*.45,0)*Brace;
        const FVector Ray=(Goal-Shoulder).GetSafeNormal();
        const double Span=FMath::Clamp((Goal-Shoulder).Size(),FMath::Abs(A-B)+.1,A+B-.38);
        const double Along=(A*A-B*B+Span*Span)/(2*Span);
        const FVector Bend=(Pole-Ray*FVector::DotProduct(Pole,Ray)).GetSafeNormal();
        const FVector Elbow=Shoulder+Ray*Along+Bend*FMath::Sqrt(FMath::Max(0.,A*A-Along*Along));
        const FVector Wrist=Shoulder+Ray*Span;
        auto SwingBone=[&](int32 Index,FVector Old,FVector Aim)
        {
            Orient(Index,FQuat::FindBetweenNormals(Old.GetSafeNormal(),Aim.GetSafeNormal())*Ref(Index).GetRotation());
        };
        SwingBone(Arm,Upper,Elbow-Shoulder);
        SwingBone(Fore,Lower,Wrist-Elbow);
        const FVector Palm=Archer ? FMath::Lerp((Wrist-Elbow).GetSafeNormal(),Direction.GetSafeNormal(),Lift*.7f) : Direction;
        SwingBone(Hand,Lower,Palm);
        const int32 Slot = Left ? 0 : 1;
        const float Scale = Hero.RigScale;
        const FVector Base = P->GetRelativeLocation();
        const FQuat Rotation = (Palm.Rotation()+FRotator(0,0,Archer && Left ? -26*(1-Lift)+5*Lift : Side*14)).Quaternion();
        if (Fists[Slot] && Fists[Slot]->GetStaticMesh())
        {
            // These source meshes have a rigid open palm without finger bones.
            Bones[Hand].SetScale3D(Rest[Hand].GetScale3D()*.31);
            Fists[Slot]->SetRelativeLocationAndRotation(Base+At(Hand)*Scale,Rotation);
        }
        if(Pauldrons[Slot])
        {
            const FQuat ChestRot = Absolute(Spine,Bones).GetRotation()*Ref(Spine).GetRotation().Inverse();
            const FQuat SwingRot = FQuat::FindBetweenNormals(Upper.GetSafeNormal(),(Elbow-Shoulder).GetSafeNormal());
            Pauldrons[Slot]->SetRelativeLocationAndRotation(Base+(Shoulder+FVector(0,Side*1.5,3.7))*Scale,
                FQuat::Slerp(ChestRot,SwingRot,.24));
        }
        if (Left) Grip=At(Hand)+Rotation.RotateVector(FVector(6.4,0,0));
        else Fingers=At(Hand)+Palm.GetSafeNormal()*5;
    }
    P->RefreshBoneTransforms();
    if (!Archer || !Crescent) return;
    const float Scale=Hero.RigScale;
    const FVector Base=P->GetRelativeLocation();
    const FVector CenterGrip=Base+Grip*Scale;
    const FQuat Tilt=FRotator(0,0,-26*(1-Lift)+5*Lift).Quaternion();
    Crescent->SetRelativeLocationAndRotation(CenterGrip,Tilt);
    const FVector Top=CenterGrip+Tilt.RotateVector(FVector(-14,0,66)*Scale);
    const FVector Bottom=CenterGrip+Tilt.RotateVector(FVector(-14,0,-66)*Scale);
    const FVector Relaxed=(Top+Bottom)*.5;
    const FVector Pinch=Base+Fingers*Scale;
    const float Tension=Drawing ? Ease(ArmLift*1.45f) : 0;
    const FVector Nock=FMath::Lerp(Relaxed,Pinch,Tension);
    auto Thread=[&](UStaticMeshComponent* Strand,FVector Tip)
    {
        Strand->SetRelativeLocationAndRotation((Tip+Nock)*.5,FRotationMatrix::MakeFromZ(Tip-Nock).Rotator());
        Strand->SetRelativeScale3D(FVector(.0055,.0055,(Tip-Nock).Size()/100));
    };
    Thread(UpperThread,Top);
    Thread(LowerThread,Bottom);
    HeldFlight->SetVisibility(Drawing && Tension>.15f);
    HeldFlight->SetRelativeLocationAndRotation(Nock,(CenterGrip+FVector(0,-2,4)-Nock).Rotation());
    FlightOrigin=HeldFlight->GetComponentLocation();
}

void AGoblinDenMode::MakeHero()
{
    Fists[0]=Fists[1]=Pauldrons[0]=Pauldrons[1]=nullptr;
    Crescent = HeldFlight = UpperThread = LowerThread = nullptr;
    ArmLift = Pull = GaitPhase = DrawTime = DrawStart = 0;
    ReleaseAge = 1;
    DrawingBow = false;
    const TCHAR* Heroes[] = {TEXT("Knight"),TEXT("Blade"),TEXT("Archer"),TEXT("Mage")};
    Hero = Body(Heroes[ClassIndex],HeroPosition,ClassIndex==0 ? 197 : 182,TEXT("Iron"));
    if (Screen==0) Facing = ClassIndex==3 ? FVector(.58,.815,0) : FVector(-.24,.97,0);
    Hero.Actor->SetActorRotation(Facing.Rotation());
    Champion=FAct{}; ShoulderLead=0;
    for(int32 I=0;I<5;++I) FoldAngle[I]=FoldSpeed[I]=FVector::ZeroVector;
    LastHeading=Facing.Rotation().Yaw;
    ReverseStride=false;
    HipTurn=0;
    TrainRig=DressRig(Hero.Actor,FString::Printf(TEXT("AstraTrain%d"),ClassIndex));
    Cloth(0);
    CounterMark=Piece(Hero.Actor,TEXT("VigilRiposte"),TEXT("Gold"),HeroPosition,FVector(90),FRotator::ZeroRotator,false);
    CounterMark->SetVisibility(false);
    SetMotion(Hero,0);
    UpdateArmPose(0);
    Lamp(Hero.Actor,HeroPosition+FVector(-70,105,185),FLinearColor(.96,.67,.41),2720,555,false);
    Lamp(Hero.Actor,HeroPosition+FVector(58,-112,121),FLinearColor(.26,.58,.94),2010,395,false);
    if (Screen == 0)
    {
        Lamp(Hero.Actor,HeroPosition+FVector(156,185,236),FLinearColor(.91,.96,1),4200,550,false);
        Lamp(Hero.Actor,HeroPosition+FVector(-129,-75,199),FLinearColor(.34,.58,1),3100,445,false);
    }
    UpdateGear();
}

void AGoblinDenMode::UpdateGear()
{
    if (IsValid(GearActor)) GearActor->Destroy();
    GearActor = nullptr;
    if (!Relics) return;
    if (Hero.Posed)
    {
        // Relic highlights follow the wearable and hand-held meshes.
        for (USceneComponent* Child:Hero.Posed->GetAttachChildren())
        {
            auto* Part=Cast<UStaticMeshComponent>(Child);
            if (!Part || !Part->GetStaticMesh()) continue;
            const FString Name=Part->GetStaticMesh()->GetName();
            const bool Armor=Name.Contains(TEXT("Guard")) || Name.Contains(TEXT("Greave"));
            const bool Weapon=Name.Contains(TEXT("Grip"));
            if ((Armor && (Relics&0b011001)) || (Weapon && (Relics&0b100110)))
                for (int32 I=0;I<Part->GetNumMaterials();++I)
                    if (GetNameSafe(Part->GetMaterial(I)).Contains(TEXT("Steel")))
                        Part->SetMaterial(I,Surfaces.FindRef(TEXT("Bronze")));
        }
        if (Crescent && (Relics&0b100110)) UpperThread->SetMaterial(0,Surfaces.FindRef(TEXT("Gold")));
        if (Crescent && (Relics&0b100110)) LowerThread->SetMaterial(0,Surfaces.FindRef(TEXT("Gold")));
        return;
    }
    GearActor = Group(TEXT("Attuned relics"),HeroPosition);
    const FVector P = HeroPosition;
    const FName Finish = Relics&0b110000 ? TEXT("Spark") : Relics&0b001100 ? TEXT("Jade") : TEXT("Gold");
    if (Relics&0b011001)
    {
        for (float Side : {-1,1})
        {
            Piece(GearActor,TEXT("Orb"),TEXT("Iron"),P+FVector(-8,Side*42,138),FVector(43,31,27),FRotator(10,Side*24,Side*26));
            Piece(GearActor,TEXT("Block"),Finish,P+FVector(-7,Side*53,147),FVector(19,5,8),FRotator(12,Side*24,Side*26),false);
        }
    }
    if (Relics&0b100110)
    {
        if (ClassIndex==2)
        {
            for (int32 I=-3;I<=3;I++)
                Piece(GearActor,TEXT("Block"),TEXT("Bronze"),P+FVector(-6+I*3,57,75+I*19),
                    FVector(9,9,24),FRotator(I*8,0,I*7));
            Piece(GearActor,TEXT("Orb"),Finish,P+FVector(-1,57,83),FVector(10,10,10));
        }
        else
        {
            const bool Staff = ClassIndex==3;
            Piece(GearActor,TEXT("Block"),Staff ? TEXT("Timber") : TEXT("Iron"),
                P+FVector(12,54,Staff ? 95 : 86),FVector(Staff ? 12 : 24,8,Staff ? 176 : ClassIndex==0 ? 98 : 56),FRotator(18,0,20));
            Piece(GearActor,TEXT("Crystal"),Finish,P+FVector(24,70,Staff ? 177 : 120),FVector(17,10,30),FRotator(17,0,20));
        }
    }
    GearActor->SetActorRotation(Hero.Actor->GetActorRotation());
}

void AGoblinDenMode::Ring(FVector Position,float Radius,FName Surface,float Duration)
{
    if (Motes.Num()>205) return;
    Position.Z = 18;
    AActor* Mark=Prop(Radius>300?TEXT("WideTell"):TEXT("NearTell"),Surface,Position,
                      FVector(Radius,Radius,150),FRotator::ZeroRotator,false);
    Motes.Add({Mark,FVector::ZeroVector,FVector::ZeroVector,Duration,Duration});
}

void AGoblinDenMode::Burst(FVector Position,FName Surface,int32 Count,float Force)
{
    for (int32 I=0;I<Count && Motes.Num()<200;I++)
    {
        FVector Ray = Art.VRand();
        Ray.Z = FMath::Abs(Ray.Z)+.24;
        const float Life = Art.FRandRange(.21,.54);
        const float Size = Art.FRandRange(3,11);
        const bool Bright=Surface==TEXT("Spark") || Surface==TEXT("Cold") || Surface==TEXT("BloodGlow");
        const FVector Scale=Bright ? FVector(Size*2.4,Size*.29,Size*.29) :
            Surface==TEXT("Blood") ? FVector(Size*1.3,Size*.56,Size*.56) : FVector(Size*.8,Size*.62,Size*.51);
        AActor* Fleck = Prop(FastProfile?TEXT("ImpactChip"):TEXT("Orb"),Surface,Position,Scale,Ray.Rotation(),false);
        Motes.Add({Fleck,Ray*Art.FRandRange(Force*.31f,Force),Art.VRand()*530,Life,Life});
    }
}

void AGoblinDenMode::StrikeArc(FVector Origin,FVector Aim,float Reach,float Angle,FName Surface)
{
    SweepLight(Origin,Aim,Reach,Angle,Surface,Combo%2 ? -11 : 11);
}

void AGoblinDenMode::SweepLight(FVector Origin,FVector Aim,float Reach,float Angle,FName Surface,float Tilt)
{
    // Clip the edge of the ribbon where the arc meets a pillar.
    if (Motes.Num()>240) return;
    const float Span=FMath::Clamp(Angle/60.f,.72f,1.48f);
    float Extent=Reach;
    for(int32 I=-2; I<=2; I++)
    {
        const FVector Test=Aim.RotateAngleAxis(Angle*.5f*I,FVector::UpVector);
        Extent=FMath::Min(Extent,Reach*OpenFraction(Origin,Origin+Test*Reach)+32);
    }
    AActor* Trace=Prop(TEXT("RegentCut"),Surface,Origin+FVector(0,0,67),
        FVector(Extent,Extent*Span,110),FRotator(0,Aim.Rotation().Yaw-8,Tilt),false);
    Motes.Add({Trace,FVector::ZeroVector,FVector(0,0,Tilt<0 ? -164. : 164.),.153f,.153f});
}



void AGoblinDenMode::UpdateEffects(float Delta)
{
    for(int32 I=0;I<Censers.Num();++I)
        if(auto* C=Censers[I].Get()) C->SetRelativeRotation(FRotator(3*FMath::Sin(Clock*1.42f+I),0,2*FMath::Cos(Clock*1.77f+I)));
    for(int32 I=0;I<DustColumns.Num();++I)
        if(auto* C=DustColumns[I].Get()) C->SetRelativeRotation(FRotator(0,Clock*6+I*41,0));
    Cloth(Delta);
    if(auto* Mark=CounterMark.Get())
    {
        Mark->SetVisibility(CounterTime>0 || CounterStrike);
        Mark->SetWorldLocationAndRotation(HeroPosition+FVector(0,0,10),FRotator(0,Clock*93,0));
        Mark->SetWorldScale3D(FVector(.76f+.17f*CounterTime));
    }
    if(InHall) for(int32 I=0;I<3;I++) if(Tides[I])
    {
        Runes[I]->SetRelativeRotation(FRotator(Clock*16,0,0));
        Tides[I]->SetRelativeRotation(FRotator(-Clock*19,0,0));
        Tides[I]->SetRelativeScale3D(FVector(.976+.018*FMath::Sin(Clock*2+I)));
    }
    for (int32 I=Lamps.Num()-1;I>=0;I--)
    {
        FDenLamp& L = Lamps[I];
        if (!IsValid(L.Light) || !IsValid(L.Light->GetOwner())) { Lamps.RemoveAtSwap(I); continue; }
        if(IsExpedition() && FVector::DistSquared2D(L.Light->GetComponentLocation(),HeroPosition)>FMath::Square(2900.f)) continue;
        L.Light->SetIntensity(L.Power*(.94f+.05f*FMath::Sin(L.Phase+Clock*8.1f)+.023f*FMath::Sin(2*L.Phase+Clock*19.7f)));
    }
    for (int32 I=Motes.Num()-1;I>=0;I--)
    {
        FDenMote& Mote = Motes[I];
        Mote.Life -= Delta;
        if (Mote.Life <= 0) { Mote.Actor->Destroy(); Motes.RemoveAtSwap(I); continue; }
        if (Mote.Velocity.IsNearlyZero())
        {
            if (!Mote.Spin.IsNearlyZero())
            {
                Mote.Actor->AddActorWorldRotation(FRotator(0,Mote.Spin.Z*Delta,0));
                Mote.Actor->SetActorScale3D(FVector(FMath::Sqrt(Mote.Life/Mote.Total)));
            }
            continue;
        }
        Mote.Velocity.Z -= 720*Delta;
        const FVector Next=Mote.Actor->GetActorLocation()+Mote.Velocity*Delta;
        if(Next.Z < 1.f) Mote.Life=FMath::Min(Mote.Life,.016f);
        const bool FallingFast=Mote.Velocity.Z < -1300;
        const FQuat Rotation=FallingFast ? Mote.Actor->GetActorQuat() : Mote.Velocity.ToOrientationQuat();
        const float Size=FallingFast ? 1.f : FMath::Clamp(Mote.Life/Mote.Total*1.6f,.1f,1.f);
        Mote.Actor->SetActorTransform(FTransform(Rotation,Next,FVector(Size)));
    }
    for (int32 I=Pops.Num()-1;I>=0;I--)
    {
        FDenPop& Entry = Pops[I];
        Entry.Life -= Delta;
        if (Entry.Life <= 0) { Pops.RemoveAtSwap(I); continue; }
        Entry.World += Entry.Velocity*Delta;
    }
    if (IsValid(DropActor)) DropActor->SetActorRotation(FRotator(14,Clock*69,11));
    if (FMath::FloorToInt(Clock)!=FMath::FloorToInt(Clock-Delta))
        StageActors.RemoveAll([](const TObjectPtr<AActor>& Actor) { return !IsValid(Actor.Get()); });
}






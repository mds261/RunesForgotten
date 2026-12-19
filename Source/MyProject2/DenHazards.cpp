#include "GoblinDen.h"

#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "StaticMeshAttributes.h"

namespace
{
    // The rings share vertices for a smooth silhouette. Each face gets its own UV corners.
    struct FSection { float X, Z, Width, Depth; };

    UStaticMesh* CastMesh(UObject* Owner, std::initializer_list<FSection> Profile, int32 Sides, float Roughness, bool Dashed=false)
    {
        FMeshDescription Description;
        FStaticMeshAttributes Attributes(Description);
        Attributes.Register();
        auto Positions = Attributes.GetVertexPositions();
        auto Normals = Attributes.GetVertexInstanceNormals();
        auto Tangents = Attributes.GetVertexInstanceTangents();
        auto Signs = Attributes.GetVertexInstanceBinormalSigns();
        auto UVs = Attributes.GetVertexInstanceUVs();
        UVs.SetNumChannels(1);
        const FPolygonGroupID Surface = Description.CreatePolygonGroup();
        Attributes.GetPolygonGroupMaterialSlotNames()[Surface] = TEXT("Surface");
        TArray<FVertexID> Points;
        TArray<FVector3f> Directions;
        int32 Row = 0;
        for (const FSection& Ring : Profile)
        {
            for (int32 Side = 0; Side < Sides; ++Side)
            {
                const float Angle = 2.f * PI * (Side + (Dashed && Side%2 ? .84f : 0.f)) / Sides;
                const float Variation = 1.f + Roughness * FMath::Sin(5.f * Angle + Row * .95f)
                    + Roughness * .45f * FMath::Cos(3.f * Angle - Row * .7f);
                const FVertexID Id = Description.CreateVertex();
                Positions[Id] = FVector3f(Ring.X + FMath::Cos(Angle) * Ring.Width * Variation,
                    FMath::Sin(Angle) * Ring.Depth * Variation, Ring.Z);
                Points.Add(Id);
                const float ZNormal = Row == 0 ? -.9f : Row + 1 == static_cast<int32>(Profile.size()) ? .9f : 0;
                Directions.Add(FVector3f(FMath::Cos(Angle), FMath::Sin(Angle), ZNormal).GetSafeNormal());
            }
            ++Row;
        }
        auto Corner = [&](int32 R, int32 U)
        {
            const int32 Index = R * Sides + U % Sides;
            const FVertexInstanceID Id = Description.CreateVertexInstance(Points[Index]);
            Normals[Id] = Directions[Index];
            const FVector3f Normal = Directions[Index];
            Tangents[Id] = FVector3f(-Normal.Y, Normal.X, 0).GetSafeNormal();
            Signs[Id] = 1.f;
            UVs.Set(Id, 0, FVector2f(static_cast<float>(U) / Sides, static_cast<float>(R) / (Row - 1)));
            return Id;
        };
        for (int32 R = 0; R < Row - 1; ++R)
        {
            for (int32 S = 0; S < Sides; ++S)
            {
                if(Dashed && S%2) continue;
                const FVertexInstanceID Face[] = {Corner(R, S), Corner(R, S + 1), Corner(R + 1, S + 1), Corner(R + 1, S)};
                Description.CreatePolygon(Surface, Face);
            }
        }
        UStaticMesh* Mesh = NewObject<UStaticMesh>(Owner);
        Mesh->GetStaticMaterials().Add(FStaticMaterial(nullptr, TEXT("Surface")));
        UStaticMesh::FBuildMeshDescriptionsParams Params;
        Params.bFastBuild = true;
        Params.bMarkPackageDirty = false;
        Mesh->BuildFromMeshDescriptions({&Description}, Params);
        return Mesh;
    }

    const FLinearColor Warning(.95f, .34f, .071f);
    constexpr float Warnings[] = {.68f, .83f, .74f, 1.02f};
    constexpr float ActiveTimes[] = {.64f, .44f, .74f, .92f};
    constexpr float TrapDamage[] = {21.f, 16.f, 27.f, 24.f};
}

void AGoblinDenMode::ConfigureHazards()
{
    // Reuse one dashed mesh per attack instead of spawning 21 or 31 components.
    Shapes.Add(TEXT("NearTell"), CastMesh(this, {{0,-1,97,97},{0,-1,103,103},{0,1,103,103},{0,1,97,97},{0,-1,97,97}},42,0,true));
    Shapes.Add(TEXT("WideTell"), CastMesh(this, {{0,-1,99,99},{0,-1,101,101},{0,1,101,101},{0,1,99,99},{0,-1,99,99}},62,0,true));
    Shapes.Add(TEXT("ImpactChip"), CastMesh(this, {{0,-50,1,1},{0,-22,43,43},{0,20,46,46},{0,50,1,1}},6,.05f));
    Shapes.Add(TEXT("ForgedSpike"), CastMesh(this, {{0,0,1,1},{0,4,46,40},{0,14,43,36},{-3,30,33,27},{-8,68,20,14},{-14,100,1,1}}, 4, .08f));
    Shapes.Add(TEXT("Sickle"), CastMesh(this, {{-12,0,2,2},{-8,6,36,8},{0,22,43,8},{10,50,33,6},{16,81,22,4},{8,100,1,1}}, 6, .035f));
    Shapes.Add(TEXT("NestRib"), CastMesh(this, {{0,0,2,2},{2,7,39,36},{12,26,41,33},{21,48,31,25},{18,70,24,20},{3,87,14,15},{-22,100,1,1}}, 12, .16f));
    Shapes.Add(TEXT("Membrane"), CastMesh(this, {{0,0,1,1},{-3,7,30,29},{0,23,43,37},{4,49,51,43},{3,71,43,39},{-4,86,32,34},{-10,95,20,19},{-14,100,1,1}}, 20, .11f));

    Tint(TEXT("OldSteel"), FLinearColor(.23f,.22f,.19f), 0, .58f);
    Tint(TEXT("Rust"), FLinearColor(.19f,.075f,.036f), 0, .31f);
    Tint(TEXT("Tar"), FLinearColor(.031f,.018f,.016f), 0, 0);
    Tint(TEXT("Callus"), FLinearColor(.18f,.098f,.057f), 0, 0);
    Tint(TEXT("NestBone"), FLinearColor(.28f,.20f,.135f), 0, 0);
    Tint(TEXT("WetTissue"), FLinearColor(.25f,.053f,.039f), .04f, 0);
    if (auto* Wet = Cast<UMaterialInstanceDynamic>(Surfaces.FindRef(TEXT("WetTissue"))))
        Wet->SetScalarParameterValue(TEXT("Roughness"), .38f);
}

void AGoblinDenMode::MakeTrap(const FDenTrapCell& Cell)
{
    FDenTrap& Trap = Traps.AddDefaulted_GetRef();
    Trap.Type = Cell.Type;
    Trap.Center = Center(Cell.Cell);
    const bool NorthSouth = IsWalkable(Cell.Cell + FIntPoint(0, 1)) && IsWalkable(Cell.Cell - FIntPoint(0, 1));
    Trap.Axis = NorthSouth ? FVector::RightVector : FVector::ForwardVector;
    const FVector At = Trap.Center;
    const FVector Across = FVector::CrossProduct(FVector::UpVector, Trap.Axis);
    const FRotator Rotation = Trap.Axis.Rotation();
    AActor* Fixture = Group(TEXT("Dungeon mechanism"), At);
    Trap.Signal = UMaterialInstanceDynamic::Create(Surfaces.FindRef(TEXT("DenTint")), Fixture);
    Trap.Signal->SetVectorParameterValue(TEXT("Color"), FLinearColor(.20f,.082f,.036f));

    Piece(Fixture,TEXT("Block"),TEXT("Rust"),At+FVector(0,0,2),FVector(291,270,12),Rotation);
    Piece(Fixture,TEXT("Block"),TEXT("Tar"),At+FVector(0,0,7),FVector(267,246,9),Rotation);
    for (float Side : {-1.f, 1.f})
    {
        const FVector Edge = At + Across * Side * 127 + FVector(0,0,14);
        Piece(Fixture,TEXT("Block"),TEXT("OldSteel"),Edge,FVector(281,13,14),Rotation);
        for (int32 I=-2; I<=2; ++I)
        {
            const FVector Seat = Edge + Trap.Axis * (52 * I);
            Piece(Fixture,TEXT("Cylinder"),TEXT("Bronze"),Seat+FVector(0,0,8),FVector(11,11,6),Rotation);
            auto* Inlay = Piece(Fixture,TEXT("Block"),TEXT("Rust"),Seat-Across*Side*16+FVector(0,0,4),
                FVector(35,3,2),Rotation,false);
            Inlay->SetMaterial(0,Trap.Signal);
        }
    }
    for (int32 I=-3; I<=3; ++I)
        Piece(Fixture,TEXT("Block"),TEXT("Iron"),At+Across*29*I+FVector(0,0,11),FVector(255,7,8),Rotation);

    if (Trap.Type == 0)
    {
        for (int32 I=-1; I<=1; ++I)
        {
            for (int32 J=-2; J<=2; ++J)
            {
                const FVector Seat = At + Trap.Axis * (I*74+J%2*13) + Across * (J*46);
                // A dark socket and a narrow worn rim, visible even with spikes retracted.
                Piece(Fixture,TEXT("Cylinder"),TEXT("Rust"),Seat+FVector(0,0,14),FVector(36,36,8),Rotation,false);
                Piece(Fixture,TEXT("Cylinder"),TEXT("Tar"),Seat+FVector(0,0,18),FVector(27,27,2),Rotation,false);
                Trap.Moving.Add(Piece(Fixture,TEXT("ForgedSpike"),TEXT("OldSteel"),Seat-FVector(0,0,100),
                    FVector(27,24,114),FRotator(0,J*39+I*22,0)));
            }
        }
    }
    else if (Trap.Type == 1)
    {
        for (int32 I=-1; I<=1; ++I)
        {
            const FVector Mount = At-Trap.Axis*133+Across*I*70+FVector(0,0,49);
            Piece(Fixture,TEXT("Block"),TEXT("OldSteel"),Mount,FVector(46,35,91),Rotation);
            Piece(Fixture,TEXT("Cylinder"),TEXT("Bronze"),Mount+Trap.Axis*28,FVector(25,25,28),FRotator(90,Rotation.Yaw,0));
            Piece(Fixture,TEXT("Cylinder"),TEXT("Tar"),Mount+Trap.Axis*43,FVector(13,13,3),FRotator(90,Rotation.Yaw,0));
            auto* Wire = Piece(Fixture,TEXT("Block"),TEXT("Rust"),At+Across*I*70+FVector(0,0,15),
                FVector(264,2,2),Rotation,false);
            Wire->SetMaterial(0,Trap.Signal);
        }
    }
    else if (Trap.Type == 2)
    {
        for (float Side : {-1.f, 1.f})
        {
            const FVector Rail = At+Trap.Axis*137*Side+FVector(0,0,31);
            Piece(Fixture,TEXT("Block"),TEXT("OldSteel"),Rail,FVector(19,244,22),Rotation);
            for (int32 I=-3; I<=3; ++I)
                Piece(Fixture,TEXT("Block"),TEXT("Rust"),Rail+Across*32*I+FVector(0,0,12),FVector(25,6,5),Rotation);
        }
        Trap.Moving.Add(Piece(Fixture,TEXT("Block"),TEXT("Rust"),At-Across*111+FVector(0,0,31),
            FVector(271,14,14),Rotation));
        for (int32 I=-3; I<=3; ++I)
            Trap.Moving.Add(Piece(Fixture,TEXT("Sickle"),TEXT("OldSteel"),At+Trap.Axis*37*I-Across*111+FVector(0,0,28),
                FVector(38,22,87),FRotator(0,Rotation.Yaw+90,0)));
        Trap.SweepOffset = -111;
    }
    else
    {
        Piece(Fixture,TEXT("Cylinder"),TEXT("AshSlate"),At+FVector(0,0,11),FVector(230,230,21));
        Piece(Fixture,TEXT("Cylinder"),TEXT("Iron"),At+FVector(0,0,23),FVector(196,196,9));
        for (int32 I=0; I<10; ++I)
        {
            const FVector Ray = FVector::ForwardVector.RotateAngleAxis(I*36.f,FVector::UpVector);
            const FVector Port = At+Ray*62+FVector(0,0,31);
            Piece(Fixture,TEXT("Block"),TEXT("OldSteel"),Port,FVector(35,16,7),Ray.Rotation());
            auto* Slit = Piece(Fixture,TEXT("Block"),TEXT("Rust"),Port+FVector(0,0,4),FVector(25,6,2),Ray.Rotation(),false);
            Slit->SetMaterial(0,Trap.Signal);
        }
    }
}

void AGoblinDenMode::UpdateTraps(float Delta)
{
    for (FDenTrap& Trap : Traps)
    {
        const int32 Type = Trap.Type;
        const FVector At = Trap.Center;
        const FVector Across = FVector::CrossProduct(FVector::UpVector, Trap.Axis);
        const FVector Offset = HeroPosition - At;
        const float Along = FVector::DotProduct(Offset, Trap.Axis);
        const float Lateral = FVector::DotProduct(Offset, Across);

        Trap.Time = FMath::Max(0.f, Trap.Time - Delta);
        if (Trap.Phase == 0 && Trap.Time <= 0 && Offset.SizeSquared2D() < FMath::Square(Type == 0 ? 182.f : 278.f) &&
            OpenFraction(At, HeroPosition) >= 1.f)
        {
            Trap.Phase = 1;
            Trap.Time = Warnings[Type];
            Trap.Struck = false;
            Sound(TEXT("trap_wind"),At,.84f);
        }
        else if (Trap.Phase == 1 && Trap.Time <= 0)
        {
            Trap.Phase = 2;
            Trap.Time = ActiveTimes[Type];
            Sound(TEXT("trap_release"),At,.92f);
            if (Type == 1)
                for (int32 I=-1; I<=1; ++I)
                    MakeBolt(At-Trap.Axis*159+Across*I*70,Trap.Axis,TrapDamage[Type],true,1560,4,0,false,false,TEXT("a dart trap"));
            Burst(At+FVector(0,0,25),Type==3 ? TEXT("Spark") : TEXT("Dust"),Type==3 ? 28 : 11,Type==3 ? 480 : 225);
        }
        else if (Trap.Phase == 2 && Trap.Time <= 0)
        {
            Trap.Phase = 3;
            Trap.Time = .37f;
        }
        else if (Trap.Phase == 3 && Trap.Time <= 0)
        {
            Trap.Phase = 0;
            Trap.Time = .88f;
        }

        const float Progress = 1.f - Trap.Time / (Trap.Phase == 1 ? Warnings[Type] : ActiveTimes[Type]);
        const float Glow = Trap.Phase == 1 ? .44f + FMath::Clamp(Progress,0.f,1.f) * 1.4f
            : Trap.Phase == 2 ? 2.1f : .025f;
        Trap.Signal->SetVectorParameterValue(TEXT("Emissive"), Warning * Glow);

        if (Type == 0)
        {
            const float Extension = Trap.Phase == 2 ? FMath::Clamp(Progress*10,0.f,1.f) :
                Trap.Phase == 3 ? Trap.Time/.37f : 0.f;
            for (UStaticMeshComponent* Tooth : Trap.Moving)
            {
                FVector Position = Tooth->GetComponentLocation();
                Position.Z = -100 + 112 * Extension;
                Tooth->SetWorldLocation(Position);
            }
        }
        const float FormerSweep = Trap.SweepOffset;
        if (Type == 2)
        {
            const float Sweep = Trap.Phase == 2 ? FMath::Lerp(-111.f, 111.f, FMath::Clamp(Progress,0.f,1.f))
                : Trap.Phase == 3 ? FMath::Lerp(-111.f,111.f,Trap.Time/.37f) : -111.f;
            for (UStaticMeshComponent* Blade : Trap.Moving)
                Blade->AddWorldOffset(Across*(Sweep-FormerSweep));
            Trap.SweepOffset = Sweep;
        }
        if (Trap.Phase != 2 || Trap.Struck || Type == 1) continue;
        const bool OnTeeth = Type == 0 && Progress > .08f && FMath::Abs(Along)<126 && FMath::Abs(Lateral)<117;
        const bool InSweep = Type == 2 && FMath::Abs(Along)<146 &&
            Lateral > FMath::Min(FormerSweep,Trap.SweepOffset)-33 && Lateral < FMath::Max(FormerSweep,Trap.SweepOffset)+33;
        const bool InVent = Type == 3 && Offset.SizeSquared2D() < FMath::Square(118.f);
        if (OnTeeth || InSweep || InVent)
        {
            Trap.Struck = true;
            Hurt(TrapDamage[Type],At,Type==0 ? TEXT("floor spikes") : Type==2 ? TEXT("a swinging blade") : TEXT("a fire vent"));
        }
    }
}

void AGoblinDenMode::MakeNest(FIntPoint Cell, FName Ground)
{
    FDenNest& Nest = Nests.AddDefaulted_GetRef();
    Nest.Center = Center(Cell);
    Nest.Breed=IsExpedition()?(Nests.Num()+FloorIndex)%3:0;
    Nest.Maximum = Nest.Health = 117 + Level*24.f;
    Nest.Spawn = Art.FRandRange(1.5f,4.f);
    const FVector At = Nest.Center;
    const FVector Sides[] = {FVector::ForwardVector, -FVector::ForwardVector, FVector::RightVector, -FVector::RightVector};
    for (FVector Side : Sides)
    {
        if (!IsWalkable(Tile(At+Side*240))) continue;
        Nest.Opening = Side;
        break;
    }
    Nest.Actor = Group(TEXT("Brood reliquary"),At);
    // Each biome has its own reliquary: Rootvein brood, Thornveil briar hive, Cinder kiln maw.
    const bool Hive = Level==1 && Shapes.Contains(TEXT("TVNestRib"));
    const bool Kiln = Level==2 && Shapes.Contains(TEXT("CENestRib"));
    if (!Hive && !Kiln) Piece(Nest.Actor,TEXT("VesperSpoor"),NAME_None,At,FVector(105),Nest.Opening.Rotation(),false);
    Piece(Nest.Actor,Hive ? FName(TEXT("TVNestRoots")) : Kiln ? FName(TEXT("CENestBase")) : Level==0 && Shapes.Contains(TEXT("RVBower")) ? FName(TEXT("RVBower")) : FName(TEXT("BroodRoots")),NAME_None,At,FVector(100),Nest.Opening.Rotation());
    for (int32 I=0; I<7; ++I)
    {
        const FVector Ray = Nest.Opening.RotateAngleAxis(28.f+I*50.f,FVector::UpVector);
        auto* Rib = Piece(Nest.Actor,Hive ? FName(TEXT("TVNestRib")) : Kiln ? FName(TEXT("CENestRib")) : Level==0 && Shapes.Contains(TEXT("RVValve")) ? FName(TEXT("RVValve")) : FName(TEXT("BroodRib")),NAME_None,At+Ray*67+FVector(0,0,6),
            FVector(100,96,Art.FRandRange(91,105)),FRotator(0,Ray.Rotation().Yaw+180,0));
        Nest.Ribs.Add(Rib);
        Nest.ClosedRibs.Add(Rib->GetRelativeRotation());
    }
    Nest.Heart = Piece(Nest.Actor,Hive ? FName(TEXT("TVNestHeart")) : Kiln ? FName(TEXT("CENestHeart")) : Level==0 && Shapes.Contains(TEXT("RVClutch")) ? FName(TEXT("RVClutch")) : FName(TEXT("BroodHeart")),NAME_None,At+FVector(0,0,14),FVector(100));
    Nest.Veins = UMaterialInstanceDynamic::Create(Nest.Heart->GetMaterial(0),Nest.Actor);
    Nest.Veins->SetVectorParameterValue(TEXT("Color"),FLinearColor(.20f,.047f,.031f));
    Nest.Veins->SetScalarParameterValue(TEXT("Roughness"),.37f);
    Nest.Heart->SetMaterial(0,Nest.Veins);
    Lamp(Nest.Actor,At+FVector(-47,69,194),FLinearColor(1.f,.14f,.042f),1250,412);
    Nest.Light = Lamps.Last().Light;
    Lamps.Pop();
    AddEnemy(Nests.Num()%3,Slide(At,Nest.Opening*158,44));
}

void AGoblinDenMode::UpdateNests(float Delta)
{
    StepFalls(Delta);
    bool Spawned=false;
    for (FDenNest& Nest : Nests)
    {
        if (Nest.Health <= 0) continue;
        Nest.Flinch = FMath::Max(0.f,Nest.Flinch-Delta);
        const bool Nearby = FVector::DistSquared2D(HeroPosition,Nest.Center) < FMath::Square(IsExpedition()?2210.f:1125.f);
        if (Nest.Exposed > 0)
        {
            Nest.Exposed -= Delta;
            if (Nest.Exposed <= 0)
            {
                const FVector Mouth = Nest.Center+Nest.Opening*87;
                const FVector Entry = Slide(Nest.Center,Nest.Opening*175,44);
                if(!IsExpedition())
                {
                    AddEnemy(Art.RandRange(0,Level==0 ? 1 : 2),Entry);
                    Foes.Last().Recovery=.42f;
                }
                else
                {
                    Nest.PendingPack=4-Nest.Breed;
                    Nest.PackDelay=0;
                }
                Burst(Mouth+FVector(0,0,45),TEXT("Blood"),14,215);
                Sound(TEXT("trap_release"),Mouth,.52f);
            }
        }
        else if (Nearby)
        {
            Nest.Spawn -= Delta;
            if (Nest.Spawn <= 0)
            {
                int32 Alive = 0;
                const FVector Entrance = Nest.Center+Nest.Opening*175;
                for (const FDenFoe& Foe : Foes)
                    if (Foe.Health>0 && Foe.Type<3 && FVector::DistSquared2D(Foe.Origin,Entrance)<FMath::Square(95.f)) ++Alive;
                const int Cap=IsExpedition()?9:3;
                Nest.Spawn = Alive>=Cap ? 1.6f : IsExpedition()?2.65f+Nest.Breed*.55f : 8.4f-Level*.8f;
                if (Alive < Cap)
                {
                    Nest.Exposed = 1.19f;
                    Sound(TEXT("nest_open"),Nest.Center,.9f);
                }
            }
        }
        // Budget one rig per frame across all nests. Recheck caps on delivery.
        if(Nest.PendingPack>0)
        {
            Nest.PackDelay-=Delta;
            if(!Spawned && Nest.PackDelay<=0)
            {
                const FVector Entry=Slide(Nest.Center,Nest.Opening*175,44);
                int Living=0, Local=0;
                for(const auto& E:Foes) if(E.Health>0 && E.Type<3)
                {
                    ++Living;
                    if(FVector::DistSquared2D(E.Origin,Entry)<FMath::Square(95.f)) ++Local;
                }
                if(Living>=54 || Local>=9) Nest.PendingPack=0;
                else
                {
                    const int Count=4-Nest.Breed, Index=Count-Nest.PendingPack;
                    const FVector Side=FVector::CrossProduct(Nest.Opening,FVector::UpVector);
                    AddEnemy(Index==0?Nest.Breed:0,Slide(Entry,Side*((Index-(Count-1)*.5f)*88),44));
                    auto& E=Foes.Last();
                    E.Origin=Entry; E.Recovery=.52f; E.Alert=true;
                    --Nest.PendingPack;
                    Nest.PackDelay=.08f;
                    Spawned=true;
                }
            }
        }
        const float Beat = .5f + .5f * FMath::Sin(Clock*4.6f + Nest.Center.X*.017f);
        const float Opening = Nest.Exposed > 0 ? FMath::Clamp((1.19f-Nest.Exposed)*8.f,0.f,1.f) : 0.f;
        const float Heat = .08f+Beat*.075f+Opening*.8f+Nest.Flinch*4.f;
        Nest.Light->SetIntensity(820+Beat*365+Heat*1820);
        Nest.Veins->SetVectorParameterValue(TEXT("Emissive"),FLinearColor(.92f,.045f,.007f)*Heat);
        Nest.Heart->SetRelativeScale3D(FVector(.91f,.95f,1.02f)*(1+Beat*.045f+Opening*.085f));
        for (int32 I=0; I<Nest.Ribs.Num(); ++I)
        {
            FRotator Target = Nest.ClosedRibs[I];
            Target.Pitch += Opening * 42 + Beat * 1.8f;
            Nest.Ribs[I]->SetRelativeRotation(FMath::RInterpTo(Nest.Ribs[I]->GetRelativeRotation(),Target,Delta,12));
        }
    }
}

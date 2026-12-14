#include "WorldBuilder.h"
#include "GladAssets.h"
#include "Interactable.h"
#include "Townsfolk.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/SkyLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"

namespace
{
	FVector Rot(const FVector& Local, float Yaw)
	{
		return FRotator(0, Yaw, 0).RotateVector(Local);
	}
}

AWorldBuilder::AWorldBuilder()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent->SetMobility(EComponentMobility::Static);
	Rng.Initialize(1977);
}

// ---------------------------------------------------------------------------------------------
// Primitive helpers
// ---------------------------------------------------------------------------------------------

UInstancedStaticMeshComponent* AWorldBuilder::Batch(UStaticMesh* Mesh, const FLinearColor& Colour, bool bCollide)
{
	const FString Key = FString::Printf(TEXT("%s_%s_%d"), *Mesh->GetName(), *Colour.ToFColor(false).ToHex(), bCollide ? 1 : 0);
	if (TObjectPtr<UInstancedStaticMeshComponent>* Found = Batches.Find(Key))
	{
		return *Found;
	}
	UInstancedStaticMeshComponent* Ism = NewObject<UInstancedStaticMeshComponent>(this);
	Ism->SetupAttachment(RootComponent);
	Ism->SetStaticMesh(Mesh);
	Ism->SetMaterial(0, GladAssets::MakeTint(Ism, Colour));
	Ism->SetMobility(EComponentMobility::Static);
	if (bCollide)
	{
		Ism->SetCollisionProfileName(TEXT("BlockAll"));
	}
	else
	{
		Ism->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	Ism->RegisterComponent();
	AddInstanceComponent(Ism);
	Batches.Add(Key, Ism);
	return Ism;
}

void AWorldBuilder::Add(UStaticMesh* Mesh, const FTransform& T, const FLinearColor& Colour, bool bCollide)
{
	Batch(Mesh, Colour, bCollide)->AddInstance(T, true);
}

void AWorldBuilder::Box(const FVector& Center, const FVector& Size, const FLinearColor& Colour, float Yaw, float Pitch, float Roll)
{
	Add(GladAssets::Cube(), FTransform(FRotator(Pitch, Yaw, Roll), Center, Size / 100.f), Colour);
}

void AWorldBuilder::Cyl(const FVector& Base, float Radius, float Height, const FLinearColor& Colour)
{
	Add(GladAssets::Cylinder(), FTransform(FRotator::ZeroRotator, Base + FVector(0, 0, Height * 0.5f), FVector(Radius / 50.f, Radius / 50.f, Height / 100.f)), Colour);
}

void AWorldBuilder::Ball(const FVector& Center, const FVector& Size, const FLinearColor& Colour)
{
	Add(GladAssets::Sphere(), FTransform(FRotator::ZeroRotator, Center, Size / 100.f), Colour);
}

void AWorldBuilder::Spike(const FVector& Base, float Radius, float Height, const FLinearColor& Colour)
{
	Add(GladAssets::Cone(), FTransform(FRotator::ZeroRotator, Base + FVector(0, 0, Height * 0.5f), FVector(Radius / 50.f, Radius / 50.f, Height / 100.f)), Colour);
}

AInteractable* AWorldBuilder::Interact(EInteractKind Kind, FName Id, const FString& Label, const FVector& Loc, float Yaw, const FLinearColor& Colour)
{
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AInteractable* I = GetWorld()->SpawnActor<AInteractable>(AInteractable::StaticClass(), Loc, FRotator(0, Yaw, 0), P);
	I->Setup(Kind, Id, Label, Colour);
	return I;
}

ATownsfolk* AWorldBuilder::Person(const FVector& Loc, const FLinearColor& Colour, bool bWander, float WanderRadius, float Scale)
{
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	ATownsfolk* T = GetWorld()->SpawnActor<ATownsfolk>(ATownsfolk::StaticClass(), Loc + FVector(0, 0, 95.f * Scale), FRotator(0, Rng.FRandRange(0, 360), 0), P);
	if (T)
	{
		T->bWander = bWander;
		T->WanderRadius = WanderRadius;
		T->SetActorScale3D(FVector(Scale));
		T->BuildLook(EFighterStyle::Slave, Colour, Rng.FRand() < 0.45f, Rng.FRand() < 0.3f);
	}
	return T;
}

// ---------------------------------------------------------------------------------------------
// Building blocks
// ---------------------------------------------------------------------------------------------

void AWorldBuilder::Ground(float HalfSize, const FLinearColor& Colour)
{
	Box(FVector(0, 0, -50), FVector(HalfSize * 2.f, HalfSize * 2.f, 100.f), Colour);
}

void AWorldBuilder::Road(const FVector& From, const FVector& To, float Width, const FLinearColor& Colour)
{
	const FVector D = To - From;
	const float Len = D.Size2D();
	const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X));
	Add(GladAssets::Cube(), FTransform(FRotator(0, Yaw, 0), (From + To) * 0.5f + FVector(0, 0, 1), FVector(Len / 100.f, Width / 100.f, 0.04f)), Colour, false);
}

void AWorldBuilder::Walls(const FVector& C, float SX, float SY, float H, float T, const FLinearColor& Colour, float DoorX, float DoorWidth)
{
	const float Z = C.Z + H * 0.5f;
	// -X wall and +/-Y walls
	Box(FVector(C.X - SX * 0.5f, C.Y, Z), FVector(T, SY, H), Colour);
	Box(FVector(C.X, C.Y - SY * 0.5f, Z), FVector(SX, T, H), Colour);
	Box(FVector(C.X, C.Y + SY * 0.5f, Z), FVector(SX, T, H), Colour);
	// +X wall with an optional door in the middle
	if (DoorWidth > 0.f)
	{
		const float Side = (SY - DoorWidth) * 0.5f;
		Box(FVector(C.X + SX * 0.5f, C.Y - DoorWidth * 0.5f - Side * 0.5f, Z), FVector(T, Side, H), Colour);
		Box(FVector(C.X + SX * 0.5f, C.Y + DoorWidth * 0.5f + Side * 0.5f, Z), FVector(T, Side, H), Colour);
		Box(FVector(C.X + SX * 0.5f, C.Y, C.Z + H - 40.f), FVector(T, DoorWidth, 80.f), Colour);
	}
	else
	{
		Box(FVector(C.X + SX * 0.5f, C.Y, Z), FVector(T, SY, H), Colour);
	}
}

void AWorldBuilder::PitchedRoof(const FVector& C, float SX, float SY, float BaseZ, const FLinearColor& Colour)
{
	const float Angle = 22.f;
	const float Half = SY * 0.5f;
	const float SlabW = Half / FMath::Cos(FMath::DegreesToRadians(Angle)) + 40.f;
	const float Rise = FMath::Tan(FMath::DegreesToRadians(Angle)) * Half * 0.5f;
	Box(FVector(C.X, C.Y - Half * 0.5f, BaseZ + Rise), FVector(SX + 80.f, SlabW, 18.f), Colour, 0.f, 0.f, -Angle);
	Box(FVector(C.X, C.Y + Half * 0.5f, BaseZ + Rise), FVector(SX + 80.f, SlabW, 18.f), Colour, 0.f, 0.f, Angle);
}

void AWorldBuilder::House(const FVector& C, float SX, float SY, float H, const FLinearColor& Wall, const FLinearColor& Roof, float Yaw)
{
	Add(GladAssets::Cube(), FTransform(FRotator(0, Yaw, 0), C + FVector(0, 0, H * 0.5f), FVector(SX, SY, H) / 100.f), Wall);
	const float Angle = 22.f;
	const float Half = SY * 0.5f;
	const float SlabW = Half / FMath::Cos(FMath::DegreesToRadians(Angle)) + 40.f;
	const float Rise = FMath::Tan(FMath::DegreesToRadians(Angle)) * Half * 0.5f;
	Add(GladAssets::Cube(), FTransform(FRotator(0, Yaw, -Angle), C + Rot(FVector(0, -Half * 0.5f, H + Rise), Yaw), FVector(SX + 80.f, SlabW, 18.f) / 100.f), Roof);
	Add(GladAssets::Cube(), FTransform(FRotator(0, Yaw, Angle), C + Rot(FVector(0, Half * 0.5f, H + Rise), Yaw), FVector(SX + 80.f, SlabW, 18.f) / 100.f), Roof);
	// A dark doorway on the front face.
	Add(GladAssets::Cube(), FTransform(FRotator(0, Yaw, 0), C + Rot(FVector(SX * 0.5f, 0, 110), Yaw), FVector(8, 140, 220) / 100.f), FLinearColor(0.08f, 0.06f, 0.05f), false);
}

void AWorldBuilder::Column(const FVector& Base, float Height, float Radius, const FLinearColor& Colour)
{
	Cyl(Base, Radius, Height, Colour);
	Box(Base + FVector(0, 0, Height + 12.f), FVector(Radius * 2.6f, Radius * 2.6f, 24.f), Colour);
	Box(Base + FVector(0, 0, 10.f), FVector(Radius * 2.4f, Radius * 2.4f, 20.f), Colour);
}

void AWorldBuilder::Stall(const FVector& C, float Yaw, const FLinearColor& Awning)
{
	const FTransform T(FRotator(0, Yaw, 0), C);
	auto P = [&](const FVector& L) { return T.TransformPosition(L); };
	Add(GladAssets::Cube(), FTransform(FRotator(0, Yaw, 0), P(FVector(0, 0, 50)), FVector(1.2f, 3.f, 1.f)), GladColours::Wood);
	for (const FVector& Post : { FVector(-80, -150, 0), FVector(-80, 150, 0), FVector(80, -150, 0), FVector(80, 150, 0) })
	{
		Cyl(P(Post), 6.f, 250.f, GladColours::Wood);
	}
	Add(GladAssets::Cube(), FTransform(FRotator(0, Yaw, 12), P(FVector(0, 0, 255)), FVector(2.2f, 3.4f, 0.06f)), Awning, false);
	// Goods on the counter
	for (int32 i = 0; i < 4; ++i)
	{
		const FLinearColor Goods = (i % 2) ? FLinearColor(0.7f, 0.35f, 0.1f) : FLinearColor(0.3f, 0.5f, 0.15f);
		Ball(P(FVector(Rng.FRandRange(-30, 30), -110 + i * 70, 112)), FVector(34, 34, 26), Goods);
	}
}

void AWorldBuilder::Temple(const FVector& C, float S, float Yaw, const FLinearColor& Stone)
{
	auto P = [&](float X, float Y, float Z) { return C + Rot(FVector(X, Y, Z) * S, Yaw); };
	auto B = [&](float X, float Y, float Z, float SX, float SY, float SZ, const FLinearColor& Col, float Roll = 0.f) {
		Add(GladAssets::Cube(), FTransform(FRotator(0, Yaw, Roll), P(X, Y, Z), FVector(SX, SY, SZ) * S / 100.f), Col);
	};
	// Podium and steps (the steps face local +X)
	B(0, 0, 100, 2400, 1400, 200, Stone);
	for (int32 i = 0; i < 4; ++i)
	{
		B(1300 + i * 60, 0, 25 + (3 - i) * 50, 120, 900, 50 + (3 - i) * 100 - 100 + 50, Stone);
	}
	// Cella
	B(-300, 0, 200 + 450, 1500, 1000, 900, Stone * 0.95f);
	// Portico columns
	for (int32 i = 0; i < 6; ++i)
	{
		const float Y = -600.f + i * 240.f;
		Column(P(1000, Y, 200), 880.f * S, 45.f * S, Stone);
		Column(P(700, Y, 200), 880.f * S, 45.f * S, Stone);
	}
	// Entablature and pediment
	B(0, 0, 1130, 2450, 1450, 100, Stone);
	const float Angle = 16.f;
	B(0, -360, 1260, 2500, 780, 30, GladColours::Tile, -Angle);
	B(0, 360, 1260, 2500, 780, 30, GladColours::Tile, Angle);
}

void AWorldBuilder::Tree(const FVector& Base, float S)
{
	Cyl(Base, 18.f * S, 260.f * S, GladColours::Wood);
	Ball(Base + FVector(0, 0, 300 * S), FVector(320, 320, 220) * S, GladColours::Olive);
	Ball(Base + FVector(60, 40, 380 * S), FVector(220, 220, 160) * S, GladColours::Olive * 1.1f);
}

void AWorldBuilder::Cypress(const FVector& Base, float S)
{
	Cyl(Base, 12.f * S, 120.f * S, GladColours::Wood);
	Spike(Base + FVector(0, 0, 60 * S), 75.f * S, 900.f * S, GladColours::Leaf);
}

void AWorldBuilder::Amphorae(const FVector& C, int32 Count)
{
	for (int32 i = 0; i < Count; ++i)
	{
		const FVector P = C + FVector((i % 3) * 45.f, (i / 3) * 45.f, 0);
		Ball(P + FVector(0, 0, 45), FVector(38, 38, 80), FLinearColor(0.6f, 0.3f, 0.15f));
		Cyl(P + FVector(0, 0, 80), 7.f, 25.f, FLinearColor(0.55f, 0.28f, 0.14f));
	}
}

void AWorldBuilder::Villa(const FVector& C, bool bTown)
{
	const FLinearColor Wall = bTown ? GladColours::Plaster : FLinearColor(0.85f, 0.78f, 0.62f);
	const float SX = 3600.f, SY = 2800.f, H = 420.f, Ring = 600.f;

	// Floor (mosaic-ish), walls with a door facing +X, and a red plinth band
	Box(C + FVector(0, 0, 4), FVector(SX, SY, 8), FLinearColor(0.7f, 0.62f, 0.5f));
	Walls(C, SX, SY, H, 50.f, Wall, 0.f, 320.f);
	Walls(C, SX + 4.f, SY + 4.f, 90.f, 54.f, GladColours::PlasterRed, 0.f, 320.f);

	// Roof over the ring of rooms, sloping gently inwards (compluvium)
	const float RZ = C.Z + H + 20.f;
	Box(C + FVector(SX * 0.5f - Ring * 0.5f, 0, RZ - C.Z), FVector(Ring + 100.f, SY + 100.f, 30.f), GladColours::Tile, 0.f, 8.f);
	Box(C + FVector(-SX * 0.5f + Ring * 0.5f, 0, RZ - C.Z), FVector(Ring + 100.f, SY + 100.f, 30.f), GladColours::Tile, 0.f, -8.f);
	Box(C + FVector(0, SY * 0.5f - Ring * 0.5f, RZ - C.Z), FVector(SX - 2.f * Ring, Ring + 100.f, 30.f), GladColours::Tile, 0.f, 0.f, 8.f);
	Box(C + FVector(0, -SY * 0.5f + Ring * 0.5f, RZ - C.Z), FVector(SX - 2.f * Ring, Ring + 100.f, 30.f), GladColours::Tile, 0.f, 0.f, -8.f);

	// Peristyle colonnade around the open court
	const float IX = SX * 0.5f - Ring, IY = SY * 0.5f - Ring;
	for (float X = -IX; X <= IX + 1.f; X += 400.f)
	{
		Column(C + FVector(X, -IY, 0), H, 22.f, GladColours::Marble);
		Column(C + FVector(X, IY, 0), H, 22.f, GladColours::Marble);
	}
	for (float Y = -IY + 400.f; Y < IY; Y += 400.f)
	{
		Column(C + FVector(-IX, Y, 0), H, 22.f, GladColours::Marble);
		Column(C + FVector(IX, Y, 0), H, 22.f, GladColours::Marble);
	}

	// Impluvium, garden beds, a fountain
	Box(C + FVector(-200, 0, 12), FVector(460, 340, 24), GladColours::Marble);
	Box(C + FVector(-200, 0, 20), FVector(400, 280, 20), GladColours::Water);
	Box(C + FVector(500, -500, 30), FVector(500, 200, 60), GladColours::Leaf);
	Box(C + FVector(500, 500, 30), FVector(500, 200, 60), GladColours::Leaf);
	Cyl(C + FVector(-200, 0, 20), 20.f, 120.f, GladColours::Marble);

	// Room partitions inside the ring (with gaps to walk through)
	for (float Y : { -SY * 0.5f + Ring, SY * 0.5f - Ring })
	{
		Box(C + FVector(SX * 0.5f - Ring * 0.5f, Y * 0.55f, H * 0.5f), FVector(Ring - 200.f, 30.f, H), Wall);
		Box(C + FVector(-SX * 0.5f + Ring * 0.5f, Y * 0.55f, H * 0.5f), FVector(Ring - 200.f, 30.f, H), Wall);
	}

	// Kitchen (culina): hearth and amphorae
	Box(C + FVector(1500, -1100, 50), FVector(200, 300, 100), FLinearColor(0.4f, 0.38f, 0.35f));
	Box(C + FVector(1500, -1100, 105), FVector(160, 240, 10), FLinearColor(0.15f, 0.1f, 0.08f));
	Amphorae(C + FVector(1250, -1300, 0), 5);
	// Cellar: rows of wine amphorae
	Amphorae(C + FVector(-1650, -1300, 0), 9);
	Amphorae(C + FVector(-1350, -1300, 0), 6);
	// Triclinium couches
	Box(C + FVector(-1000, 1150, 30), FVector(500, 150, 60), FLinearColor(0.6f, 0.2f, 0.15f));
	Box(C + FVector(-700, 1150, 30), FVector(150, 500, 60), FLinearColor(0.6f, 0.2f, 0.15f));
}

void AWorldBuilder::Ludus(const FVector& C)
{
	const float SX = 3000.f, SY = 2400.f;
	Box(C + FVector(0, 0, 3), FVector(SX, SY, 6), GladColours::Sand);
	// Wooden palisade with a gate on +X
	for (float X = -SX * 0.5f; X <= SX * 0.5f + 1.f; X += 300.f)
	{
		Cyl(C + FVector(X, -SY * 0.5f, 0), 14.f, 220.f, GladColours::Wood);
		Cyl(C + FVector(X, SY * 0.5f, 0), 14.f, 220.f, GladColours::Wood);
	}
	for (float Y = -SY * 0.5f + 300.f; Y < SY * 0.5f; Y += 300.f)
	{
		Cyl(C + FVector(-SX * 0.5f, Y, 0), 14.f, 220.f, GladColours::Wood);
		if (FMath::Abs(Y) > 300.f) Cyl(C + FVector(SX * 0.5f, Y, 0), 14.f, 220.f, GladColours::Wood);
	}
	Walls(C, SX, SY, 160.f, 16.f, GladColours::WoodLight, 0.f, 700.f);
	// Barracks along the back
	House(C + FVector(-SX * 0.5f - 500.f, 0, 0), 800.f, SY, 380.f, FLinearColor(0.7f, 0.62f, 0.5f), GladColours::Tile);
	// Weapon racks
	for (int32 i = 0; i < 5; ++i)
	{
		Box(C + FVector(-1300, -1050 + i * 60, 100), FVector(10, 10, 200), GladColours::WoodLight, 0, 10.f);
	}
	Box(C + FVector(-1300, -930, 150), FVector(20, 340, 12), GladColours::Wood);
}

void AWorldBuilder::Amphitheatre(const FVector& C, float R, int32 Tiers, bool bStone, float E)
{
	const FLinearColor Stone = bStone ? GladColours::Travertine : GladColours::WoodLight;
	const FLinearColor Dark = bStone ? GladColours::Travertine * 0.75f : GladColours::Wood;

	// Sand floor
	Add(GladAssets::Cylinder(), FTransform(FRotator::ZeroRotator, C + FVector(0, 0, 4), FVector(2.f * R * E / 100.f, 2.f * R / 100.f, 0.08f)), GladColours::Sand);

	auto Pt = [&](float Theta, float D) { return C + FVector(FMath::Cos(Theta) * (R * E + D), FMath::Sin(Theta) * (R + D), 0.f); };
	auto Tangent = [&](float Theta, float D) {
		const FVector T(-FMath::Sin(Theta) * (R * E + D), FMath::Cos(Theta) * (R + D), 0.f);
		return T;
	};

	const int32 N = bStone ? 72 : 48;
	const float Step = 2.f * PI / N;
	const float TierDepth = bStone ? 420.f : 350.f;

	for (int32 i = 0; i < N; ++i)
	{
		const float Th = i * Step;
		// Podium wall that keeps fighters in
		{
			const FVector T = Tangent(Th, 60.f);
			const float Len = T.Size() * Step * 1.06f;
			const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(T.Y, T.X));
			Add(GladAssets::Cube(), FTransform(FRotator(0, Yaw, 0), Pt(Th, 60.f) + FVector(0, 0, 200), FVector(Len / 100.f, 0.6f, 4.f)), bStone ? GladColours::Marble : GladColours::Wood);
		}
		// Stepped seating, rising outwards
		for (int32 t = 0; t < Tiers; ++t)
		{
			const float D = 120.f + TierDepth * (t + 0.5f);
			const float Hgt = 400.f + t * (bStone ? 420.f : 300.f);
			const FVector T = Tangent(Th, D);
			const float Len = T.Size() * Step * 1.06f;
			const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(T.Y, T.X));
			Add(GladAssets::Cube(), FTransform(FRotator(0, Yaw, 0), Pt(Th, D) + FVector(0, 0, Hgt * 0.5f), FVector(Len / 100.f, TierDepth / 100.f, Hgt / 100.f)), (t % 2) ? Stone : Stone * 0.92f);
		}
		// Outer facade: piers with arcades between them
		const float DOut = 120.f + TierDepth * Tiers + 60.f;
		const float FacadeH = 400.f + (Tiers - 1) * (bStone ? 420.f : 300.f) + 250.f;
		const FVector Pier = Pt(Th, DOut);
		const FVector T = Tangent(Th, DOut);
		const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(T.Y, T.X));
		Add(GladAssets::Cube(), FTransform(FRotator(0, Yaw, 0), Pier + FVector(0, 0, FacadeH * 0.5f), FVector(1.4f, 1.2f, FacadeH / 100.f)), Stone);
		const float Len = T.Size() * Step * 1.04f;
		const int32 Levels = bStone ? Tiers : 1;
		for (int32 L = 1; L <= Levels; ++L)
		{
			const float Z = FacadeH * L / float(Levels);
			Add(GladAssets::Cube(), FTransform(FRotator(0, Yaw, 0), Pier + FVector(0, 0, Z - 60.f), FVector(Len / 100.f, 1.1f, 1.2f)), Dark);
		}
	}

	CrowdCenter = C;
	CrowdRadius = R;
	CrowdTiers = Tiers;
	CrowdEllipse = E;
}

void AWorldBuilder::SetCrowdVisible(bool bVisible)
{
	if (bVisible && !bCrowdBuilt && CrowdTiers > 0)
	{
		bCrowdBuilt = true;
		const FLinearColor Togas[] = { FLinearColor(0.85f, 0.82f, 0.75f), GladColours::Cloth1, GladColours::Cloth2, GladColours::Cloth3, FLinearColor(0.4f, 0.3f, 0.2f) };
		TArray<UInstancedStaticMeshComponent*> Sets;
		for (const FLinearColor& Tg : Togas)
		{
			UInstancedStaticMeshComponent* Ism = NewObject<UInstancedStaticMeshComponent>(this);
			Ism->SetupAttachment(RootComponent);
			Ism->SetStaticMesh(GladAssets::Cube());
			Ism->SetMaterial(0, GladAssets::MakeTint(Ism, Tg));
			Ism->SetMobility(EComponentMobility::Static);
			Ism->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Ism->SetCastShadow(false);
			Ism->RegisterComponent();
			AddInstanceComponent(Ism);
			Sets.Add(Ism);
			CrowdBatches.Add(Ism);
		}
		const bool bStone = Location != EGLocation::Village;
		const float TierDepth = bStone ? 420.f : 350.f;
		const float R = CrowdRadius, E = CrowdEllipse;
		for (int32 t = 0; t < CrowdTiers; ++t)
		{
			const float D = 120.f + TierDepth * (t + 0.5f);
			const float Hgt = 400.f + t * (bStone ? 420.f : 300.f);
			const float Circ = 2.f * PI * (R * (1.f + E) * 0.5f + D);
			const int32 Count = FMath::FloorToInt(Circ / 95.f);
			for (int32 k = 0; k < Count; ++k)
			{
				if (Rng.FRand() < 0.12f) continue;
				const float Th = (k + Rng.FRandRange(-0.2f, 0.2f)) * 2.f * PI / Count;
				const FVector P = CrowdCenter + FVector(FMath::Cos(Th) * (R * E + D), FMath::Sin(Th) * (R + D), Hgt + 55.f);
				const float Yaw = FMath::RadiansToDegrees(Th) + 180.f;
				Sets[Rng.RandRange(0, Sets.Num() - 1)]->AddInstance(FTransform(FRotator(0, Yaw, 0), P, FVector(0.42f, 0.5f, 1.1f)), true);
			}
		}
	}
	for (UInstancedStaticMeshComponent* Ism : CrowdBatches)
	{
		Ism->SetVisibility(bVisible);
	}
}

void AWorldBuilder::Fields(const FVector& C, float SX, float SY)
{
	Box(C + FVector(0, 0, 2), FVector(SX, SY, 4), GladColours::Dirt);
	UInstancedStaticMeshComponent* Wheat = Batch(GladAssets::Cube(), GladColours::Wheat, false);
	for (float X = -SX * 0.5f + 100.f; X < SX * 0.5f - 50.f; X += 140.f)
	{
		for (float Y = -SY * 0.5f + 100.f; Y < SY * 0.5f - 50.f; Y += 110.f)
		{
			if (FMath::Abs(Y) < 160.f) continue; // a path through the middle
			const float H = Rng.FRandRange(70.f, 100.f);
			Wheat->AddInstance(FTransform(FRotator(0, Rng.FRandRange(0, 90), 0), C + FVector(X, Y, H * 0.5f), FVector(0.55f, 0.55f, H / 100.f)), true);
		}
	}
}

void AWorldBuilder::Aqueduct(const FVector& From, const FVector& To, float Height)
{
	const FVector D = To - From;
	const float Len = D.Size2D();
	const FVector Dir = D.GetSafeNormal2D();
	const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X));
	for (float S = 0.f; S <= Len; S += 900.f)
	{
		const FVector P = From + Dir * S;
		Box(P + FVector(0, 0, Height * 0.5f), FVector(220, 260, Height), GladColours::Travertine * 0.9f, Yaw);
	}
	Add(GladAssets::Cube(), FTransform(FRotator(0, Yaw, 0), (From + To) * 0.5f + FVector(0, 0, Height + 120.f), FVector(Len / 100.f, 3.f, 2.4f)), GladColours::Travertine * 0.85f);
}

void AWorldBuilder::Hills(float Distance, int32 Count, const FLinearColor& Colour)
{
	for (int32 i = 0; i < Count; ++i)
	{
		const float Th = 2.f * PI * i / Count + Rng.FRandRange(-0.1f, 0.1f);
		const float D = Distance * Rng.FRandRange(0.9f, 1.3f);
		const float W = Rng.FRandRange(15000.f, 30000.f);
		const float H = Rng.FRandRange(3000.f, 9000.f);
		Add(GladAssets::Sphere(), FTransform(FRotator::ZeroRotator, FVector(FMath::Cos(Th) * D, FMath::Sin(Th) * D, -H * 0.2f), FVector(W, W * 0.8f, H) / 100.f), Colour * Rng.FRandRange(0.85f, 1.1f), false);
	}
}

void AWorldBuilder::ScatterTrees(const FVector& C, float Radius, int32 Count, const TArray<FBox2D>& Avoid)
{
	int32 Placed = 0;
	for (int32 Tries = 0; Tries < Count * 6 && Placed < Count; ++Tries)
	{
		const FVector2D P2 = FVector2D(C.X, C.Y) + FVector2D(Rng.FRandRange(-Radius, Radius), Rng.FRandRange(-Radius, Radius));
		bool bBlocked = false;
		for (const FBox2D& B : Avoid)
		{
			if (B.IsInside(P2)) { bBlocked = true; break; }
		}
		if (bBlocked) continue;
		const FVector P(P2.X, P2.Y, 0.f);
		if (Rng.FRand() < 0.6f) Tree(P, Rng.FRandRange(0.8f, 1.3f));
		else Cypress(P, Rng.FRandRange(0.7f, 1.2f));
		++Placed;
	}
}

// ---------------------------------------------------------------------------------------------
// Locations
// ---------------------------------------------------------------------------------------------

void AWorldBuilder::Build(EGLocation InLocation)
{
	Location = InLocation;
	BuildLighting();
	if (Location == EGLocation::Village)
	{
		BuildVillage();
	}
	else
	{
		BuildCity(Location == EGLocation::Rome);
	}
}

void AWorldBuilder::BuildVillage()
{
	Ground(60000.f, GladColours::Grass);
	Hills(70000.f, 14, FLinearColor(0.25f, 0.33f, 0.15f));

	// Villa rustica of the family, door facing the village (+X)
	Villa(FVector::ZeroVector, false);
	Interact(EInteractKind::Dominus, TEXT("Dominus"), TEXT("Speak with the Dominus"), FVector(-600, 0, 0), 0.f, FLinearColor(0.9f, 0.9f, 0.85f));
	Interact(EInteractKind::Bed, TEXT("Bed"), TEXT("Sleep until dawn"), FVector(-1450, 1050, 0), 0.f);
	Interact(EInteractKind::TaskPoint, TEXT("Kitchen"), TEXT("Kitchen"), FVector(1350, -950, 0));
	Interact(EInteractKind::TaskPoint, TEXT("Cellar"), TEXT("Cellar"), FVector(-1300, -950, 0));
	Interact(EInteractKind::TaskPoint, TEXT("Atrium"), TEXT("Atrium"), FVector(350, 700, 0));
	Person(FVector(450, 800, 0), GladColours::Cloth3, false, 0.f, 0.6f);
	Person(FVector(300, 880, 0), GladColours::Cloth1, false, 0.f, 0.55f);
	Person(FVector(800, -600, 0), GladColours::Tunic, true, 700.f);
	BedSpot = FVector(-1150, 1050, 100);
	PlayerSpawn = FTransform(FRotator(0, 0, 0), BedSpot);

	// Farm (+Y)
	Fields(FVector(0, 6500, 0), 5000.f, 3500.f);
	Interact(EInteractKind::TaskPoint, TEXT("Field"), TEXT("Wheat field"), FVector(0, 4900, 0));
	House(FVector(-3800, 6200, 0), 1000.f, 800.f, 500.f, FLinearColor(0.7f, 0.6f, 0.45f), GladColours::Tile, 0.f);
	Interact(EInteractKind::TaskPoint, TEXT("Granary"), TEXT("Granary"), FVector(-3100, 6200, 0));
	House(FVector(-4300, 2900, 0), 1200.f, 800.f, 380.f, GladColours::WoodLight, GladColours::Wood, 0.f);
	Interact(EInteractKind::TaskPoint, TEXT("Stable"), TEXT("Stable"), FVector(-3500, 2900, 0));
	// Well
	Cyl(FVector(2600, 3300, 0), 110.f, 90.f, FLinearColor(0.55f, 0.53f, 0.5f));
	Cyl(FVector(2600, 3300, 0), 80.f, 95.f, GladColours::Water);
	Box(FVector(2600, 3300, 250), FVector(20, 260, 20), GladColours::Wood);
	Cyl(FVector(2600, 3180, 0), 8.f, 260.f, GladColours::Wood);
	Cyl(FVector(2600, 3420, 0), 8.f, 260.f, GladColours::Wood);
	Interact(EInteractKind::TaskPoint, TEXT("Well"), TEXT("Well"), FVector(2600, 3050, 0));
	// Woodpile
	for (int32 i = 0; i < 12; ++i)
	{
		Add(GladAssets::Cylinder(), FTransform(FRotator(90, 0, 0), FVector(-2600 + (i % 4) * 5, 3300 + (i % 4) * 32, 20 + (i / 4) * 30), FVector(0.3f, 0.3f, 1.4f)), GladColours::Wood);
	}
	Box(FVector(-2350, 3150, 30), FVector(60, 60, 60), GladColours::WoodLight);
	Interact(EInteractKind::TaskPoint, TEXT("Woodpile"), TEXT("Woodpile"), FVector(-2450, 3000, 0));
	Person(FVector(0, 6500, 0), GladColours::Tunic, true, 2000.f);
	Person(FVector(1500, 7000, 0), GladColours::Tunic * 0.8f, true, 1500.f);

	// Road to the village (+X)
	Road(FVector(1800, 0, 0), FVector(17000, 0, 0), 500.f, GladColours::Road);
	Road(FVector(0, -1450, 0), FVector(0, -6200, 0), 400.f, GladColours::Dirt);
	Road(FVector(-1800, 0, 0), FVector(-5500, 0, 0), 400.f, GladColours::Dirt);
	for (float X = 2500.f; X < 8000.f; X += 700.f)
	{
		Cypress(FVector(X, -400, 0), 1.f);
		Cypress(FVector(X, 400, 0), 1.f);
	}

	// Village square
	Box(FVector(10000, 0, 3), FVector(4200, 4200, 6), FLinearColor(0.6f, 0.56f, 0.5f));
	Stall(FVector(9000, -1300, 0), 90.f, GladColours::Cloth1);
	Stall(FVector(10400, -1300, 0), 90.f, GladColours::Cloth2);
	Stall(FVector(9000, 1300, 0), -90.f, GladColours::Cloth3);
	Stall(FVector(10400, 1300, 0), -90.f, GladColours::Cloth2);
	Interact(EInteractKind::TaskPoint, TEXT("Market"), TEXT("Market stalls"), FVector(9700, -700, 0));
	// Taberna
	House(FVector(11600, 2900, 0), 1200.f, 900.f, 420.f, FLinearColor(0.75f, 0.6f, 0.45f), GladColours::Tile, -90.f);
	Interact(EInteractKind::Taberna, TEXT("Taberna"), TEXT("Taberna: food, wine and dice"), FVector(11400, 2050, 0), -90.f, FLinearColor(0.5f, 0.2f, 0.2f));
	Interact(EInteractKind::TaskPoint, TEXT("TabernaDoor"), TEXT("Taberna storeroom"), FVector(12350, 2000, 0));
	// School: a pergola where the magister teaches
	for (const FVector& P : { FVector(11400, -2300, 0), FVector(12600, -2300, 0), FVector(11400, -3300, 0), FVector(12600, -3300, 0) })
	{
		Column(P, 320.f, 18.f, GladColours::Plaster);
	}
	Box(FVector(12000, -2800, 340), FVector(1400, 1200, 20), GladColours::Wood);
	for (int32 i = 0; i < 3; ++i) Box(FVector(11700 + i * 250, -2850, 25), FVector(60, 600, 50), GladColours::WoodLight);
	Person(FVector(12450, -2850, 0), FLinearColor(0.9f, 0.9f, 0.85f), false);
	Interact(EInteractKind::TaskPoint, TEXT("School"), TEXT("Schoolmaster"), FVector(12000, -2050, 0));
	// Medicus and armourer
	House(FVector(8400, 2900, 0), 1000.f, 800.f, 400.f, GladColours::Plaster, GladColours::Tile, -90.f);
	Interact(EInteractKind::Medicus, TEXT("Medicus"), TEXT("Medicus: treat injuries"), FVector(8400, 2100, 0), -90.f, FLinearColor(0.85f, 0.85f, 0.8f));
	House(FVector(8400, -2900, 0), 1000.f, 800.f, 400.f, FLinearColor(0.5f, 0.45f, 0.4f), GladColours::Tile, 90.f);
	Interact(EInteractKind::Armourer, TEXT("Armourer"), TEXT("Armourer: weapons and armour"), FVector(8400, -2100, 0), 90.f, FLinearColor(0.35f, 0.3f, 0.28f));
	Cyl(FVector(8900, -2000, 0), 60.f, 80.f, FLinearColor(0.25f, 0.25f, 0.27f)); // anvil block
	// Village houses and temple
	House(FVector(7000, 3600, 0), 1100.f, 900.f, 380.f, FLinearColor(0.78f, 0.7f, 0.55f), GladColours::Tile, 0.f);
	House(FVector(7000, -3600, 0), 1100.f, 900.f, 380.f, FLinearColor(0.8f, 0.72f, 0.58f), GladColours::Tile, 0.f);
	House(FVector(13600, 3600, 0), 1000.f, 900.f, 360.f, FLinearColor(0.75f, 0.68f, 0.52f), GladColours::Tile, 180.f);
	House(FVector(13600, -3800, 0), 1000.f, 900.f, 360.f, FLinearColor(0.82f, 0.74f, 0.6f), GladColours::Tile, 180.f);
	Temple(FVector(15300, -2600, 0), 0.45f, 180.f, GladColours::Marble);
	for (int32 i = 0; i < 8; ++i)
	{
		Person(FVector(10000 + Rng.FRandRange(-1500, 1500), Rng.FRandRange(-1500, 1500), 0), i % 2 ? GladColours::Cloth2 : GladColours::Tunic, true, 1800.f);
	}
	// The road onwards to Capua
	Interact(EInteractKind::Travel, TEXT("Travel"), TEXT("The road to Capua"), FVector(16600, 700, 0), 0.f);

	// Ludus (-X)
	LudusCenter = FVector(-7200, 0, 0);
	LudusRadius = 1700.f;
	Ludus(LudusCenter);
	Interact(EInteractKind::Doctore, TEXT("Doctore"), TEXT("Spar with the Doctore"), LudusCenter + FVector(600, 700, 0), 180.f, FLinearColor(0.45f, 0.1f, 0.08f));
	Interact(EInteractKind::TrainingDummy, TEXT("Palus1"), TEXT("Palus: attack it to train"), LudusCenter + FVector(-600, -700, 0));
	Interact(EInteractKind::TrainingDummy, TEXT("Palus2"), TEXT("Palus: attack it to train"), LudusCenter + FVector(-600, 0, 0));
	Interact(EInteractKind::TrainingDummy, TEXT("Palus3"), TEXT("Palus: attack it to train"), LudusCenter + FVector(-600, 700, 0));
	Interact(EInteractKind::LiftingStone, TEXT("Stone"), TEXT("Lift the training stones"), LudusCenter + FVector(700, -800, 0));
	SparPlayerSpot = LudusCenter + FVector(300, 0, 100);
	SparFoeSpot = LudusCenter + FVector(-200, 0, 100);
	for (int32 i = 0; i < 3; ++i)
	{
		if (ATownsfolk* G = Person(LudusCenter + FVector(Rng.FRandRange(-800, 800), Rng.FRandRange(-800, 800), 0), GladColours::Cloth1 * 0.7f, true, 800.f))
		{
			G->BuildLook(EFighterStyle::Tiro, GladColours::Cloth1 * 0.7f, false);
		}
	}

	// Wooden amphitheatre (-Y)
	ArenaCenter = FVector(0, -9200, 0);
	ArenaRadius = 1800.f;
	Amphitheatre(ArenaCenter, ArenaRadius, 2, false, 1.25f);
	Interact(EInteractKind::ArenaGate, TEXT("Arena"), TEXT("Enter the arena"), FVector(0, -6150, 0), 90.f, GladColours::Cloth1);
	ArenaExit = FVector(0, -5700, 100);

	TArray<FBox2D> Avoid = {
		FBox2D(FVector2D(-2500, -2000), FVector2D(2500, 2000)),          // villa
		FBox2D(FVector2D(-3000, 4000), FVector2D(3000, 9000)),           // fields
		FBox2D(FVector2D(-5500, 2000), FVector2D(3500, 4000)),           // farmyard
		FBox2D(FVector2D(-10000, -2000), FVector2D(-5000, 2000)),        // ludus
		FBox2D(FVector2D(-3500, -12500), FVector2D(3500, -5500)),        // arena
		FBox2D(FVector2D(1500, -700), FVector2D(17500, 700)),            // road
		FBox2D(FVector2D(6000, -4500), FVector2D(17500, 4500)),          // village
		FBox2D(FVector2D(-700, -6500), FVector2D(700, -1400)),           // arena road
	};
	ScatterTrees(FVector(0, 0, 0), 22000.f, 160, Avoid);
}

void AWorldBuilder::BuildCity(bool bRome)
{
	const float Big = bRome ? 1.3f : 1.f;
	Ground(70000.f, bRome ? FLinearColor(0.5f, 0.47f, 0.4f) : FLinearColor(0.42f, 0.4f, 0.3f));
	Hills(80000.f, 16, FLinearColor(0.3f, 0.36f, 0.2f));
	// Paved streets grid
	for (float Y : { -4500.f, 0.f, 4500.f })
	{
		Road(FVector(-9000, Y, 0), FVector(16000, Y, 0), 700.f, GladColours::Road);
	}
	for (float X : { -2500.f, 4000.f, 13500.f })
	{
		Road(FVector(X, -6500, 0), FVector(X, 7000, 0), 700.f, GladColours::Road);
	}

	// The family's town house
	Villa(FVector::ZeroVector, true);
	Interact(EInteractKind::Dominus, TEXT("Dominus"), TEXT("Speak with the Dominus"), FVector(-600, 0, 0), 0.f, FLinearColor(0.95f, 0.95f, 0.92f));
	Interact(EInteractKind::Bed, TEXT("Bed"), TEXT("Sleep until dawn"), FVector(-1450, 1050, 0), 0.f);
	Interact(EInteractKind::TaskPoint, TEXT("Kitchen"), TEXT("Kitchen"), FVector(1350, -950, 0));
	Interact(EInteractKind::TaskPoint, TEXT("Atrium"), TEXT("Atrium"), FVector(350, 700, 0));
	Person(FVector(450, 800, 0), GladColours::Cloth3, false, 0.f, 0.6f);
	Person(FVector(300, 880, 0), GladColours::Cloth2, false, 0.f, 0.55f);
	Person(FVector(-200, 900, 0), FLinearColor(0.7f, 0.3f, 0.5f), false);
	BedSpot = FVector(-1150, 1050, 100);
	PlayerSpawn = FTransform(FRotator(0, 0, 0), BedSpot);

	// Insulae and houses along the streets
	for (int32 i = 0; i < (bRome ? 26 : 16); ++i)
	{
		const float X = Rng.FRandRange(-8000.f, 15500.f);
		const float Y = (Rng.FRand() < 0.5f ? -1.f : 1.f) * Rng.FRandRange(5400.f, 9000.f);
		const float H = bRome ? Rng.FRandRange(700.f, 1500.f) : Rng.FRandRange(400.f, 900.f);
		if (Y < 0.f && X > -4800.f && X < 2400.f) continue; // keep the street to the arena clear
		House(FVector(X, Y, 0), Rng.FRandRange(900.f, 1600.f), Rng.FRandRange(900.f, 1400.f), H,
			Rng.FRand() < 0.5f ? GladColours::Plaster : FLinearColor(0.75f, 0.5f, 0.35f), GladColours::Tile, Rng.FRand() < 0.5f ? 0.f : 180.f);
	}

	// Market street
	for (int32 i = 0; i < 4; ++i)
	{
		Stall(FVector(5200 + i * 700, -2700, 0), 90.f, i % 2 ? GladColours::Cloth1 : GladColours::Cloth3);
	}
	Interact(EInteractKind::TaskPoint, TEXT("Market"), TEXT("Market"), FVector(6200, -2000, 0));
	// Bakery with millstones
	House(FVector(2500, -2900, 0), 1000.f, 900.f, 420.f, GladColours::Plaster, GladColours::Tile, 90.f);
	Spike(FVector(3200, -2000, 0), 70.f, 160.f, FLinearColor(0.5f, 0.48f, 0.45f));
	Interact(EInteractKind::TaskPoint, TEXT("Bakery"), TEXT("Bakery"), FVector(2600, -1950, 0));
	// Public fountain
	Cyl(FVector(2600, 2200, 0), 220.f, 70.f, GladColours::Marble);
	Cyl(FVector(2600, 2200, 0), 190.f, 75.f, GladColours::Water);
	Column(FVector(2600, 2200, 0), 200.f, 20.f, GladColours::Marble);
	Interact(EInteractKind::TaskPoint, TEXT("Well"), TEXT("Fountain"), FVector(2600, 1850, 0));
	// Taberna, medicus, armourer
	House(FVector(5400, 2900, 0), 1100.f, 900.f, 420.f, FLinearColor(0.75f, 0.55f, 0.4f), GladColours::Tile, -90.f);
	Interact(EInteractKind::Taberna, TEXT("Taberna"), TEXT("Taberna: food, wine and dice"), FVector(5400, 2050, 0), -90.f, FLinearColor(0.5f, 0.2f, 0.2f));
	Interact(EInteractKind::TaskPoint, TEXT("TabernaDoor"), TEXT("Taberna storeroom"), FVector(6100, 1950, 0));
	House(FVector(7600, -5500, 0), 1000.f, 800.f, 420.f, GladColours::Plaster, GladColours::Tile, 90.f);
	Interact(EInteractKind::Medicus, TEXT("Medicus"), TEXT("Medicus: treat injuries"), FVector(7600, -4800, 0), 90.f, FLinearColor(0.85f, 0.85f, 0.8f));
	House(FVector(9200, -5500, 0), 1000.f, 800.f, 420.f, FLinearColor(0.5f, 0.45f, 0.4f), GladColours::Tile, 90.f);
	Interact(EInteractKind::Armourer, TEXT("Armourer"), TEXT("Armourer: weapons and armour"), FVector(9200, -4800, 0), 90.f, FLinearColor(0.35f, 0.3f, 0.28f));
	// School (grammaticus)
	for (const FVector& P : { FVector(6000, 1200, 0), FVector(7000, 1200, 0), FVector(6000, 600, 0), FVector(7000, 600, 0) })
	{
		Column(P, 320.f, 18.f, GladColours::Marble);
	}
	Box(FVector(6500, 900, 340), FVector(1200, 800, 20), GladColours::Tile);
	Interact(EInteractKind::TaskPoint, TEXT("School"), TEXT("Grammaticus"), FVector(6500, 500, 0));

	// Forum with temple and basilica
	const FVector Forum(10000, 0, 0);
	Box(Forum + FVector(0, 0, 4), FVector(6500 * Big, 3600, 8), GladColours::Marble * 0.9f);
	Temple(Forum + FVector(3600 * Big, 0, 0), bRome ? 0.9f : 0.6f, 180.f, GladColours::Marble);
	Interact(EInteractKind::TaskPoint, TEXT("Temple"), TEXT("Temple steps"), Forum + FVector(3600 * Big - (bRome ? 1800.f : 1250.f), 0, 0));
	House(Forum + FVector(0, 2500, 0), 5000.f * Big, 1200.f, bRome ? 1100.f : 800.f, GladColours::Marble * 0.95f, GladColours::Tile, 0.f);
	for (float X = -2400.f * Big; X <= 2400.f * Big; X += 500.f)
	{
		Column(Forum + FVector(X, 1750, 0), bRome ? 900.f : 650.f, 35.f, GladColours::Marble);
	}
	Box(Forum + FVector(-1500, -600, 100), FVector(600, 1200, 200), GladColours::Marble); // rostra
	Interact(EInteractKind::TaskPoint, TEXT("Forum"), TEXT("Forum"), Forum + FVector(-1000, -600, 0));
	for (int32 i = 0; i < (bRome ? 16 : 10); ++i)
	{
		Person(Forum + FVector(Rng.FRandRange(-2500, 2500), Rng.FRandRange(-1200, 1200), 0), i % 3 ? FLinearColor(0.92f, 0.9f, 0.85f) : GladColours::Cloth3, true, 2500.f);
	}
	for (int32 i = 0; i < 8; ++i)
	{
		Person(FVector(Rng.FRandRange(2000, 9000), Rng.FRandRange(-3500, 3500), 0), i % 2 ? GladColours::Tunic : GladColours::Cloth2, true, 2500.f);
	}

	// Thermae: a large hall with domes
	const FVector Baths(0, 6500, 0);
	House(Baths, 3200.f, 1800.f, bRome ? 900.f : 700.f, FLinearColor(0.7f, 0.5f, 0.38f), GladColours::Tile, 0.f);
	Ball(Baths + FVector(-700, 0, bRome ? 900.f : 700.f), FVector(1100, 1100, 800), GladColours::Travertine);
	Ball(Baths + FVector(800, 0, bRome ? 900.f : 700.f), FVector(800, 800, 600), GladColours::Travertine);
	Interact(EInteractKind::TaskPoint, TEXT("Baths"), TEXT("Thermae"), Baths + FVector(1800, -600, 0));

	// Ludus
	LudusCenter = FVector(-6000, 0, 0);
	LudusRadius = 1700.f;
	Ludus(LudusCenter);
	Interact(EInteractKind::Doctore, TEXT("Doctore"), TEXT("Spar with the Doctore"), LudusCenter + FVector(600, 700, 0), 180.f, FLinearColor(0.45f, 0.1f, 0.08f));
	Interact(EInteractKind::TrainingDummy, TEXT("Palus1"), TEXT("Palus: attack it to train"), LudusCenter + FVector(-600, -700, 0));
	Interact(EInteractKind::TrainingDummy, TEXT("Palus2"), TEXT("Palus: attack it to train"), LudusCenter + FVector(-600, 0, 0));
	Interact(EInteractKind::TrainingDummy, TEXT("Palus3"), TEXT("Palus: attack it to train"), LudusCenter + FVector(-600, 700, 0));
	Interact(EInteractKind::LiftingStone, TEXT("Stone"), TEXT("Lift the training stones"), LudusCenter + FVector(700, -800, 0));
	SparPlayerSpot = LudusCenter + FVector(300, 0, 100);
	SparFoeSpot = LudusCenter + FVector(-200, 0, 100);
	for (int32 i = 0; i < 5; ++i)
	{
		if (ATownsfolk* G = Person(LudusCenter + FVector(Rng.FRandRange(-800, 800), Rng.FRandRange(-800, 800), 0), GladColours::Cloth1 * 0.7f, true, 800.f))
		{
			G->BuildLook(i % 2 ? EFighterStyle::Thraex : EFighterStyle::Murmillo, GladColours::Cloth1 * 0.7f, false);
		}
	}

	// The amphitheatre: Capua's great arena, or the Flavian Amphitheatre in Rome
	if (bRome)
	{
		ArenaCenter = FVector(0, -14500, 0);
		ArenaRadius = 2300.f;
		Amphitheatre(ArenaCenter, ArenaRadius, 5, true, 1.55f);
		const float Outer = ArenaRadius + 120.f + 420.f * 5 + 200.f;
		Interact(EInteractKind::ArenaGate, TEXT("Arena"), TEXT("Enter the Colosseum"), ArenaCenter + FVector(0, Outer + 300.f, 0), 90.f, FLinearColor(0.6f, 0.05f, 0.1f));
		ArenaExit = ArenaCenter + FVector(0, Outer + 750.f, 100);
		Road(FVector(-2500, -6500, 0), ArenaCenter + FVector(0, Outer + 200.f, 0), 900.f, GladColours::Road);
		Aqueduct(FVector(-25000, 10500, 0), FVector(25000, 10500, 0), 2200.f);
		Temple(FVector(-3000, -9500, 0), 0.7f, 0.f, GladColours::Marble);
		// Colossus statue
		Cyl(ArenaCenter + FVector(-9500, 0, 0), 400.f, 600.f, GladColours::Travertine);
		Cyl(ArenaCenter + FVector(-9500, 0, 600), 160.f, 2600.f, GladColours::Bronze);
		Ball(ArenaCenter + FVector(-9500, 0, 3400), FVector(500, 500, 600), GladColours::Bronze);
	}
	else
	{
		ArenaCenter = FVector(0, -12000, 0);
		ArenaRadius = 2000.f;
		Amphitheatre(ArenaCenter, ArenaRadius, 3, true, 1.35f);
		const float Outer = ArenaRadius + 120.f + 420.f * 3 + 200.f;
		Interact(EInteractKind::ArenaGate, TEXT("Arena"), TEXT("Enter the amphitheatre of Capua"), ArenaCenter + FVector(0, Outer + 300.f, 0), 90.f, GladColours::Cloth1);
		ArenaExit = ArenaCenter + FVector(0, Outer + 750.f, 100);
		Road(FVector(-2500, -6500, 0), ArenaCenter + FVector(0, Outer + 200.f, 0), 700.f, GladColours::Road);
		Interact(EInteractKind::Travel, TEXT("Travel"), TEXT("The Via Appia to Rome"), FVector(15000, 5200, 0), 0.f);
		Aqueduct(FVector(-25000, 11000, 0), FVector(20000, 11000, 0), 1400.f);
	}

	TArray<FBox2D> Avoid = {
		FBox2D(FVector2D(-10000, -7000), FVector2D(17000, 11500)),
		FBox2D(FVector2D(-9000, -22000), FVector2D(9000, -6000)),
	};
	ScatterTrees(FVector::ZeroVector, 26000.f, 120, Avoid);
}

void AWorldBuilder::BuildLighting()
{
	UWorld* W = GetWorld();
	FActorSpawnParameters P;

	Sun = W->SpawnActor<ADirectionalLight>(ADirectionalLight::StaticClass(), FVector(0, 0, 5000), FRotator(-40, 30, 0), P);
	Sun->GetRootComponent()->SetMobility(EComponentMobility::Movable);
	if (UDirectionalLightComponent* L = Cast<UDirectionalLightComponent>(Sun->GetLightComponent()))
	{
		L->SetIntensity(9.f);
		L->SetLightColor(FLinearColor(1.f, 0.95f, 0.86f));
		L->SetAtmosphereSunLight(true);
		L->SetDynamicShadowDistanceMovableLight(20000.f);
		L->SetDynamicShadowCascades(4);
	}

	W->SpawnActor<ASkyAtmosphere>(ASkyAtmosphere::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, P);

	Sky = W->SpawnActor<ASkyLight>(ASkyLight::StaticClass(), FVector(0, 0, 3000), FRotator::ZeroRotator, P);
	Sky->GetRootComponent()->SetMobility(EComponentMobility::Movable);
	if (USkyLightComponent* S = Sky->GetLightComponent())
	{
		S->SetRealTimeCapture(true);
		S->SetIntensity(1.2f);
		S->RecaptureSky();
	}

	if (AExponentialHeightFog* Fog = W->SpawnActor<AExponentialHeightFog>(AExponentialHeightFog::StaticClass(), FVector(0, 0, -500), FRotator::ZeroRotator, P))
	{
		UExponentialHeightFogComponent* F = Fog->GetComponent();
		F->SetFogDensity(0.012f);
		F->SetFogHeightFalloff(0.15f);
		F->SetFogInscatteringColor(FLinearColor(0.55f, 0.6f, 0.7f));
	}

	if (APostProcessVolume* PPV = W->SpawnActor<APostProcessVolume>(APostProcessVolume::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, P))
	{
		PPV->bUnbound = true;
		PPV->Settings.bOverride_AutoExposureBias = true;
		PPV->Settings.AutoExposureBias = 0.6f;
		PPV->Settings.bOverride_MotionBlurAmount = true;
		PPV->Settings.MotionBlurAmount = 0.f;
		PPV->Settings.bOverride_BloomIntensity = true;
		PPV->Settings.BloomIntensity = 0.4f;
		PPV->Settings.bOverride_VignetteIntensity = true;
		PPV->Settings.VignetteIntensity = 0.35f;
		PPV->Settings.bOverride_ColorSaturation = true;
		PPV->Settings.ColorSaturation = FVector4(1.05f, 1.02f, 0.95f, 1.f);
	}
}

void AWorldBuilder::SetTimeOfDay(float Hour)
{
	if (!Sun) return;
	// Sun rises at 6, peaks at 13, sets at 20.
	const float T = (Hour - 6.f) / 14.f;
	const float Elevation = FMath::Sin(FMath::Clamp(T, -0.15f, 1.15f) * PI) * 62.f;
	const float Azimuth = FMath::Lerp(-80.f, 260.f, FMath::Clamp(T, 0.f, 1.f));
	Sun->SetActorRotation(FRotator(-Elevation, Azimuth, 0.f));
	if (ULightComponent* L = Sun->GetLightComponent())
	{
		const float Warm = 1.f - FMath::Clamp(Elevation / 30.f, 0.f, 1.f);
		L->SetLightColor(FLinearColor::LerpUsingHSV(FLinearColor(1.f, 0.96f, 0.9f), FLinearColor(1.f, 0.6f, 0.35f), Warm));
		L->SetIntensity(Elevation > -2.f ? 9.f : 0.f);
	}
	if (Sky && Sky->GetLightComponent())
	{
		Sky->GetLightComponent()->SetIntensity(Elevation > 0.f ? 1.2f : 3.f);
	}
}

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GladiatorTypes.h"
#include "WorldBuilder.generated.h"

class UInstancedStaticMeshComponent;
class UStaticMesh;
class AInteractable;
class ADirectionalLight;
class ASkyLight;
class ATownsfolk;

/**
 * Builds each location procedurally: terrain, buildings, the farm, the ludus, the arena,
 * the people and the lighting. Every piece is an instance of a basic shape, batched by
 * mesh and colour, so a whole town costs a handful of draw calls; that matters on mobile.
 *
 * This is the "greybox" stage. The layout and the gameplay points it hands to the game mode
 * stay the same when the boxes are swapped for modelled Roman buildings.
 */
UCLASS()
class AWorldBuilder : public AActor
{
	GENERATED_BODY()
public:
	AWorldBuilder();

	void Build(EGLocation InLocation);
	void SetTimeOfDay(float Hour);

	/** Spawns spectators on the arena terraces (only during bouts, to keep the town light). */
	void SetCrowdVisible(bool bVisible);

	// Gameplay anchors for the game mode
	FTransform PlayerSpawn;
	FVector BedSpot;
	FVector ArenaCenter;
	float ArenaRadius = 2000.f;
	FVector ArenaExit;
	FVector LudusCenter;
	float LudusRadius = 1600.f;
	FVector SparPlayerSpot;
	FVector SparFoeSpot;

	EGLocation Location = EGLocation::Village;

protected:
	// Primitive placement helpers. Sizes are in centimetres.
	void Box(const FVector& Center, const FVector& Size, const FLinearColor& Colour, float Yaw = 0.f, float Pitch = 0.f, float Roll = 0.f);
	void Cyl(const FVector& Base, float Radius, float Height, const FLinearColor& Colour);
	void Ball(const FVector& Center, const FVector& Size, const FLinearColor& Colour);
	void Spike(const FVector& Base, float Radius, float Height, const FLinearColor& Colour);
	void Add(UStaticMesh* Mesh, const FTransform& T, const FLinearColor& Colour, bool bCollide = true);
	UInstancedStaticMeshComponent* Batch(UStaticMesh* Mesh, const FLinearColor& Colour, bool bCollide);

	AInteractable* Interact(EInteractKind Kind, FName Id, const FString& Label, const FVector& Loc, float Yaw = 0.f, const FLinearColor& Colour = FLinearColor::White);
	ATownsfolk* Person(const FVector& Loc, const FLinearColor& Colour, bool bWander, float WanderRadius = 1500.f, float Scale = 1.f);

	// Building blocks
	void Ground(float HalfSize, const FLinearColor& Colour);
	void Road(const FVector& From, const FVector& To, float Width, const FLinearColor& Colour);
	void Walls(const FVector& Center, float SizeX, float SizeY, float Height, float Thick, const FLinearColor& Colour, float DoorX = 0.f, float DoorWidth = 0.f);
	void PitchedRoof(const FVector& Center, float SizeX, float SizeY, float BaseZ, const FLinearColor& Colour);
	void House(const FVector& Center, float SizeX, float SizeY, float Height, const FLinearColor& Wall, const FLinearColor& Roof, float Yaw = 0.f);
	void Column(const FVector& Base, float Height, float Radius, const FLinearColor& Colour);
	void Stall(const FVector& Center, float Yaw, const FLinearColor& Awning);
	void Temple(const FVector& Center, float Scale, float Yaw, const FLinearColor& Stone);
	void Tree(const FVector& Base, float Scale);
	void Cypress(const FVector& Base, float Scale);
	void Amphorae(const FVector& Center, int32 Count);
	void Villa(const FVector& Center, bool bTownDomus);
	void Ludus(const FVector& Center);
	void Amphitheatre(const FVector& Center, float Radius, int32 Tiers, bool bStone, float Ellipse);
	void Fields(const FVector& Center, float SizeX, float SizeY);
	void Aqueduct(const FVector& From, const FVector& To, float Height);
	void Hills(float Distance, int32 Count, const FLinearColor& Colour);
	void ScatterTrees(const FVector& Center, float Radius, int32 Count, const TArray<FBox2D>& Avoid);

	void BuildVillage();
	void BuildCity(bool bRome);
	void BuildLighting();

	UPROPERTY() TMap<FString, TObjectPtr<UInstancedStaticMeshComponent>> Batches;
	UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> CrowdBatches;
	UPROPERTY() TObjectPtr<ADirectionalLight> Sun;
	UPROPERTY() TObjectPtr<ASkyLight> Sky;

	FVector CrowdCenter;
	float CrowdRadius = 0.f;
	int32 CrowdTiers = 0;
	float CrowdEllipse = 1.f;
	bool bCrowdBuilt = false;
	FRandomStream Rng;
};

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GladiatorTypes.h"
#include "Interactable.generated.h"

class UStaticMeshComponent;
class ATownsfolk;
class AGladiatorCharacter;

/** Anything the player can walk up to and use: people, beds, training posts, chore locations, the arena gate. */
UCLASS()
class AInteractable : public AActor
{
	GENERATED_BODY()
public:
	AInteractable();

	/** Called by the world builder straight after spawning. */
	void Setup(EInteractKind InKind, FName InId, const FString& InLabel, const FLinearColor& Colour = FLinearColor::White);

	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	/** The training post was hit. */
	void OnStruck(AGladiatorCharacter* By, bool bHeavy);

	/** Shows the floating objective marker. */
	void SetMarked(bool bMarked);

	UPROPERTY(VisibleAnywhere) EInteractKind Kind = EInteractKind::None;
	UPROPERTY(VisibleAnywhere) FName Id;
	UPROPERTY(VisibleAnywhere) FString Label;
	UPROPERTY(VisibleAnywhere) float Radius = 260.f;

	/** The person standing here, for people-type interactables. */
	UPROPERTY() TObjectPtr<ATownsfolk> Person;

protected:
	UStaticMeshComponent* AddPiece(UStaticMesh* Mesh, const FVector& Loc, const FRotator& Rot, const FVector& Scale, const FLinearColor& Colour);

	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Wobble;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Marker;

	float WobbleTime = 0.f;
	float WobbleSign = 1.f;
	float MarkerSpin = 0.f;
};

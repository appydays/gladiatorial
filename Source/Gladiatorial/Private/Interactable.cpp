#include "Interactable.h"
#include "GladAssets.h"
#include "Townsfolk.h"
#include "GladiatorCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"

AInteractable::AInteractable()
{
	PrimaryActorTick.bCanEverTick = true;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
	Wobble = CreateDefaultSubobject<USceneComponent>(TEXT("Wobble"));
	Wobble->SetupAttachment(Root);
}

UStaticMeshComponent* AInteractable::AddPiece(UStaticMesh* Mesh, const FVector& Loc, const FRotator& Rot, const FVector& Scale, const FLinearColor& Colour)
{
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
	C->SetupAttachment(Kind == EInteractKind::TrainingDummy ? Wobble.Get() : Root.Get());
	C->SetStaticMesh(Mesh);
	C->SetRelativeLocation(Loc);
	C->SetRelativeRotation(Rot);
	C->SetRelativeScale3D(Scale);
	C->SetMaterial(0, GladAssets::MakeTint(C, Colour));
	C->SetCollisionProfileName(TEXT("BlockAll"));
	C->RegisterComponent();
	AddInstanceComponent(C);
	return C;
}

void AInteractable::Setup(EInteractKind InKind, FName InId, const FString& InLabel, const FLinearColor& Colour)
{
	Kind = InKind;
	Id = InId;
	Label = InLabel;

	UStaticMesh* Cube = GladAssets::Cube();
	UStaticMesh* Cyl = GladAssets::Cylinder();
	UStaticMesh* Sph = GladAssets::Sphere();

	auto SpawnPerson = [this, Colour](EFighterStyle Style, bool bFemale)
	{
		FActorSpawnParameters P;
		P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Person = GetWorld()->SpawnActor<ATownsfolk>(ATownsfolk::StaticClass(), GetActorLocation() + FVector(0, 0, 92), GetActorRotation(), P);
		if (Person)
		{
			Person->bWander = false;
			Person->BuildLook(Style, Colour, bFemale);
			if (Style != EFighterStyle::Slave)
			{
				Person->SetArmed(true);
			}
		}
	};

	switch (Kind)
	{
	case EInteractKind::Dominus:
		SpawnPerson(EFighterStyle::Slave, false);
		Radius = 240.f;
		break;
	case EInteractKind::Medicus:
	case EInteractKind::Taberna:
	case EInteractKind::Armourer:
		SpawnPerson(EFighterStyle::Slave, Kind == EInteractKind::Taberna);
		// A counter in front of the trader.
		AddPiece(Cube, FVector(90, 0, 50), FRotator::ZeroRotator, FVector(0.5f, 1.8f, 1.0f), GladColours::Wood);
		Radius = 280.f;
		break;
	case EInteractKind::Doctore:
		SpawnPerson(EFighterStyle::Murmillo, false);
		Radius = 260.f;
		break;
	case EInteractKind::Bed:
		AddPiece(Cube, FVector(0, 0, 22), FRotator::ZeroRotator, FVector(1.9f, 0.9f, 0.44f), GladColours::Wood);
		AddPiece(Cube, FVector(0, 0, 48), FRotator::ZeroRotator, FVector(1.8f, 0.8f, 0.1f), FLinearColor(0.75f, 0.68f, 0.45f));
		Radius = 220.f;
		break;
	case EInteractKind::TrainingDummy:
		AddPiece(Cyl, FVector(0, 0, 95), FRotator::ZeroRotator, FVector(0.32f, 0.32f, 1.9f), GladColours::Wood);
		AddPiece(Cube, FVector(0, 0, 140), FRotator::ZeroRotator, FVector(0.12f, 0.9f, 0.12f), GladColours::WoodLight);
		AddPiece(Sph, FVector(0, 0, 195), FRotator::ZeroRotator, FVector(0.36f), GladColours::WoodLight);
		Radius = 280.f;
		break;
	case EInteractKind::LiftingStone:
		AddPiece(Sph, FVector(0, 0, 30), FRotator::ZeroRotator, FVector(0.65f, 0.65f, 0.55f), FLinearColor(0.5f, 0.48f, 0.45f));
		AddPiece(Sph, FVector(90, 40, 22), FRotator::ZeroRotator, FVector(0.45f, 0.45f, 0.4f), FLinearColor(0.45f, 0.43f, 0.4f));
		Radius = 200.f;
		break;
	case EInteractKind::ArenaGate:
		AddPiece(Cube, FVector(0, -230, 250), FRotator::ZeroRotator, FVector(0.8f, 0.8f, 5.f), GladColours::Travertine);
		AddPiece(Cube, FVector(0, 230, 250), FRotator::ZeroRotator, FVector(0.8f, 0.8f, 5.f), GladColours::Travertine);
		AddPiece(Cube, FVector(0, 0, 530), FRotator::ZeroRotator, FVector(1.f, 5.4f, 0.6f), GladColours::Travertine);
		AddPiece(Cube, FVector(-20, 0, 600), FRotator::ZeroRotator, FVector(0.2f, 3.5f, 0.8f), Colour);
		Radius = 320.f;
		break;
	case EInteractKind::Travel:
		// A mule cart waiting on the road.
		AddPiece(Cube, FVector(0, 0, 90), FRotator::ZeroRotator, FVector(2.4f, 1.4f, 0.6f), GladColours::WoodLight);
		AddPiece(Cyl, FVector(0, -80, 55), FRotator(0, 0, 90), FVector(1.1f, 1.1f, 0.12f), GladColours::Wood);
		AddPiece(Cyl, FVector(0, 80, 55), FRotator(0, 0, 90), FVector(1.1f, 1.1f, 0.12f), GladColours::Wood);
		AddPiece(Cube, FVector(200, 0, 110), FRotator::ZeroRotator, FVector(1.4f, 0.5f, 0.7f), FLinearColor(0.35f, 0.3f, 0.27f));
		AddPiece(Cube, FVector(285, 0, 160), FRotator(20, 0, 0), FVector(0.5f, 0.3f, 0.35f), FLinearColor(0.35f, 0.3f, 0.27f));
		Radius = 330.f;
		break;
	case EInteractKind::TaskPoint:
	default:
		Radius = 260.f;
		break;
	}

	Marker = NewObject<UStaticMeshComponent>(this);
	Marker->SetupAttachment(Root);
	Marker->SetStaticMesh(GladAssets::Cone());
	Marker->SetRelativeLocation(FVector(0, 0, 290));
	Marker->SetRelativeRotation(FRotator(180, 0, 0));
	Marker->SetRelativeScale3D(FVector(0.35f, 0.35f, 0.5f));
	Marker->SetMaterial(0, GladAssets::MakeTint(Marker, FLinearColor(1.f, 0.75f, 0.1f)));
	Marker->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Marker->SetCastShadow(false);
	Marker->SetVisibility(false);
	Marker->RegisterComponent();
	AddInstanceComponent(Marker);
}

void AInteractable::SetMarked(bool bMarked)
{
	if (Marker) Marker->SetVisibility(bMarked);
}

void AInteractable::OnStruck(AGladiatorCharacter* By, bool bHeavy)
{
	WobbleTime = bHeavy ? 1.2f : 0.7f;
	WobbleSign = FMath::RandBool() ? 1.f : -1.f;
}

void AInteractable::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (WobbleTime > 0.f)
	{
		WobbleTime = FMath::Max(0.f, WobbleTime - DeltaSeconds);
		const float A = WobbleTime * 10.f * FMath::Sin(WobbleTime * 25.f) * WobbleSign;
		Wobble->SetRelativeRotation(FRotator(A, 0.f, A * 0.5f));
	}

	if (Marker && Marker->IsVisible())
	{
		MarkerSpin += DeltaSeconds;
		Marker->SetRelativeLocation(FVector(0, 0, 290.f + FMath::Sin(MarkerSpin * 3.f) * 15.f));
		Marker->SetRelativeRotation(FRotator(180.f, MarkerSpin * 90.f, 0.f));
	}
}

void AInteractable::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Person)
	{
		Person->Destroy();
	}
	Super::EndPlay(Reason);
}

#pragma once

#include "CoreMinimal.h"

class UStaticMesh;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UFont;

/**
 * Placeholder art: every mesh in the game is currently one of the engine's basic shapes,
 * tinted through the basic shape material's "Color" parameter. Swapping in real models
 * later only touches this file and the builders that call it.
 */
namespace GladAssets
{
	UStaticMesh* Cube();
	UStaticMesh* Sphere();
	UStaticMesh* Cylinder();
	UStaticMesh* Cone();
	UMaterialInterface* BaseMaterial();
	UMaterialInstanceDynamic* MakeTint(UObject* Outer, const FLinearColor& Colour);
	UFont* Font(bool bLarge);
}

/** Palette for the Roman world. */
namespace GladColours
{
	const FLinearColor Skin(0.62f, 0.42f, 0.30f);
	const FLinearColor SkinDark(0.42f, 0.27f, 0.18f);
	const FLinearColor Tunic(0.55f, 0.5f, 0.4f);
	const FLinearColor Plaster(0.82f, 0.76f, 0.64f);
	const FLinearColor PlasterRed(0.55f, 0.18f, 0.12f);
	const FLinearColor Marble(0.9f, 0.88f, 0.84f);
	const FLinearColor Travertine(0.78f, 0.72f, 0.6f);
	const FLinearColor Tile(0.55f, 0.24f, 0.13f);
	const FLinearColor Wood(0.35f, 0.22f, 0.12f);
	const FLinearColor WoodLight(0.55f, 0.4f, 0.25f);
	const FLinearColor Sand(0.8f, 0.7f, 0.5f);
	const FLinearColor Grass(0.28f, 0.38f, 0.14f);
	const FLinearColor Dirt(0.45f, 0.36f, 0.24f);
	const FLinearColor Road(0.5f, 0.48f, 0.44f);
	const FLinearColor Wheat(0.85f, 0.7f, 0.3f);
	const FLinearColor Leaf(0.16f, 0.3f, 0.1f);
	const FLinearColor Olive(0.35f, 0.42f, 0.25f);
	const FLinearColor Bronze(0.7f, 0.5f, 0.2f);
	const FLinearColor Iron(0.55f, 0.56f, 0.58f);
	const FLinearColor Water(0.15f, 0.35f, 0.45f);
	const FLinearColor Cloth1(0.6f, 0.15f, 0.12f);
	const FLinearColor Cloth2(0.85f, 0.75f, 0.45f);
	const FLinearColor Cloth3(0.2f, 0.3f, 0.5f);
}

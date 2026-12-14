#include "GladAssets.h"
#include "Engine/StaticMesh.h"
#include "Engine/Font.h"
#include "Engine/Engine.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/StrongObjectPtr.h"

namespace
{
	template <typename T>
	T* LoadCached(TStrongObjectPtr<T>& Cache, const TCHAR* Path)
	{
		if (!Cache.IsValid())
		{
			Cache.Reset(LoadObject<T>(nullptr, Path));
		}
		return Cache.Get();
	}
}

namespace GladAssets
{
	UStaticMesh* Cube()     { static TStrongObjectPtr<UStaticMesh> P; return LoadCached(P, TEXT("/Engine/BasicShapes/Cube.Cube")); }
	UStaticMesh* Sphere()   { static TStrongObjectPtr<UStaticMesh> P; return LoadCached(P, TEXT("/Engine/BasicShapes/Sphere.Sphere")); }
	UStaticMesh* Cylinder() { static TStrongObjectPtr<UStaticMesh> P; return LoadCached(P, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")); }
	UStaticMesh* Cone()     { static TStrongObjectPtr<UStaticMesh> P; return LoadCached(P, TEXT("/Engine/BasicShapes/Cone.Cone")); }

	UMaterialInterface* BaseMaterial()
	{
		static TStrongObjectPtr<UMaterialInterface> P;
		return LoadCached(P, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	}

	UMaterialInstanceDynamic* MakeTint(UObject* Outer, const FLinearColor& Colour)
	{
		UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(BaseMaterial(), Outer);
		Mid->SetVectorParameterValue(TEXT("Color"), Colour);
		return Mid;
	}

	UFont* Font(bool bLarge)
	{
		return bLarge ? GEngine->GetLargeFont() : GEngine->GetMediumFont();
	}
}

#pragma once
#include "CoreMinimal.h"
#include "Components/PrimitiveComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/MeshComponent.h"
#include "GameFramework/Actor.h"

// Placeholder palette: tints the engine's BasicShapeMaterial (its "Color" parameter) per object.
// ponytail: replace with real M_ material assets (roughness, normal map) when the Blender models arrive.
namespace LunarVisual
{
	inline const FLinearColor Regolith(0.30f, 0.29f, 0.28f);  // moon surface
	inline const FLinearColor Wall(0.07f, 0.08f, 0.11f);       // base walls
	inline const FLinearColor Pad(0.05f, 0.05f, 0.06f);        // zone pad
	inline const FLinearColor Dust(0.90f, 0.80f, 0.55f);       // dust piles
	inline const FLinearColor Depot(1.00f, 0.38f, 0.04f);      // depot (orange)
	inline const FLinearColor Drone(0.10f, 0.55f, 0.90f);      // drone (blue)
	inline const FLinearColor Cargo(0.90f, 0.80f, 0.55f);      // carried dust
	inline const FLinearColor Enemy(0.85f, 0.10f, 0.15f);      // night enemy (red)
	inline const FLinearColor Turret(0.35f, 0.38f, 0.45f);     // defense turret (steel)

	/** Jednobarevný materiál projektu (Color, Glow = svícení); bez něj záložně BasicShapeMaterial. */
	inline UMaterialInterface* Solid()
	{
		static TWeakObjectPtr<UMaterialInterface> M;
		if (!M.IsValid()) { M = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_LunarSolid.M_LunarSolid")); }
		return M.Get();
	}

	inline void Tint(UPrimitiveComponent* C, const FLinearColor& Color, float Glow = 0.f)
	{
		if (!C) { return; }
		UMaterialInstanceDynamic* M = nullptr;
		if (UMaterialInterface* S = Solid()) { M = UMaterialInstanceDynamic::Create(S, C); C->SetMaterial(0, M); }
		else { M = C->CreateAndSetMaterialInstanceDynamic(0); }
		if (M) { M->SetVectorParameterValue(TEXT("Color"), Color); M->SetScalarParameterValue(TEXT("Glow"), Glow); }
	}

	/** Rudý záblesk po zásahu: aditivní překryvný materiál M_HitFlash (Tools/import_hitflash.py) přes všechny meshe. */
	inline void HitFlash(UMeshComponent* C, bool bOn)
	{
		static TWeakObjectPtr<UMaterialInterface> M;
		if (!M.IsValid()) { M = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_HitFlash.M_HitFlash")); }
		if (C && M.IsValid()) { C->SetOverlayMaterial(bOn ? M.Get() : nullptr); }
	}
	inline void HitFlash(AActor* A, bool bOn)
	{
		if (!A) { return; }
		TInlineComponentArray<UMeshComponent*> Ms(A);
		for (UMeshComponent* C : Ms) { HitFlash(C, bOn); }
	}
}
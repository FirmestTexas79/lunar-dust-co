// Lunar Dust Co. - tiny visual effects built from engine shapes.
#pragma once
#include "CoreMinimal.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Components/StaticMeshComponent.h"
#include "Lunar/LunarVisual.h"

namespace LunarFx
{
	/** A thin glowing bar from From to To that disappears after a moment (shots). ponytail: a stretched cube, no Niagara. */
	inline void Tracer(UWorld* W, const FVector& From, const FVector& To, const FLinearColor& Color = FLinearColor(6.f, 4.f, 1.f))
	{
		UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		const FVector Dir = To - From;
		const float Len = Dir.Size();
		if (!W || !Cube || Len < 1.f) { return; }
		if (AStaticMeshActor* A = W->SpawnActor<AStaticMeshActor>((From + To) * 0.5, Dir.Rotation()))
		{
			UStaticMeshComponent* C = A->GetStaticMeshComponent();
			C->SetMobility(EComponentMobility::Movable);
			C->SetStaticMesh(Cube);
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			C->SetCastShadow(false);
			A->SetActorScale3D(FVector(Len / 100.f, 0.02f, 0.02f));
			LunarVisual::Tint(C, Color);
			A->SetLifeSpan(0.08f);
		}
	}
}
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
	/** A puff of small physics cubes that fly out of Pos and vanish after ~1.2 s (enemy death, explosions). ponytail: engine cubes + physics, no Niagara. */
	inline void Burst(UWorld* W, const FVector& Pos, const FLinearColor& Color, int32 Count = 8)
	{
		UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		if (!W || !Cube) { return; }
		for (int32 i = 0; i < Count; ++i)
		{
			AStaticMeshActor* A = W->SpawnActor<AStaticMeshActor>(Pos, FRotator(FMath::FRand() * 360.f, FMath::FRand() * 360.f, 0.f));
			if (!A) { continue; }
			UStaticMeshComponent* C = A->GetStaticMeshComponent();
			C->SetMobility(EComponentMobility::Movable);
			C->SetStaticMesh(Cube);
			A->SetActorScale3D(FVector(0.1f));
			C->SetCollisionProfileName(TEXT("PhysicsActor"));
			C->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);   // úlomky nesmí hráče nadhazovat (ve vzduchu ho výbuch věže vystřelil do nebe)
			C->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
			C->SetSimulatePhysics(true);
			C->SetCastShadow(false);
			LunarVisual::Tint(C, Color);
			C->AddImpulse((FVector(FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(0.6f, 1.6f))).GetSafeNormal() * FMath::FRandRange(200.f, 450.f), NAME_None, true);
			A->SetLifeSpan(1.2f);
		}
	}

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
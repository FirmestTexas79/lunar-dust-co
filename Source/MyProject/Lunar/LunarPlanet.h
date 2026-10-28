// Planetka: koule z 6 stěn krychle (cube-sphere), prach v jedné vrstvě na povrchu (1 bajt na políčko). Prototyp brány 1 (zadání: kap. 3, 5.1).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LunarPlanet.generated.h"

class UProceduralMeshComponent;
class UMaterialInterface;

UCLASS()
class MYPROJECT_API ALunarPlanet : public AActor
{
	GENERATED_BODY()
public:
	ALunarPlanet();
	virtual void Tick(float DeltaSeconds) override;

	/** Poloměr v cm (150 m). Políčko má při tomto poloměru asi 1 m. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Planet")
	double Radius = 15000.0;
	/** Kolik prachu (kreditů) odpovídá jedné jednotce ze 255 v políčku. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Planet")
	double DustPerUnit = 0.005;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Planet")
	int32 Seed = 1337;

	/** Podíl uklizeného prachu 0..1. */
	UFUNCTION(BlueprintPure, Category = "Planet")
	float GetCleanedFraction() const { return TotalUnits > 0 ? 1.f - static_cast<float>(RemainingUnits) / static_cast<float>(TotalUnits) : 0.f; }
	UFUNCTION(BlueprintPure, Category = "Planet")
	double GetRemainingDust() const { return RemainingUnits * DustPerUnit; }

	/** Poloměr povrchu ve směru Dir: u severního pólu je plochá plošina pro základnu (r = R / cos, tj. rovina z = R), plynule přechází do koule. */
	double SurfaceRadius(const FVector& Dir) const;
	/** Vrchol plošiny (kam patří základna). */
	FVector PoleTop() const { return GetActorLocation() + FVector(0, 0, Radius); }
	/** Hloubka vrstvy prachu v cm při plném políčku. */
	static constexpr double DustDepth = 20.0;
	/** Je bod (světový) nad plošinou základny, kde se nevysává? */
	bool IsOnPlatform(const FVector& WorldPos) const { const FVector R = (WorldPos - GetActorLocation()).GetSafeNormal(); return R.Z > FMath::Cos(25.0 * 100.0 / Radius * 1.1); }
	FVector Center() const { return GetActorLocation(); }
	/** Směr (jednotkový) středu políčka. */
	FVector CellDir(int32 Face, int32 I, int32 J) const;
	bool DirToCell(const FVector& Dir, int32& Face, int32& I, int32& J) const;
	int32 GetCells() const { return N; }
	/** Zbývající prach v políčku (jednotky 0..255). */
	int32 UnitsAt(int32 Face, int32 I, int32 J) const { return Cells[(Face * N + J) * N + I]; }

	/** Vysaje prach z místa, kam míří pohled (paprsek do vzdálenosti 450 cm), z políčka a jeho sousedů. */
	bool VacuumAtView(const FVector& ViewLoc, const FVector& ViewDir, double Amount, double& Got, FVector& Point);

protected:
	virtual void BeginPlay() override;

private:
	static constexpr int32 TilesPerFace = 4;
	int32 N = 0;                 // políček na hranu stěny
	int32 TileCells = 0;         // políček na hranu dlaždice
	TArray<uint8> Cells;         // 6 * N * N, 0..255
	int64 TotalUnits = 0, RemainingUnits = 0;
	double Carry = 0.0;          // zlomek jednotky, který se nedal odebrat
	TArray<int32> Dirty;         // dlaždice čekající na přebarvení
	UPROPERTY() UProceduralMeshComponent* Mesh = nullptr;
	UPROPERTY() UMaterialInterface* Mat = nullptr;
	struct FTile { TArray<FVector> V; TArray<FVector> Dir; TArray<FVector> Nrm; TArray<FColor> Col; TArray<int32> Tri; int32 Face = 0, I0 = 0, J0 = 0; };
	TArray<FTile> Tiles;
	int32 CollisionSection = 0;

	void BuildDust();
	void BuildMesh();
	void Recolor(FTile& T); // barva i výška vrstvy prachu
	FColor ColorOf(int32 Face, int32 I, int32 J) const;
	int32 TileIndex(int32 Face, int32 I, int32 J) const { return (Face * TilesPerFace + J / TileCells) * TilesPerFace + I / TileCells; }
};

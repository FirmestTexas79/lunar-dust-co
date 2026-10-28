// Planetka: koule z 6 stěn krychle (cube-sphere). Prach je vrstva nad povrchem; stav je textura (bajt A) na každé stěně, takže se po vysátí
// dá dělat cestičky (políčko ~11 cm). Prototyp brány 1 (zadání: kap. 3, 5.1).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LunarPlanet.generated.h"

class UProceduralMeshComponent;

// Půdorys základny na plošině (cm, osy jako svět, počátek = PoleTop): dva šestiúhelníky (hrot k ±Y) spojené halou, kolem šestiúhelník bez prachu.
namespace LunarBase
{
	constexpr double HexR = 600.0, HexAp = 519.6, HexX = 919.6, HallX = 400.0, HallY = 280.0, PadR = 1800.0;
	inline bool InHex(double X, double Y, double R) { X = FMath::Abs(X); Y = FMath::Abs(Y); return X <= 0.866 * R && 0.5 * X + 0.866 * Y <= 0.866 * R; }
	/** Uvnitř budovy (M = okraj navíc). */
	inline bool Inside(double X, double Y, double M) { return (FMath::Abs(X) <= HallX + M && FMath::Abs(Y) <= HallY + M) || InHex(X - HexX, Y, HexR + M) || InHex(X + HexX, Y, HexR + M); }
	/** Vzdálenost od okraje plochy bez prachu (šestiúhelník s hroty k ±X); záporná = uvnitř. */
	inline double PadDist(double X, double Y) { X = FMath::Abs(X); Y = FMath::Abs(Y); return FMath::Max(Y - 0.866 * PadR, 0.866 * X + 0.5 * Y - 0.866 * PadR); }
}
class UTexture2D;
class UMaterialInstanceDynamic;

UCLASS()
class MYPROJECT_API ALunarPlanet : public AActor
{
	GENERATED_BODY()
public:
	ALunarPlanet();
	virtual void Tick(float DeltaSeconds) override;

	/** Poloměr v cm (150 m). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Planet")
	double Radius = 15000.0;
	/** Kolik kg prachu je v jednom políčku textury. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Planet")
	double KgPerCell = 0.0025; // 11,5cm políčko; 1 kg = 400 políček (~5 m2), jako v Moon Sweepers
	/** Počet políček na hranu stěny (2048 = asi 11 cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Planet")
	int32 TexSize = 2048;
	/** Tloušťka vrstvy prachu v cm. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Planet")
	double DustThickness = 14.0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Planet")
	int32 Seed = 1337;

	/** Podíl uklizeného prachu 0..1. */
	UFUNCTION(BlueprintPure, Category = "Planet")
	float GetCleanedFraction() const { return Total > 0 ? 1.f - static_cast<float>(Remaining) / static_cast<float>(Total) : 0.f; }
	/** Sektory: Voronoiho dlaždice kolem NumSectors semínek. Číslo sektoru pod světovým bodem. */
	enum { NumSectors = 2000 };
	int32 SectorOfDir(const FVector& Dir) const;
	int32 SectorAt(const FVector& WorldPos) const { return SectorSeeds.Num() ? SectorOfDir((WorldPos - GetActorLocation()).GetSafeNormal()) : -1; }
	/** Uklizený podíl sektoru 0..1 (sektor je hotový, když zbývá méně než 1 % prachu). */
	float GetSectorFraction(int32 Sector) const
	{
		if (!SectorTotal.IsValidIndex(Sector) || SectorTotal[Sector] <= 0) { return 0.f; }
		return FMath::Clamp((1.f - static_cast<float>(SectorRemain[Sector]) / SectorTotal[Sector]) / 0.99f, 0.f, 1.f);
	}
	/** Zbývající prach v kg. */
	UFUNCTION(BlueprintPure, Category = "Planet")
	double GetRemainingDust() const { return Remaining * KgPerCell; }

	/** Poloměr povrchu ve směru Dir: u severního pólu je plochá plošina pro základnu (r = R / cos, tj. rovina z = R), plynule přechází do koule. */
	double SurfaceRadius(const FVector& Dir) const;
	/** Vrchol plošiny (kam patří základna). */
	FVector PoleTop() const { return GetActorLocation() + FVector(0, 0, Radius); }
	/** Je bod (světový) nad plošinou základny, kde se nevysává? */
	bool IsOnPlatform(const FVector& WorldPos) const { const FVector R = (WorldPos - GetActorLocation()).GetSafeNormal(); return R.Z > FMath::Cos(25.0 * 100.0 / Radius * 1.1); }
	/** Je bod na šestiúhelníku kolem základny (tam prach není)? */
	bool IsOnPad(const FVector& WorldPos) const { const FVector L = WorldPos - PoleTop(); return FMath::Abs(L.Z) < 2000.0 && LunarBase::PadDist(L.X, L.Y) < 0.0; }
	/** Je bod uvnitř budovy základny (tam se nestaví)? */
	bool IsInBase(const FVector& WorldPos) const { const FVector L = WorldPos - PoleTop(); return FMath::Abs(L.Z) < 2000.0 && LunarBase::Inside(L.X, L.Y, 30.0); }
	FVector Center() const { return GetActorLocation(); }
	/** Směr (jednotkový) středu políčka. */
	FVector CellDir(int32 Face, int32 I, int32 J) const;
	bool DirToCell(const FVector& Dir, int32& Face, int32& I, int32& J) const;
	int32 GetCells() const { return N; }

	/** Bod na horní ploše prachu, kam míří pohled (do Reach cm). */
	bool AimAt(const FVector& ViewLoc, const FVector& ViewDir, double Reach, FVector& Point) const;
	/** Vysaje celou vrstvu prachu obdélníkem Width x Depth (cm) v místě, kam míří pohled (dosah Reach cm), nejvýš MaxKg. Got = skutečně odebráno v kg. */
	bool VacuumAtView(const FVector& ViewLoc, const FVector& ViewDir, const FVector& ViewRight, double Width, double Depth, double Reach, double MaxKg, double& Got, FVector& Point);

protected:
	virtual void BeginPlay() override;

private:
	int32 N = 0;                  // políček na hranu stěny
	TArray<FColor> Pix[6];        // B,G,R,A na políčko; A > 0 = prach je
	TArray<uint16> SecId[6];      // sektor políčka
	TArray<uint8> Line[6];        // čára sektoru (statické)
	TArray<FVector> SectorSeeds;
	int64 Total = 0, Remaining = 0;
	TArray<int32> SectorTotal, SectorRemain;
	double Carry = 0.0;           // zlomek políčka, který se nedal odebrat
	FVector LastSweep = FVector::ZeroVector; uint64 LastSweepFrame = 0; // bod otisku z minulého snímku (souvislá stopa)
	FIntRect Dirty[6];            // změněná oblast textury každé stěny
	UPROPERTY() UProceduralMeshComponent* Mesh = nullptr;
	UPROPERTY() TArray<TObjectPtr<UTexture2D>> Textures;
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> Mids;

	void BuildDust();
	void BuildMesh();
	void ClearCell(int32 Face, int32 I, int32 J);
};

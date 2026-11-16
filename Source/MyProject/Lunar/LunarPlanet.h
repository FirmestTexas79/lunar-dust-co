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
	// půdorys je 2x větší než původně (stanice a nábytek mají pořád lidskou velikost); výšky zdí zůstaly
	constexpr double HexR = 1200.0, HexAp = 1039.2, HexX = 1839.2, HallX = 800.0, HallY = 560.0, PadR = 4000.0;
	constexpr double LiftX = 540.0;                            // tajný výtah: otvor v zadní zdi haly (střed x, šířka 134 cm)
	inline const FVector Receiver(150.0, -460.0, 0.0);
	constexpr double SecretLockerY = -340.0;   // skříňka s tlačítkem u zadní zdi VYLEPŠENÍ (VYLEPŠENÍ y 250, skafandr y -110)
	inline const FVector TermAt(-2339.0, 170.0, 0.0), BoardAt(-2339.0, 430.0, 0.0);   // terminál a nástěnka ve TECHNICE (levý šestiúhelník), čelem ke vchodu (+X)         // PŘIJÍMAČ PRACHU u zadní zdi haly (vpravo od zadního vchodu)
	inline const FVector FrontSink(570.0, 1150.0, 0.0);         // přední vstup pásu přijímače (od přijímače, osy světa)
	inline const FVector Garage(2000.0, 1900.0, 0.0);      // garáž vpravo před základnou (vrata k +Y), 2x větší model z kvádrů
	inline const FVector GarageExit(2000.0, 2900.0, 0.0);  // kde čeká nové vozidlo (před vraty)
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
	bool IsOnPlatform(const FVector& WorldPos) const { const FVector R = (WorldPos - GetActorLocation()).GetSafeNormal(); return R.Z > FMath::Cos(50.0 * 100.0 / Radius * 1.1); }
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
	/** Vysaje pruh od From do To (body na zemi) obdélníkem Width (podél Right) x Depth; vozidlo a roboti. Carry = zlomek políčka mezi voláními. */
	bool VacuumStroke(const FVector& From, const FVector& To, const FVector& Right, double Width, double Depth, double MaxKg, double& Got, double& InOutCarry);
	/** Poslední vysávání narazilo na pavučinu hnízda (prach je zapředený). */
	bool bLastWebbed = false;
	/** DRUHY PRACHU (kanál G políčka s prachem): 0 regolit, 85 železný (jen MAGNET), 170 svítící, 230 prach posádky (jen kartáček). */
	enum : uint8 { KRegolith = 0, KIron = 85, KGlow = 170, KAsh = 230 };   // 255 = dlažba (podloží)
	/** Co bere další vysávání: 0 běžný nástroj, 1 MAGNET (jen železo), 2 kartáček (i prach posádky). Nastaví volající před VacuumAtView. */
	int32 StrokeMode = 0;
	/** Výsledek posledního vysávání: kolik kg bylo železa / svítícího / prachu posádky (je v Got) a co zůstalo ležet (1 železo, 3 posádka). */
	double LastIron = 0.0, LastGlow = 0.0, LastAsh = 0.0; int32 LastBlocked = 0; FVector LastAshAt = FVector::ZeroVector;
	/** Druh prachu v bodě (KRegolith..KAsh), -1 = prach tam není. */
	int32 KindAt(const FVector& WorldPos) const;
	/** Obarví prach v kruhu (cm) na druh Kind; vrací počet políček. Prach posádky a vrak si tak kreslí ALunarDig. */
	int32 PaintKind(const FVector& WorldPos, double RadiusCm, uint8 Kind);
	/** Kolik políček druhu Kind s prachem zbývá v kruhu. */
	int32 CountKind(const FVector& WorldPos, double RadiusCm, uint8 Kind) const;
	/** Směr středu sektoru od středu Měsíce. */
	FVector SectorDir(int32 S) const { return SectorSeeds.IsValidIndex(S) ? SectorSeeds[S] : FVector::UpVector; }
	/** Střed vyrytého obrazce bytosti (směr od středu Měsíce, asi 140 m od základny). */
	static FVector GlyphCenter() { return FVector(FMath::Sin(0.95) * FMath::Cos(1.8), FMath::Sin(0.95) * FMath::Sin(1.8), FMath::Cos(0.95)); }
	/** Je bod (metry v tečné rovině, Y k pólu) na čáře obrazce? */
	static bool GlyphAt(double X, double Y);
	/** Test: vrátí prach (regolit) do kruhu. */
	void TestRefill(const FVector& WorldPos, double RadiusCm);
	/** Nejbližší bod se železným prachem do Max cm (pro magnet), false = nic. */
	bool NearestKind(const FVector& WorldPos, double Max, uint8 Kind, FVector& Out) const;
	/** Bod na povrchu (pod prachem) ve směru Dir od středu. */
	FVector SurfacePoint(const FVector& Dir) const { const FVector D = Dir.GetSafeNormal(); return Center() + D * SurfaceRadius(D); }

	/** Hotové zóny (sektory): zbývá < 1 % prachu. Při dokončení blikne okraj zeleně a hráč dostane odměnu podle vzdálenosti od základny. */
	bool IsSectorDone(int32 Sector) const { return SectorDone.IsValidIndex(Sector) && SectorDone[Sector] != 0; }
	int32 GetDoneCount() const { return DoneCount; }
	int32 GetLiveSectors() const { return LiveSectors; }
	bool IsAllClean() const { return LiveSectors > 0 && DoneCount >= LiveSectors; }
	/** Odměna za dokončení sektoru: 50 kr u základny až 1000 kr na protější straně Měsíce. */
	int32 SectorReward(int32 Sector) const;
	/** Body podél okraje sektoru (po ~25 cm) pro zelené bliknutí. */
	void SectorBorder(int32 Sector, TArray<FVector>& Out) const;
	/** Vysaje celý sektor (testy a konzole); bQuietDone = bez odměny a efektu. */
	void CleanSector(int32 Sector, bool bQuietDone);
	/** Potichu vysaje celý Měsíc kromě sektoru Keep (test konce hry). */
	void CleanAllExcept(int32 Keep);
	/** Stav prachu pro uložení: bit na políčko (1 = prach je), zlib. */
	void ExportDust(TArray<uint8>& Out) const;
	void ImportDust(const TArray<uint8>& In);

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
	TArray<uint8> SectorDone;
	int32 DoneCount = 0, LiveSectors = 0;
	bool bQuiet = false;          // dokončení sektoru bez odměny (načtení hry)
	uint8 StripeR = 128;          // odstín vysátého políčka (pruhy jako posekaný trávník), nastaví VacuumStroke
	TArray<int32> JustDone;       // sektory dokončené v tomto snímku (odměna a efekt v Tick)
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

/** Zelené bliknutí okraje hotového sektoru a zelené částice; po ~2,5 s zmizí. ponytail: instance kostek místo Niagary. */
UCLASS()
class MYPROJECT_API ALunarZoneFlash : public AActor
{
	GENERATED_BODY()
public:
	ALunarZoneFlash();
	void Init(const TArray<FVector>& Border, const FVector& PlanetCenter);
	virtual void Tick(float Dt) override;
private:
	UPROPERTY() class UInstancedStaticMeshComponent* Edge = nullptr;
	UPROPERTY() class UInstancedStaticMeshComponent* Sparks = nullptr;
	UPROPERTY() UMaterialInstanceDynamic* EdgeMat = nullptr;
	struct FSpark { FVector P, V; float Delay; };
	TArray<FSpark> Parts;
	TArray<FVector> Ups;
	float T = 0.f;
};

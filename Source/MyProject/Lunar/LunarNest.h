// THE LAST SWEEP - pavoučí hnízda (frakce Snovačů). Jako základny brouků ve Factoriu: po Měsíci stojí hnízda, čím dál od naší základny,
// tím větší (Zámotek, Doupě, Hnízdiště, Královnin trůn na odvrácené straně) a tím víc pavouků. V noci z nich vylézají útoky
// (nejdřív z hnízd nejblíž našim stavbám), za úsvitu se mohou rozrůst a založit nové hnízdo.
// Hnízdo je složené ze staveb (jako město frakce v Heroes of Might and Magic): Úl (srdce), Líheň (líhnou se stráže), Snovací věž
// (plive pavučinu na hráče a věže), Kokon (zapředená kořist s prachem), Oční totem (hlídá, zvětší dosah poplachu), Brána,
// Pavučina, zapředená zem a zapředené krátery. Pod pavučinou nejde vysávat: kdo chce uklidit celý Měsíc, musí hnízda vyčistit.
// Zničený Úl = vyčištěné hnízdo: chitin, kredity, pavučina zmizí. C++ dělá logiku, Blueprint potomek BP_Nest efekty.
#pragma once

#include "CoreMinimal.h"
#include "Lunar/LunarBalance.h"
#include "GameFramework/Actor.h"
#include "Components/StaticMeshComponent.h"
#include "LunarNest.generated.h"

class ALunarPlanet;
class AEnemyUnit;
class UStaticMeshComponent;

UENUM(BlueprintType)
enum class ENestPart : uint8
{
	Hive UMETA(DisplayName = "Ul"),
	Eggs UMETA(DisplayName = "Lihen"),
	Spire UMETA(DisplayName = "Snovaci vez"),
	Cocoon UMETA(DisplayName = "Kokon"),
	Totem UMETA(DisplayName = "Ocni totem"),
	Gate UMETA(DisplayName = "Brana"),
	Web UMETA(DisplayName = "Pavucina"),
	Carpet UMETA(DisplayName = "Zapredena zem"),
	Throne UMETA(DisplayName = "Kralovnin trun"),
	Crater UMETA(DisplayName = "Zapredeny krater"),
};

namespace LunarNests
{
	constexpr int32 Parts = 10;
	inline const TCHAR* PartName[Parts] = { TEXT("ÚL"), TEXT("LÍHEŇ"), TEXT("SNOVACÍ VĚŽ"), TEXT("KOKON"), TEXT("OČNÍ TOTEM"), TEXT("BRÁNA"), TEXT("PAVUČINA"), TEXT("ZAPŘEDENÁ ZEM"), TEXT("KRÁLOVNIN TRŮN"), TEXT("ZAPŘEDENÝ KRÁTER") };
	inline const float* const PartHP = LunarBalance::NestPart;   // životy staveb: Lunar/LunarBalance.h (-1 = nejde zničit, zmizí s hnízdem)
	inline const float PartRadius[Parts] = { 330.f, 160.f, 140.f, 120.f, 110.f, 80.f, 60.f, 300.f, 900.f, 0.f };   // místo, které stavba zabere (cm)
	inline const TCHAR* TierName[5] = { TEXT(""), TEXT("ZÁMOTEK"), TEXT("DOUPĚ"), TEXT("HNÍZDIŠTĚ"), TEXT("KRÁLOVNIN TRŮN") };
	inline const int32 ChitinReward[5] = { 0, 6, 14, 30, 80 };
	inline const double CreditReward[5] = { 0.0, 400.0, 1200.0, 3500.0, 15000.0 };
	inline const float WebRadius[5] = { 0.f, 900.f, 1300.f, 1700.f, 2300.f };     // zapředená zem kolem středu
	constexpr int32 MaxNests = 22;
	/** Úroveň podle úhlu od pólu základny (0 = základna, PI = odvrácená strana). */
	inline int32 TierAt(double Theta) { const double F = Theta / PI; return F < 0.38 ? 1 : F < 0.6 ? 2 : 3; }
}

UCLASS(Blueprintable)
class MYPROJECT_API ALunarNest : public AActor
{
	GENERATED_BODY()

public:
	ALunarNest();
	virtual void Tick(float Dt) override;

	/** Postaví hnízdo (BP_Nest, když existuje) se středem ve směru Dir od středu Měsíce. HP = uložené životy staveb (prázdné = plné). */
	static ALunarNest* Spawn(UWorld* W, ALunarPlanet* Pl, const FVector& Dir, int32 Tier, int32 Seed, const TArray<float>* HP = nullptr);
	/** Nová hra: rozmístí hnízda po Měsíci (Seed = semínko světa). */
	static void Generate(UWorld* W, ALunarPlanet* Pl, int32 Seed);
	/** Úsvit: hnízda zestárnou (Zámotek může dorůst na Doupě) a možná se rozrostou o nové. Vrátí zprávu pro hráče (nebo prázdnou). */
	static FString DawnGrowth(UWorld* W, int32 Day);
	/** Bod je pod pavučinou živého hnízda (nejde vysávat). */
	static bool IsWebbed(const UWorld* W, const FVector& P);
	/** Doupata dnešní noci: N živých hnízd nejblíž našim stavbám (základna, věže, kontejnery). */
	static TArray<ALunarNest*> AttackNests(UWorld* W, int32 N);
	static ALunarNest* NearestTo(UWorld* W, const FVector& P, int32 MinTier = 0);

	UPROPERTY(BlueprintReadOnly, Category = "Nest") int32 Tier = 1;
	UPROPERTY(BlueprintReadOnly, Category = "Nest") int32 Seed = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Nest") int32 Age = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Nest") bool bCleared = false;

	FVector Dir = FVector::UpVector;   // směr středu od středu Měsíce (ukládá se)
	FVector Center() const { return GetActorLocation(); }
	FString TitleText() const;
	int32 AliveCount() const;
	int32 TotalCount() const;
	float AggroRadius() const;
	bool IsAlerted() const { return AlertT > 0.f; }
	/** Životy staveb pro uložení (pořadí = pořadí stavění, které je dané semínkem). */
	void ExportHP(TArray<float>& Out) const { for (const FPart& P : PartsArr) { Out.Add(P.HP); } }
	/** Zásah stavby (blaster, věž, minomet); vrátí true, když ji zničil. */
	bool HitComponent(const UPrimitiveComponent* C, float Dmg);
	bool HitPart(int32 Index, float Dmg);
	/** Stavby pro HUD a věže: poloha, jméno, životy. */
	int32 PartNum() const { return PartsArr.Num(); }
	bool PartAlive(int32 I) const { return PartsArr.IsValidIndex(I) && PartsArr[I].HP > 0.f; }
	bool PartTargetable(int32 I) const { return PartAlive(I) && PartsArr[I].Max > 0.f; }
	FVector PartPos(int32 I) const;
	FString PartLabel(int32 I) const;
	float PartHealth(int32 I) const { return PartsArr.IsValidIndex(I) ? FMath::Max(PartsArr[I].HP, 0.f) : 0.f; }
	float PartMax(int32 I) const { return PartsArr.IsValidIndex(I) ? PartsArr[I].Max : 1.f; }
	ENestPart PartKind(int32 I) const { return PartsArr.IsValidIndex(I) ? PartsArr[I].Kind : ENestPart::Hive; }
	/** Nejbližší zasažitelná stavba do MaxDist (věže). */
	int32 NearestPart(const FVector& P, float MaxDist) const;
	/** Uložené vyčištěné hnízdo: bez staveb a bez pavučiny. */
	void ForceGone() { bCleared = true; for (FPart& P : PartsArr) { if (P.M) { P.M->DestroyComponent(); P.M = nullptr; } P.HP = 0.f; } }
	/** Královna vyvrhne snůšku: Count skákačů jako stráží hnízda. */
	void SpawnBrood(const FVector& At, int32 Count);
	/** Stráž/královna zemřela. */
	void GuardDied(AEnemyUnit* E, bool bQueen);

	UFUNCTION(BlueprintNativeEvent, Category = "Nest") void OnPartDestroyed(ENestPart Part, FVector Location);
	UFUNCTION(BlueprintNativeEvent, Category = "Nest") void OnNestAlerted(int32 InTier);
	UFUNCTION(BlueprintNativeEvent, Category = "Nest") void OnNestCleared(int32 InTier);
	/** Výbuch krunýře, kousky chitinu a světla (Scale 1 = kokon, 3 = úl). */
	UFUNCTION(BlueprintCallable, Category = "Nest") void PartFx(FVector Location, float Scale = 1.f);
	UFUNCTION(BlueprintCallable, Category = "Nest") void PlayNestSound(FName Sound, FVector Location, float Volume = 1.f);

private:
	struct FPart
	{
		ENestPart Kind = ENestPart::Hive;
		UStaticMeshComponent* M = nullptr;
		float HP = -1.f, Max = -1.f, Scale = 1.f, Flash = 0.f, Cool = 0.f, Phase = 0.f, WebR = 0.f;
		float Die = -1000.f; // <= -100 žije; -x = zhroutí se za x s; 0..0.9 právě se hroutí
		FVector Pos = FVector::ZeroVector, Up = FVector::UpVector;
		FQuat Rot = FQuat::Identity;
	};
	TArray<FPart> PartsArr;
	TWeakObjectPtr<ALunarPlanet> Planet;
	TArray<TWeakObjectPtr<AEnemyUnit>> Guards;
	TWeakObjectPtr<AEnemyUnit> Queen;
	float AlertT = 0.f, HatchT = 0.f, FarT = 0.f, Clock = 0.f;
	bool bWasAlerted = false;
	// pavučina letící ze Snovací věže
	struct FShot { FVector Pos, Vel; float T = 0.f; UStaticMeshComponent* Ball = nullptr; TWeakObjectPtr<AActor> Target; };
	TArray<FShot> Shots;

	void Build(int32 InTier, int32 InSeed, const TArray<float>* HP);
	int32 AddPart(ENestPart Kind, const FVector2D& Local, float Yaw, float Scale);
	FVector Surface(const FVector2D& Local, FVector* OutUp = nullptr) const;
	void KillPart(int32 I);
	void Clear();
	void TickSpires(float Dt, APawn* Me);
	void TickShots(float Dt);
	void SpawnGuard(const FVector& At, bool bQueen, bool bForceJumper = false);
	FVector T1 = FVector::ForwardVector, T2 = FVector::RightVector;
};

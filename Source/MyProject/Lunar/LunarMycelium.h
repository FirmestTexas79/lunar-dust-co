// THE LAST SWEEP - skrytý konec č. 3 „MYCELIUM / ROZPUŠTĚN“.
//   V noci, když je ve vitríně aspoň 5 hub z meteoritů, vitrína šeptá a u ní jde [E] Ochutnat.
//   Obraz zezelená, hráč se probudí v nekonečné žluté chodbě (postavená z kvádrů vysoko nad pólem). Chodba se za hráčem
//   nenápadně posouvá o 4 moduly, takže nikdy neskončí. Čím déle jde, tím víc se mění: blikání, houby ve zdech, dýchající
//   stěny, šepot, rudá světla, před ním stojí Bellwether, prach, světla umírají. Pak tma a spis: ROZPUŠTĚN (achievement 4).
//   Zpět do menu bez uložení (jako konec POHLCEN). Test: lunar.myceltest [shot].
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LunarMycelium.generated.h"

class ALunarPlanet;
class ALunarHUD;
class UStaticMeshComponent;
class UPointLightComponent;
class UMaterialInstanceDynamic;
class UAudioComponent;

UCLASS()
class MYPROJECT_API ALunarMycelium : public AActor
{
	GENERATED_BODY()
public:
	ALunarMycelium();
	virtual void Tick(float Dt) override;
	static ALunarMycelium* Get(const UWorld* W);
	void Init(ALunarPlanet* InPlanet);
	/** Noc a aspoň 5 hub ve vitríně: jde ochutnat. */
	bool Ready() const;
	FVector ShelfAt() const;
	/** E u vitríny. */
	bool TryTaste(const FVector& PlayerPos);
	void Begin();
	/** Překryv obrazu; true = zakrývá vše (tma, spis). */
	bool Draw(ALunarHUD* H);
	/** Násobič rychlosti chůze (v chodbě se jde pomalu). */
	static float WalkMul(const UWorld* W);
	float Progress() const;
	int32 GetStage() const { return Stage; }
	float Walked = 0.f;            // cm ušlé v chodbě
	bool bTestNoEnd = false;       // test: konec nepauzuje hru
private:
	TWeakObjectPtr<ALunarPlanet> Planet;
	int32 Stage = 0;               // 0 nic, 1 zelená mlha, 2 chodba, 3 tma, 4 spis
	float StageT = 0.f, Time = 0.f, WhisperT = 8.f, Flick = 0.f, LastX = 0.f;
	double EndStart = 0.0;
	FVector Base = FVector::ZeroVector;
	UPROPERTY() TArray<UStaticMeshComponent*> Walls;      // 0 podlaha, 1 strop, 2 levá, 3 pravá
	UPROPERTY() TArray<UStaticMeshComponent*> Growths;
	UPROPERTY() TArray<UPointLightComponent*> Lights;
	UPROPERTY() UStaticMeshComponent* Bell = nullptr;
	UPROPERTY() UPointLightComponent* BellLight = nullptr;
	UPROPERTY() UMaterialInstanceDynamic* WallMat = nullptr;
	UPROPERTY() UMaterialInstanceDynamic* FloorMat = nullptr;
	UPROPERTY() UMaterialInstanceDynamic* PanelMat = nullptr;
	UPROPERTY() UAudioComponent* Buzz = nullptr;
	UPROPERTY() UAudioComponent* Void = nullptr;
	void BuildCorridor();
	void TickCorridor(float Dt);
	UStaticMeshComponent* Box(const FVector& Loc, const FVector& Size, UMaterialInstanceDynamic* M);
};

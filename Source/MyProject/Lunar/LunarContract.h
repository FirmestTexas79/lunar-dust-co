// THE LAST SWEEP - DENNÍ ZAKÁZKA od firmy (terminál v hale, složka STANICE / Zakázka):
//   Každé ráno přijde jedna zakázka na den, splnit do soumraku:
//     0 ÚKLID ZÓN   tři sousední zóny celé uklidit;
//     1 ŽELEZO      vysypat do přijímače X kg železného prachu (MAGNET);
//     2 DALEKÁ ZÓNA uklidit jednu zónu daleko od základny (výprava).
//   Zóny zakázky jsou VÝRAZNĚ vidět: pulzující tyrkysový okraj na zemi, světelný sloup 40 m do nebe (vidět přes půl Měsíce)
//   a značka na mapě M. Odměna: kredity a dodávka kyslíku do zásob základny. Nesplněno: firma sníží dodávku kyslíku.
//   Ukládá se do úrovní (ct_*). Test: lunar.contract [new|done], lunar.contracttest.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LunarContract.generated.h"

class UInstancedStaticMeshComponent;
class UStaticMeshComponent;
class UPointLightComponent;
class UMaterialInstanceDynamic;
class ALunarHUD;

UCLASS()
class MYPROJECT_API ALunarContract : public AActor
{
	GENERATED_BODY()
public:
	ALunarContract();
	virtual void Tick(float Dt) override;
	static ALunarContract* Get(const UWorld* W);
	/** Řádek do HUD a terminálu. */
	FString Title() const;
	FString Progress() const;
	TArray<FString> Lines() const;
	void Draw(ALunarHUD* H);
	void NewContract(int32 Day, int32 ForceType = -1);
	int32 Type = -1, Goal = 0, State = 0, CDay = -1;   // State: 0 běží, 1 splněno, 2 nesplněno
	TArray<int32> Zones;
	/** Body pro mapu M (střed každé zóny zakázky, která ještě není hotová). */
	void MapPoints(TArray<FVector>& Out) const;
	int32 Reward() const;
	void Finish(bool bOk);
private:
	UPROPERTY() UInstancedStaticMeshComponent* Edge = nullptr;
	UPROPERTY() TArray<UStaticMeshComponent*> Beams;
	UPROPERTY() TArray<UPointLightComponent*> BeamLights;
	UPROPERTY() UMaterialInstanceDynamic* EdgeMat = nullptr;
	UPROPERTY() UMaterialInstanceDynamic* BeamMat = nullptr;
	TArray<int32> EdgeOwner;   // instance -> index zóny
	bool bWasDark = false, bLoaded = false;
	float T = 0.f, Check = 0.f;
	void BuildMarkers();
	void ClearMarkers();
	void Save();
	int32 Done() const;
};

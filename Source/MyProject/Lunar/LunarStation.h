// Lunar Dust Co. - tři stanice na základně: 0 nákup nástrojů, 1 vylepšení nástrojů, 2 přijímač prachu (výkup).
// Modely jsou placeholdery z engine primitiv; vzít E (pohled na stanici do 5 m).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LunarStation.generated.h"

class UStaticMeshComponent;
class UTextRenderComponent;

UCLASS()
class MYPROJECT_API ALunarStation : public AActor
{
	GENERATED_BODY()

public:
	ALunarStation();
	virtual void Tick(float Dt) override;

	/** Postaví model podle druhu (po SpawnActor). */
	void Build(int32 InKind);
	/** Hráč stiskl E na této stanici; Hit = část, na kterou míří. */
	void Use(class ULunarEconomySubsystem* Eco, class APlayerController* PC, UPrimitiveComponent* Hit);

	/** Pás přivezl kg prachu: přibude do přijímače a po chvíli se automaticky prodá. */
	void Receive(double Kg);

	int32 Kind = 0;

private:
	UStaticMeshComponent* Part(const TCHAR* Mesh, FVector Loc, FVector Size, const FLinearColor& Col, FRotator Rot = FRotator::ZeroRotator);
	UTextRenderComponent* Text(FVector Loc, float Size, const FLinearColor& Col, const FString& S);

	UStaticMeshComponent* Pile = nullptr;
	UStaticMeshComponent* Button = nullptr;
	UTextRenderComponent* Screen = nullptr;
	float ShownKg = 0.f;
	float AutoSell = 0.f; // sekundy do automatického prodeje po dodávce z pásu
};

namespace LunarStationUi
{
	void Open(class ULunarEconomySubsystem* Eco, class APlayerController* PC, int32 Menu);
	void Close(class ULunarEconomySubsystem* Eco, class APlayerController* PC);
}

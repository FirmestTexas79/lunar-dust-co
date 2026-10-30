// Lunar Dust Co. - tři stanice na základně: 0 nákup nástrojů, 1 vylepšení nástrojů, 2 přijímač prachu (výkup); 3 = budova základny.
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
	void Use(class ULunarEconomySubsystem* Eco, class APlayerController* PC, UPrimitiveComponent* Hit, const FVector* HitAt = nullptr);

	/** Pás přivezl kg prachu: přibude do přijímače a po chvíli se automaticky prodá. */
	void Receive(double Kg);

	int32 Kind = 0;

	/** Popisky ve světě: kreslí je HUD (TextRender neumí ř/č), poloha je v souřadnicích stanice, Size = výška písma v cm. */
	struct FLabel { FVector Local; FString S; FLinearColor C; float Size; };
	TArray<FLabel> Labels;

private:
	UStaticMeshComponent* Part(const TCHAR* Mesh, FVector Loc, FVector Size, const FLinearColor& Col, FRotator Rot = FRotator::ZeroRotator, float Glow = 0.f);
	int32 Text(FVector Loc, float Size, const FLinearColor& Col, const FString& S) { return Labels.Add({ Loc, S, Col, Size }); }
	/** Zeď/trám mezi body A a B (půdorys, cm) od výšky Z0, výška H, tloušťka T. */
	UStaticMeshComponent* Beam(FVector2D A, FVector2D B, float Z0, float H, float T, const FLinearColor& Col, float Glow = 0.f);
	/** Vodorovný mnohoúhelník (podlaha, střecha) ve výšce Z, viditelný z obou stran. */
	void Poly(const TArray<FVector2D>& Pts, float Z, const FLinearColor& Col, float Glow = 0.f);
	void BuildHouse();

	UStaticMeshComponent* Pile = nullptr;
	UStaticMeshComponent* Button = nullptr;
	int32 Screen = -1;
	float ShownKg = 0.f;
	float AutoSell = 0.f; // sekundy do automatického prodeje po dodávce z pásu
	UStaticMeshComponent* Door = nullptr; // garáž: rolovací vrata (otevřou se před vozidlem)
	UStaticMeshComponent* Globe = nullptr; // hala: svítící drátěná koule nad holo stolkem (otáčí se)
	UStaticMeshComponent* Mesh(const TCHAR* Name, FVector Loc, float Yaw);
	float DoorOpen = 0.f;
	void BuildGarage();
};

namespace LunarStationUi
{
	void Open(class ULunarEconomySubsystem* Eco, class APlayerController* PC, int32 Menu);
	void Close(class ULunarEconomySubsystem* Eco, class APlayerController* PC);
}

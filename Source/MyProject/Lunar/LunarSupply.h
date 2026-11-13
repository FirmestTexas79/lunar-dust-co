// THE LAST SWEEP - ZÁSOBOVACÍ RAKETA: za každé dvě splněné zakázky (hodnocení zametače, úroveň "rating") pošle firma raketu.
// Přistane 75-120 m od základny (sestup s plamenem, náraz, maják, sloup světla a značka na mapě M). U bedny [E]: kyslík,
// proud, kredity a plná baterie. V noci od 4. dne může přistát i raketa, kterou nikdo neposlal: bedna je prázdná,
// víko je zevnitř poškrábané a za obzorem se zvedne bytost.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LunarSupply.generated.h"

class UStaticMeshComponent;
class UPointLightComponent;
class ALunarHUD;

UCLASS()
class MYPROJECT_API ALunarSupply : public AActor
{
	GENERATED_BODY()
public:
	ALunarSupply();
	virtual void Tick(float Dt) override;
	static ALunarSupply* Get(const UWorld* W);
	void Draw(ALunarHUD* H);
	/** Přistání: bFake = nikdo ji neposlal, bNear = kousek před hráčem (režim tvůrce). */
	void Land(bool bFake, bool bNear = false);
	/** Zakázka splněna / nesplněna: hodnocení, každé druhé splnění = raketa za 40 s. */
	void OnContract(bool bOk);
	bool HasRocket() const { return State > 0; }
	FVector RocketAt() const { return Ground; }
	int32 State = 0;   // 0 nic, 1 sestup, 2 stojí, 3 otevřeno
private:
	UPROPERTY() UStaticMeshComponent* Rocket = nullptr;
	UPROPERTY() UStaticMeshComponent* Crate = nullptr;
	UPROPERTY() UStaticMeshComponent* Lid = nullptr;
	UPROPERTY() UStaticMeshComponent* Flame = nullptr;
	UPROPERTY() UStaticMeshComponent* Beam = nullptr;
	UPROPERTY() UPointLightComponent* FlameLight = nullptr;
	UPROPERTY() UPointLightComponent* Beacon = nullptr;
	FVector Ground = FVector::ZeroVector, Up = FVector::UpVector;
	FQuat Rot = FQuat::Identity;
	bool bFake = false, bNear = false, bWasDark = false;
	float T = 0.f, DropIn = -1.f, FakeRoll = 60.f, LidT = 0.f;
	void Make();
	void Open();
};

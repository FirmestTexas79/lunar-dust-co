// THE LAST SWEEP - ASTRONAUT S CHŮZÍ (pro trailer a třetí osobu): model rozdělený na díly (Tools/make_astronaut_blender.py,
// SM_Astro_Torso / ThighL/R / ShinL/R / ArmL/R, origin dílu v kloubu) a procedurální krok: stehna kmitají proti sobě, koleno se ohýbá
// při přenosu nohy, paže jdou proti nohám, trup se houpe a při běhu předklání. Bez kostry, bez animačních assetů.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LunarAstroPuppet.generated.h"

class UStaticMeshComponent;

UCLASS()
class MYPROJECT_API ALunarAstroPuppet : public AActor
{
	GENERATED_BODY()
public:
	ALunarAstroPuppet();
	virtual void Tick(float Dt) override;
	/** Rychlost (cm/s) pro krok a míra běhu 0..1. Pohyb samotný řídí volající (trailer), loutka jen kráčí. */
	void SetGait(float InSpeed, float InRun) { Speed = InSpeed; Run = InRun; }
	/** Předmět v pravé ruce (koště, vysavač, páčidlo...), Loc/Rot vůči dlani. Prázdné jméno = nic. */
	void SetProp(const TCHAR* MeshPath, const FVector& Loc = FVector::ZeroVector, const FRotator& Rot = FRotator::ZeroRotator, const FVector& Scale = FVector(1.f));
	/** Ruce do pózy „drží před sebou“ (vysavač, koště): 0 volně, 1 obě ruce vpřed. */
	float Hold = 0.f;
	float Phase = 0.f;
	/** Kolikrát která noha došlápla (trailer podle toho zvedá prach) a kde je chodidlo. */
	int32 Steps[2] = { 0, 0 };
	FVector FootPos(int32 I) const;
	/** Přikrčení za balvanem 0..1 (kolena a předklon). */
	float Crouch = 0.f;
	/** Klečení na pravém koleni 0..1 a drhnutí pravou rukou (kartáček k zemi). */
	float Kneel = 0.f, Scrub = 0.f;
	UStaticMeshComponent* GetProp() const { return Prop; }
	UStaticMeshComponent* GetTorso() const { return Torso; }
private:
	UPROPERTY() USceneComponent* Pelvis = nullptr;
	UPROPERTY() UStaticMeshComponent* Torso = nullptr;
	UPROPERTY() UStaticMeshComponent* Thigh[2] = { nullptr, nullptr };
	UPROPERTY() UStaticMeshComponent* Shin[2] = { nullptr, nullptr };
	UPROPERTY() UStaticMeshComponent* Arm[2] = { nullptr, nullptr };
	UPROPERTY() UStaticMeshComponent* Prop = nullptr;
	float Speed = 0.f, Run = 0.f, ScrubT = 0.f;
};

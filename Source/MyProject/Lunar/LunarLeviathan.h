// THE LAST SWEEP - BYTOST z oblohy (SM_Leviathan, Tools/make_leviathan_blender.py): obří vznášející se postava se svatozáří,
// stejná jako vyrytý obrazec pod prachem (ALunarPlanet::GlyphAt).
//   PRŮLET: jednou za 8-14 minut venku pomalu přepluje přes oblohu (kilometry daleko, stovky metrů velká), hluboce zpívá.
//   ZA OBZOREM: v noci od 3. dne (velká událost režie) se přímo před tebou vynoří zpoza obzoru malinkého Měsíce, žlutým okem
//   na tebe chvíli zírá a zase zapadne. Konzole: lunar.sky fly|peek, test lunar.leviathantest.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LunarLeviathan.generated.h"

class UStaticMeshComponent;

UCLASS()
class MYPROJECT_API ALunarLeviathan : public AActor
{
	GENERATED_BODY()
public:
	ALunarLeviathan();
	virtual void Tick(float Dt) override;
	static ALunarLeviathan* Get(const UWorld* W);
	void StartFly(bool bAhead = false);
	void StartPeek(bool bAtBase = false);
	int32 Mode = 0;   // 0 nic, 1 průlet, 2 za obzorem
	float T = 0.f;
private:
	UPROPERTY() UStaticMeshComponent* Body = nullptr;
	UPROPERTY() UStaticMeshComponent* Halo = nullptr;
	UPROPERTY() UStaticMeshComponent* Eye = nullptr;
	FVector From = FVector::ZeroVector, To = FVector::ZeroVector, Up = FVector::UpVector, Face = FVector::ForwardVector;
	float FlyIn = 600.f, PeekRoll = 60.f, Len = 45.f;
	void Show(bool bOn);
	bool Frame(APawn*& Me, FVector& P, FVector& U) const;
};

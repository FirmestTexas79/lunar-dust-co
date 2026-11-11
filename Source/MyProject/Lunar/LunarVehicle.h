// Lunar Dust Co. - zaparkované vozidlo na planetě (typ podle ULunarEconomySubsystem::VehType). E na něj = nasednout; řídí se v AMyProjectCharacter.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LunarVehicle.generated.h"

UCLASS()
class MYPROJECT_API ALunarVehicle : public AActor
{
	GENERATED_BODY()
public:
	ALunarVehicle();
	virtual void BeginPlay() override;
	UPROPERTY() class UStaticMeshComponent* Body = nullptr;
	UPROPERTY() class UStaticMeshComponent* Drum = nullptr;
};

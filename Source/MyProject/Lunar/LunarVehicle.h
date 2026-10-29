// Lunar Dust Co. - zaparkované vozidlo (zametač) na planetě. E na něj = nasednout; řídí se v AMyProjectCharacter (jízdní režim).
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
};

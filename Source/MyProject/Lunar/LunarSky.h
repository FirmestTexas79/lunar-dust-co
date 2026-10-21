// Lunar Dust Co. - space sky: a big sphere around the camera with the star field, Milky Way and Earth (M_Skydome / T_SpaceSky).
// It switches off the level's blue atmosphere, fog and clouds; the sun keeps shining and a weak bluish "earthshine" fills the shadows.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LunarSky.generated.h"

class UProceduralMeshComponent;

UCLASS()
class MYPROJECT_API ALunarSky : public AActor
{
	GENERATED_BODY()
public:
	ALunarSky();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Earthshine: share of the sun's intensity used for the shadow fill light. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sky")
	float FillShare = 0.12f;

	/** How bright the stars and the Earth look (1 = as painted). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sky")
	float SkyBrightness = 0.9f;

	/** + darker, - brighter (EV steps) on top of the exposure computed from the sun. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sky")
	float ExposureOffset = 0.f;

private:
	UPROPERTY()
	UProceduralMeshComponent* Dome;
	float CheckTimer = 0.f;
};

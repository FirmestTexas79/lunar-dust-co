// Lunar Dust Co. - tiny helper for the UI/feedback sounds in /Game/Audio (generated beeps, replace with real sounds later).
#pragma once
#include "CoreMinimal.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

namespace LunarAudio
{
	inline void Play2D(const UObject* WorldContext, const TCHAR* Name, float Volume = 1.f)
	{
		if (USoundBase* S = LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Audio/%s.%s"), Name, Name)))
		{
			UGameplayStatics::PlaySound2D(WorldContext, S, Volume);
		}
	}
}
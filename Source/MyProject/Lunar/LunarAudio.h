// Lunar Dust Co. - zvuky z /Game/Audio (ElevenLabs, viz Tools/import_audio.py). Play2D = jednorázový zvuk bez prostoru,
// PlayAt = jednorázový v prostoru, MakeLoop + SetOn = smyčka na komponentě (vysavač, motor, drony, roboti).
#pragma once
#include "CoreMinimal.h"
#include "Kismet/GameplayStatics.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundAttenuation.h"

namespace LunarAudio
{
	inline USoundBase* Load(const TCHAR* Name)
	{
		return LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Audio/%s.%s"), Name, Name));
	}

	inline void Play2D(const UObject* WorldContext, const TCHAR* Name, float Volume = 1.f, float Pitch = 1.f)
	{
		if (USoundBase* S = Load(Name)) { UGameplayStatics::PlaySound2D(WorldContext, S, Volume, Pitch); }
	}

	/** Útlum: plná hlasitost do Radius/10, ticho za Radius (cm). Jeden sdílený objekt na poloměr. */
	inline USoundAttenuation* Att(float Radius)
	{
		static TMap<int32, USoundAttenuation*> Cache;
		USoundAttenuation*& A = Cache.FindOrAdd(FMath::RoundToInt(Radius));
		if (!A)
		{
			A = NewObject<USoundAttenuation>(GetTransientPackage());
			A->AddToRoot();
			A->Attenuation.bAttenuate = true;
			A->Attenuation.bSpatialize = true;
			A->Attenuation.AttenuationShape = EAttenuationShape::Sphere;
			A->Attenuation.AttenuationShapeExtents = FVector(Radius * 0.1f);
			A->Attenuation.FalloffDistance = Radius;
		}
		return A;
	}

	inline void PlayAt(const UObject* WorldContext, const TCHAR* Name, const FVector& Where, float Volume = 1.f, float Radius = 3000.f)
	{
		if (USoundBase* S = Load(Name)) { UGameplayStatics::PlaySoundAtLocation(WorldContext, S, Where, Volume, FMath::FRandRange(0.95f, 1.05f), 0.f, Att(Radius)); }
	}

	/** Smyčka připnutá k Parent (zvuky *_Loop mají bLooping z importu). Radius 0 = bez prostoru (hráč sám). */
	inline UAudioComponent* MakeLoop(USceneComponent* Parent, const TCHAR* Name, float Volume, float Radius = 2500.f)
	{
		UAudioComponent* C = NewObject<UAudioComponent>(Parent->GetOwner());
		C->bAutoActivate = false;
		C->SetupAttachment(Parent);
		C->SetSound(Load(Name));
		C->SetVolumeMultiplier(Volume);
		if (Radius > 0.f) { C->AttenuationSettings = Att(Radius); }
		C->RegisterComponent();
		return C;
	}

	/** Zapne/vypne smyčku (krátký fade, ať to necvaká). */
	inline void SetOn(UAudioComponent* C, bool bOn, float Fade = 0.15f)
	{
		if (!C || !C->GetSound()) { return; }
		const bool bPlaying = C->IsPlaying() && C->GetPlayState() != EAudioComponentPlayState::FadingOut;
		if (bOn && !bPlaying) { C->FadeIn(0.05f); }
		else if (!bOn && bPlaying) { C->FadeOut(Fade, 0.f); }
	}

	/** Vymění zvuk smyčky, když se změnil (nástroj v ruce). */
	inline void SetLoopSound(UAudioComponent* C, const TCHAR* Name)
	{
		if (!C) { return; }
		USoundBase* S = Load(Name);
		if (S && C->GetSound() != S) { const bool bWas = C->IsPlaying(); C->SetSound(S); if (bWas) { C->Play(); } }
	}
}

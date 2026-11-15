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
	/** Hlasitost podle druhu (menu Nastavení): 0 hudba, 1 efekty, 2 ambient (roboti, drony, stroje). */
	inline float& Mult(int32 Cat) { static float M[3] = { 1.f, 1.f, 1.f }; return M[FMath::Clamp(Cat, 0, 2)]; }
	inline int32 CatOf(const TCHAR* Name)
	{
		const FString N(Name);
		if (N.StartsWith(TEXT("music_"))) { return 0; }
		for (const TCHAR* K : { TEXT("Robot"), TEXT("Drone"), TEXT("Quake"), TEXT("Press"), TEXT("Pour"), TEXT("_Amb_") }) { if (N.Contains(K)) { return 2; } }
		return 1;
	}
	/** Smyčky a hudba si pamatují základní hlasitost, ať jdou přepočítat, když se v nastavení pohne posuvníkem. */
	struct FLoop { TWeakObjectPtr<UAudioComponent> C; float Base; int32 Cat; };
	inline TArray<FLoop>& Loops() { static TArray<FLoop> L; return L; }
	/** Ticho před bouří (ALunarFear): ztlumí smyčky ambientu (stanice, stroje, skafandr), jednorázové zvuky ne. */
	inline float& Duck() { static float D = 1.f; return D; }
	inline float LoopVol(const FLoop& L) { const bool bDuck = L.Cat == 2 && !(L.C.IsValid() && L.C->GetSound() && L.C->GetSound()->GetName().Contains(TEXT("Suit"))); return FMath::Max(L.Base * Mult(L.Cat) * (bDuck ? Duck() : 1.f), 0.0001f); }   // dech ve skafandru se netlumí: v tichu slyšíš jen sebe
	inline void Track(UAudioComponent* C, float Base, int32 Cat) { if (C) { Loops().Add({ C, Base, Cat }); C->SetVolumeMultiplier(LoopVol(Loops().Last())); } }
	inline void SetVolumes(float Music, float Sfx, float Ambient)
	{
		Mult(0) = Music; Mult(1) = Sfx; Mult(2) = Ambient;
		Loops().RemoveAll([](const FLoop& L) { return !L.C.IsValid(); });
		for (const FLoop& L : Loops()) { L.C->SetVolumeMultiplier(LoopVol(L)); }
	}
	inline void SetDuck(float D)
	{
		if (FMath::Abs(Duck() - D) < 0.02f) { return; }
		Duck() = D;
		Loops().RemoveAll([](const FLoop& L) { return !L.C.IsValid(); });
		for (const FLoop& L : Loops()) { if (L.Cat == 2) { L.C->SetVolumeMultiplier(LoopVol(L)); } }
	}

	inline USoundBase* Load(const TCHAR* Name)
	{
		return LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Audio/%s.%s"), Name, Name));
	}

	/** Posledních 64 zvuků přehraných přes Play2D (jméno, čas): vysílačka Bellwethera je hráči pouští znovu. */
	inline TArray<TPair<FString, double>>& Heard() { static TArray<TPair<FString, double>> H; return H; }

	inline void Play2D(const UObject* WorldContext, const TCHAR* Name, float Volume = 1.f, float Pitch = 1.f)
	{
		if (Pitch == 1.f && !FCString::Strstr(Name, TEXT("Bell")) && !FCString::Strstr(Name, TEXT("Radio")) && !FCString::Strstr(Name, TEXT("music")))
		{
			TArray<TPair<FString, double>>& H = Heard();
			if (H.Num() >= 64) { H.RemoveAt(0); }
			H.Emplace(Name, FPlatformTime::Seconds());
		}
		if (USoundBase* S = Load(Name); S && Mult(CatOf(Name)) > 0.001f) { UGameplayStatics::PlaySound2D(WorldContext, S, Volume * Mult(CatOf(Name)), Pitch); }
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

	inline void PlayAt(const UObject* WorldContext, const TCHAR* Name, const FVector& Where, float Volume = 1.f, float Radius = 3000.f, float Pitch = 1.f)
	{
		if (USoundBase* S = Load(Name); S && Mult(CatOf(Name)) > 0.001f) { UGameplayStatics::PlaySoundAtLocation(WorldContext, S, Where, Volume * Mult(CatOf(Name)), Pitch * FMath::FRandRange(0.95f, 1.05f), 0.f, Att(Radius)); }
	}

	/** Smyčka připnutá k Parent (zvuky *_Loop mají bLooping z importu). Radius 0 = bez prostoru (hráč sám). */
	inline UAudioComponent* MakeLoop(USceneComponent* Parent, const TCHAR* Name, float Volume, float Radius = 2500.f)
	{
		UAudioComponent* C = NewObject<UAudioComponent>(Parent->GetOwner());
		C->bAutoActivate = false;
		C->SetupAttachment(Parent);
		C->SetSound(Load(Name));
		Track(C, Volume, CatOf(Name));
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

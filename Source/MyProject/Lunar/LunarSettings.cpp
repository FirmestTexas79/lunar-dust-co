#include "Lunar/LunarSettings.h"
#include "Lunar/LunarAudio.h"
#include "Misc/ConfigCacheIni.h"
#include "GameFramework/GameUserSettings.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Camera/CameraComponent.h"
#include "Kismet/GameplayStatics.h"

namespace LunarSettings
{
	FValues& Get() { static FValues V; return V; }

	const TArray<FIntPoint>& Resolutions()
	{
		static const TArray<FIntPoint> R = { { 1280, 720 }, { 1600, 900 }, { 1920, 1080 }, { 2560, 1440 }, { 3840, 2160 } };
		return R;
	}

	void Load()
	{
		FValues& V = Get();
		const TCHAR* S = TEXT("Lunar");
		const FString& Ini = GGameUserSettingsIni;
		GConfig->GetInt(S, TEXT("Res"), V.Res, Ini); V.Res = FMath::Clamp(V.Res, 0, Resolutions().Num() - 1);
		GConfig->GetBool(S, TEXT("Fullscreen"), V.bFullscreen, Ini);
		GConfig->GetFloat(S, TEXT("Fov"), V.Fov, Ini); V.Fov = FMath::Clamp(V.Fov, 60.f, 120.f);
		GConfig->GetFloat(S, TEXT("Sens"), V.Sens, Ini); V.Sens = FMath::Clamp(V.Sens, 0.2f, 3.f);
		GConfig->GetBool(S, TEXT("Ambient"), V.bAmbient, Ini);
		GConfig->GetFloat(S, TEXT("Music"), V.Music, Ini); V.Music = FMath::Clamp(V.Music, 0.f, 1.f);
		GConfig->GetFloat(S, TEXT("Sfx"), V.Sfx, Ini); V.Sfx = FMath::Clamp(V.Sfx, 0.f, 1.f);
	}

	void Save()
	{
		const FValues& V = Get();
		const TCHAR* S = TEXT("Lunar");
		const FString& Ini = GGameUserSettingsIni;
		GConfig->SetInt(S, TEXT("Res"), V.Res, Ini);
		GConfig->SetBool(S, TEXT("Fullscreen"), V.bFullscreen, Ini);
		GConfig->SetFloat(S, TEXT("Fov"), V.Fov, Ini);
		GConfig->SetFloat(S, TEXT("Sens"), V.Sens, Ini);
		GConfig->SetBool(S, TEXT("Ambient"), V.bAmbient, Ini);
		GConfig->SetFloat(S, TEXT("Music"), V.Music, Ini);
		GConfig->SetFloat(S, TEXT("Sfx"), V.Sfx, Ini);
		GConfig->Flush(false, Ini);
	}

	void Apply(UWorld* World)
	{
		const FValues& V = Get();
		LunarAudio::SetVolumes(V.Music, V.Sfx, V.bAmbient ? V.Sfx : 0.f);
		if (GEngine && !GIsEditor) // v editoru (PIE) okno patří editoru: rozlišení se použije až ve spuštěné hře
		{
			if (UGameUserSettings* G = GEngine->GetGameUserSettings())
			{
				G->SetScreenResolution(Resolutions()[V.Res]);
				G->SetFullscreenMode(V.bFullscreen ? EWindowMode::WindowedFullscreen : EWindowMode::Windowed);
				G->ApplySettings(false);
			}
		}
		if (World)
		{
			if (APawn* P = UGameplayStatics::GetPlayerPawn(World, 0))
			{
				if (UCameraComponent* C = P->FindComponentByClass<UCameraComponent>()) { C->SetFieldOfView(V.Fov); }
			}
		}
	}
}

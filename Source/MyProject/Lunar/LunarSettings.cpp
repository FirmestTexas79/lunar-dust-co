#include "Lunar/LunarSettings.h"
#include "Lunar/LunarAudio.h"
#include "Containers/Ticker.h"
#include "Misc/ConfigCacheIni.h"
#include "GameFramework/GameUserSettings.h"
#include "GenericPlatform/GenericApplication.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Camera/CameraComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialInstanceDynamic.h"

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
		GConfig->GetBool(S, TEXT("RetroOn"), V.bRetro, Ini);
		GConfig->GetInt(S, TEXT("RetroStyle"), V.Retro, Ini); V.Retro = FMath::Clamp(V.Retro, 0, 3);
		GConfig->GetFloat(S, TEXT("Ui"), V.Ui, Ini); V.Ui = FMath::Clamp(V.Ui, 0.8f, 1.3f);
		GConfig->GetFloat(S, TEXT("Bright"), V.Bright, Ini); V.Bright = FMath::Clamp(V.Bright, -1.5f, 1.5f);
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
		GConfig->SetBool(S, TEXT("RetroOn"), V.bRetro, Ini);
		GConfig->SetInt(S, TEXT("RetroStyle"), V.Retro, Ini);
		GConfig->SetFloat(S, TEXT("Ui"), V.Ui, Ini);
		GConfig->SetFloat(S, TEXT("Bright"), V.Bright, Ini);
		GConfig->Flush(false, Ini);
	}

	void ApplyNextFrame(UWorld* World)
	{
		TWeakObjectPtr<UWorld> W(World);
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([W](float) { Apply(W.Get()); return false; }));
	}

	void Apply(UWorld* World)
	{
		const FValues& V = Get();
		LunarAudio::SetVolumes(V.Music, V.Sfx, V.bAmbient ? V.Sfx : 0.f);
		if (GEngine && !GIsEditor) // v editoru (PIE) okno patří editoru: rozlišení se použije až ve spuštěné hře
		{
			// okno musí být menší než plocha: okno velké jako monitor Windows i engine přepínaly zpátky na celou obrazovku a hra problikávala
			FIntPoint Want = Resolutions()[V.Res];
			if (!V.bFullscreen)
			{
				FDisplayMetrics DM; FDisplayMetrics::RebuildDisplayMetrics(DM);
				const FIntPoint Work(DM.PrimaryDisplayWorkAreaRect.Right - DM.PrimaryDisplayWorkAreaRect.Left, DM.PrimaryDisplayWorkAreaRect.Bottom - DM.PrimaryDisplayWorkAreaRect.Top);
				for (int32 I = V.Res; I >= 0 && Work.X > 0 && (Want.X > Work.X - 40 || Want.Y > Work.Y - 60); --I) { Want = Resolutions()[I]; }
			}
			const EWindowMode::Type Mode = V.bFullscreen ? EWindowMode::WindowedFullscreen : EWindowMode::Windowed;
			static FIntPoint LastRes(-1, -1); static int32 LastMode = -1;   // porovnává se s tím, co jsme naposledy nastavili my (engine si rozlišení okna upravuje sám)
			UGameUserSettings* G = GEngine->GetGameUserSettings();
			if (G && (LastRes != Want || LastMode != static_cast<int32>(Mode)))
			{
				LastRes = Want; LastMode = static_cast<int32>(Mode);
				G->SetScreenResolution(Want);
				G->SetFullscreenMode(Mode);
				G->ApplySettings(false);
			}
		}
		if (World)
		{
			if (APawn* P = UGameplayStatics::GetPlayerPawn(World, 0))
			{
				if (UCameraComponent* C = P->FindComponentByClass<UCameraComponent>())
				{
					C->SetFieldOfView(V.Fov);
					C->PostProcessSettings.bOverride_AutoExposureBias = true; C->PostProcessSettings.AutoExposureBias = V.Bright;   // jas
					C->PostProcessSettings.bOverride_AutoExposureMinBrightness = true; C->PostProcessSettings.AutoExposureMinBrightness = LunarSettings::NightMinEV;   // noc: oko se nepřizpůsobí tmě úplně, jinak baterka přepálí obraz
					C->PostProcessSettings.WeightedBlendables.Array.Reset();             // retro filtr: jediný blendable na kameře hráče
					static UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_RetroPP.M_RetroPP"));
					static UMaterialParameterCollection* Mpc = LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/Materials/MPC_Lunar.MPC_Lunar"));
					static bool bRooted = false;   // statické ukazatele: bez kořene je GC po vypnutí filtru uklidil a další zapnutí spadlo
					if (!bRooted) { bRooted = true; if (Base) { Base->AddToRoot(); } if (Mpc) { Mpc->AddToRoot(); } }
					if (Mpc) { UKismetMaterialLibrary::SetScalarParameterValue(World, Mpc, TEXT("Psx"), 0.f); } // chvění vrcholů vypnuté: trhalo modely na trojúhelníky a mezerami bylo vidět skrz (PSX filtr zůstává jen v obrazu); // PS1 chvění vrcholů (Tools/add_psx_jitter.py)
					if (V.bRetro && Base)
					{
						UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Base, C);
						M->SetScalarParameterValue(TEXT("Mode"), static_cast<float>(V.Retro));
						C->PostProcessSettings.AddBlendable(M, 1.f);
					}
				}
			}
		}
	}
}

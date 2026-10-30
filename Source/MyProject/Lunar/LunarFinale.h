// Lunar Dust Co. - konec hry. Na základně je zlaté tlačítko BATSIGNAL pod skleněným krytem; kryt se otevře, až je celý Měsíc uklizený.
// Stisk: otřesy, kamera ukáže asteroid, který dopadne kousek před základnou, a v kráteru zůstane kabriolet. E u auta spustí cutscénu
// ve stylu PS1 hororů (Puppet Combo): VHS obraz, střihy mezi záběry, loutka u auta mluví a nabídne povýšení na Marsana (= smazat postup).
// Kameru řídí ULunarCineCam (modifikátor kamery hráče), překryv (letterbox, šum, titulky, volba, zprávy) kreslí Draw() z HUDu.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Camera/CameraModifier.h"
#include "LunarFinale.generated.h"

class ALunarPlanet;
class ALunarHUD;
class UStaticMeshComponent;
class UAudioComponent;
class UPointLightComponent;

UCLASS()
class MYPROJECT_API ULunarCineCam : public UCameraModifier
{
	GENERATED_BODY()
public:
	TWeakObjectPtr<class ALunarFinale> Fin;
	virtual bool ModifyCamera(float DeltaTime, FMinimalViewInfo& InOutPOV) override;
	virtual void ModifyPostProcess(float DeltaTime, float& PostProcessBlendWeight, FPostProcessSettings& PostProcessSettings) override;
};

UCLASS()
class MYPROJECT_API ALunarFinale : public AActor
{
	GENERATED_BODY()

public:
	ALunarFinale();
	virtual void Tick(float Dt) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	static ALunarFinale* Get(const UWorld* W);
	void Init(ALunarPlanet* InPlanet);

	/** Hráč stiskl E (Hit = na co míří). True = E patřilo konci hry. */
	bool Use(UPrimitiveComponent* Hit, const FVector& PlayerPos);
	/** Kreslí značky ve světě a během cutscény celý překryv. True = cutscéna běží (zbytek HUDu se nekreslí). */
	bool Draw(ALunarHUD* Hud);
	/** Volba na konci rozhovoru: 0 = ascendovat (smazat postup), 1 = ještě ne. */
	void Choose(int32 Option);

	enum class EPhase : uint8 { Locked, Ready, Quake, Landed, Cutscene, Choice, Declined, Banner };
	EPhase Phase = EPhase::Locked;
	bool IsCine() const { return bCam; }

	// testy (lunar.endtest): stisk bez míření, spuštění cutscény, zrychlení řeči, nemazat save
	void TestPress() { Press(); }
	void TestTalk() { StartCutscene(); }
	void TestFinish() { Finish(); }
	bool bTestNoReset = false;
	bool bAutoAdvance = false;

	// kamera pro ULunarCineCam
	bool bCam = false;
	FVector CamLoc = FVector::ZeroVector;
	FQuat CamRot = FQuat::Identity;
	float CamFov = 60.f;
	float Shake = 0.f;

private:
	TWeakObjectPtr<ALunarPlanet> Planet;
	float PT = 0.f;                 // čas ve fázi
	bool bSeen = false;             // rozhovor už jednou proběhl (podruhé jen otázka)
	bool bSiteBuilt = false;
	float Black = 0.f, Flash = 0.f, Static = 0.f, LidT = 0.f, PressT = 0.f, BlinkT = 0.f, JerkT = 0.f, MouthT = 0.f;
	int32 Line = -1;                // řádek rozhovoru (-1 nic)
	float LineT = 0.f, LineDone = 0.f;
	int32 Sel = 0;
	float BannerT = -1.f, EndT = -1.f;
	FBox2D ChoiceBox[2];
	TMap<FString, float> SavedCVars;

	// místo dopadu: rámec (dopředu = k základně)
	FVector Site = FVector::ZeroVector, SF = FVector::ForwardVector, SR = FVector::RightVector, SU = FVector::UpVector;
	FVector L(double X, double Y, double Z) const { return Site + SF * X + SR * Y + SU * Z; }

	UPROPERTY() USceneComponent* Ped = nullptr;
	UPROPERTY() USceneComponent* Scr = nullptr;                    // tabule nad podstavcem (rám, křídová textura, číslo zón)
	UPROPERTY() class UMaterialInstanceDynamic* BoardMat = nullptr; // textura tabule: zamčeno / připraveno
	UPROPERTY() class UTextRenderComponent* BoardNum = nullptr;     // "7 / 1999" křídou
	int32 BoardShown = -1;
	UPROPERTY() USceneComponent* Lid = nullptr;
	UPROPERTY() UStaticMeshComponent* Button = nullptr;
	UPROPERTY() UStaticMeshComponent* PedMesh = nullptr;
	UPROPERTY() UStaticMeshComponent* LidGlass = nullptr;
	UPROPERTY() UPointLightComponent* Alarm = nullptr;
	UPROPERTY() USceneComponent* SiteRoot = nullptr;
	UPROPERTY() USceneComponent* CarRoot = nullptr;
	UPROPERTY() UStaticMeshComponent* CarBody = nullptr;
	UPROPERTY() USceneComponent* DoorPivot = nullptr;
	UPROPERTY() USceneComponent* Pup = nullptr;
	UPROPERTY() UStaticMeshComponent* PupHead = nullptr;
	UPROPERTY() UStaticMeshComponent* PupJaw = nullptr;
	UPROPERTY() UStaticMeshComponent* Rock = nullptr;
	UPROPERTY() UStaticMeshComponent* Trail = nullptr;
	UPROPERTY() TArray<UStaticMeshComponent*> Chunks;
	UPROPERTY() UPointLightComponent* SiteLight = nullptr;
	UPROPERTY() UAudioComponent* QuakeSnd = nullptr;
	UPROPERTY() UAudioComponent* DroneSnd = nullptr;
	UPROPERTY() UAudioComponent* Voice = nullptr;

	UStaticMeshComponent* Part(const TCHAR* Mesh, USceneComponent* Parent, FVector Loc, FRotator Rot, FVector Scale, const FLinearColor* Col = nullptr, float Glow = 0.f, bool bCollide = false);
	void BuildPedestal();
	void BuildSite();
	void ShowSite(bool bFx);
	void Press();
	void StartCutscene();
	void SetCine(bool bOn, bool bPlayer);
	void EndCine();
	void SetPhase(EPhase P) { Phase = P; PT = 0.f; }
	void Look(const FVector& From, const FVector& At, float Fov, float Roll = 0.f);
	void StartLine(int32 I);
	bool LineFinished() const;
	void TickQuake(float Dt);
	void TickCutscene(float Dt);
	void TickBanner(float Dt);
	void TickPuppet(float Dt, bool bTalking);
	void Finish();
	bool AdvancePressed() const;
	class APlayerController* PC() const;
	class AMyProjectCharacter* Player() const;
	class ULunarEconomySubsystem* Eco() const;
};

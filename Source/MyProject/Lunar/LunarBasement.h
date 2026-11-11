// Lunar Dust Co. - tajný sklep. Kdo v budově použije stanice ve správném pořadí (NÁSTROJE, PŘIJÍMAČ, VYLEPŠENÍ), tomu se v hale otevřou
// dveře tajného výtahu. Výtah veze do sklepa (pokoj 7 x 5 m hluboko pod základnou) v PS1 stylu: nízké rozlišení, textury 64-128 px bez
// vyhlazení. V kleci tam stojí Lenka Blue (kvádrový panák s texturou z fotky, modré flitrové šaty), dýchá, občas pohne hlavou
// a nad hlavou jí vyskočí bublina "Tomáš mě tady zavřel". Cesta zpátky je stejný výtah.
// Poprvé (po odemčení) běží cutscéna: hráč nastoupí, sjede dolů, Lenka promluví, hráč uteče zpátky do výtahu. Kamera = ULunarBsCam.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Camera/CameraModifier.h"
#include "LunarBasement.generated.h"

class ALunarPlanet;
class ALunarHUD;
class UStaticMeshComponent;
class UPointLightComponent;
class UAudioComponent;
class UMaterialInstanceDynamic;

UCLASS()
class MYPROJECT_API ULunarBsCam : public UCameraModifier
{
	GENERATED_BODY()
public:
	TWeakObjectPtr<class ALunarBasement> Bs;
	virtual bool ModifyCamera(float DeltaTime, FMinimalViewInfo& InOutPOV) override;
	virtual void ModifyPostProcess(float DeltaTime, float& PostProcessBlendWeight, FPostProcessSettings& PostProcessSettings) override;
};

UCLASS()
class MYPROJECT_API ALunarBasement : public AActor
{
	GENERATED_BODY()

public:
	ALunarBasement();
	virtual void Tick(float Dt) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	static ALunarBasement* Get(const UWorld* W);
	void Init(ALunarPlanet* InPlanet);

	/** Duhové tlačítko „lolxd“ ve skříňce za VYLEPŠENÍM odemkne výtah (poprvé s cutscénou). */
	void Unlock();
	/** Znovu otevře výtah v hale (tlačítko po odemčení). */
	void OpenHallLift() { HallLift.Target = 1.f; }
	/** Překryv: značky u výtahu, bublina nad Lenkou, zatmívačka při jízdě. True = je černo, zbytek HUDu se nekreslí. */
	bool Draw(ALunarHUD* Hud);

	bool IsBelow() const { return bBelow; }
	// Lenčin příběh: tři kazety (garáž, hala u výtahu, venku u modrého světla), rozhovory v kleci, nakonec prázdná klec.
	// Stav v úrovních ekonomiky: lenka_tapes (bity 0-2), lenka_talk (0 neznámá, 1 poslala tě pro kazety), lenka_free, cellar_open.
	bool LorePrompt(const FVector& P, FVector& At, FString& Label) const;
	bool UseLore(const FVector& P);
	int32 TapeCount() const;
	FVector TapePos(int32 I) const;
	static const TCHAR* TapeText(int32 I);
	// testy (lunar.cellartest)
	void TestSequence() { Unlock(); }
	FVector HallLiftPos() const;
	FVector CellarLiftPos() const;
	FVector LenkaPos() const;
	bool bUnlocked = false;
	float HeadYaw() const { return CurYaw; }
	bool InCut() const { return Cut >= 0.f; }
	bool bRec = false;          // lunar.cellarcut rec: každý snímek cutscény jako PNG (Saved/Screenshots/Cut)
	// kamera cutscény pro ULunarBsCam
	bool bCam = false;
	FVector CamLoc = FVector::ZeroVector;
	FRotator CamRot = FRotator::ZeroRotator;
	float CamFov = 55.f;

private:
	struct FLift
	{
		USceneComponent* Root = nullptr;
		UStaticMeshComponent* Door = nullptr;
		UPointLightComponent* Lamp = nullptr;
		float Open = 0.f, Target = 0.f;
	};

	TWeakObjectPtr<ALunarPlanet> Planet;
	FVector Hall = FVector::ZeroVector, Cel = FVector::ZeroVector; // PoleTop a střed podlahy sklepa
	FLift HallLift, CelLift;
	enum class ERide : uint8 { None, Down, Up };
	ERide Ride = ERide::None;
	float RT = 0.f, Black = 0.f;
	bool bBelow = false, bPs1 = false, bNeedLeave = false, bMoved = false;   // bNeedLeave: po jízdě stojí hráč ve výtahu, další jízda až po výstupu
	UPROPERTY() UAudioComponent* RideSnd = nullptr;
	UPROPERTY() UAudioComponent* DroneSnd = nullptr;
	TMap<FString, float> SavedCVars;

	// sklep a Lenka
	UPROPERTY() USceneComponent* CelRoot = nullptr;
	UPROPERTY() USceneComponent* Pup = nullptr;
	UPROPERTY() UStaticMeshComponent* Torso = nullptr;
	UPROPERTY() UStaticMeshComponent* Head = nullptr;
	UPROPERTY() UStaticMeshComponent* Body = nullptr;
	UPROPERTY() UMaterialInstanceDynamic* DressA = nullptr;
	UPROPERTY() UMaterialInstanceDynamic* DressB = nullptr;
	UPROPERTY() UPointLightComponent* Bulb = nullptr;
	float BulbFlick = 0.f, SparkleT = 0.f, HeadT = 0.f, BubT = 0.f;
	float Cut = -1.f, PupTurn = 0.f, Talk = 0.f;
	UPROPERTY() TArray<UStaticMeshComponent*> Tapes;
	UPROPERTY() UPointLightComponent* TapeBeacon = nullptr;
	bool bTapesPlaced = false;
	int32 LineIdx = 0;
	float SayT = 0.f, VanishT = -100.f, TapeSubT = 0.f;
	FString TapeSub;
	void PlaceTapes();
	int32 RecFrame = 0;
	FString Say;
	void StartCut();
	void TickCut(float Dt);
	void CutSnd(const TCHAR* Name, float Vol);
	float TgtYaw = 0.f, TgtPitch = 0.f, TgtRoll = 0.f, CurYaw = 0.f, CurPitch = 0.f, CurRoll = 0.f, Sparkle = 0.2f;

	UStaticMeshComponent* Part(const TCHAR* Mesh, USceneComponent* Parent, FVector Loc, FRotator Rot, FVector Scale, const FLinearColor* Col = nullptr, float Glow = 0.f, bool bComplexCollide = false);
	void BuildLift(FLift& L, const FVector& Where, double Yaw, const FLinearColor& Steel, bool bHall);
	void BuildCellar();
	void TickLift(FLift& L, float Dt);
	void TickPuppet(float Dt);
	void TickRide(float Dt);
	void StartRide(ERide R);
	void SetPs1(bool bOn);
	bool InLift(const FLift& L, const FVector& P) const;
	class APlayerController* PC() const;
	class AMyProjectCharacter* Player() const;
	class ULunarEconomySubsystem* Eco() const;
};

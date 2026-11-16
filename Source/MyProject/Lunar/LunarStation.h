// Lunar Dust Co. - tři stanice na základně: 0 nákup nástrojů, 1 vylepšení nástrojů, 2 přijímač prachu (výkup); 3 = budova základny.
// Modely jsou placeholdery z engine primitiv; vzít E (pohled na stanici do 5 m).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LunarStation.generated.h"

class UStaticMeshComponent;
namespace LunarPod { constexpr float PodFloor = 420.f, PodDoorU = 960.f, BackDoorX = -280.f; }   // BackDoorX: zadní vchod v zadní zdi haly   // kapsle: výška patra a střed průchodu na zdi (cm)
class UTextRenderComponent;

UCLASS()
class MYPROJECT_API ALunarStation : public AActor
{
	GENERATED_BODY()

public:
	ALunarStation();
	virtual void Tick(float Dt) override;

	/** Postaví model podle druhu (po SpawnActor). */
	void Build(int32 InKind);
	/** Hráč stiskl E na této stanici; Hit = část, na kterou míří. */
	void Use(class ULunarEconomySubsystem* Eco, class APlayerController* PC, UPrimitiveComponent* Hit, const FVector* HitAt = nullptr);

	/** Pás přivezl kg prachu: přibude do přijímače a po chvíli se automaticky prodá. */
	void Receive(double Kg);

	int32 Kind = 0;

	/** Budova (Kind 3): výzva [E] u skříňky za VYLEPŠENÍM / u duhového tlačítka v ní (At = kde kreslit klávesu). */
	bool Prompt(const FVector& Eye, const FVector& Dir, FVector& At, FString& Label) const;
	/** Na co hráč u skříňky míří: 2 = tlačítko (dvířka otevřená), 1 = dvířka, 0 = nic. */
	int32 LockerAim(const FVector& Eye, const FVector& Dir) const;
	bool IsLockerOpen() const { return bLockOpen; }
	FVector LockerButton() const;
	/** Vchod do základny (budova, Kind 3): posuvné dveře, E je zavře / otevře. Zavřené = pavouci se dovnitř nedostanou a hráče nevidí. */
	static bool BaseDoorOpen(const UWorld* W);
	static FVector BaseDoorPos(const UWorld* W);
	/** Vchod pro pavouka u From: otevřený (když je jen jeden), jinak bližší; OutSide = místo 2,6 m před ním venku. */
	static FVector BaseDoorFor(const UWorld* W, const FVector& From, FVector& OutSide);
	static bool NearOpenDoor(const UWorld* W, const FVector& P, double R);   // střed prahu (na podlaze)
	bool bDoorShut = false;
	/** Přechodová komora: vnější dveře, tlak (0 vakuum, 1 vzduch), cyklus (+1 natlakovat, -1 odtlakovat). */
	bool bOuterShut = true;
	float AirP = 1.f;
	int32 AirCycle = 0;
	void AirE(bool bOuter, class ULunarEconomySubsystem* Eco);
	void AirAuto(class ULunarEconomySubsystem* Eco);
	/** Střed vitríny s houbami (před ní, svět). */
	FVector ShelfAt() const { return GetActorTransform().TransformPosition(ShelfRel); }

	/** Popisky ve světě: kreslí je HUD (TextRender neumí ř/č), poloha je v souřadnicích stanice, Size = výška písma v cm. */
	struct FLabel { FVector Local; FString S; FLinearColor C; float Size; };
	TArray<FLabel> Labels;

private:
	UStaticMeshComponent* Part(const TCHAR* Mesh, FVector Loc, FVector Size, const FLinearColor& Col, FRotator Rot = FRotator::ZeroRotator, float Glow = 0.f);
	int32 Text(FVector Loc, float Size, const FLinearColor& Col, const FString& S) { return Labels.Add({ Loc, S, Col, Size }); }
	/** Zeď/trám mezi body A a B (půdorys, cm) od výšky Z0, výška H, tloušťka T. */
	UStaticMeshComponent* Beam(FVector2D A, FVector2D B, float Z0, float H, float T, const FLinearColor& Col, float Glow = 0.f);
	/** Vodorovný mnohoúhelník (podlaha, střecha) ve výšce Z, viditelný z obou stran. */
	void Poly(const TArray<FVector2D>& Pts, float Z, const FLinearColor& Col, float Glow = 0.f);
	void BuildHouse();
	/** Interiér (Alien Isolation / Dead Space): obklady, sloupy, trubky, nosníky, výstražné pruhy, nouzová světla, cedule. */
	void BuildInterior();
	/** Zvenku stará opuštěná základna: šmouhy, závěje, chybějící panely, kabely, prasklé okno, harampádí. */
	void BuildWeathering();
	/** Obytná kapsle: schody v pravém šestiúhelníku, průchod v patře, chodbička a kapsle venku (bedna s výbavou, jednou). */
	void BuildPod();
	bool PodPrompt(const FVector& Eye, FVector& At, FString& Label) const;
	bool PodReady() const;
public:
	/** Panel ZTRÁTY A NÁLEZY (true = zakrývá HUD). */
	bool DrawLost(class ALunarHUD* H) const;
	bool bLostOpen = false;
	/** Kapitola DEN 1: nová základna (schová opotřebení a obal, světla bez závad, ztráty a nálezy pryč). */
	void SetPrologue(bool bOn);
	bool bPrologue = false;
	/** Kde v kapsli stojí člověk (u vchodu). */
	FVector PodStand() const;
	UPROPERTY() TArray<USceneComponent*> OldParts;
	UPROPERTY() UStaticMeshComponent* OuterDoor = nullptr;
	UPROPERTY() UStaticMeshComponent* Dict = nullptr;      // Tomášův diktafon v kapsli
	UPROPERTY() UStaticMeshComponent* DictLed = nullptr;
	float DictT = 0.f;
	UPROPERTY() class UPointLightComponent* AirLamp = nullptr;
	UPROPERTY() UStaticMeshComponent* AirBtn = nullptr;
	UPROPERTY() UStaticMeshComponent* ShopScreen = nullptr;   // obchody: CRT, rameno, lampa (Tick)
	UPROPERTY() UStaticMeshComponent* ShopArmA = nullptr;
	UPROPERTY() UStaticMeshComponent* ShopArmB = nullptr;
	UPROPERTY() UStaticMeshComponent* ShopLamp = nullptr;
	UPROPERTY() class UPointLightComponent* ShopLight = nullptr;
	float ShopT = 3.f, GlobeT = 0.f;
	UPROPERTY() TArray<UStaticMeshComponent*> GlobeDots;   // body na holomapě   // velké tlačítko PŘETLAKOVAT v komoře
	UPROPERTY() TArray<UStaticMeshComponent*> AirBulbs;
	float OuterOpen = 0.f;
	float LostOpenT = 0.f;
	UPROPERTY() UStaticMeshComponent* LostBox = nullptr;
	UPROPERTY() TArray<UStaticMeshComponent*> LostMeshes;   // věci na víku krabice
	UPROPERTY() TArray<class USceneCaptureComponent2D*> Cams;   // kamery nad vchody -> monitory v hale
private:
	UPROPERTY() USceneComponent* Sil = nullptr;   // silueta pavouka za oknem
	FVector2D SilA = FVector2D::ZeroVector, SilB = FVector2D::ZeroVector;
	float SilT = 40.f, SilRun = -1.f;
	bool bWasDark = false;
	UPROPERTY() UStaticMeshComponent* BackDoor = nullptr;   // zadní servisní vchod
	float BackOpen = 0.f;
	float TipT = 0.f, CamT = 0.f;
	int32 CamI = 0;
	double BackMsgT = -100.0;
	bool bSongOn = false;
	UPROPERTY() class UAudioComponent* Song = nullptr;          // Lenčin zpěv z kapsle
	UPROPERTY() UStaticMeshComponent* Bench = nullptr;          // garáž: pracovní stůl s nabíječkou
	UPROPERTY() UStaticMeshComponent* Mug = nullptr;            // garáž: Tomášův hrnek
	UPROPERTY() class USceneCaptureComponent2D* MirrorCap = nullptr;   // zrcátko v kapsli
	UPROPERTY() UStaticMeshComponent* Ghost = nullptr;          // postava vidět jen v zrcadle
	UPROPERTY() USceneComponent* Prints = nullptr;              // stopy od zadních dveří
	UPROPERTY() TArray<UStaticMeshComponent*> Statics;          // šum na monitorech
	UPROPERTY() TArray<class UTextRenderComponent*> PodNoteTx; TArray<FString> PodNoteText;
	UPROPERTY() class UTextRenderComponent* PodTallyTx = nullptr;
	int32 PodDaysShown = -1;
	float MirrorT = 0.f, GhostT = -1.f, InPodT = 0.f, CreepT = 0.f, CreepCool = 60.f, PAT = 120.f;
	float Glitch[2] = { 0.f, 0.f };
	bool bBackNight = false, bOutNight = false;
public:
	bool bBackShut = true;
private:
	UPROPERTY() UStaticMeshComponent* PodCrate = nullptr;
	UPROPERTY() class UPointLightComponent* FrontLight = nullptr;
	float FrontT = 3.f;
	struct FRun { FVector2D A, B, In; float H; TArray<float> Wins; float DoorU = 0.f, DoorZ = 0.f; };   // vnitřní líc zdi (In = do místnosti), středy oken
	TArray<FRun> Runs;
	UPROPERTY() class UPointLightComponent* FlickLight = nullptr;
	UPROPERTY() UStaticMeshComponent* FlickBulb = nullptr;
	float FlickT = 0.f;

	UStaticMeshComponent* Pile = nullptr;
	bool bPileMesh = false;
	UStaticMeshComponent* Button = nullptr;
	int32 Screen = -1;
	float ShownKg = 0.f;
	float AutoSell = 0.f; // sekundy do automatického prodeje po dodávce z pásu
	UStaticMeshComponent* Door = nullptr; // garáž: rolovací vrata (otevřou se před vozidlem)
	UStaticMeshComponent* Globe = nullptr; // hala: svítící drátěná koule nad holo stolkem (otáčí se)
	UStaticMeshComponent* Mesh(const TCHAR* Name, FVector Loc, float Yaw);
	float DoorOpen = 0.f;
	void BuildGarage();
	// skříňka za VYLEPŠENÍM: prostřední dvířka se otevřou (E), uvnitř duhové tlačítko „lolxd“ = vstup do tajného sklepa
	void BuildLocker();
	UPROPERTY() USceneComponent* LockHinge = nullptr;
	UPROPERTY() UStaticMeshComponent* LockDoor = nullptr;
	UPROPERTY() USceneComponent* BtnRoot = nullptr;
	UPROPERTY() UStaticMeshComponent* BtnBase = nullptr;
	UPROPERTY() TArray<UStaticMeshComponent*> Rings;
	float LockYaw = 100.f, LockOpen = 0.f, BtnPress = 0.f;
	bool bLockOpen = false;
	// vitrína se vzorky hub z meteoritů vlevo od NÁSTROJŮ (vitrína 4 x 3 boxíky ve zdi, každý jinak barevně nasvícený; ukáže tolik hub, kolik jich hráč sebral)
	void BuildShelf();
	UPROPERTY() TArray<UStaticMeshComponent*> Shrooms;
	int32 ShownShrooms = -1;
	FVector ShelfRel = FVector::ZeroVector;
};

namespace LunarStationUi
{
	void Open(class ULunarEconomySubsystem* Eco, class APlayerController* PC, int32 Menu);
	void Close(class ULunarEconomySubsystem* Eco, class APlayerController* PC);
}

// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Logging/LogMacros.h"
#include "MyProjectCharacter.generated.h"

class UInputComponent;
class USkeletalMeshComponent;
class UCameraComponent;
class UStaticMeshComponent;
class UNiagaraComponent;
class UPointLightComponent;
class UAudioComponent;
class UInputAction;
class AEnemyUnit;
struct FInputActionValue;

DECLARE_LOG_CATEGORY_EXTERN(LogTemplateCharacter, Log, All);

/**
 *  A basic first person character
 */
UCLASS(abstract)
class AMyProjectCharacter : public ACharacter
{
	GENERATED_BODY()

	/** Pawn mesh: first person view (arms; seen only by self) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	USkeletalMeshComponent* FirstPersonMesh;

	/** First person camera */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UCameraComponent* FirstPersonCameraComponent;

	/** The vacuum the player holds (SM_Vacuum), only the owner sees it. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UStaticMeshComponent* VacuumMesh;

	/** Kanystr 1 kg v náručí (X): LMB ho položí na pás. */
	UPROPERTY()
	UStaticMeshComponent* CanisterMesh = nullptr;
	bool bCarry = false;
	bool bCanisterTinted = false;
	/** Model kartáčku/smetáku/koštěte v ruce z primitiv (nástroje 0-4 na planetě; vysavač 5 je VacuumMesh). */
	USceneComponent* BrushRoot = nullptr;
	TArray<UStaticMeshComponent*> BrushParts;
	int32 BrushFor = -1;
	float BrushT = 0.f;
	bool bBrushOn = false;
	void UpdateBrush(bool bShow, int32 ToolIdx, bool bScrub, float Dt);
	/** Tenký rámeček na zemi: kde a jak natočený nástroj zametá; R otáčí (SweepYaw). */
	USceneComponent* SweepFrame = nullptr;
	UStaticMeshComponent* SweepBars[4] = { nullptr, nullptr, nullptr, nullptr };
	float SweepYaw = 0.f;
	/** Jízda vozidlem (zametač z garáže): model na kapsli, kamera za vozidlem, W/S plyn, A/D a myš zatáčí, LMB sání pod předkem. */
	bool bDrive = false;
	UStaticMeshComponent* DriveMesh = nullptr;
	UPROPERTY() UStaticMeshComponent* DriveDrum = nullptr;          // sběrač TS-9: kartáčový válec
	UPROPERTY() TArray<USceneComponent*> DriveLights;               // reflektory a majáky sběrače
	UPROPERTY() TArray<class UPointLightComponent*> DriveBeacons;
	FVector DriveCam() const;
	void SetupDriveExtras(const struct FLunarVehicleDef& VD, bool bOn = true);
	FVector LastFront = FVector::ZeroVector; bool bHasFront = false;
	double DriveCarry = 0.0;
	float SavedWalk = 600.f, SavedAccel = 2048.f;
	void EnterVehicle(AActor* Vehicle, class ULunarEconomySubsystem* Eco);
	/** LeaveAt: vozidlo zůstane tam (hráče jinam přesunul teleport), hráč stojí, kde je. */
	void ExitVehicle(class ULunarEconomySubsystem* Eco, const FTransform* LeaveAt = nullptr);
	FTransform DriveLast; bool bDriveLast = false;                 // poslední poloha vozidla (hlídání teleportu)

	/** Pool of small dust motes that fly from the piles to the nozzle while vacuuming (few and short-lived on purpose). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UNiagaraComponent* VacuumFx;
	UPROPERTY()
	UAudioComponent* VacuumSound; // looping hum while sucking
	UPROPERTY()
	UAudioComponent* EngineSound = nullptr; // vozidlo: motor (smyčka, výška podle rychlosti)
	UPROPERTY()
	UAudioComponent* ReverseSound = nullptr; // vozidlo: pípání při couvání
	bool bNiagara = false; // true when Project Settings has a VacuumEffect; the motes below are the fallback
	static constexpr int32 FxPool = 20;
	UPROPERTY()
	TArray<UStaticMeshComponent*> Fx;
	struct FFxMote { FVector Start = FVector::ZeroVector; float Age = 0.f; float Life = 0.f; };
	TArray<FFxMote> Motes;
	float FxSpawn = 0.f;
	float DrillCooldown = 0.f; // hand drill (Q)
	int32 Tool = 0;            // hotbar slot in hand: 0 vacuum, 1 drill, 2 bat, 3 belt, 4 factory, 5 sell pad (keys 1-6 or the mouse wheel)
	float SwingLeft = 0.f;     // bat swing
	bool bBuild = false;       // an item (slot 4-6) is in hand: ghost, LMB builds
	uint8 BuildType = 1;       // EFab: 1 belt, 2 press, 3 sell pad
	TWeakObjectPtr<class ADroneTerminal> LinkSel; // terminal picked with G, waiting for a belt
	uint8 BuildDir = 0;
	FIntPoint LastBuildCell = FIntPoint(MAX_int32, MAX_int32);
	UPROPERTY()
	UStaticMeshComponent* Body; // the astronaut (SM_Astronaut): the player's body, seen in third person (V) and as a shadow
	UPROPERTY()
	UStaticMeshComponent* ArmR; // gloved astronaut arms in first person, reaching to the held tool
	UPROPERTY()
	UStaticMeshComponent* ArmL;
	void PoseArms();
	void ApplyTool();          // the held mesh and its place in the hand
	float ShopToggleCooldown = 0.f;
	UPROPERTY()
	UPointLightComponent* Headlamp; // switched on underground
	float FireCooldown = 0.f; // blaster (right mouse button)
public:
	float RobotPickT = 0.f;   // podržení PMB na robotovi (0..1): HUD kreslí kroužek kolem kurzoru

protected:

	/** Jump Input Action */
	UPROPERTY(EditAnywhere, Category ="Input")
	UInputAction* JumpAction;

	/** Move Input Action */
	UPROPERTY(EditAnywhere, Category ="Input")
	UInputAction* MoveAction;

	/** Look Input Action */
	UPROPERTY(EditAnywhere, Category ="Input")
	class UInputAction* LookAction;

	/** Mouse Look Input Action */
	UPROPERTY(EditAnywhere, Category ="Input")
	class UInputAction* MouseLookAction;
	
public:
	AMyProjectCharacter();
	virtual void BeginPlay() override;

	/** Left mouse button = vacuum (feeds ULunarEconomySubsystem). */
	virtual void Tick(float DeltaSeconds) override;

	/** Planet mode (round Moon prototype): gravity toward the planet center, local yaw/pitch. */
	void EnterPlanet(class ALunarPlanet* P, const FVector& Dir, const FVector& Fwd);
	void PlanetLookDown(float Deg) { PlanetPitch = -Deg; }
	void PlanetWalk(float Forward) { PlanetAuto = Forward; }
	void TestTurn(float Deg) { DoAim(Deg, 0.f); }
	bool IsOnPlanet() const { return Planet.IsValid(); }
	class ALunarPlanet* GetPlanet() const { return Planet.Get(); }

protected:
	TWeakObjectPtr<class ALunarPlanet> Planet;
	float PlanetPitch = 0.f, PlanetAuto = 0.f, VacRate = 0.f;
	int32 MapView = 0; // M: 0 first person, 1 above the area, 2 the whole Moon

	/** Called from Input Actions for movement input */
	void MoveInput(const FInputActionValue& Value);

	/** Called from Input Actions for looking input */
	void LookInput(const FInputActionValue& Value);

	/** Handles aim inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoAim(float Yaw, float Pitch);

	/** Handles move inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoMove(float Right, float Forward);

	/** Handles jump start inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoJumpStart();

	/** Handles jump end inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoJumpEnd();

protected:

	/** Set up input action bindings */
	virtual void SetupPlayerInputComponent(UInputComponent* InputComponent) override;
	

public:

	/** Returns the first person mesh **/
	USkeletalMeshComponent* GetFirstPersonMesh() const { return FirstPersonMesh; }

	/** Returns first person camera component **/
	UCameraComponent* GetFirstPersonCameraComponent() const { return FirstPersonCameraComponent; }

public:
	int32 GetTool() const { return Tool; }
	bool IsCarrying() const { return bCarry; }
	bool IsBuilding() const { return Tool >= 3; }
	bool IsDriving() const { return bDrive; }
	void EnterVehicleFor(AActor* Vehicle, class ULunarEconomySubsystem* Eco) { EnterVehicle(Vehicle, Eco); } // testy (lunar.pshot fleet)
	void LeaveVehicle(class ULunarEconomySubsystem* Eco) { ExitVehicle(Eco); }   // přesun hráče jinam (režim tvůrce, houby): vozidlo zůstane stát
	void ExitVehicleFor(class ULunarEconomySubsystem* Eco) { ExitVehicle(Eco); } // test lunar.vehtest
	uint8 GetBuildType() const { return BuildType; }
	/** Cutscéna konce hry: kamera je jinde, schová ruce a nástroj; bShowBody = je vidět astronaut (záběr přes rameno). */
	void SetCine(bool bOn, bool bShowBody);
	/** Pavučina ze Snovací věže / královny: hráč je Secs sekund zpomalený a na obrazovce má pavučinu. */
	void Webbed(float Secs);
	// Životy: 4 dílky po 25. Prach v nádrži je štít (kousnutí bere prach); bez prachu jde poškození do životů, ale postupně.
	// Pavučinová koule královny zalepí dílek a ten pak pomalu krvácí i přes štít. Výdrž: sprint (Shift), skok, máchnutí páčidlem.
	// Mysl (3 dílky) = 3 - dotyky Bellwethera, jen se zobrazuje. Na nule životů: tma a probuzení v hale (bez prachu, -20 % kreditů).
	struct FWebDot { float Left = 0.f, Rate = 0.f; };
	float HP = 100.f, HPPending = 0.f, Stamina = 100.f, NoHurtT = 99.f, StamCool = 0.f, DeathT = -1.f;
	int32 NightGlowTip = -1;   // den, kdy už padla zpráva o svítícím nočním prachu
	bool bSprint = false, bExhausted = false, bFlash = false;   // bFlash: baterka (L) – vidíš, ale pavouci vidí tebe
	UPROPERTY() class USpotLightComponent* Flash = nullptr;
	UPROPERTY() class USpotLightComponent* HeadSpot = nullptr;   // čelovka: v noci jasný kužel před hráčem
	UPROPERTY() class UStaticMeshComponent* MagnetMesh = nullptr;   // MAGNET v ruce (nástroj 6)
	float O2 = 100.f, O2Warn = 0.f, O2Lie = 0.f;   // kyslík v láhvi: venku ubývá (plná asi 6 min), v základně se doplní jen se zavřenými vchody
	float PillT = 0.f, CoffeeT = 0.f;   // CoffeeT: káva z automatu, výdrž se obnovuje 2x rychleji       // po prášcích: 30 s rozmazaný obraz a pomalejší krok
	float Battery = 100.f;   // baterka: svítí asi 90 s, dobíjí se jen v základně
	TArray<FWebDot> WebDots;
	TWeakObjectPtr<class ALunarHideSpot> HideSpot;   // úkryt, ve kterém hráč sedí (E)
	void Hurt(float Amount);
	void WebHit(float Amount, float Secs, float Slow);
	bool UseStamina(float Amount);
	void TickVitals(float Dt);
	float WebLeft() const { return WebT; }
	/** Kousnutí stráže hnízda: vyžere Frac prachu z nádrže a odhodí hráče. */
	void Bitten(float Frac, const FVector& From);
	float HurtLeft() const { return HurtT; }
	int32 GetMapView() const { return MapView; }
	/** Skákač doskočil na hledí: vrátí místo (0..2), nebo -1 (plno, řídíš, mapa). */
	int32 AttachJumper(AEnemyUnit* E);
	void DetachJumper(const AEnemyUnit* E);
	int32 JumperCount() const;
	bool JumperFree() const { return !bDrive && MapView == 0 && !bCine && JumperCount() < 3; }
	/** Skákač vysává: červené pulzování okraje obrazovky. */
	void Drained() { HurtT = FMath::Max(HurtT, 0.3f); }
	/** Strhne posledního skákače z hledí (vrátí false, když na hledí nikdo není). */
	bool TearJumper();
	/** R: zběsilé mačkání plní ukazatel; plný = rukou si přetáhneš přes hledí a smeteš všechny skákače. */
	float GetShakeBar() const { return ShakeBar; }
	bool IsSwiping() const { return SwipeT >= 0.f; }
	/** V ruce: 0 úklidový nástroj, 1 páčidlo, 2 střelná zbraň. */
	int32 GetHand() const { return Hand; }
	void TestHand(int32 NewHand) { RequestHand(NewHand); }
	/** Test: páčidlo zamrzne ve fázi švihu P (0..1: nápřah, úder, dojezd, zotavení), P < 0 = zpět normálně. */
	void TestMelee(float P);
	/** Výpad páčidlem (PMB + směr): krátká nezranitelnost, pavouk při kousnutí mine. */
	bool IsDodging() const { return IFrameT > 0.f; }
	/** Test: výpad 0 vpřed, 1 vpravo, 2 vzad; švih 0 lehký, 1 nabitý. */
	void TestLunge(int32 Kind) { StartLunge(Kind); }
	void TestSwing(bool bCharged) { StartSwing(bCharged ? 3 : 0); if (bCharged) { SwT = 0.f; Sw = ESwing::Strike; SwCharge = 1.f; } }
	FString SwingState() const { static const TCHAR* N[] = { TEXT("-"), TEXT("wind"), TEXT("charge"), TEXT("strike"), TEXT("follow"), TEXT("recover"), TEXT("bounce") }; return FString::Printf(TEXT("%s c%d t%d"), N[static_cast<int32>(Sw)], Combo, SwType); }
	float GetReload() const { return ReloadT; }
	/** Test: kus šrotu spadne na At (dopad vytáhne nejbližšího pavouka). */
	void TestThrowScrap(const FVector& At);
private:
	TWeakObjectPtr<AEnemyUnit> Jumpers[3];
	bool bCine = false;
	float WebT = 0.f, HurtT = 0.f, WalkBase = 0.f;
	float ShakeBar = 0.f, SwipeT = -1.f;
	// zbraně: v ruce 0 úklidový nástroj, 1 páčidlo, 2 střelná zbraň; přepnutí = schovat (0..0,22 s) a vytáhnout (0,22..0,45 s)
	int32 Hand = 0, HandNext = 0;
	float HandT = -1.f, GunCool = 0.f, MeleeT = 0.f, Recoil = 0.f, RamCool = 0.f;
	bool bMeleeHold = false;
	// páčidlo s váhou: nápřah (pomalý rozjezd), úder (zrychluje), zásah (zastavení obrazu), dojezd s přejetím, zotavení.
	// SwType: 0 forhend, 1 bekhend, 2 těžký třetí švih komba, 3 nabitý úder nad hlavou, 4 výpad (PMB + směr)
	enum class ESwing : uint8 { None, Wind, Charge, Strike, Follow, Recover, Bounce };
	ESwing Sw = ESwing::None;
	float SwT = 0.f, SwCharge = 0.f, LungeCool = 0.f, IFrameT = 0.f, LungeT = -1.f, ReloadT = -1.f;
	int32 Combo = 0, SwType = 0, LungeKind = 0;
	bool bSwQueued = false;
	float DustCloudCool = 0.f, ScrapCool = 0.f, ScrapT = -1.f;
	FVector ScrapP = FVector::ZeroVector, ScrapV = FVector::ZeroVector;
	UPROPERTY() UStaticMeshComponent* ScrapMesh = nullptr;
	void MakeScrapMesh();
	FVector LungeDir = FVector::ZeroVector;
	FRotator CamKick = FRotator::ZeroRotator;
	double HitStopEnd = 0.0;
	void StartSwing(int32 Type);
	void StartLunge(int32 Kind);
	void SwingHit();
	void PoseCrowbar(FVector& Loc, FRotator& Rot) const;
	UPROPERTY() UStaticMeshComponent* WeaponMesh = nullptr;
	void RequestHand(int32 NewHand);
	void TickCombat(class APlayerController* PC, class ULunarEconomySubsystem* Eco, float Dt, bool bCanAct);
	float ToolDrop() const { return Hand != 0 ? 1.f : HandT < 0.f ? 0.f : HandNext != Hand ? FMath::Min(HandT / 0.22f, 1.f) : 1.f - FMath::Clamp((HandT - 0.22f) / 0.23f, 0.f, 1.f); }
	bool bSwipeTorn = false;
	void TickShakeOff(class APlayerController* PC, float Dt);
public:
};


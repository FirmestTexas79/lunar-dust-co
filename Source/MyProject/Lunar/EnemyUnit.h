// Lunar Dust Co. - a night enemy: walks straight to the base and blows up on it.
// Plochá aréna: brouk (SM_Beetle). Kulatý Měsíc: pavouk (SM_Spider_*) chodí po povrchu koule, 8 nohou ze 3 článků
// došlapuje na zem (procedurální kroky + 2kloubové IK, bez kostry), ve dvou skupinách střídavě jako skutečný pavouk.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "EnemyUnit.generated.h"

class ADayNightDirector;
class UStaticMeshComponent;

/** Druh pavouka: obyčejný noční, královna (obří, žije v trůnu), skákač (malý, rychlý, skáče hráči na hledí a vysává ho). */
UENUM(BlueprintType)
enum class ESpiderKind : uint8 { Spider, Queen, Jumper, Lantern };   // Lantern: pavouk se světluškou, vede hordu

UCLASS()
class MYPROJECT_API AEnemyUnit : public AActor
{
	GENERATED_BODY()

public:
	AEnemyUnit();
	virtual void Tick(float DeltaSeconds) override;

	/** Call right after spawning. Goal is the base position (its Z is the floor level). */
	void Init(ADayNightDirector* InDirector, const FVector& InGoal, float InHealth, float InSpeed, double InBounty);

	/** Kulatý Měsíc: z brouka udělá pavouka (model, nohy) a chůzi vede po povrchu planety k Goal (PoleTop). */
	void InitSpider(class ALunarPlanet* InPlanet, ESpiderKind InKind = ESpiderKind::Spider);
	ESpiderKind GetKind() const { return Kind; }
	/** HORDA: pochoduje po povrchu k MarchTo (bez A*), u cíle zmizí. Když hráče uvidí, loví ho jako noční pavouk. */
	bool bMarch = false;
	FVector MarchTo = FVector::ZeroVector;
	/** Skákač sedí hráči na hledí (věže na něj nestřílí, nejde trefit). */
	bool IsAttached() const { return JState == EJump::Attached; }
	bool IsDead() const { return bDead; }
	/** Věže a zbraně: ne skákač na hledí, ne mrtvolka. */
	bool IsTargetable() const { return JState != EJump::Attached && !bDead; }
	/** Hráč skákače strhl (F): odhodí ho před sebe, chvíli leží omráčený. */
	void TearOff();

	/** Returns true if this hit killed it (and pays the bounty). */
	bool TakeHit(float Damage);

	/** Reflektor na pavouka svítí (0..1): zpomalí ho a plánování cesty se kuželům světla vyhýbá. */
	void Light(float Strength) { LitT = 0.25f; Lit = FMath::Max(Lit, Strength); }
	/** Stráž hnízda: hlídá okolí hnízda, hráče, který přijde blízko, pronásleduje a kouše (vyžere mu prach z nádrže).
	 *  Královna (bInQueen): obří, s korunou, plive pavučinu. */
	void InitGuard(class ALunarNest* N, bool bInQueen);
	bool IsQueen() const { return bQueen; }
	bool IsHunting() const { return bHunt; }
	/** Souboj s královnou běží (hráč u trůnu): HUD kreslí její lištu životů. */
	bool IsBossEngaged() const { return bQueen && bBossOn && !bDead && Health > 0.f; }
	float BossHealthFrac() const { return MaxHealth > 0.f ? FMath::Clamp(Health / MaxHealth, 0.f, 1.f) : 0.f; }
	int32 BossPhase() const { return QPhase; }
	/** Test: stav souboje (fáze, chování). */
	FString BossState() const { static const TCHAR* N[] = { TEXT("chase"), TEXT("rear"), TEXT("windup"), TEXT("charge") }; return FString::Printf(TEXT("phase=%d state=%s hp=%.0f/%.0f"), QPhase, N[static_cast<int32>(QState)], Health, MaxHealth); }
	/** Nažraný nebo ráno: vrací se do doupěte a zmizí. */
	void Retreat();
	bool IsRetreating() const { return bRetreat; }
	/** Pro testy: cíl (0 nic, 1 základna, 2 kontejner, 3 věž, 4 robot), vzdálenost k němu v m, kroky cesty. */
	FString DebugState() const { return FString::Printf(TEXT("[t%d %.0fm p%d/%d%s%s]"), static_cast<int32>(TKind), FVector::Dist(GetActorLocation(), TPos) / 100.0, PathI, Path.Num(), bRetreat ? TEXT(" R") : TEXT(""), Lit > 0.f ? TEXT(" L") : TEXT("")); }
	FVector GetMoveVel() const { return MoveVel; }
	/** Souboj zblízka: nejvýš MaxAttackers pavouků útočí naráz (mají lištu životů dole uprostřed), ostatní krouží, syčí
	 *  a občas jednorázově vyrazí. Útok je telegrafovaný: vztyčí se na předních nohách (nápřah), výpad, zotavení (bere 1,5x). */
	static constexpr int32 MaxAttackers = 3;
	static void Attackers(const UWorld* W, TArray<AEnemyUnit*>& Out);
	FString CombatName() const;
	float HealthFrac() const { return MaxHealth > 0.f ? FMath::Clamp(Health / MaxHealth, 0.f, 1.f) : 0.f; }
	bool IsWindingUp() const { return Atk == EAtk::Windup; }
	/** Šrot z magnetu dopadl poblíž: tenhle jeden pavouk se jde podívat (bez svolávání sousedů = vytažení po jednom). */
	void Lure();
	/** Slabé místo: oči (kousek nad ústy). Pistole sem dává dvojnásobek. */
	bool IsWeakSpot(const FVector& P) const;
	/** Omráčení (nabitý úder, pistole, prachová clona): přeruší nápřah, chvíli stojí. */
	void Stagger(float Secs);
	/** Stráž hnízda si všimla hráče (nebo dostala ránu); bCall = svolá sousedy do 7 m (tahání po jednom jako ve WoW). */
	void Aggro(bool bCall);
	bool IsAggro() const { return bAggro || bHunt; }
	FString MeleeState() const { static const TCHAR* N[] = { TEXT("-"), TEXT("windup"), TEXT("strike"), TEXT("gap"), TEXT("recover") }; return FString::Printf(TEXT("%s%s%s"), N[static_cast<int32>(Atk)], bToken ? TEXT("*") : TEXT(""), StunT > 0.f ? TEXT(" stun") : TEXT("")); }
	/** Snědený prach (při smrti vypadne jako pytel). */
	double Belly = 0.0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lunar")
	float Health = 40.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lunar")
	float Speed = 170.f;

	/** Base integrity lost when it reaches the base. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lunar")
	float BaseDamage = 10.f;

private:
	TWeakObjectPtr<ADayNightDirector> Director;
	FVector Goal = FVector::ZeroVector;
	double Bounty = 5.0;
	float FlashLeft = 0.f; // white hit flash
private:
	bool bBeetle = false; // SM_Beetle found: no tint, wades lower
	ESpiderKind Kind = ESpiderKind::Spider;
	// skákač: cupitá v trhaných dávkách, přikrčí se a skočí hráči na hledí; přisátý vysává prach a kredity
	enum class EJump : uint8 { Ground, Crouch, Air, Attached, Stunned, Dead };
	enum class EAtk : uint8 { None, Windup, Strike, Gap, Recover };
	// moveset podle druhu (hráč se musí přizpůsobit): Lunge = jeden dlouhý výpad (noční snovač), Triple = tři krátká rychlá
	// kousnutí (stráž hnízda), Slam = pomalý vysoký nápřah a dupnutí do kruhu kolem sebe (stráž doupěte a výš)
	enum class EMove : uint8 { Lunge, Triple, Slam };
	EMove MoveKind() const;
	int32 AtkN = 0;
	float CallT = 3.f;
	bool bCallTip = false;
	UPROPERTY() class UPointLightComponent* Bulb = nullptr;
	/** Světluška: nekouše, drží si odstup a každých 7 s (s varováním: baňka pulzuje) svolá pavouky z okolí 30 m. */
	bool TickCaller(float Dt, const FVector& Pos, const FVector& Up, bool& bHold);
	EAtk Atk = EAtk::None;
	float AtkT = 0.f, AtkCool = 0.f, Rear = 0.f, StunT = 0.f, LungeCool = 4.f, HissT = 0.f, StrikeSpd = 0.f, AggroLost = 0.f;
	float PatrolA = 0.f, PatrolSgn = 1.f, PatrolR = 0.f;
	bool bAtkHit = false, bLungeOnly = false, bToken = false, bAggro = false;
	double MeleeSeen = -10.0;
	FVector AtkDir = FVector::ForwardVector;
	FVector AtkAt = FVector::ZeroVector;   // kam hráč stál na začátku nápřahu: útok míří sem, ne za hráčem (QD)
	bool Claim();
	void Release();
	/** true = souboj zblízka řídí pohyb (TPos, bHold, SpeedMul). */
	bool TickMelee(float Dt, const FVector& Pos, const FVector& Up, class AMyProjectCharacter* Ch, bool& bHold);
	bool bDead = false;  // mrtvý skákač: chvíli leží na zádech se staženýma nohama, pak zmizí
	EJump JState = EJump::Ground;
	float JT = 0.f, JDur = 0.f, JumpCool = 2.f, BurstT = 0.f, Twitch = 0.f, DrainT = 0.f, StunFor = 0.f;
	bool bBurst = true, bThrown = false, bChasePlayer = false;
	// noční lov: pavouk hráče zahlédne / uslyší (světlo, baterka, sprint = dál, tma = jen zblízka), pronásleduje a kouše;
	// hráč za zavřenými dveřmi základny je v bezpečí (pavouk chvíli škrábe na dveře a odejde)
	bool bHunt = false;
	float HuntLost = 0.f, ScratchT = 0.f;
	bool TickHunt(float Dt, const FVector& Pos, bool& bHold);
	int32 Slot = -1;
	FVector JFrom = FVector::ZeroVector, JTo = FVector::ZeroVector;
	double StolenKr = 0.0;
	bool TickJumper(float Dt, const FVector& Pos, const FVector& Up);   // true = pohyb vyřešil sám (skok, přisátí)
	void Leap(const FVector& To, float Dur, bool bThrow);
	void Detach(bool bThrow);
	void PoseLegs(const FTransform& T, float Spread, float Lift, float Wiggle);
	// pavouk na planetě
	struct FLeg
	{
		USceneComponent* Hip = nullptr; UStaticMeshComponent* A = nullptr; UStaticMeshComponent* B = nullptr; UStaticMeshComponent* C = nullptr;
		FVector HipLocal = FVector::ZeroVector; float Yaw = 0.f, Reach = 0.f; int32 Group = 0;
		FVector Foot = FVector::ZeroVector, From = FVector::ZeroVector, To = FVector::ZeroVector; float StepT = -1.f;
	};
	TWeakObjectPtr<class ALunarPlanet> Planet;
	TArray<FLeg> Legs;
	float BaseScale = 1.f;
	FVector Ground(const FVector& P) const;   // bod na povrchu planety pod P
	void TickSpider(float Dt);

	// noční chování: cíl = nejbližší / nejbohatší na prach (kontejner, sklad, věž, robot, základna); cesta A* kolem staveb,
	// která se vyhýbá dostřelu věží a hlavně kuželům reflektorů; za chůze se pavouk kroutí (není to rovná čára)
	enum class ETarget : uint8 { None, Base, Container, Tower, Robot };
	ETarget TKind = ETarget::None;
	int32 TIndex = -1;
	TWeakObjectPtr<class ALunarTower> TTower;
	FVector TPos = FVector::ZeroVector, Home = FVector::ZeroVector, MoveVel = FVector::ZeroVector, BotLast = FVector::ZeroVector;
	TArray<FVector> Path;
	int32 PathI = 0, Bites = 0;
	float Think = 0.f, Repath = 0.f, LitT = 0.f, Lit = 0.f, ActT = 0.f, WebCool = 0.f, RetreatT = 0.f, Seed = 0.f;
	bool bRetreat = false, bGuardMode = false, bQueen = false;
	TWeakObjectPtr<class ALunarNest> GuardNest;
	float BiteCool = 0.f, WanderT = 0.f;
	bool TickGuard(float Dt, const FVector& Pos, const FVector& Up);
	// souboj s královnou: 3 fáze podle životů (66 % a 33 %), při každé ztrátě 15 % životů se vzepne (chvíli stojí, bere víc),
	// od 2. fáze rozběh (nápřah 1 s, pak sprint přes hráče) a snůška skákačů, ve 3. fázi zuří (rychlejší, častěji)
	enum class EQueen : uint8 { Chase, Rear, Windup, Charge };
	EQueen QState = EQueen::Chase;
	float MaxHealth = 0.f, QT = 0.f, QSummon = 8.f, QChargeCool = 6.f, QNextStag = 0.85f, SpeedMul = 1.f;
	int32 QPhase = 1;
	bool bBossOn = false;
	FVector QChargeDir = FVector::ForwardVector;
	UPROPERTY() class UAudioComponent* BossMusic = nullptr;
	/** True = královna se teď řídí sama (vzepnutí, nápřah, rozběh); Hold = stojí. */
	bool TickQueen(float Dt, const FVector& Pos, const FVector& Up, APawn* Me, bool& bHold);
	void BossMusicOn(bool bOn);
	// pavučinové koule královny: buď jedna velká (zalepí celý dílek života), nebo salva malých (každá kousek)
	struct FQBall { FVector P = FVector::ZeroVector, V = FVector::ZeroVector; float T = -1.f; bool bBig = false; };
	FQBall QBalls[6];
	UPROPERTY() TArray<UStaticMeshComponent*> QBallMesh;
	float QBallCool = 3.f;
	bool bQBigNext = true;
	void QueenThrow(const FVector& Mouth, APawn* Me);
	void TickQBalls(float Dt, APawn* Me);
	// pavučina letící na robota (koule + vlákno)
	UPROPERTY() UStaticMeshComponent* WebBall = nullptr;
	UPROPERTY() UStaticMeshComponent* Thread = nullptr;
	FVector WebPos = FVector::ZeroVector, WebVel = FVector::ZeroVector;
	int32 WebBot = -1;
	float WebT = -1.f;
	void ChooseTarget();
	bool PlanPath(const FVector& To);
	bool Act(float Dt, const FVector& Pos, const FVector& Up); // true = stojí u cíle (žere, kouše)
	void TickWeb(float Dt, const FVector& Mouth);
	class ALunarRobots* Robots() const;
	class ALunarBelts* Belts() const;
	void SolveLeg(FLeg& L, const FTransform& T);
};
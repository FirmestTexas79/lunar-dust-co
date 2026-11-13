// THE LAST SWEEP - co leží pod prachem (Tools/make_dig_blender.py, návrh v projektu lunar-dust-navrh-prach-magnet-vrak.md):
//   DETEKTOR: MAGNET v ruce (nástroj 6) je zároveň detektor kovu. Ukazatel v HUD a pípání zrychlují u zakopaných nálezů;
//     nad nálezem podržíš LMB a magnet ho vytáhne (osobní věci posádky, kameny se znaky, šrot, plán vylepšení magnetu).
//     V noci se občas objeví signál, který se hýbe a jde za tebou.
//   PRACH POSÁDKY: 4 bělavé hromádky (Petr, Mirek, Lenka, Tomáš); bere je jen kartáček, vysavač odmítne. Plná urna (4/4)
//     -> za úsvitu uprostřed Kráteru ticha [E] rozptýlit = konec POHŘEB (achievement 8).
//   SVÍTÍCÍ PRACH: v nádrži svítíš (vidí tě i to venku) a za úsvitu vyhasne na regolit.
//   VRAK předchozího zametače (~330 m od základny): modul se závějí ve vchodu (vysát), zkroucený plech ve dveřích přepážky
//     (magnet ho odtáhne), uvnitř datový modul ZAMETAČ 211 (terminál, složka ???), napůl funkční kyslíková stanice, „212“ na zdi.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LunarDig.generated.h"

class UStaticMeshComponent;
class UPointLightComponent;
class ALunarHUD;
class ALunarPlanet;

UCLASS()
class MYPROJECT_API ALunarDig : public AActor
{
	GENERATED_BODY()
public:
	ALunarDig();
	virtual void Tick(float Dt) override;
	static ALunarDig* Get(const UWorld* W);
	/** Detektor, urna, výzvy [E]; true = konec POHŘEB zakrývá HUD. */
	bool Draw(ALunarHUD* H);
	/** Magnet v ruce (volá postava každý snímek). bFire = LMB. true = magnet právě tahá nález nebo plech (prach nebrat). */
	bool MagnetUse(const FVector& ViewLoc, const FVector& ViewDir, bool bFire, float Dt);
	/** Kartáček nabral prach posádky v bodě At. */
	void OnAsh(const FVector& At, double Kg);
	/** Vysávání závěje ve vchodu vraku: odebrané kg (0 = nemíří na závěj). */
	double SuckDrift(const FVector& ViewLoc, const FVector& ViewDir, double Reach, double MaxKg, float Dt, FVector& Hit);
	FVector WreckAt() const { return WreckPos; }
	/** Směr vraku od středu Měsíce (hnízda se mu vyhýbají). */
	static FVector WreckDir() { return FVector(0.709, -0.387, -0.589).GetSafeNormal(); }
	/** Kolik hromádek posádky je v urně (0-4). */
	int32 UrnCount() const;
	float Signal = 0.f;
	/** Falešný signál (ALunarFear): detektor pípá u ničeho. */
	FVector FakeAt = FVector::ZeroVector; float FakeT = 0.f;
	bool IsMagnetOut() const { return bMagnet; }
	int32 EndState = 0; float EndT = 0.f; bool bTestNoEnd = false;
	void TestTeleport(int32 What);
	/** Test: hráč do bodu ve vraku (místní cm), pohled na jiný bod; bClear = pryč závěj, plech odtáhnout. */
	void TestAt(const FVector& Local, const FVector& LookLocal, bool bClear);
	FVector AshAt(int32 I) const { return AshPos[FMath::Clamp(I, 0, 3)]; }
private:
	struct FFind { FVector Pos; uint8 Kind = 0; };   // 0 věc posádky, 1 kámen se znaky, 2 šrot, 3 plán magnetu
	TArray<FFind> Finds;
	UPROPERTY() TArray<UStaticMeshComponent*> FindMesh;
	FVector AshPos[4];
	int32 AshTotal[4] = { 0, 0, 0, 0 };
	bool bInit = false, bPainted = false, bMagnet = false, bWasDark = false, bPhantom = false;
	int32 Pulling = -1, AshNear = -1;
	float ExtractT = 0.f, BeepT = 0.f, PhantomT = 0.f, PhantomCheck = 20.f, DawnT = 0.f, AshMsgT = 0.f, MagnetSeen = 0.f, O2Day = -1.f;
	FVector PhantomPos = FVector::ZeroVector;
	// vrak
	FVector WreckPos = FVector::ZeroVector;
	FTransform WreckTf;
	UPROPERTY() UStaticMeshComponent* Drift = nullptr;
	UPROPERTY() UStaticMeshComponent* Plate = nullptr;
	UPROPERTY() UStaticMeshComponent* DataMod = nullptr;
	UPROPERTY() UStaticMeshComponent* Urn = nullptr;
	UPROPERTY() UPointLightComponent* Alarm = nullptr;
	UPROPERTY() UPointLightComponent* Spark = nullptr;
	UPROPERTY() UPointLightComponent* Flood = nullptr;
	UPROPERTY() UPointLightComponent* GlowL = nullptr;
	UPROPERTY() TArray<UStaticMeshComponent*> Motes;
	double DriftKg = 30.0;
	float PlateT = -1.f, PlateHold = 0.f, SparkT = 0.f, NestCheck = 2.f;
	FString Prompt;
	ALunarPlanet* Planet() const;
	void Init();
	void BuildWreck();
	UStaticMeshComponent* Part(const TCHAR* Mesh, const FVector& Loc, const FRotator& Rot, const FVector& Scale, bool bCollide);
	FVector Gnd(const FVector& Dir, float Off) const;
	void Reward(int32 I);
	void TickBurial(float Dt, class APawn* Me);
};

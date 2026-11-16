// THE LAST SWEEP - entita č. 02: THE BELLWETHER („Něco, co slyšíš dřív, než to existuje.“). Pán Snovačů, předzvěst něčeho horšího.
// Vysoká vyhublá postava bez obličeje (místo něj díra do vesmíru), objevuje se od 3. noci. Nechodí: když se nedíváš, je o kus blíž.
//   Pozorovatel – konec dne: silueta v dálce, při každém dalším pohledu blíž; když na ni dlouho zíráš, zmizí (byla tam vůbec?).
//   Rušení – soumrak a noc: tma pomalu houstne, blikají světla, šum v obraze, zvon z různých stran, vysílačka přehrává tvé vlastní
//     zvuky z doby před pár minutami.
//   Lov – trojí zazvonění: je blízko. Přeskakuje k tobě, kdykoli se nedíváš (i při výpadku světla). Pravé zvonění je to poslední.
//   Dotyk – 1. a 2.: vezme prach a část kreditů a odejde. 3.: skrytý konec „Pohltil tě Vesmírný horor“.
// Ochrana (hráči se neříká): nouzová páka na zadní zdi haly vypne pásy, lis a roboty a přepne světla základny do ruda; kdo pak
// zůstane v základně, toho nevidí, a po chvíli odejde.
// Kreslení (rušení, výpadky, dotyk, skrytý konec, nápověda u páky) volá HUD přes Draw().
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LunarBellwether.generated.h"

class ALunarPlanet;
class ALunarHUD;
class UStaticMeshComponent;
class UPrimitiveComponent;

UCLASS()
class MYPROJECT_API ALunarBellwether : public AActor
{
	GENERATED_BODY()
public:
	ALunarBellwether();
	virtual void Tick(float Dt) override;

	static ALunarBellwether* Get(const UWorld* W);
	void Init(ALunarPlanet* InPlanet);
	/** E u nouzové páky: přepne nouzové napájení. Vrací true, když hráč mířil na páku. */
	bool UseLever(UPrimitiveComponent* Hit, const FVector& PlayerPos);
	/** Překryv přes HUD. Vrací true, když má zbytek HUDu zmizet (skrytý konec). */
	bool Draw(ALunarHUD* H);

	enum class EBell : uint8 { Idle, Observe, Disturb, Hunt, Contact, Leave, Ending, Devour };
	EBell State = EBell::Idle;
	int32 Contacts() const;
	float Distance() const { return Dist; }
	bool IsShown() const { return bShown; }
	bool IsSeen() const { return bSeen; }
	bool IsRendered() const { return Poses.IsValidIndex(Pose) && Poses[Pose] && Poses[Pose]->WasRecentlyRendered(0.3f); }
	FVector BodyLocation() const;
	FString SightBlocker() const; // test: co stojí mezi okem a obličejem
	FVector LeverLocation() const;
	FVector LeverForward() const;
	bool IsCatching() const { return State == EBell::Contact || State == EBell::Devour; }

	// testy (lunar.belltest)
	void TestStart(float Meters, const FVector& Br) { Begin(Meters, Br); }
	void TestState(EBell S) { Enter(S); }
	void TestPose(int32 P, const FVector& At, const FVector& Fw) { SetPose(P); Place(At, Fw); Show(true); }
	void TestContact() { Enter(EBell::Contact); }
	void PreviewCatch() { bPreview = true; Enter(EBell::Contact); }  // lunar.bell catch: jen chycení, bez trestu a bez konce
	void PreviewEnding() { bTestNoEnd = false; Enter(EBell::Ending); }
	void PreviewDevour() { Enter(EBell::Devour); }                   // lunar.bell devour: filmová scéna třetího chycení a po ní konec
	float DevourTime() const { return DevT; }
	/** Spis skrytého konce (rámeček, vypisovaný a rozpadající se text, zrno). Sdílí ho i ALunarMycelium. True = hráč po dočtení stiskl Enter. */
	struct FDossier { const TCHAR* Record; const TCHAR* Status; const TCHAR* Big; const TCHAR* L1; const TCHAR* L2; const TCHAR* L3; FString Footer; };
	static bool DrawDossier(ALunarHUD* H, float SX, float SY, float Tm, const FDossier& D);
	bool bPreview = false;
	bool bTestNoEnd = false;       // test: skrytý konec nepřepne úroveň ani nepozastaví hru
	bool bTestIgnoreClock = false; // test: fáze nepřepíná den a noc

private:
	TWeakObjectPtr<ALunarPlanet> Planet;
	UPROPERTY() USceneComponent* Body = nullptr;
	UPROPERTY() TArray<UStaticMeshComponent*> Poses;     // Stand, Crouch, Lean
	UPROPERTY() UStaticMeshComponent* StarsChest = nullptr;
	UPROPERTY() UStaticMeshComponent* StarsFace = nullptr;
	UPROPERTY() class UPointLightComponent* FaceLight = nullptr;  // studené světlo z díry při chycení
	UPROPERTY() class UPostProcessComponent* Gloom = nullptr; // houstnoucí tma
	UPROPERTY() USceneComponent* Lever = nullptr;
	UPROPERTY() UStaticMeshComponent* LeverPanel = nullptr;
	UPROPERTY() USceneComponent* LeverPivot = nullptr;
	UPROPERTY() class UPointLightComponent* LeverLamp = nullptr;
	UPROPERTY() class UAudioComponent* VoidLoop = nullptr;

	struct FLightRec { TWeakObjectPtr<class ULocalLightComponent> L; float I = 0.f; FLinearColor C; bool bBase = false; };
	TArray<FLightRec> Lights;
	float LightScan = 0.f;
	bool bLightsTouched = false;

	int32 Pose = 0;
	FVector Bearing = FVector::ForwardVector; // odkud přichází (tečný směr od hráče)
	float Dist = 0.f;                         // vzdálenost po povrchu od hráče [cm]
	bool bShown = false, bSeen = false, bVanish = false;
	float T = 0.f, StateT = 0.f, HopCool = 0.f, SeenT = 0.f, HiddenFor = 0.f, Dark = 0.f, Interf = 0.f, Flicker = 0.f, Blackout = 0.f,
		NextBlack = 0.f, BellT = 0.f, RadioT = 0.f, RxShow = 0.f, SafeT = 0.f, HideT = 0.f, ContactT = 0.f, StarSpin = 0.f, LeverAngle = -45.f, HintT = 0.f;
	int32 TriedDay = -1, LastDay = -100, RingsLeft = 0;
	float RingT = 0.f;
	bool bHintShown = false;
	FString Transmission;
	// chycení: zvedne tě, otočí k sobě a přitáhne k díře v obličeji (kamera mimo hráče)
	TWeakObjectPtr<class ACameraActor> CatchCam;
	FVector CatchEye, CatchF, CatchUp, CatchFace, CatchLook;
	void BeginCatch();
	void UpdateCatch();
	void EndCatch();
	double EndStart = -1.0;
	// třetí chycení: filmová scéna (průmyslová kamera, střihy, zvednutí, pozření), pak spis POHLCEN
	float DevT = -1.f, DevCutAt = 0.f;
	int32 DevShot = -1, DevCue = 0, DevFlash = -1;
	bool bDevCctv = false;
	FVector DevO, DevUp, DevF, DevR, DevP0, DevHold, DevCam, DevFace, DevLook;
	UPROPERTY() class UPointLightComponent* DevLamp = nullptr;
	UPROPERTY() class UPointLightComponent* DevIR = nullptr;
	UPROPERTY() class UPostProcessComponent* DevGrade = nullptr;
	UPROPERTY() class UAudioComponent* DevBed = nullptr;
	UPROPERTY() class UAudioComponent* DevHeart = nullptr;
	void BeginDevour();
	void UpdateDevour(float Dt);
	void EndDevour();
	void DevSetShot(int32 S);
	void DrawDevour(ALunarHUD* H, float SX, float SY);
	bool bDevourSnd = false;

	void Begin(float Meters, const FVector& InBearing);
	void Enter(EBell S);
	void SetPose(int32 P);
	void Place(const FVector& Ground, const FVector& Fw);
	void Show(bool bOn);
	bool CanSee(const FVector& Eye, const FVector& Fw) const;
	bool Hop(float NewDist, bool bJitter);
	void RingDecoy(float Vol);
	void RingTrue(float Vol);
	void Radio();
	void UpdateLights(float Dt);
	void Punish();
	void DrawEnding(ALunarHUD* H, float SX, float SY);
	class AMyProjectCharacter* Player() const;
};

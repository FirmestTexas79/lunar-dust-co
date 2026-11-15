// THE LAST SWEEP - TRAILER natočený v enginu (scénář Samuela 16. 11.): 8 záběrů po ~5 s, české titulky ve stylu QD, na konci logo.
// Pevný krok 1/30 s, každý snímek se uloží do Saved/Trailer/f_00000.png (spouštět s -benchmark -fps=30). HUD hry je vypnutý.
// Hudba a zvuky se míchají zvlášť (Tools/make_trailer.sh). Konzole: lunar.trailer [preview] [from <s>].
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LunarTrailer.generated.h"

class ALunarHUD;
class ALunarAstroPuppet;
class ACameraActor;
class AEnemyUnit;

UCLASS()
class MYPROJECT_API ALunarTrailer : public AActor
{
	GENERATED_BODY()
public:
	ALunarTrailer();
	virtual void Tick(float Dt) override;
	static ALunarTrailer* Get(const UWorld* W);
	/** true = HUD hry se nekreslí (titulky, logo, štěrbiny skříňky kreslí trailer). */
	bool Draw(ALunarHUD* H);
	void Begin(bool bPreview, float From);
	float T = 0.f;
private:
	bool bOn = false, bPreview = false;
	int32 Frame = 0, Shot = -1;
	float End = 48.5f, ShotT0 = 0.f, ShotLen = 1.f;
	bool bKneel = false;
	float PuffT = 0.f;
	FVector KneelAt = FVector::ZeroVector;
	TWeakObjectPtr<ALunarAstroPuppet> Astro;
	TWeakObjectPtr<ACameraActor> Cam;
	TArray<TWeakObjectPtr<AEnemyUnit>> Spiders;
	UPROPERTY() class UStaticMeshComponent* Rock = nullptr;
	UPROPERTY() class UStaticMeshComponent* Bell = nullptr;
	UPROPERTY() class USpotLightComponent* Lamp = nullptr;
	int32 SeenSteps[2] = { 0, 0 };
	FVector A0 = FVector::ZeroVector, Fw = FVector::ForwardVector, Rt = FVector::RightVector, Up = FVector::UpVector;   // počátek záběru a jeho osy
	void StartShot(int32 S);
	void TickShot(float Ts);
	FVector Surf(const FVector& P) const;
	void Place(const FVector& P, const FVector& Face);
	void Look(const FVector& Eye, const FVector& At, float Fov = 60.f);
	void HidePlayerFar();
	/** Směr, kterým kamera odlétá při oddálení na celý Měsíc (od základny pryč, nahoru). */
	FVector PullDir() const { return (Up * 0.8f + Fw * 0.45f + Rt * 0.4f).GetSafeNormal(); }
	/** Prach z došlapu: drobné zrnka (koule 3-6 cm), rozletí se do stran a pomalu se usadí. */
	void Dust(const FVector& At, int32 Count = 26, float Speed = 1.f);
	/** Otisk boty v prachu (tmavší ovál, zůstává). */
	void Print(const FVector& Foot);
	/** Vrstva světlého prachu (pár překrytých tenkých disků) kolem P, poloměr R. */
	void DustLayer(const FVector& P, float R);
	void Steps(bool bPrints, bool bPuff);
	void PlayerAt(const FVector& P);
};

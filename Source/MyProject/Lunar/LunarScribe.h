// THE LAST SWEEP - PÍSAŘ, polaroid, klepání na komoru a halucinace z nedostatku kyslíku.
//   PÍSAŘ (SM_Scribe, make_scribe_blender.py): od 3. noci jednou za noc levituje k hráči skrz zdi. Pouhým okem ho nevidíš
//     (bVisibleInSceneCaptureOnly) - jen na kamerách u dveří, v zrcátku v kapsli a na fotce. Za sebou nechává svítící znaky v prachu.
//     Dotek: rána a šepot v hlavě (bell_contacts). Vyfocený zamrzne a zmizí.
//   POLAROID (automat): [C] blesk a fotka na 5 s. Vyfocené znaky skládají větu (úroveň glyphs, 8 slov).
//   KLEPÁNÍ: od 3. noci jednou za noc, když jsi v základně, někdo klepe na venkovní dveře komory a hlasem Mirka nebo Petra
//     prosí o kyslík. Na kameře u vchodu stojí (jen na kameře). Otevřeš komoru = pavouci.
//   HALUCINACE: pod 20 % kyslíku HUD lže (ukazuje víc), chodí falešné zprávy a před tebou se mihne člen posádky.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LunarScribe.generated.h"

class UStaticMeshComponent;
class USceneCaptureComponent2D;
class UTextureRenderTarget2D;
class UPointLightComponent;
class UAudioComponent;
class ALunarHUD;

UCLASS()
class MYPROJECT_API ALunarScribe : public AActor
{
	GENERATED_BODY()
public:
	ALunarScribe();
	virtual void Tick(float Dt) override;
	static ALunarScribe* Get(const UWorld* W);
	/** Fotka přes HUD (nic nezakrývá). */
	bool Draw(ALunarHUD* H);   // true = konec PÍSAŘ zakrývá HUD
	/** Písař se objeví asi 25 m od bodu (test: Dist). */
	void Appear(const FVector& Near, float Dist = 2500.f);
	/** [C]: vyfotit (blesk, fotka, co je v záběru). */
	void Snap(bool bFree = false);
	void StartKnock();
	void ProbeBias(float B);
	/** Poslední snímek filmu se nevyvolá; v noci se „vyfotí sám“ (hráč zezadu, s bleskem) a ráno leží v krabici ztrát a nálezů. */
	void GhostShot(class APawn* Me);
	void RevealGhost();
	/** Nástěnka v hale (6 posledních fotek): v noci na jedné fotce přibude Písař. */
	void Haunt(int32 Slot);
	FVector BoardAt() const;
	/** Fotka I z nástěnky (pro terminál), nullptr = prázdné místo. */
	class UTexture* BoardTex(int32 I) const;
	/** FOTOALBUM: každá fotka se navíc uloží jako Saved/Photos/slotN/album_K.png + popisek album_K.txt (nástěnka drží jen 6 posledních). */
	int32 AlbumCount() const;
	FString AlbumFile(int32 I, bool bCaption) const;
	/** KONEC PÍSAŘ: po celé větě ze znaků stojí Písař v noci uprostřed Kráteru ticha. Vyfocený je na fotce Tomáš, který píše jeho rukama. */
	void StartShrine();
	/** Jak moc se rozpadá HUD (0-1): Písař blízko, klepání, kráter. */
	float HudGlitch(const class APawn* Me) const;
	/** Měsíc je koule: „nahoru“ v bodě a bod na zemi (Kráter ticha je daleko od pólu, tam neplatí Z). */
	FVector UpAt(const FVector& P) const;
	FVector OnGround(const FVector& P, float Off) const;
	bool bShrine = false, bTestNoEnd = false;
	int32 EndState = 0;   // 0 nic, 1 fotka Tomáše, 2 spis
	float EndT = 0.f;
	void LogGhost();
	void ShowSlot(int32 I) { if (Shots.IsValidIndex(I)) { Photo = Shots[I]; PhotoT = 6.f; PhotoCap = TEXT("z nástěnky"); } }
	bool bActive = false, bRetreat = false, bForced = false;   // bForced: test/konzole, i ve dne
	float Freeze = 0.f, Life = 0.f;
	FVector Pos = FVector::ZeroVector;
	float KnockT = -1.f;
	bool bPhotoScribe = false;
private:
	UPROPERTY() UStaticMeshComponent* Body = nullptr;
	UPROPERTY() TArray<UStaticMeshComponent*> Glyphs;
	TArray<float> GlyphAge;
	TArray<bool> GlyphShot;
	UPROPERTY() USceneCaptureComponent2D* Cam = nullptr;
	UPROPERTY() TArray<UTextureRenderTarget2D*> Shots;      // 6 fotek, visí na nástěnce
	UPROPERTY() TArray<UStaticMeshComponent*> Pins;
	UPROPERTY() TArray<UStaticMeshComponent*> Frames;
	UPROPERTY() TArray<class UTexture2D*> Loaded;          // fotky nástěnky načtené z pozice uložení
	int32 SavePending = -1, AlbumPending = -1;
	FString PhotoPath(int32 I) const;
	UPROPERTY() UTextureRenderTarget2D* Ghost = nullptr;      // nevyvolaná poslední fotka
	TArray<FTransform> ShotPose;
	int32 ShotN = 0, HauntDay = -1, HauntSlot = -1, GhostDay = -1, HauntFrames = 0;
	bool bWasLostOpen = false, bCamHacked = false;
	float CamHackT = 0.f;
	FTransform CamHackOld;
	void BuildBoard();
	UPROPERTY() UTextureRenderTarget2D* Photo = nullptr;
	UPROPERTY() UPointLightComponent* Flash = nullptr;
	UPROPERTY() UAudioComponent* Hum = nullptr;
	UPROPERTY() UStaticMeshComponent* Mimic = nullptr;
	UPROPERTY() UStaticMeshComponent* Hallu = nullptr;
	UPROPERTY() UStaticMeshComponent* TomasEcho = nullptr;   // jen na fotce v kráteru
	FVector LastGlyph = FVector::ZeroVector;
	float NightT = 0.f, SpawnAt = 0.f, SnapCool = 0.f, FlashT = 0.f, PhotoT = 0.f, HalluT = 8.f, HalluLife = 0.f, KnockHit = 0.f;
	int32 ScribeDay = -1, KnockDay = -1, KnockWho = 0, CaptureIn = -1;
	bool bWasNight = false;
	FString PhotoCap;
	float Ground(const FVector& P) const;
	void Vanish(bool bForNight);
	void TickScribe(float Dt, class ULunarEconomySubsystem* Eco, class APawn* Me);
	void TickKnock(float Dt, class ULunarEconomySubsystem* Eco, class APawn* Me);
	void TickHallu(float Dt, class ULunarEconomySubsystem* Eco, class AMyProjectCharacter* Me);
};

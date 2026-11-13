// THE LAST SWEEP - TRHLINA POD OBRAZCEM, KOSTKA a KODEX (Tools/make_vault_blender.py, stránky Tools/make_vault_pages.py).
//   Uprostřed obřího obrazce pod prachem je černá trhlina. [E] = sestup do jeskyně: světlík, točitá chodba dolů, klikatá chodba
//   a dóm, kde stojí KOSTKA (krychle proříznutá koulí). Měsíc se kdysi utrhl ze Země i s ní - prastará okultní technologie.
//   Ve výklencích jeskyně leží tři MODRÉ KRYSTALY. Vložené do středu dveří roztočí výstředné obruče (každá jinak rychle
//   a na jinou stranu), pak se obruče odpojí a vznesou nad podstavec jako orloj. Uvnitř: točité schody a KODEX NEKONEČNA
//   (mechanická kniha: návod, jak sestavit Mechanického Boha). Otevřením Kodexu se v prostoru otevře trhlina ze slizu
//   s chapadly a mrkajícíma očima: PRASTARÝ. Mluví telepaticky (glyfy se skládají do slov) a vysvětlí, kdo je tu skutečný netvor.
//   Stav v úrovních vault_cr (bity krystalů), vault_open, vault_elder. Test: lunar.vaulttest, konzole lunar.vault give|open|elder|reset.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LunarVault.generated.h"

class UStaticMeshComponent;
class UPointLightComponent;
class UAudioComponent;
class ALunarHUD;
class ALunarPlanet;

UCLASS()
class MYPROJECT_API ALunarVault : public AActor
{
	GENERATED_BODY()
public:
	ALunarVault();
	virtual void Tick(float Dt) override;
	static ALunarVault* Get(const UWorld* W);
	/** true = Kodex / Prastarý: zbytek HUD se nekreslí (zakrýval by řeč). */
	bool Draw(ALunarHUD* H);
	// režim tvůrce a testy
	void GiveCrystals();
	void OpenNow();
	void StartBook();
	void ResetAll();
	/** Postaví hráče na bod (cm v rámu trhliny / dómu) a otočí ho k cíli. */
	void PlaceLocal(const FVector& At, const FVector& Look, bool bChamber, float Pitch = 0.f);
	void Face(const FVector& Target, float Pitch);
	void GoHole();
	void GoDown();
	void GoDoor();
	void GoBook();
	int32 State = 0;     // 0 zavřeno, 1 otevírá se, 2 otevřeno (orloj)
	int32 Phase = 0;     // Kodex: 0 nic, 1 deska se otvírá, 2 stránky, 3 trhlina se otevírá, 4 rozhovor, 5 trhlina se zavírá
	int32 Line = 0;
	float OT = 0.f, PT = 0.f;
	bool bTest = false;
private:
	UPROPERTY() USceneComponent* Chamber = nullptr;
	UPROPERTY() UStaticMeshComponent* Hole = nullptr;
	UPROPERTY() UStaticMeshComponent* Cave = nullptr;
	UPROPERTY() UStaticMeshComponent* Shell = nullptr;
	UPROPERTY() TArray<UStaticMeshComponent*> Rings;      // 0..3 obruče, 4 střed
	UPROPERTY() TArray<UStaticMeshComponent*> Cryst;      // tři v jeskyni
	UPROPERTY() TArray<UStaticMeshComponent*> Sockets;    // tři ve středu dveří
	UPROPERTY() TArray<UPointLightComponent*> CrLights;
	UPROPERTY() UStaticMeshComponent* Book = nullptr;
	UPROPERTY() UStaticMeshComponent* Cover = nullptr;
	UPROPERTY() USceneComponent* RiftRoot = nullptr;
	UPROPERTY() UStaticMeshComponent* Rift = nullptr;
	UPROPERTY() TArray<UStaticMeshComponent*> Eyes;
	UPROPERTY() TArray<UStaticMeshComponent*> Segs;       // chapadla: 6 x 6 článků
	UPROPERTY() UPointLightComponent* RiftLight = nullptr;
	UPROPERTY() UPointLightComponent* CoreLight = nullptr;
	UPROPERTY() UPointLightComponent* RoomLight = nullptr;
	UPROPERTY() UAudioComponent* Void = nullptr;
	TArray<FTransform> DoorTf;                            // obruče ve dveřích (relativně k dómu)
	TArray<float> Blink;
	bool bBuilt = false, bLoaded = false;
	float T = 0.f, Fade = 0.f, LineT = 0.f, ClunkT = 0.f;
	int32 FadeTo = 0;   // 1 dolů, 2 nahoru
	void Build(ALunarPlanet* Pl);
	void Teleport(int32 Where);
	void Persist();
	FVector L2W(const FVector& Local, bool bChamber) const;
	void DrawPrompt(ALunarHUD* H, const FString& Text) const;
	void TickRift(float Dt, const FVector& Eye);
};

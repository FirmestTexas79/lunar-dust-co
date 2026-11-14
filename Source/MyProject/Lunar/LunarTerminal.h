// THE LAST SWEEP - počítač stanice:
//   TERMINÁL v hale (stůl s CRT monitorem vedle nástěnky): [E] otevře textový terminál přes celou obrazovku, píšou se příkazy
//     (POMOC, STAV, POSADKA, ZAZNAM <jméno>, KAMERY, DVERE [ZAVRIT], ZAPIS <text>, SMAZ, KONEC). Záznamy posádky se odemykají
//     nalezenými věcmi ze Ztrát a nálezů. Od 3. dne se občas připojí „UŽIVATEL ???“ a píše s tebou.
//   NÁVOD PRVNÍ NOCI: krátké hlášky systému stanice (dveře, komora, kyslík, pavouci, úkryty, terminál).
//   NOČNÍ STATISTIKA pro ranní protokol směny (HUD): výpadek, otevřené dveře, klepání, Písař, fotky, zranění.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LunarTerminal.generated.h"

class UStaticMeshComponent;
class ALunarHUD;

UCLASS()
class MYPROJECT_API ALunarTerminal : public AActor
{
	GENERATED_BODY()
public:
	ALunarTerminal();
	virtual void Tick(float Dt) override;
	static ALunarTerminal* Get(const UWorld* W);
	/** Terminál přes celou obrazovku (true = zakrývá HUD), jinak jen výzva [E]. */
	bool Draw(ALunarHUD* H);
	void Open();
	void Close();
	void Submit(const FString& Cmd);
	bool bOpen = false;
	/** Ranní protokol: řádky navíc k noční účtence (text, true = anomálie rudě). */
	TArray<TPair<FString, bool>> ReportLines;
	int32 ReportDay = 0;
	/** Test: připojí se UŽIVATEL ??? hned. */
	void GhostNow();
	/** Test: otevře složku (a v ní ikonu); -1 = zpět na plochu. */
	void TestOpen(int32 F, int32 Icon) { View = 0; Folder = -1; Sel = 0; if (F >= 0) { Enter(F); } if (Icon >= 0) { Enter(Icon); } }
private:
	UPROPERTY() TArray<UStaticMeshComponent*> Parts;
	UPROPERTY() UStaticMeshComponent* Screen = nullptr;
	FVector Front = FVector::ZeroVector;
	TArray<FString> Lines;          // vypsané řádky
	TArray<FString> Queue;          // řádky, které se teprve „tisknou“
	FString Typing, Input;
	float TypeAcc = 0.f, OpenT = 0.f, GhostT = -1.f, GhostTypeT = 0.f, CamT = 0.f;
	int32 Cmds = 0, GhostStep = 0, GhostLine = -1;
	FString GhostMsg, GhostInput, ViewTitle;
	int32 Folder = -1, View = 0, Sel = 0, Hover = -1, PendingIcon = -1;   // View: 0 plocha/složka, 1 výpis, 2 nová poznámka, 3 fotky
	float TransT = -1.f, GhostAuto = 0.f;
	int32 AlbumPage = 0;
	UPROPERTY() TMap<int32, class UTexture2D*> AlbumTex;   // fotoalbum: načtené fotky (index -> textura, nullptr = soubor chybí)
	TMap<int32, FString> AlbumCap;
	bool bMail = false;
	TArray<FString> Archive;   // protokoly směn (tato hra)
	int32 Desk() const;
	void Go(int32 Icon);
	void Enter(int32 Icon);
	bool bBuilt = false;
	// návod a noc
	float TutT = 0.f; int32 TutStep = -1;
	bool bWasNight = false, bScribeSeen = false, bKnock = false, bOutage = false;
	double Dust0 = 0.0; int32 Film0 = 0, Opened0 = 0; float DoorOpenS = 0.f, MinHP = 100.f;
	void Build();
	void Say(const FString& L)   // dlouhé řádky zalomit po slovech (~96 znaků)
	{
		if (L.Len() <= 96) { Queue.Add(L); return; }
		TArray<FString> Ws; L.ParseIntoArray(Ws, TEXT(" ")); FString Ln;
		for (const FString& W : Ws) { if (Ln.Len() + W.Len() > 95) { Queue.Add(Ln); Ln = TEXT("  "); } Ln += W + TEXT(" "); }
		Queue.Add(Ln);
	}
	void TickNight(float Dt, class ULunarEconomySubsystem* Eco, class AMyProjectCharacter* Me);
};

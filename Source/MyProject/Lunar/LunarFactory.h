// Lunar Dust Co. - the factory: buildings on a 1 m grid the player places from the hotbar (slots 4-6, bought with B).
// Belt: moves one item per cell toward its direction. Press: takes dust bags from belts pointing into it and puts a brick
// (worth more than its dust) on the belt in front of it. Sell pad: sells whatever a belt brings in. A drone terminal with a
// belt leading away from it packs the dust of its drones into bags on that belt instead of selling it right away.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LunarFactory.generated.h"

class UStaticMeshComponent;
class UMaterialInstanceDynamic;
class ADroneTerminal;

UENUM()
enum class EFab : uint8 { None, Belt, Press, Seller };

USTRUCT()
struct FFabCell
{
	GENERATED_BODY()
	EFab Type = EFab::None;
	uint8 Dir = 0;          // 0 +X, 1 +Y, 2 -X, 3 -Y
	float Z = 0.f;          // ground height of the cell
	int8 Item = -1;         // belt: -1 empty, 0 dust bag, 1 brick, 2 canister (1 kg)
	float Prog = 0.f;       // belt: 0..1 along the cell
	float Buffer = 0.f;     // press: dust inside
	float Timer = 0.f;      // press: pressing time
	uint8 Curve = 0;        // belt: 0 straight, 1 turns left, 2 turns right (a feeder enters from the side)
	uint8 Feed = 0;         // belt: direction the item enters with when Curve != 0
	float Age = 99.f;       // seconds since built; below BuildTime the model grows from nothing
	UPROPERTY() UStaticMeshComponent* Mesh = nullptr;
	UPROPERTY() UStaticMeshComponent* ItemMesh = nullptr;
};

UCLASS()
class MYPROJECT_API ALunarFactory : public AActor
{
	GENERATED_BODY()
public:
	ALunarFactory();
	virtual void Tick(float DeltaSeconds) override;

	static constexpr double CellSize = 100.0;
	static constexpr double BagDust = 5.0;      // one bag on a belt
	static constexpr double BrickDust = 50.0;   // dust pressed into one brick
	static constexpr double BrickValue = 100.0; // credits for a brick (2x its dust)
	static constexpr float BeltTime = 0.5f;     // seconds per cell
	static constexpr float PressTime = 6.f;
	static constexpr float BuildTime = 0.9f;    // materialize animation
	static double Cost(EFab Type);
	static FText NameOf(EFab Type);
	static FIntPoint CellOf(const FVector& World) { return FIntPoint(FMath::FloorToInt(World.X / CellSize), FMath::FloorToInt(World.Y / CellSize)); }
	static FIntPoint DirVec(uint8 Dir) { static const FIntPoint D[4] = { {1, 0}, {0, 1}, {-1, 0}, {0, -1} }; return D[Dir & 3]; }
	FVector CenterOf(const FIntPoint& C, float Z) const { return FVector((C.X + 0.5) * CellSize, (C.Y + 0.5) * CellSize, Z); }

	bool IsFree(const FIntPoint& C) const { return !Cells.Contains(C); }
	bool Place(EFab Type, const FIntPoint& C, uint8 Dir, float Z, bool bAnimate = false);
	EFab Remove(const FIntPoint& C);
	const TMap<FIntPoint, FFabCell>& GetCells() const { return Cells; }

	/** Drones of this terminal deliver to the belt at C instead of the terminal. Unlink with Unlink. */
	void Link(ADroneTerminal* Terminal, const FIntPoint& C);
	void Unlink(ADroneTerminal* Terminal);
	bool IsBelt(const FIntPoint& C) const { const FFabCell* X = Cells.Find(C); return X && X->Type == EFab::Belt; }
	/** The belt the terminal's drones deliver to (set with Link and still standing). */
	bool LinkOf(ADroneTerminal* Terminal, FIntPoint& Out) const;
	/** Where drones/robots of the terminal drop the dust: the linked belt or the terminal itself. */
	FVector DropPoint(ADroneTerminal* Terminal) const;

	/** A drone brought dust to the terminal. True if the terminal has a belt leading away (the dust goes on it as bags). */
	bool TerminalInput(ADroneTerminal* Terminal, double Dust);

	/** Stanice přijímající prach z pásů: pás mířící do buňky C jí předá zboží (kg). */
	void AddSink(const FIntPoint& C, class ALunarStation* S) { Sinks.Add(C, S); UE_LOG(LogTemp, Display, TEXT("Lunar: sink at %d,%d"), C.X, C.Y); }
	/** Hráč položil kanystr (1 kg) na pás v buňce C; false když tam pás není nebo je obsazený. */
	bool PutCanister(const FIntPoint& C) { return Offer(C, 2); }

	/** Build mode preview: Type None hides it. */
	void ShowGhost(EFab Type, const FIntPoint& C, uint8 Dir, float Z, bool bValid);

private:
	UPROPERTY()
	TMap<FIntPoint, FFabCell> Cells;
	TMap<TWeakObjectPtr<ADroneTerminal>, double> Stored; // dust waiting in terminals for a free belt
	TMap<FIntPoint, TWeakObjectPtr<class ALunarStation>> Sinks;
	TMap<TWeakObjectPtr<ADroneTerminal>, FIntPoint> Links; // terminal -> belt its drones deliver to
	/** The belt a terminal puts bags on: its link, else a belt next to it pointing away. */
	bool OutCell(ADroneTerminal* Terminal, FIntPoint& Out) const;
	/** Blue spheres that fly into a new building while it grows. */
	struct FSpark { UStaticMeshComponent* C; FVector From, To; float T; };
	TArray<FSpark> Sparks;
	UPROPERTY()
	UStaticMeshComponent* GhostArrow; // direction arrow above the ghost
	UPROPERTY()
	UStaticMeshComponent* Ghost;
	UPROPERTY()
	UMaterialInstanceDynamic* GhostOk;
	UPROPERTY()
	UMaterialInstanceDynamic* GhostBad;
	EFab GhostType = EFab::None;

	/** Straight or curved model of the belt at C, depending on which neighbour feeds it. */
	void RefreshCurve(const FIntPoint& C);
	UStaticMesh* MeshOf(EFab Type) const;
	UStaticMesh* ItemMeshOf(int8 Item) const;
	void UpdateItem(const FIntPoint& C, FFabCell& Cell);
	/** Puts an item on the belt at C if it is free. */
	bool Offer(const FIntPoint& C, int8 Item);
	void Sold(double Credits, double Dust);
};

// Lunar Dust Co. - uklízecí roboti na planetě. Každý patří k jednomu prachovému kontejneru: kolem něj jezdí po spirále, vysává prach,
// a když má plno, odveze ho do kontejneru (odtud jde pásem do základny). Kupují se v menu Stavět (Robot) kliknutím na kontejner.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LunarRobots.generated.h"

class ALunarPlanet;
class ALunarBelts;
class UStaticMeshComponent;

namespace LunarRobot
{
	constexpr double Price = 2500.0;  // kreditů za prvního robota, každý další o 7 % dražší (s autem doklidí Měsíc, viz Tools/economy_sim.py)
	inline double PriceFor(int32 Owned) { return FMath::RoundToDouble(Price * FMath::Pow(1.07, Owned) / 50.0) * 50.0; }
	constexpr double Cap = 15.0;      // kg v robotu
	constexpr float Speed = 280.f;    // cm/s
	constexpr float Width = 180.f;    // šířka sání v cm
	constexpr float Spacing = 160.f;  // rozestup závitů spirály (o kus menší než záběr)
	constexpr float RMin = 250.f, RMax = 3000.f; // spirála od 2,5 m do 30 m od kontejneru (základ)
	constexpr int32 ReachMax = 5;                // vylepšení dosahu: každá úroveň +10 m, tedy až 80 m
	inline float Reach(int32 Level) { return RMax + 1000.f * Level; }
	inline int32 ReachCost(int32 Level) { return FMath::RoundToInt(3000.0 * FMath::Pow(2.5, Level)); } // 3000, 7500, 18750, ...
}

UCLASS()
class MYPROJECT_API ALunarRobots : public AActor
{
	GENERATED_BODY()
public:
	ALunarRobots();
	virtual void Tick(float Dt) override;

	TWeakObjectPtr<ALunarPlanet> Planet;
	TWeakObjectPtr<ALunarBelts> Belts;

	/** Nový robot u kontejneru na pozici Home (Theta = kde ve spirále začne). */
	void Add(const FVector& Home, float Theta = 0.f);
	void Export(TArray<FVector>& OutHome, TArray<float>& OutTheta) const;
	int32 Count() const { return Bots.Num(); }
	/** Všichni roboti hráče (v provozu + v inventáři): podle nich roste cena dalšího. */
	static int32 Owned(const UWorld* W, int32 Stock);
	int32 CountAt(const FVector& Home) const;
	/** Odebere roboty od kontejneru na Home (Max = kolik, -1 = všechny). Vrátí počet; jejich náklad přičte do OutKg. */
	int32 RemoveAt(const FVector& Home, int32 Max, double& OutKg);
	/** Robot, na kterého hráč míří (do MaxDist cm, v kuželu kolem pohledu), nebo -1. */
	int32 Aimed(const FVector& From, const FVector& Dir, float MaxDist) const;
	/** Sebere robota (zmizí); vrátí jeho náklad v kg. */
	double Pick(int32 Index);
	FString Debug(int32 I) const { if (!Bots.IsValidIndex(I)) { return FString(); } const FBot& B = Bots[I]; return FString::Printf(TEXT("[st=%d path=%d/%d blk=%d]"), static_cast<int32>(B.State), B.PathI, B.Path.Num(), Blocked(B.Pos) ? 1 : 0); }
	FVector BotPos(int32 Index) const { return Bots.IsValidIndex(Index) ? Bots[Index].Pos : FVector::ZeroVector; }
	double BotKg(int32 Index) const { return Bots.IsValidIndex(Index) ? Bots[Index].Kg : 0.0; }
	/** Noc: pavučina pavouka robota omráčí (stojí, jiskří, je zabalený v pavučině). */
	void Stun(int32 Index, float Secs);
	bool IsStunned(int32 Index) const { return Bots.IsValidIndex(Index) && Bots[Index].Stun > 0.f; }
	/** E na zapředeného robota (do 3,5 m): strhne pavučinu, robot jede dál. */
	/** Zapředený robot do R od P (výzva [E] nad ním). */
	bool StunnedNear(const FVector& P, float R, FVector& Out) const;
	bool Unweb(const FVector& From, const FVector& Dir) { const int32 I = Aimed(From, Dir, 350.f); if (!IsStunned(I)) { return false; } Bots[I].Stun = 0.001f; return true; }
	/** Pavouk žere náklad omráčeného robota; vrátí snědené kg. */
	double EatBot(int32 Index, double Kg) { if (!Bots.IsValidIndex(Index)) { return 0.0; } const double Ok = FMath::Clamp(Kg, 0.0, Bots[Index].Kg); Bots[Index].Kg -= Ok; return Ok; }

private:
	enum class EState : uint8 { Sweep, Return, Back, Idle };
	struct FBot
	{
		FVector Home, Pos, Fwd;
		float Theta = 0.f, Wait = 0.f, Stun = 0.f, Spark = 0.f;
		UStaticMeshComponent* Cocoon = nullptr; // pavučina kolem omráčeného robota
		double Kg = 0.0, Carry = 0.0, PassKg = 0.0;
		EState State = EState::Sweep;
		TArray<FVector> Path; int32 PathI = 0; FVector PathGoal = FVector::ZeroVector; float Repath = 0.f; // cesta z A* (body na povrchu)
		UStaticMeshComponent* Mesh = nullptr;
		class UAudioComponent* Servo = nullptr;
		class UAudioComponent* Suck = nullptr;
	};
	TArray<FBot> Bots;
	FVector Spiral(const FBot& B, float Theta) const;
	FVector StepTo(const FVector& From, const FVector& To, float Dist) const;
	/** Je bod obsazený? Budova základny, pás (ne kontejner) nebo pevná věc (stanice, garáž, depo, lis). */
	bool Blocked(const FVector& P) const;
	/** Krok k cíli po cestě z A* (mřížka 50 cm v tečné rovině); když je cíl zablokovaný (kontejner), dojede k nejbližšímu volnému místu. */
	FVector Move(FBot& B, const FVector& To, float Dist) const;
	bool FindPath(const FVector& From, const FVector& To, TArray<FVector>& Out) const;
	FVector UpAt(const FVector& P) const;
};

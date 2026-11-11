// Lunar Dust Co. - what is stored between game sessions (one slot, see ULunarEconomySubsystem::SaveToSlot).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "LunarSaveGame.generated.h"

/** Věž noční obrany (ALunarTower). */
USTRUCT()
struct FLunarTowerSave
{
	GENERATED_BODY()
	UPROPERTY() uint8 Kind = 0;
	UPROPERTY() FVector Pos = FVector::ZeroVector;
	UPROPERTY() float Yaw = 0.f;
	UPROPERTY() int32 Level = 0;
	UPROPERTY() float Health = -1.f;
	UPROPERTY() double Ammo = 0.0;
	UPROPERTY() double Bricks = 0.0;
};

/** Pavoučí hnízdo (ALunarNest): kde je, úroveň, semínko rozvržení a životy staveb. */
USTRUCT()
struct FLunarNestSave
{
	GENERATED_BODY()
	UPROPERTY() FVector Dir = FVector::UpVector;
	UPROPERTY() int32 Tier = 1;
	UPROPERTY() int32 Seed = 0;
	UPROPERTY() int32 Age = 0;
	UPROPERTY() bool bCleared = false;
	UPROPERTY() TArray<float> HP;
};

UCLASS()
class MYPROJECT_API ULunarSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY() double Credits = 0.0;
	UPROPERTY() double Inventory = 0.0;
	UPROPERTY() int32 CapLevel = 0; // celkový upgrade kapacity
	UPROPERTY() int32 RobotReachLevel = 0; // dosah robotů
	UPROPERTY() int32 RobotStock = 0;      // sebraní roboti v inventáři (položí se zdarma)
	UPROPERTY() int32 FinaleStage = 0;     // konec hry: 1 = auto dopadlo
	UPROPERTY() int32 ActiveTool = 0;
	UPROPERTY() double MachineKg = 0.0;
	UPROPERTY() TArray<int32> ToolLevel;
	UPROPERTY() TArray<uint8> ToolOwned;
	UPROPERTY() TArray<double> ToolKg;
	UPROPERTY() TArray<FVector> BeltPos;   // kusy pásů na planetě
	UPROPERTY() TArray<FVector> BeltDir;
	UPROPERTY() TArray<int32> BeltCurve;
	UPROPERTY() TArray<float> BeltStore;   // prach v kontejnerech (u ostatních kusů 0)
	UPROPERTY() TArray<uint8> Dust;        // stav prachu planety (bit na políčko, zlib)
	UPROPERTY() TArray<int32> Slots;       // nástroje u sebe (slot 1, slot 2)
	UPROPERTY() bool bVehicleOwned = false;
	UPROPERTY() bool bVeh2Owned = false;
	UPROPERTY() int32 VehType = 0;
	UPROPERTY() TArray<int32> VehLevel;
	UPROPERTY() double VehicleKg = 0.0;
	UPROPERTY() bool bVehPlaced = false;
	UPROPERTY() FVector VehPos = FVector::ZeroVector;
	UPROPERTY() FQuat VehRot = FQuat::Identity;
	UPROPERTY() TArray<FVector> RobotHome; // roboti: kontejner, ke kterému patří
	UPROPERTY() TArray<float> RobotTheta;  // a kde jsou ve spirále
	UPROPERTY() TArray<FLunarTowerSave> Towers; // noční obrana
	UPROPERTY() int32 Chitin = 0;
	UPROPERTY() TArray<FLunarNestSave> Nests;  // prázdné = starší save: hnízda se vygenerují
	UPROPERTY() bool bQueenSlain = false;
	UPROPERTY() TMap<FName, int32> Levels;
	UPROPERTY() FDateTime SavedAt; // for the income earned while the game was closed
	UPROPERTY() int32 UnlockedTier = 0; // highest skill tree layer opened (0 = Layer I)
	UPROPERTY() double DeliveredDust = 0.0;
	UPROPERTY() int32 Day = 1;
	UPROPERTY() TArray<FVector> Terminals; // drone terminals placed by the player
	UPROPERTY() TArray<int32> TerminalDrones; // drones assigned to each of them
	UPROPERTY() TArray<FIntVector> Factory;   // belts/presses/sell pads: cell X, Y and type * 4 + direction
	UPROPERTY() TArray<float> FactoryZ;
	UPROPERTY() TArray<int32> Stock;           // bought belts / factories / sell pads in the inventory
	UPROPERTY() TArray<FIntVector> TerminalLinks; // terminal index (Z) -> belt cell (X, Y) its drones deliver to
	UPROPERTY() TArray<FString> UnlockedZones; // by ZoneName; dust stock of a zone is not saved, it refills on load
};
// lunar.shot X Y Z Yaw Pitch [X Y Z Yaw Pitch ...]: dev tool, teleports the player (absolute world coords) and takes a HighResShot at each pose.
// Run offscreen: UnrealEditor-Cmd ... -game -RenderOffscreen -ExecCmds="lunar.shot ...". Screenshots land in Saved/Screenshots.
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "TimerManager.h"
#include "HAL/IConsoleManager.h"

static FAutoConsoleCommandWithWorldAndArgs GShot(TEXT("lunar.shot"), TEXT("Teleport + HighResShot: X Y Z Yaw Pitch ..."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* W)
	{
		static TArray<FVector> Pos; static TArray<FRotator> Rot; static int32 Idx; static FTimerHandle H;
		Pos.Reset(); Rot.Reset(); Idx = 0;
		for (int32 I = 0; I + 4 < Args.Num(); I += 5)
		{
			Pos.Add(FVector(FCString::Atod(*Args[I]), FCString::Atod(*Args[I + 1]), FCString::Atod(*Args[I + 2])));
			Rot.Add(FRotator(FCString::Atod(*Args[I + 4]), FCString::Atod(*Args[I + 3]), 0.0));
		}
		W->GetTimerManager().SetTimer(H, FTimerDelegate::CreateLambda([W]()
		{
			APlayerController* PC = W->GetFirstPlayerController();
			if (!PC || !PC->GetPawn()) { return; }
			if (Idx >= Pos.Num()) { FPlatformMisc::RequestExit(false); return; }
			PC->GetPawn()->TeleportTo(Pos[Idx], Rot[Idx]);
			PC->SetControlRotation(Rot[Idx]);
			GEngine->Exec(W, *FString::Printf(TEXT("HighResShot 1280x720 filename=shot%d"), Idx));
			++Idx;
		}), 4.f, true, 15.f);
	}));

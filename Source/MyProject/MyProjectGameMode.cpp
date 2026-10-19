// Copyright Epic Games, Inc. All Rights Reserved.

#include "MyProjectGameMode.h"
#include "Lunar/LunarHUD.h"

AMyProjectGameMode::AMyProjectGameMode()
{
	HUDClass = ALunarHUD::StaticClass();
}

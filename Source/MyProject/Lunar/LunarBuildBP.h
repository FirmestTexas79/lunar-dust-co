// THE LAST SWEEP - postaví grafy Blueprintů z kódu (uzly a spoje), aby byly v editoru vidět a šly upravovat ručně.
// Spuštění: UnrealEditor-Cmd.exe MyProject.uproject -run=LunarBuildBP   (editor zavřený; původní .uasset se zálohuje do Saved/BPBackup)
#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "LunarBuildBP.generated.h"

UCLASS()
class ULunarBuildBPCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:
	virtual int32 Main(const FString& Params) override;
};

#include "Lunar/LunarBuildBP.h"

#if WITH_EDITOR
#include "Lunar/EventDirector.h"
#include "Engine/Blueprint.h"
#include "Engine/BlueprintGeneratedClass.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "EdGraphSchema_K2.h"
#include "EdGraphNode_Comment.h"
#include "K2Node_Event.h"
#include "K2Node_CallFunction.h"
#include "K2Node_SwitchEnum.h"
#include "K2Node_VariableGet.h"
#include "Kismet/KismetSystemLibrary.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "UObject/SavePackage.h"
#include "UObject/Package.h"
#include "HAL/FileManager.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Misc/DateTime.h"

namespace LunarBP
{
	int32 Errors = 0;

	UEdGraphPin* Pin(UEdGraphNode* N, const TCHAR* Name)
	{
		if (!N) { return nullptr; }
		if (UEdGraphPin* P = N->FindPin(FName(Name))) { return P; }
		for (UEdGraphPin* P : N->Pins) { if (P->PinFriendlyName.ToString() == Name) { return P; } }
		UE_LOG(LogTemp, Error, TEXT("LunarBuildBP: uzel %s nemá pin %s"), *N->GetNodeTitle(ENodeTitleType::ListView).ToString(), Name);
		++Errors;
		return nullptr;
	}

	void Link(UEdGraphPin* A, UEdGraphPin* B)
	{
		if (!A || !B) { ++Errors; return; }
		if (!GetDefault<UEdGraphSchema_K2>()->TryCreateConnection(A, B))
		{
			UE_LOG(LogTemp, Error, TEXT("LunarBuildBP: nejde spojit %s -> %s"), *A->PinName.ToString(), *B->PinName.ToString());
			++Errors;
		}
	}

	void Default(UEdGraphPin* P, const TCHAR* Value) { if (P) { GetDefault<UEdGraphSchema_K2>()->TrySetDefaultValue(*P, Value); } }

	template <class T> T* Place(UEdGraph* G, int32 X, int32 Y, TFunctionRef<void(T*)> Setup)
	{
		FGraphNodeCreator<T> C(*G);
		T* N = C.CreateNode();
		N->NodePosX = X; N->NodePosY = Y;
		Setup(N);
		C.Finalize();
		return N;
	}

	UK2Node_Event* Event(UEdGraph* G, UClass* Cls, FName Fn, int32 X, int32 Y)
	{
		return Place<UK2Node_Event>(G, X, Y, [&](UK2Node_Event* N) { N->EventReference.SetExternalMember(Fn, Cls); N->bOverrideFunction = true; });
	}

	UK2Node_CallFunction* Call(UEdGraph* G, UClass* Cls, FName Fn, int32 X, int32 Y)
	{
		UFunction* F = Cls->FindFunctionByName(Fn);
		if (!F) { UE_LOG(LogTemp, Error, TEXT("LunarBuildBP: funkce %s neexistuje"), *Fn.ToString()); ++Errors; }
		return Place<UK2Node_CallFunction>(G, X, Y, [&](UK2Node_CallFunction* N) { N->SetFromFunction(F); });
	}

	UK2Node_VariableGet* Get(UEdGraph* G, FName Var, int32 X, int32 Y)
	{
		return Place<UK2Node_VariableGet>(G, X, Y, [&](UK2Node_VariableGet* N) { N->VariableReference.SetSelfMember(Var); });
	}

	UK2Node_SwitchEnum* Switch(UEdGraph* G, UEnum* E, int32 X, int32 Y)
	{
		return Place<UK2Node_SwitchEnum>(G, X, Y, [&](UK2Node_SwitchEnum* N) { N->SetEnum(E); });
	}

	void Comment(UEdGraph* G, const TCHAR* Text, int32 X, int32 Y, int32 W, int32 H)
	{
		Place<UEdGraphNode_Comment>(G, X, Y, [&](UEdGraphNode_Comment* N) { N->NodeComment = Text; N->NodeWidth = W; N->NodeHeight = H; });
	}

	/** Načte Blueprint (nebo ho vytvoří), zálohuje ho a vrátí prázdný EventGraph. */
	UEdGraph* Fresh(const TCHAR* Path, UClass* Parent, UBlueprint*& OutBP)
	{
		const FString Name = FPackageName::GetLongPackageAssetName(Path);
		OutBP = LoadObject<UBlueprint>(nullptr, *FString::Printf(TEXT("%s.%s"), Path, *Name));
		if (OutBP)
		{
			const FString File = FPackageName::LongPackageNameToFilename(Path, FPackageName::GetAssetPackageExtension());
			const FString Bak = FPaths::ProjectSavedDir() / TEXT("BPBackup") / FString::Printf(TEXT("%s_%s.uasset"), *Name, *FDateTime::Now().ToString());
			IFileManager::Get().Copy(*Bak, *File);
			UE_LOG(LogTemp, Display, TEXT("LunarBuildBP: %s zálohován do %s"), *Name, *Bak);
		}
		else
		{
			UPackage* Pkg = CreatePackage(Path);
			OutBP = FKismetEditorUtilities::CreateBlueprint(Parent, Pkg, FName(*Name), BPTYPE_Normal, UBlueprint::StaticClass(), UBlueprintGeneratedClass::StaticClass());
			FAssetRegistryModule::AssetCreated(OutBP);
		}
		UEdGraph* G = FBlueprintEditorUtils::FindEventGraph(OutBP);
		for (UEdGraphNode* N : TArray<UEdGraphNode*>(G->Nodes)) { FBlueprintEditorUtils::RemoveNode(OutBP, N, true); }
		return G;
	}

	bool Finish(UBlueprint* BP)
	{
		FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
		FKismetEditorUtilities::CompileBlueprint(BP);
		if (BP->Status == BS_Error) { UE_LOG(LogTemp, Error, TEXT("LunarBuildBP: %s se nepřeložil"), *BP->GetName()); ++Errors; return false; }
		UPackage* Pkg = BP->GetOutermost();
		FSavePackageArgs Args;
		Args.TopLevelFlags = RF_Public | RF_Standalone;
		const bool bOk = UPackage::SavePackage(Pkg, BP, *FPackageName::LongPackageNameToFilename(Pkg->GetName(), FPackageName::GetAssetPackageExtension()), Args);
		UE_LOG(LogTemp, Display, TEXT("LunarBuildBP: %s uložen: %s"), *BP->GetName(), bOk ? TEXT("ano") : TEXT("NE"));
		return bOk;
	}

	// BP_EventDirector: C++ vybere událost a hlídá čas, graf rozhoduje, co se při ní stane
	void EventDirector()
	{
		UBlueprint* BP = nullptr;
		UEdGraph* G = Fresh(TEXT("/Game/Blueprints/BP_EventDirector"), AEventDirector::StaticClass(), BP);
		UClass* C = AEventDirector::StaticClass();

		Comment(G, TEXT("Začátek události: C++ (AEventDirector) ji náhodně vybere a pošle sem typ, zprávu a délku. Switch rozhodne, co se ukáže na obloze."), -60, -320, 1500, 790);
		UK2Node_Event* Start = Event(G, C, TEXT("OnEventStarted"), 0, 0);
		UK2Node_SwitchEnum* Sw = Switch(G, StaticEnum<ELunarEvent>(), 360, 0);
		Link(Pin(Start, TEXT("then")), Pin(Sw, TEXT("execute")));
		Link(Pin(Start, TEXT("Type")), Sw->GetSelectionPin());

		// hvězdný déšť: hustota z proměnné StarDensity (dá se měnit v Class Defaults)
		UK2Node_CallFunction* Stars = Call(G, C, TEXT("StartStarShower"), 760, -20);
		UK2Node_VariableGet* Density = Get(G, TEXT("StarDensity"), 520, 140);
		Link(Pin(Sw, TEXT("StarShower")), Pin(Stars, TEXT("execute")));
		Link(Pin(Start, TEXT("Duration")), Pin(Stars, TEXT("Duration")));
		Link(Pin(Density, TEXT("StarDensity")), Pin(Stars, TEXT("Density")));

		// déšť meteoritů: chvíli varování (Delay), pak kameny
		UK2Node_CallFunction* Wait = Call(G, UKismetSystemLibrary::StaticClass(), TEXT("Delay"), 760, 240);
		Default(Pin(Wait, TEXT("Duration")), TEXT("1.5"));
		UK2Node_CallFunction* Meteors = Call(G, C, TEXT("StartMeteorShower"), 1060, 240);
		UK2Node_VariableGet* Count = Get(G, TEXT("MeteorCount"), 820, 400);
		Link(Pin(Sw, TEXT("MeteorShower")), Pin(Wait, TEXT("execute")));
		Link(Pin(Wait, TEXT("then")), Pin(Meteors, TEXT("execute")));
		Link(Pin(Count, TEXT("MeteorCount")), Pin(Meteors, TEXT("Count")));
		Link(Pin(Start, TEXT("Duration")), Pin(Meteors, TEXT("Duration")));

		// sluneční bouře: prachová bouře se sílou StormIntensity
		UK2Node_CallFunction* Storm = Call(G, C, TEXT("StartDustStorm"), 760, -240);
		UK2Node_VariableGet* Power = Get(G, TEXT("StormIntensity"), 520, -120);
		Link(Pin(Sw, TEXT("SolarStorm")), Pin(Storm, TEXT("execute")));
		Link(Pin(Start, TEXT("Duration")), Pin(Storm, TEXT("Duration")));
		Link(Pin(Power, TEXT("StormIntensity")), Pin(Storm, TEXT("Intensity")));

		Comment(G, TEXT("Konec události: hvězdný déšť i prachová bouře se pozvolna zastaví."), -60, 560, 1000, 420);
		UK2Node_Event* End = Event(G, C, TEXT("OnEventEnded"), 0, 640);
		UK2Node_SwitchEnum* Sw2 = Switch(G, StaticEnum<ELunarEvent>(), 360, 640);
		UK2Node_CallFunction* Stop = Call(G, C, TEXT("StopStarShower"), 760, 640);
		Link(Pin(End, TEXT("then")), Pin(Sw2, TEXT("execute")));
		Link(Pin(End, TEXT("Type")), Sw2->GetSelectionPin());
		Link(Pin(Sw2, TEXT("StarShower")), Pin(Stop, TEXT("execute")));
		UK2Node_CallFunction* StopStorm = Call(G, C, TEXT("StopDustStorm"), 760, 800);
		Link(Pin(Sw2, TEXT("SolarStorm")), Pin(StopStorm, TEXT("execute")));

		Finish(BP);
	}
}
#endif

int32 ULunarBuildBPCommandlet::Main(const FString& Params)
{
#if WITH_EDITOR
	LunarBP::Errors = 0;
	LunarBP::EventDirector();
	UE_LOG(LogTemp, Display, TEXT("LunarBuildBP: hotovo, chyb: %d"), LunarBP::Errors);
	return LunarBP::Errors ? 1 : 0;
#else
	return 0;
#endif
}

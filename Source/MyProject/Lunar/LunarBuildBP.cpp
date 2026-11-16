#include "Lunar/LunarBuildBP.h"

#if WITH_EDITOR
#include "Lunar/EventDirector.h"
#include "Lunar/LunarTower.h"
#include "Lunar/LunarNest.h"
#include "Lunar/DayNightDirector.h"
#include "Lunar/LunarToastWidget.h"
#include "WidgetBlueprint.h"
#include "Blueprint/WidgetTree.h"
#include "Blueprint/WidgetBlueprintGeneratedClass.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/Image.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "K2Node_IfThenElse.h"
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

	// BP_Tower: C++ spočítá zásah, graf rozhodne o efektech výstřelu podle druhu věže
	void Tower()
	{
		UBlueprint* BP = nullptr;
		UEdGraph* G = Fresh(TEXT("/Game/Blueprints/BP_Tower"), ALunarTower::StaticClass(), BP);
		UClass* C = ALunarTower::StaticClass();
		Comment(G, TEXT("Výstřel věže: C++ (ALunarTower) už ubral munici a zasáhl pavouka. Tady se podle druhu věže přehraje záblesk, stopa a zvuk."), -60, -200, 1700, 640);
		UK2Node_Event* Fired = Event(G, C, TEXT("OnFired"), 0, 0);
		UK2Node_SwitchEnum* Sw = Switch(G, StaticEnum<ETowerKind>(), 340, 0);
		Link(Pin(Fired, TEXT("then")), Pin(Sw, TEXT("execute")));
		Link(Pin(Fired, TEXT("InKind")), Sw->GetSelectionPin());
		// Prachomet: malý záblesk, prachová stopa k cíli, krátké pšouknutí
		UK2Node_CallFunction* M1 = Call(G, C, TEXT("MuzzleFx"), 700, -120);
		Default(Pin(M1, TEXT("Scale")), TEXT("0.6"));
		UK2Node_CallFunction* Shot = Call(G, C, TEXT("ShotFx"), 1000, -120);
		UK2Node_CallFunction* S1 = Call(G, C, TEXT("PlayTowerSound"), 1300, -120);
		Default(Pin(S1, TEXT("Sound")), TEXT("SFX_TowerAgile")); Default(Pin(S1, TEXT("Volume")), TEXT("0.45"));
		Link(Pin(Sw, TEXT("Agile")), Pin(M1, TEXT("execute")));
		Link(Pin(M1, TEXT("then")), Pin(Shot, TEXT("execute")));
		Link(Pin(Fired, TEXT("At")), Pin(Shot, TEXT("At")));
		Link(Pin(Shot, TEXT("then")), Pin(S1, TEXT("execute")));
		// Těžká věž: velký záblesk s kouřem a dunivá rána (cihla letí obloukem z C++)
		UK2Node_CallFunction* M2 = Call(G, C, TEXT("MuzzleFx"), 700, 200);
		Default(Pin(M2, TEXT("Scale")), TEXT("1.6"));
		UK2Node_CallFunction* S2 = Call(G, C, TEXT("PlayTowerSound"), 1000, 200);
		Default(Pin(S2, TEXT("Sound")), TEXT("SFX_TowerHeavy")); Default(Pin(S2, TEXT("Volume")), TEXT("1.0"));
		Link(Pin(Sw, TEXT("Heavy")), Pin(M2, TEXT("execute")));
		Link(Pin(M2, TEXT("then")), Pin(S2, TEXT("execute")));

		Comment(G, TEXT("Pavouci věž rozkousali: jiskry a kouř (věž nestřílí do úsvitu, ráno se opraví za kredity)."), -60, 520, 900, 260);
		UK2Node_Event* Off = Event(G, C, TEXT("OnTowerDisabled"), 0, 600);
		UK2Node_CallFunction* M3 = Call(G, C, TEXT("MuzzleFx"), 340, 600);
		Default(Pin(M3, TEXT("Scale")), TEXT("2.5"));
		Link(Pin(Off, TEXT("then")), Pin(M3, TEXT("execute")));
		Finish(BP);
	}

	// BP_DayNight: soumrak (siréna, majáky nad doupaty) a ranní hlášení
	void DayNight()
	{
		UBlueprint* BP = nullptr;
		UEdGraph* G = Fresh(TEXT("/Game/Blueprints/BP_DayNight"), ADayNightDirector::StaticClass(), BP);
		UClass* C = ADayNightDirector::StaticClass();
		Comment(G, TEXT("Soumrak (15 s před nocí): C++ vybralo doupata. Graf spustí sirénu a rozsvítí červené majáky, ať hráč ví, odkud pavouci přijdou."), -60, -200, 1100, 360);
		UK2Node_Event* Tw = Event(G, C, TEXT("OnTwilight"), 0, 0);
		UK2Node_CallFunction* Siren = Call(G, C, TEXT("SoundSiren"), 360, 0);
		UK2Node_CallFunction* On = Call(G, C, TEXT("ShowLairBeacons"), 660, 0);
		Default(Pin(On, TEXT("bOn")), TEXT("true"));
		Link(Pin(Tw, TEXT("then")), Pin(Siren, TEXT("execute")));
		Link(Pin(Siren, TEXT("then")), Pin(On, TEXT("execute")));

		Comment(G, TEXT("Úsvit: majáky zhasnou; když základna vydržela, zazní fanfára, jinak praskot (hlášení vykreslí HUD)."), -60, 260, 1400, 420);
		UK2Node_Event* Dawn = Event(G, C, TEXT("OnDawnReport"), 0, 340);
		UK2Node_CallFunction* OffB = Call(G, C, TEXT("ShowLairBeacons"), 420, 340);
		Default(Pin(OffB, TEXT("bOn")), TEXT("false"));
		UK2Node_IfThenElse* If = Place<UK2Node_IfThenElse>(G, 720, 340, [](UK2Node_IfThenElse*) {});
		UK2Node_CallFunction* Good = Call(G, C, TEXT("PlaySfx"), 1000, 280);
		Default(Pin(Good, TEXT("Sound")), TEXT("SFX_ZoneDone"));
		UK2Node_CallFunction* Bad = Call(G, C, TEXT("PlaySfx"), 1000, 460);
		Default(Pin(Bad, TEXT("Sound")), TEXT("SFX_Static_Burst"));
		Link(Pin(Dawn, TEXT("then")), Pin(OffB, TEXT("execute")));
		Link(Pin(OffB, TEXT("then")), Pin(If, TEXT("execute")));
		Link(Pin(Dawn, TEXT("bBaseHeld")), If->GetConditionPin());
		Link(If->GetThenPin(), Pin(Good, TEXT("execute")));
		Link(If->GetElsePin(), Pin(Bad, TEXT("execute")));
		Finish(BP);
	}

	// BP_Nest: pavoučí hnízdo. C++ počítá životy staveb a odměny, graf rozhoduje o efektech a zvucích.
	void Nest()
	{
		UBlueprint* BP = nullptr;
		UEdGraph* G = Fresh(TEXT("/Game/Blueprints/BP_Nest"), ALunarNest::StaticClass(), BP);
		UClass* C = ALunarNest::StaticClass();
		Comment(G, TEXT("Stavba hnízda padla: podle druhu stavby velký nebo malý výbuch krunýře a pavučiny. Úl a Trůn = celé hnízdo se rozpadne."), -60, -260, 1700, 900);
		UK2Node_Event* Dead = Event(G, C, TEXT("OnPartDestroyed"), 0, 0);
		UK2Node_SwitchEnum* Sw = Switch(G, StaticEnum<ENestPart>(), 360, 0);
		Link(Pin(Dead, TEXT("then")), Pin(Sw, TEXT("execute")));
		Link(Pin(Dead, TEXT("Part")), Sw->GetSelectionPin());
		auto Fx = [&](int32 Y, const TCHAR* Scale, const TCHAR* Sound, const TCHAR* Volume)
		{
			UK2Node_CallFunction* F = Call(G, C, TEXT("PartFx"), 760, Y);
			Default(Pin(F, TEXT("Scale")), Scale);
			Link(Pin(Dead, TEXT("Location")), Pin(F, TEXT("Location")));
			UK2Node_CallFunction* S = Call(G, C, TEXT("PlayNestSound"), 1080, Y);
			Default(Pin(S, TEXT("Sound")), Sound); Default(Pin(S, TEXT("Volume")), Volume);
			Link(Pin(Dead, TEXT("Location")), Pin(S, TEXT("Location")));
			Link(Pin(F, TEXT("then")), Pin(S, TEXT("execute")));
			return F;
		};
		UK2Node_CallFunction* Big = Fx(-200, TEXT("3.0"), TEXT("SFX_NestCollapse"), TEXT("1.0"));
		UK2Node_CallFunction* Huge = Fx(0, TEXT("4.5"), TEXT("SFX_NestCollapse"), TEXT("1.0"));
		UK2Node_CallFunction* Mid = Fx(200, TEXT("2.0"), TEXT("SFX_NestHit"), TEXT("1.0"));
		UK2Node_CallFunction* Small = Fx(400, TEXT("1.0"), TEXT("SFX_NestHit"), TEXT("0.7"));
		Link(Pin(Sw, TEXT("Hive")), Pin(Big, TEXT("execute")));
		Link(Pin(Sw, TEXT("Throne")), Pin(Huge, TEXT("execute")));
		Link(Pin(Sw, TEXT("Spire")), Pin(Mid, TEXT("execute")));
		for (const TCHAR* K : { TEXT("Eggs"), TEXT("Cocoon"), TEXT("Totem"), TEXT("Gate"), TEXT("Web") }) { Link(Pin(Sw, K), Pin(Small, TEXT("execute"))); }

		Comment(G, TEXT("Poplach: hráč došel k hnízdu (oční totemy vidí dál). Hnízdo zavrčí, z líhní lezou stráže."), -60, 700, 1100, 300);
		UK2Node_Event* Alert = Event(G, C, TEXT("OnNestAlerted"), 0, 780);
		UK2Node_CallFunction* Loc = Call(G, AActor::StaticClass(), TEXT("K2_GetActorLocation"), 340, 900);
		UK2Node_CallFunction* Roar = Call(G, C, TEXT("PlayNestSound"), 700, 780);
		Default(Pin(Roar, TEXT("Sound")), TEXT("SFX_NestRoar")); Default(Pin(Roar, TEXT("Volume")), TEXT("1.0"));
		Link(Pin(Alert, TEXT("then")), Pin(Roar, TEXT("execute")));
		Link(Pin(Loc, TEXT("ReturnValue")), Pin(Roar, TEXT("Location")));

		Comment(G, TEXT("Hnízdo vyčištěno: velký výbuch nad úlem a fanfára (odměnu vyplatí C++)."), -60, 1060, 1100, 300);
		UK2Node_Event* Clear = Event(G, C, TEXT("OnNestCleared"), 0, 1140);
		UK2Node_CallFunction* Loc2 = Call(G, AActor::StaticClass(), TEXT("K2_GetActorLocation"), 340, 1260);
		UK2Node_CallFunction* Boom = Call(G, C, TEXT("PartFx"), 700, 1140);
		Default(Pin(Boom, TEXT("Scale")), TEXT("5.0"));
		UK2Node_CallFunction* Fan = Call(G, C, TEXT("PlayNestSound"), 1000, 1140);
		Default(Pin(Fan, TEXT("Sound")), TEXT("SFX_ZoneDone")); Default(Pin(Fan, TEXT("Volume")), TEXT("1.0"));
		Link(Pin(Clear, TEXT("then")), Pin(Boom, TEXT("execute")));
		Link(Pin(Loc2, TEXT("ReturnValue")), Pin(Boom, TEXT("Location")));
		Link(Pin(Boom, TEXT("then")), Pin(Fan, TEXT("execute")));
		Link(Pin(Loc2, TEXT("ReturnValue")), Pin(Fan, TEXT("Location")));
		Finish(BP);
	}

	// WBP_AchievementToast (UMG): rozložení v návrháři + graf. C++ (ALunarHUD) widget vytvoří a zavolá ShowToast, zbytek je tady.
	void Toast()
	{
		const TCHAR* Path = TEXT("/Game/UI/WBP_AchievementToast");
		const FString Name = FPackageName::GetLongPackageAssetName(Path);
		UWidgetBlueprint* WB = LoadObject<UWidgetBlueprint>(nullptr, *FString::Printf(TEXT("%s.%s"), Path, *Name));
		if (!WB)
		{
			UPackage* Pkg = CreatePackage(Path);
			WB = Cast<UWidgetBlueprint>(FKismetEditorUtilities::CreateBlueprint(ULunarToastWidget::StaticClass(), Pkg, FName(*Name), BPTYPE_Normal, UWidgetBlueprint::StaticClass(), UWidgetBlueprintGeneratedClass::StaticClass()));
			FAssetRegistryModule::AssetCreated(WB);
		}
		if (!WB) { UE_LOG(LogTemp, Error, TEXT("LunarBuildBP: WBP_AchievementToast nejde vytvořit")); ++Errors; return; }
		UWidgetTree* Tr = WB->WidgetTree;
		TArray<UWidget*> Old; Tr->GetAllWidgets(Old);
		for (UWidget* W : Old) // staré prvky pryč z cesty (jinak nové stejného jména dostanou příponu a BindWidget je nenajde)
		{
			Tr->RemoveWidget(W);
			W->Rename(*FString::Printf(TEXT("Old_%s_%d"), *W->GetName(), FMath::Rand()), GetTransientPackage(), REN_DontCreateRedirectors | REN_NonTransactional);
		}
		Tr->RootWidget = nullptr;
		auto Make = [&](UClass* Cls, const TCHAR* N, bool bVar) { UWidget* W = Tr->ConstructWidget<UWidget>(Cls, FName(N)); W->bIsVariable = bVar; WB->OnVariableAdded(W->GetFName()); return W; };
		const FLinearColor Bone(0.8f, 0.74f, 0.6f), Stone(0.026f, 0.023f, 0.02f, 0.96f), Gold(0.92f, 0.68f, 0.3f);
		UCanvasPanel* Root = Cast<UCanvasPanel>(Make(UCanvasPanel::StaticClass(), TEXT("Root"), false)); Tr->RootWidget = Root;
		UBorder* Frame = Cast<UBorder>(Make(UBorder::StaticClass(), TEXT("Frame"), false));                 // kostěný rám 2 px
		Frame->SetBrushColor(Bone); Frame->SetPadding(FMargin(2.f));
		UCanvasPanelSlot* CS = Root->AddChildToCanvas(Frame);
		CS->SetAnchors(FAnchors(0.5f, 0.f)); CS->SetAlignment(FVector2D(0.5f, 0.f)); CS->SetPosition(FVector2D(0.f, 150.f)); CS->SetAutoSize(true);   // nahoře uprostřed pod kompasem
		UBorder* Inner = Cast<UBorder>(Make(UBorder::StaticClass(), TEXT("Stone"), false));                 // černý kámen
		Inner->SetBrushColor(Stone); Inner->SetPadding(FMargin(14.f, 12.f, 22.f, 12.f));
		Frame->SetContent(Inner);
		UHorizontalBox* Row = Cast<UHorizontalBox>(Make(UHorizontalBox::StaticClass(), TEXT("Row"), false));
		Inner->SetContent(Row);
		USizeBox* IconBox = Cast<USizeBox>(Make(USizeBox::StaticClass(), TEXT("IconBox"), false));
		IconBox->SetWidthOverride(96.f); IconBox->SetHeightOverride(96.f);
		UImage* Img = Cast<UImage>(Make(UImage::StaticClass(), TEXT("Icon"), true));
		IconBox->SetContent(Img);
		UHorizontalBoxSlot* IS = Row->AddChildToHorizontalBox(IconBox); IS->SetPadding(FMargin(0.f, 0.f, 16.f, 0.f)); IS->SetVerticalAlignment(VAlign_Center);
		UVerticalBox* Col = Cast<UVerticalBox>(Make(UVerticalBox::StaticClass(), TEXT("Texts"), false));
		UHorizontalBoxSlot* TS = Row->AddChildToHorizontalBox(Col); TS->SetVerticalAlignment(VAlign_Center);
		auto Txt = [&](const TCHAR* N, const FLinearColor& C, int32 Size, const TCHAR* Sample)
		{
			UTextBlock* T = Cast<UTextBlock>(Make(UTextBlock::StaticClass(), N, true));
			FSlateFontInfo F = T->GetFont(); F.Size = Size; T->SetFont(F);
			T->SetColorAndOpacity(FSlateColor(C)); T->SetText(FText::FromString(Sample));
			UVerticalBoxSlot* VS = Col->AddChildToVerticalBox(T); VS->SetPadding(FMargin(0.f, 1.f));
			return T;
		};
		Txt(TEXT("Title"), Gold, 12, TEXT("ACHIEVEMENT ODEMČEN"));
		Txt(TEXT("Label"), FLinearColor(0.95f, 0.91f, 0.8f), 20, TEXT("Název"));
		Txt(TEXT("Desc"), FLinearColor(0.62f, 0.58f, 0.5f), 12, TEXT("Popis"));

		// graf: ShowToast -> texty a ikona -> zvuk -> 4,6 s -> poloprůhledně -> 0,4 s -> zavřít
		UEdGraph* G = FBlueprintEditorUtils::FindEventGraph(WB);
		for (UEdGraphNode* N : TArray<UEdGraphNode*>(G->Nodes)) { FBlueprintEditorUtils::RemoveNode(WB, N, true); }
		UClass* C = ULunarToastWidget::StaticClass();
		Comment(G, TEXT("C++ (ALunarHUD::Achieve) vytvoří tento widget a zavolá ShowToast. Graf naplní texty a ikonu, zahraje fanfáru a za 5 s okno zavře."), -60, -180, 2600, 560);
		UK2Node_Event* Ev = Event(G, C, TEXT("ShowToast"), 0, 0);
		auto SetText = [&](const TCHAR* Var, const TCHAR* From, int32 X)
		{
			UK2Node_VariableGet* V = Get(G, FName(Var), X - 40, 200);
			UK2Node_CallFunction* F = Call(G, UTextBlock::StaticClass(), TEXT("SetText"), X, 0);
			Link(Pin(V, Var), Pin(F, TEXT("self")));
			Link(Pin(Ev, From), Pin(F, TEXT("InText")));
			return F;
		};
		UK2Node_CallFunction* T1 = SetText(TEXT("Title"), TEXT("InTitle"), 380);
		UK2Node_CallFunction* T2 = SetText(TEXT("Label"), TEXT("InName"), 700);
		UK2Node_CallFunction* T3 = SetText(TEXT("Desc"), TEXT("InDesc"), 1020);
		UK2Node_VariableGet* VI = Get(G, TEXT("Icon"), 1300, 200);
		UK2Node_CallFunction* Br = Call(G, UImage::StaticClass(), TEXT("SetBrushFromTexture"), 1340, 0);
		Link(Pin(VI, TEXT("Icon")), Pin(Br, TEXT("self")));
		Link(Pin(Ev, TEXT("InIcon")), Pin(Br, TEXT("Texture")));
		UK2Node_CallFunction* Snd = Call(G, UGameplayStatics::StaticClass(), TEXT("PlaySound2D"), 1660, 0);
		if (USoundBase* S = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/SFX_ZoneDone.SFX_ZoneDone"))) { GetDefault<UEdGraphSchema_K2>()->TrySetDefaultObject(*Pin(Snd, TEXT("Sound")), S); }
		Default(Pin(Snd, TEXT("VolumeMultiplier")), TEXT("0.6"));
		UK2Node_CallFunction* D1 = Call(G, UKismetSystemLibrary::StaticClass(), TEXT("Delay"), 1980, 0);
		Default(Pin(D1, TEXT("Duration")), TEXT("4.6"));
		UK2Node_CallFunction* Op = Call(G, UWidget::StaticClass(), TEXT("SetRenderOpacity"), 2240, 0);
		Default(Pin(Op, TEXT("InOpacity")), TEXT("0.45"));
		UK2Node_CallFunction* D2 = Call(G, UKismetSystemLibrary::StaticClass(), TEXT("Delay"), 2500, 0);
		Default(Pin(D2, TEXT("Duration")), TEXT("0.4"));
		UK2Node_CallFunction* Rm = Call(G, UWidget::StaticClass(), TEXT("RemoveFromParent"), 2760, 0);
		Link(Pin(Ev, TEXT("then")), Pin(T1, TEXT("execute")));
		Link(Pin(T1, TEXT("then")), Pin(T2, TEXT("execute")));
		Link(Pin(T2, TEXT("then")), Pin(T3, TEXT("execute")));
		Link(Pin(T3, TEXT("then")), Pin(Br, TEXT("execute")));
		Link(Pin(Br, TEXT("then")), Pin(Snd, TEXT("execute")));
		Link(Pin(Snd, TEXT("then")), Pin(D1, TEXT("execute")));
		Link(Pin(D1, TEXT("then")), Pin(Op, TEXT("execute")));
		Link(Pin(Op, TEXT("then")), Pin(D2, TEXT("execute")));
		Link(Pin(D2, TEXT("then")), Pin(Rm, TEXT("execute")));
		Finish(WB);
	}
}
#endif

int32 ULunarBuildBPCommandlet::Main(const FString& Params)
{
#if WITH_EDITOR
	LunarBP::Errors = 0;
	if (!Params.Contains(TEXT("-only=")) || Params.Contains(TEXT("-only=events"))) { LunarBP::EventDirector(); }
	if (!Params.Contains(TEXT("-only=")) || Params.Contains(TEXT("-only=night"))) { LunarBP::Tower(); LunarBP::DayNight(); }
	if (!Params.Contains(TEXT("-only=")) || Params.Contains(TEXT("-only=nest"))) { LunarBP::Nest(); }
	if (!Params.Contains(TEXT("-only=")) || Params.Contains(TEXT("-only=ui"))) { LunarBP::Toast(); }
	UE_LOG(LogTemp, Display, TEXT("LunarBuildBP: hotovo, chyb: %d"), LunarBP::Errors);
	return LunarBP::Errors ? 1 : 0;
#else
	return 0;
#endif
}

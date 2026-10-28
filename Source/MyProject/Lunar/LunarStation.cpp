#include "Lunar/LunarStation.h"
#include "Lunar/LunarEconomySubsystem.h"
#include "Lunar/LunarTools.h"
#include "Lunar/LunarVisual.h"
#include "Lunar/LunarBelts.h"
#include "EngineUtils.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/PlayerController.h"

void LunarStationUi::Open(ULunarEconomySubsystem* Eco, APlayerController* PC, int32 Menu)
{
	Eco->StationMenu = Menu;
	PC->bShowMouseCursor = true; PC->SetIgnoreLookInput(true); PC->SetIgnoreMoveInput(true);
	FInputModeGameAndUI Mode;
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	Mode.SetHideCursorDuringCapture(false);
	PC->SetInputMode(Mode);
}

void LunarStationUi::Close(ULunarEconomySubsystem* Eco, APlayerController* PC)
{
	Eco->StationMenu = 0;
	PC->bShowMouseCursor = false; PC->SetIgnoreLookInput(false); PC->SetIgnoreMoveInput(false);
	PC->SetInputMode(FInputModeGameOnly());
}

ALunarStation::ALunarStation()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

UStaticMeshComponent* ALunarStation::Part(const TCHAR* Mesh, FVector Loc, FVector Size, const FLinearColor& Col, FRotator Rot)
{
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
	C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"), Mesh, Mesh)));
	C->SetupAttachment(RootComponent);
	C->SetRelativeLocation(Loc); C->SetRelativeRotation(Rot); C->SetRelativeScale3D(Size);
	C->SetCollisionProfileName(TEXT("BlockAll"));
	C->SetCastShadow(false); // viz LunarPlanet: obrovský svět a virtuální stínové mapy
	C->RegisterComponent();
	LunarVisual::Tint(C, Col);
	return C;
}

UTextRenderComponent* ALunarStation::Text(FVector Loc, float Size, const FLinearColor& Col, const FString& S)
{
	UTextRenderComponent* T = NewObject<UTextRenderComponent>(this);
	T->SetupAttachment(RootComponent);
	T->SetRelativeLocation(Loc);
	T->SetWorldSize(Size);
	T->SetTextRenderColor(Col.ToFColor(true));
	T->SetHorizontalAlignment(EHTA_Center);
	T->SetVerticalAlignment(EVRTA_TextCenter);
	T->SetText(FText::FromString(S));
	T->RegisterComponent();
	return T;
}

void ALunarStation::Build(int32 InKind)
{
	Kind = InKind;
	const FLinearColor Steel(0.35f, 0.38f, 0.45f), Dark(0.08f, 0.09f, 0.11f), Orange(1.f, 0.38f, 0.04f), Blue(0.1f, 0.4f, 0.8f), Light(0.95f, 0.95f, 0.95f);
	if (Kind == 0) // nákup: pult a nástěnka s nástroji
	{
		Part(TEXT("Cube"), FVector(0, 0, 50), FVector(0.9f, 3.0f, 1.0f), Steel);                       // pult
		Part(TEXT("Cube"), FVector(-60, 0, 150), FVector(0.1f, 3.4f, 2.2f), Dark);                       // nástěnka
		for (int32 I = 0; I < LunarTools::Count; ++I)                                                    // nástroje na nástěnce: šířka odpovídá nástroji
		{
			const float W = 0.12f + LunarTools::Defs[I].Width / 100.f * 0.4f;
			Part(TEXT("Cube"), FVector(-48, -125 + I * 50, 160 + (I % 2) * 40), FVector(0.05f, W, 0.5f), FLinearColor(0.9f - I * 0.1f, 0.5f, 0.1f + I * 0.15f));
		}
		Part(TEXT("Cube"), FVector(0, 0, 215), FVector(0.3f, 3.0f, 0.3f), Orange);
		Text(FVector(16, 0, 215), 26.f, Dark, TEXT("NÁSTROJE"));
		Text(FVector(52, 0, 112), 14.f, Orange, TEXT("[E] Nákup"));
	}
	else if (Kind == 1) // vylepšení: dílenský stůl a terminál
	{
		Part(TEXT("Cube"), FVector(0, 0, 45), FVector(1.0f, 2.6f, 0.9f), Steel);                         // stůl
		Part(TEXT("Cube"), FVector(-20, 0, 130), FVector(0.15f, 1.6f, 0.9f), Dark, FRotator(-15, 0, 0)); // obrazovka
		Part(TEXT("Cube"), FVector(-20, 0, 85), FVector(0.3f, 0.3f, 0.4f), Steel);
		Part(TEXT("Cylinder"), FVector(10, -90, 100), FVector(0.3f, 0.3f, 0.2f), Blue);                   // "kovadlina"
		Part(TEXT("Cube"), FVector(0, 0, 215), FVector(0.3f, 2.6f, 0.3f), Blue);
		Text(FVector(16, 0, 215), 26.f, Light, TEXT("VYLEPŠENÍ"));
		Text(FVector(52, 0, 112), 14.f, Blue, TEXT("[E] Vylepšit"));
	}
	else if (Kind == 3) // budova základny 18 x 10 m, výška 4 m, dveře na +Y; uvnitř svítí světla
	{
		const FLinearColor Wall(0.82f, 0.84f, 0.88f), Floor(0.45f, 0.47f, 0.52f);
		Part(TEXT("Cube"), FVector(0, 0, 3), FVector(18, 10, 0.06f), Floor);
		Part(TEXT("Cube"), FVector(0, -500, 200), FVector(18.4f, 0.2f, 4), Wall);
		Part(TEXT("Cube"), FVector(-900, 0, 200), FVector(0.2f, 10, 4), Wall);
		Part(TEXT("Cube"), FVector(900, 0, 200), FVector(0.2f, 10, 4), Wall);
		Part(TEXT("Cube"), FVector(-500, 500, 200), FVector(8, 0.2f, 4), Wall);   // přední stěna s dveřmi 2 m x 3 m
		Part(TEXT("Cube"), FVector(500, 500, 200), FVector(8, 0.2f, 4), Wall);
		Part(TEXT("Cube"), FVector(0, 500, 350), FVector(2, 0.2f, 1), Wall);
		Part(TEXT("Cube"), FVector(0, 0, 410), FVector(18.4f, 10.4f, 0.2f), Steel); // strop
		Part(TEXT("Cube"), FVector(0, 508, 300), FVector(18.4f, 0.05f, 0.12f), Orange);   // oranžový pruh kolem budovy
		Part(TEXT("Cube"), FVector(0, -508, 300), FVector(18.4f, 0.05f, 0.12f), Orange);
		Part(TEXT("Cube"), FVector(-908, 0, 300), FVector(0.05f, 10.4f, 0.12f), Orange);
		Part(TEXT("Cube"), FVector(908, 0, 300), FVector(0.05f, 10.4f, 0.12f), Orange);
		for (const float X : { -600.f, 0.f, 600.f }) { Part(TEXT("Cube"), FVector(X, 0, 398), FVector(2.f, 6.f, 0.04f), Light)->SetCollisionEnabled(ECollisionEnabled::NoCollision); } // světelné panely
		Text(FVector(0, 512, 350), 40.f, Orange, TEXT("Z\u00c1KLADNA"))->SetRelativeRotation(FRotator(0, 90, 0));
		for (const FVector2D L : { FVector2D(-600, -200), FVector2D(0, -200), FVector2D(600, -200), FVector2D(-600, 250), FVector2D(0, 250), FVector2D(600, 250) })
		{
			UPointLightComponent* Pl = NewObject<UPointLightComponent>(this);
			Pl->SetupAttachment(RootComponent); Pl->SetRelativeLocation(FVector(L.X, L.Y, 350));
			Pl->SetIntensity(300.f); Pl->SetAttenuationRadius(900.f); Pl->SetCastShadows(false); Pl->SetLightColor(FLinearColor(1.f, 0.97f, 0.92f));
			Pl->RegisterComponent();
		}
	}
	else // přijímač prachu: lůžko s kupkou, trychtýř, displej a tlačítko
	{
		Part(TEXT("Cube"), FVector(0, 0, 50), FVector(1.8f, 1.8f, 1.0f), Steel);                           // skříň
		Part(TEXT("Cylinder"), FVector(0, 0, 105), FVector(1.5f, 1.5f, 0.1f), Dark);                       // kruhové lůžko
		Pile = Part(TEXT("Cone"), FVector(0, 0, 112), FVector(0.2f, 0.2f, 0.05f), LunarVisual::Dust);
		Pile->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part(TEXT("Cube"), FVector(-85, 0, 170), FVector(0.2f, 0.4f, 2.4f), Steel);                         // sloup
		Part(TEXT("Cone"), FVector(0, 0, 255), FVector(1.3f, 1.3f, 0.9f), Orange, FRotator(180, 0, 0));    // trychtýř (nasává shora)
		Part(TEXT("Cube"), FVector(91, 0, 70), FVector(0.05f, 1.2f, 0.45f), Dark);                         // displej
		Screen = Text(FVector(95, 0, 70), 12.f, FLinearColor(0.4f, 1.f, 0.5f), TEXT("0.0 kg\n0 kr"));
		Button = Part(TEXT("Cylinder"), FVector(93, 0, 25), FVector(0.3f, 0.3f, 0.06f), FLinearColor(0.9f, 0.05f, 0.05f), FRotator(90, 0, 0)); // tlačítko PRODAT
		Text(FVector(95, 0, 38), 8.f, Light, TEXT("PRODAT"));
		Part(TEXT("Cube"), FVector(-120, 0, 38), FVector(0.6f, 0.8f, 0.4f), Steel);                         // vstup pásu vzadu
		Part(TEXT("Cube"), FVector(-152, 0, 38), FVector(0.1f, 0.6f, 0.25f), Dark);
		Text(FVector(-158, 0, 82), 9.f, Orange, TEXT("VSTUP PÁSU"))->SetRelativeRotation(FRotator(0, 180, 0));
		for (ALunarBelts* B : TActorRange<ALunarBelts>(GetWorld())) { B->AddSink(GetActorLocation() - GetActorForwardVector() * 140.0, this); break; } // pás zezadu sem doveze prach
		Text(FVector(0, 0, 330), 22.f, Orange, TEXT("PŘIJÍMAČ PRACHU"));
		Text(FVector(0, 0, 300), 12.f, Light, TEXT("E: vysypat prach  |  E na tlačítko: prodat"));
	}
}

void ALunarStation::Use(ULunarEconomySubsystem* Eco, APlayerController* PC, UPrimitiveComponent* Hit)
{
	if (Kind == 3) { return; }
	if (Kind < 2) { LunarStationUi::Open(Eco, PC, Kind + 1); return; }
	if (Hit == Button)
	{
		if (Eco->MachineKg < 0.01) { Eco->ShowMessage(FText::FromString(TEXT("Přijímač je prázdný. Nejdřív vysyp prach (E na přijímač).")), 3.f); }
		else { Eco->SellMachine(); }
	}
	else if (Eco->Pour() < 0.01) { Eco->ShowMessage(FText::FromString(TEXT("V nástrojích nemáš žádný prach.")), 3.f); }
}

void ALunarStation::Receive(double Kg)
{
	if (ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>()) { Eco->MachineKg += Kg; AutoSell = 1.5f; }
}

void ALunarStation::Tick(float Dt)
{
	Super::Tick(Dt);
	ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	if (Kind == 2 && Eco && AutoSell > 0.f) { AutoSell -= Dt; if (AutoSell <= 0.f) { Eco->SellMachine(); } }
	if (Kind != 2 || !Eco || !Pile) { return; }
	const float Target = static_cast<float>(Eco->MachineKg);
	ShownKg = FMath::FInterpTo(ShownKg, Target, Dt, Target < ShownKg ? 6.f : 3.f); // kupka roste pozvolna, při prodeji se rychle vysaje
	const float Fill = 1.f - FMath::Exp(-ShownKg / 25.f);
	const float H = 3.f + 90.f * Fill, R = 14.f + 62.f * Fill;
	Pile->SetVisibility(ShownKg > 0.02f);
	Pile->SetRelativeScale3D(FVector(R * 2.f / 100.f, R * 2.f / 100.f, H / 100.f));
	Pile->SetRelativeLocation(FVector(0, 0, 110.f + H * 0.5f));
	Screen->SetText(FText::FromString(FString::Printf(TEXT("%.1f kg\n%.0f kr"), Target, Target * LunarTools::KrPerKg)));
}

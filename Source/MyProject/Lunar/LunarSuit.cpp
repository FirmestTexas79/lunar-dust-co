#include "Lunar/LunarSuit.h"
#include "Lunar/LunarPlanet.h"
#include "Lunar/LunarStation.h"
#include "Lunar/LunarHUD.h"
#include "Lunar/LunarAudio.h"
#include "Lunar/LunarVisual.h"
#include "Lunar/LunarDayOne.h"
#include "Lunar/LunarEconomySubsystem.h"
#include "MyProjectCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Canvas.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"

int32 LunarSuit::Level(const UWorld* W, int32 Up)
{
	const ULunarEconomySubsystem* Eco = W ? W->GetSubsystem<ULunarEconomySubsystem>() : nullptr;
	return Eco && Up >= 0 && Up < Count ? FMath::Clamp(Eco->GetLevel(Ups[Up].Level), 0, MaxLevel) : 0;
}
float LunarSuit::WalkMul(const UWorld* W) { return 1.f + 0.08f * Level(W, 2); }
float LunarSuit::StaminaMul(const UWorld* W) { return 1.f - 0.15f * Level(W, 2); }
float LunarSuit::VisorMul(const UWorld* W) { return 1.f - 0.3f * Level(W, 3); }
float LunarSuit::ConeMul(const UWorld* W) { return 1.f + 0.15f * Level(W, 3); }
float LunarSuit::HearMul(const UWorld* W) { return 1.f - 0.15f * Level(W, 4); }
float LunarSuit::HurtMul(const UWorld* W) { return 1.f - 0.12f * Level(W, 5); }

ALunarSuit::ALunarSuit()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

ALunarSuit* ALunarSuit::Get(const UWorld* W)
{
	return W && TActorIterator<ALunarSuit>(const_cast<UWorld*>(W)) ? *TActorIterator<ALunarSuit>(const_cast<UWorld*>(W)) : nullptr;
}

UStaticMeshComponent* ALunarSuit::Part(const TCHAR* Mesh, const FVector& Loc, const FVector& Scale)
{
	UStaticMesh* SM = LoadObject<UStaticMesh>(nullptr, Mesh);
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
	C->SetStaticMesh(SM ? SM : LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
	C->SetupAttachment(RootComponent);
	C->SetWorldTransform(FTransform(FRotator::ZeroRotator, Loc, Scale) * Tf);
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->RegisterComponent();
	Parts.Add(C);
	return C;
}

// skříň se skafandrem: pravý šestiúhelník základny, u přední stěny, otevřená do místnosti
void ALunarSuit::Build()
{
	const ALunarPlanet* Pl = TActorIterator<ALunarPlanet>(GetWorld()) ? *TActorIterator<ALunarPlanet>(GetWorld()) : nullptr;
	if (!Pl || Pl->GetCells() <= 0) { return; }
	bBuilt = true;
	Tf = FTransform(FRotator(0.f, 180.f, 0.f), Pl->PoleTop() + FVector(LunarBase::HexX + LunarBase::HexAp - 60.0, -110.0, 0.0));   // u vnější zdi vedle VYLEPŠENÍ
	UStaticMeshComponent* L = Part(TEXT("/Game/Art/Meshes/SM_Suit_Locker.SM_Suit_Locker"), FVector::ZeroVector);
	L->SetCollisionProfileName(TEXT("BlockAll"));
	Part(TEXT("/Game/Art/Meshes/SM_Suit_Body.SM_Suit_Body"), FVector(0.f, 0.f, 6.f));
	for (int32 K = 0; K < 3; ++K) { Tanks.Add(Part(TEXT("/Game/Art/Meshes/SM_SuitUp_Tank.SM_SuitUp_Tank"), FVector(0.f, 0.f, 6.f))); }
	Battery = Part(TEXT("/Game/Art/Meshes/SM_SuitUp_Battery.SM_SuitUp_Battery"), FVector(0.f, 0.f, 6.f));
	Boots = Part(TEXT("/Game/Art/Meshes/SM_SuitUp_Boots.SM_SuitUp_Boots"), FVector(0.f, 0.f, 6.f));
	Visor = Part(TEXT("/Game/Art/Meshes/SM_SuitUp_Visor.SM_SuitUp_Visor"), FVector(0.f, 0.f, 6.f));
	Damp = Part(TEXT("/Game/Art/Meshes/SM_SuitUp_Damp.SM_SuitUp_Damp"), FVector(0.f, 0.f, 6.f));
	Armor = Part(TEXT("/Game/Art/Meshes/SM_SuitUp_Armor.SM_SuitUp_Armor"), FVector(0.f, 0.f, 6.f));
	UPointLightComponent* Lamp = NewObject<UPointLightComponent>(this);   // světlo ve skříni
	Lamp->SetupAttachment(RootComponent); Lamp->SetWorldLocation(Tf.TransformPosition(FVector(60.f, 0.f, 215.f)));
	Lamp->SetLightColor(FLinearColor(0.85f, 0.95f, 1.f)); Lamp->SetIntensity(900.f); Lamp->SetAttenuationRadius(350.f); Lamp->SetCastShadows(false); Lamp->RegisterComponent();
}

void ALunarSuit::Refresh()
{
	int32 L[LunarSuit::Count];
	bool bChanged = false;
	for (int32 K = 0; K < LunarSuit::Count; ++K) { L[K] = LunarSuit::Level(GetWorld(), K); bChanged |= L[K] != Shown[K]; Shown[K] = L[K]; }
	if (!bChanged) { return; }
	static const float TankY[3][3] = { { 0.f, 0.f, 0.f }, { -9.f, 9.f, 0.f }, { -17.f, 0.f, 17.f } };
	for (int32 K = 0; K < 3; ++K)
	{
		const bool bOn = L[0] > 0 && K < L[0];
		Tanks[K]->SetVisibility(bOn);
		if (bOn) { Tanks[K]->SetWorldLocation(Tf.TransformPosition(FVector(0.f, TankY[L[0] - 1][K], 6.f))); }
	}
	Battery->SetVisibility(L[1] > 0); Battery->SetWorldScale3D(FVector(1.f + 0.15f * L[1]));
	Boots->SetVisibility(L[2] > 0);
	static const FLinearColor VisorCol[4] = { FLinearColor(0.08f, 0.09f, 0.1f), FLinearColor(0.9f, 0.55f, 0.15f), FLinearColor(1.f, 0.78f, 0.25f), FLinearColor(1.f, 0.85f, 0.35f) };
	LunarVisual::Tint(Visor, VisorCol[L[3]], L[3] >= 3 ? 1.5f : 0.f);
	Damp->SetVisibility(L[4] > 0);
	Armor->SetVisibility(L[5] > 0); Armor->SetWorldScale3D(FVector(L[5] >= 3 ? 1.04f : 1.f));
}

bool ALunarSuit::Buy(int32 Up)
{
	ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	if (!Eco || Up < 0 || Up >= LunarSuit::Count) { return false; }
	const int32 L = LunarSuit::Level(GetWorld(), Up);
	if (L >= LunarSuit::MaxLevel || Eco->GetCredits() < LunarSuit::Ups[Up].Cost[L]) { return false; }
	Eco->AddCredits(-LunarSuit::Ups[Up].Cost[L]);
	Eco->SetLevel(LunarSuit::Ups[Up].Level, L + 1);
	LunarAudio::Play2D(this, TEXT("SFX_Upgrade"));
	Refresh();
	return true;
}

void ALunarSuit::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!bBuilt) { Build(); return; }
	Refresh();
	ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const APawn* Me = PC ? PC->GetPawn() : nullptr;
	bNear = Eco && Me && Eco->StationMenu == 0 && !Eco->IsMenuOpen() && !Eco->bDriving && !ALunarDayOne::IsActive(GetWorld()) && FVector::Dist(Me->GetActorLocation(), Tf.TransformPosition(FVector(150.f, 0.f, 100.f))) < 230.f;
	if (bNear && PC->WasInputKeyJustPressed(EKeys::E)) { LunarStationUi::Open(Eco, PC, 6); }
}

void ALunarSuit::Draw(ALunarHUD* H)
{
	UCanvas* C = H ? H->GetCv() : nullptr;
	if (!C || !bNear) { return; }
	const float S = C->SizeY / 720.f;
	const FString Prompt = TEXT("[E] SKAFANDR");
	UFont* F = ALunarHUD::TermFont();
	float TW = 0.f, TH = 0.f; C->StrLen(F, Prompt, TW, TH); TW *= 0.6f * S;
	H->DrawRect(FLinearColor(0.02f, 0.015f, 0.01f, 0.8f), C->SizeX * 0.5f - TW * 0.5f - 12.f * S, C->SizeY * 0.62f - 6.f * S, TW + 24.f * S, 34.f * S);
	H->DrawText(Prompt, FLinearColor(1.f, 0.62f, 0.16f), C->SizeX * 0.5f - TW * 0.5f, C->SizeY * 0.62f, F, 0.6f * S);
}

void ALunarSuit::TestLayout()
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	AMyProjectCharacter* Me = PC ? Cast<AMyProjectCharacter>(PC->GetPawn()) : nullptr;
	if (!Me) { return; }
	const FVector At = Tf.TransformPosition(FVector(260.f, 60.f, 110.f));
	Me->SetActorLocation(At, false, nullptr, ETeleportType::TeleportPhysics);
	Me->SetActorRotation(FRotator(0.f, (Tf.TransformPosition(FVector(0.f, 0.f, 0.f)) - At).Rotation().Yaw, 0.f)); Me->PlanetLookDown(12.f);
}

static FAutoConsoleCommandWithWorldAndArgs GSuitCmd(TEXT("lunar.suit"), TEXT("lunar.suit room|max|reset"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
	{
		ALunarSuit* S = ALunarSuit::Get(W);
		ULunarEconomySubsystem* Eco = W ? W->GetSubsystem<ULunarEconomySubsystem>() : nullptr;
		if (!S || !Eco || !A.Num()) { return; }
		if (A[0] == TEXT("room")) { S->TestLayout(); }
		else { for (int32 K = 0; K < LunarSuit::Count; ++K) { Eco->SetLevel(LunarSuit::Ups[K].Level, A[0] == TEXT("max") ? LunarSuit::MaxLevel : 0); } }
	}));

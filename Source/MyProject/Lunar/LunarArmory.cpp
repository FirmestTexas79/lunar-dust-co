#include "Lunar/LunarArmory.h"
#include "Lunar/LunarPlanet.h"
#include "Lunar/LunarHUD.h"
#include "Lunar/LunarAudio.h"
#include "Lunar/LunarEconomySubsystem.h"
#include "MyProjectCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "HAL/IConsoleManager.h"
#include "UnrealClient.h"
#include "Misc/Paths.h"
#include "Misc/App.h"
#include "Camera/CameraActor.h"
#include "GameFramework/PlayerController.h"

namespace LunarWeapons
{
	const FDef Defs[Count] = {
		{ TEXT("Páčidlo"), TEXT("SM_Wpn_Crowbar"), TEXT("wpn_crowbar"), 45.f, 0.55f, false, 0.0, FVector(26.f, 22.f, -26.f), FRotator(38.f, -14.f, 0.f), FVector(52.f, 0.f, 0.f), 1.f },
		{ TEXT("Signálka"), TEXT("SM_Wpn_Pistol"), TEXT("wpn_pistol"), 34.f, 0.32f, false, 0.0, FVector(36.f, 17.f, -13.f), FRotator(2.f, -2.f, 0.f), FVector(20.f, 0.f, 4.2f), 0.75f },
		{ TEXT("Nýtovačka NV-2"), TEXT("SM_Wpn_Rifle"), TEXT("wpn_rifle"), 13.f, 0.09f, true, 15000.0, FVector(34.f, 15.f, -15.f), FRotator(1.f, -2.f, 0.f), FVector(44.f, 0.f, 6.f), 1.35f },
	};
	bool Has(const ULunarEconomySubsystem* Eco, int32 I) { return I == 0 || (Eco && Eco->GetLevel(Owned(I)) > 0); }
	int32 Equipped(const ULunarEconomySubsystem* Eco) { const int32 G = Eco ? Eco->GetLevel(Gun) : 0; return G >= 1 && G < Count && Has(Eco, G) ? G : 0; }
}

ALunarArmory::ALunarArmory()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

ALunarArmory* ALunarArmory::Get(const UWorld* W)
{
	return W && TActorIterator<ALunarArmory>(const_cast<UWorld*>(W)) ? *TActorIterator<ALunarArmory>(const_cast<UWorld*>(W)) : nullptr;
}

void ALunarArmory::Init(ALunarPlanet* InPlanet)
{
	Planet = InPlanet;
	Pistol = NewObject<UStaticMeshComponent>(this);
	Pistol->SetupAttachment(RootComponent);
	Pistol->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Art/Meshes/SM_Wpn_Pistol.SM_Wpn_Pistol")));
	Pistol->SetCollisionEnabled(ECollisionEnabled::QueryOnly); Pistol->SetCollisionResponseToAllChannels(ECR_Ignore); Pistol->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	Pistol->RegisterComponent();
	Glint = NewObject<UPointLightComponent>(this);                        // studené světélko z patrony: ať ji hráč na stole zahlédne
	Glint->SetupAttachment(Pistol); Glint->SetRelativeLocation(FVector(6.f, 4.f, 8.f));
	Glint->SetIntensityUnits(ELightUnits::Candelas); Glint->SetIntensity(1.5f); Glint->SetAttenuationRadius(120.f);
	Glint->SetLightColor(FLinearColor(0.6f, 0.75f, 1.f)); Glint->SetCastShadows(false); Glint->RegisterComponent();
}

FVector ALunarArmory::PistolSpot() const { return Pistol ? Pistol->GetComponentLocation() : FVector::ZeroVector; }

void ALunarArmory::PlaceOnTable()
{
	// stůl s hologramem v místnosti s VYLEPŠENÍM; deska se najde paprskem shora kousek vedle koule
	const ALunarPlanet* Pl = Planet.Get();
	if (!Pl || !Pistol) { return; }
	const FVector XY = Pl->PoleTop() + FVector(LunarBase::HexX - 520.0 - 75.0, 35.0, 0.0);
	FHitResult H;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ArmoryTable), false, this);
	if (APawn* P = UGameplayStatics::GetPlayerPawn(this, 0)) { Q.AddIgnoredActor(P); }
	const bool bHit = GetWorld()->LineTraceSingleByChannel(H, XY + FVector(0, 0, 220.0), XY, ECC_Visibility, Q);
	Pistol->SetWorldLocationAndRotation((bHit ? FVector(H.ImpactPoint) : XY + FVector(0, 0, 95.0)) + FVector(0, 0, 3.0), FRotator(0.f, 115.f, 90.f)); // leží na boku
	bPlaced = true;
}

void ALunarArmory::Tick(float Dt)
{
	Super::Tick(Dt);
	T += Dt;
	const ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	const bool bThere = Eco && !LunarWeapons::Has(Eco, 1);
	if (bThere && !bPlaced && T > 1.f) { PlaceOnTable(); }               // až stojí základna (stůl má kolizi)
	if (Pistol) { Pistol->SetVisibility(bThere && bPlaced, true); Pistol->SetCollisionEnabled(bThere ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision); }
	if (Glint) { Glint->SetIntensity(1.2f + 0.6f * FMath::Sin(T * 2.3f)); }
}

bool ALunarArmory::UsePickup(UPrimitiveComponent* Hit, const FVector& PlayerPos)
{
	ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	if (!Eco || !Pistol || !bPlaced || LunarWeapons::Has(Eco, 1)) { return false; }
	if (Hit != Pistol && FVector::Dist(PlayerPos, Pistol->GetComponentLocation()) > 220.f) { return false; }
	Eco->SetLevel(LunarWeapons::Owned(1), 1);
	if (LunarWeapons::Equipped(Eco) == 0) { Eco->SetLevel(LunarWeapons::Gun, 1); }
	LunarAudio::Play2D(this, TEXT("SFX_Clunk"), 0.7f, 1.3f);
	Eco->ShowMessage(FText::FromString(TEXT("Signální pistole ze záchranné sady. V patroně místo světlice něco studeně svítí. (4 nebo PMB: vytáhnout a střílet)")), 6.f);
	return true;
}

void ALunarArmory::Draw(ALunarHUD* H)
{
	UCanvas* C = H ? H->GetCv() : nullptr;
	const APawn* Me = H ? H->GetOwningPawn() : nullptr;
	const ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	if (!C || !Me || !GEngine || !Pistol || !bPlaced || !Eco || LunarWeapons::Has(Eco, 1)) { return; }
	if (FVector::Dist(Me->GetActorLocation(), Pistol->GetComponentLocation()) > 260.f) { return; }
	const FVector P = C->Project(Pistol->GetComponentLocation() + FVector(0, 0, 40.0));
	if (P.Z <= 0.f) { return; }
	const float S = C->SizeY / 720.f;
	const FString Tx = TEXT("[E] Vzít pistoli");
	float W = 0.f, Hh = 0.f; H->GetTextSize(Tx, W, Hh, GEngine->GetLargeFont(), 0.6f * S);
	H->DrawText(Tx, FLinearColor(0, 0, 0), P.X - W * 0.5f + 2, P.Y + 2, GEngine->GetLargeFont(), 0.6f * S);
	H->DrawText(Tx, FLinearColor(0.75f, 0.88f, 1.f), P.X - W * 0.5f, P.Y, GEngine->GetLargeFont(), 0.6f * S);
}

// lunar.weapontest [shot]: pistole na stole (snímek), sebrání, v ruce pistole / páčidlo / nýtovačka (snímky), inventář (snímek).
static FAutoConsoleCommandWithWorldAndArgs GWeaponTest(TEXT("lunar.weapontest"), TEXT("Headless test of weapons and the inventory"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* W)
	{
		static FTimerHandle H1, H2, Hs;
		static int32 N = 0;
		static bool bShot = false;
		static TWeakObjectPtr<ACameraActor> Cam;
		bShot = Args.Contains(TEXT("shot")); N = 0;
		W->GetTimerManager().SetTimer(H1, FTimerDelegate::CreateLambda([W]()
		{
			ALunarPlanet* Pl = TActorIterator<ALunarPlanet>(W) ? *TActorIterator<ALunarPlanet>(W) : nullptr;
			ALunarArmory* A = ALunarArmory::Get(W);
			APlayerController* PC = W->GetFirstPlayerController();
			AMyProjectCharacter* Me = PC ? Cast<AMyProjectCharacter>(PC->GetPawn()) : nullptr;
			ULunarEconomySubsystem* Eco = W->GetSubsystem<ULunarEconomySubsystem>();
			if (!Pl || !A || !Me || !Eco) { UE_LOG(LogTemp, Display, TEXT("Lunar: weapontest missing")); FPlatformMisc::RequestExit(false); return; }
			Eco->SetLevel(LunarWeapons::Owned(1), 0); Eco->SetLevel(LunarWeapons::Owned(2), 0); Eco->SetLevel(LunarWeapons::Gun, 0);
			Cam = W->SpawnActor<ACameraActor>(Pl->PoleTop(), FRotator::ZeroRotator);
			W->GetTimerManager().SetTimer(H2, FTimerDelegate::CreateLambda([W, Pl, A, PC, Me, Eco]()
			{
				++N;
				auto Snap = [&](const TCHAR* Name) { if (bShot) { const FString F = FPaths::ProjectSavedDir() / FString::Printf(TEXT("Screenshots/wpn_%02d_%s.png"), N, Name); W->GetTimerManager().SetTimer(Hs, FTimerDelegate::CreateLambda([F]() { FScreenshotRequest::RequestScreenshot(F, true, false); }), 0.9f, false); } };
				auto Log = [&](const TCHAR* What) { UE_LOG(LogTemp, Display, TEXT("Lunar: weapontest t=%d %s own1=%d own2=%d gun=%d hand=%d credits=%.0f"), N, What, LunarWeapons::Has(Eco, 1), LunarWeapons::Has(Eco, 2), LunarWeapons::Equipped(Eco), Me->GetHand(), Eco->GetCredits()); };
				const FVector P = A->PistolSpot();
				if (N == 2) { Cam->SetActorLocationAndRotation(P + FVector(-110.0, -70.0, 70.0), (P - (P + FVector(-110.0, -70.0, 70.0))).Rotation()); PC->SetViewTargetWithBlend(Cam.Get(), 0.f); Log(TEXT("pistol on table")); Snap(TEXT("table")); }
				if (N == 4) { PC->SetViewTargetWithBlend(Me, 0.f); const bool bOk = A->UsePickup(nullptr, P); Log(*FString::Printf(TEXT("pickup=%d"), bOk)); Me->SetActorLocation(Pl->PoleTop() + FVector(0.0, 1500.0, 120.0)); }
				if (N == 5) { Me->TestHand(2); }
				if (N == 6) { Log(TEXT("pistol in hand")); Snap(TEXT("pistol")); }
				if (N == 7) { Me->TestHand(1); }
				if (N == 8) { Log(TEXT("crowbar in hand")); Snap(TEXT("crowbar")); }
				if (N == 9) { Eco->AddCredits(20000.0); Eco->SetLevel(LunarWeapons::Owned(2), 1); Eco->SetLevel(LunarWeapons::Gun, 2); Me->TestHand(2); }
				if (N == 10) { Log(TEXT("rifle in hand")); Snap(TEXT("rifle")); }
				if (N == 11) { Me->TestHand(0); if (ALunarHUD* Hud = Cast<ALunarHUD>(PC->GetHUD())) { Hud->bInventory = true; } }
				if (N == 12) { Log(TEXT("inventory")); Snap(TEXT("inventory")); }
				if (N == 13) { if (ALunarHUD* Hud = Cast<ALunarHUD>(PC->GetHUD())) { Hud->bInventory = false; } Log(TEXT("end")); }
				if (N == 14) { if (FApp::IsUnattended()) { FPlatformMisc::RequestExit(false); } else { W->GetTimerManager().ClearTimer(H2); if (Cam.IsValid()) { Cam->Destroy(); } } }
			}), 1.5f, true);
		}), 7.f, false);
	}));

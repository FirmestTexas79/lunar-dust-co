#include "Lunar/LunarHideSpot.h"
#include "Lunar/LunarPlanet.h"
#include "Lunar/LunarHUD.h"
#include "Lunar/LunarAudio.h"
#include "Lunar/LunarVisual.h"
#include "Lunar/LunarEconomySubsystem.h"
#include "Lunar/EnemyUnit.h"
#include "Lunar/DayNightDirector.h"
#include "MyProjectCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/AudioComponent.h"
#include "Components/TextRenderComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Engine/StaticMesh.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "HAL/IConsoleManager.h"
#include "UnrealClient.h"
#include "Misc/Paths.h"
#include "Misc/App.h"
#include "Camera/CameraActor.h"
#include "TimerManager.h"

namespace
{
	const TCHAR* const HsMesh[3] = { TEXT("SM_HideLocker"), TEXT("SM_HideCrate"), TEXT("SM_HideRover") };
	const FVector HsEye[3] = { FVector(5, 0, 162), FVector(-70, 0, 78), FVector(-30, 0, 32) };      // oko uvnitř (cm, vůči úkrytu)
	const float HsMouth[3] = { 120.f, 230.f, 220.f };                                                // jak daleko před úkrytem se vylézá
	const TCHAR* const HsName[3] = { TEXT("Zalézt do skříně"), TEXT("Zalézt do kontejneru"), TEXT("Zalézt pod vrak") };
	struct FSpot { double X, Y, Yaw; int32 Type; };
	// od PoleTop (cm): skříň v hale, skříně u plošiny, kontejnery a vraky dál na pláni
	const FSpot HsSpots[] = {
		{ -445, 470, 270, 0 }, { -1400, 1600, 45, 0 }, { 3600, -2800, 135, 0 }, { -4300, 1200, 0, 0 },
		{ 6200, 2500, 30, 1 }, { -6800, -3000, 200, 1 }, { 1500, -7200, 120, 1 }, { 3200, 6400, 250, 1 },
		{ 9500, -1500, 80, 2 }, { -2500, 9800, 260, 2 }, { -9500, 5200, 10, 2 }, { 7800, -6900, 300, 2 } };
}

ALunarHideSpot::ALunarHideSpot()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void ALunarHideSpot::SpawnAll(UWorld* W, ALunarPlanet* Pl)
{
	if (!W || !Pl) { return; }
	for (const FSpot& S : HsSpots)
	{
		FVector At = Pl->PoleTop() + FVector(S.X, S.Y, 0.0);
		FVector Up = (At - Pl->Center()).GetSafeNormal();
		At = Pl->SurfacePoint(Up);
		FHitResult H; FCollisionQueryParams Q(SCENE_QUERY_STAT(HideGround), true);
		if (W->LineTraceSingleByChannel(H, At + Up * 400.0, At - Up * 600.0, ECC_Visibility, Q)) { At = H.ImpactPoint; Up = (Up * 0.3 + FVector(H.ImpactNormal) * 0.7).GetSafeNormal(); } // podlaha / svah: leží po terénu
		const FVector Fw = FVector(FMath::Cos(FMath::DegreesToRadians(S.Yaw)), FMath::Sin(FMath::DegreesToRadians(S.Yaw)), 0.0);
		const FQuat Rot = FRotationMatrix::MakeFromZX(Up, Fw - Up * FVector::DotProduct(Fw, Up)).ToQuat();
		if (ALunarHideSpot* Hs = W->SpawnActor<ALunarHideSpot>(At, Rot.Rotator())) { Hs->Setup(S.Type); }
	}
}

void ALunarHideSpot::Setup(int32 InType)
{
	Type = FMath::Clamp(InType, 0, 2);
	auto Mesh = [&](const TCHAR* N) { return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Art/Meshes/%s.%s"), N, N)); };
	Body = NewObject<UStaticMeshComponent>(this);
	Body->SetStaticMesh(Mesh(HsMesh[Type])); Body->SetupAttachment(RootComponent);
	Body->SetCollisionProfileName(TEXT("BlockAll")); Body->SetCastShadow(true); Body->RegisterComponent();
	if (Type == 0)
	{
		Door = NewObject<UStaticMeshComponent>(this);
		Door->SetStaticMesh(Mesh(TEXT("SM_HideLockerDoor"))); Door->SetupAttachment(RootComponent);
		Door->SetRelativeLocation(FVector(40, -45, 8)); Door->SetCollisionProfileName(TEXT("BlockAll")); Door->SetCastShadow(true); Door->RegisterComponent();
		UTextRenderComponent* Tx = NewObject<UTextRenderComponent>(this);
		Tx->SetupAttachment(Door); Tx->SetRelativeLocation(FVector(5.5f, 45.f, 195.f));
		Tx->SetText(FText::FromString(TEXT("ÚKRYT"))); Tx->SetTextRenderColor(FColor(30, 20, 10)); Tx->SetHorizontalAlignment(EHTA_Center); Tx->SetVerticalAlignment(EVRTA_TextCenter);
		Tx->SetWorldSize(9.f); Tx->SetCollisionEnabled(ECollisionEnabled::NoCollision); Tx->RegisterComponent();
		Beacon = NewObject<UPointLightComponent>(this);
		Beacon->SetupAttachment(RootComponent); Beacon->SetRelativeLocation(FVector(0, 0, 252));
		Beacon->SetIntensityUnits(ELightUnits::Candelas); Beacon->SetIntensity(1.5f); Beacon->SetAttenuationRadius(260.f);
		Beacon->SetLightColor(FLinearColor(1.f, 0.45f, 0.1f)); Beacon->SetCastShadows(false); Beacon->RegisterComponent();
	}
	Heart = LunarAudio::MakeLoop(RootComponent, TEXT("SFX_Cine_Heart_Loop"), 0.9f, 0.f);
}

ALunarHideSpot* ALunarHideSpot::Nearest(const UWorld* W, const FVector& P, float Range)
{
	ALunarHideSpot* Best = nullptr; float Bd = Range;
	for (ALunarHideSpot* S : TActorRange<ALunarHideSpot>(const_cast<UWorld*>(W))) { const float D = static_cast<float>(FVector::Dist(P, S->Mouth())); if (D < Bd) { Bd = D; Best = S; } }
	return Best;
}

ALunarHideSpot* ALunarHideSpot::Occupied(const UWorld* W)
{
	for (ALunarHideSpot* S : TActorRange<ALunarHideSpot>(const_cast<UWorld*>(W))) { if (S->bOccupied) { return S; } }
	return nullptr;
}

FVector ALunarHideSpot::Mouth() const { return GetActorLocation() + Front() * HsMouth[Type] + GetActorUpVector() * 90.0; }
FVector ALunarHideSpot::Eye() const { return GetActorTransform().TransformPosition(HsEye[Type]); }

bool ALunarHideSpot::Prompt(const FVector& P, FVector& At, FString& Label) const
{
	if (bOccupied || FVector::Dist(P, Mouth()) > 230.f) { return false; }
	At = GetActorLocation() + Front() * (HsMouth[Type] * 0.5f) + GetActorUpVector() * (Type == 0 ? 170.0 : 110.0); Label = FString(HsName[Type]) + (bAir ? TEXT("  ·  O2 PLNÁ") : TEXT("  ·  O2 PRÁZDNÁ"));
	return true;
}

static uint64 GHsExitFrame = 0;

bool ALunarHideSpot::UseE(UWorld* W, AMyProjectCharacter* Ch)
{
	if (!W || !Ch || Ch->IsDriving()) { return false; }
	if (ALunarHideSpot* In = Occupied(W)) { In->Exit(false); return true; }
	if (GFrameCounter - GHsExitFrame < 3) { return true; }                // právě vylezl (E obsloužil úkryt sám): nezalézt hned zpátky
	ALunarHideSpot* S = Nearest(W, Ch->GetActorLocation(), 230.f);
	if (!S) { return false; }
	S->Enter(Ch);
	return true;
}

void ALunarHideSpot::Enter(AMyProjectCharacter* Ch)
{
	if (ULunarEconomySubsystem* Ec = GetWorld()->GetSubsystem<ULunarEconomySubsystem>()) { Ec->SetLevel(FName(TEXT("hid")), 1); } // úkol ze správy stanice
	Who = Ch; bOccupied = true; Heard = 0.f; RipT = 0.f; InT = 0.f; bHoldBreath = false; bSeenEnter = false;
	for (const AEnemyUnit* E : TActorRange<AEnemyUnit>(GetWorld())) // kdo tě vidí zalézt, ví, kde jsi
	{
		if (E->IsHunting() && !E->IsDead() && FVector::Dist(E->GetActorLocation(), Ch->GetActorLocation()) < 1100.0) { bSeenEnter = true; }
	}
	Ch->HideSpot = this; EnterT = T;
	if (bAir && Ch->O2 < 99.f) // vzduchová kapsa: láhev doplněna, do dalšího dne prázdná
	{
		bAir = false; Ch->O2 = 100.f;
		LunarAudio::Play2D(this, TEXT("SFX_Clunk"), 0.6f, 0.5f);
		if (ULunarEconomySubsystem* Ea = GetWorld()->GetSubsystem<ULunarEconomySubsystem>()) { Ea->ShowMessage(FText::FromString(TEXT("Vzduchová kapsa úkrytu: láhev doplněna. Další bude až zítra.")), 4.f); }
	}
	Ch->SetCine(true, false);
	Ch->SetActorEnableCollision(false);
	Ch->GetCharacterMovement()->DisableMovement(); Ch->GetCharacterMovement()->Velocity = FVector::ZeroVector;
	Ch->SetActorLocationAndRotation(Eye() - GetActorUpVector() * 64.0, FRotationMatrix::MakeFromZX(GetActorUpVector(), Front()).ToQuat(), false, nullptr, ETeleportType::TeleportPhysics);
	if (APlayerController* PC = Cast<APlayerController>(Ch->GetController())) { PC->SetIgnoreMoveInput(true); PC->SetControlRotation(Front().Rotation()); }
	DoorGoal = 1.f;                                                    // dvířka: otevřít, zavřít za sebou
	LunarAudio::PlayAt(this, Type == 0 ? TEXT("SFX_Door_Open") : TEXT("SFX_Clunk"), GetActorLocation(), 0.7f, 2000.f);
	LunarAudio::SetOn(Heart, true);
	if (bSeenEnter) { if (ULunarEconomySubsystem* E = GetWorld()->GetSubsystem<ULunarEconomySubsystem>()) { E->ShowMessage(FText::FromString(TEXT("Viděl tě zalézt dovnitř...")), 3.f); } }
}

void ALunarHideSpot::Exit(bool bPulled)
{
	AMyProjectCharacter* Ch = Who.Get();
	bOccupied = false; bHoldBreath = false; DoorGoal = 1.f; Shake = 0.f;
	LunarAudio::SetOn(Heart, false, 0.6f);
	if (!Ch) { return; }
	Ch->HideSpot = nullptr;
	Ch->SetCine(false, false);
	Ch->SetActorEnableCollision(true);
	Ch->SetActorLocationAndRotation(GetActorLocation() + Front() * HsMouth[Type] + GetActorUpVector() * 100.0, FRotationMatrix::MakeFromZX(GetActorUpVector(), Front()).ToQuat(), false, nullptr, ETeleportType::TeleportPhysics);
	Ch->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	if (APlayerController* PC = Cast<APlayerController>(Ch->GetController())) { PC->SetIgnoreMoveInput(false); }
	LunarAudio::PlayAt(this, bPulled ? TEXT("SFX_Catch_Grab") : (Type == 0 ? TEXT("SFX_Door_Open") : TEXT("SFX_Clunk")), GetActorLocation(), 0.8f, 2500.f);
	Who.Reset();
}

bool ALunarHideSpot::Rip(AEnemyUnit* By, float Dt)
{
	RipT += Dt; Shake = FMath::Min(1.f, RipT / 3.f);
	GaspT -= Dt;
	if (GaspT <= 0.f) { GaspT = FMath::FRandRange(0.25f, 0.7f); LunarAudio::PlayAt(this, FMath::FRand() < 0.5f ? TEXT("SFX_Chitin") : TEXT("SFX_Clunk"), GetActorLocation() + GetActorUpVector() * 120.0, 1.f, 2500.f); }
	if (RipT < 3.2f) { return false; }
	AMyProjectCharacter* Ch = Who.Get();
	Exit(true);
	if (Ch)
	{
		Ch->Bitten(0.4f, By ? By->GetActorLocation() : GetActorLocation());
		if (ULunarEconomySubsystem* E = GetWorld()->GetSubsystem<ULunarEconomySubsystem>()) { E->ShowMessage(FText::FromString(TEXT("Rozervalo to úkryt a vytáhlo tě ven!")), 3.f); }
	}
	return true;
}

void ALunarHideSpot::Tick(float Dt)
{
	Super::Tick(Dt);
	T += Dt;
	if (const ADayNightDirector* ADN = TActorIterator<ADayNightDirector>(GetWorld()) ? *TActorIterator<ADayNightDirector>(GetWorld()) : nullptr; ADN && ADN->GetDay() != AirDay) { AirDay = ADN->GetDay(); bAir = true; }   // nový den: kapsa zase plná
	if (bOccupied && Who.IsValid() && T - EnterT > 0.4f) // vylézt: E (nebo mezerník dlouze) obslouží úkryt sám, postava je v cutscéně a E nečte
	{
		if (const APlayerController* PC = Cast<APlayerController>(Who->GetController()); PC && PC->WasInputKeyJustPressed(EKeys::E)) { Exit(false); GHsExitFrame = GFrameCounter; return; }
	}
	if (Door) // dvířka skříně: pootevřou se při vstupu a výstupu, při rvaní cukají
	{
		DoorT = FMath::FInterpConstantTo(DoorT, DoorGoal, Dt, 3.f);
		if (DoorT >= 0.99f && DoorGoal > 0.5f) { DoorGoal = 0.f; }
		const float Jolt = Shake > 0.f ? Shake * 8.f * FMath::Abs(FMath::Sin(T * 23.f)) : 0.f;
		Door->SetRelativeRotation(FRotator(0.f, -95.f * FMath::SmoothStep(0.f, 1.f, DoorT) - Jolt, 0.f));
	}
	if (Beacon) { Beacon->SetIntensity(bOccupied ? 0.f : 1.5f * (0.6f + 0.4f * FMath::Sin(T * 1.7f))); }
	if (!bOccupied) { RipT = FMath::Max(0.f, RipT - Dt); Shake = FMath::Max(0.f, Shake - Dt); return; }
	AMyProjectCharacter* Ch = Who.Get();
	if (!Ch) { bOccupied = false; return; }
	InT += Dt;
	APlayerController* PC = Cast<APlayerController>(Ch->GetController());
	// dech: mezerník = zadržet (bere výdrž), bez výdrže zalapáš po dechu
	bHoldBreath = PC && PC->IsInputKeyDown(EKeys::SpaceBar) && Ch->Stamina > 0.f;
	if (bHoldBreath) { Ch->Stamina = FMath::Max(0.f, Ch->Stamina - 14.f * Dt); Ch->StamCool = 1.f; if (Ch->Stamina <= 0.f) { GaspT = 0.f; LunarAudio::Play2D(this, TEXT("SFX_Cine_Breath"), 1.f, 1.2f); Heard = 2.f; } }
	// nejbližší lovící pavouk: srdce bije rychleji a hlasitěji; zblízka slyší dech
	Near = 99999.f;
	for (const AEnemyUnit* E : TActorRange<AEnemyUnit>(GetWorld())) { if (!E->IsDead() && E->IsHunting()) { Near = FMath::Min(Near, static_cast<float>(FVector::Dist(E->GetActorLocation(), GetActorLocation()))); } }
	const float Fear = FMath::Clamp(1.f - (Near - 300.f) / 2500.f, 0.f, 1.f);
	if (Heart) { Heart->AdjustVolume(0.2f, 0.25f + 0.75f * Fear); Heart->SetPitchMultiplier(0.9f + 0.7f * Fear); }
	if (Near < 450.f && !bHoldBreath) { Heard += Dt; } else { Heard = FMath::Max(0.f, Heard - Dt * 0.3f); }
	if (Heard > 2.5f) { bSeenEnter = true; }                          // uslyšel tě: ví, kde jsi
}

bool ALunarHideSpot::Draw(ALunarHUD* H)
{
	UCanvas* C = H ? H->GetCv() : nullptr;
	AMyProjectCharacter* Ch = Who.Get();
	if (!C || !bOccupied || !Ch || !GEngine) { return false; }
	const float SX = C->SizeX, SY = C->SizeY, S = SY / 720.f;
	const FLinearColor Blk(0.f, 0.f, 0.f, 0.97f);
	const float Jx = Shake * 6.f * S * FMath::Sin(T * 31.f), Jy = Shake * 4.f * S * FMath::Sin(T * 27.f);
	if (Type == 0) // štěrbiny ve dvířkách
	{
		const float Top = SY * 0.36f + Jy, Gap = SY * 0.035f, Bar = SY * 0.028f, L = SX * 0.2f + Jx, Wd = SX * 0.6f;
		H->DrawRect(Blk, 0, 0, SX, Top);
		float Y = Top;
		for (int32 K = 0; K < 6; ++K) { Y += Gap; H->DrawRect(Blk, 0, Y, SX, K < 5 ? Bar : SY - Y); Y += Bar; }
		H->DrawRect(Blk, 0, Top, L, SY - Top); H->DrawRect(Blk, L + Wd, Top, SX - L - Wd, SY - Top);
	}
	else if (Type == 1) // kontejner: tmavé nitro kolem otvoru
	{
		const float X0 = SX * 0.16f + Jx, X1 = SX * 0.84f + Jx, Y0 = SY * 0.2f + Jy, Y1 = SY * 0.86f + Jy;
		H->DrawRect(Blk, 0, 0, SX, Y0); H->DrawRect(Blk, 0, Y1, SX, SY - Y1); H->DrawRect(Blk, 0, Y0, X0, Y1 - Y0); H->DrawRect(Blk, X1, Y0, SX - X1, Y1 - Y0);
		for (int32 K = 1; K < 8; ++K) { const float E = K * 10.f * S; H->DrawRect(FLinearColor(0, 0, 0, 0.12f), X0, Y0, E, Y1 - Y0); H->DrawRect(FLinearColor(0, 0, 0, 0.12f), X1 - E, Y0, E, Y1 - Y0); }
	}
	else // pod vrakem: úzká škvíra nad zemí
	{
		const float Y0 = SY * 0.38f + Jy, Y1 = SY * 0.74f + Jy;
		H->DrawRect(Blk, 0, 0, SX, Y0); H->DrawRect(Blk, 0, Y1, SX, SY - Y1);
		for (const float X : { SX * 0.22f, SX * 0.71f }) { H->DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.9f), X + Jx, Y0, SX * 0.07f, Y1 - Y0); } // kola
	}
	if (bHoldBreath) { for (int32 K = 0; K < 8; ++K) { const float E = (0.03f + 0.02f * K) * SX; H->DrawRect(FLinearColor(0, 0, 0, 0.1f), 0, 0, E, SY); H->DrawRect(FLinearColor(0, 0, 0, 0.1f), SX - E, 0, E, SY); } }
	UFont* F = ALunarHUD::TermFont();
	const FString Hint = TEXT("[E] vylézt     [MEZERNÍK] zadržet dech");
	float Tw = 0.f, Th = 0.f; H->GetTextSize(Hint, Tw, Th, F, 0.85f * S);
	H->DrawText(Hint, FLinearColor(0.85f, 0.85f, 0.85f, InT < 6.f ? 0.95f : 0.6f), (SX - Tw) * 0.5f, SY - 80 * S, F, 0.85f * S);
	const float W = 240.f * S, X = (SX - W) * 0.5f, Y = SY - 88 * S;                       // dech = výdrž
	H->DrawRect(FLinearColor(0, 0, 0, 0.7f), X - 2 * S, Y - 2 * S, W + 4 * S, 10 * S);
	H->DrawRect(bHoldBreath ? FLinearColor(0.5f, 0.75f, 1.f) : FLinearColor(0.35f, 0.4f, 0.5f), X, Y, W * Ch->Stamina / 100.f, 6 * S);
	if (Heard > 0.2f) { const FString Ex = Heard > 1.5f ? TEXT("!!") : TEXT("!"); H->GetTextSize(Ex, Tw, Th, F, 1.4f * S); H->DrawText(Ex, FLinearColor(0.9f, 0.15f, 0.1f, FMath::Min(1.f, Heard)), (SX - Tw) * 0.5f, SY * 0.12f, F, 1.4f * S); }
	return true;
}

// lunar.hidetest [shot]: noc, hráč u skříně v hale / kontejneru / vraku: zaleze (snímek z úkrytu), vyleze. Pak pavouk, který ho viděl
// zalézt (rve úkryt a vytáhne ho), a pavouk, který neviděl (hráč zadržuje dech, ztratí stopu).
static FAutoConsoleCommandWithWorldAndArgs GHideTest(TEXT("lunar.hidetest"), TEXT("Headless test of hiding spots"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* W)
	{
		static FTimerHandle H1; static int32 N = 0; static bool bShot = false; static TWeakObjectPtr<AEnemyUnit> Sp; static TWeakObjectPtr<ACameraActor> Cam;
		N = 0; bShot = Args.Contains(TEXT("shot"));
		W->GetTimerManager().SetTimer(H1, FTimerDelegate::CreateLambda([W]()
		{
			++N;
			APlayerController* PC = W->GetFirstPlayerController();
			AMyProjectCharacter* Me = PC ? Cast<AMyProjectCharacter>(PC->GetPawn()) : nullptr;
			ALunarPlanet* Pl = TActorIterator<ALunarPlanet>(W) ? *TActorIterator<ALunarPlanet>(W) : nullptr;
			TArray<ALunarHideSpot*> All; for (ALunarHideSpot* S : TActorRange<ALunarHideSpot>(W)) { All.Add(S); }
			if (!Me || !Pl || All.Num() < 12) { UE_LOG(LogTemp, Display, TEXT("Lunar: hidetest missing spots=%d"), All.Num()); if (!GIsEditor) { FPlatformMisc::RequestExit(false); } return; }
			auto Shot = [&](const TCHAR* Nm) { if (bShot) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Screenshots/hide_%02d_%s.png"), N, Nm), true, false); } };
			ALunarHideSpot* In = ALunarHideSpot::Occupied(W);
			auto Log = [&](const TCHAR* What) { UE_LOG(LogTemp, Display, TEXT("Lunar: hidetest t=%d %s hidden=%d seen=%d heard=%.1f rip=%.1f hunt=%d hp=%.0f stam=%.0f"), N, What, In != nullptr, In ? In->bSeenEnter : 0, In ? In->Heard : 0.f, In ? In->RipT : 0.f, Sp.IsValid() ? Sp->IsHunting() : -1, Me->HP, Me->Stamina); };
			auto Look = [&](ALunarHideSpot* S) // snímek úkrytu zvenku
			{
				if (!Cam.IsValid()) { Cam = W->SpawnActor<ACameraActor>(S->GetActorLocation(), FRotator::ZeroRotator); }
				const FVector From = S->GetActorLocation() + S->Front() * 520.0 + S->GetActorRightVector() * 330.0 + S->GetActorUpVector() * 260.0;
				Cam->SetActorLocationAndRotation(From, (S->GetActorLocation() + S->GetActorUpVector() * 90.0 - From).Rotation()); PC->SetViewTargetWithBlend(Cam.Get(), 0.f);
			};
			const int32 Pick[3] = { 0, 4, 8 };                                                    // skříň v hale, kontejner, vrak
			if (N <= 9)
			{
				ALunarHideSpot* S = All[Pick[(N - 1) / 3]];
				const int32 Ph = (N - 1) % 3;
				if (Ph == 0) { Look(S); Me->SetActorLocation(S->Mouth()); Log(TEXT("outside")); Shot(TEXT("outside")); }
				if (Ph == 1) { PC->SetViewTargetWithBlend(Me, 0.f); ALunarHideSpot::UseE(W, Me); In = ALunarHideSpot::Occupied(W); Log(TEXT("enter")); Shot(TEXT("inside")); }
				if (Ph == 2) { ALunarHideSpot::UseE(W, Me); In = ALunarHideSpot::Occupied(W); Log(TEXT("exit")); }
			}
			ALunarHideSpot* Crate = All[4];
			if (N == 11) // pavouk vidí, jak zalézáš
			{
				Me->SetActorLocation(Crate->Mouth());
				if (AEnemyUnit* E = W->SpawnActor<AEnemyUnit>(Crate->Mouth() + Crate->Front() * 700.0, FRotator::ZeroRotator)) { E->Init(TActorIterator<ADayNightDirector>(W) ? *TActorIterator<ADayNightDirector>(W) : nullptr, Pl->PoleTop(), 60.f, 250.f, 5.0); E->InitSpider(Pl); Sp = E; }
				Me->bFlash = true;
			}
			if (N == 13) { Me->bFlash = false; ALunarHideSpot::UseE(W, Me); In = ALunarHideSpot::Occupied(W); Log(TEXT("seen entering")); }
			if (N == 15 || N == 17) { Log(TEXT("ripping")); Shot(TEXT("rip")); }
			if (N == 19) { Log(TEXT("pulled out?")); if (Sp.IsValid()) { Sp->Destroy(); } }
			if (N == 21) { Me->HP = 100.f; Me->Stamina = 100.f; ALunarHideSpot::UseE(W, Me); In = ALunarHideSpot::Occupied(W); if (AEnemyUnit* E = W->SpawnActor<AEnemyUnit>(Crate->Mouth() + Crate->Front() * 300.0, FRotator::ZeroRotator)) { E->Init(TActorIterator<ADayNightDirector>(W) ? *TActorIterator<ADayNightDirector>(W) : nullptr, Pl->PoleTop(), 60.f, 0.f, 5.0); E->InitSpider(Pl); Sp = E; } Log(TEXT("hidden, unseen")); }
			if (N == 25) { Log(TEXT("unseen after 4 s")); }
			if (N == 27) { if (!GIsEditor) { FPlatformMisc::RequestExit(false); } }
		}), 1.f, true, 4.f);
	}));

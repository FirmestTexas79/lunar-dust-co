#include "Lunar/LunarBellwether.h"
#include "Lunar/LunarHideSpot.h"
#include "Lunar/LunarPlanet.h"
#include "Lunar/LunarHUD.h"
#include "Lunar/LunarAudio.h"
#include "Lunar/LunarStation.h"
#include "Lunar/LunarEconomySubsystem.h"
#include "Lunar/DayNightDirector.h"
#include "MyProjectCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/LocalLightComponent.h"
#include "Components/AudioComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/TextRenderComponent.h"
#include "GameFramework/PlayerController.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "UObject/UObjectIterator.h"
#include "Kismet/GameplayStatics.h"
#include "HAL/IConsoleManager.h"
#include "UnrealClient.h"
#include "Misc/Paths.h"
#include "Camera/CameraActor.h"
#include "InputCoreTypes.h"
#include "Engine/Font.h"
#include "Camera/CameraComponent.h"
#include "Misc/App.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace
{
	// póza: model a místa z make_bellwether_blender.py (BELL_SOCKETS, cm; osa Y obrácená proti Blenderu)
	const TCHAR* const BwPoseMesh[3] = { TEXT("SM_Bell_Stand"), TEXT("SM_Bell_Crouch"), TEXT("SM_Bell_Lean") };
	const FVector BwChest[3] = { FVector(36.3, 0, 408.9), FVector(61.9, 0, 227.2), FVector(72.1, 0, 378.4) };
	const FVector BwFace[3] = { FVector(61.0, 0, 462.3), FVector(104.1, 0, 250.3), FVector(141.1, 0.1, 375.5) };
	const FVector BwLook[3] = { FVector(0.958, 0, -0.287), FVector(0.944, 0, -0.33), FVector(0.871, -0.105, -0.479) };
	constexpr float BwCatchLen = 11.f;   // délka chycení [s]: drapne, pomalu zvedne, pomalu otočí, pomalu přitáhne k hvězdám
	const FName BwContacts(TEXT("bell_contacts")), BwMet(TEXT("bell_met"));
	const FLinearColor BwRed(1.f, 0.06f, 0.03f);

	UStaticMeshComponent* BwMesh(AActor* Owner, USceneComponent* Parent, const TCHAR* Name, const FVector& Loc = FVector::ZeroVector, const FRotator& Rot = FRotator::ZeroRotator)
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(Owner);
		C->SetupAttachment(Parent);
		C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Art/Meshes/%s.%s"), Name, Name)));
		C->SetRelativeLocationAndRotation(Loc, Rot);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCastShadow(true);
		C->RegisterComponent();
		return C;
	}

	FVector BwTangent(const FVector& Up, const FVector& V) { return (V - Up * FVector::DotProduct(V, Up)).GetSafeNormal(); }

	/** Zkomolený text vysílačky / konce: některé znaky přeskočí na šum. */
	FString BwGarble(const FString& S, float P)
	{
		static const TCHAR* const Junk = TEXT("#%&@$*+=<>/\\|01_~");
		FString O = S;
		for (int32 I = 0; I < O.Len(); ++I) { if (O[I] != ' ' && FMath::FRand() < P) { O[I] = Junk[FMath::RandRange(0, 16)]; } }
		return O;
	}
}

ALunarBellwether::ALunarBellwether()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetActorTickEnabled(true);
}

ALunarBellwether* ALunarBellwether::Get(const UWorld* W)
{
	return W && TActorIterator<ALunarBellwether>(const_cast<UWorld*>(W)) ? *TActorIterator<ALunarBellwether>(const_cast<UWorld*>(W)) : nullptr;
}

AMyProjectCharacter* ALunarBellwether::Player() const { return Cast<AMyProjectCharacter>(UGameplayStatics::GetPlayerPawn(this, 0)); }
FVector ALunarBellwether::BodyLocation() const { return Body ? Body->GetComponentLocation() : FVector::ZeroVector; }
FVector ALunarBellwether::LeverLocation() const { return Lever ? Lever->GetComponentLocation() : FVector::ZeroVector; }
FVector ALunarBellwether::LeverForward() const { return Lever ? Lever->GetForwardVector() : FVector::ForwardVector; }

FString ALunarBellwether::SightBlocker() const
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC || !Body) { return TEXT("-"); }
	FVector Eye; FRotator VR; PC->GetPlayerViewPoint(Eye, VR);
	FCollisionQueryParams Q(SCENE_QUERY_STAT(BellwetherDbg), false, this);
	if (const APawn* Me = PC->GetPawn()) { Q.AddIgnoredActor(Me); }
	FHitResult H;
	const FVector P = Body->GetComponentTransform().TransformPosition(BwFace[Pose]);
	if (!GetWorld()->LineTraceSingleByChannel(H, Eye, P, ECC_Visibility, Q)) { return TEXT("nic"); }
	return FString::Printf(TEXT("%s/%s at %.1fm of %.1fm"), H.GetActor() ? *H.GetActor()->GetName() : TEXT("?"), H.GetComponent() ? *H.GetComponent()->GetName() : TEXT("?"), H.Distance / 100.f, FVector::Dist(Eye, P) / 100.f);
}

int32 ALunarBellwether::Contacts() const { const ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>(); return Eco ? Eco->GetLevel(BwContacts) : 0; }

void ALunarBellwether::Init(ALunarPlanet* InPlanet)
{
	Planet = InPlanet;
	if (!InPlanet) { return; }
	// entita: tři pózy (vždy viditelná jen jedna), hvězdy v hrudi a v obličeji
	Body = NewObject<USceneComponent>(this); Body->SetupAttachment(RootComponent); Body->RegisterComponent();
	for (int32 P = 0; P < 3; ++P) { Poses.Add(BwMesh(this, Body, BwPoseMesh[P])); }
	StarsChest = BwMesh(this, Body, TEXT("SM_Bell_Stars"));
	StarsFace = BwMesh(this, Body, TEXT("SM_Bell_Stars"));
	StarsChest->SetCastShadow(false); StarsFace->SetCastShadow(false);
	FaceLight = NewObject<UPointLightComponent>(this);
	FaceLight->SetupAttachment(StarsFace); FaceLight->SetIntensityUnits(ELightUnits::Candelas); FaceLight->SetIntensity(0.f);
	FaceLight->SetAttenuationRadius(500.f); FaceLight->SetLightColor(FLinearColor(0.6f, 0.75f, 1.f)); FaceLight->SetCastShadows(false); FaceLight->RegisterComponent();
	// houstnoucí tma: celoplošný post-process, váhu zvedá Tick (pomalu, ať si toho hráč hned nevšimne)
	Gloom = NewObject<UPostProcessComponent>(this);
	Gloom->SetupAttachment(RootComponent);
	Gloom->bUnbound = true; Gloom->BlendWeight = 0.f; Gloom->Priority = 5.f;
	FPostProcessSettings& G = Gloom->Settings;
	G.bOverride_AutoExposureBias = true; G.AutoExposureBias = -2.6f;
	G.bOverride_VignetteIntensity = true; G.VignetteIntensity = 1.1f;
	G.bOverride_ColorSaturation = true; G.ColorSaturation = FVector4(0.55f, 0.55f, 0.6f, 1.f);
	G.bOverride_FilmGrainIntensity = true; G.FilmGrainIntensity = 0.7f;
	G.bOverride_SceneColorTint = true; G.SceneColorTint = FLinearColor(0.85f, 0.88f, 1.f);
	Gloom->RegisterComponent();
	VoidLoop = LunarAudio::MakeLoop(RootComponent, TEXT("SFX_Void_Loop"), 0.9f, 0.f);
	VoidLoop->bIsUISound = true; // hraje i při pauze (skrytý konec)
	// nouzová páka na zadní zdi haly: deska, rukojeť na čepu, rudá lampa, nápis
	Lever = NewObject<USceneComponent>(this); Lever->SetupAttachment(RootComponent); Lever->RegisterComponent();
	{
		// zeď místnosti s VYLEPŠENÍM a hologramem (pravý šestiúhelník), hrana vpravo nahoře, vedle okna; panel míří dovnitř
		using namespace LunarBase;
		const FVector2D A(HexX, HexR), B(HexX + HexAp, HexR * 0.5), Mid = (A + B) * 0.5, D = (B - A).GetSafeNormal(), N = (Mid - FVector2D(HexX, 0.0)).GetSafeNormal();
		const FVector2D P = Mid - D * 380.0 - N * 12.0;
		Lever->SetWorldLocationAndRotation(InPlanet->PoleTop() + FVector(P.X, P.Y, 0.0), FRotator(0.0, FMath::RadiansToDegrees(FMath::Atan2(-N.Y, -N.X)), 0.0));
	}
	LeverPanel = BwMesh(this, Lever, TEXT("SM_Lever_Panel"));
	LeverPanel->SetCollisionEnabled(ECollisionEnabled::QueryOnly); LeverPanel->SetCollisionResponseToAllChannels(ECR_Block);
	LeverPivot = NewObject<USceneComponent>(this); LeverPivot->SetupAttachment(Lever); LeverPivot->SetRelativeLocation(FVector(12, 0, 125)); LeverPivot->RegisterComponent();
	UStaticMeshComponent* Handle = BwMesh(this, LeverPivot, TEXT("SM_Lever_Handle"));
	Handle->SetCollisionEnabled(ECollisionEnabled::QueryOnly); Handle->SetCollisionResponseToAllChannels(ECR_Block);
	LeverLamp = NewObject<UPointLightComponent>(this);
	LeverLamp->SetupAttachment(Lever); LeverLamp->SetRelativeLocation(FVector(30, 0, 220));
	LeverLamp->SetIntensityUnits(ELightUnits::Candelas); LeverLamp->SetIntensity(0.f); LeverLamp->SetAttenuationRadius(900.f);
	LeverLamp->SetLightColor(BwRed); LeverLamp->SetCastShadows(false); LeverLamp->RegisterComponent();
	UTextRenderComponent* Tx = NewObject<UTextRenderComponent>(this);
	Tx->SetupAttachment(Lever); Tx->SetRelativeLocationAndRotation(FVector(10, 0, 250), FRotator::ZeroRotator);
	Tx->SetText(FText::FromString(TEXT("NOUZOVÉ NAPÁJENÍ"))); Tx->SetTextRenderColor(FColor(255, 120, 20));
	Tx->SetHorizontalAlignment(EHTA_Center); Tx->SetWorldSize(16.f); Tx->RegisterComponent();
	Show(false);
}

void ALunarBellwether::SetPose(int32 P)
{
	Pose = FMath::Clamp(P, 0, 2);
	for (int32 I = 0; I < Poses.Num(); ++I) { if (Poses[I]) { Poses[I]->SetVisibility(bShown && I == Pose); } }
	const FRotator Face = BwLook[Pose].Rotation();
	StarsChest->SetRelativeLocation(BwChest[Pose]); StarsChest->SetRelativeScale3D(FVector(0.15f));
	StarsFace->SetRelativeLocationAndRotation(BwFace[Pose], Face); StarsFace->SetRelativeScale3D(FVector(0.04f, 0.2f, 0.25f));
}

void ALunarBellwether::Show(bool bOn)
{
	bShown = bOn;
	SetPose(Pose);
	StarsChest->SetVisibility(bOn); StarsFace->SetVisibility(bOn);
}

void ALunarBellwether::Place(const FVector& Ground, const FVector& Fw)
{
	const ALunarPlanet* Pl = Planet.Get();
	const FVector Up = Pl ? (Ground - Pl->Center()).GetSafeNormal() : FVector::UpVector;
	const FVector F = BwTangent(Up, Fw);
	Body->SetWorldLocationAndRotation(Ground, FRotationMatrix::MakeFromXZ(F.IsNearlyZero() ? BwTangent(Up, FVector::ForwardVector) : F, Up).ToQuat());
}

bool ALunarBellwether::CanSee(const FVector& Eye, const FVector& Fw) const
{
	if (!bShown || !Body) { return false; }
	const FTransform B = Body->GetComponentTransform();
	const FVector Pts[3] = { B.TransformPosition(BwFace[Pose]), B.TransformPosition(BwChest[Pose]), B.TransformPosition(BwChest[Pose] * 0.5) };
	FCollisionQueryParams Q(SCENE_QUERY_STAT(Bellwether), false, this);
	if (const APawn* Me = UGameplayStatics::GetPlayerPawn(this, 0)) { Q.AddIgnoredActor(Me); }
	for (const FVector& P : Pts)
	{
		const FVector D = P - Eye;
		if (FVector::DotProduct(D.GetSafeNormal(), Fw) < 0.6f) { continue; } // mimo zorné pole (~53° od středu)
		FHitResult H;
		if (!GetWorld()->LineTraceSingleByChannel(H, Eye, P, ECC_Visibility, Q)) { return true; }
	}
	return false;
}

bool ALunarBellwether::Hop(float NewDist, bool bJitter)
{
	ALunarPlanet* Pl = Planet.Get();
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	if (!Pl || !PC || !Eco) { return false; }
	FVector Eye; FRotator VR; PC->GetPlayerViewPoint(Eye, VR);
	const APawn* Me = PC->GetPawn();
	const FVector MeLoc = Me ? Me->GetActorLocation() : Eye, Up = (MeLoc - Pl->Center()).GetSafeNormal();
	FVector Br = BwTangent(Up, Bearing);
	if (Br.IsNearlyZero()) { Br = BwTangent(Up, FVector::ForwardVector); }
	if (bJitter) { Br = Br.RotateAngleAxis(FMath::FRandRange(-28.f, 28.f), Up); }
	const double Ang = NewDist / Pl->Radius;
	const FVector Ground = Pl->SurfacePoint(Up * FMath::Cos(Ang) + Br * FMath::Sin(Ang));
	if (Pl->IsOnPad(Ground)) { return false; } // na plošinu základny nikdy nevkročí (uvnitř jsi před ním v bezpečí)
	// nesmí se objevit tam, kam se hráč právě dívá
	const int32 OldPose = Pose; const FTransform OldT = Body->GetComponentTransform(); const bool bWasShown = bShown;
	int32 NewPose = NewDist < 900.f ? 2 : (FMath::FRand() < (NewDist < 2500.f ? 0.5f : 0.3f) ? 1 : 0);
	SetPose(NewPose); Place(Ground, MeLoc - Ground);
	bShown = true;
	if (Blackout <= 0.f && CanSee(Eye, VR.Vector()))
	{
		bShown = bWasShown; Body->SetWorldTransform(OldT); SetPose(OldPose);
		return false;
	}
	bShown = bWasShown; SetPose(NewPose);
	Bearing = Br; Dist = NewDist;
	return true;
}

void ALunarBellwether::Begin(float Meters, const FVector& InBearing)
{
	Bearing = InBearing; Dist = Meters * 100.f;
	Enter(EBell::Observe);
	bool bOk = Hop(Dist, false);
	for (int32 K = 0; K < 10 && !bOk; ++K) { Bearing = Bearing.RotateAngleAxis(36.f, FVector::UpVector); bOk = Hop(Dist, true); }
	if (!bOk) { Enter(EBell::Idle); return; } // není kam se postavit (hráč u základny): tentokrát nepřijde
	Show(true);
}

void ALunarBellwether::Enter(EBell S)
{
	ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	if (State == EBell::Devour && S != EBell::Devour && DevT >= 0.f) { EndDevour(); } // přerušená filmová scéna (test)
	if (State == EBell::Contact && S != EBell::Contact) { EndCatch(); if (FaceLight) { FaceLight->SetIntensity(0.f); } } // přerušené chycení: vrátit kameru a ovládání
	State = S; StateT = 0.f;
	switch (S)
	{
	case EBell::Observe: HopCool = 5.f; bVanish = false; SeenT = 0.f; break;
	case EBell::Disturb: BellT = 3.f; RadioT = 9.f; HopCool = 3.f; break;
	case EBell::Hunt: HopCool = 4.f; NextBlack = 3.f; SafeT = 0.f; RingsLeft = 3; RingT = 0.f; break;
	case EBell::Contact:
		ContactT = 0.f; Blackout = 0.f;
		if (Eco && !bPreview) { Eco->SetLevel(BwContacts, Eco->GetLevel(BwContacts) + 1); }
		if (!bPreview && Contacts() >= 3) { Enter(EBell::Devour); return; } // potřetí: místo chycení celá filmová scéna
		BeginCatch();
		break;
	case EBell::Leave:
		Show(false); Dist = 0.f; bTestIgnoreClock = false;
		if (Eco) { Eco->SetLevel(BwMet, 1); }
		if (const ADayNightDirector* DN = TActorIterator<ADayNightDirector>(GetWorld()) ? *TActorIterator<ADayNightDirector>(GetWorld()) : nullptr) { LastDay = DN->GetDay(); }
		break;
	case EBell::Devour: BeginDevour(); break;
	case EBell::Ending:
		Show(false); EndStart = FPlatformTime::Seconds();
		ALunarHUD::Achieve(3);
		if (VoidLoop) { VoidLoop->Play(); }
		if (!bTestNoEnd) { UGameplayStatics::SetGamePaused(GetWorld(), true); }
		break;
	default: break;
	}
}

void ALunarBellwether::RingDecoy(float Vol)
{
	const APawn* Me = UGameplayStatics::GetPlayerPawn(this, 0);
	const ALunarPlanet* Pl = Planet.Get();
	if (!Me || !Pl) { return; }
	const FVector Up = (Me->GetActorLocation() - Pl->Center()).GetSafeNormal();
	const FVector D = BwTangent(Up, FVector(FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f)));
	LunarAudio::PlayAt(this, TEXT("SFX_Bell"), Me->GetActorLocation() + D * FMath::FRandRange(1800.f, 3500.f) + Up * 300.f, Vol, 9000.f);
}

void ALunarBellwether::RingTrue(float Vol)
{
	LunarAudio::PlayAt(this, TEXT("SFX_BellNear"), Body->GetComponentLocation() + Body->GetUpVector() * 400.f, Vol, 9000.f);
}

void ALunarBellwether::Radio()
{
	// vysílačka přehraje zvuk, který hráč sám vydal před 40 s až 5 min, zpomaleně a přes šum
	const double Now = FPlatformTime::Seconds();
	TArray<FString> Old;
	for (const TPair<FString, double>& E : LunarAudio::Heard()) { if (Now - E.Value > 40.0 && Now - E.Value < 300.0) { Old.Add(E.Key); } }
	LunarAudio::Play2D(this, TEXT("SFX_Radio_Static"), 0.45f, 0.97f);
	RxShow = 2.6f;
	if (Old.Num() == 0) { return; }
	const FString Pick = Old[FMath::RandRange(0, Old.Num() - 1)];
	FTimerHandle H;
	GetWorldTimerManager().SetTimer(H, FTimerDelegate::CreateWeakLambda(this, [this, Pick]()
	{
		LunarAudio::Play2D(this, *Pick, 0.5f, 0.78f);
		LunarAudio::Play2D(this, TEXT("SFX_Radio_Static"), 0.25f, 1.1f);
	}), 0.45f, false);
}

void ALunarBellwether::Punish()
{
	ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	if (!Eco) { return; }
	Eco->TakeDust(Eco->GetInventory());
	Eco->AddCredits(-Eco->GetCredits() * 0.3);
	Eco->ShowMessage(FText::FromString(Contacts() <= 1 ? TEXT("Něco ti sáhlo do hlavy. Nádrž je prázdná a kredity chybí.") : TEXT("Zvon už zná tvé jméno. Potřetí neodejde s prázdnou.")), 6.f);
}

void ALunarBellwether::UpdateLights(float Dt)
{
	const ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	const ALunarPlanet* Pl = Planet.Get();
	if (!Eco || !Pl) { return; }
	LightScan -= Dt;
	if (LightScan <= 0.f) // světla základny a garáže (věže a jiné systémy si svá světla řídí samy)
	{
		LightScan = 5.f;
		Lights.RemoveAll([](const FLightRec& R) { return !R.L.IsValid(); });
		for (TObjectIterator<ULocalLightComponent> It; It; ++It)
		{
			ULocalLightComponent* L = *It;
			if (L->GetWorld() != GetWorld() || !L->GetOwner() || !L->GetOwner()->IsA<ALunarStation>()) { continue; }
			if (Lights.ContainsByPredicate([L](const FLightRec& R) { return R.L.Get() == L; })) { continue; }
			FLightRec R; R.L = L; R.I = L->Intensity; R.C = L->GetLightColor(); R.bBase = Pl->IsInBase(L->GetComponentLocation());
			Lights.Add(R);
		}
	}
	const bool bEm = Eco->bEmergency;
	if (!bEm && Flicker <= 0.f && Blackout <= 0.f && Interf < 0.05f)
	{
		if (bLightsTouched) { for (FLightRec& R : Lights) { if (R.L.IsValid()) { R.L->SetIntensity(R.I); R.L->SetLightColor(R.C); } } bLightsTouched = false; }
		return;
	}
	bLightsTouched = true;
	const APawn* Me = UGameplayStatics::GetPlayerPawn(this, 0);
	for (FLightRec& R : Lights)
	{
		ULocalLightComponent* L = R.L.Get();
		if (!L) { continue; }
		float K = 1.f; FLinearColor C = R.C;
		if (bEm && R.bBase) { C = BwRed; K = 0.5f * (0.8f + 0.2f * FMath::Sin(T * 3.f)); } // nouzový režim: rudě a slabě
		if (Blackout > 0.f) { K = 0.f; }
		else if (Flicker > 0.f && Me && FVector::Dist(L->GetComponentLocation(), Me->GetActorLocation()) < 6000.f && FMath::FRand() < 0.5f) { K *= FMath::FRand() * 0.2f; }
		else if (Interf > 0.05f && FMath::FRand() < Interf * 0.04f) { K *= 0.1f; }
		L->SetIntensity(R.I * K); L->SetLightColor(C);
	}
}

void ALunarBellwether::Tick(float Dt)
{
	Super::Tick(Dt);
	T += Dt; StateT += Dt;
	ALunarPlanet* Pl = Planet.Get();
	ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!Pl || !Eco || !PC || !Body) { return; }
	ADayNightDirector* DN = TActorIterator<ADayNightDirector>(GetWorld()) ? *TActorIterator<ADayNightDirector>(GetWorld()) : nullptr;
	FVector Eye; FRotator VR; PC->GetPlayerViewPoint(Eye, VR);
	const FVector Fw = VR.Vector();
	const APawn* Me = PC->GetPawn();
	const FVector MeLoc = Me ? Me->GetActorLocation() : Eye;
	bSeen = Blackout <= 0.f && CanSee(Eye, Fw);
	SeenT = bSeen ? SeenT + Dt : 0.f;
	const bool bHid = ALunarHideSpot::Occupied(GetWorld()) != nullptr;   // ve skříni / úkrytu
	HideT = bHid ? HideT + Dt : 0.f;
	const bool bSafe = Eco->bEmergency || bHid;   // nouzové napájení nebo úkryt: nesmí se dotknout, stáhne se
	const bool bClock = !bTestIgnoreClock, bDarkNow = DN && DN->IsDark(), bNightNow = DN && DN->IsNight();
	// hvězdy se pomalu točí (v obličeji kolem osy pohledu)
	StarSpin += Dt * (State == EBell::Contact ? 9.f + 4.f * ContactT : 9.f); // při chycení se hvězdy roztáčejí
	StarsChest->SetRelativeRotation(FRotator(StarSpin * 0.7f, StarSpin, 0.f));
	StarsFace->SetRelativeRotation((FQuat(BwLook[Pose].Rotation()) * FQuat(FVector::ForwardVector, FMath::DegreesToRadians(StarSpin))).Rotator());
	// páka a lampa
	LeverAngle = FMath::FInterpTo(LeverAngle, Eco->bEmergency ? -135.f : -45.f, Dt, 8.f); // vypnuto: šikmo ven nahoru, zapnuto: sklopená o 90° dolů
	LeverPivot->SetRelativeRotation(FRotator(LeverAngle, 0.f, 0.f));
	LeverLamp->SetIntensity(Eco->bEmergency ? 25.f * (0.5f + 0.5f * FMath::Sin(T * 5.f)) : 0.f);

	// blízkost: pozorovatel zmizí, když k němu dojdeš; v noci tě chytí, když do něj vrazíš (v základně jsi v bezpečí)
	const bool bInBase = Pl->IsInBase(MeLoc) || Pl->IsOnPad(MeLoc);
	const float Near = bShown ? static_cast<float>(FVector::Dist(MeLoc, Body->GetComponentLocation())) : 1e9f;
	if (State == EBell::Observe && !bVanish && Near < 1500.f) { Show(false); bVanish = true; HiddenFor = FMath::FRandRange(10.f, 20.f); }
	if ((State == EBell::Disturb || State == EBell::Hunt) && Near < 180.f && !bInBase && !bSafe) { Enter(EBell::Contact); }   // oko bere jen skutečný dotek
	if (!Eco->bEmergency) { SafeT = 0.f; }
	if ((State == EBell::Disturb || State == EBell::Hunt) && ((Eco->bEmergency && (SafeT += Dt) > 4.f) || HideT > 15.f)) { RingDecoy(0.4f); Enter(EBell::Leave); } // nouzový režim (4 s) nebo 15 s ve skříni: stáhne se

	switch (State)
	{
	case EBell::Idle:
		if (DN && DN->GetDay() >= 3 && !DN->IsDark() && DN->GetTimeLeft() < 70.f && TriedDay != DN->GetDay())
		{
			TriedDay = DN->GetDay();
			if (Eco->GetLevel(BwMet) == 0 || (DN->GetDay() - LastDay > 1 && FMath::FRand() < 0.45f)) // poprvé 3. den, pak občas a ne dvě noci po sobě
			{
				const FVector Up = (MeLoc - Pl->Center()).GetSafeNormal();
				Begin(55.f, BwTangent(Up, FVector(FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f), 0.3f)));
			}
		}
		break;
	case EBell::Observe:
		if (bClock && bDarkNow) { Enter(EBell::Disturb); break; }
		if (bVanish)
		{
			HiddenFor -= Dt;
			if (HiddenFor <= 0.f && Hop(Dist, true)) { bVanish = false; Show(true); }
			break;
		}
		if (SeenT > 2.5f) { HiddenFor = -1.f; } // zíral na ni: až se otočí, zmizí
		if (!bSeen)
		{
			if (HiddenFor < 0.f) { Show(false); bVanish = true; HiddenFor = FMath::FRandRange(8.f, 15.f); break; }
			HopCool -= Dt;
			if (HopCool <= 0.f && Hop(FMath::Max(Dist - FMath::FRandRange(600.f, 1000.f), 3200.f), true)) { HopCool = FMath::FRandRange(4.f, 8.f); }
		}
		break;
	case EBell::Disturb:
		if (!bShown && Hop(FMath::Max(Dist, 2500.f), true)) { Show(true); }
		Interf = FMath::FInterpConstantTo(Interf, 0.55f, Dt, 0.03f);
		if ((BellT -= Dt) <= 0.f) { RingDecoy(0.8f); BellT = FMath::FRandRange(7.f, 13.f); }
		if ((RadioT -= Dt) <= 0.f) { Radio(); RadioT = FMath::FRandRange(14.f, 22.f); }
		if (FMath::FRand() < Dt * 0.25f) { Flicker = FMath::FRandRange(0.3f, 1.2f); }
		if (!bHintShown && Eco->GetLevel(BwMet) > 0 && StateT > 8.f) // od druhého setkání: zkomolené hlášení z vysílačky (jediná nápověda)
		{
			bHintShown = true; HintT = 7.f; RxShow = 7.f;
			Transmission = TEXT("...stanice volá... přepněte základnu na nouzové napájení... nevycházejte... nedívejte se...");
			LunarAudio::Play2D(this, TEXT("SFX_Radio_Static"), 0.5f, 0.9f);
		}
		if (!bSeen && (HopCool -= Dt) <= 0.f && Hop(FMath::Max(Dist - FMath::FRandRange(400.f, 700.f), 1800.f), true)) { HopCool = FMath::FRandRange(3.f, 6.f); }
		if (bClock && bNightNow && StateT > 22.f) { Enter(EBell::Hunt); }
		else if (bClock && !bDarkNow) { Enter(EBell::Leave); }
		break;
	case EBell::Hunt:
	{
		Interf = FMath::FInterpConstantTo(Interf, 1.f, Dt, 0.1f);
		if (bClock && !bDarkNow) { Enter(EBell::Leave); break; } // přežil do rána
		if (RingsLeft > 0) // trojí zazvonění: je blízko (zní z jeho skutečného místa)
		{
			if ((RingT -= Dt) <= 0.f) { RingTrue(1.f); --RingsLeft; RingT = 1.1f; }
			break;
		}
		if (RingT > 0.f && (RingT -= Dt) <= 0.f) { RingTrue(0.9f); } // pravé zvonění přijde až po falešném
		if (FMath::FRand() < Dt * 0.5f) { Flicker = FMath::FRandRange(0.2f, 0.8f); }
		if (bSafe) { break; } // stažení řeší kontrola nad switchem
		if ((NextBlack -= Dt) <= 0.f && Dist < 1500.f) { Blackout = 0.35f; NextBlack = FMath::FRandRange(4.f, 7.f); LunarAudio::Play2D(this, TEXT("SFX_Radio_Static"), 0.3f, 0.6f); }
		if (!bSeen && (HopCool -= Dt) <= 0.f)
		{
			const float ND = Dist * 0.62f - 100.f;
			if (ND < 300.f) { if (!bInBase && Hop(120.f, true)) { HopCool = 0.6f; } else { HopCool = 2.f; } break; } // skočí až těsně k hráči; chytí ho až dotek (Near < 180)
			if (Hop(ND, true))
			{
				HopCool = FMath::FRandRange(1.3f, 2.4f);
				if (FMath::FRand() < 0.55f) { RingDecoy(0.9f); RingT = 0.6f; } else { RingTrue(0.9f); }
			}
		}
		break;
	}
	case EBell::Contact:
	{
		ContactT += Dt;
		UpdateCatch();
		Interf = FMath::Min(1.f, 0.25f + ContactT / BwCatchLen);
		if (ContactT > BwCatchLen)
		{
			EndCatch();
			if (bPreview) { bPreview = false; Enter(EBell::Leave); }
			else if (Contacts() >= 3) { Enter(EBell::Ending); }
			else { Punish(); Enter(EBell::Leave); }
		}
		break;
	}
	case EBell::Devour:
		UpdateDevour(Dt);
		break;
	case EBell::Leave:
		Interf = FMath::FInterpConstantTo(Interf, 0.f, Dt, 0.15f);
		if (StateT > 8.f) { Enter(EBell::Idle); }
		break;
	default: break;
	}
	const float DarkGoal = State == EBell::Devour ? 0.f : State == EBell::Observe ? 0.15f : State == EBell::Disturb ? 0.6f : (State == EBell::Hunt || State == EBell::Contact || State == EBell::Ending) ? 1.f : 0.f;
	Dark = FMath::FInterpConstantTo(Dark, DarkGoal, Dt, DarkGoal > Dark ? 1.f / 50.f : 1.f / 6.f); // houstne celou minutu, ráno mizí rychle
	Gloom->BlendWeight = Dark;
	Blackout -= Dt; Flicker -= Dt; RxShow -= Dt; HintT -= Dt;
	if (State == EBell::Idle && Dist <= 0.f) { Interf = FMath::FInterpConstantTo(Interf, 0.f, Dt, 0.15f); }
	UpdateLights(Dt);
}

void ALunarBellwether::BeginCatch()
{
	ALunarPlanet* Pl = Planet.Get();
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!Pl || !PC) { return; }
	FVector Eye; FRotator VR; PC->GetPlayerViewPoint(Eye, VR);
	CatchEye = Eye; CatchUp = (Eye - Pl->Center()).GetSafeNormal(); CatchF = BwTangent(CatchUp, VR.Vector());
	if (CatchF.IsNearlyZero()) { CatchF = BwTangent(CatchUp, FVector::ForwardVector); }
	// stojí ti za zády, nakloněný, natažená ruka u tvé hlavy
	const FVector Under = Pl->SurfacePoint(CatchUp);
	SetPose(2); Show(true);
	Place(Pl->SurfacePoint((Under - CatchF * 260.f - Pl->Center()).GetSafeNormal()), CatchF);
	const FTransform B = Body->GetComponentTransform();
	CatchFace = B.TransformPosition(BwFace[2]); CatchLook = B.TransformVectorNoScale(BwLook[2]).GetSafeNormal();
	if (!CatchCam.IsValid()) { CatchCam = GetWorld()->SpawnActor<ACameraActor>(Eye, VR); }
	if (ACameraActor* Cam = CatchCam.Get())
	{
		Cam->GetCameraComponent()->bConstrainAspectRatio = false;
		Cam->GetCameraComponent()->SetFieldOfView(90.f);
		Cam->SetActorLocationAndRotation(Eye, VR);
		PC->SetViewTargetWithBlend(Cam, 0.f);
	}
	if (AMyProjectCharacter* Ch = Player()) { Ch->SetCine(true, false); Ch->SetActorHiddenInGame(true); } // kamera je v hlavě: bez těla (jinak je vidět jen oranžové hledí)
	PC->SetIgnoreMoveInput(true); PC->SetIgnoreLookInput(true);
	LunarAudio::Play2D(this, TEXT("SFX_Bell_Sting"), 0.9f);
	LunarAudio::Play2D(this, TEXT("SFX_Catch_Grab"), 1.f);
	bDevourSnd = false;
	LunarAudio::Play2D(this, TEXT("SFX_BellNear"), 1.f, 0.85f);
}

void ALunarBellwether::UpdateCatch()
{
	ACameraActor* Cam = CatchCam.Get();
	if (!Cam) { return; }
	const float Tc = ContactT;
	auto Ease = [](float X) { X = FMath::Clamp(X, 0.f, 1.f); return X * X * (3.f - 2.f * X); };
	const FVector Lift = CatchFace + CatchLook * 260.f, Close = CatchFace + CatchLook * 70.f; // obojí přesně na ose obličeje: kouká ti do očí
	FVector P = CatchEye, Look = CatchF; float Shake = 0.f, Fov = 90.f;
	if (Tc < 0.8f) { Shake = 3.f * (1.f - Tc / 0.8f) + 0.6f; }                                           // něco tě drapne zezadu
	else if (Tc < 3.3f)                                                                                  // pomalu tě zvedá (nohy ve vzduchu)
	{
		const float A = Ease((Tc - 0.8f) / 2.5f);
		P = FMath::Lerp(CatchEye, Lift, A); Look = (CatchF - CatchUp * 0.5f * A).GetSafeNormal(); Shake = 0.8f;
	}
	else if (Tc < 6.2f)                                                                                  // pomalu tě otáčí k sobě: vidíš celou stvůru
	{
		const float A = Ease((Tc - 3.3f) / 2.9f);
		P = Lift;
		const FVector Turned = CatchF.RotateAngleAxis(180.f * A, CatchUp) - CatchUp * 0.5f * (1.f - A);
		Look = FMath::Lerp(Turned.GetSafeNormal(), -CatchLook, A * A).GetSafeNormal();
		Fov = 90.f + 12.f * FMath::Sin(PI * A); Shake = 0.5f;
	}
	else                                                                                                 // pomalu si tě přitahuje k obličeji, až zbydou jen hvězdy
	{
		const float A = FMath::Clamp((Tc - 6.2f) / (BwCatchLen - 7.2f), 0.f, 1.f);
		P = FMath::Lerp(Lift, Close, A * A * (3.f - 2.f * A)); Look = -CatchLook; Fov = 90.f - 62.f * A; Shake = 0.25f + 0.8f * A * A;
		if (!bDevourSnd) { bDevourSnd = true; LunarAudio::Play2D(this, TEXT("SFX_Catch_Devour"), 1.f); } // začne tě pojídat
	}
	if (StarsFace) { StarsFace->SetRelativeScale3D(FVector(0.04f, 0.2f, 0.25f) * (1.f + 0.35f * FMath::Clamp((Tc - 5.f) / 5.f, 0.f, 1.f))); }
	if (FaceLight) { FaceLight->SetIntensity(10.f * FMath::Clamp((Tc - 3.f) / 4.f, 0.f, 1.f)); }
	const FRotator R = FRotationMatrix::MakeFromXZ(Look, CatchUp).Rotator() + FRotator(FMath::FRandRange(-Shake, Shake), FMath::FRandRange(-Shake, Shake), FMath::FRandRange(-Shake, Shake) * 0.6f);
	Cam->SetActorLocationAndRotation(P, R);
	Cam->GetCameraComponent()->SetFieldOfView(Fov);
}

void ALunarBellwether::EndCatch()
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC) { return; }
	PC->SetIgnoreMoveInput(false); PC->SetIgnoreLookInput(false);
	if (AMyProjectCharacter* Ch = Player()) { Ch->SetCine(false, false); Ch->SetActorHiddenInGame(false); PC->SetViewTargetWithBlend(Ch, 0.f); }
	if (ACameraActor* Cam = CatchCam.Get()) { Cam->Destroy(); }
	CatchCam.Reset();
}

bool ALunarBellwether::UseLever(UPrimitiveComponent* Hit, const FVector& PlayerPos)
{
	ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	if (!Eco || !Lever) { return false; }
	const bool bAt = (Hit && Hit->GetOwner() == this) || FVector::Dist(PlayerPos, Lever->GetComponentLocation() + FVector(0, 0, 120)) < 200.f;
	if (!bAt) { return false; }
	Eco->bEmergency = !Eco->bEmergency;
	LunarAudio::PlayAt(this, TEXT("SFX_Clunk"), Lever->GetComponentLocation(), 1.f, 3000.f);
	LunarAudio::Play2D(this, Eco->bEmergency ? TEXT("SFX_PowerDown") : TEXT("SFX_PowerUp"), 0.8f);
	Eco->ShowMessage(FText::FromString(Eco->bEmergency ? TEXT("NOUZOVÉ NAPÁJENÍ: pásy, lis i roboti stojí, základna jede na rudá světla.") : TEXT("Napájení obnoveno.")), 4.f);
	return true;
}

bool ALunarBellwether::Draw(ALunarHUD* H)
{
	UCanvas* C = H ? H->GetCv() : nullptr;
	if (!C || !GEngine) { return false; }
	const float SX = C->SizeX, SY = C->SizeY, S = SY / 720.f;
	UFont* Font = ALunarHUD::TermFont();
	if (State == EBell::Ending) { DrawEnding(H, SX, SY); return true; }
	if (State == EBell::Devour) { DrawDevour(H, SX, SY); return true; }
	if (State == EBell::Contact) // chycení: bez HUDu, jen šum, vinětace a na konci tma
	{
		if (ContactT < 0.12f) { H->DrawRect(FLinearColor(0, 0, 0, 0.7f), 0, 0, SX, SY); } // drapnutí: krátké zatmění (dřív bílý záblesk)
		const float K = ContactT / BwCatchLen;
		const int32 N = static_cast<int32>(120 + 900 * K * K);
		for (int32 I = 0; I < N; ++I) { const float G = FMath::FRand(); H->DrawRect(FLinearColor(G, G, G, 0.12f + 0.3f * K), FMath::FRand() * SX, FMath::FRand() * SY, (2 + 10 * FMath::FRand()) * S, (1 + 2 * FMath::FRand()) * S); }
		for (int32 I = 0; I < 12; ++I) { const float F = I / 12.f, E = (0.03f + 0.04f * K) * SY; H->DrawRect(FLinearColor(0, 0, 0, 0.18f), 0, F * E, SX, E * 0.1f); H->DrawRect(FLinearColor(0, 0, 0, 0.18f), 0, SY - F * E, SX, E * 0.1f); }
		if (FMath::FRand() < 0.05f + 0.2f * K) { const float Y = FMath::FRand() * SY; H->DrawRect(FLinearColor(1, 1, 1, 0.12f), 0, Y, SX, (5 + 40 * FMath::FRand()) * S); }
		if (ContactT > BwCatchLen - 0.6f) { H->DrawRect(FLinearColor(0, 0, 0, FMath::Clamp((ContactT - BwCatchLen + 0.6f) / 0.5f, 0.f, 1.f)), 0, 0, SX, SY); }
		return true;
	}
	auto TW = [&](const FString& Tx, float Sc) { float W = 0.f, Hh = 0.f; H->GetTextSize(Tx, W, Hh, Font, Sc * S); return W; };
	const ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	const APawn* Me = H->GetOwningPawn();
	const AMyProjectCharacter* Ch = Cast<AMyProjectCharacter>(Me);
	// páka: nápověda u ní, nouzový režim nahoře
	if (Me && Lever && (!Ch || !Ch->IsDriving()) && FVector::Dist(Me->GetActorLocation(), Lever->GetComponentLocation() + FVector(0, 0, 120)) < 260.f)
	{
		const FVector P = C->Project(Lever->GetComponentLocation() + FVector(0, 0, 175) + Lever->GetForwardVector() * 30.f);
		const FString Tx = Eco && Eco->bEmergency ? TEXT("[E] Obnovit napájení") : TEXT("[E] Nouzové napájení");
		if (P.Z > 0.f) { H->DrawText(Tx, FLinearColor(0, 0, 0), P.X - TW(Tx, 0.6f) * 0.5f + 2, P.Y + 2, Font, 0.6f * S); H->DrawText(Tx, FLinearColor(1.f, 0.55f, 0.2f), P.X - TW(Tx, 0.6f) * 0.5f, P.Y, Font, 0.6f * S); }
	}
	if (Eco && Eco->bEmergency && FMath::Fmod(T, 1.f) < 0.65f)
	{
		const FString Tx = TEXT("NOUZOVÉ NAPÁJENÍ");
		H->DrawText(Tx, BwRed, (SX - TW(Tx, 0.6f)) * 0.5f, 112 * S, Font, 0.6f * S);   // pod kompasem a pruhem noci (dřív přes kompas)
	}
	// rušení: šum, trhání obrazu, výpadky signálu
	if (Interf > 0.02f)
	{
		const bool bBurst = FMath::FRand() < 0.08f + Interf * 0.15f;
		const int32 N = static_cast<int32>((bBurst ? 420.f : 90.f) * Interf);
		for (int32 I = 0; I < N; ++I) { const float G = FMath::FRand(); H->DrawRect(FLinearColor(G, G, G, 0.18f * Interf), FMath::FRand() * SX, FMath::FRand() * SY, (2 + FMath::FRand() * 10) * S, (1 + FMath::FRand() * 2) * S); }
		if (bBurst) { const float Y = FMath::FRand() * SY; H->DrawRect(FLinearColor(1, 1, 1, 0.07f * Interf), 0, Y, SX, (4 + FMath::FRand() * 30) * S); }
		if (FMath::FRand() < Interf * 0.04f) { const FString Tx = TEXT("SIGNÁL ZTRACEN"); H->DrawText(Tx, FLinearColor(0.9f, 0.9f, 0.9f, 0.8f), (SX - TW(Tx, 0.9f)) * 0.5f, SY * 0.3f, Font, 0.9f * S); }
	}
	if (RxShow > 0.f && FMath::Fmod(T, 0.5f) < 0.35f) { H->DrawText(TEXT("RX  ))) VYSÍLAČKA"), FLinearColor(0.5f, 1.f, 0.55f, 0.85f), 40 * S, SY - 150 * S, Font, 0.55f * S); }
	if (HintT > 0.f)
	{
		const FString Tx = BwGarble(Transmission, 0.22f);
		H->DrawText(Tx, FLinearColor(0.6f, 1.f, 0.65f, FMath::Min(HintT, 1.f)), (SX - TW(Tx, 0.62f)) * 0.5f, SY - 110 * S, Font, 0.62f * S);
	}
	if (Blackout > 0.f) { H->DrawRect(FLinearColor(0, 0, 0, 0.97f), 0, 0, SX, SY); }
	return false;
}

void ALunarBellwether::DrawEnding(ALunarHUD* H, float SX, float SY)
{
	const float S = SY / 720.f, Tm = static_cast<float>(FPlatformTime::Seconds() - EndStart);
	const FVector2D Mid(SX * 0.5f, SY * 0.5f);
	H->DrawRect(FLinearColor(0.f, 0.f, 0.01f), 0, 0, SX, SY);
	// let do díry: hvězdy se rozbíhají ze středu, soustředné prstence se propadají
	for (int32 I = 0; I < 260; ++I)
	{
		const float A = FMath::Frac(FMath::Sin(I * 12.9898f) * 43758.5453f) * 2.f * PI;
		const float Z = FMath::Frac(FMath::Frac(FMath::Sin(I * 78.233f) * 12345.678f) + Tm * 0.07f);
		const float R = Z * Z * SX * 0.75f, Sz = (0.6f + 3.f * Z * Z) * S;
		const float B = 0.35f + 0.65f * Z;
		H->DrawRect(FLinearColor(0.75f * B, 0.85f * B, B, B), Mid.X + FMath::Cos(A) * R, Mid.Y + FMath::Sin(A) * R * 0.8f, Sz, Sz);
	}
	for (int32 K = 0; K < 7; ++K)
	{
		const float Z = FMath::Frac(K / 7.f + Tm * 0.05f), R = Z * Z * SY * 0.9f;
		const FLinearColor Rc(0.25f, 0.24f, 0.22f, 0.8f * (1.f - Z));
		for (int32 Q = 0; Q < 48; ++Q)
		{
			const float A0 = Q / 48.f * 2.f * PI, A1 = (Q + 1) / 48.f * 2.f * PI;
			H->DrawLine(Mid.X + FMath::Cos(A0) * R * 0.82f, Mid.Y + FMath::Sin(A0) * R, Mid.X + FMath::Cos(A1) * R * 0.82f, Mid.Y + FMath::Sin(A1) * R, Rc, 2.f * S);
		}
	}
	const ADayNightDirector* DNe = TActorIterator<ADayNightDirector>(GetWorld()) ? *TActorIterator<ADayNightDirector>(GetWorld()) : nullptr;
	const FDossier D{ TEXT("ZÁZNAM Č. 02  /  THE BELLWETHER"), TEXT("STAV: POHLCEN"), TEXT("POHLCEN"), TEXT("Pohltil tě Vesmírný horor."),
		TEXT("Tvoje utrpění bude větší"), TEXT("než hrůza prastarých bytostí."), FString::Printf(TEXT("DEN %d    DOTYKY 3 / 3    ZVON ZNÍ DÁL"), DNe ? DNe->GetDay() : 0) };
	if (DrawDossier(H, SX, SY, Tm, D) && !bTestNoEnd)
	{
		UGameplayStatics::SetGamePaused(GetWorld(), false);
		UGameplayStatics::OpenLevel(GetWorld(), FName(*UGameplayStatics::GetCurrentLevelName(GetWorld(), true))); // bez uložení: pozice zůstává, jak byla
	}
}

bool ALunarBellwether::DrawDossier(ALunarHUD* H, float SX, float SY, float Tm, const FDossier& Dd)
{
	UFont* Font = ALunarHUD::TermFont();
	const float S = SY / 720.f;
	// zrnitý, problikávající text jako z rozbité kazety
	const bool bDrop = FMath::FRand() < 0.025f;                           // občas celý snímek vypadne
	static UFont* Mono = [] { UFont* O = LoadObject<UFont>(nullptr, TEXT("/Engine/EngineFonts/DroidSansMono.DroidSansMono")); if (O) { O->AddToRoot(); } return O; }();   // kořen: jinak ho GC uklidí a statický ukazatel visí // psací stroj spisu
	if (Mono) { Font = Mono; }
	// záznam jako ze spisu (P.R.I.S.M.A): rámeček, velký nápis, citát, údaje; vše se vypisuje, problikává a rozpadá
	const float FX = SX * 0.16f, FW = SX * 0.68f, FY = SY * 0.12f, FH = SY * 0.76f;
	auto Line = [&](const FString& Full, float From, float X0, float Y, float Sc, const FLinearColor& Col, int32 Align, float Spacing = 0.f, float MaxW = 0.f)
	{
		if (Tm < From || bDrop) { return; }
		{ // celý řádek se musí vejít do rámečku (testeři: text konců přetékal přes okraj)
			if (MaxW <= 0.f) { MaxW = FW - 48.f * S; }
			float Fw = 0.f, Fh = 0.f; H->GetTextSize(Full, Fw, Fh, Font, Sc * S); Fw += Spacing * S * FMath::Max(Full.Len() - 1, 0);
			if (Fw > MaxW) { const float K = MaxW / Fw; Sc *= K; Spacing *= K; }
		}
		const int32 Chars = FMath::Min(Full.Len(), static_cast<int32>((Tm - From) * 24.f));
		const bool bSettled = Tm > From + Full.Len() / 24.f + 1.5f;           // dopsaný řádek se uklidní, ať jde dočíst
		const FString Tx = BwGarble(Full.Left(Chars), bSettled ? (FMath::FRand() < 0.04f ? 0.15f : 0.f) : 0.03f + (FMath::FRand() < 0.1f ? 0.22f : 0.f));
		float W = 0.f, Hh = 0.f; H->GetTextSize(Tx, W, Hh, Font, Sc * S);
		W += Spacing * S * FMath::Max(Tx.Len() - 1, 0);
		float X = Align == 0 ? X0 : Align == 1 ? X0 - W * 0.5f : X0 - W;
		X += FMath::FRandRange(-1.5f, 1.5f) * S * (FMath::FRand() < 0.15f ? 7.f : 1.f);
		const float A = FMath::FRand() < 0.1f ? 0.3f : 1.f;
		auto Put = [&](const FLinearColor& C, float Dx, float Dy)
		{
			if (Spacing <= 0.f) { H->DrawText(Tx, C, X + Dx, Y + Dy, Font, Sc * S); return; }
			float Cx = X + Dx;
			for (int32 I = 0; I < Tx.Len(); ++I) { const FString Ch = Tx.Mid(I, 1); float Cw = 0.f, Chh = 0.f; H->GetTextSize(Ch, Cw, Chh, Font, Sc * S); H->DrawText(Ch, C, Cx, Y + Dy, Font, Sc * S); Cx += Cw + Spacing * S; }
		};
		Put(FLinearColor(1.f, 0.f, 0.f, 0.5f * A), 3.f * S * Sc, 0.f);
		Put(FLinearColor(0.f, 1.f, 1.f, 0.4f * A), -3.f * S * Sc, 1.f * S);
		Put(FLinearColor(Col.R, Col.G, Col.B, A), 0.f, 0.f);
	};
	if (Tm > 1.5f && !bDrop) // rámeček spisu
	{
		const float Ga = FMath::Clamp((Tm - 1.5f) / 1.5f, 0.f, 1.f);
		const FLinearColor Lc(0.75f, 0.72f, 0.66f, 0.55f * Ga);
		H->DrawRect(FLinearColor(0.f, 0.f, 0.02f, 0.55f * Ga), FX, FY, FW, FH);
		H->DrawLine(FX, FY, FX + FW, FY, Lc, 1.5f * S); H->DrawLine(FX, FY + FH, FX + FW, FY + FH, Lc, 1.5f * S);
		H->DrawLine(FX, FY, FX, FY + FH, Lc, 1.5f * S); H->DrawLine(FX + FW, FY, FX + FW, FY + FH, Lc, 1.5f * S);
		H->DrawLine(FX + 24 * S, FY + FH * 0.36f, FX + FW - 24 * S, FY + FH * 0.36f, Lc, 1.f * S);
		H->DrawLine(FX + 24 * S, FY + FH * 0.78f, FX + FW - 24 * S, FY + FH * 0.78f, Lc, 1.f * S);
	}
	const FLinearColor Paper(0.93f, 0.9f, 0.84f), Ash(0.7f, 0.68f, 0.64f), Blood(0.85f, 0.12f, 0.08f);
	Line(Dd.Record, 2.f, FX + 24 * S, FY + 18 * S, 0.7f, Ash, 0, 0.f, FW * 0.55f);
	Line(Dd.Status, 2.4f, FX + FW - 24 * S, FY + 18 * S, 0.7f, Blood, 2, 0.f, FW * 0.35f);
	Line(Dd.Big, 3.2f, SX * 0.5f, FY + FH * 0.13f, 3.4f, Paper, 1, 18.f);
	Line(Dd.L1, 5.5f, SX * 0.5f, FY + FH * 0.43f, 1.6f, Paper, 1);
	Line(Dd.L2, 8.f, SX * 0.5f, FY + FH * 0.55f, 1.25f, Ash, 1);
	Line(Dd.L3, 9.2f, SX * 0.5f, FY + FH * 0.63f, 1.25f, Ash, 1);
	Line(Dd.Footer, 12.f, FX + 24 * S, FY + FH * 0.83f, 0.7f, Ash, 0, 0.f, FW * 0.6f);
	Line(TEXT("SKRYTÝ KONEC"), 13.f, FX + FW - 24 * S, FY + FH * 0.83f, 0.9f, Blood, 2, 4.f, FW * 0.3f);
	if (Tm > 24.f && FMath::Fmod(Tm, 1.2f) < 0.8f) { Line(TEXT("[Enter] zpět do menu"), 24.f, SX * 0.5f, FY + FH + 26 * S, 0.75f, FLinearColor(0.6f, 0.6f, 0.6f), 1); }
	// zrno, řádky, putující pruh
	for (int32 I = 0; I < 900; ++I) { const float G = FMath::FRand(); H->DrawRect(FLinearColor(G, G, G, 0.1f), FMath::FRand() * SX, FMath::FRand() * SY, (1 + FMath::FRand() * 3) * S, 1.f * S); }
	for (float Y = 0; Y < SY; Y += 3.f * S) { H->DrawRect(FLinearColor(0, 0, 0, 0.18f), 0, Y, SX, 1.f * S); }
	H->DrawRect(FLinearColor(1, 1, 1, 0.04f), 0, FMath::Fmod(Tm * 90.f * S, SY), SX, 9.f * S);
	if (FMath::FRand() < 0.012f) { H->DrawRect(FLinearColor(0, 0, 0, 0.55f), 0, 0, SX, SY); } // zaškobrtnutí obrazu (tmavé, žádný bílý záblesk)
	APlayerController* PC = H->GetOwningPlayerController();
	return PC && Tm > 24.f && PC->WasInputKeyJustPressed(EKeys::Enter); // jen Enter: kliknutí ani mezerník konec nepřeskočí
}

// lunar.belltest [shot]: Bellwether na pláni ve třech pózách zblízka (snímky), pak událost: pozorovatel (otočení = přiblížení),
// rušení, lov bez dívání až do dotyku (trest), nouzová páka v hale (rudá světla, pásy stojí, odejde), třetí dotyk = skrytý konec.
static FAutoConsoleCommandWithWorldAndArgs GBellTest(TEXT("lunar.belltest"), TEXT("Headless test of the Bellwether entity"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* W)
	{
		static FTimerHandle H1, H2, Hs;
		static int32 N = 0, Shot = 0;
		static bool bShot = false;
		static float D0 = 0.f;
		static TWeakObjectPtr<ACameraActor> Cam;
		bShot = Args.Contains(TEXT("shot")); N = 0; Shot = 0;
		W->GetTimerManager().SetTimer(H1, FTimerDelegate::CreateLambda([W]()
		{
			ALunarPlanet* Pl = TActorIterator<ALunarPlanet>(W) ? *TActorIterator<ALunarPlanet>(W) : nullptr;
			ALunarBellwether* B = ALunarBellwether::Get(W);
			AMyProjectCharacter* Me = W->GetFirstPlayerController() ? Cast<AMyProjectCharacter>(W->GetFirstPlayerController()->GetPawn()) : nullptr;
			ULunarEconomySubsystem* Eco = W->GetSubsystem<ULunarEconomySubsystem>();
			if (!Pl || !B || !Me || !Eco) { UE_LOG(LogTemp, Display, TEXT("Lunar: belltest missing planet/bellwether/player")); if (!GIsEditor) { FPlatformMisc::RequestExit(false); } return; }
			B->bTestNoEnd = true; B->bTestIgnoreClock = true;
			Cam = W->SpawnActor<ACameraActor>(Pl->PoleTop(), FRotator::ZeroRotator);
			W->GetTimerManager().SetTimer(H2, FTimerDelegate::CreateLambda([W, Pl, B, Me, Eco]()
			{
				++N;
				APlayerController* PC = W->GetFirstPlayerController();
				auto Dir = [Pl](double Meters, double Az) { const double Th = Meters * 100.0 / Pl->Radius; return FVector(FMath::Sin(Th) * FMath::Cos(Az), FMath::Sin(Th) * FMath::Sin(Az), FMath::Cos(Th)); };
				auto Snap = [&](const TCHAR* Name) { if (bShot) { const FString F = FPaths::ProjectSavedDir() / FString::Printf(TEXT("Screenshots/bell_%02d_%s.png"), ++Shot, Name); W->GetTimerManager().SetTimer(Hs, FTimerDelegate::CreateLambda([F]() { FScreenshotRequest::RequestScreenshot(F, true, false); }), 1.1f, false); } };
				auto Look = [&](const FVector& Target, const FVector& Eye)
				{
					Cam->SetActorLocationAndRotation(Eye, FRotationMatrix::MakeFromXZ(Target - Eye, (Eye - Pl->Center()).GetSafeNormal()).Rotator());
					PC->SetViewTargetWithBlend(Cam.Get(), 0.f);
				};
				auto Face = [&](const FVector& Target) // pohled z očí hráče k cíli (kamera v hlavě; rotace ovladače je na kouli vůči gravitaci)
				{
					const FVector EyeUp = (Me->GetActorLocation() - Pl->Center()).GetSafeNormal();
					Look(Target - EyeUp * 250.0, Me->GetActorLocation() + EyeUp * 70.0);
				};
				auto Log = [&](const TCHAR* What)
				{
					FVector Eye; FRotator VR; PC->GetPlayerViewPoint(Eye, VR);
					const float Deg = FMath::RadiansToDegrees(FMath::Acos(FVector::DotProduct(VR.Vector(), (B->BodyLocation() - Eye).GetSafeNormal())));
					UE_LOG(LogTemp, Display, TEXT("Lunar: belltest t=%d %s state=%d dist=%.1fm real=%.1fm angle=%.0f shown=%d seen=%d rendered=%d contacts=%d credits=%.0f dust=%.2f emergency=%d"), N, What, static_cast<int32>(B->State), B->Distance() / 100.f,
						FVector::Dist(Eye, B->BodyLocation()) / 100.f, Deg, B->IsShown(), B->IsSeen(), B->IsRendered(), B->Contacts(), Eco->GetCredits(), Eco->GetInventory(), Eco->bEmergency);
				};
				const FVector Spot = Dir(80.0, 0.6), Up = Spot.GetSafeNormal(), Fw = FVector::CrossProduct(Up, FVector::RightVector).GetSafeNormal();
				const FVector Ground = Pl->SurfacePoint(Spot);
				if (N <= 4) // pózy zblízka za denního světla
				{
					Me->SetActorLocation(Pl->SurfacePoint(Dir(70.0, -1.5)) + Dir(70.0, -1.5) * 150.0);
					B->TestPose(N == 4 ? 0 : N - 1, Ground, Fw);
					B->bTestNoEnd = true;
					if (N <= 3) { B->TestState(ALunarBellwether::EBell::Idle); }
					const FVector R = FVector::CrossProduct(Up, Fw);
					if (N == 1) { Look(Ground + Up * 280.0, Ground + Fw * 900.0 + R * 300.0 + Up * 200.0); Snap(TEXT("stand")); }
					if (N == 2) { Look(Ground + Up * 170.0, Ground + Fw * 650.0 - R * 250.0 + Up * 150.0); Snap(TEXT("crouch")); }
					if (N == 3) { Look(Ground + Up * 300.0 + Fw * 80.0, Ground + Fw * 700.0 + R * 200.0 + Up * 250.0); Snap(TEXT("lean")); }
					if (N == 4) { Look(Ground + Up * 455.0 + Fw * 60.0, Ground + Fw * 260.0 + Up * 430.0); Snap(TEXT("face")); }
					return;
				}
				if (N == 5) // pozorovatel: hráč na pláni, entita 45 m před ním
				{
					Me->SetActorLocation(Ground + Up * 120.0);
					Eco->AddDust(Eco->GetInventoryCapacity()); Eco->AddCredits(1000.0);
					Eco->SetLevel(FName(TEXT("bell_contacts")), 0); // test začíná bez dotyků (hra mezitím mohla uložit)
					B->TestStart(45.f, Fw);
					Face(Me->GetActorLocation() + Fw * 4500.0);
					Log(TEXT("observe start")); D0 = B->Distance(); Snap(TEXT("observe"));
				}
				if (N == 6) { Log(*FString::Printf(TEXT("observe blocker=%s"), *B->SightBlocker())); }
				if (N == 7) { Face(Me->GetActorLocation() - Fw * 4500.0); Log(TEXT("turned away")); }
				if (N == 11) { Face(Me->GetActorLocation() + Fw * 4500.0); Log(*FString::Printf(TEXT("turned back (was %.1fm)"), D0 / 100.f)); Snap(TEXT("observe_closer")); }
				if (N == 13) { B->TestState(ALunarBellwether::EBell::Disturb); Log(TEXT("disturb")); }
				if (N == 15) { Log(TEXT("disturb shot")); Snap(TEXT("disturb")); }
				if (N == 17) { B->TestState(ALunarBellwether::EBell::Hunt); Face(Me->GetActorLocation() - Fw * 4500.0); Log(TEXT("hunt (looking away)")); }
				if (N > 17 && N < 32 && B->State == ALunarBellwether::EBell::Hunt) { Log(TEXT("hunt")); }
				if (N > 17 && N < 32 && B->State == ALunarBellwether::EBell::Contact) { Log(TEXT("CONTACT")); Snap(TEXT("contact")); }
				if (N == 32) // nouzová páka: hráč v hale, přepne páku, lov ho nenajde
				{
					B->TestState(ALunarBellwether::EBell::Idle);
					const FVector Hall = B->LeverLocation() + B->LeverForward() * 160.0 + FVector(0, 0, 100.0);
					Me->SetActorLocation(Hall);
					const bool bUsed = B->UseLever(nullptr, Hall);
					Log(*FString::Printf(TEXT("lever used=%d"), bUsed));
				}
				if (N == 34) { const FVector L0 = B->LeverLocation(), LF = B->LeverForward(); Look(L0 + FVector(0, 0, 130.0), L0 + LF * 420.0 + FVector::CrossProduct(FVector::UpVector, LF) * 120.0 + FVector(0, 0, 170.0)); Snap(TEXT("emergency_lever")); }
				if (N == 35) { B->bTestIgnoreClock = true; B->TestStart(55.f, Fw); B->TestState(ALunarBellwether::EBell::Hunt); Log(TEXT("hunt while safe")); }
				if (N > 35 && N < 52 && N % 2 == 0) { Log(TEXT("safe")); }
				if (N == 52) { B->UseLever(nullptr, B->LeverLocation() + FVector(0, 0, 120.0)); Eco->SetLevel(FName(TEXT("bell_contacts")), 2); B->TestContact(); Log(TEXT("third contact")); }
				if (N == 53) { Log(B->State == ALunarBellwether::EBell::Devour ? TEXT("devour scene running") : TEXT("devour scene MISSING")); }
				if (N == 54) { B->TestState(ALunarBellwether::EBell::Ending); } // scénu přeskočit (má vlastní lunar.devourtest)
				if (N == 55) { Log(TEXT("ending")); Snap(TEXT("ending")); }
				if (N == 59) { Snap(TEXT("ending_text")); }
				if (N > 61)
				{
					Log(TEXT("end"));
					if (FApp::IsUnattended()) { if (!GIsEditor) { FPlatformMisc::RequestExit(false); } return; }
					// ručně z konzole: vrátit hru do normálu (žádné ukončení)
					W->GetTimerManager().ClearTimer(H2);
					B->bTestNoEnd = false; B->bTestIgnoreClock = false; B->TestState(ALunarBellwether::EBell::Idle);
					Eco->bEmergency = false; PC->SetViewTargetWithBlend(Me, 0.f);
					if (Cam.IsValid()) { Cam->Destroy(); }
				}
			}), 1.5f, true);
		}), 7.f, false);
	}));

// lunar.bell start|hunt|catch|leave: Bellwether naostro u hráče (nic nepřesouvá, den a noc nehlídá, dokud neodejde)
static FAutoConsoleCommandWithWorldAndArgs GBellCmd(TEXT("lunar.bell"), TEXT("lunar.bell start|hunt|catch|ending|leave"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* W)
	{
		ALunarBellwether* B = ALunarBellwether::Get(W);
		APlayerController* PC = W ? W->GetFirstPlayerController() : nullptr;
		if (!B || !PC || !PC->GetPawn()) { return; }
		const FString Cmd = Args.Num() ? Args[0] : FString(TEXT("start"));
		FVector Eye; FRotator VR; PC->GetPlayerViewPoint(Eye, VR);
		if (Cmd == TEXT("leave")) { B->bTestIgnoreClock = false; B->TestState(ALunarBellwether::EBell::Leave); return; }
		B->bTestIgnoreClock = true;
		if (Cmd == TEXT("catch")) { B->PreviewCatch(); return; }   // jen chycení: zvedne, otočí, přitáhne (bez trestu)
		if (Cmd == TEXT("devour")) { B->PreviewDevour(); return; } // filmová scéna třetího chycení (pak konec)
		if (Cmd == TEXT("ending")) { B->PreviewEnding(); return; } // rovnou skrytý konec (Enter ho zavře do menu)
		B->TestStart(Cmd == TEXT("hunt") ? 30.f : 50.f, VR.Vector());
		if (Cmd == TEXT("hunt")) { B->TestState(ALunarBellwether::EBell::Hunt); }
	}));

// ---------------------------------------------------------------------------------------------------------------------
// TŘETÍ CHYCENÍ: filmová scéna (asi 50 s), pak spis POHLCEN. Postava se nehýbe, když se na ni díváš: hýbe se ve střizích.
//   0  průmyslová kamera: stojíš pod lampou, daleko za tebou hvězdy v jeho hrudi     6  totéž, je blíž     9  stojí nad tebou
//   12.5 z očí: dech, tlukot, pomalu se otáčíš (nechceš), až mu hledíš do tváře       19  tma, úder
//   19.4 podhled: zvedá tě k obličeji     26  z očí do tunelu prstenců, hledí praská, podprahové záběry prázdné základny
//   31.5 pozření: prstence zubů se zavírají, střihy na kameru (stojí tam shrbený, „OSOB V ZÁBĚRU: 1“)
//   38  tma a pískání v uších     40  kamera: nikdo, lampa svítí dál     45  lampa zhasne     46.2 jeho tvář přímo v kameře
// Zvuky SFX_Cine_* z ElevenLabs (C:\dev\audio_cine). Ručně: lunar.bell devour, test: lunar.devourtest [shot].
namespace
{
	const float DevCut[] = { 0.f, 6.f, 9.f, 12.5f, 19.f, 19.4f, 26.f, 31.5f, 38.f, 40.f, 46.2f, 46.7f, 50.f };
	constexpr int32 DevShots = 12;
	struct FDevCue { float At; const TCHAR* Name; float Vol; float Pitch; };
	const FDevCue DevCues[] = {
		{ 0.f, TEXT("SFX_Cine_Tape"), 0.7f, 1.f }, { 6.f, TEXT("SFX_Cine_Tape"), 0.8f, 0.9f }, { 9.f, TEXT("SFX_Cine_Tape"), 0.9f, 0.8f }, { 9.f, TEXT("SFX_Cine_Boom"), 0.7f, 1.f },
		{ 12.5f, TEXT("SFX_Cine_Breath"), 1.f, 1.f }, { 18.6f, TEXT("SFX_Bell_Sting"), 1.f, 1.f }, { 19.f, TEXT("SFX_Cine_Boom"), 1.f, 0.85f }, { 19.4f, TEXT("SFX_Catch_Grab"), 1.f, 1.f },
		{ 24.f, TEXT("SFX_Cine_Breath"), 0.8f, 1.15f }, { 27.3f, TEXT("SFX_Static_Burst"), 0.5f, 1.4f }, { 28.f, TEXT("SFX_Cine_Crack"), 1.f, 1.f }, { 28.6f, TEXT("SFX_Static_Burst"), 0.5f, 1.2f },
		{ 29.f, TEXT("SFX_Cine_Riser"), 0.9f, 1.f }, { 29.5f, TEXT("SFX_Static_Burst"), 0.6f, 1.f }, { 30.2f, TEXT("SFX_Static_Burst"), 0.6f, 0.8f }, { 30.8f, TEXT("SFX_Cine_Crack"), 1.f, 0.8f },
		{ 31.5f, TEXT("SFX_Catch_Devour"), 1.f, 1.f }, { 33.5f, TEXT("SFX_Cine_Tape"), 1.f, 1.f }, { 34.6f, TEXT("SFX_Catch_Devour"), 1.f, 0.7f }, { 35.6f, TEXT("SFX_Cine_Tape"), 1.f, 0.8f },
		{ 38.f, TEXT("SFX_Cine_Tinnitus"), 0.8f, 1.f }, { 40.f, TEXT("SFX_Cine_Tape"), 0.6f, 1.f }, { 45.f, TEXT("SFX_Clunk"), 0.5f, 0.6f },
		{ 46.2f, TEXT("SFX_Cine_Boom"), 1.f, 0.7f }, { 46.2f, TEXT("SFX_Bell_Sting"), 1.f, 0.8f }, { 46.7f, TEXT("SFX_Cine_Tape"), 1.f, 0.7f }, { 47.8f, TEXT("SFX_BellNear"), 1.f, 0.75f } };
	const float DevFlashAt[] = { 27.3f, 28.6f, 29.5f, 30.2f, 30.8f };
	bool GDevFilm = false; int32 GDevFrame = 0; // lunar.devourtest film: každý snímek scény do Saved/Film (spouštět s -usefixedtimestep -fps=60)
	float DevEase(float X) { X = FMath::Clamp(X, 0.f, 1.f); return X * X * (3.f - 2.f * X); }
}

void ALunarBellwether::BeginDevour()
{
	ALunarPlanet* Pl = Planet.Get();
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	AMyProjectCharacter* Ch = Player();
	if (!Pl || !PC || !Ch) { Enter(EBell::Ending); return; }
	FVector Eye; FRotator VR; PC->GetPlayerViewPoint(Eye, VR);
	DevUp = (Eye - Pl->Center()).GetSafeNormal(); DevF = BwTangent(DevUp, VR.Vector());
	if (DevF.IsNearlyZero()) { DevF = BwTangent(DevUp, FVector::ForwardVector); }
	DevR = FVector::CrossProduct(DevUp, DevF);
	DevO = Pl->SurfacePoint(DevUp); DevP0 = Ch->GetActorLocation(); CatchEye = Eye;
	DevCam = Pl->SurfacePoint((DevO + DevF * 1500.0 + DevR * 500.0 - Pl->Center()).GetSafeNormal()) + DevUp * 520.0;
	DevT = 0.f; DevShot = -1; DevCue = 0; DevFlash = -1; DevCutAt = 0.f; Dark = 0.f; Interf = 0.f; Blackout = 0.f;
	if (!CatchCam.IsValid()) { CatchCam = GetWorld()->SpawnActor<ACameraActor>(Eye, VR); }
	if (ACameraActor* Cam = CatchCam.Get()) { Cam->GetCameraComponent()->bConstrainAspectRatio = false; PC->SetViewTargetWithBlend(Cam, 0.f); }
	Ch->SetCine(true, true);
	Ch->GetCharacterMovement()->DisableMovement(); Ch->GetCharacterMovement()->Velocity = FVector::ZeroVector;
	PC->SetIgnoreMoveInput(true); PC->SetIgnoreLookInput(true);
	if (!DevLamp)
	{
		auto Lamp = [&](const FLinearColor& Col, float Radius, bool bShadow)
		{
			UPointLightComponent* L = NewObject<UPointLightComponent>(this);
			L->SetupAttachment(RootComponent); L->SetIntensityUnits(ELightUnits::Candelas); L->SetIntensity(0.f); L->SetAttenuationRadius(Radius);
			L->SetLightColor(Col); L->SetCastShadows(bShadow); L->RegisterComponent();
			return L;
		};
		DevLamp = Lamp(FLinearColor(0.82f, 0.9f, 1.f), 1700.f, true);      // jediná lampa nad tebou: ostrůvek světla ve tmě
		DevIR = Lamp(FLinearColor(0.8f, 1.f, 0.85f), 500.f, false);        // přísvit kamery (poslední záběr)
		DevGrade = NewObject<UPostProcessComponent>(this);
		DevGrade->SetupAttachment(RootComponent); DevGrade->bUnbound = true; DevGrade->Priority = 8.f;
		FPostProcessSettings& G = DevGrade->Settings;
		G.bOverride_FilmGrainIntensity = true; G.FilmGrainIntensity = 1.f;
		G.bOverride_SceneFringeIntensity = true; G.SceneFringeIntensity = 4.f;
		G.bOverride_VignetteIntensity = true; G.VignetteIntensity = 1.f;
		G.bOverride_ColorSaturation = true; G.ColorSaturation = FVector4(0.2f, 0.2f, 0.2f, 1.f);
		G.bOverride_AutoExposureBias = true; G.AutoExposureBias = -1.5f;
		G.bOverride_AutoExposureSpeedUp = true; G.AutoExposureSpeedUp = 20.f;   // střih = hned správná expozice, žádné dojíždění
		G.bOverride_AutoExposureSpeedDown = true; G.AutoExposureSpeedDown = 20.f;
		DevGrade->RegisterComponent();
		DevBed = LunarAudio::MakeLoop(RootComponent, TEXT("SFX_Cine_Bed_Loop"), 0.9f, 0.f);
		DevHeart = LunarAudio::MakeLoop(RootComponent, TEXT("SFX_Cine_Heart_Loop"), 1.f, 0.f);
	}
	DevLamp->SetWorldLocation(DevO + DevUp * 480.0); DevIR->SetWorldLocation(DevCam - DevUp * 10.0);
	DevGrade->BlendWeight = 1.f;
	LunarAudio::SetOn(DevBed, true); if (DevBed) { DevBed->AdjustVolume(0.1f, 0.35f); }
	if (ADayNightDirector* DN = TActorIterator<ADayNightDirector>(GetWorld()) ? *TActorIterator<ADayNightDirector>(GetWorld()) : nullptr) { DN->DuckMusic(true); }
}

void ALunarBellwether::DevSetShot(int32 S)
{
	ALunarPlanet* Pl = Planet.Get();
	AMyProjectCharacter* Ch = Player();
	if (!Pl || !Ch) { return; }
	DevShot = S; DevCutAt = DevT;
	auto Gnd = [&](const FVector& Off) { return Pl->SurfacePoint((DevO + Off - Pl->Center()).GetSafeNormal()); };
	auto Face = [&](int32 P) { const FTransform B = Body->GetComponentTransform(); DevFace = B.TransformPosition(BwFace[P]); DevLook = B.TransformVectorNoScale(BwLook[P]).GetSafeNormal(); };
	bool bMe = false;
	switch (S)
	{
	case 0: SetPose(0); Show(true); Place(Gnd(DevF * -3000.0), DevF); bMe = true; break;
	case 1: Place(Gnd(DevF * -1100.0), DevF); bMe = true; break;
	case 2: SetPose(2); Show(true); Place(Gnd(DevF * -260.0), DevF); Face(2); CatchFace = DevFace; bMe = true; break;
	case 3: LunarAudio::SetOn(DevHeart, true); break;
	case 5: SetPose(0); Show(true); Place(Gnd(DevF * -330.0), DevF); Face(0); DevHold = DevFace + DevLook * 170.0 - DevUp * 110.0; bMe = true;
		if (DevBed) { DevBed->AdjustVolume(1.5f, 1.f); }
		break;
	case 8: Show(false); LunarAudio::SetOn(DevBed, false, 0.02f); LunarAudio::SetOn(DevHeart, false, 0.02f); break; // tvrdý střih do ticha
	case 10: // stojí přímo před kamerou
	{
		SetPose(2); Show(true); Place(Gnd(DevF * 1380.0 + DevR * 460.0), -DevF); Face(2);
		const FVector Fw = (DevO + DevUp * 170.0 - DevCam).GetSafeNormal();
		Body->AddWorldOffset(DevCam + Fw * 270.0 - DevFace); Face(2);
		break;
	}
	case 11: Show(false); break;
	default: break;
	}
	Ch->SetActorHiddenInGame(!bMe);
	if (S <= 2) { Ch->SetActorLocation(DevP0); }
}

void ALunarBellwether::UpdateDevour(float Dt)
{
	DevT += Dt;
	ALunarPlanet* Pl = Planet.Get();
	AMyProjectCharacter* Ch = Player();
	ACameraActor* Cam = CatchCam.Get();
	if (!Pl || !Ch || !Cam || DevT >= DevCut[DevShots]) { EndDevour(); Enter(EBell::Ending); return; }
	int32 S = 0; while (S + 1 < DevShots && DevT >= DevCut[S + 1]) { ++S; }
	if (S != DevShot) { DevSetShot(S); }
	while (DevCue < static_cast<int32>(UE_ARRAY_COUNT(DevCues)) && DevT >= DevCues[DevCue].At) { LunarAudio::Play2D(this, DevCues[DevCue].Name, DevCues[DevCue].Vol, DevCues[DevCue].Pitch); ++DevCue; }
	const float Tm = DevT;
	FVector P = DevCam, Look = (DevO + DevUp * 170.0 - DevCam).GetSafeNormal(), CamUp = DevUp;
	float Fov = 55.f, Shake = 0.f, Lamp = 30.f, FaceGlow = 0.f, IR = 0.f, Sat = 0.15f;
	bDevCctv = true;
	const bool bInsert = S == 7 && ((Tm >= 33.5f && Tm < 33.9f) || (Tm >= 35.6f && Tm < 36.05f)); // střih na kameru: stojí tam shrbený
	switch (S)
	{
	case 2: if (Tm < 9.9f && FMath::FRand() < 0.4f) { Lamp = 4.f; } break;   // lampa zakolísá, když se objeví nad tebou
	case 3: // z očí: otáčíš se, i když nechceš
	{
		const float A = DevEase((Tm - 14.5f) / 4.f);
		const FVector Turned = DevF.RotateAngleAxis(180.f * A, DevUp), ToFace = (CatchFace - CatchEye).GetSafeNormal();
		P = CatchEye + DevUp * (1.5 * FMath::Sin(Tm * 2.2f)); Look = FMath::Lerp(Turned, ToFace, A * A * A).GetSafeNormal();
		Fov = 82.f; Shake = 0.25f + 0.5f * A; FaceGlow = 6.f * A; bDevCctv = false; Sat = 0.6f;
		break;
	}
	case 5: // podhled: zvedá tě
	{
		Ch->SetActorLocation(FMath::Lerp(DevP0, DevHold, DevEase((Tm - 19.4f) / 4.6f)));
		P = Pl->SurfacePoint((DevO + DevF * (650.0 - 130.0 * DevEase((Tm - 19.4f) / 6.6f)) - DevR * 380.0 - Pl->Center()).GetSafeNormal()) + DevUp * 45.0;
		Look = (Ch->GetActorLocation() + DevUp * 30.0 - P).GetSafeNormal();
		Fov = 60.f; Shake = 0.35f; Lamp = FMath::FRand() < 0.06f ? 3.f : 14.f; FaceGlow = 5.f; bDevCctv = false; Sat = 0.55f;
		break;
	}
	case 6: // z očí do tunelu prstenců
	{
		const float A = (Tm - 26.f) / 5.5f;
		P = DevFace + DevLook * FMath::Lerp(210.f, 85.f, DevEase(A)); Look = -DevLook;
		Fov = FMath::Lerp(78.f, 42.f, A); Shake = 0.2f + 0.5f * A; FaceGlow = 3.f; Lamp = 6.f; bDevCctv = false; Sat = 0.7f;
		StarSpin += Dt * 25.f * A;
		break;
	}
	case 7: // pozření
	{
		const float A = (Tm - 31.5f) / 6.5f;
		SetPose(bInsert ? 1 : 0);
		if (bInsert) { Lamp = 9.f; Shake = 0.3f; break; }
		P = DevFace + DevLook * FMath::Lerp(85.f, 45.f, A); Look = -DevLook;
		Fov = FMath::Lerp(42.f, 14.f, A * A); Shake = 0.6f + 1.6f * A; FaceGlow = 5.f + 3.f * FMath::Sin(Tm * 9.f); Lamp = 0.f; bDevCctv = false; Sat = 0.9f;
		StarSpin += Dt * (25.f + 60.f * A);
		if (StarsFace) { StarsFace->SetRelativeScale3D(FVector(0.04f, 0.2f, 0.25f) * (1.f + 1.2f * A)); }
		break;
	}
	case 9: if (Tm > 45.f) { Lamp = FMath::FRand() < (Tm - 45.f) ? 0.f : 30.f; } break; // nikdo; pak lampa zhasne
	case 10: Look = (DevFace - DevCam).GetSafeNormal(); Lamp = 0.f; IR = 3.f; FaceGlow = 4.f; Shake = 1.4f; break;
	default: break;
	}
	DevFlash = -1;
	if (S == 6) // podprahové záběry: prázdná základna, vitrína, ty na průmyslové kameře
	{
		for (int32 K = 0; K < static_cast<int32>(UE_ARRAY_COUNT(DevFlashAt)); ++K) { if (Tm >= DevFlashAt[K] && Tm < DevFlashAt[K] + 0.09f) { DevFlash = K; } }
		const FVector Pole = Pl->PoleTop();
		if (DevFlash == 0 || DevFlash == 4) { P = Pole + FVector(-250.0, 0.0, 170.0); Look = DevFlash == 0 ? FVector::ForwardVector : -FVector::ForwardVector; CamUp = FVector::UpVector; Fov = 85.f; Shake = 0.f; }
		else if (DevFlash == 1) { for (const ALunarStation* St : TActorRange<ALunarStation>(GetWorld())) { if (St->Kind == 3) { P = Pole + FVector(-LunarBase::HexX, 0.0, 170.0); Look = (St->ShelfAt() - P).GetSafeNormal(); } } CamUp = FVector::UpVector; Fov = 60.f; Shake = 0.f; }
		else if (DevFlash >= 2) { P = DevCam; Look = (DevO + DevUp * 300.0 - DevCam).GetSafeNormal(); Fov = 55.f; bDevCctv = true; Lamp = 14.f; }
	}
	if (ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>(); Eco && Eco->bEmergency && DevFlash >= 0) { Eco->bEmergency = false; }
	if (DevHeart && S >= 5) { DevHeart->SetPitchMultiplier(1.f + 0.7f * FMath::Clamp((Tm - 19.4f) / 18.6f, 0.f, 1.f)); } // srdce zrychluje
	DevLamp->SetIntensity(Lamp); DevIR->SetIntensity(IR);
	if (FaceLight) { FaceLight->SetIntensity(FaceGlow); }
	DevGrade->Settings.ColorSaturation = FVector4(Sat, Sat, Sat, 1.f);
	const FRotator R = FRotationMatrix::MakeFromXZ(Look, CamUp).Rotator() + FRotator(FMath::FRandRange(-Shake, Shake), FMath::FRandRange(-Shake, Shake), FMath::FRandRange(-Shake, Shake) * 0.6f)
		+ (bDevCctv ? FRotator(0.12f * FMath::Sin(Tm * 0.7f), 0.15f * FMath::Sin(Tm * 0.43f), 0.f) : FRotator::ZeroRotator);
	Cam->SetActorLocationAndRotation(P, R);
	Cam->GetCameraComponent()->SetFieldOfView(Fov);
	if (GDevFilm) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Film/f_%05d.jpg"), GDevFrame++), true, false); }
}

void ALunarBellwether::EndDevour()
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (DevLamp) { DevLamp->SetIntensity(0.f); DevIR->SetIntensity(0.f); DevGrade->BlendWeight = 0.f; }
	if (FaceLight) { FaceLight->SetIntensity(0.f); }
	LunarAudio::SetOn(DevBed, false); LunarAudio::SetOn(DevHeart, false);
	if (AMyProjectCharacter* Ch = Player())
	{
		Ch->SetActorLocation(DevP0); Ch->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
		Ch->SetCine(false, false); Ch->SetActorHiddenInGame(false);
		if (PC) { PC->SetViewTargetWithBlend(Ch, 0.f); }
	}
	if (PC) { PC->SetIgnoreMoveInput(false); PC->SetIgnoreLookInput(false); }
	if (ACameraActor* Cam = CatchCam.Get()) { Cam->Destroy(); }
	CatchCam.Reset();
	DevT = -1.f; DevShot = -1;
}

void ALunarBellwether::DrawDevour(ALunarHUD* H, float SX, float SY)
{
	const float S = SY / 720.f, Tm = DevT;
	static UFont* Mono = [] { UFont* O = LoadObject<UFont>(nullptr, TEXT("/Engine/EngineFonts/DroidSansMono.DroidSansMono")); if (O) { O->AddToRoot(); } return O; }();   // kořen: jinak ho GC uklidí a statický ukazatel visí
	UFont* Font = Mono ? Mono : ALunarHUD::TermFont();
	const FVector2D Mid(SX * 0.5f, SY * 0.5f);
	auto Grain = [&](int32 N, float A) { for (int32 I = 0; I < N; ++I) { const float G = FMath::FRand(); H->DrawRect(FLinearColor(G, G, G, A), FMath::FRand() * SX, FMath::FRand() * SY, (1 + FMath::FRand() * 4) * S, 1.5f * S); } };
	if (DevShot == 4 || DevShot == 8 || DevShot == 11) { H->DrawRect(FLinearColor::Black, 0, 0, SX, SY); Grain(120, 0.05f); return; }
	if (bDevCctv) // průmyslová kamera: zelenavý nádech, řádky, údaje
	{
		H->DrawRect(FLinearColor(0.05f, 0.1f, 0.06f, 0.2f), 0, 0, SX, SY);
		for (float Y = 0; Y < SY; Y += 3.f * S) { H->DrawRect(FLinearColor(0, 0, 0, 0.22f), 0, Y, SX, 1.f * S); }
		H->DrawRect(FLinearColor(1, 1, 1, 0.05f), 0, FMath::Fmod(Tm * 70.f * S, SY), SX, 14.f * S);
		const int32 Sec = 31 + static_cast<int32>(Tm);
		const FLinearColor Tc(0.85f, 0.9f, 0.85f, 0.9f);
		auto Put = [&](const FString& Tx, float X, float Y, bool bRight) { float W = 0.f, Hh = 0.f; H->GetTextSize(Tx, W, Hh, Font, 0.8f * S); const float Px = bRight ? X - W : X; H->DrawText(Tx, FLinearColor(0, 0, 0, 0.8f), Px + 2 * S, Y + 2 * S, Font, 0.8f * S); H->DrawText(Tx, Tc, Px, Y, Font, 0.8f * S); };
		Put(TEXT("CAM 03   PLÁŇ JIH"), 40 * S, 30 * S, false);
		Put(FString::Printf(TEXT("02:%02d:%02d:%02d"), 17 + Sec / 60, Sec % 60, static_cast<int32>(FMath::Frac(Tm) * 25.f)), SX - 40 * S, 30 * S, true);
		Put(FString::Printf(TEXT("OSOB V ZÁBĚRU: %d"), DevShot <= 2 || DevShot == 6 || DevShot == 7 ? 1 : 0), 40 * S, SY - 56 * S, false); // jeho kamera nevidí; při pozření pořád hlásí jednu
		if (FMath::Fmod(Tm, 1.f) < 0.6f) { H->DrawRect(FLinearColor(0.9f, 0.1f, 0.08f), SX - 118 * S, SY - 50 * S, 12 * S, 12 * S); }
		Put(TEXT("REC"), SX - 40 * S, SY - 56 * S, true);
		for (int32 I = 0; I < 4; ++I) // rohové značky
		{
			const float Cx = (I & 1) ? SX - 24 * S : 24 * S, Cy = (I & 2) ? SY - 20 * S : 20 * S, Dx = (I & 1) ? -1.f : 1.f, Dy = (I & 2) ? -1.f : 1.f;
			H->DrawRect(Tc, Dx > 0 ? Cx : Cx - 26 * S, Cy, 26 * S, 2 * S); H->DrawRect(Tc, Cx, Dy > 0 ? Cy : Cy - 26 * S, 2 * S, 26 * S);
		}
		Grain(500, 0.1f);
	}
	else if (DevFlash < 0)
	{
		if (DevShot == 3) // dech mlží hledí
		{
			const float B = 0.5f + 0.5f * FMath::Sin(Tm * 2.2f);
			for (int32 K = 0; K < 8; ++K) { const float E = (0.03f + 0.025f * K) * SY * (0.6f + 0.4f * B); H->DrawRect(FLinearColor(0.7f, 0.8f, 0.9f, 0.025f), 0, SY - E, SX, E); }
		}
		if (DevShot >= 6) // hledí praská: praskliny přibývají
		{
			const float K = FMath::Clamp((Tm - 28.f) / 5.f, 0.f, 1.f);
			const FVector2D C0(SX * 0.63f, SY * 0.38f);
			for (int32 Ray = 0; Ray < 11 && Tm > 28.f; ++Ray)
			{
				FVector2D A0 = C0; float Ang = Ray * 0.571f + 0.3f * FMath::Sin(Ray * 5.1f);
				const int32 Seg = static_cast<int32>((2 + (Ray * 7) % 6) * (0.25f + 0.75f * K) + 1);
				for (int32 J = 0; J < Seg; ++J)
				{
					Ang += 0.5f * FMath::Sin(Ray * 12.9898f + J * 78.233f);
					const FVector2D A1 = A0 + FVector2D(FMath::Cos(Ang), FMath::Sin(Ang)) * (38.f + 30.f * FMath::Frac(Ray * 0.37f + J * 0.61f)) * S;
					H->DrawLine(A0.X + 1.5f * S, A0.Y + 1.5f * S, A1.X + 1.5f * S, A1.Y + 1.5f * S, FLinearColor(0, 0, 0, 0.5f), 2.f * S);
					H->DrawLine(A0.X, A0.Y, A1.X, A1.Y, FLinearColor(0.85f, 0.92f, 1.f, 0.55f), 1.5f * S);
					A0 = A1;
				}
			}
		}
		if (DevShot == 7) // prstence zubů se zavírají kolem středu (tunel jeho obličeje tě polyká)
		{
			const float K = FMath::Clamp((Tm - 31.5f) / 6.5f, 0.f, 1.f), Beat = 0.03f * FMath::Sin(Tm * 9.f);
			for (int32 Ring = 0; Ring < 3; ++Ring)
			{
				const float Rr = SY * FMath::Max(0.f, FMath::Lerp(0.95f + 0.3f * Ring, -0.1f + 0.06f * Ring, FMath::Pow(K, 1.4f - 0.2f * Ring)) + Beat);
				const int32 Teeth = 13 + 8 * Ring;
				const float Rot = Tm * (Ring % 2 ? -0.5f : 0.35f) * (1.f + 2.f * K);
				const FLinearColor Col = Ring == 0 ? FLinearColor(0, 0, 0, 1.f) : FLinearColor(0.f, 0.f, 0.f, 0.6f);
				for (int32 Q = 0; Q < 260; ++Q)
				{
					const float Ang = Q / 260.f * 2.f * PI, Saw = FMath::Abs(FMath::Frac((Ang + Rot) * Teeth / (2.f * PI)) - 0.5f) * 2.f; // 0 špička zubu, 1 mezera
					const float R0 = Rr * (0.72f + 0.28f * Saw), R1 = SX * 0.75f;
					H->DrawLine(Mid.X + FMath::Cos(Ang) * R0, Mid.Y + FMath::Sin(Ang) * R0, Mid.X + FMath::Cos(Ang) * R1, Mid.Y + FMath::Sin(Ang) * R1, Col, 26.f * S);
				}
			}
			if (K > 0.9f) { H->DrawRect(FLinearColor(0, 0, 0, (K - 0.9f) * 10.f), 0, 0, SX, SY); }
		}
		const float Bar = SY * 0.115f; // filmové pruhy
		H->DrawRect(FLinearColor::Black, 0, 0, SX, Bar); H->DrawRect(FLinearColor::Black, 0, SY - Bar, SX, Bar);
		Grain(260, 0.07f);
	}
	else { Grain(900, 0.16f); H->DrawRect(FLinearColor(0.4f, 0.f, 0.f, 0.12f), 0, 0, SX, SY); } // podprahový záběr: hrubý šum
	if (Tm - DevCutAt < 0.13f) // střih: roztržený obraz
	{
		for (int32 K = 0; K < 7; ++K) { const float Y = FMath::FRand() * SY, G = FMath::FRand(); H->DrawRect(FLinearColor(G, G, G, 0.5f), FMath::FRandRange(-0.2f, 0.4f) * SX, Y, SX * 0.8f, (3 + 26 * FMath::FRand()) * S); }
		H->DrawRect(FLinearColor(0, 0, 0, 0.5f), 0, 0, SX, SY);
	}
}

// lunar.devourtest [shot]: přesune hráče na pláň, spustí filmovou scénu třetího chycení a vyfotí každý záběr; pak spis (bez pauzy).
static FAutoConsoleCommandWithWorldAndArgs GDevourTest(TEXT("lunar.devourtest"), TEXT("Headless test of the devour cutscene"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* W)
	{
		static FTimerHandle H1, H2;
		static int32 Next = 0;
		static bool bShot = false, bStarted = false;
		bShot = Args.Contains(TEXT("shot")); Next = 0; bStarted = false; GDevFilm = Args.Contains(TEXT("film")); GDevFrame = 0;
		W->GetTimerManager().SetTimer(H1, FTimerDelegate::CreateLambda([W]()
		{
			ALunarPlanet* Pl = TActorIterator<ALunarPlanet>(W) ? *TActorIterator<ALunarPlanet>(W) : nullptr;
			ALunarBellwether* B = ALunarBellwether::Get(W);
			APawn* Me = W->GetFirstPlayerController() ? W->GetFirstPlayerController()->GetPawn() : nullptr;
			if (!Pl || !B || !Me) { UE_LOG(LogTemp, Display, TEXT("Lunar: devourtest missing")); if (!GIsEditor) { FPlatformMisc::RequestExit(false); } return; }
			Me->SetActorLocation(Pl->SurfacePoint((Pl->PoleTop() + FVector(9000.0, 5000.0, 0.0) - Pl->Center()).GetSafeNormal()) + FVector(0, 0, 110.0));
			W->GetTimerManager().SetTimer(H2, FTimerDelegate::CreateLambda([W, B]()
			{
				static const float At[] = { 3.f, 7.5f, 10.5f, 14.f, 18.8f, 23.5f, 27.33f, 29.f, 33.f, 33.6f, 36.5f, 42.f, 46.4f };
				static const TCHAR* const Nm[] = { TEXT("cctv_far"), TEXT("cctv_near"), TEXT("cctv_over"), TEXT("eyes"), TEXT("turned"), TEXT("lift"), TEXT("flash"), TEXT("face"), TEXT("devour"), TEXT("insert"), TEXT("devour2"), TEXT("empty"), TEXT("lens") };
				if (!bStarted) { bStarted = true; B->bTestNoEnd = true; B->PreviewDevour(); UE_LOG(LogTemp, Display, TEXT("Lunar: devourtest start state=%d"), static_cast<int32>(B->State)); return; }
				const float Tm = B->DevourTime();
				if (Next < static_cast<int32>(UE_ARRAY_COUNT(At)) && Tm >= At[Next])
				{
					UE_LOG(LogTemp, Display, TEXT("Lunar: devourtest t=%.1f %s state=%d"), Tm, Nm[Next], static_cast<int32>(B->State));
					if (bShot) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Screenshots/dev_%02d_%s.png"), Next, Nm[Next]), true, false); }
					++Next;
				}
				if (Tm < 0.f && Next > 0) // scéna skončila: spis
				{
					UE_LOG(LogTemp, Display, TEXT("Lunar: devourtest done state=%d shots=%d"), static_cast<int32>(B->State), Next);
					if (FApp::IsUnattended()) { if (!GIsEditor) { FPlatformMisc::RequestExit(false); } } else { W->GetTimerManager().ClearTimer(H2); }
				}
			}), 0.05f, true, 2.f);
		}), 4.f, false);
	}));

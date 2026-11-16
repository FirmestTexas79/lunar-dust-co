#include "Lunar/LunarScribe.h"
#include "Lunar/LunarStation.h"
#include "Lunar/LunarPlanet.h"
#include "Lunar/LunarHUD.h"
#include "Lunar/LunarAudio.h"
#include "Lunar/LunarVisual.h"
#include "Lunar/LunarTypes.h"
#include "Lunar/LunarDayOne.h"
#include "Lunar/LunarDread.h"
#include "Lunar/LunarAmbience.h"
#include "Lunar/LunarBellwether.h"
#include "Kismet/GameplayStatics.h"
#include "Lunar/DayNightDirector.h"
#include "Lunar/EnemyUnit.h"
#include "Lunar/LunarEconomySubsystem.h"
#include "MyProjectCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/PointLightComponent.h"
#include "Components/AudioComponent.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "ImageUtils.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Serialization/BufferArchive.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "TextureResource.h"
#include "Engine/StaticMesh.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "UnrealClient.h"
#include "Misc/Paths.h"
#include "TimerManager.h"

static float GScribeBias = 0.5f;   // změřeno lunar.scribetest v hale: 0 -> jas 44, 2 -> 116 (z 255)
static FAutoConsoleVariableRef CVarScribeBias(TEXT("lunar.photobias"), GScribeBias, TEXT("Expozice fotky (EV)"));
namespace
{
	const TCHAR* ScWords[8] = { TEXT("TOMÁŠ"), TEXT("NEBYL"), TEXT("PRVNÍ."), TEXT("ZVON"), TEXT("ZVONÍ"), TEXT("PRO"), TEXT("KAŽDÉHO"), TEXT("ZAMETAČE.") };
	UStaticMesh* ScMesh(const TCHAR* N) { return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Art/Meshes/%s.%s"), N, N)); }
	ADayNightDirector* ScDirector(UWorld* W) { return TActorIterator<ADayNightDirector>(W) ? *TActorIterator<ADayNightDirector>(W) : nullptr; }
	ALunarStation* ScHouse(UWorld* W) { for (ALunarStation* St : TActorRange<ALunarStation>(W)) { if (St->Kind == 3) { return St; } } return nullptr; }
}

ALunarScribe::ALunarScribe()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

ALunarScribe* ALunarScribe::Get(const UWorld* W)
{
	return W && TActorIterator<ALunarScribe>(const_cast<UWorld*>(W)) ? *TActorIterator<ALunarScribe>(const_cast<UWorld*>(W)) : nullptr;
}

FVector ALunarScribe::UpAt(const FVector& P) const
{
	const ALunarPlanet* Pl = TActorIterator<ALunarPlanet>(GetWorld()) ? *TActorIterator<ALunarPlanet>(GetWorld()) : nullptr;
	return Pl ? (P - Pl->Center()).GetSafeNormal() : FVector::UpVector;
}

FVector ALunarScribe::OnGround(const FVector& P, float Off) const
{
	const FVector U = UpAt(P);
	FHitResult Hit; FCollisionQueryParams Q; Q.AddIgnoredActor(this);
	if (const APlayerController* PC = GetWorld()->GetFirstPlayerController()) { if (PC->GetPawn()) { Q.AddIgnoredActor(PC->GetPawn()); } }
	return (GetWorld()->LineTraceSingleByChannel(Hit, P + U * 600.f, P - U * 3000.f, ECC_Visibility, Q) ? Hit.ImpactPoint : P) + U * Off;
}

float ALunarScribe::Ground(const FVector& P) const
{
	FHitResult Hit; FCollisionQueryParams Q; Q.AddIgnoredActor(this);
	if (const APlayerController* PC = GetWorld()->GetFirstPlayerController()) { if (PC->GetPawn()) { Q.AddIgnoredActor(PC->GetPawn()); } }
	return GetWorld()->LineTraceSingleByChannel(Hit, P + FVector(0, 0, 250), P - FVector(0, 0, 1500), ECC_Visibility, Q) ? Hit.ImpactPoint.Z : P.Z;
}

void ALunarScribe::Appear(const FVector& Near, float Dist)
{
	if (!Body) { return; }
	const float A = FMath::FRandRange(0.f, 2.f * PI);
	Pos = Near + FVector(FMath::Cos(A), FMath::Sin(A), 0.f) * Dist; Pos.Z = Ground(Pos) + 35.f;
	LastGlyph = Pos; bActive = true; bForced = false; bRetreat = false; Freeze = 0.f; Life = 0.f;
	Body->SetWorldLocation(Pos); Body->SetVisibility(true);
	LunarAudio::SetOn(Hum, true);
	UE_LOG(LogTemp, Display, TEXT("Lunar: scribe appear %s"), *Pos.ToCompactString());
}

void ALunarScribe::Vanish(bool bForNight)
{
	bActive = false; bRetreat = false; Freeze = 0.f;
	if (Body) { Body->SetVisibility(false); }
	LunarAudio::SetOn(Hum, false, 1.5f);
}

void ALunarScribe::Tick(float Dt)
{
	Super::Tick(Dt);
	ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	AMyProjectCharacter* Me = PC ? Cast<AMyProjectCharacter>(PC->GetPawn()) : nullptr;
	if (!Cam) // jednou: Písař, foťák (záznam + blesk), smyčka šepotu, mimik a halucinace
	{
		Body = NewObject<UStaticMeshComponent>(this); Body->SetupAttachment(RootComponent); Body->RegisterComponent();
		Body->SetStaticMesh(ScMesh(TEXT("SM_Scribe"))); Body->SetCollisionEnabled(ECollisionEnabled::NoCollision); Body->SetCastShadow(false);
		Body->bVisibleInSceneCaptureOnly = true; Body->SetVisibility(false);
		Mimic = NewObject<UStaticMeshComponent>(this); Mimic->SetupAttachment(RootComponent); Mimic->RegisterComponent();
		Mimic->SetCollisionEnabled(ECollisionEnabled::NoCollision); Mimic->bVisibleInSceneCaptureOnly = true; Mimic->SetVisibility(false);
		Hallu = NewObject<UStaticMeshComponent>(this); Hallu->SetupAttachment(RootComponent); Hallu->RegisterComponent();
		Hallu->SetCollisionEnabled(ECollisionEnabled::NoCollision); Hallu->SetCastShadow(false); Hallu->SetVisibility(false);
		TomasEcho = NewObject<UStaticMeshComponent>(this); TomasEcho->SetupAttachment(RootComponent); TomasEcho->RegisterComponent();
		TomasEcho->SetStaticMesh(ScMesh(TEXT("SM_Crew_Tomas"))); TomasEcho->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		TomasEcho->bVisibleInSceneCaptureOnly = true; TomasEcho->SetVisibility(false);
		for (int32 I = 0; I < 7; ++I) // 6 fotek na nástěnku + nevyvolaná
		{
			UTextureRenderTarget2D* RT = NewObject<UTextureRenderTarget2D>(this); RT->InitAutoFormat(256, 256); RT->ClearColor = FLinearColor::Black; RT->UpdateResourceImmediate(true);
			if (I < 6) { Shots.Add(RT); ShotPose.Add(FTransform::Identity); } else { Ghost = RT; }
		}
		Photo = Shots[0];
		Cam = NewObject<USceneCaptureComponent2D>(this); Cam->SetupAttachment(RootComponent);
		Cam->FOVAngle = 65.f; Cam->TextureTarget = Photo; Cam->bCaptureEveryFrame = false; Cam->bCaptureOnMovement = false;
		Cam->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR; Cam->bAlwaysPersistRenderingState = true;
		Cam->PostProcessSettings.bOverride_AutoExposureMethod = true; Cam->PostProcessSettings.AutoExposureMethod = EAutoExposureMethod::AEM_Manual;   // pevná expozice, jeden snímek nemá z čeho se přizpůsobit
		Cam->PostProcessSettings.bOverride_AutoExposureApplyPhysicalCameraExposure = true; Cam->PostProcessSettings.AutoExposureApplyPhysicalCameraExposure = false;
		Cam->PostProcessSettings.bOverride_AutoExposureBias = true; Cam->PostProcessSettings.AutoExposureBias = GScribeBias;
		Cam->RegisterComponent();
		Flash = NewObject<UPointLightComponent>(this); Flash->SetupAttachment(RootComponent);
		Flash->SetIntensityUnits(ELightUnits::Candelas); Flash->SetIntensity(60.f); Flash->SetAttenuationRadius(1800.f); Flash->SetCastShadows(false); Flash->SetVisibility(false);
		Flash->RegisterComponent();
		Hum = LunarAudio::MakeLoop(Body, TEXT("SFX_Amb_Whisper"), 0.9f, 1600.f);
	}
	if (CaptureIn > 0) { --CaptureIn; Cam->PostProcessSettings.AutoExposureBias = GScribeBias; Cam->CaptureScene(); }   // několik snímků za sebou: expozice záznamu se ustálí, blesk svítí
	else if (SavePending >= 0 && Shots.IsValidIndex(SavePending)) // fotka nástěnky do pozice uložení (Saved/Photos/slotN/shot_K.png)
	{
		FBufferArchive Ar;
		if (FImageUtils::ExportRenderTarget2DAsPNG(Shots[SavePending], Ar))
		{
			FFileHelper::SaveArrayToFile(Ar, *PhotoPath(SavePending));
			if (AlbumPending >= 0) { FFileHelper::SaveArrayToFile(Ar, *AlbumFile(AlbumPending, false)); FFileHelper::SaveStringToFile(PhotoCap, *AlbumFile(AlbumPending, true), FFileHelper::EEncodingOptions::ForceUTF8); AlbumPending = -1; }
		}
		if (Pins.IsValidIndex(SavePending)) { if (UMaterialInstanceDynamic* M = Cast<UMaterialInstanceDynamic>(Pins[SavePending]->GetMaterial(0))) { M->SetTextureParameterValue(TEXT("Tex"), Shots[SavePending]); } }
		if (ULunarEconomySubsystem* E = GetWorld()->GetSubsystem<ULunarEconomySubsystem>()) { E->SetLevel(TEXT("shot_n"), ShotN); }
		SavePending = -1;
	}
	if (FlashT > 0.f && (FlashT -= Dt) <= 0.f) { Flash->SetVisibility(false); }
	PhotoT -= Dt; SnapCool -= Dt;
	if (Pins.Num() == 0) { BuildBoard(); }
	if (HauntSlot >= 0) // nástěnka: Písař stojí na místě staré fotky, pár snímků do ní a pak uklidit
	{
		if (HauntFrames == 0)
		{
			if (Me) { Cam->HiddenActors.AddUnique(Me); }
			Cam->TextureTarget = Shots[HauntSlot]; Cam->SetWorldTransform(ShotPose[HauntSlot]); CaptureIn = 4; HauntFrames = 6;
		}
		else if (--HauntFrames == 0)
		{
			if (!bActive) { Body->SetVisibility(false); } else { Body->SetWorldLocation(Pos); }
			UE_LOG(LogTemp, Display, TEXT("Lunar: haunt slot=%d"), HauntSlot); HauntSlot = -1;
		}
	}
	for (int32 I = Glyphs.Num() - 1; I >= 0; --I) // znaky v prachu vyhasnou po 2,5 min
	{
		if ((GlyphAge[I] += Dt) > 150.f) { if (Glyphs[I]) { Glyphs[I]->DestroyComponent(); } Glyphs.RemoveAt(I); GlyphAge.RemoveAt(I); GlyphShot.RemoveAt(I); }
	}
	if (!Eco || !Me || Eco->IsMenuOpen()) { return; }
	if (PC->WasInputKeyJustPressed(EKeys::C) && SnapCool <= 0.f && Eco->StationMenu == 0) { Snap(); }
	if (EndState > 0) { EndT += Dt; if (EndState == 1 && EndT > 7.f) { EndState = 2; EndT = 0.f; ALunarHUD::Achieve(7); } return; }
	if (Eco->GetLevel(TEXT("scribe_end")) == 1 && !bShrine) // konec PÍSAŘ: v noci stojí uprostřed Kráteru ticha
	{
		const ADayNightDirector* DNs = ScDirector(GetWorld());
		if (DNs && DNs->IsNight() && FVector::Dist(Me->GetActorLocation(), ALunarAmbience::CraterCenter(GetWorld())) < 5000.f) { StartShrine(); }
	}
	if (bShrine) { Body->SetWorldRotation(FRotationMatrix::MakeFromZX(UpAt(Pos), Me->GetActorLocation() - Pos).Rotator()); return; }
	TickScribe(Dt, Eco, Me);
	TickKnock(Dt, Eco, Me);
	TickHallu(Dt, Eco, Me);
	ALunarStation* St = ScHouse(GetWorld());
	const ADayNightDirector* DN = ScDirector(GetWorld());
	if (St && DN)
	{
		const int32 Day = DN->GetDay();
		const int32 Gh = Eco->GetLevel(TEXT("ghost_photo"));
		if (Gh == 1 && DN->IsNight() && NightT > 90.f && GhostDay != Day && St->bPrologue == false) { GhostDay = Day; GhostShot(Me); }   // foťák cvakne sám, za tvými zády
		if (bWasLostOpen && !St->bLostOpen && Gh == 2 && !DN->IsDark()) { RevealGhost(); }                                              // ráno, po zavření krabice
		bWasLostOpen = St->bLostOpen;
		if (DN->IsNight() && NightT > 120.f && HauntDay != Day && ShotN > 0) // jednou za noc (napůl): na fotce na nástěnce přibude Písař
		{
			HauntDay = Day;
			if (FMath::RandBool() && Pins.Num() && FVector::Dist(Me->GetActorLocation(), Pins[0]->GetComponentLocation()) > 800.f) { Haunt(FMath::RandRange(0, FMath::Min(ShotN, 6) - 1)); }
		}
		if (bActive && !bCamHacked && St->Cams.Num() && FVector::Dist2D(Pos, Me->GetActorLocation()) < 1400.f) // 5: kamera v hale na chvíli ukáže jeho pohled
		{
			bCamHacked = true; CamHackT = 1.6f; CamHackOld = St->Cams[0]->GetComponentTransform();
			St->Cams[0]->HideComponent(Body);
			const FVector Eye = Pos + FVector(0, 0, 270);
			St->Cams[0]->SetWorldLocationAndRotation(Eye, (Me->GetActorLocation() + FVector(0, 0, 60) - Eye).Rotation());
		}
		if (CamHackT > 0.f && (CamHackT -= Dt) <= 0.f) { St->Cams[0]->SetWorldTransform(CamHackOld); }
		else if (CamHackT > 0.f && bActive) { const FVector Eye = Pos + FVector(0, 0, 270); St->Cams[0]->SetWorldLocationAndRotation(Eye, (Me->GetActorLocation() + FVector(0, 0, 60) - Eye).Rotation()); }
	}
}

FString ALunarScribe::PhotoPath(int32 I) const
{
	const ULunarEconomySubsystem* E = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	return FPaths::ProjectSavedDir() / FString::Printf(TEXT("Photos/slot%d/shot_%d.png"), E ? E->GetSlot() : 0, I);
}

void ALunarScribe::BuildBoard()
{
	ALunarStation* St = ScHouse(GetWorld());
	UMaterialInterface* PM = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Poster.M_Poster"));
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")), *Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
	if (!St || !PM || !Cube || !Plane) { return; }
	const FTransform T = FTransform(FRotator(0.f, 90.f, 0.f), FVector(LunarBase::BoardAt)) * St->GetActorTransform();   // volně stojící nástěnka v hale, čelem do haly
	auto Make = [&](UStaticMesh* M, const FVector& L, const FVector& Sc, const FRotator& R) {
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this); C->SetStaticMesh(M); C->SetupAttachment(RootComponent); C->RegisterComponent();
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetCastShadow(false);
		C->SetWorldTransform(FTransform(R, L, Sc) * T); return C; };
	const FVector B(0.f, 0.f, 175.f);   // korková deska na dvou nohách, čelem k -Y (v hale k +X)
	for (const float X : { -80.f, 80.f }) { UStaticMeshComponent* Leg = Make(Cube, FVector(X, 5.f, 88.f), FVector(0.05f, 0.05f, 1.76f), FRotator::ZeroRotator); LunarVisual::Tint(Leg, FLinearColor(0.15f, 0.15f, 0.17f)); Leg->SetCollisionProfileName(TEXT("BlockAll")); }
	UStaticMeshComponent* Cork = Make(Cube, B, FVector(1.9f, 0.04f, 1.15f), FRotator::ZeroRotator);
	LunarVisual::Tint(Cork, FLinearColor(0.32f, 0.2f, 0.1f)); Cork->SetCollisionProfileName(TEXT("BlockAll"));   // nedá se projít
	for (int32 I = 0; I < 6; ++I)
	{
		const FVector P = B + FVector(-58.f + (I % 3) * 58.f, -4.f, 26.f - (I / 3) * 56.f);
		const float Tilt = FMath::FRandRange(-7.f, 7.f);
		UStaticMeshComponent* Fr = Make(Cube, P + FVector(0, 1.5f, -4.f), FVector(0.44f, 0.01f, 0.52f), FRotator(Tilt, 0.f, 0.f));
		LunarVisual::Tint(Fr, FLinearColor(0.9f, 0.88f, 0.82f), 0.3f); Fr->SetVisibility(false); Frames.Add(Fr);
		UStaticMeshComponent* Pic = Make(Plane, P, FVector(0.38f, 0.38f, 1.f), FRotator(0.f, 180.f, 90.f + Tilt));
		UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(PM, Pic); M->SetTextureParameterValue(TEXT("Tex"), Shots[I]); Pic->SetMaterial(0, M);
		Pic->SetVisibility(false); Pins.Add(Pic);
		if (UTexture2D* Tx = FPaths::FileExists(PhotoPath(I)) ? FImageUtils::ImportFileAsTexture2D(PhotoPath(I)) : nullptr) // uložená fotka této pozice
		{
			Loaded.Add(Tx); M->SetTextureParameterValue(TEXT("Tex"), Tx); Pic->SetVisibility(true); Frames.Last()->SetVisibility(true);
		}
	}
}

int32 ALunarScribe::AlbumCount() const
{
	const ULunarEconomySubsystem* E = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	return FMath::Max(ShotN, E ? E->GetLevel(TEXT("shot_n")) : 0);
}

FString ALunarScribe::AlbumFile(int32 I, bool bCaption) const
{
	const ULunarEconomySubsystem* E = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	return FPaths::ProjectSavedDir() / FString::Printf(TEXT("Photos/slot%d/album_%03d.%s"), E ? E->GetSlot() : 0, I, bCaption ? TEXT("txt") : TEXT("png"));
}

UTexture* ALunarScribe::BoardTex(int32 I) const
{
	if (!Pins.IsValidIndex(I) || !Pins[I]->IsVisible()) { return nullptr; }
	UTexture* T = nullptr;
	if (const UMaterialInstanceDynamic* M = Cast<UMaterialInstanceDynamic>(Pins[I]->GetMaterial(0))) { M->GetTextureParameterValue(FHashedMaterialParameterInfo(TEXT("Tex")), T); }
	return T;
}

FVector ALunarScribe::BoardAt() const { return Pins.Num() > 1 ? Pins[1]->GetComponentLocation() : FVector::ZeroVector; }

void ALunarScribe::LogGhost()
{
	for (UTextureRenderTarget2D* RT : { Ghost, Photo })
	{
		TArray<FColor> Px; if (RT) { RT->GameThread_GetRenderTargetResource()->ReadPixels(Px); }
		double Sum = 0.0; for (const FColor& C : Px) { Sum += (C.R + C.G + C.B) / 3.0; }
		UE_LOG(LogTemp, Display, TEXT("Lunar: ghost rt avg=%.1f same=%d target=%d"), Px.Num() ? Sum / Px.Num() : -1.0, RT == Photo, Cam && Cam->TextureTarget == RT);
	}
}

void ALunarScribe::GhostShot(APawn* Me)
{
	if (!Me || !Cam || !Ghost) { return; }
	const FVector Head = Me->GetActorLocation() + FVector(0, 0, 60), Back = (-Me->GetActorForwardVector() * 230.f + FVector(0, 0, 40));
	FHitResult Hit; FCollisionQueryParams Q; Q.AddIgnoredActor(Me); Q.AddIgnoredActor(this);
	const float K = GetWorld()->LineTraceSingleByChannel(Hit, Head, Head + Back, ECC_Visibility, Q) ? FMath::Max(Hit.Time - 0.15f, 0.25f) : 1.f;   // ne do zdi za zády
	const FVector L = Head + Back * K;
	Cam->HiddenActors.Remove(Me);
	Cam->TextureTarget = Ghost; Cam->SetWorldLocationAndRotation(L, (Head - L).Rotation());
	Flash->SetWorldLocation(L); Flash->SetVisibility(true); FlashT = 0.15f; CaptureIn = 3;
	LunarAudio::PlayAt(this, TEXT("SFX_Clunk"), L, 0.25f, 1200.f);   // tiché cvaknutí za zády
	if (ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>()) { Eco->SetLevel(TEXT("ghost_photo"), 2); }
	UE_LOG(LogTemp, Display, TEXT("Lunar: ghostshot"));
}

void ALunarScribe::RevealGhost()
{
	ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	if (!Eco || !Ghost) { return; }
	Eco->SetLevel(TEXT("ghost_photo"), 3);
	Photo = Ghost; PhotoT = 9.f; PhotoCap = TEXT("TY. VČERA V NOCI.");
	Eco->ShowMessage(FText::FromString(TEXT("Na víku krabice ležel polaroid. Ten poslední, co se nevyvolal. Vyvolal se.")), 7.f, TEXT("blip_ghost"));
}

void ALunarScribe::Haunt(int32 Slot)
{
	if (!Body || !Shots.IsValidIndex(Slot) || ShotPose[Slot].Equals(FTransform::Identity)) { return; }   // načtená fotka nemá uložené místo pořízení
	const FTransform& P = ShotPose[Slot];
	FVector At = P.GetLocation() + P.GetRotation().Vector() * 450.f; At.Z = Ground(At) + 35.f;
	Body->SetWorldLocationAndRotation(At, FRotator(0.f, (P.GetLocation() - At).Rotation().Yaw, 0.f)); Body->SetVisibility(true);
	HauntSlot = Slot;   // vyfotí se příští snímek, až je tělo v renderu
}

void ALunarScribe::TickScribe(float Dt, ULunarEconomySubsystem* Eco, APawn* Me)
{
	const ADayNightDirector* DN = ScDirector(GetWorld());
	const bool bNight = DN && DN->IsNight();
	if (bNight && !bWasNight) { NightT = 0.f; SpawnAt = FMath::FRandRange(40.f, 160.f); }
	bWasNight = bNight;
	if (bNight) { NightT += Dt; }
	const int32 Day = DN ? DN->GetDay() : 0;
	if (!bActive && bNight && Day >= 3 && ScribeDay != Day && NightT > 40.f && !ALunarDayOne::IsActive(GetWorld()) && FMath::FRand() < Dt / 20.f && ALunarDread::Ask(GetWorld(), EDread::Major, TEXT("Písař"))) { ScribeDay = Day; Appear(Me->GetActorLocation()); }
	if (!bActive) { return; }
	if (((!DN || !DN->IsDark()) && !bForced) || (Life += Dt) > 300.f) { Vanish(true); return; }
	FVector To = Me->GetActorLocation() - Pos; To.Z = 0.f;
	const float D = To.Size();
	const FVector Dir = To.GetSafeNormal();
	if (Freeze > 0.f) { Freeze -= Dt; if (Freeze <= 0.f) { bRetreat = true; } }
	else if (bRetreat) { Pos -= Dir * 340.f * Dt; if (D > 2200.f) { Vanish(true); return; } }
	else { Pos += Dir * FMath::Min(95.f + 4.f * Day, 150.f) * Dt; }
	Pos.Z = FMath::FInterpTo(Pos.Z, Ground(Pos) + 35.f + 14.f * FMath::Sin(Life * 1.3f), Dt, 3.f);
	Body->SetWorldLocationAndRotation(Pos, FRotator(0.f, Dir.Rotation().Yaw + 4.f * FMath::Sin(Life * 0.7f), 3.f * FMath::Sin(Life * 0.9f)));
	if (FVector::Dist2D(Pos, LastGlyph) > 220.f) // za sebou nechává svítící znaky v prachu
	{
		LastGlyph = Pos;
		UStaticMeshComponent* G = NewObject<UStaticMeshComponent>(this);
		G->SetStaticMesh(ScMesh(*FString::Printf(TEXT("SM_Glyph_%d"), FMath::RandRange(0, 3))));
		G->SetupAttachment(RootComponent); G->RegisterComponent();
		G->SetCollisionEnabled(ECollisionEnabled::NoCollision); G->SetCastShadow(false);
		G->SetWorldLocationAndRotation(FVector(Pos.X, Pos.Y, Ground(Pos) + 1.5f), FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f));
		G->SetWorldScale3D(FVector(1.6f));
		LunarVisual::Tint(G, FLinearColor(0.15f, 0.5f, 1.f), 4.f);
		Glyphs.Add(G); GlyphAge.Add(0.f); GlyphShot.Add(false);
		if (Glyphs.Num() > 40) { Glyphs[0]->DestroyComponent(); Glyphs.RemoveAt(0); GlyphAge.RemoveAt(0); GlyphShot.RemoveAt(0); }
	}
	if (!bRetreat && Freeze <= 0.f && D < 160.f && FMath::Abs(Me->GetActorLocation().Z - Pos.Z) < 300.f) // dotek
	{
		if (AMyProjectCharacter* Ch = Cast<AMyProjectCharacter>(Me)) { Ch->HPPending += 30.f; }
		Eco->SetLevel(TEXT("bell_contacts"), Eco->GetLevel(TEXT("bell_contacts")) + 1);
		LunarAudio::Play2D(this, TEXT("SFX_Cine_Crack"), 1.f, 0.6f);
		Eco->ShowMessage(FText::FromString(TEXT("Něco studeného ti projelo hlavou. Na vteřinu jsi viděl jen znaky. Hodně znaků.")), 6.f, TEXT("blip_ghost"));
		Vanish(true);
	}
}

void ALunarScribe::Snap(bool bFree)
{
	ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!Eco || !PC || !Cam) { return; }
	if (!bFree)
	{
		if (Eco->GetLevel(TEXT("polaroid")) <= 0) { Eco->ShowMessage(FText::FromString(TEXT("Nemáš fotoaparát. Polaroid prodává automat v hale.")), 2.5f); SnapCool = 1.f; return; }
		if (Eco->GetLevel(TEXT("film")) <= 0) { Eco->ShowMessage(FText::FromString(TEXT("Došel film. Automat v hale ho prodává.")), 2.5f); SnapCool = 1.f; return; }
		Eco->SetLevel(TEXT("film"), Eco->GetLevel(TEXT("film")) - 1);
	}
	SnapCool = 1.6f;
	FVector L; FRotator R; PC->GetPlayerViewPoint(L, R);
	if (ShotN == 0) { ShotN = Eco->GetLevel(TEXT("shot_n")); }   // pokračuje v číslování z uložené pozice
	AlbumPending = ShotN;
	const int32 Slot = ShotN++ % 6;
	SavePending = Slot;
	Photo = Shots[Slot]; Cam->TextureTarget = Photo; ShotPose[Slot] = FTransform(R, L); if (Pins.IsValidIndex(Slot)) { Pins[Slot]->SetVisibility(true); Frames[Slot]->SetVisibility(true); }
	Cam->SetWorldLocationAndRotation(L, R);
	if (APawn* P = PC->GetPawn()) { Cam->HiddenActors.AddUnique(P); }   // jinak je v záběru vnitřek vlastní hlavy
	Flash->SetWorldLocation(L + R.Vector() * 60.f); Flash->SetVisibility(true); FlashT = 0.3f; CaptureIn = 10;
	LunarAudio::Play2D(this, TEXT("SFX_Clunk"), 0.55f, 1.9f);
	const FVector F = R.Vector();
	auto InView = [&](const FVector& P, float MaxD) { const FVector V = P - L; const float Dd = V.Size(); return Dd < MaxD && FVector::DotProduct(V / FMath::Max(Dd, 1.f), F) > 0.86f; };
	const ADayNightDirector* DN = ScDirector(GetWorld());
	PhotoCap = FString::Printf(TEXT("den %d"), DN ? DN->GetDay() : 0);
	if (bShrine && (InView(Pos + UpAt(Pos) * 180.f, 4500.f) || (bTestNoEnd && FVector::Dist(L, Pos) < 2500.f)))   // test: na kouli neumí namířit // v kráteru: na fotce není Písař, ale Tomáš, který píše jeho rukama
	{
		Cam->HideComponent(Body);
		const FVector U = UpAt(Pos);
		TomasEcho->SetWorldLocationAndRotation(Pos - U * 30.f, FQuat(FRotationMatrix::MakeFromZX(U, L - Pos).Rotator()) * FQuat(FRotator(-28.f, 0.f, 0.f))); TomasEcho->SetVisibility(true);
		PhotoCap = TEXT("TOMÁŠ K."); PhotoT = 7.f; EndState = 1; EndT = 0.f;
		PC->SetIgnoreMoveInput(true);
		Eco->SetLevel(TEXT("scribe_end"), 2);
		Eco->ShowMessage(FText::FromString(TEXT("Na fotce není Písař. Klečí tam Tomáš a píše do prachu. Dlouhýma bledýma rukama.")), 7.f, TEXT("blip_ghost"));
		UE_LOG(LogTemp, Display, TEXT("Lunar: scribe end photo"));
		return;
	}
	bPhotoScribe = bActive && InView(Pos + FVector(0, 0, 180), 3500.f);
	if (bPhotoScribe)
	{
		Freeze = 5.f; bRetreat = false; PhotoCap = TEXT("CO TO JE");
		Eco->SetLevel(TEXT("scribe_photo"), Eco->GetLevel(TEXT("scribe_photo")) + 1);
		Eco->ShowMessage(FText::FromString(TEXT("Na fotce něco je. Bledé, nad zemí, osm očí... a dívá se do objektivu. Ve skutečnosti tam nic není.")), 6.f, TEXT("blip_ghost"));
	}
	bool bNewGlyph = false;
	for (int32 I = 0; I < Glyphs.Num(); ++I) { if (!GlyphShot[I] && Glyphs[I] && InView(Glyphs[I]->GetComponentLocation(), 1600.f)) { GlyphShot[I] = true; bNewGlyph = true; } }
	if (bNewGlyph && Eco->GetLevel(TEXT("glyphs")) < 8) // každá fotka nových znaků přečte jedno slovo
	{
		const int32 G = Eco->GetLevel(TEXT("glyphs")) + 1;
		Eco->SetLevel(TEXT("glyphs"), G);
		FString S; for (int32 K = 0; K < 8; ++K) { S += K < G ? ScWords[K] : TEXT("____"); S += TEXT(" "); }
		Eco->ShowMessage(FText::FromString(FString::Printf(TEXT("Znaky v prachu (%d/8): %s"), G, *S)), 7.f, TEXT("blip_ghost"));
		if (G == 8 && Eco->GetLevel(TEXT("scribe_end")) == 0)
		{
			Eco->SetLevel(TEXT("scribe_end"), 1);
			Eco->ShowMessage(FText::FromString(TEXT("Věta je celá. Poslední znaky ukazují jedním směrem: ke Kráteru ticha. Jdi tam v noci. Vezmi foťák.")), 9.f, TEXT("blip_ghost"));
		}
		if (!bPhotoScribe) { PhotoCap = ScWords[G - 1]; }
	}
	if (Mimic && Mimic->IsVisible() && InView(Mimic->GetComponentLocation() + FVector(0, 0, 100), 2500.f)) { PhotoCap = KnockWho ? TEXT("MIREK?") : TEXT("PETR?"); }
	PhotoT = 6.f;
	if (!bFree && Eco->GetLevel(TEXT("film")) == 0 && Eco->GetLevel(TEXT("ghost_photo")) == 0) // poslední snímek filmu se nevyvolá
	{
		CaptureIn = 0; UKismetRenderingLibrary::ClearRenderTarget2D(this, Photo, FLinearColor(0.02f, 0.02f, 0.025f));
		PhotoCap = TEXT("nevyvolala se"); Eco->SetLevel(TEXT("ghost_photo"), 1);
	}
	const FVector Vs = Pos + FVector(0, 0, 180) - L;
	UE_LOG(LogTemp, Display, TEXT("Lunar: snap scribe=%d glyphs=%d film=%d active=%d dist=%.0f dot=%.2f nglyph=%d"), bPhotoScribe, Eco->GetLevel(TEXT("glyphs")), Eco->GetLevel(TEXT("film")), bActive, Vs.Size(), FVector::DotProduct(Vs.GetSafeNormal(), F), Glyphs.Num());
}

void ALunarScribe::ProbeBias(float B)
{
	if (!Cam || !Photo) { return; }
	if (const APlayerController* PC = GetWorld()->GetFirstPlayerController()) { if (PC->GetPawn()) { Cam->HiddenActors.AddUnique(PC->GetPawn()); } }
	Cam->PostProcessSettings.AutoExposureBias = B; Cam->CaptureScene();
	TArray<FColor> Px; Photo->GameThread_GetRenderTargetResource()->ReadPixels(Px);
	double Sum = 0.0; for (const FColor& C : Px) { Sum += (C.R + C.G + C.B) / 3.0; }
	UE_LOG(LogTemp, Display, TEXT("Lunar: photobias %.0f avg=%.1f"), B, Px.Num() ? Sum / Px.Num() : -1.0);
}

void ALunarScribe::StartShrine()
{
	if (bActive) { Vanish(true); }
	bShrine = true; bForced = true;
	Pos = OnGround(ALunarAmbience::CraterCenter(GetWorld()), 35.f);
	const FVector U = UpAt(Pos), T1 = FVector::CrossProduct(U, FVector::ForwardVector).GetSafeNormal(), T2 = FVector::CrossProduct(U, T1);
	Body->SetWorldLocation(Pos); Body->SetVisibility(true); LunarAudio::SetOn(Hum, true);
	for (int32 K = 0; K < 14; ++K) // kruh znaků kolem něj
	{
		const float A = K * 2.f * PI / 14.f;
		const FVector Dir = T1 * FMath::Cos(A) + T2 * FMath::Sin(A);
		const FVector P = OnGround(Pos + Dir * (260.f + 60.f * (K % 2)), 1.5f);
		UStaticMeshComponent* G = NewObject<UStaticMeshComponent>(this);
		G->SetStaticMesh(ScMesh(*FString::Printf(TEXT("SM_Glyph_%d"), K % 4))); G->SetupAttachment(RootComponent); G->RegisterComponent();
		G->SetCollisionEnabled(ECollisionEnabled::NoCollision); G->SetCastShadow(false);
		G->SetWorldLocationAndRotation(P, FRotationMatrix::MakeFromZX(U, Dir).Rotator()); G->SetWorldScale3D(FVector(1.8f));
		LunarVisual::Tint(G, FLinearColor(0.15f, 0.5f, 1.f), 5.f);
		Glyphs.Add(G); GlyphAge.Add(-100000.f); GlyphShot.Add(true);   // v kráteru nevyhasnou
	}
	UE_LOG(LogTemp, Display, TEXT("Lunar: shrine at %s"), *Pos.ToCompactString());
}

float ALunarScribe::HudGlitch(const APawn* Me) const
{
	float G = 0.f;
	if (bActive && Me) { G = FMath::Max(G, 1.f - FVector::Dist(Me->GetActorLocation(), Pos) / 1800.f); }
	if (KnockT >= 0.f) { G = FMath::Max(G, 0.3f); }
	if (bShrine && Me) { G = FMath::Max(G, 0.6f * (1.f - FVector::Dist(Me->GetActorLocation(), Pos) / 4000.f)); }
	return FMath::Clamp(G, 0.f, 1.f);
}

bool ALunarScribe::Draw(ALunarHUD* H)
{
	UCanvas* C = H ? H->GetCv() : nullptr;
	if (C && EndState == 2) // konec PÍSAŘ: tma, pak spis
	{
		const float SX = C->SizeX, SY = C->SizeY;
		H->DrawRect(FLinearColor(0.f, 0.f, 0.f, FMath::Clamp(EndT / 2.f, 0.f, 1.f)), 0, 0, SX, SY);
		if (EndT > 2.5f)
		{
			const ADayNightDirector* DN = ScDirector(GetWorld());
			const ALunarBellwether::FDossier D{ TEXT("ZÁZNAM Č. 05  /  KRÁTER TICHA"), TEXT("STAV: PÍŠE"), TEXT("PÍSAŘ"), TEXT("Tomáš nebyl první. Ty nebudeš poslední."),
				TEXT("Zvon zvoní pro každého zametače."), TEXT("Dalšímu nováčkovi necháš vzkaz v prachu."), FString::Printf(TEXT("DEN %d    ZNAKŮ: 8 / 8"), DN ? DN->GetDay() : 0) };
			if (ALunarBellwether::DrawDossier(H, SX, SY, EndT - 2.5f, D) && !bTestNoEnd)
			{
				EndState = 3;
				UGameplayStatics::OpenLevel(GetWorld(), FName(*UGameplayStatics::GetCurrentLevelName(GetWorld(), true)));
			}
		}
		return true;
	}
	if (!C || PhotoT <= 0.f || !Photo || !GEngine) { return false; }
	const float S = C->SizeY / 720.f, A = FMath::Clamp(PhotoT, 0.f, 1.f), Dev = FMath::Clamp((6.f - PhotoT) / 1.8f, 0.f, 1.f);   // fotka se „vyvolává“
	const float W = 236.f * S, X = 40.f * S, Y = 170.f * S;
	H->DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.4f * A), X + 6 * S, Y + 6 * S, W, W + 54.f * S);
	H->DrawRect(FLinearColor(0.93f, 0.91f, 0.86f, A), X, Y, W, W + 54.f * S);
	const float G = FMath::Lerp(0.08f, 1.f, Dev);
	H->DrawTexture(Photo, X + 12.f * S, Y + 12.f * S, W - 24.f * S, W - 24.f * S, 0.f, 0.f, 1.f, 1.f, FLinearColor(G, G * 0.97f, G * 0.9f, A));
	H->DrawText(PhotoCap, FLinearColor(0.1f, 0.1f, 0.15f, A), X + 16.f * S, Y + W - 2.f * S, ALunarHUD::TermFont(), 0.7f * S);
	return false;
}

void ALunarScribe::StartKnock()
{
	ALunarStation* St = ScHouse(GetWorld());
	if (!St || !St->OuterDoor || !Mimic) { return; }
	KnockT = 0.f; KnockHit = 0.f; KnockWho = FMath::RandBool() ? 1 : 0;
	const FVector Out = St->GetActorTransform().TransformVectorNoScale(FVector(0, 1, 0));
	const FVector Door = St->OuterDoor->GetComponentLocation();
	Mimic->SetStaticMesh(ScMesh(KnockWho ? TEXT("SM_Crew_Mirek") : TEXT("SM_Crew_Petr")));
	Mimic->SetWorldLocationAndRotation(Door + Out * 170.f - FVector(0, 0, 150), FRotator(0.f, (-Out).Rotation().Yaw, 0.f));
	Mimic->SetVisibility(true);
	if (ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>()) { Eco->ShowMessage(FText::FromString(TEXT("Někdo klepe na venkovní dveře přechodové komory.")), 4.f, TEXT("blip_ghost")); }
	UE_LOG(LogTemp, Display, TEXT("Lunar: knock start who=%d"), KnockWho);
}

void ALunarScribe::TickKnock(float Dt, ULunarEconomySubsystem* Eco, APawn* Me)
{
	ALunarStation* St = ScHouse(GetWorld());
	ADayNightDirector* DN = ScDirector(GetWorld());
	ALunarPlanet* Pl = TActorIterator<ALunarPlanet>(GetWorld()) ? *TActorIterator<ALunarPlanet>(GetWorld()) : nullptr;
	if (!St || !DN || !Pl || St->bPrologue) { return; }
	const int32 Day = DN->GetDay();
	if (KnockT < 0.f) // od 3. noci jednou za noc, když jsi v základně a komora je zavřená
	{
		if (DN->IsNight() && Day >= 3 && KnockDay != Day && NightT > 70.f && St->bOuterShut && Pl->IsInBase(Me->GetActorLocation()) && FMath::FRand() < Dt / 25.f && ALunarDread::Ask(GetWorld(), EDread::Major, TEXT("klepání na komoru"))) { KnockDay = Day; StartKnock(); }
		return;
	}
	const float Was = KnockT; KnockT += Dt;
	const FVector Door = St->OuterDoor->GetComponentLocation();
	if (KnockT < 40.f && (KnockHit -= Dt) <= 0.f) // tři údery, pauza; ke konci rychleji
	{
		static int32 Beat = 0;
		LunarAudio::PlayAt(this, TEXT("SFX_Clunk"), Door, KnockT > 24.f ? 1.f : 0.75f, 3500.f);
		KnockHit = (++Beat % 3 == 0) ? (KnockT > 24.f ? 1.6f : 3.4f) : 0.3f;
	}
	if (Was < 7.f && KnockT >= 7.f)
	{
		LunarAudio::PlayAt(this, KnockWho ? TEXT("VO_Knock_Mirek") : TEXT("VO_Knock_Petr"), Door, 1.f, 3500.f);
		Eco->ShowMessage(FText::FromString(KnockWho ? TEXT("MIREK (za dveřmi, tlumeně): Hej! Pusť mě dovnitř... to jsem já, Mirek. Dochází mi kyslík. Prosím... otevři komoru.")
			: TEXT("PETR (za dveřmi, šeptem): Tome? Tome, otevři. Venku je něco... Prosím. Už nemám vzduch.")), 7.f);
	}
	if (Was < 24.f && KnockT >= 24.f) { Eco->ShowMessage(FText::FromString(TEXT("Klepání zesiluje. Kamera nad vchodem ukazuje, kdo tam stojí.")), 4.f, TEXT("blip_ghost")); }
	if (St->OuterOpen > 0.3f) // otevřel jsi: nebyl to on
	{
		const FVector Out = St->GetActorTransform().TransformVectorNoScale(FVector(0, 1, 0)), Side = FVector::CrossProduct(Out, FVector::UpVector);
		for (int32 K = 0; K < 3; ++K)
		{
			const FVector P = Door + Out * (260.f + K * 90.f) + Side * (K - 1) * 110.f - FVector(0, 0, 100);
			if (AEnemyUnit* E = GetWorld()->SpawnActor<AEnemyUnit>(P, FRotator::ZeroRotator))
			{
				E->Init(DN, Pl->PoleTop(), LunarWaves::EnemyHealth(Day), LunarWaves::EnemySpeed(Day), 4.0 + Day);
				E->InitSpider(Pl);
			}
		}
		LunarAudio::Play2D(this, TEXT("SFX_Cine_Crack"), 1.f, 0.8f);
		Eco->ShowMessage(FText::FromString(KnockWho ? TEXT("To nebyl Mirek.") : TEXT("To nebyl Petr.")), 5.f, TEXT("blip_ghost"));
		Eco->SetLevel(TEXT("knock_opened"), Eco->GetLevel(TEXT("knock_opened")) + 1);
		KnockT = -1.f; Mimic->SetVisibility(false);
		UE_LOG(LogTemp, Display, TEXT("Lunar: knock opened -> spiders"));
		return;
	}
	if (KnockT > 42.f)
	{
		Eco->ShowMessage(FText::FromString(TEXT("Klepání ustalo. Na kameře u vchodu už nikdo nestojí.")), 5.f);
		KnockT = -1.f; Mimic->SetVisibility(false);
	}
}

void ALunarScribe::TickHallu(float Dt, ULunarEconomySubsystem* Eco, AMyProjectCharacter* Me)
{
	if (HalluLife > 0.f && (HalluLife -= Dt) <= 0.f) { Hallu->SetVisibility(false); }
	const bool bLow = Me->O2 < 20.f && Me->O2 > 0.f && Eco->bPlanetTools;
	Me->O2Lie = bLow ? 30.f + 9.f * FMath::Sin(GetWorld()->GetTimeSeconds() * 0.6f) : 0.f;   // HUD lže, kyslíku je víc
	if (!bLow) { HalluT = FMath::Max(HalluT, 5.f); return; }
	if ((HalluT -= Dt) > 0.f) { return; }
	HalluT = FMath::FRandRange(7.f, 14.f);
	const int32 R = FMath::RandRange(0, 2);
	if (R == 0)
	{
		static const TCHAR* Fake[5] = { TEXT("TOMÁŠ (vysílačka): Kyslík máš v pořádku. Dodělej zónu a vrať se."), TEXT("Tlak v komoře v normě. Venkovní dveře odjištěny."),
			TEXT("LENKA: Tome? Kde jsi? Kafe stydne."), TEXT("Láhev O2 doplněna."), TEXT("MIREK: Jsem hned za tebou.") };
		Eco->ShowMessage(FText::FromString(Fake[FMath::RandRange(0, 4)]), 4.f);
	}
	else if (R == 1) // mihne se člen posádky asi 9 m před tebou
	{
		static const TCHAR* Who[4] = { TEXT("SM_Crew_Petr"), TEXT("SM_Crew_Mirek"), TEXT("SM_Crew_Lenka"), TEXT("SM_Crew_Tomas") };
		FVector P = Me->GetActorLocation() + Me->GetActorForwardVector() * 900.f; P.Z = Ground(P);
		Hallu->SetStaticMesh(ScMesh(Who[FMath::RandRange(0, 3)]));
		Hallu->SetWorldLocationAndRotation(P, FRotator(0.f, (Me->GetActorLocation() - P).Rotation().Yaw, 0.f));
		Hallu->SetVisibility(true); HalluLife = 0.7f;
	}
	else { LunarAudio::Play2D(this, TEXT("SFX_BellNear"), 0.35f, 0.7f); }
}

// lunar.scribetest [shot]: koupí foťák, Písař 9 m před hráčem, fotka (zamrzne), znaky; pak klepání a otevření komory; halucinace.
static FAutoConsoleCommandWithWorldAndArgs GScribeTest(TEXT("lunar.scribetest"), TEXT("Scribe, polaroid, knock, hallucination"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* W)
	{
		static FTimerHandle H1; static int32 N = 0; static bool bShot = false, bProbe = false; N = 0; bShot = Args.Contains(TEXT("shot")); bProbe = Args.Contains(TEXT("probe"));
		W->GetTimerManager().SetTimer(H1, FTimerDelegate::CreateLambda([W]()
		{
			++N;
			ALunarScribe* Sc = ALunarScribe::Get(W); ALunarStation* St = ScHouse(W);
			ULunarEconomySubsystem* E = W->GetSubsystem<ULunarEconomySubsystem>();
			APlayerController* PC = W->GetFirstPlayerController(); AMyProjectCharacter* Me = PC ? Cast<AMyProjectCharacter>(PC->GetPawn()) : nullptr;
			if (!Sc || !St || !E || !Me) { if (!GIsEditor) { FPlatformMisc::RequestExit(false); } return; }
			auto Shot = [&](const TCHAR* Nm) { if (bShot) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Screenshots/scr_%02d_%s.png"), N, Nm), true, false); } };
			const FVector Hall = St->GetActorTransform().TransformPosition(FVector(150, LunarBase::HallY - 300, 120));
			if (N == 1) { E->SetLevel(TEXT("ghost_photo"), 0); E->SetLevel(TEXT("polaroid"), 1); E->SetLevel(TEXT("film"), 5); Me->SetActorLocation(Hall); PC->SetControlRotation(FRotator(-5.f, St->GetActorRotation().Yaw, 0.f)); }
			if (N == 2) { Sc->Appear(Me->GetActorLocation() + FRotator(0.f, PC->GetControlRotation().Yaw, 0.f).Vector() * 900.f, 0.f); Sc->bForced = true; UE_LOG(LogTemp, Display, TEXT("Lunar: scribetest active=%d"), Sc->bActive); }
			if (N == 3) { Shot(TEXT("noeye")); Sc->Snap(); }
			if (N == 5 && bProbe) { for (const float B : { -2.f, 0.f, 2.f, 4.f }) { Sc->ProbeBias(B); } }   // jas fotky při různé expozici (přepíše fotku)
			if (N == 6) { Shot(TEXT("photo")); UE_LOG(LogTemp, Display, TEXT("Lunar: scribetest photo scribe=%d freeze=%.1f"), Sc->bPhotoScribe, Sc->Freeze); }
			if (N == 7) { Sc->Snap(); }
			if (N == 9) { Shot(TEXT("glyphs")); }
			if (N == 10) { Sc->StartKnock(); }
			if (N == 13) { UE_LOG(LogTemp, Display, TEXT("Lunar: scribetest knock t=%.1f"), Sc->KnockT); St->bDoorShut = true; St->bOuterShut = false; St->AirP = 0.f; }
			if (N == 16) { UE_LOG(LogTemp, Display, TEXT("Lunar: scribetest after open knock=%.1f opened=%d"), Sc->KnockT, E->GetLevel(TEXT("knock_opened"))); }
			if (N == 17) { Me->O2 = 12.f; St->bDoorShut = false; St->bOuterShut = false; }
			if (N == 19) { Shot(TEXT("hallu")); UE_LOG(LogTemp, Display, TEXT("Lunar: scribetest o2=%.0f lie=%.0f"), Me->O2, Me->O2Lie); }
			if (N == 20) { Me->O2 = 100.f; E->SetLevel(TEXT("film"), 1); Sc->Snap(); UE_LOG(LogTemp, Display, TEXT("Lunar: scribetest last ghost=%d"), E->GetLevel(TEXT("ghost_photo"))); }
			if (N == 21) { Sc->GhostShot(Me); }
			if (N == 22) { Sc->RevealGhost(); }
			if (N == 23) { Sc->LogGhost(); Shot(TEXT("ghost")); Sc->Haunt(0); }
			if (N == 24)
			{
				const FVector B = Sc->BoardAt(), Fwd = St->GetActorTransform().TransformVectorNoScale(FVector(-1, 0, 0));
				const bool bTp = Me->SetActorLocation(B - Fwd * 260.f - FVector(0, 0, 60), false, nullptr, ETeleportType::TeleportPhysics);
				PC->SetControlRotation(Fwd.Rotation()); Me->SetActorRotation(FRotator(0.f, Fwd.Rotation().Yaw, 0.f));
				UE_LOG(LogTemp, Display, TEXT("Lunar: scribetest board=%s me=%s tp=%d"), *B.ToCompactString(), *Me->GetActorLocation().ToCompactString(), bTp);
			}
			if (N == 25) { PC->SetControlRotation(FRotator(0.f, St->GetActorTransform().TransformVectorNoScale(FVector(-1, 0, 0)).Rotation().Yaw, 0.f)); }
			if (N == 26) { Sc->ShowSlot(0); Shot(TEXT("board")); UE_LOG(LogTemp, Display, TEXT("Lunar: scribetest board yaw=%.0f"), PC->GetControlRotation().Yaw); }
			if (N == 27) { if (!GIsEditor) { FPlatformMisc::RequestExit(false); } }
		}), 1.5f, true, 4.f);
	}));

static FAutoConsoleCommandWithWorldAndArgs GScribeCmd(TEXT("lunar.scribe"), TEXT("lunar.scribe - Písař hned (25 m), lunar.scribe knock - klepání"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
	{
		ALunarScribe* Sc = ALunarScribe::Get(W); APlayerController* PC = W->GetFirstPlayerController();
		if (!Sc || !PC || !PC->GetPawn()) { return; }
		if (A.Contains(TEXT("knock"))) { Sc->StartKnock(); } else { Sc->Appear(PC->GetPawn()->GetActorLocation()); Sc->bForced = true; }
	}));

// lunar.scribeend [shot]: celá věta, noc v Kráteru ticha, fotka (Tomáš), spis PÍSAŘ (bez přepnutí úrovně).
static FAutoConsoleCommandWithWorldAndArgs GScribeEnd(TEXT("lunar.scribeend"), TEXT("Scribe ending test"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* W)
	{
		static FTimerHandle H1; static int32 N = 0; static bool bShot = false; N = 0; bShot = Args.Contains(TEXT("shot"));
		W->GetTimerManager().SetTimer(H1, FTimerDelegate::CreateLambda([W]()
		{
			++N;
			ALunarScribe* Sc = ALunarScribe::Get(W); ULunarEconomySubsystem* E = W->GetSubsystem<ULunarEconomySubsystem>();
			APlayerController* PC = W->GetFirstPlayerController(); APawn* Me = PC ? PC->GetPawn() : nullptr;
			if (!Sc || !E || !Me) { if (!GIsEditor) { FPlatformMisc::RequestExit(false); } return; }
			auto Shot = [&](const TCHAR* Nm) { if (bShot) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Screenshots/end_%02d_%s.png"), N, Nm), true, false); } };
			const FVector C = ALunarAmbience::CraterCenter(W);
			if (N == 1) { Sc->bTestNoEnd = true; E->SetLevel(TEXT("glyphs"), 8); E->SetLevel(TEXT("scribe_end"), 1); E->SetLevel(TEXT("polaroid"), 1); E->SetLevel(TEXT("film"), 3); }
			if (N == 2) { Sc->StartShrine(); const FVector U = Sc->UpAt(C), T1 = FVector::CrossProduct(U, FVector::ForwardVector).GetSafeNormal(); const FVector P = Sc->OnGround(C + T1 * 1000.f, 120.f);
				Me->SetActorLocation(P, false, nullptr, ETeleportType::TeleportPhysics); }
			if (N == 4) { Shot(TEXT("crater")); Sc->Snap(); }
			if (N == 7) { Shot(TEXT("photo")); UE_LOG(LogTemp, Display, TEXT("Lunar: scribeend state=%d level=%d"), Sc->EndState, E->GetLevel(TEXT("scribe_end"))); }
			if (N == 12) { Shot(TEXT("dossier")); UE_LOG(LogTemp, Display, TEXT("Lunar: scribeend state=%d"), Sc->EndState); }
			if (N == 13) { if (!GIsEditor) { FPlatformMisc::RequestExit(false); } }
		}), 1.5f, true, 4.f);
	}));

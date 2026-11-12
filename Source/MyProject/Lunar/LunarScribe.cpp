#include "Lunar/LunarScribe.h"
#include "Lunar/LunarStation.h"
#include "Lunar/LunarPlanet.h"
#include "Lunar/LunarHUD.h"
#include "Lunar/LunarAudio.h"
#include "Lunar/LunarVisual.h"
#include "Lunar/LunarTypes.h"
#include "Lunar/LunarDayOne.h"
#include "Lunar/DayNightDirector.h"
#include "Lunar/EnemyUnit.h"
#include "Lunar/LunarEconomySubsystem.h"
#include "MyProjectCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/PointLightComponent.h"
#include "Components/AudioComponent.h"
#include "Engine/TextureRenderTarget2D.h"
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

static float GScribeBias = 1.5f;   // změřeno lunar.scribetest v hale: 0 -> jas 44, 2 -> 116 (z 255)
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
		Photo = NewObject<UTextureRenderTarget2D>(this); Photo->InitAutoFormat(256, 256); Photo->UpdateResourceImmediate(true);
		Cam = NewObject<USceneCaptureComponent2D>(this); Cam->SetupAttachment(RootComponent);
		Cam->FOVAngle = 65.f; Cam->TextureTarget = Photo; Cam->bCaptureEveryFrame = false; Cam->bCaptureOnMovement = false;
		Cam->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR; Cam->bAlwaysPersistRenderingState = true;
		Cam->PostProcessSettings.bOverride_AutoExposureMethod = true; Cam->PostProcessSettings.AutoExposureMethod = EAutoExposureMethod::AEM_Manual;   // pevná expozice, jeden snímek nemá z čeho se přizpůsobit
		Cam->PostProcessSettings.bOverride_AutoExposureApplyPhysicalCameraExposure = true; Cam->PostProcessSettings.AutoExposureApplyPhysicalCameraExposure = false;
		Cam->PostProcessSettings.bOverride_AutoExposureBias = true; Cam->PostProcessSettings.AutoExposureBias = GScribeBias;
		Cam->RegisterComponent();
		Flash = NewObject<UPointLightComponent>(this); Flash->SetupAttachment(RootComponent);
		Flash->SetIntensityUnits(ELightUnits::Candelas); Flash->SetIntensity(400.f); Flash->SetAttenuationRadius(2500.f); Flash->SetCastShadows(false); Flash->SetVisibility(false);
		Flash->RegisterComponent();
		Hum = LunarAudio::MakeLoop(Body, TEXT("SFX_Amb_Whisper"), 0.9f, 1600.f);
	}
	if (CaptureIn > 0) { --CaptureIn; Cam->PostProcessSettings.AutoExposureBias = GScribeBias; Cam->CaptureScene(); }   // několik snímků za sebou: expozice záznamu se ustálí, blesk svítí
	if (FlashT > 0.f && (FlashT -= Dt) <= 0.f) { Flash->SetVisibility(false); }
	PhotoT -= Dt; SnapCool -= Dt;
	for (int32 I = Glyphs.Num() - 1; I >= 0; --I) // znaky v prachu vyhasnou po 2,5 min
	{
		if ((GlyphAge[I] += Dt) > 150.f) { if (Glyphs[I]) { Glyphs[I]->DestroyComponent(); } Glyphs.RemoveAt(I); GlyphAge.RemoveAt(I); GlyphShot.RemoveAt(I); }
	}
	if (!Eco || !Me || Eco->IsMenuOpen()) { return; }
	if (PC->WasInputKeyJustPressed(EKeys::C) && SnapCool <= 0.f) { Snap(); }
	TickScribe(Dt, Eco, Me);
	TickKnock(Dt, Eco, Me);
	TickHallu(Dt, Eco, Me);
}

void ALunarScribe::TickScribe(float Dt, ULunarEconomySubsystem* Eco, APawn* Me)
{
	const ADayNightDirector* DN = ScDirector(GetWorld());
	const bool bNight = DN && DN->IsNight();
	if (bNight && !bWasNight) { NightT = 0.f; SpawnAt = FMath::FRandRange(40.f, 160.f); }
	bWasNight = bNight;
	if (bNight) { NightT += Dt; }
	const int32 Day = DN ? DN->GetDay() : 0;
	if (!bActive && bNight && Day >= 3 && ScribeDay != Day && NightT > SpawnAt && !ALunarDayOne::IsActive(GetWorld())) { ScribeDay = Day; Appear(Me->GetActorLocation()); }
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
		if (Eco->GetLevel(TEXT("polaroid")) <= 0) { return; }   // bez foťáku C nic nedělá
		if (Eco->GetLevel(TEXT("film")) <= 0) { Eco->ShowMessage(FText::FromString(TEXT("Došel film. Automat v hale ho prodává.")), 2.5f); SnapCool = 1.f; return; }
		Eco->SetLevel(TEXT("film"), Eco->GetLevel(TEXT("film")) - 1);
	}
	SnapCool = 1.6f;
	FVector L; FRotator R; PC->GetPlayerViewPoint(L, R);
	Cam->SetWorldLocationAndRotation(L, R);
	if (APawn* P = PC->GetPawn()) { Cam->HiddenActors.AddUnique(P); }   // jinak je v záběru vnitřek vlastní hlavy
	Flash->SetWorldLocation(L + R.Vector() * 60.f); Flash->SetVisibility(true); FlashT = 0.3f; CaptureIn = 10;
	LunarAudio::Play2D(this, TEXT("SFX_Clunk"), 0.55f, 1.9f);
	const FVector F = R.Vector();
	auto InView = [&](const FVector& P, float MaxD) { const FVector V = P - L; const float Dd = V.Size(); return Dd < MaxD && FVector::DotProduct(V / FMath::Max(Dd, 1.f), F) > 0.86f; };
	const ADayNightDirector* DN = ScDirector(GetWorld());
	PhotoCap = FString::Printf(TEXT("den %d"), DN ? DN->GetDay() : 0);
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
		if (!bPhotoScribe) { PhotoCap = ScWords[G - 1]; }
	}
	if (Mimic && Mimic->IsVisible() && InView(Mimic->GetComponentLocation() + FVector(0, 0, 100), 2500.f)) { PhotoCap = KnockWho ? TEXT("MIREK?") : TEXT("PETR?"); }
	PhotoT = 6.f;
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

void ALunarScribe::Draw(ALunarHUD* H)
{
	UCanvas* C = H ? H->GetCv() : nullptr;
	if (!C || PhotoT <= 0.f || !Photo || !GEngine) { return; }
	const float S = C->SizeY / 720.f, A = FMath::Clamp(PhotoT, 0.f, 1.f), Dev = FMath::Clamp((6.f - PhotoT) / 1.8f, 0.f, 1.f);   // fotka se „vyvolává“
	const float W = 236.f * S, X = 40.f * S, Y = 170.f * S;
	H->DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.4f * A), X + 6 * S, Y + 6 * S, W, W + 54.f * S);
	H->DrawRect(FLinearColor(0.93f, 0.91f, 0.86f, A), X, Y, W, W + 54.f * S);
	const float G = FMath::Lerp(0.08f, 1.f, Dev);
	H->DrawTexture(Photo, X + 12.f * S, Y + 12.f * S, W - 24.f * S, W - 24.f * S, 0.f, 0.f, 1.f, 1.f, FLinearColor(G, G * 0.97f, G * 0.9f, A));
	H->DrawText(PhotoCap, FLinearColor(0.1f, 0.1f, 0.15f, A), X + 16.f * S, Y + W - 2.f * S, GEngine->GetLargeFont(), 0.7f * S);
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
		if (DN->IsNight() && Day >= 3 && KnockDay != Day && NightT > 70.f && St->bOuterShut && Pl->IsInBase(Me->GetActorLocation()) && FMath::FRand() < Dt / 90.f) { KnockDay = Day; StartKnock(); }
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
		static FTimerHandle H1; static int32 N = 0; static bool bShot = false; N = 0; bShot = Args.Contains(TEXT("shot"));
		W->GetTimerManager().SetTimer(H1, FTimerDelegate::CreateLambda([W]()
		{
			++N;
			ALunarScribe* Sc = ALunarScribe::Get(W); ALunarStation* St = ScHouse(W);
			ULunarEconomySubsystem* E = W->GetSubsystem<ULunarEconomySubsystem>();
			APlayerController* PC = W->GetFirstPlayerController(); AMyProjectCharacter* Me = PC ? Cast<AMyProjectCharacter>(PC->GetPawn()) : nullptr;
			if (!Sc || !St || !E || !Me) { if (!GIsEditor) { FPlatformMisc::RequestExit(false); } return; }
			auto Shot = [&](const TCHAR* Nm) { if (bShot) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Screenshots/scr_%02d_%s.png"), N, Nm), true, false); } };
			const FVector Hall = St->GetActorTransform().TransformPosition(FVector(0, LunarBase::HallY - 300, 120));
			if (N == 1) { E->SetLevel(TEXT("polaroid"), 1); E->SetLevel(TEXT("film"), 5); Me->SetActorLocation(Hall); PC->SetControlRotation(FRotator(-5.f, St->GetActorRotation().Yaw, 0.f)); }
			if (N == 2) { Sc->Appear(Me->GetActorLocation() + FRotator(0.f, PC->GetControlRotation().Yaw, 0.f).Vector() * 900.f, 0.f); Sc->bForced = true; UE_LOG(LogTemp, Display, TEXT("Lunar: scribetest active=%d"), Sc->bActive); }
			if (N == 3) { Shot(TEXT("noeye")); Sc->Snap(); }
			if (N == 5) // změř jas fotky při různé expozici (průměr 0-255 do logu)
			{
				for (const float B : { -4.f, -2.f, 0.f, 2.f, 4.f, 6.f, 8.f, 10.f })
				{
					GScribeBias = B; Sc->ProbeBias(B);
				}
				GScribeBias = 1.5f;
			}
			if (N == 6) { Shot(TEXT("photo")); UE_LOG(LogTemp, Display, TEXT("Lunar: scribetest photo scribe=%d freeze=%.1f"), Sc->bPhotoScribe, Sc->Freeze); }
			if (N == 7) { Sc->Snap(); }
			if (N == 9) { Shot(TEXT("glyphs")); }
			if (N == 10) { Sc->StartKnock(); }
			if (N == 13) { UE_LOG(LogTemp, Display, TEXT("Lunar: scribetest knock t=%.1f"), Sc->KnockT); St->bDoorShut = true; St->bOuterShut = false; St->AirP = 0.f; }
			if (N == 16) { UE_LOG(LogTemp, Display, TEXT("Lunar: scribetest after open knock=%.1f opened=%d"), Sc->KnockT, E->GetLevel(TEXT("knock_opened"))); }
			if (N == 17) { Me->O2 = 12.f; St->bDoorShut = false; St->bOuterShut = false; }
			if (N == 19) { Shot(TEXT("hallu")); UE_LOG(LogTemp, Display, TEXT("Lunar: scribetest o2=%.0f lie=%.0f"), Me->O2, Me->O2Lie); }
			if (N == 21) { if (!GIsEditor) { FPlatformMisc::RequestExit(false); } }
		}), 1.5f, true, 4.f);
	}));

static FAutoConsoleCommandWithWorldAndArgs GScribeCmd(TEXT("lunar.scribe"), TEXT("lunar.scribe - Písař hned (25 m), lunar.scribe knock - klepání"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
	{
		ALunarScribe* Sc = ALunarScribe::Get(W); APlayerController* PC = W->GetFirstPlayerController();
		if (!Sc || !PC || !PC->GetPawn()) { return; }
		if (A.Contains(TEXT("knock"))) { Sc->StartKnock(); } else { Sc->Appear(PC->GetPawn()->GetActorLocation()); Sc->bForced = true; }
	}));

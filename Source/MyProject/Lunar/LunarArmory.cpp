#include "Lunar/LunarArmory.h"
#include "Lunar/LunarBalance.h"
#include "Lunar/LunarPlanet.h"
#include "Lunar/LunarHUD.h"
#include "Lunar/LunarAudio.h"
#include "Lunar/LunarEconomySubsystem.h"
#include "Lunar/LunarStation.h"
#include "Lunar/LunarSkyFx.h"
#include "Lunar/LunarRobots.h"
#include "Lunar/LunarBasement.h"
#include "Lunar/LunarMycelium.h"
#include "Lunar/LunarHideSpot.h"
#include "Lunar/LunarDiary.h"
#include "Lunar/LunarRadio.h"
#include "Lunar/LunarVending.h"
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
		{ TEXT("Páčidlo"), TEXT("SM_Wpn_Crowbar"), TEXT("wpn_crowbar"), LunarBalance::Crowbar, 0.55f, false, 0.0, FVector(26.f, 22.f, -26.f), FRotator(38.f, -14.f, 0.f), FVector(52.f, 0.f, 0.f), 1.f },
		{ TEXT("Signálka"), TEXT("SM_Wpn_Pistol"), TEXT("wpn_pistol"), LunarBalance::Pistol, 0.32f, false, 0.0, FVector(36.f, 17.f, -13.f), FRotator(2.f, -2.f, 0.f), FVector(20.f, 0.f, 4.2f), 0.75f },
		{ TEXT("Nýtovačka NV-2"), TEXT("SM_Wpn_Rifle"), TEXT("wpn_rifle"), LunarBalance::Rifle, 0.09f, true, 15000.0, FVector(34.f, 15.f, -15.f), FRotator(1.f, -2.f, 0.f), FVector(44.f, 0.f, 6.f), 1.35f },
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
	// deska stolu: paprsek po trojúhelnících modelu (stůl nemá jednoduchou kolizi), záložně horní hrana jeho obalu
	UStaticMeshComponent* Table = nullptr;
	for (ALunarStation* St : TActorRange<ALunarStation>(GetWorld()))
	{
		TInlineComponentArray<UStaticMeshComponent*> Ms(St);
		for (UStaticMeshComponent* M : Ms) { if (M->GetStaticMesh() && M->GetStaticMesh()->GetName() == TEXT("SM_HoloTable")) { Table = M; } }
	}
	FHitResult H;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ArmoryTable), true);
	double Top = XY.Z + 95.0;
	const TCHAR* Via = TEXT("guess");
	if (Table && Table->LineTraceComponent(H, XY + FVector(0, 0, 220.0), XY, Q)) { Top = H.ImpactPoint.Z; Via = TEXT("trace"); }
	else if (Table) { Top = Table->Bounds.Origin.Z + Table->Bounds.BoxExtent.Z; Via = TEXT("bounds"); }
	UE_LOG(LogTemp, Display, TEXT("Lunar: armory table top=%.1f cm above floor via %s"), Top - XY.Z, Via);
	Pistol->SetWorldLocationAndRotation(FVector(XY.X, XY.Y, Top), FRotator(0.f, 115.f, 90.f)); // leží na boku
	Pistol->UpdateBounds();
	Pistol->AddWorldOffset(FVector(0.0, 0.0, Top - (Pistol->Bounds.Origin.Z - Pistol->Bounds.BoxExtent.Z) + 0.3)); // spodek modelu přesně na desce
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
	if (ALunarSkyFx* Fx = TActorIterator<ALunarSkyFx>(GetWorld()) ? *TActorIterator<ALunarSkyFx>(GetWorld()) : nullptr; Fx && Fx->PickShroom(PlayerPos)) { return true; } // houba z meteoritu
	if (ALunarMycelium* My = ALunarMycelium::Get(GetWorld()); My && My->TryTaste(PlayerPos)) { return true; }
	if (ALunarBasement* Bs = ALunarBasement::Get(GetWorld()); Bs && Bs->UseLore(PlayerPos)) { return true; }
	if (ALunarDiary* Dy = ALunarDiary::Get(GetWorld()); Dy && Dy->UseNote(PlayerPos)) { return true; }
	if (ALunarRadio* Rd = ALunarRadio::Get(GetWorld()); Rd && Rd->Use(PlayerPos)) { return true; }
	if (ALunarVending* Vd = ALunarVending::Get(GetWorld()); Vd && Vd->Use(PlayerPos)) { return true; } // automat // vitrína v noci: ochutnat houbu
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
	// výzvy [E]: nad věcí, se kterou jde něco udělat, se vznáší klávesa E v rámečku (jen nejbližší, jen když jsi dost blízko)
	UCanvas* C = H ? H->GetCv() : nullptr;
	const APawn* Me = H ? H->GetOwningPawn() : nullptr;
	const ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	const ALunarPlanet* Pl = Planet.Get();
	if (!C || !Me || !GEngine || !Eco || !Pl || Eco->StationMenu != 0 || Eco->bDriving) { return; }
	const FVector P = Me->GetActorLocation();
	FVector Best = FVector::ZeroVector; FString Label; float BestF = 1.f;
	auto Try = [&](const FVector& At, const FString& L, float Range) { const float F = static_cast<float>(FVector::Dist(P, At)) / Range; if (F < BestF) { BestF = F; Best = At; Label = L; } };
	if (Pistol && bPlaced && !LunarWeapons::Has(Eco, 1)) { Try(Pistol->Bounds.Origin + FVector(0, 0, 22.0), TEXT("Vzít pistoli"), 260.f); }
	if (const ALunarSkyFx* Fx = TActorIterator<ALunarSkyFx>(GetWorld()) ? *TActorIterator<ALunarSkyFx>(GetWorld()) : nullptr; Fx && Fx->GetShroom())
	{
		const FVector S = Fx->GetShroom()->GetComponentLocation();
		Try(S + (S - Pl->Center()).GetSafeNormal() * 60.0, TEXT("Sebrat houbu"), 450.f);
	}
	FVector Eye = P; FRotator VR = FRotator::ZeroRotator;
	if (H->PlayerOwner) { H->PlayerOwner->GetPlayerViewPoint(Eye, VR); }
	for (const ALunarStation* St : TActorRange<ALunarStation>(GetWorld())) { FVector A; FString L; if ((St->Kind == 3 || St->Kind == 4) && St->Prompt(Eye, VR.Vector(), A, L)) { Try(A, L, 300.f); } }
	if (const ALunarMycelium* My = ALunarMycelium::Get(GetWorld()); My && My->Ready()) { Try(My->ShelfAt(), TEXT("Ochutnat"), 300.f); }
	if (const ALunarBasement* Bs = ALunarBasement::Get(GetWorld())) { FVector A; FString L; if (Bs->LorePrompt(P, A, L)) { Try(A, L, 340.f); } }
	if (const ALunarRadio* Rd = ALunarRadio::Get(GetWorld())) { FVector A; FString L; if (Rd->Prompt(P, A, L)) { Try(A, L, 300.f); } } // rádio správy stanice
	if (const ALunarVending* Vd = ALunarVending::Get(GetWorld())) { FVector A; FString L; if (Vd->Prompt(P, A, L)) { Try(A, L, 300.f); } } // automat
	if (const ALunarDiary* Dy = ALunarDiary::Get(GetWorld())) { FVector A; FString L; if (Dy->NotePrompt(P, A, L)) { Try(A, L, 300.f); } } // útržky spisů
	if (const ALunarHideSpot* Hs = ALunarHideSpot::Nearest(GetWorld(), P, 230.f)) { FVector A; FString L; if (Hs->Prompt(P, A, L)) { Try(A, L, 340.f); } } // úkryty // kazety, rozhovor s Lenkou
	for (const ALunarRobots* R : TActorRange<ALunarRobots>(GetWorld())) { FVector A; if (R->StunnedNear(P, 350.f, A)) { Try(A, TEXT("Strhnout pavučinu"), 350.f); } }
	if (BestF < 1.f) { DrawKey(H, Best, Label, BestF); }
}

void ALunarArmory::DrawKey(ALunarHUD* H, const FVector& At, const FString& Label, float Far) const
{
	UCanvas* C = H->GetCv();
	const FVector Pr = C->Project(At);
	if (Pr.Z <= 0.f) { return; }
	const float S = C->SizeY / 720.f, A = FMath::Clamp((1.f - Far) * 4.f, 0.f, 1.f); // u okraje dosahu se rozplyne
	const float K = 40.f * S, X = Pr.X - K * 0.5f, Y = Pr.Y - K * 0.5f + 3.f * S * FMath::Sin(T * 2.4f); // pomalu se vznáší
	const FLinearColor Or(1.f, 0.42f, 0.06f, A);
	H->DrawRect(FLinearColor(0, 0, 0, 0.45f * A), X + 3.f * S, Y + 5.f * S, K, K);                       // stín
	H->DrawRect(Or, X - 2.f * S, Y - 2.f * S, K + 4.f * S, K + 4.f * S);                                 // oranžový rám
	H->DrawRect(FLinearColor(0.035f, 0.04f, 0.05f, 0.97f * A), X, Y, K, K);                             // tělo klávesy
	H->DrawRect(FLinearColor(0.11f, 0.12f, 0.15f, A), X + 2.f * S, Y + 2.f * S, K - 4.f * S, K * 0.74f); // horní plocha
	H->DrawRect(FLinearColor(1, 1, 1, 0.16f * A), X + 4.f * S, Y + 3.f * S, K - 8.f * S, 1.5f * S);       // odlesk
	const float G = (5.f + 1.5f * FMath::Sin(T * 4.f)) * S, L = 7.f * S, W = 2.f * S;                   // rohové značky pulzují
	for (int32 I = 0; I < 4; ++I)
	{
		const float Cx = (I & 1) ? X + K + G : X - G, Cy = (I & 2) ? Y + K + G : Y - G, Dx = (I & 1) ? -1.f : 1.f, Dy = (I & 2) ? -1.f : 1.f;
		H->DrawRect(FLinearColor(1.f, 0.6f, 0.2f, 0.8f * A), Dx > 0 ? Cx : Cx - L, Dy > 0 ? Cy : Cy - W, L, W);
		H->DrawRect(FLinearColor(1.f, 0.6f, 0.2f, 0.8f * A), Dx > 0 ? Cx : Cx - W, Dy > 0 ? Cy : Cy - L, W, L);
	}
	UFont* F = ALunarHUD::TermFont();
	float Tw = 0.f, Th = 0.f;
	H->GetTextSize(TEXT("E"), Tw, Th, F, 1.1f * S);
	H->DrawText(TEXT("E"), FLinearColor(1.f, 1.f, 1.f, A), X + (K - Tw) * 0.5f, Y + (K * 0.74f - Th) * 0.5f + 2.f * S, F, 1.1f * S);
	H->GetTextSize(Label, Tw, Th, F, 0.8f * S);
	const float Ly = Y + K + 10.f * S;
	H->DrawRect(FLinearColor(0.02f, 0.025f, 0.035f, 0.7f * A), Pr.X - Tw * 0.5f - 6.f * S, Ly - 2.f * S, Tw + 12.f * S, Th + 4.f * S);
	H->DrawRect(Or, Pr.X - Tw * 0.5f - 6.f * S, Ly - 2.f * S, 2.f * S, Th + 4.f * S);
	H->DrawText(Label, FLinearColor(0.92f, 0.95f, 1.f, A), Pr.X - Tw * 0.5f, Ly, F, 0.8f * S);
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
			if (!Pl || !A || !Me || !Eco) { UE_LOG(LogTemp, Display, TEXT("Lunar: weapontest missing")); if (!GIsEditor) { FPlatformMisc::RequestExit(false); } return; }
			Eco->SetLevel(LunarWeapons::Owned(1), 0); Eco->SetLevel(LunarWeapons::Owned(2), 0); Eco->SetLevel(LunarWeapons::Gun, 0);
			Cam = W->SpawnActor<ACameraActor>(Pl->PoleTop(), FRotator::ZeroRotator);
			W->GetTimerManager().SetTimer(H2, FTimerDelegate::CreateLambda([W, Pl, A, PC, Me, Eco]()
			{
				++N;
				auto Snap = [&](const TCHAR* Name) { if (bShot) { const FString F = FPaths::ProjectSavedDir() / FString::Printf(TEXT("Screenshots/wpn_%02d_%s.png"), N, Name); W->GetTimerManager().SetTimer(Hs, FTimerDelegate::CreateLambda([F]() { FScreenshotRequest::RequestScreenshot(F, true, false); }), 0.9f, false); } };
				auto Log = [&](const TCHAR* What) { UE_LOG(LogTemp, Display, TEXT("Lunar: weapontest t=%d %s own1=%d own2=%d gun=%d hand=%d credits=%.0f"), N, What, LunarWeapons::Has(Eco, 1), LunarWeapons::Has(Eco, 2), LunarWeapons::Equipped(Eco), Me->GetHand(), Eco->GetCredits()); };
				const FVector P = A->PistolSpot();
				ALunarStation* House = nullptr;
				for (ALunarStation* St : TActorRange<ALunarStation>(W)) { if (St->Kind == 3) { House = St; } }
				auto Look = [&](const FVector& From, const FVector& To) { Cam->SetActorLocationAndRotation(From, (To - From).Rotation()); PC->SetViewTargetWithBlend(Cam.Get(), 0.f); };
				const FVector Pole = Pl->PoleTop();
				const FVector2D SA(-LunarBase::HexX - LunarBase::HexAp, LunarBase::HexR * 0.5), SB(-LunarBase::HexX, LunarBase::HexR), SD = (SB - SA).GetSafeNormal(), SN(SD.Y, -SD.X);
				const FVector Shelf = Pole + FVector(SA + SD * 600.0 + SN * 30.0, 196.0);
				const FVector Lk = Pole + FVector(LunarBase::HexX + LunarBase::HexAp - 45.0, LunarBase::SecretLockerY, 0.0);
				if (N == 2) { Me->SetActorLocation(P + FVector(-160.0, -40.0, 60.0)); Look(P + FVector(-110.0, -70.0, 70.0), P); Log(TEXT("pistol on table")); Snap(TEXT("table")); }
				if (N == 4) { PC->SetViewTargetWithBlend(Me, 0.f); const bool bOk = A->UsePickup(nullptr, P); Log(*FString::Printf(TEXT("pickup=%d"), bOk)); Me->SetActorLocation(Pole + FVector(0.0, 1500.0, 120.0)); }
				if (N == 5) { Me->TestHand(2); }
				if (N == 6) { Log(TEXT("pistol in hand")); Snap(TEXT("pistol")); }
				if (N == 7) { Me->TestHand(1); }
				if (N == 8) { Log(TEXT("crowbar in hand")); Snap(TEXT("crowbar")); }
				if (N == 9) { Me->TestMelee(0.3f); Snap(TEXT("swing_a")); }
				if (N == 10) { Me->TestMelee(0.42f); Snap(TEXT("swing_b")); }
				if (N == 11) { Me->TestMelee(-1.f); Eco->AddCredits(20000.0); Eco->SetLevel(LunarWeapons::Owned(2), 1); Eco->SetLevel(LunarWeapons::Gun, 2); Me->TestHand(2); }
				if (N == 12) { Log(TEXT("rifle in hand")); Snap(TEXT("rifle")); }
				if (N == 13) { Me->TestHand(0); if (ALunarHUD* Hud = Cast<ALunarHUD>(PC->GetHUD())) { Hud->bInventory = true; } }
				if (N == 14) { Log(TEXT("inventory")); Snap(TEXT("inventory")); }
				if (N == 15) { if (ALunarHUD* Hud = Cast<ALunarHUD>(PC->GetHUD())) { Hud->bInventory = false; } Eco->SetLevel(FName(TEXT("shrooms")), 12); Me->SetActorLocation(Pole + FVector(0.0, 0.0, 120.0)); Look(Shelf + FVector(SN * 420.0 + SD * 120.0, 10.0), Shelf); Log(TEXT("shelf")); Snap(TEXT("shelf")); }
				if (N == 16) { Me->SetActorLocation(Lk + FVector(-200.0, 60.0, 100.0)); Look(Lk + FVector(-200.0, -40.0, 150.0), Lk + FVector(-30.0, 0.0, 110.0)); }
				if (N == 17 && House) { House->Use(Eco, PC, nullptr, nullptr); Log(*FString::Printf(TEXT("aimed at door, locker open=%d"), House->IsLockerOpen())); }
				if (N == 18) { Look(Lk + FVector(-210.0, -50.0, 150.0), Lk + FVector(-10.0, 0.0, 95.0)); Snap(TEXT("locker")); }
				if (N == 19) { Look(House->LockerButton() + FVector(-55.0, -10.0, 45.0), House->LockerButton()); Snap(TEXT("button")); }
				if (N == 20 && House) { House->Use(Eco, PC, nullptr, nullptr); ALunarBasement* Bs = ALunarBasement::Get(W); Log(*FString::Printf(TEXT("aimed at button, basement unlocked=%d locker still open=%d"), Bs ? Bs->bUnlocked : -1, House->IsLockerOpen())); }
				if (N == 21) { Log(TEXT("end")); }
				if (N == 22) { if (FApp::IsUnattended()) { if (!GIsEditor) { FPlatformMisc::RequestExit(false); } } else { W->GetTimerManager().ClearTimer(H2); if (Cam.IsValid()) { Cam->Destroy(); } } }
			}), 1.5f, true);
		}), 7.f, false);
	}));

// lunar.brushlook: kartáček, kartáč a smetáček v ruce (snímky brush_<n>.png), pak konec.
static FAutoConsoleCommandWithWorld GBrushLook(TEXT("lunar.brushlook"), TEXT("Screenshots of the small cleaning tools in hand"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* W)
	{
		static FTimerHandle H1; static int32 N = 0; N = 0;
		W->GetTimerManager().SetTimer(H1, FTimerDelegate::CreateLambda([W]()
		{
			++N;
			ULunarEconomySubsystem* Eco = W->GetSubsystem<ULunarEconomySubsystem>();
			AMyProjectCharacter* Me = W->GetFirstPlayerController() ? Cast<AMyProjectCharacter>(W->GetFirstPlayerController()->GetPawn()) : nullptr;
			if (!Eco || !Me) { return; }
			const int32 K = (N - 2) / 2;
			if (N >= 2 && N <= 7 && (N - 2) % 2 == 0) { Eco->ToolOwned[K] = true; Eco->ActiveTool = K; Me->TestHand(0); }
			if (N >= 3 && N <= 8 && (N - 3) % 2 == 0) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Screenshots/brush_%d.png"), K), true, false); }
			if (N == 10) { GEngine->Exec(W, TEXT("quit")); }
		}), 1.f, true);
	}));

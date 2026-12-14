#include "Lunar/LunarGod.h"
#include "Lunar/LunarPlanet.h"
#include "Lunar/LunarStation.h"
#include "Lunar/LunarHUD.h"
#include "Lunar/LunarAudio.h"
#include "Lunar/LunarDig.h"
#include "Lunar/LunarFear.h"
#include "Lunar/LunarDread.h"
#include "Lunar/LunarScribe.h"
#include "Lunar/LunarLeviathan.h"
#include "Lunar/LunarContract.h"
#include "Lunar/LunarPower.h"
#include "Lunar/LunarSuit.h"
#include "Lunar/LunarSupply.h"
#include "Lunar/LunarHomeDust.h"
#include "Lunar/LunarAmbience.h"
#include "Lunar/LunarFinale.h"
#include "Lunar/LunarBellwether.h"
#include "Lunar/LunarMycelium.h"
#include "Lunar/LunarRadio.h"
#include "Lunar/LunarVault.h"
#include "Lunar/LunarVehicle.h"
#include "Lunar/LunarTools.h"
#include "Lunar/LunarEconomySubsystem.h"
#include "MyProjectCharacter.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "UnrealClient.h"
#include "TimerManager.h"
#include "HAL/IConsoleManager.h"

namespace
{
	struct FGodBtn { int32 Col; const TCHAR* Label; };
	// sloupce: 0 BŮH, 1 UDÁLOSTI, 2 MÍSTA, 3 KONCE, 4 KOSTKA
	const FGodBtn GodBtns[] = {
		{ 0, TEXT("BŮH: zapnout / vypnout") }, { 0, TEXT("Den") }, { 0, TEXT("Noc") }, { 0, TEXT("+10 000 kr") }, { 0, TEXT("Vše vylepšit") }, { 0, TEXT("Doplnit proud a kyslík") }, { 0, TEXT("Magnet do ruky") },
		{ 1, TEXT("Bytost za obzorem") }, { 1, TEXT("Průlet bytosti") }, { 1, TEXT("Písař") }, { 1, TEXT("Klepání na komoru") }, { 1, TEXT("Kroky za zády") }, { 1, TEXT("Svítilna zhasne") },
		{ 1, TEXT("Výpadek proudu") }, { 1, TEXT("Zásobovací raketa") }, { 1, TEXT("Cizí raketa") }, { 1, TEXT("Prach v hale") }, { 1, TEXT("Lež na mapě a terminálu") }, { 1, TEXT("Signál jde za tebou") },
		{ 2, TEXT("Základna") }, { 2, TEXT("Místnost ENERGIE") }, { 2, TEXT("Vrak 211") }, { 2, TEXT("Obrazec pod prachem") }, { 2, TEXT("Prach posádky (Petr)") }, { 2, TEXT("Kráter ticha") }, { 2, TEXT("Nová zakázka") }, { 2, TEXT("Zóna zakázky") }, { 2, TEXT("Jeskyně pod zemí") }, { 2, TEXT("K Prastarému") }, { 2, TEXT("BATSIGNAL připravit") },
		{ 3, TEXT("Konec POHŘEB") }, { 3, TEXT("Konec PÍSAŘ") },
		{ 3, TEXT("Konec BATSIGNAL (odlet)") }, { 3, TEXT("Konec POHLCEN (Bellwether)") }, { 3, TEXT("Konec MYCELIUM") }, { 3, TEXT("Konec SPRÁVCE (rádio)") }, { 3, TEXT("Měsíc uklizený") },
		{ 4, TEXT("Trhlina (vstup)") }, { 4, TEXT("Jeskyně dole") }, { 4, TEXT("Dát 3 krystaly") }, { 4, TEXT("Před dveře kostky") }, { 4, TEXT("Otevřít kostku") },
		{ 4, TEXT("Ke Kodexu") }, { 4, TEXT("Prastarý promluví") }, { 4, TEXT("Kostku zavřít (reset)") } };
	constexpr int32 GodN = UE_ARRAY_COUNT(GodBtns);
	ALunarPlanet* GdPlanet(const UWorld* W) { return W && TActorIterator<ALunarPlanet>(const_cast<UWorld*>(W)) ? *TActorIterator<ALunarPlanet>(const_cast<UWorld*>(W)) : nullptr; }
}

ALunarGod::ALunarGod()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics;   // až po postavě: létání přepíše její pohyb
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

ALunarGod* ALunarGod::Get(const UWorld* W)
{
	return W && TActorIterator<ALunarGod>(const_cast<UWorld*>(W)) ? *TActorIterator<ALunarGod>(const_cast<UWorld*>(W)) : nullptr;
}

bool ALunarGod::IsGod(const UWorld* W)
{
	const ALunarGod* G = Get(W);
	return G && G->bGod;
}

void ALunarGod::SetGod(bool bOn)
{
	bGod = bOn;
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	AMyProjectCharacter* Me = PC ? Cast<AMyProjectCharacter>(PC->GetPawn()) : nullptr;
	if (!Me) { return; }
	Me->SetActorEnableCollision(!bOn);
	Me->GetCharacterMovement()->SetMovementMode(bOn ? MOVE_None : MOVE_Falling);
	if (!bOn) // přistání: kdo skončil pod povrchem, vyskočí nahoru
	{
		if (const ALunarPlanet* Pl = GdPlanet(GetWorld()))
		{
			const FVector D = (Me->GetActorLocation() - Pl->Center()).GetSafeNormal();
			if (FVector::Dist(Me->GetActorLocation(), Pl->Center()) < Pl->SurfaceRadius(D) + 120.0 && !Pl->IsInBase(Me->GetActorLocation())) { Me->SetActorLocation(Pl->SurfacePoint(D) + D * 200.0); }
		}
	}
}

void ALunarGod::Fly(float Dt)
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	AMyProjectCharacter* Me = PC ? Cast<AMyProjectCharacter>(PC->GetPawn()) : nullptr;
	if (!Me || bMenu) { return; }
	Me->GetCharacterMovement()->SetMovementMode(MOVE_None);
	Me->HP = 100.f; Me->O2 = 100.f; Me->Battery = 100.f; Me->Stamina = 100.f;
	const UCameraComponent* Cam = Me->GetFirstPersonCameraComponent();
	const FVector F = Cam ? Cam->GetForwardVector() : Me->GetActorForwardVector(), R = Me->GetActorRightVector(), U = Me->GetActorUpVector();
	FVector V = FVector::ZeroVector;
	if (PC->IsInputKeyDown(EKeys::W)) { V += F; } if (PC->IsInputKeyDown(EKeys::S)) { V -= F; }
	if (PC->IsInputKeyDown(EKeys::D)) { V += R; } if (PC->IsInputKeyDown(EKeys::A)) { V -= R; }
	if (PC->IsInputKeyDown(EKeys::SpaceBar)) { V += U; } if (PC->IsInputKeyDown(EKeys::LeftControl)) { V -= U; }
	const float Speed = PC->IsInputKeyDown(EKeys::LeftShift) ? 6000.f : 1500.f;
	Me->AddActorWorldOffset(V.GetSafeNormal() * Speed * Dt);
}

void ALunarGod::TeleportTo(const FVector& Target, double Back, double Height, float Pitch)
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	AMyProjectCharacter* Me = PC ? Cast<AMyProjectCharacter>(PC->GetPawn()) : nullptr;
	const ALunarPlanet* Pl = GdPlanet(GetWorld());
	if (!Me || !Pl) { return; }
	const FVector U = (Target - Pl->Center()).GetSafeNormal();
	FVector Side = FVector::CrossProduct(U, FVector::ForwardVector); if (Side.IsNearlyZero()) { Side = FVector::RightVector; } Side.Normalize();
	const FVector Dir = (Target + Side * Back - Pl->Center()).GetSafeNormal();
	const FVector At = Pl->SurfacePoint(Dir) + Dir * Height;
	Me->SetActorLocation(At, false, nullptr, ETeleportType::TeleportPhysics);
	const FVector Up = (At - Pl->Center()).GetSafeNormal(), To = Target - At;
	const FVector Flat = (To - Up * FVector::DotProduct(To, Up)).GetSafeNormal();
	if (!Flat.IsNearlyZero()) { Me->SetActorRotation(FRotationMatrix::MakeFromXZ(Flat, Up).Rotator()); }
	Me->PlanetLookDown(Pitch);
}

void ALunarGod::Run(int32 Id)
{
	UWorld* W = GetWorld();
	ULunarEconomySubsystem* Eco = W->GetSubsystem<ULunarEconomySubsystem>();
	APlayerController* PC = W->GetFirstPlayerController();
	AMyProjectCharacter* Me = PC ? Cast<AMyProjectCharacter>(PC->GetPawn()) : nullptr;
	ALunarPlanet* Pl = GdPlanet(W);
	if (!Eco || !Me || !Pl || Id < 0 || Id >= GodN) { return; }
	LastAction = GodBtns[Id].Label; LastT = 3.f;
	if (Me->IsDriving() && GodBtns[Id].Col >= 2) { Me->LeaveVehicle(Eco); }   // přesun nebo konec: vozidlo zůstane tady, hráč jde pěšky (dřív se teleportoval i s ním a zasekl se v chodbě)
	const FString L = GodBtns[Id].Label;
	auto Close = [&]() { bMenu = false; LunarStationUi::Close(Eco, PC); };
	auto Base = [&]() { Me->SetActorLocation(Pl->PoleTop() + FVector(0.0, 200.0, 150.0), false, nullptr, ETeleportType::TeleportPhysics); };
	if (L.StartsWith(TEXT("BŮH"))) { SetGod(!bGod); return; }
	if (L == TEXT("Den")) { GEngine->Exec(W, TEXT("lunar.day")); return; }
	if (L == TEXT("Noc")) { GEngine->Exec(W, TEXT("lunar.night")); return; }
	if (L == TEXT("+10 000 kr")) { Eco->AddCredits(10000); return; }
	if (L == TEXT("Vše vylepšit")) { GEngine->Exec(W, TEXT("lunar.suit max")); GEngine->Exec(W, TEXT("lunar.power rich")); for (int32 K = 0; K < LunarTools::Count; ++K) { Eco->ToolOwned[K] = true; } return; }
	if (L == TEXT("Doplnit proud a kyslík")) { GEngine->Exec(W, TEXT("lunar.power fill")); return; }
	if (L == TEXT("Magnet do ruky")) { Eco->ToolOwned[LunarTools::Magnet] = true; Eco->AssignSlot(0, LunarTools::Magnet); Eco->SelectSlot(0); return; }
	Close();   // ostatní: menu zavřít, ať je vidět, co se děje
	if (L == TEXT("Bytost za obzorem")) { if (ALunarLeviathan* Lv = ALunarLeviathan::Get(W)) { Me->PlanetLookDown(-4.f); Lv->StartPeek(); } }
	else if (L == TEXT("Průlet bytosti")) { if (ALunarLeviathan* Lv = ALunarLeviathan::Get(W)) { Me->PlanetLookDown(-14.f); Lv->StartFly(true); Lv->T = 20.f; } }
	else if (L == TEXT("Písař")) { if (ALunarScribe* Sc = ALunarScribe::Get(W)) { Sc->bForced = true; Sc->Appear(Me->GetActorLocation(), 1800.f); } }
	else if (L == TEXT("Klepání na komoru")) { if (ALunarScribe* Sc = ALunarScribe::Get(W)) { Base(); Sc->StartKnock(); } }
	else if (L == TEXT("Kroky za zády")) { if (ALunarFear* F = ALunarFear::Get(W)) { F->TestEvent(1); } }
	else if (L == TEXT("Svítilna zhasne")) { Me->bFlash = true; ALunarFear::OnMajor(W); }
	else if (L == TEXT("Výpadek proudu")) { Eco->bEmergency = true; LunarAudio::Play2D(this, TEXT("SFX_PowerDown"), 0.9f, 0.8f); Eco->ShowMessage(FText::FromString(TEXT("VÝPADEK PROUDU. Nouzová páka v hale ho vrátí.")), 4.f); }
	else if (L == TEXT("Zásobovací raketa")) { if (ALunarSupply* Su = ALunarSupply::Get(W)) { Su->Land(false, true); } }
	else if (L == TEXT("Cizí raketa")) { if (ALunarSupply* Su = ALunarSupply::Get(W)) { Su->Land(true, true); } }
	else if (L == TEXT("Prach v hale")) { if (ALunarHomeDust* Hd = ALunarHomeDust::Get(W)) { Hd->Fill(0.85f); } Base(); }
	else if (L == TEXT("Lež na mapě a terminálu")) { if (ALunarFear* F = ALunarFear::Get(W)) { F->TestEvent(3); F->TestEvent(4); } }
	else if (L == TEXT("Signál jde za tebou")) { Me->bFlash = true; if (ALunarFear* F = ALunarFear::Get(W)) { Eco->ToolOwned[LunarTools::Magnet] = true; Eco->AssignSlot(0, LunarTools::Magnet); Eco->SelectSlot(0); F->TestEvent(2); } }
	else if (L == TEXT("Základna")) { Base(); }
	else if (L == TEXT("Místnost ENERGIE")) { if (ALunarPower* Pw = ALunarPower::Get(W)) { Pw->TestLayout(); } }
	else if (L == TEXT("Vrak 211")) { if (ALunarDig* Dg = ALunarDig::Get(W)) { Dg->TestTeleport(0); } }
	else if (L == TEXT("Obrazec pod prachem"))
	{
		if (!bGod) { SetGod(true); }
		const FVector G = ALunarPlanet::GlyphCenter(), East = FVector::CrossProduct(FVector::UpVector, G).GetSafeNormal(), North = FVector::CrossProduct(G, East);
		Me->SetActorLocation(Pl->SurfacePoint(G) + G * 7000.0 - North * 4000.0, false, nullptr, ETeleportType::TeleportPhysics);
		Me->SetActorRotation(FRotationMatrix::MakeFromXZ(North, G).Rotator()); Me->PlanetLookDown(60.f);
		Eco->ShowMessage(FText::FromString(TEXT("Obrazec se odkrývá jen tam, kde je uklizeno. Létáš (BŮH): F8 a BŮH vypne.")), 5.f);
	}
	else if (L == TEXT("Prach posádky (Petr)")) { if (ALunarDig* Dg = ALunarDig::Get(W)) { TeleportTo(Dg->AshAt(0), 400.0, 200.0, 25.f); } }
	else if (L == TEXT("Kráter ticha")) { TeleportTo(ALunarAmbience::CraterCenter(W), 1200.0, 200.0, 5.f); }
	else if (L == TEXT("Nová zakázka")) { GEngine->Exec(W, TEXT("lunar.contract zones")); }
	else if (L == TEXT("Zóna zakázky")) { if (const ALunarContract* Ct = ALunarContract::Get(W)) { TArray<FVector> P; Ct->MapPoints(P); if (P.Num()) { TeleportTo(P[0], 3000.0, 200.0, -6.f); } } }
	else if (L == TEXT("Jeskyně pod zemí")) { if (ALunarVault* Vt = ALunarVault::Get(W)) { Vt->GoDown(); } }
	else if (L == TEXT("K Prastarému")) { if (ALunarVault* Vt = ALunarVault::Get(W)) { if (Vt->State < 2) { Vt->State = 2; Vt->OT = 20.f; } Vt->GoBook(); } }
	else if (L == TEXT("BATSIGNAL připravit")) // celý Měsíc uklizený = na základně se odkryje zlatý knoflík (volání Elona)
	{
		GEngine->Exec(W, TEXT("lunar.cleanall")); Base();
		Eco->ShowMessage(FText::FromString(TEXT("Měsíc uklizený. Zlatý knoflík BATSIGNAL na základně je připravený.")), 6.f);
	}
	else if (L == TEXT("Konec POHŘEB")) { GEngine->Exec(W, TEXT("lunar.dig urn")); if (ALunarDig* Dg = ALunarDig::Get(W)) { Dg->EndState = 1; Dg->EndT = 0.f; } }
	else if (L == TEXT("Konec PÍSAŘ")) { GEngine->Exec(W, TEXT("lunar.scribeend")); }
	else if (ALunarVault* Vt = ALunarVault::Get(W); Vt && GodBtns[Id].Col == 4)
	{
		if (L.StartsWith(TEXT("Trhlina"))) { Vt->GoHole(); } else if (L.StartsWith(TEXT("Jeskyně"))) { Vt->GoDown(); }
		else if (L.StartsWith(TEXT("Dát"))) { Vt->GiveCrystals(); } else if (L.StartsWith(TEXT("Před"))) { Vt->GoDoor(); }
		else if (L.StartsWith(TEXT("Otevřít"))) { Vt->GoDoor(); Vt->OpenNow(); } else if (L.StartsWith(TEXT("Ke Kodexu"))) { if (Vt->State < 2) { Vt->State = 2; Vt->OT = 20.f; } Vt->GoBook(); }
		else if (L.StartsWith(TEXT("Prastarý"))) { Vt->GoBook(); Vt->StartBook(); } else { Vt->ResetAll(); }
		Close();
	}
	else if (L.StartsWith(TEXT("Konec ")) || L == TEXT("Měsíc uklizený"))
	{
		SetGod(false); Close();
		if (L.Contains(TEXT("BATSIGNAL"))) { if (ALunarFinale* F = ALunarFinale::Get(W)) { F->bTestNoReset = false; F->TestPress(); } }
		else if (L.Contains(TEXT("POHLCEN"))) { if (ALunarBellwether* B = ALunarBellwether::Get(W)) { B->bTestNoEnd = false; B->PreviewDevour(); } }
		else if (L.Contains(TEXT("MYCELIUM"))) { if (ALunarMycelium* M = ALunarMycelium::Get(W)) { M->bTestNoEnd = false; M->Begin(); } }
		else if (L.Contains(TEXT("SPRÁVCE"))) { if (ALunarRadio* R = ALunarRadio::Get(W)) { R->bTestEnd = false; R->StartEnd(); } }
		else { GEngine->Exec(W, TEXT("lunar.cleanall")); }   // Měsíc uklizený: opravdu vyčistit, ať se odkryje i BATSIGNAL (dřív jen obrazovka konce)
	}
}

void ALunarGod::Tick(float Dt)
{
	Super::Tick(Dt);
	ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!Eco || !PC || Eco->IsMenuOpen()) { return; }
	LastT = FMath::Max(0.f, LastT - Dt);
	if ((PC->WasInputKeyJustPressed(EKeys::F8) || (bMenu && PC->WasInputKeyJustPressed(EKeys::BackSpace))) && (Eco->StationMenu == 0 || Eco->StationMenu == 8))
	{
		bMenu = !bMenu;
		if (bMenu) { LunarStationUi::Open(Eco, PC, 8); } else { LunarStationUi::Close(Eco, PC); }
	}
	if (bMenu && Eco->StationMenu != 8) { bMenu = false; }
	if (bGod) { Fly(Dt); }
}

bool ALunarGod::Draw(ALunarHUD* H)
{
	UCanvas* C = H ? H->GetCv() : nullptr;
	if (!C) { return false; }
	const float S = C->SizeY / 720.f;
	UFont* F = ALunarHUD::TermFont();
	const FLinearColor Amber(1.f, 0.62f, 0.16f), Light(0.95f, 0.86f, 0.62f), Dim(0.55f, 0.42f, 0.2f);
	if (bGod && !bMenu) { H->DrawText(TEXT("BŮH  -  WASD létat, mezerník / Ctrl nahoru a dolů, Shift rychle, F8 menu"), Amber, 20.f * S, C->SizeY - 30.f * S, F, 0.45f * S); }
	if (!bMenu) { return false; }
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	float MX = 0.f, MY = 0.f; if (PC) { PC->GetMousePosition(MX, MY); }
	const bool bClick = PC && PC->WasInputKeyJustPressed(EKeys::LeftMouseButton);
	const float W = 1180.f * S, X0 = (C->SizeX - W) * 0.5f, Y0 = 40.f * S;
	H->DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f), 0, 0, C->SizeX, C->SizeY);
	H->DrawRect(FLinearColor(0.03f, 0.022f, 0.012f, 0.97f), X0, Y0, W, 640.f * S);
	H->DrawRect(Amber, X0, Y0 + 58.f * S, W, 2.f * S);
	H->DrawText(TEXT("> REŽIM TVŮRCE"), Amber, X0 + 20.f * S, Y0 + 12.f * S, F, 0.9f * S);
	H->DrawText(bGod ? TEXT("BŮH: ZAPNUTO") : TEXT("BŮH: vypnuto"), bGod ? FLinearColor(0.4f, 1.f, 0.5f) : Dim, X0 + W - 220.f * S, Y0 + 20.f * S, F, 0.6f * S);
	static const TCHAR* const Heads[5] = { TEXT("BŮH"), TEXT("UDÁLOSTI"), TEXT("MÍSTA"), TEXT("KONCE"), TEXT("KOSTKA") };
	int32 Row[5] = { 0, 0, 0, 0, 0 };
	const float CW = (W - 50.f * S) / 5.f;
	for (int32 Cl = 0; Cl < 5; ++Cl) { H->DrawText(Heads[Cl], Light, X0 + 20.f * S + Cl * (CW + 3.f * S), Y0 + 72.f * S, F, 0.6f * S); }
	for (int32 I = 0; I < GodN; ++I)
	{
		const int32 Cl = GodBtns[I].Col;
		const float BX = X0 + 20.f * S + Cl * (CW + 3.f * S), BY = Y0 + 104.f * S + Row[Cl]++ * 42.f * S, BW = CW - 10.f * S, BH = 36.f * S;
		const bool bHover = MX >= BX && MX <= BX + BW && MY >= BY && MY <= BY + BH;
		H->DrawRect(bHover ? FLinearColor(0.35f, 0.2f, 0.04f, 0.9f) : FLinearColor(0.08f, 0.06f, 0.04f, 0.9f), BX, BY, BW, BH);
		H->DrawRect(bHover ? Amber : Dim, BX, BY, 3.f * S, BH);
		H->DrawText(GodBtns[I].Label, bHover ? FLinearColor::White : Light, BX + 12.f * S, BY + 6.f * S, F, 0.5f * S);
		if (bHover && bClick) { LunarAudio::Play2D(this, TEXT("SFX_Clunk"), 0.3f, 1.6f); Run(I); if (!bMenu) { return false; } }
	}
	H->DrawText(LastT > 0.f ? FString(TEXT("hotovo: ")) + LastAction : FString(TEXT("F8 zavřít    tlačítko = spustit hned")), Dim, X0 + 20.f * S, Y0 + 606.f * S, F, 0.5f * S);
	return true;
}

// lunar.godtest: menu tvůrce, létání, zásobovací raketa (přistání a bedna), prach v hale (screenshoty god_*.png)
static FAutoConsoleCommandWithWorld GGodTest(TEXT("lunar.godtest"), TEXT("Creative mode test"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* W)
	{
		static FTimerHandle H1; static int32 N = 0; N = 0;
		W->GetTimerManager().SetTimer(H1, FTimerDelegate::CreateLambda([W]()
		{
			++N;
			ALunarGod* G = ALunarGod::Get(W);
			ULunarEconomySubsystem* Eco = W->GetSubsystem<ULunarEconomySubsystem>();
			APlayerController* PC = W->GetFirstPlayerController();
			AMyProjectCharacter* Me = PC ? Cast<AMyProjectCharacter>(PC->GetPawn()) : nullptr;
			auto Shot = [&](const TCHAR* Nm) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Screenshots/god_%02d_%s.png"), N, Nm), true, false); };
			if (!G || !Eco || !Me) { return; }
			auto Find = [&](const TCHAR* L) { for (int32 I = 0; I < GodN; ++I) { if (FCString::Strcmp(GodBtns[I].Label, L) == 0) { return I; } } return -1; };
			if (N == 1) { GEngine->Exec(W, TEXT("lunar.day")); }
			if (N == 2) { G->bMenu = true; LunarStationUi::Open(Eco, PC, 8); }
			if (N == 3) { Shot(TEXT("menu")); }
			if (N == 4) { G->bMenu = false; LunarStationUi::Close(Eco, PC); G->SetGod(true); }
			if (N >= 5 && N <= 7) { Me->AddActorWorldOffset(Me->GetActorUpVector() * 1500.f); }
			if (N == 8) { Me->PlanetLookDown(40.f); Shot(TEXT("fly")); UE_LOG(LogTemp, Display, TEXT("Lunar: godtest fly height ok, god=%d"), ALunarGod::IsGod(W)); }
			if (N == 9) { G->SetGod(false); G->Run(Find(TEXT("Prach v hale"))); Me->SetActorRotation(FRotator(0.f, 90.f, 0.f)); Me->PlanetLookDown(35.f); }
			if (N == 11) { Shot(TEXT("homedust")); UE_LOG(LogTemp, Display, TEXT("Lunar: godtest clog %.2f"), ALunarHomeDust::Clog(W)); }
			if (N == 12) { G->Run(Find(TEXT("Základna"))); Me->SetActorLocation(Me->GetActorLocation() + FVector(0.f, 3000.f, 0.f)); Me->SetActorRotation(FRotator(0.f, 90.f, 0.f)); Me->PlanetLookDown(-8.f); G->Run(Find(TEXT("Zásobovací raketa"))); }
			if (N == 16) { Shot(TEXT("rocket_descent")); }
			if (N == 24) { if (ALunarSupply* Su = ALunarSupply::Get(W)) { Me->SetActorLocation(Su->RocketAt() + (Su->RocketAt() - Me->GetActorLocation()).GetSafeNormal() * -500.f + (Me->GetActorUpVector() * 150.f)); } Shot(TEXT("rocket_landed")); }
			if (N == 25) { UE_LOG(LogTemp, Display, TEXT("Lunar: godtest supply state %d"), ALunarSupply::Get(W) ? ALunarSupply::Get(W)->State : -1); }
			if (N == 26) { if (!GIsEditor) { FPlatformMisc::RequestExit(false); } }
		}), 1.5f, true, 4.f);
	}));

// lunar.godtest2: tlačítka po testování ve třídě: přesun ve vozidle (auto zůstane), jeskyně, Prastarý, BATSIGNAL po úklidu Měsíce
static FAutoConsoleCommandWithWorld GGodTest2(TEXT("lunar.godtest2"), TEXT("Creative mode: vehicle teleport, cave, Ancient, BATSIGNAL"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* W)
	{
		static FTimerHandle H1; static int32 N = 0; N = 0;
		W->GetTimerManager().SetTimer(H1, FTimerDelegate::CreateLambda([W]()
		{
			++N;
			ALunarGod* G = ALunarGod::Get(W); ULunarEconomySubsystem* Eco = W->GetSubsystem<ULunarEconomySubsystem>();
			APlayerController* PC = W->GetFirstPlayerController(); AMyProjectCharacter* Me = PC ? Cast<AMyProjectCharacter>(PC->GetPawn()) : nullptr;
			if (!G || !Eco || !Me) { if (N > 20 && !GIsEditor) { FPlatformMisc::RequestExit(false); } return; }
			auto Shot = [&](const TCHAR* Nm) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Screenshots/god2_%02d_%s.png"), N, Nm), true, false); };
			auto Find = [&](const TCHAR* L) { for (int32 I = 0; I < GodN; ++I) { if (FCString::Strcmp(GodBtns[I].Label, L) == 0) { return I; } } return -1; };
			static FVector CarAt;
			if (N == 2) { GEngine->Exec(W, TEXT("lunar.day")); for (ALunarVehicle* V : TActorRange<ALunarVehicle>(W)) { Me->EnterVehicleFor(V, Eco); break; } }
			if (N == 4) { CarAt = Me->GetActorLocation(); UE_LOG(LogTemp, Display, TEXT("Lunar: godtest2 driving=%d"), Me->IsDriving()); G->Run(Find(TEXT("Jeskyně pod zemí"))); }
			if (N == 6) { UE_LOG(LogTemp, Display, TEXT("Lunar: godtest2 after cave driving=%d moved=%.0f"), Me->IsDriving(), FVector::Dist(CarAt, Me->GetActorLocation())); Shot(TEXT("jeskyne")); }
			if (N == 7) { G->Run(Find(TEXT("K Prastarému"))); }
			if (N == 9) { Shot(TEXT("prastary")); }
			if (N == 10) { G->Run(Find(TEXT("BATSIGNAL připravit"))); }
			if (N == 13) { if (ALunarFinale* F = ALunarFinale::Get(W)) { UE_LOG(LogTemp, Display, TEXT("Lunar: godtest2 batsignal phase=%d (1 = Ready)"), static_cast<int32>(F->Phase)); } Shot(TEXT("batsignal")); }
			if (N == 14) { if (!GIsEditor) { FPlatformMisc::RequestExit(false); } }
		}), 1.5f, true, 6.f);
	}));

// lunar.perftest: noc v základně, každou sekundu FPS a počet pavouků do logu, dvakrát stat dumpframe (žrouti CPU)
static FAutoConsoleCommandWithWorld GPerfTest(TEXT("lunar.perftest"), TEXT("FPS log during a night attack"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* W)
	{
		static FTimerHandle H1; static int32 N = 0; static double Acc = 0.0; static int32 Fr = 0; N = 0;
		static FDelegateHandle TickH;
		TickH = FWorldDelegates::OnWorldPostActorTick.AddLambda([](UWorld*, ELevelTick, float Dt) { Acc += Dt; ++Fr; });
		W->GetTimerManager().SetTimer(H1, FTimerDelegate::CreateLambda([W]()
		{
			++N;
			auto Lumen = [W](bool bOn) { GEngine->Exec(W, bOn ? TEXT("r.DynamicGlobalIlluminationMethod 1") : TEXT("r.DynamicGlobalIlluminationMethod 0")); GEngine->Exec(W, bOn ? TEXT("r.ReflectionMethod 1") : TEXT("r.ReflectionMethod 2")); GEngine->Exec(W, bOn ? TEXT("r.Shadow.Virtual.Enable 1") : TEXT("r.Shadow.Virtual.Enable 0")); };
			if (N == 14 || N == 29) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Screenshots/perf_%02d.png"), N), true, false); }
			if (N == 16) { Lumen(false); } if (N == 31) { Lumen(true); GEngine->Exec(W, TEXT("lunar.night")); } if (N == 65) { Lumen(false); }
			int32 En = 0; for (TActorIterator<AActor> It(W); It; ++It) { En += It->GetClass()->GetName().Contains(TEXT("EnemyUnit")) ? 1 : 0; }
			UE_LOG(LogTemp, Display, TEXT("Lunar: perf t=%d fps=%.1f enemies=%d"), N, Fr > 0 ? Fr / FMath::Max(Acc, 0.001) : 0.0, En);
			Acc = 0.0; Fr = 0;
			if (N == 60 || N == 90) { GEngine->Exec(W, TEXT("stat dumpframe -ms=0.5")); }
			if (N == 100) { FWorldDelegates::OnWorldPostActorTick.Remove(TickH); W->GetTimerManager().ClearTimer(H1); GEngine->Exec(W, TEXT("quit")); }
		}), 1.f, true);
	}));

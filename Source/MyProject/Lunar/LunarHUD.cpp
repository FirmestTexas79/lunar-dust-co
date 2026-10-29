#include "Lunar/LunarHUD.h"
#include "Lunar/LunarRobots.h"
#include "Lunar/LunarVisual.h"
#include "Lunar/LunarBelts.h"
#include "Lunar/LunarPlanet.h"
#include "Lunar/LunarEconomySubsystem.h"
#include "Lunar/LunarEconomySettings.h"
#include "Lunar/DustZone.h"
#include "Lunar/DustDepot.h"
#include "Lunar/DroneTerminal.h"
#include "Lunar/LunarFactory.h"
#include "Lunar/AutomationUnit.h"
#include "MyProjectCharacter.h"
#include "Lunar/QuestGiver.h"
#include "Lunar/LunarTerrain.h"
#include "Lunar/LunarPlanet.h"
#include "Lunar/LunarStation.h"
#include "Lunar/LunarTools.h"
#include "Lunar/LunarTypes.h"
#include "Lunar/DayNightDirector.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

// Layout is authored for a 1280x720 canvas (see the shop UI design) and scaled by canvas height.
// ponytail: hand-drawn HUD with mouse hit-testing in DrawHUD; move to UMG when the UI needs art or animation.
void ALunarHUD::DrawHUD()
{
	Super::DrawHUD();
	ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	APlayerController* PC = GetOwningPlayerController();
	if (!Eco || !PC || !GEngine || !Canvas)
	{
		return;
	}

	const float S = Canvas->SizeY / 720.f;
	UFont* Font = GEngine->GetLargeFont();
	const FLinearColor Panel(0.11f, 0.11f, 0.13f), Row(0.15f, 0.15f, 0.18f), Light(0.91f, 0.91f, 0.93f),
		Dim(0.66f, 0.66f, 0.70f), Orange(0.95f, 0.55f, 0.11f), Blue(0.23f, 0.56f, 0.86f), Green(0.49f, 0.86f, 0.62f),
		Dark(0.08f, 0.08f, 0.10f), Border(0.29f, 0.29f, 0.33f), Red(0.86f, 0.27f, 0.22f);

	auto Rect = [&](const FLinearColor& C, float X, float Y, float W, float H) { DrawRect(C, X * S, Y * S, W * S, H * S); };
	auto Text = [&](const FString& T, float X, float Y, const FLinearColor& C, float Scale) { DrawText(T, C, X * S, Y * S, Font, Scale * S); };

	float MX = 0.f, MY = 0.f;
	PC->GetMousePosition(MX, MY);
	const bool bClick = (Eco->IsShopOpen() || Eco->IsMenuOpen() || Eco->StationMenu != 0) && PC->WasInputKeyJustPressed(EKeys::LeftMouseButton);
	auto Button = [&](float X, float Y, float W, float H, const FString& Label, bool bOn, const FLinearColor& Fill) -> bool
	{
		if (bOn) { Rect(Fill, X, Y, W, H); }
		else
		{
			Rect(Border, X, Y, W, 2); Rect(Border, X, Y + H - 2, W, 2); Rect(Border, X, Y, 2, H); Rect(Border, X + W - 2, Y, 2, H);
		}
		float TW = 0.f, TH = 0.f;
		GetTextSize(Label, TW, TH, Font, 0.7f * S);
		DrawText(Label, bOn ? Dark : Dim, X * S + (W * S - TW) * 0.5f, Y * S + (H * S - TH) * 0.5f, Font, 0.7f * S);
		return bOn && bClick && MX >= X * S && MX <= (X + W) * S && MY >= Y * S && MY <= (Y + H) * S;
	};

	// Main menu: 3 save slots. The world is paused until a slot is chosen.
	if (Eco->IsMenuOpen())
	{
		static int32 AutoSlot = -1; // testy a snímky: -lunarslot=9 přeskočí menu (vlastní pozice, hráčovy 1-3 nechá být)
		if (AutoSlot < 0) { AutoSlot = 0; FParse::Value(FCommandLine::Get(), TEXT("lunarslot="), AutoSlot); }
		if (AutoSlot > 0) { Eco->PlaySlot(AutoSlot); AutoSlot = 0; UGameplayStatics::SetGamePaused(GetWorld(), false); PC->SetInputMode(FInputModeGameOnly()); return; }
		if (!UGameplayStatics::IsGamePaused(GetWorld()))
		{
			UGameplayStatics::SetGamePaused(GetWorld(), true);
			PC->bShowMouseCursor = true;
			FInputModeGameAndUI Mode;
			Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
			Mode.SetHideCursorDuringCapture(false);
			PC->SetInputMode(Mode);
		}
		DrawRect(FLinearColor(0.02f, 0.02f, 0.03f, 0.92f), 0, 0, Canvas->SizeX, Canvas->SizeY);
		const float X0 = FMath::Max(16.f, (Canvas->SizeX / S - 560.f) * 0.5f);
		Rect(Panel, X0, 110, 560, 460);
		Rect(Orange, X0, 110, 560, 5);
		Text(TEXT("LUNAR DUST CO."), X0 + 24, 130, Light, 1.4f);
		Text(TEXT("Vyber pozici ulo\u017een\u00ed (my\u0161 nebo kl\u00e1vesy 1-3)"), X0 + 24, 186, Dim, 0.65f);
		static const FKey Num[3] = { EKeys::One, EKeys::Two, EKeys::Three };
		for (int32 I = 0; I < 3; ++I)
		{
			const float Y = 225 + I * 105;
			const FString Info = Eco->GetSlotInfo(I + 1);
			Rect(Row, X0 + 24, Y, 512, 90);
			Text(FString::Printf(TEXT("POZICE %d"), I + 1), X0 + 40, Y + 12, Orange, 0.7f);
			Text(Info.IsEmpty() ? FString(TEXT("pr\u00e1zdn\u00e1")) : Info, X0 + 40, Y + 46, Info.IsEmpty() ? Dim : Light, 0.65f);
			if (Button(X0 + 290, Y + 25, 120, 40, FString::Printf(TEXT("%s [%d]"), Info.IsEmpty() ? TEXT("NOV\u00c1 HRA") : TEXT("HR\u00c1T"), I + 1), true, Orange) || PC->WasInputKeyJustPressed(Num[I]))
			{
				Eco->PlaySlot(I + 1);
				ArmedDelete = 0;
				UGameplayStatics::SetGamePaused(GetWorld(), false);
				PC->bShowMouseCursor = false;
				PC->SetInputMode(FInputModeGameOnly());
				return;
			}
			if (!Info.IsEmpty() && Button(X0 + 420, Y + 25, 104, 40, ArmedDelete == I + 1 ? TEXT("POTVRDIT?") : TEXT("SMAZAT"), true, Red))
			{
				if (ArmedDelete == I + 1) { Eco->DeleteSlot(I + 1); ArmedDelete = 0; }
				else { ArmedDelete = I + 1; }
			}
		}
		return;
	}
	// M: save and back to the main menu (reloads the level).
	if (!Eco->IsShopOpen() && PC->WasInputKeyJustPressed(EKeys::N)) // N: menu (M is the map camera)
	{
		Eco->SaveToSlot();
		UGameplayStatics::OpenLevel(GetWorld(), FName(*UGameplayStatics::GetCurrentLevelName(GetWorld(), true)));
		return;
	}

	const float W = Canvas->SizeX / S, MidX = W * 0.5f;
	const FLinearColor Gold(0.95f, 0.72f, 0.29f);
	const AMyProjectCharacter* Me0 = Cast<AMyProjectCharacter>(PC->GetPawn());
	ShownIncome = static_cast<float>(Eco->GetAverageIncome()); // measured: what was delivered and sold in the last minute
	auto TextW = [&](const FString& T, float Scale) { float TW = 0.f, TH = 0.f; GetTextSize(T, TW, TH, Font, Scale * S); return TW / S; };

	// Income (top left): measured average and what is being sucked right now
	Rect(Panel, 32, 32, 220, 70);
	Rect(Orange, 32, 32, 5, 70);
	Text(FString::Printf(TEXT("VYSAV\u00c1\u0160 %.2f kg/s"), Eco->GetVacFlow()), 50, 40, Eco->GetVacFlow() > 0.05 ? Gold : Dim, 0.7f);
	Text(FString::Printf(TEXT("\u00d8 p\u0159\u00edjem %.1f / s"), ShownIncome), 50, 70, Dim, 0.6f);
	FText EventMsg;
	if (Eco->GetActiveMessage(EventMsg)) { Text(EventMsg.ToString().Left(Eco->GetShownChars()), 52, 116, Orange, 0.8f); }

	// Compass (top centre): heading around the local up axis, north = world +X projected on the ground; marker for the base
	if (Me0 && Me0->GetPlanet())
	{
		const ALunarPlanet* Pl = Me0->GetPlanet();
		const FVector Pos = Me0->GetActorLocation(), Up = (Pos - Pl->Center()).GetSafeNormal();
		FVector North = FVector::ForwardVector - Up * FVector::DotProduct(FVector::ForwardVector, Up);
		if (North.SizeSquared() < 0.01) { North = FVector::RightVector - Up * FVector::DotProduct(FVector::RightVector, Up); }
		North.Normalize();
		const FVector East = FVector::CrossProduct(Up, North);
		auto Bearing = [&](const FVector& Dir) { return FMath::RadiansToDegrees(FMath::Atan2(FVector::DotProduct(Dir, East), FVector::DotProduct(Dir, North))); };
		const float Head = Bearing(Me0->GetActorForwardVector());
		const float CW = 520.f, CX = MidX, CY = 28.f;
		Rect(FLinearColor(0.11f, 0.11f, 0.13f, 0.85f), CX - CW * 0.5f, CY, CW, 34);
		for (int32 Deg = 0; Deg < 360; Deg += 5)
		{
			float D = FMath::UnwindDegrees(Deg - Head);
			if (FMath::Abs(D) > 90.f) { continue; }
			const float X = CX + D / 90.f * (CW * 0.5f - 10.f);
			const bool bMajor = Deg % 45 == 0, bMid = Deg % 15 == 0;
			Rect(bMajor ? Light : Dim, X - 1, CY + 34 - (bMajor ? 16 : bMid ? 11 : 6), 2, bMajor ? 16 : bMid ? 11 : 6);
			if (bMajor)
			{
				static const TCHAR* Card[8] = { TEXT("S"), TEXT("SV"), TEXT("V"), TEXT("JV"), TEXT("J"), TEXT("JZ"), TEXT("Z"), TEXT("SZ") }; // 0 = sever
				const FString L = Card[Deg / 45];
				Text(L, X - TextW(L, 0.55f) * 0.5f, CY + 2, Deg % 90 == 0 ? Light : Dim, 0.55f);
			}
		}
		const FVector ToBase = Pl->PoleTop() - Pos;
		if (ToBase.Size() > 3000.0)
		{
			const float D = FMath::UnwindDegrees(Bearing(ToBase.GetSafeNormal()) - Head);
			if (FMath::Abs(D) <= 90.f) { const float X = CX + D / 90.f * (CW * 0.5f - 10.f); Rect(Orange, X - 5, CY - 8, 10, 10); Text(TEXT("Z\u00c1KLADNA"), X - 30, CY - 26, Orange, 0.45f); }
		}
		Rect(Gold, CX - 2, CY - 4, 4, 10);
		// sector completion (top right): share of the sector you stand in, like the yellow-lined grid on the ground
		const int32 Sec = Pl->SectorAt(Pos);
		const float Frac = Pl->GetSectorFraction(Sec);
		Rect(Panel, W - 250, 32, 218, 84);
		Rect(Frac >= 1.f ? Green : Gold, W - 250, 32, 5, 84);
		Text(FString::Printf(TEXT("SEKTOR %d / %d"), Sec + 1, ALunarPlanet::NumSectors), W - 232, 40, Dim, 0.55f);
		Text(FString::Printf(TEXT("%.1f %%"), Frac * 100.f), W - 232, 58, Frac >= 1.f ? Green : Light, 1.2f);
		Text(Frac >= 1.f ? TEXT("HOTOVO") : TEXT("uklizeno"), W - 232, 92, Frac >= 1.f ? Green : Dim, 0.5f);
		Text(FString::Printf(TEXT("cel\u00fd M\u011bs\u00edc %.2f %%"), Pl->GetCleanedFraction() * 100.f), W - 140, 92, Dim, 0.45f);
		Text(FString::Printf(TEXT("hotov\u00e9 z\u00f3ny %d / %d"), Pl->GetDoneCount(), Pl->GetLiveSectors()), W - 140, 74, Dim, 0.45f);
	}

	// Tank (bottom left): the dust capacity fills as you vacuum
	const double InvCap = Eco->GetInventoryCapacity();
	const float InvFill = InvCap > 0.0 ? FMath::Clamp(Eco->GetInventory() / InvCap, 0.0, 1.0) : 0.f;
	{
		const float TX = 40.f, TY = 470.f, TW = 70.f, TH = 190.f;
		Rect(Border, TX + 10, TY - 10, TW - 20, 10);               // neck
		Rect(Border, TX, TY, TW, TH);                              // body
		Rect(Dark, TX + 4, TY + 4, TW - 8, TH - 8);
		Rect(InvFill >= 1.f ? Orange : FLinearColor(0.79f, 0.72f, 0.61f), TX + 4, TY + 4 + (TH - 8) * (1.f - InvFill), TW - 8, (TH - 8) * InvFill);
		for (int32 I = 1; I < 5; ++I) { Rect(Border, TX + TW - 18, TY + TH * I / 5.f, 14, 2); }
		Text(FString::Printf(TEXT("%.2f / %.0f kg"), Eco->GetInventory(), InvCap), TX + TW + 12, TY + TH - 26, InvFill >= 1.f ? Orange : Light, 0.8f);
		Text(Eco->bDriving ? (InvFill >= 1.f ? TEXT("Z\u00c1SOBN\u00cdK PLN\u00dd - ke kontejneru") : TEXT("Z\u00c1SOBN\u00cdK VOZIDLA")) : InvFill >= 1.f ? TEXT("PLN\u00c1 - vysyp ve stanici") : TEXT("PRACH"), TX + TW + 12, TY + TH - 48, InvFill >= 1.f ? Orange : Dim, 0.55f);
	}

	// Money (bottom right)
	{
		const FString M = FString::Printf(TEXT("%.0f"), Eco->GetCredits());
		const float MW = TextW(M, 1.5f);
		Rect(Gold, W - 70, 640, 40, 40);
		Rect(FLinearColor(0.75f, 0.52f, 0.12f), W - 64, 646, 28, 28);
		Text(TEXT("$"), W - 57, 650, Dark, 0.9f);
		Text(M, W - 80 - MW, 644, Gold, 1.5f);
	}

	// Controls (right side)
	{
		struct FKeyHint { const TCHAR* Key; const TCHAR* Label; };
		static const FKeyHint Hints[] = { { TEXT("LMB"), TEXT("Vysav\u00e1n\u00ed") }, { TEXT("E"), TEXT("Stanice") }, { TEXT("Tab"), TEXT("St\u00e1vat") }, { TEXT("X"), TEXT("Tanker") }, { TEXT("M"), TEXT("Mapa") } };
		float Y = 190.f;
		for (const FKeyHint& H : Hints)
		{
			const float KW = FMath::Max(34.f, TextW(H.Key, 0.6f) + 16.f);
			Text(H.Label, W - 40 - 50 - TextW(H.Label, 0.55f), Y + 6, Dim, 0.55f);
			Rect(Light, W - 40 - KW, Y, KW, 30);
			Text(H.Key, W - 40 - KW * 0.5f - TextW(H.Key, 0.6f) * 0.5f, Y + 4, Dark, 0.6f);
			Y += 38.f;
		}
	}

	// Day / night banner with base integrity (top centre, under the compass)
	for (ADayNightDirector* DN : TActorRange<ADayNightDirector>(GetWorld()))
	{
		const bool bNight = DN->IsNight();
		const int32 Sec = FMath::CeilToInt(DN->GetTimeLeft());
		const float HP = DN->GetMaxBaseHealth() > 0.f ? FMath::Clamp(DN->GetBaseHealth() / DN->GetMaxBaseHealth(), 0.f, 1.f) : 0.f;
		const float DX = MidX - 120.f, DY = 76.f;
		Rect(Panel, DX, DY, 240, 100);
		Rect(bNight ? Red : Orange, DX, DY, 240, 5);
		Text(FString::Printf(TEXT("%s %d"), bNight ? TEXT("NOC") : TEXT("DEN"), DN->GetDay()), DX + 16, DY + 10, bNight ? Red : Orange, 0.8f);
		Text(FString::Printf(TEXT("%d:%02d"), Sec / 60, Sec % 60), DX + 156, DY + 12, Light, 0.7f);
		Text(FString::Printf(TEXT("Z\u00c1KLADNA %.0f / %.0f"), DN->GetBaseHealth(), DN->GetMaxBaseHealth()), DX + 16, DY + 42, Dim, 0.55f);
		Rect(Border, DX + 16, DY + 66, 208, 8);
		Rect(HP > 0.5f ? Green : Red, DX + 16, DY + 66, 208 * HP, 8);
		if (bNight) { Text(FString::Printf(TEXT("nep\u0159\u00e1tel\u00e9: %d"), DN->GetEnemiesAlive()), DX + 16, DY + 80, Light, 0.5f); }
	}

	// Panel nástrojů na planetě (dole uprostřed)
	if (Eco->bPlanetTools && Eco->StationMenu == 0)
	{
		const float PX = Canvas->SizeX / S * 0.5f - 4 * 118.f;
		if (const AMyProjectCharacter* PMe = Cast<AMyProjectCharacter>(PC->GetPawn()))
		{
			if (PMe->IsBuilding())
			{
				const float BW = 6 * 118 + 12;
				Rect(Panel, PX, 600, BW, 30);
				Text(Eco->BuildItem == 4 ? FString::Printf(TEXT("Robot (%.0f kr): zami\u0159 na prachov\u00fd kontejner a klikni LMB   Q konec"), LunarRobot::Price) : FString(TEXT("LMB polo\u017eit (dr\u017e a t\u00e1hni)   R oto\u010dit   PMB zbourat   Q konec")), PX + 12, 607, Light, 0.5f);
				if (Eco->BuildCount > 0) // součet ceny nad ukazatelem
				{
					const FString Info = FString::Printf(TEXT("%d ks = %.0f kr%s"), Eco->BuildCount, Eco->BuildCost, Eco->BuildNote.IsEmpty() ? TEXT("") : *(FString(TEXT("  -  ")) + Eco->BuildNote));
					Rect(Panel, PX, 560, BW, 34);
					Text(Info, PX + 12, 567, Eco->bBuildOk ? Green : Red, 0.7f);
				}
			}
			else if (PMe->IsCarrying()) { Rect(Panel, PX, 600, 6 * 118 + 12 + 236, 30); Text(TEXT("Tanker (a\u017e 5 kg) v n\u00e1ru\u010di: LMB polo\u017e\u00ed na p\u00e1s, X schov\u00e1"), PX + 12, 607, Light, 0.5f); }
		}
		const AMyProjectCharacter* HMe = Cast<AMyProjectCharacter>(PC->GetPawn());
		if (HMe && HMe->IsDriving()) // ve vozidle: ovládání místo nástrojů
		{
			Rect(Panel, PX, 646, 6 * 118 + 12, 34);
			Rect(Orange, PX, 646, 5, 34);
			Text(FString::Printf(TEXT("%s   W/S jízda   A/D zatáčení   LMB sání   E u kontejneru vysypat, jinde vystoupit"), LunarVehicles::Defs[0].Name), PX + 14, 654, Light, 0.5f);
		}
		else
		{
			for (int32 I = 0; I < 2; ++I) // jen dva nástroje u sebe (slot 1 a 2)
			{
				const int32 T = Eco->Slots[I];
				const bool bOn = T >= 0 && Eco->ActiveTool == T && HMe && HMe->GetTool() == 0;
				Rect(bOn ? Orange : Panel, PX + 236 + I * 248, 646, 240, 34);
				Text(FString::Printf(TEXT("%d  %s"), I + 1, T >= 0 ? LunarTools::Defs[T].Name : TEXT("(pr\u00e1zdn\u00fd)")), PX + 236 + I * 248 + 12, 654, bOn ? Dark : (T >= 0 ? Light : FLinearColor(0.4f, 0.4f, 0.43f)), 0.55f);
			}
		}
	}

	// Tool bar / build mode (bottom centre)
	if (const AMyProjectCharacter* Me = Cast<AMyProjectCharacter>(PC->GetPawn()); Me && !Eco->IsShopOpen() && !Eco->bPlanetTools)
	{
		const float BX = Canvas->SizeX / S * 0.5f;
		// hotbar: 3 tools and 3 buildable items (count = how many are in the inventory)
		static const TCHAR* Names[6] = { TEXT("1 Vysava\u010d"), TEXT("2 Vrt\u00e1k"), TEXT("3 P\u00e1lka"), TEXT("4 P\u00e1s"), TEXT("5 Tov\u00e1rna"), TEXT("6 Prodej") };
		const float X0 = BX - 3 * 112.f;
		if (Me->IsBuilding())
		{
			const EFab T = static_cast<EFab>(Me->GetBuildType());
			const FString Line = FString::Printf(TEXT("%s: R oto\u010dit  LMB postavit  PMB zbourat  B koupit za %.0f kr (Shift = 10)  |  G propojit termin\u00e1l s p\u00e1sem"), *ALunarFactory::NameOf(T).ToString(), ALunarFactory::Cost(T));
			Rect(Panel, BX - 380, 600, 760, 34);
			Rect(Blue, BX - 380, 600, 760, 4);
			Text(Line, BX - 368, 612, Light, 0.55f);
		}
		for (int32 I = 0; I < 6; ++I)
		{
			const bool bOn = Me->GetTool() == I;
			const FString Label = I >= 3 ? FString::Printf(TEXT("%s x%d"), Names[I], Eco->GetStock(I - 2)) : FString(Names[I]);
			Rect(bOn ? Orange : Panel, X0 + I * 112, 646, 104, 34);
			Text(Label, X0 + I * 112 + 10, 654, bOn ? Dark : Light, 0.6f);
		}
	}

	// Inventory (I): tools, resources, buyable items and automation at a glance.
	if (!Eco->IsMenuOpen() && !Eco->IsShopOpen() && PC->WasInputKeyJustPressed(EKeys::I)) { bInventory = !bInventory; }
	if (bInventory && !Eco->IsMenuOpen() && !Eco->IsShopOpen())
	{
		const AMyProjectCharacter* Me = Cast<AMyProjectCharacter>(PC->GetPawn());
		const float PX = 340.f, PY = 100.f, PW = 600.f, PH = 500.f;
		Rect(Panel, PX, PY, PW, PH);
		Rect(Orange, PX, PY, PW, 5);
		Text(TEXT("INVENT\u00c1\u0158"), PX + 20, PY + 16, Orange, 0.9f);
		Text(TEXT("I zav\u0159\u00edt"), PX + PW - 100, PY + 22, Dim, 0.5f);
		// tools
		Text(TEXT("N\u00c1STROJE"), PX + 20, PY + 62, Dim, 0.55f);
		static const TCHAR* ToolNames[3] = { TEXT("1 Vysava\u010d"), TEXT("2 Vrt\u00e1k"), TEXT("3 P\u00e1lka") };
		static const TCHAR* ToolInfo[3] = { TEXT("LMB sac\u00ed prach"), TEXT("Q / LMB kope"), TEXT("LMB \u00fader") };
		const bool bDrill = Eco->GetLevel(FName(TEXT("drill"))) > 0;
		for (int32 I = 0; I < 3; ++I)
		{
			const bool bHave = I != 1 || bDrill;
			const float X = PX + 20 + I * 190;
			Rect(Me && Me->GetTool() == I ? Orange : Row, X, PY + 84, 180, 56);
			Text(ToolNames[I], X + 10, PY + 92, Me && Me->GetTool() == I ? Dark : (bHave ? Light : Dim), 0.65f);
			Text(bHave ? FString(ToolInfo[I]) : FString(TEXT("zamknuto (obchod)")), X + 10, PY + 116, Me && Me->GetTool() == I ? Dark : Dim, 0.45f);
		}
		// resources
		Text(TEXT("SUROVINY"), PX + 20, PY + 158, Dim, 0.55f);
		Text(FString::Printf(TEXT("Prach v kapse: %.0f / %.0f   (F prodat u dep\u00e1 nebo termin\u00e1lu)"), Eco->GetInventory(), Eco->GetInventoryCapacity()), PX + 20, PY + 180, Light, 0.55f);
		Text(FString::Printf(TEXT("Kredity: %.0f      P\u0159\u00edjem: %.1f / s      Dod\u00e1no prachu: %.0f"), Eco->GetCredits(), Eco->GetAverageIncome(), Eco->GetDeliveredDust()), PX + 20, PY + 204, Light, 0.55f);
		// buyable items
		Text(TEXT("P\u0158EDM\u011aTY (kup kl\u00e1vesou B s p\u0159edm\u011btem v ruce)"), PX + 20, PY + 244, Dim, 0.55f);
		int32 Built[4] = { 0, 0, 0, 0 };
		for (ALunarFactory* F : TActorRange<ALunarFactory>(GetWorld())) { for (const TPair<FIntPoint, FFabCell>& P : F->GetCells()) { ++Built[static_cast<int32>(P.Value.Type) & 3]; } }
		static const TCHAR* ItemNames[3] = { TEXT("4 P\u00e1s"), TEXT("5 Tov\u00e1rna"), TEXT("6 Prodej") };
		for (int32 I = 0; I < 3; ++I)
		{
			const float X = PX + 20 + I * 190;
			const EFab T = static_cast<EFab>(I + 1);
			Rect(Me && Me->GetTool() == I + 3 ? Orange : Row, X, PY + 266, 180, 76);
			const FLinearColor C = Me && Me->GetTool() == I + 3 ? Dark : Light;
			Text(ItemNames[I], X + 10, PY + 274, C, 0.65f);
			Text(FString::Printf(TEXT("v invent\u00e1\u0159i: %d"), Eco->GetStock(I + 1)), X + 10, PY + 298, C, 0.5f);
			Text(FString::Printf(TEXT("postaveno: %d   cena %.0f kr"), Built[I + 1], ALunarFactory::Cost(T)), X + 10, PY + 318, Me && Me->GetTool() == I + 3 ? Dark : Dim, 0.42f);
		}
		// automation
		Text(TEXT("AUTOMATIZACE"), PX + 20, PY + 360, Dim, 0.55f);
		int32 Drones = 0, Robots = 0, Terms = 0, Assigned = 0;
		for (AAutomationUnit* U : TActorRange<AAutomationUnit>(GetWorld())) { if (U->IsGround()) { ++Robots; } else { ++Drones; } }
		for (ADroneTerminal* DT : TActorRange<ADroneTerminal>(GetWorld())) { ++Terms; Assigned += DT->AssignedDrones; }
		Text(FString::Printf(TEXT("Drony: %d   Roboti: %d   P\u0159i\u0159azeno termin\u00e1l\u016fm: %d   Termin\u00e1ly: %d"), Drones, Robots, Assigned, Terms), PX + 20, PY + 382, Light, 0.55f);
		Text(TEXT("Termin\u00e1l: T postavit (500 kr), E/R dron +1/-1, G propojit s p\u00e1sem"), PX + 20, PY + 406, Dim, 0.5f);
		Text(TEXT("P\u00e1s z termin\u00e1lu -> tov\u00e1rna (50 prachu = cihla za 100 kr) -> prodejn\u00ed plo\u0161ina"), PX + 20, PY + 430, Dim, 0.5f);
		Text(TEXT("Hotbar: kl\u00e1vesy 1-6 nebo kole\u010dko my\u0161i"), PX + 20, PY + 462, Dim, 0.5f);
	}

	// Crosshair (blaster)
	if (!Eco->IsShopOpen())
	{
		const float CX = Canvas->SizeX * 0.5f, CY = Canvas->SizeY * 0.5f;
		const FLinearColor Cross(0.91f, 0.91f, 0.93f, 0.8f);
		DrawRect(Cross, CX - 12, CY - 1, 8, 2);
		DrawRect(Cross, CX + 4, CY - 1, 8, 2);
		DrawRect(Cross, CX - 1, CY - 12, 2, 8);
		DrawRect(Cross, CX - 1, CY + 4, 2, 8);
	}

	// Popisky stanic a základny ve světě (místo TextRender, který neumí české znaky): velikost podle vzdálenosti, schované za zdí
	if (Eco->StationMenu == 0 && PC->PlayerCameraManager)
	{
		const FVector Cam = PC->PlayerCameraManager->GetCameraLocation();
		const float Focal = Canvas->SizeX * 0.5f / FMath::Tan(FMath::DegreesToRadians(PC->PlayerCameraManager->GetFOVAngle() * 0.5f));
		float W0 = 0.f, H0 = 1.f;
		GetTextSize(TEXT("ÁŘy"), W0, H0, Font, 1.f);
		auto Label = [&](const FVector& Wp, const FString& Str, const FLinearColor& C, float Size, const AActor* Skip)
		{
			const float Dist = FVector::Dist(Cam, Wp);
			const float Scale = Size / FMath::Max(Dist, 1.f) * Focal / H0;
			if (Dist > 3000.f || Scale < 0.3f) { return; }
			const FVector P = Project(Wp);
			if (P.Z <= 0.f) { return; }
			FHitResult Hit;
			FCollisionQueryParams Q(SCENE_QUERY_STAT(LabelSight), false, Skip); // budova svým zdem nápis zakryje
			Q.AddIgnoredActor(PC->GetPawn());
			if (GetWorld()->LineTraceSingleByChannel(Hit, Cam, Wp, ECC_Visibility, Q) && Hit.Distance < Dist - 25.f) { return; }
			const float Sc = FMath::Min(Scale, 3.f);
			float TW = 0.f, TH = 0.f;
			GetTextSize(Str, TW, TH, Font, Sc);
			DrawText(Str, FLinearColor(0.f, 0.f, 0.f, 0.85f), P.X - TW * 0.5f + 2.f, P.Y - TH * 0.5f + 2.f, Font, Sc);
			DrawText(Str, C, P.X - TW * 0.5f, P.Y - TH * 0.5f, Font, Sc);
		};
		for (ALunarStation* St : TActorRange<ALunarStation>(GetWorld()))
		{
			for (const ALunarStation::FLabel& L : St->Labels) { Label(St->GetActorTransform().TransformPosition(L.Local), L.S, L.C, L.Size, St->Kind == 3 ? nullptr : St); }
		}
		for (const ALunarBelts* Bl : TActorRange<ALunarBelts>(GetWorld())) // kontejnery: kolik prachu je uvnitř
		{
			TArray<TPair<FVector, FString>> Ls;
			Bl->ContainerLabels(Ls);
			for (const TPair<FVector, FString>& L : Ls) { Label(L.Key, L.Value, FLinearColor(1.f, 0.6f, 0.2f), 14.f, Bl); }
		}
	}

	// Konec hry: celý Měsíc je uklizený (poslední zóna). Enter = hrát dál.
	if (Eco->bShowEnd)
	{
		const float EW = 620.f, EX = MidX - EW * 0.5f, EY = 170.f;
		Rect(FLinearColor(0.f, 0.f, 0.f, 0.6f), 0, 0, W, Canvas->SizeY / S);
		Rect(Panel, EX, EY, EW, 330);
		Rect(Green, EX, EY, EW, 6);
		Text(TEXT("M\u011aS\u00cdC JE UKLIZEN\u00dd!"), EX + 40, EY + 34, Green, 1.6f);
		int32 Zones = 0;
		for (const ALunarPlanet* Pl : TActorRange<ALunarPlanet>(GetWorld())) { Zones = Pl->GetLiveSectors(); break; }
		Text(FString::Printf(TEXT("Uklidil jsi v\u0161ech %d z\u00f3n. Lunar Dust Co. d\u011bkuje."), Zones), EX + 40, EY + 120, Light, 0.7f);
		Text(FString::Printf(TEXT("Kredity: %.0f kr"), Eco->GetCredits()), EX + 40, EY + 160, Gold, 0.8f);
		Text(FString::Printf(TEXT("Prodan\u00fd prach: %.0f kg"), Eco->GetDeliveredDust()), EX + 40, EY + 200, Light, 0.65f);
		Text(TEXT("Konec hry.   [Enter] hr\u00e1t d\u00e1l"), EX + 40, EY + 270, Dim, 0.65f);
		if (PC->WasInputKeyJustPressed(EKeys::Enter)) { Eco->bShowEnd = false; }
	}

	for (ADustDepot* D : TActorRange<ADustDepot>(GetWorld()))
	{
		const FVector P = Project(D->GetActorLocation() + FVector(0, 0, 160));
		if (P.Z > 0.f && !Eco->bPlanetTools) { DrawText(FString::Printf(TEXT("Dep\u00f3 [F] prodat prach - dod\u00e1no %d"), D->Delivered), Light, P.X, P.Y, Font, 0.7f * S); }
	}

	for (ADroneTerminal* DT : TActorRange<ADroneTerminal>(GetWorld()))
	{
		const FVector P = Project(DT->GetActorLocation() + FVector(0, 0, 190));
		if (P.Z > 0.f && PC->GetPawn() && FVector::Dist(DT->GetActorLocation(), PC->GetPawn()->GetActorLocation()) < 2000.f)
		{
			DrawText(FString::Printf(TEXT("Termin\u00e1l: dron\u016f %d [E +1 / R -1], prod\u00e1no %.0f [F], [G] p\u00e1s"), DT->AssignedDrones, DT->Sold), Light, P.X - 120.f * S, P.Y, Font, 0.6f * S);
		}
	}

	// Prompts: [E] at quest givers, [Q] at the drill patch (only once the drill is bought).
	if (const APawn* Pawn = PC->GetPawn())
	{
		for (AQuestGiver* G : TActorRange<AQuestGiver>(GetWorld()))
		{
			const FVector P = Project(G->GetActorLocation() + FVector(0, 0, 150));
			if (P.Z > 0.f && FVector::Dist(G->GetActorLocation(), Pawn->GetActorLocation()) < 350.f) { DrawText(TEXT("[E] mluvit"), Orange, P.X - 40.f * S, P.Y, Font, 0.7f * S); }
		}
	}

	// Stanice na základně: nákup nástrojů (1) a vylepšení (2)
	if (Eco->StationMenu != 0)
	{
		const float SW = Canvas->SizeX / S, SX = FMath::Max(16.f, (SW - 928.f) * 0.5f);
		const bool bBuyMenu = Eco->StationMenu == 1, bBuildMenu = Eco->StationMenu == 3, bGarage = Eco->StationMenu == 4;
		const FLinearColor Coin(0.95f, 0.75f, 0.2f);
		auto StHit = [&](float X, float Y, float Wd, float H) { return bClick && MX >= X * S && MX <= (X + Wd) * S && MY >= Y * S && MY <= (Y + H) * S; };
		auto Wrap = [&](const FString& T, float X, float Y, int32 Cols)
		{
			TArray<FString> Ws; T.ParseIntoArray(Ws, TEXT(" "));
			FString Ln; float Yy = Y;
			for (const FString& Wd : Ws) { if (Ln.Len() + Wd.Len() > Cols) { Text(Ln, X, Yy, Dim, 0.5f); Yy += 22.f; Ln.Reset(); } Ln += Wd + TEXT(" "); }
			Text(Ln, X, Yy, Dim, 0.5f);
		};
		Rect(Panel, SX, 32, 928, 656);
		Text(bGarage ? TEXT("GAR\u00c1\u017d") : bBuildMenu ? TEXT("ST\u00c1VAT") : bBuyMenu ? TEXT("N\u00c1STROJE - N\u00c1KUP") : TEXT("VYLEP\u0160EN\u00cd N\u00c1STROJ\u016e"), SX + 24, 42, Light, 0.9f);
		{
			const FString Cs = FString::Printf(TEXT("%.0f"), Eco->GetCredits());
			Rect(Coin, SX + 440, 46, 30, 30);
			Text(TEXT("$"), SX + 449, 49, Dark, 0.7f);
			Text(Cs, SX + 480, 49, Coin, 0.9f);
		}
		if (Button(SX + 760, 36, 150, 40, TEXT("ZAV\u0158\u00cdT [Backspace]"), true, Orange) || PC->WasInputKeyJustPressed(EKeys::BackSpace))
		{
			LunarStationUi::Close(Eco, PC);
			return;
		}
		const int32 Cols = bBuyMenu || bBuildMenu ? 3 : 1;
		if (PC->WasInputKeyJustPressed(EKeys::Right) || PC->WasInputKeyJustPressed(EKeys::D)) { StSel += 1; }
		if (PC->WasInputKeyJustPressed(EKeys::Left) || PC->WasInputKeyJustPressed(EKeys::A)) { StSel -= 1; }
		if (PC->WasInputKeyJustPressed(EKeys::Down) || PC->WasInputKeyJustPressed(EKeys::S)) { StSel += Cols; }
		if (PC->WasInputKeyJustPressed(EKeys::Up) || PC->WasInputKeyJustPressed(EKeys::W)) { StSel -= Cols; }
		StSel = FMath::Clamp(StSel, 0, bBuildMenu || bGarage ? 3 : bBuyMenu ? LunarTools::Count - 1 : LunarTools::Count); // v menu vylepšení je poslední řádek celková kapacita
		const bool bEnter = PC->WasInputKeyJustPressed(EKeys::Enter);
		float LX = SX + 24;
		if (bBuildMenu) // složka Stavět: pás, lis, kontejner, robot; po kliknutí se menu zavře a ve světě se objeví zelený náhled
		{
			const float Prices[4] = { static_cast<float>(BeltPrice), static_cast<float>(PressPrice), static_cast<float>(ContainerPrice), static_cast<float>(LunarRobot::Price) };
			static const TCHAR* const Names[4] = { TEXT("Pás"), TEXT("Lis"), TEXT("Kontejner"), TEXT("Robot") };
			bool bBuild = false;
			for (int32 I = 0; I < 4; ++I)
			{
				const float TX = SX + 24 + (I % 3) * 208, TY = 100 + (I / 3) * 190;
				if (StHit(TX, TY, 196, 176)) { StSel = I; bBuild = true; }
				if (StSel == I) { Rect(Orange, TX - 3, TY - 3, 202, 182); }
				Rect(Row, TX, TY, 196, 176);
				Rect(Border, TX + 14, TY + 8, 168, 4);
				if (I == 0)
				{
					Rect(FLinearColor(0.35f, 0.38f, 0.45f), TX + 18, TY + 52, 160, 26);   // pás
					Rect(FLinearColor(0.1f, 0.1f, 0.12f), TX + 18, TY + 60, 160, 10);
				}
				else if (I == 1)
				{
					Rect(FLinearColor(0.2f, 0.35f, 0.8f), TX + 48, TY + 36, 100, 56);     // lis: modrý blok s komínem
					Rect(FLinearColor(0.35f, 0.38f, 0.45f), TX + 120, TY + 20, 14, 22);
				}
				else if (I == 2)
				{
					Rect(FLinearColor(0.32f, 0.34f, 0.38f), TX + 72, TY + 70, 52, 22);     // kontejner: železný sokl, sklo s prachem
					Rect(FLinearColor(0.55f, 0.8f, 1.f, 0.5f), TX + 76, TY + 22, 44, 48);
					Rect(LunarVisual::Dust, TX + 78, TY + 46, 40, 24);
				}
				else
				{
					Rect(FLinearColor(0.85f, 0.85f, 0.88f), TX + 70, TY + 44, 56, 34);    // robot
					Rect(FLinearColor(0.1f, 0.1f, 0.12f), TX + 66, TY + 74, 64, 12);
					Rect(FLinearColor(0.2f, 1.f, 0.35f), TX + 92, TY + 34, 12, 10);
				}
				Text(Names[I], TX + 14, TY + 98, Light, 0.65f);
				Rect(Eco->GetCredits() >= Prices[I] ? Coin : FLinearColor(0.45f, 0.45f, 0.48f), TX + 14, TY + 134, 168, 30);
				Text(I == 0 ? FString::Printf(TEXT("%.0f kr / kus"), Prices[I]) : FString::Printf(TEXT("%.0f kr"), Prices[I]), TX + 26, TY + 139, Dark, 0.6f);
			}
			const float DX = SX + 664;
			Rect(Row, DX, 100, 240, 520);
			Text(StSel == 1 ? TEXT("Lis na cihly") : Names[StSel], DX + 16, 112, Light, 0.85f);
			if (StSel == 0)
			{
				Wrap(TEXT("Doprava tankerů do stanice. Kliknutím položíš jeden kus, táhnutím celý průběh se zatáčkami. Boční pás se zasune do hlavního."), DX + 16, 150, 22);
				Text(FString::Printf(TEXT("Cena     %.0f kr / kus"), BeltPrice), DX + 16, 300, Light, 0.55f);
				Text(TEXT("Délka   1 m"), DX + 16, 330, Light, 0.55f);
			}
			else if (StSel == 1)
			{
				Wrap(TEXT("Vložíš ho do pásu: tanker v něm stráví pár vteřin a vyjede jako cihla. Stanice cihlu vykoupí za dvojnásobek."), DX + 16, 150, 22);
				Text(FString::Printf(TEXT("Cena     %.0f kr"), PressPrice), DX + 16, 300, Light, 0.55f);
				Text(FString::Printf(TEXT("Tempo    %.0f s / tanker"), PressTimeS), DX + 16, 330, Light, 0.55f);
				Text(FString::Printf(TEXT("Výkup   x%.0f"), BrickMult), DX + 16, 360, Light, 0.55f);
			}
			else if (StSel == 2)
			{
				Wrap(TEXT("Sběrné místo daleko od základny. Vysyp do něj prach (E), vozidlo i roboti taky. Když z něj vede pás, posílá po něm tankery po 5 kg do základny."), DX + 16, 150, 22);
				Text(FString::Printf(TEXT("Cena     %.0f kr"), ContainerPrice), DX + 16, 330, Light, 0.55f);
				Text(FString::Printf(TEXT("Objem    %.0f kg"), ContainerCap), DX + 16, 360, Light, 0.55f);
			}
			else
			{
				Wrap(TEXT("Uklízí sám kolem jednoho kontejneru (spirála do 30 m) a plný se vrací vysypat. Po koupi zamiř na kontejner a klikni."), DX + 16, 150, 22);
				Text(FString::Printf(TEXT("Cena     %.0f kr"), LunarRobot::Price), DX + 16, 330, Light, 0.55f);
				Text(FString::Printf(TEXT("Zásobník %.0f kg"), LunarRobot::Cap), DX + 16, 360, Light, 0.55f);
				int32 NRob = 0;
				for (const ALunarRobots* Rb : TActorRange<ALunarRobots>(GetWorld())) { NRob = Rb->Count(); break; }
				Text(FString::Printf(TEXT("Máš      %d"), NRob), DX + 16, 390, Light, 0.55f);
			}
			if (Button(DX + 16, 560, 208, 44, TEXT("STAVĚT"), true, Orange) || bBuild || bEnter)
			{
				Eco->BuildItem = StSel + 1;
				LunarStationUi::Close(Eco, PC);
				return;
			}
			Text(TEXT("Klik = stavět    Šipky = vybrat    Enter = stavět    Tab = zavřít"), SX + 24, 640, Dim, 0.5f);
		}
		else if (bGarage) // garáž: vozidlo vlevo nahoře, tři vylepšení pod ním, detail vpravo
		{
			const FLunarVehicleDef& V = LunarVehicles::Defs[0];
			for (int32 I = 0; I <= LunarVehicles::Ups; ++I)
			{
				const float RY = I == 0 ? 100.f : 220.f + (I - 1) * 84.f, RH = I == 0 ? 108.f : 76.f;
				if (StHit(LX, RY, 620, RH)) { StSel = I; }
				if (StSel == I) { Rect(Orange, LX - 3, RY - 3, 626, RH + 6); }
				Rect(Row, LX, RY, 620, RH);
				if (I == 0)
				{
					Rect(FLinearColor(1.f, 0.38f, 0.04f), LX + 18, RY + 40, 90, 34);         // zametač z boku
					Rect(FLinearColor(0.85f, 0.86f, 0.9f), LX + 60, RY + 22, 40, 22);
					Rect(FLinearColor(0.1f, 0.1f, 0.12f), LX + 22, RY + 72, 16, 16); Rect(FLinearColor(0.1f, 0.1f, 0.12f), LX + 86, RY + 72, 16, 16);
					Text(V.Name, LX + 130, RY + 20, Light, 0.8f);
					Text(Eco->bVehicleOwned ? FString(TEXT("VLASTNÍŠ - parkuje před garáží")) : FString::Printf(TEXT("%d kr"), V.Price), LX + 130, RY + 62, Eco->bVehicleOwned ? Green : Coin, 0.65f);
					continue;
				}
				const int32 U = I - 1, L = Eco->VehLevel[U];
				Text(LunarVehicles::UpName[U], LX + 16, RY + 22, Eco->bVehicleOwned ? Light : Dim, 0.75f);
				for (int32 K = 0; K < LunarVehicles::MaxLevel; ++K) { Rect(L > K ? Green : Border, LX + 260 + K * 30, RY + 26, 22, 22); }
				Text(!Eco->bVehicleOwned ? FString(TEXT("-")) : L >= LunarVehicles::MaxLevel ? FString(TEXT("MAX")) : FString::Printf(TEXT("%d kr"), LunarVehicles::UpCost(U, L)), LX + 440, RY + 24, Coin, 0.7f);
			}
			const float DX = SX + 664;
			Rect(Row, DX, 100, 240, 520);
			if (StSel == 0)
			{
				const bool bCan = !Eco->bVehicleOwned && Eco->GetCredits() >= V.Price;
				Text(V.Name, DX + 16, 112, Light, 0.75f);
				Wrap(V.Desc, DX + 16, 150, 22);
				Text(FString::Printf(TEXT("Zásobník %.0f kg"), Eco->VehicleCapacity()), DX + 16, 300, Light, 0.55f);
				Text(FString::Printf(TEXT("Rychlost  %.0f km/h"), LunarVehicles::Speed(Eco->VehLevel[1]) * 0.036f), DX + 16, 330, Light, 0.55f);
				Text(FString::Printf(TEXT("Sání     %.0f cm"), LunarVehicles::Width(Eco->VehLevel[2])), DX + 16, 360, Light, 0.55f);
				if (Button(DX + 16, 560, 208, 44, Eco->bVehicleOwned ? TEXT("VLASTNÍŠ") : FString::Printf(TEXT("KOUPIT  %d kr"), V.Price), bCan, Orange) || (bCan && bEnter))
				{
					if (Eco->BuyVehicle()) { Eco->ShowMessage(FText::FromString(FString::Printf(TEXT("Koupeno: %s. Čeká před garáží, nasedneš klávesou E."), V.Name)), 5.f); }
				}
			}
			else
			{
				const int32 U = StSel - 1, L = Eco->VehLevel[U];
				const bool bMax = L >= LunarVehicles::MaxLevel, bCan = Eco->bVehicleOwned && !bMax && Eco->GetCredits() >= LunarVehicles::UpCost(U, L);
				Text(LunarVehicles::UpName[U], DX + 16, 112, Light, 0.75f);
				Wrap(LunarVehicles::UpDesc[U], DX + 16, 150, 22);
				const FString Now = U == 0 ? FString::Printf(TEXT("%.0f kg"), LunarVehicles::Capacity(L)) : U == 1 ? FString::Printf(TEXT("%.0f km/h"), LunarVehicles::Speed(L) * 0.036f) : FString::Printf(TEXT("%.0f cm"), LunarVehicles::Width(L));
				const FString Nxt = bMax ? FString(TEXT("-")) : U == 0 ? FString::Printf(TEXT("%.0f kg"), LunarVehicles::Capacity(L + 1)) : U == 1 ? FString::Printf(TEXT("%.0f km/h"), LunarVehicles::Speed(L + 1) * 0.036f) : FString::Printf(TEXT("%.0f cm"), LunarVehicles::Width(L + 1));
				Text(FString::Printf(TEXT("Úroveň   %d / %d"), L, LunarVehicles::MaxLevel), DX + 16, 250, Light, 0.6f);
				Text(TEXT("Teď      ") + Now, DX + 16, 285, Light, 0.6f);
				Text(TEXT("Další    ") + Nxt, DX + 16, 320, Green, 0.6f);
				Text(bMax ? FString(TEXT("Cena     -")) : FString::Printf(TEXT("Cena     %d kr"), LunarVehicles::UpCost(U, L)), DX + 16, 355, Coin, 0.6f);
				if (!Eco->bVehicleOwned) { Text(TEXT("Nejdřív kup vozidlo."), DX + 16, 400, Red, 0.5f); }
				if (Button(DX + 16, 560, 208, 44, TEXT("NAINSTALOVAT"), bCan, Orange) || (bCan && bEnter))
				{
					if (Eco->UpgradeVehicle(U)) { Eco->ShowMessage(FText::FromString(FString::Printf(TEXT("%s: úroveň %d"), LunarVehicles::UpName[U], Eco->VehLevel[U])), 3.f); }
				}
			}
			Text(TEXT("Klik = vybrat    Enter = koupit    Backspace = zavřít"), SX + 24, 640, Dim, 0.5f);
		}
		else 		if (bBuyMenu) // nástěnka: 3 x 2 dlaždice s cenovkami
		{
			for (int32 I = 0; I < LunarTools::Count; ++I)
			{
				const FLunarToolDef& D = LunarTools::Defs[I];
				const float TX = SX + 24 + (I % 3) * 208, TY = 100 + (I / 3) * 190;
				if (StHit(TX, TY, 196, 176)) { StSel = I; }
				if (StSel == I) { Rect(Orange, TX - 3, TY - 3, 202, 182); }
				Rect(Row, TX, TY, 196, 176);
				Rect(Border, TX + 14, TY + 8, 168, 4);                                                                   // háček nástěnky
				Rect(FLinearColor(0.9f - I * 0.1f, 0.5f, 0.1f + I * 0.15f), TX + 98 - (D.Width / 150.f * 160.f) * 0.5f, TY + 52, D.Width / 150.f * 160.f, 16 + I * 2); // obrys nástroje
				Text(D.Name, TX + 14, TY + 98, Light, 0.65f);
				const bool bOwn = Eco->ToolOwned[I];
				Rect(bOwn ? Green : (Eco->GetCredits() >= D.Price ? Coin : FLinearColor(0.45f, 0.45f, 0.48f)), TX + 14, TY + 134, 168, 30); // cenovka
				Text(Eco->Slots[0] == I ? FString(TEXT("SLOT 1")) : Eco->Slots[1] == I ? FString(TEXT("SLOT 2")) : bOwn ? FString(TEXT("VE STANICI")) : FString::Printf(TEXT("%d kr"), D.Price), TX + 26, TY + 139, Dark, 0.6f);
			}
			const FLunarToolDef& D = LunarTools::Defs[StSel];
			const float DX = SX + 664;
			Rect(Row, DX, 100, 240, 520);
			Text(D.Name, DX + 16, 112, Light, 0.85f);
			Wrap(D.Desc, DX + 16, 150, 22);
			Text(FString::Printf(TEXT("\u0160\u00ed\u0159ka     %.0f cm"), D.Width), DX + 16, 270, Light, 0.55f);
			Text(FString::Printf(TEXT("Dosah     %.1f m"), D.Reach / 100.f), DX + 16, 300, Light, 0.55f);
			Text(FString::Printf(TEXT("Kontejner %.0f kg (a\u017e %.0f kg)"), Eco->ToolCapacity(StSel), LunarTools::Capacity(StSel, LunarTools::MaxLevel) * Eco->CapMult()), DX + 16, 330, Light, 0.55f);
			Text(TEXT("Kde: kdekoliv na Měsíci"), DX + 16, 360, Dim, 0.5f);
			const bool bOwn = Eco->ToolOwned[StSel], bCan = !bOwn && Eco->GetCredits() >= D.Price;
			if (bOwn) // u sebe jsou jen dva nástroje: vlastněný nástroj se dá dát do slotu 1 nebo 2
			{
				Wrap(TEXT("U sebe m\u00e1\u0161 jen dva n\u00e1stroje. Ostatn\u00ed z\u016fst\u00e1vaj\u00ed tady ve stanici."), DX + 16, 400, 22);
				for (int32 K = 0; K < 2; ++K)
				{
					const bool bIn = Eco->Slots[K] == StSel;
					if (Button(DX + 16, 500 + K * 60, 208, 44, bIn ? FString::Printf(TEXT("JE VE SLOTU %d"), K + 1) : FString::Printf(TEXT("DO SLOTU %d"), K + 1), !bIn, Orange))
					{
						Eco->AssignSlot(K, StSel);
						Eco->ShowMessage(FText::FromString(FString::Printf(TEXT("%s je ve slotu %d (kl\u00e1vesa %d)."), D.Name, K + 1, K + 1)), 3.f);
					}
				}
			}
			else if (Button(DX + 16, 560, 208, 44, FString::Printf(TEXT("KOUPIT  %d kr"), D.Price), bCan, Orange) || (bCan && bEnter))
			{
				if (Eco->BuyTool(StSel)) { Eco->ShowMessage(FText::FromString(FString::Printf(TEXT("Koupeno: %s (je ve slotu 2, kl\u00e1vesa 2)"), D.Name)), 4.f); }
			}
			Text(TEXT("Klik = vybrat    Enter = koupit    Backspace = zav\u0159\u00edt"), SX + 24, 640, Dim, 0.5f);
		}
		else // vylepšování: seznam se třemi puntíky a detail
		{
			for (int32 I = 0; I <= LunarTools::Count; ++I) // posledním řádkem je celkový upgrade kapacity
			{
				const float RY = 100 + I * 72.f;
				const bool bCap = I == LunarTools::Count;
				if (StHit(LX, RY, 620, 64)) { StSel = I; }
				if (StSel == I) { Rect(Orange, LX - 3, RY - 3, 626, 70); }
				Rect(Row, LX, RY, 620, 64);
				if (bCap)
				{
					const bool bMaxC = Eco->CapLevel >= LunarTools::CapMax;
					Text(TEXT("Celkov\u00e1 kapacita"), LX + 16, RY + 16, Light, 0.75f);
					Text(FString::Printf(TEXT("\u00farove\u0148 %d / %d"), Eco->CapLevel, LunarTools::CapMax), LX + 300, RY + 18, Light, 0.6f);
					Text(bMaxC ? FString(TEXT("MAX")) : FString::Printf(TEXT("%d kr"), LunarTools::CapCost(Eco->CapLevel)), LX + 440, RY + 17, bMaxC ? Dim : Coin, 0.7f);
					continue;
				}
				Text(LunarTools::Defs[I].Name, LX + 16, RY + 16, Eco->ToolOwned[I] ? Light : Dim, 0.75f);
				for (int32 K = 0; K < LunarTools::MaxLevel; ++K) { Rect(Eco->ToolLevel[I] > K ? Green : Border, LX + 300 + K * 34, RY + 19, 26, 26); }
				const FString Pr = !Eco->ToolOwned[I] ? FString(TEXT("NEM\u00c1\u0160")) : Eco->ToolLevel[I] >= LunarTools::MaxLevel ? FString(TEXT("MAX")) : FString::Printf(TEXT("%d kr"), LunarTools::UpgradeCost(I, Eco->ToolLevel[I]));
				Text(Pr, LX + 440, RY + 17, Eco->ToolOwned[I] && Eco->ToolLevel[I] < LunarTools::MaxLevel ? Coin : Dim, 0.7f);
			}
			if (StSel == LunarTools::Count)
			{
				const bool bMaxC = Eco->CapLevel >= LunarTools::CapMax;
				const int32 CCost = bMaxC ? 0 : LunarTools::CapCost(Eco->CapLevel);
				const bool bCanC = !bMaxC && Eco->GetCredits() >= CCost;
				const float DX = SX + 664;
				Rect(Row, DX, 100, 240, 520);
				Text(TEXT("Celkov\u00e1 kapacita"), DX + 16, 112, Light, 0.75f);
				Wrap(TEXT("Zv\u011bt\u0161\u00ed kontejner v\u0161ech n\u00e1stroj\u016f o 50 % za ka\u017ed\u00fd n\u00e1kup."), DX + 16, 150, 22);
				Text(FString::Printf(TEXT("\u00darove\u0148   %d / %d"), Eco->CapLevel, LunarTools::CapMax), DX + 16, 250, Light, 0.6f);
				Text(FString::Printf(TEXT("Te\u010f      x%.2f"), Eco->CapMult()), DX + 16, 285, Light, 0.6f);
				Text(bMaxC ? FString(TEXT("Dal\u0161\u00ed    -")) : FString::Printf(TEXT("Dal\u0161\u00ed    x%.2f"), Eco->CapMult() * 1.5), DX + 16, 320, Green, 0.6f);
				Text(bMaxC ? FString(TEXT("Cena     -")) : FString::Printf(TEXT("Cena     %d kr"), CCost), DX + 16, 355, Coin, 0.6f);
				if (Button(DX + 16, 560, 208, 44, TEXT("NAINSTALOVAT"), bCanC, Orange) || (bCanC && bEnter))
				{
					if (Eco->UpgradeCap()) { Eco->ShowMessage(FText::FromString(FString::Printf(TEXT("Celkov\u00e1 kapacita: \u00farove\u0148 %d (x%.2f)"), Eco->CapLevel, Eco->CapMult())), 3.f); }
				}
				Text(TEXT("Klik = vybrat    Enter = vylep\u0161it    Backspace = zav\u0159\u00edt"), SX + 24, 640, Dim, 0.5f);
			}
			else {
			const int32 L = Eco->ToolLevel[StSel];
			const bool bOwn = Eco->ToolOwned[StSel], bMax = L >= LunarTools::MaxLevel;
			const int32 Cost = bMax ? 0 : LunarTools::UpgradeCost(StSel, L);
			const bool bCan = bOwn && !bMax && Eco->GetCredits() >= Cost;
			const float DX = SX + 664;
			Rect(Row, DX, 100, 240, 520);
			Text(LunarTools::Defs[StSel].Name, DX + 16, 112, Light, 0.85f);
			Text(FString::Printf(TEXT("\u00darove\u0148   %d / %d"), L, LunarTools::MaxLevel), DX + 16, 170, Light, 0.6f);
			Text(FString::Printf(TEXT("Te\u010f      %.0f kg"), Eco->ToolCapacity(StSel)), DX + 16, 205, Light, 0.6f);
			Text(bMax ? FString(TEXT("Dal\u0161\u00ed    -")) : FString::Printf(TEXT("Dal\u0161\u00ed    %.0f kg"), LunarTools::Capacity(StSel, L + 1) * Eco->CapMult()), DX + 16, 240, Green, 0.6f);
			Text(bMax ? FString(TEXT("Cena     -")) : FString::Printf(TEXT("Cena     %d kr"), Cost), DX + 16, 275, Coin, 0.6f);
			Text(TEXT("Vyžaduje: mít nástroj"), DX + 16, 320, bOwn ? Green : Red, 0.5f);
			if (Button(DX + 16, 560, 208, 44, TEXT("NAINSTALOVAT"), bCan, Orange) || (bCan && bEnter))
			{
				if (Eco->UpgradeTool(StSel)) { Eco->ShowMessage(FText::FromString(FString::Printf(TEXT("%s: \u00farove\u0148 %d"), LunarTools::Defs[StSel].Name, Eco->ToolLevel[StSel])), 3.f); }
			}
			Text(TEXT("Klik = vybrat    Enter = vylep\u0161it    Backspace = zav\u0159\u00edt"), SX + 24, 640, Dim, 0.5f);
			}
		}
	}

	if (!Eco->IsShopOpen()) { return; } // the shop panel below is drawn only while it is open

	// Shop panel: layer gates, category tabs, skill tree per tab, description of the selected node.
	const ULunarEconomySettings* Cfg = GetDefault<ULunarEconomySettings>();
	auto Hit = [&](float X, float Y, float W, float H) { return bClick && MX >= X * S && MX <= (X + W) * S && MY >= Y * S && MY <= (Y + H) * S; };

	const float X0 = FMath::Max(16.f, (Canvas->SizeX / S - 928.f) * 0.5f); // ponytail: centred on any aspect ratio
	Rect(Panel, X0, 32, 928, 656);
	Text(TEXT("OBCHOD"), X0 + 24, 42, Light, 0.9f);
	Text(FString::Printf(TEXT("PRACH DOD\u00c1N %.0f"), Eco->GetDeliveredDust()), X0 + 420, 48, Dim, 0.6f);
	if (Button(X0 + 780, 36, 130, 40, TEXT("ZAV\u0158\u00cdT / Backspace"), true, Orange) || PC->WasInputKeyJustPressed(EKeys::BackSpace)) // Tab itself is handled by the character
	{
		Eco->SetShopOpen(false); PC->bShowMouseCursor = false; PC->SetIgnoreLookInput(false); PC->SetIgnoreMoveInput(false); PC->SetInputMode(FInputModeGameOnly());
		return;
	}

	// Keyboard navigation (the mouse still works where the viewport lets it).
	auto Pressed = [&](FKey A, FKey B) { return PC->WasInputKeyJustPressed(A) || PC->WasInputKeyJustPressed(B); };
	if (Pressed(EKeys::Q, EKeys::PageUp)) { Tab = (Tab + 4) % 5; }
	if (Pressed(EKeys::E, EKeys::PageDown)) { Tab = (Tab + 1) % 5; }
	if (PC->WasInputKeyJustPressed(EKeys::R)) { Eco->UnlockNextTier(); }
	if (Tab != 4)
	{
		const TArray<FLunarUpgradeDef>& NU = Cfg->Upgrades;
		const FLunarUpgradeDef* Cur = NU.FindByPredicate([&](const FLunarUpgradeDef& U) { return U.Id == Selected && U.Branch == Tab; });
		if (!Cur)
		{
			for (const FLunarUpgradeDef& U : NU) { if (U.Branch == Tab && (!Cur || U.Tier < Cur->Tier || (U.Tier == Cur->Tier && U.Column < Cur->Column))) { Cur = &U; } }
			if (Cur) { Selected = Cur->Id; }
		}
		else
		{
			const int32 DT = Pressed(EKeys::Down, EKeys::S) ? 1 : Pressed(EKeys::Up, EKeys::W) ? -1 : 0;
			const int32 DC = Pressed(EKeys::Right, EKeys::D) ? 1 : Pressed(EKeys::Left, EKeys::A) ? -1 : 0;
			const FLunarUpgradeDef* Best = nullptr;
			for (const FLunarUpgradeDef& U : NU)
			{
				if (U.Branch != Tab) { continue; }
				const bool bOk = DT ? (U.Tier == Cur->Tier + DT) : DC ? (U.Tier == Cur->Tier && (U.Column - Cur->Column) * DC > 0) : false;
				if (bOk && (!Best || FMath::Abs(U.Column - Cur->Column) < FMath::Abs(Best->Column - Cur->Column))) { Best = &U; }
			}
			if (Best) { Selected = Best->Id; }
		}
	}
	Text(TEXT("\u0161ipky/WASD v\u00fdb\u011br   Enter koup\u011bt   Q/E z\u00e1lo\u017eka   R odemknout vrstvu   Tab/Backspace zav\u0159\u00edt"), X0 + 24, 692, Dim, 0.5f);

	// Layer gates
	const int32 Open = Eco->GetUnlockedTier();
	const TCHAR* Roman[] = { TEXT("I"), TEXT("II"), TEXT("III") };
	for (int32 i = 0; i < 3; ++i)
	{
		const float GX = X0 + 170 + i * 250;
		if (i <= Open)
		{
			Rect(Row, GX, 84, 240, 44);
			Text(FString::Printf(TEXT("VRSTVA %s"), Roman[i]), GX + 12, 88, Green, 0.6f);
			Text(TEXT("odem\u010deno"), GX + 12, 108, Green, 0.5f);
		}
		else if (i == Open + 1 && Cfg->TierGates.IsValidIndex(i - 1))
		{
			const FLunarTierGate& G = Cfg->TierGates[i - 1];
			const bool bCan = Eco->CanUnlockNextTier();
			Rect(bCan ? Orange : Border, GX, 84, 240, 44);
			Rect(bCan ? Orange : Row, GX + 2, 86, 236, 40);
			Text(FString::Printf(TEXT("ODEMKNOUT VRSTVU %s"), Roman[i]), GX + 12, 88, bCan ? Dark : Light, 0.6f);
			Text(FString::Printf(TEXT("%.0f kr  +  %.0f prachu"), G.Credits, G.DeliveredDust), GX + 12, 108, bCan ? Dark : Red, 0.5f);
			if (bCan && Hit(GX, 84, 240, 44)) { Eco->UnlockNextTier(); }
		}
		else
		{
			Rect(Row, GX, 84, 240, 44);
			Text(FString::Printf(TEXT("VRSTVA %s"), Roman[i]), GX + 12, 88, Dim, 0.6f);
			Text(TEXT("nejd\u0159\u00edv p\u0159edchoz\u00ed"), GX + 12, 108, Dim, 0.5f);
		}
	}

	// Tabs
	const TCHAR* Tabs[] = { TEXT("POSTAVA"), TEXT("AUTOMATIZACE"), TEXT("Z\u00c1KLADNA"), TEXT("OBRANA"), TEXT("Z\u00d3NY") };
	for (int32 i = 0; i < 5; ++i)
	{
		const float TY = 140.f + i * 52.f;
		Rect(Tab == i ? Blue : Row, X0 + 16, TY, 140, 44);
		Text(Tabs[i], X0 + 28, TY + 12, Tab == i ? Dark : Light, 0.6f);
		if (Hit(X0 + 16, TY, 140, 44)) { Tab = i; }
	}

	const float TX = X0 + 180;
	if (Tab == 4)
	{
		// Zones: 2 x 2 cards. ponytail: room for four zones.
		int32 ZI = 0;
		for (ADustZone* Z : TActorRange<ADustZone>(GetWorld()))
		{
			if (ZI >= 4) { break; }
			const float ZX = TX + (ZI % 2) * 366, ZY = 150.f + (ZI / 2) * 190;
			const FKey NumKeys[4] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four };
			if (PC->WasInputKeyJustPressed(NumKeys[ZI]) && !Z->bUnlocked) { Z->TryUnlock(); }
			++ZI;
			Rect(Row, ZX, ZY, 350, 170);
			Text(Z->ZoneName, ZX + 16, ZY + 12, Light, 0.9f);
			if (Z->bUnlocked)
			{
				const float Fill = Z->MaxDust() > 0.0 ? FMath::Clamp(Z->Dust / Z->MaxDust(), 0.0, 1.0) : 0.f;
				Text(FString::Printf(TEXT("odem\u010deno - prach %.0f%%"), Fill * 100.f), ZX + 16, ZY + 62, Green, 0.6f);
				Rect(Border, ZX + 16, ZY + 100, 318, 10);
				Rect(FLinearColor(0.79f, 0.72f, 0.61f), ZX + 16, ZY + 100, 318 * Fill, 10);
			}
			else
			{
				Text(FString::Printf(TEXT("+%.0f kredit\u016f/s kapacita"), Z->Capacity), ZX + 16, ZY + 62, Dim, 0.6f);
				if (Button(ZX + 16, ZY + 104, 318, 48, FString::Printf(TEXT("[%d] Odemknout %.0f"), ZI, Z->UnlockCost), Eco->GetCredits() >= Z->UnlockCost, Blue))
				{
					Z->TryUnlock();
				}
			}
		}
		return;
	}

	// Skill tree of the selected tab: rows = layers, columns = upgrade chains.
	const TArray<FLunarUpgradeDef>& Ups = Cfg->Upgrades;
	auto NodeX = [&](const FLunarUpgradeDef& U) { return TX + 110.f + U.Column * 250.f; };
	auto NodeY = [&](const FLunarUpgradeDef& U) { return 150.f + U.Tier * 125.f + 20.f; };
	for (int32 t = 0; t < 3; ++t)
	{
		Text(FString::Printf(TEXT("VRSTVA %s"), Roman[t]), TX, 150.f + t * 125.f + 38.f, t <= Open ? Orange : Dim, 0.6f);
	}

	// Links first, so the nodes are drawn over them: down from the prerequisite, across, down into the node.
	for (const FLunarUpgradeDef& U : Ups)
	{
		if (U.Branch != Tab || U.Requires.IsNone()) { continue; }
		for (const FLunarUpgradeDef& P : Ups)
		{
			if (P.Id != U.Requires) { continue; }
			const FLinearColor& C = Eco->GetLevel(P.Id) > 0 ? Green : Border;
			const float PX = NodeX(P) + 110.f, PY = NodeY(P) + 70.f, CX = NodeX(U) + 110.f, CY = NodeY(U), Mid = (PY + CY) * 0.5f;
			Rect(C, PX - 1.5f, PY, 3, Mid - PY);
			Rect(C, FMath::Min(PX, CX) - 1.5f, Mid - 1.5f, FMath::Abs(PX - CX) + 3, 3);
			Rect(C, CX - 1.5f, Mid, 3, CY - Mid);
		}
	}

	for (const FLunarUpgradeDef& U : Ups)
	{
		if (U.Branch != Tab) { continue; }
		const float BX = NodeX(U), NY = NodeY(U);
		const int32 Lvl = Eco->GetLevel(U.Id);
		const bool bOpen = Eco->IsAvailable(U.Id), bMax = Eco->IsMaxed(U.Id);
		const double Cost = Eco->GetNextCost(U.Id);
		const bool bAfford = Eco->GetCredits() >= Cost;
		const FLinearColor Edge = bMax ? Green : !bOpen ? Border : bAfford ? Blue : Red;
		if (Selected == U.Id) { Rect(Light, BX - 3, NY - 3, 226, 76); }
		Rect(Edge, BX, NY, 220, 70);
		Rect(Row, BX + 2, NY + 2, 216, 66);
		Text(U.DisplayName, BX + 12, NY + 6, bOpen ? Light : Dim, 0.7f);
		FString LvlText;
		if (U.MaxLevel == 1) { LvlText = Lvl > 0 ? TEXT("odem\u010deno") : TEXT("jednor\u00e1zov\u00e9"); }
		else if (U.MaxLevel > 1) { LvlText = FString::Printf(TEXT("\u00far. %d / %d"), Lvl, U.MaxLevel); }
		else { LvlText = FString::Printf(TEXT("\u00far. %d"), Lvl); }
		Text(LvlText, BX + 12, NY + 38, Dim, 0.55f);
		if (bMax) { Text(TEXT("MAX"), BX + 150, NY + 36, Green, 0.6f); }
		else { Text(FString::Printf(TEXT("%.0f"), Cost), BX + 130, NY + 36, !bOpen ? Dim : bAfford ? Orange : Red, 0.6f); }
		if (Hit(BX, NY, 220, 70)) { Selected = U.Id; }
	}

	// Description of the selected node and the buy button.
	Rect(Row, X0 + 16, 540, 896, 136);
	const FLunarUpgradeDef* Sel = Ups.FindByPredicate([&](const FLunarUpgradeDef& U) { return U.Id == Selected; });
	if (!Sel)
	{
		Text(TEXT("Vyber vylep\u0161en\u00ed \u0161ipkami."), X0 + 32, 592, Dim, 0.7f);
		return;
	}
	Text(Sel->DisplayName, X0 + 32, 550, Light, 1.0f);
	FString Effect;
	switch (Sel->Effect)
	{
	case ELunarUpgradeEffect::ManualPower: Effect = FString::Printf(TEXT("+%.1f prachu/s p\u0159i vys\u00e1v\u00e1n\u00ed za \u00farove\u0148"), Sel->EffectPerLevel); break;
	case ELunarUpgradeEffect::AutoIncome: Effect = FString::Printf(TEXT("+%.1f kredit\u016f/s automaticky za \u00farove\u0148"), Sel->EffectPerLevel); break;
	case ELunarUpgradeEffect::Multiplier: Effect = FString::Printf(TEXT("+%.0f%% ke ve\u0161ker\u00e9mu p\u0159\u00edjmu za \u00farove\u0148"), Sel->EffectPerLevel * 100.0); break;
	case ELunarUpgradeEffect::Capacity: Effect = FString::Printf(TEXT("+%.0f kapacita batohu za \u00farove\u0148"), Sel->EffectPerLevel); break;
	case ELunarUpgradeEffect::TurretCount: Effect = FString::Printf(TEXT("+%.0f obrann\u00e1 v\u011b\u017e na z\u00e1kladn\u011b (max 4)"), Sel->EffectPerLevel); break;
	case ELunarUpgradeEffect::TurretDamage: Effect = FString::Printf(TEXT("+%.0f po\u0161kozen\u00ed v\u011b\u017e\u00ed za \u00farove\u0148"), Sel->EffectPerLevel); break;
	case ELunarUpgradeEffect::BaseHealth: Effect = FString::Printf(TEXT("+%.0f integrity z\u00e1kladny za \u00farove\u0148"), Sel->EffectPerLevel); break;
	}
	Text(Effect, X0 + 32, 590, Light, 0.65f);

	const bool bSelOpen = Eco->IsAvailable(Sel->Id), bSelMax = Eco->IsMaxed(Sel->Id);
	const double SelCost = Eco->GetNextCost(Sel->Id);
	FString Status;
	if (bSelMax) { Status = TEXT("Hotovo."); }
	else if (Sel->Tier > Open) { Status = FString::Printf(TEXT("Nejd\u0159\u00edv odemkni vrstvu %s."), Roman[Sel->Tier]); }
	else if (!bSelOpen)
	{
		const FLunarUpgradeDef* Req = Ups.FindByPredicate([&](const FLunarUpgradeDef& U) { return U.Id == Sel->Requires; });
		Status = FString::Printf(TEXT("Vy\u017eaduje: %s"), Req ? *Req->DisplayName : *Sel->Requires.ToString());
	}
	else { Status = FString::Printf(TEXT("Cena: %.0f kredit\u016f"), SelCost); }
	Text(Status, X0 + 32, 626, bSelOpen && !bSelMax ? Orange : Dim, 0.65f);

	const bool bBuy = bSelOpen && !bSelMax && Eco->GetCredits() >= SelCost;
	Text(TEXT("Enter"), X0 + 770, 640, Dim, 0.5f);
	if (Button(X0 + 700, 580, 190, 56, TEXT("VYLEP\u0160IT"), bBuy, Orange) || (bBuy && PC->WasInputKeyJustPressed(EKeys::Enter)))
	{
		Eco->BuyUpgrade(Sel->Id);
	}
}
#include "Lunar/LunarVending.h"
#include "Lunar/LunarPlanet.h"
#include "Lunar/DayNightDirector.h"
#include "Lunar/LunarStation.h"
#include "Lunar/LunarAudio.h"
#include "Lunar/LunarVisual.h"
#include "Lunar/LunarEconomySubsystem.h"
#include "MyProjectCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "HAL/IConsoleManager.h"
#include "UnrealClient.h"
#include "Misc/Paths.h"
#include "TimerManager.h"

namespace LunarShop
{
	const FItem Items[Count] = {
		{ TEXT("Náboje (12 ks)"), TEXT("ammo"), 12, 600.0 },
		{ TEXT("Lékárnička"), TEXT("medkit"), 1, 900.0 },
		{ TEXT("Prášky na hlavu"), TEXT("pills"), 1, 1500.0 },
		{ TEXT("Káva"), TEXT("coffee"), 1, 80.0 },
		{ TEXT("Polaroid (5 snímků)"), TEXT("polaroid"), 1, 1200.0 },
		{ TEXT("Film (5 snímků)"), TEXT("film"), 5, 150.0 },
	};

	int32 Ammo(ULunarEconomySubsystem* Eco)
	{
		if (!Eco) { return 0; }
		if (Eco->GetLevel(TEXT("ammo_init")) == 0) { Eco->SetLevel(TEXT("ammo_init"), 1); Eco->SetLevel(TEXT("ammo"), Eco->GetLevel(TEXT("ammo")) + StartAmmo); }
		return Eco->GetLevel(TEXT("ammo"));
	}

	bool TakeAmmo(ULunarEconomySubsystem* Eco)
	{
		if (Ammo(Eco) <= 0) { return false; }
		Eco->SetLevel(TEXT("ammo"), Eco->GetLevel(TEXT("ammo")) - 1);
		return true;
	}

	void UseItem(ULunarEconomySubsystem* Eco, AMyProjectCharacter* Me, int32 Which)
	{
		if (!Eco || !Me) { return; }
		const FName L = Which == 0 ? TEXT("medkit") : TEXT("pills");
		auto Msg = [&](const TCHAR* S) { Eco->ShowMessage(FText::FromString(S), 2.5f); };
		if (Eco->GetLevel(L) <= 0) { Msg(Which == 0 ? TEXT("Nemáš lékárničku. Automat stojí v hale.") : TEXT("Nemáš prášky. Automat stojí v hale.")); return; }
		if (Which == 0)
		{
			if (Me->HP >= 99.5f && Me->WebDots.Num() == 0) { Msg(TEXT("Nejsi zraněný.")); return; }
			Me->HP = FMath::Min(100.f, Me->HP + MedkitHP); Me->HPPending = FMath::Max(0.f, Me->HPPending - MedkitHP); Me->WebDots.Empty();
			Msg(TEXT("Lékárnička: rány stažené, pavučina pryč."));
		}
		else
		{
			const int32 C = Eco->GetLevel(TEXT("bell_contacts"));
			if (C <= 0) { Msg(TEXT("Hlava je čistá. Prášky si nech na horší noc.")); return; }
			Eco->SetLevel(TEXT("bell_contacts"), C - 1);
			Msg(TEXT("Prášky zabírají. Šepot ustupuje... ale svět se trochu rozmazává.")); Me->PillT = 30.f; Eco->SetLevel(TEXT("pills_used"), 1);
		}
		Eco->SetLevel(L, Eco->GetLevel(L) - 1);
		LunarAudio::Play2D(Me, TEXT("SFX_Clunk"), 0.3f, Which == 0 ? 1.4f : 1.8f);
	}
}

ALunarVending::ALunarVending()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

ALunarVending* ALunarVending::Get(const UWorld* W)
{
	return W && TActorIterator<ALunarVending>(const_cast<UWorld*>(W)) ? *TActorIterator<ALunarVending>(const_cast<UWorld*>(W)) : nullptr;
}

void ALunarVending::Init(ALunarPlanet* InPlanet)
{
	if (!InPlanet) { return; }
	// sekce A / NÁKUP (levý šestiúhelník): u přední šikmé zdi kousek od rohu, mimo okno a sloupy, čelem do místnosti
	{
		using namespace LunarBase;
		const FVector2D A(HexX - HexAp, HexR * 0.5), B(HexX, HexR), D = (B - A).GetSafeNormal(), In = (FVector2D(HexX, 0) - (A + B) * 0.5).GetSafeNormal();
		const FVector2D P = A + D * 1000.0 + In * 62.0;   // VÝBAVA (pravý šestiúhelník): kousek za NÁSTROJI u stejné zdi
		SetActorLocationAndRotation(InPlanet->PoleTop() + FVector(P, 2.0), FRotator(0.f, FMath::RadiansToDegrees(FMath::Atan2(In.Y, In.X)), 0.f));
	}
	auto Prim = [&](USceneComponent* Parent, const TCHAR* Mesh, const FVector& At, const FVector& Sz, const FLinearColor& Col, float GlowAmt, const FRotator& R = FRotator::ZeroRotator)
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
		C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"), Mesh, Mesh)));
		C->SetupAttachment(Parent); C->SetRelativeLocationAndRotation(At, R); C->SetRelativeScale3D(Sz / 100.f);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetCastShadow(false); C->RegisterComponent();
		LunarVisual::Tint(C, Col, GlowAmt);
		return C;
	};
	Body = NewObject<UStaticMeshComponent>(this);
	UStaticMesh* SM = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Art/Meshes/SM_Vending.SM_Vending"));
	Body->SetStaticMesh(SM ? SM : LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
	if (!SM) { Body->SetRelativeScale3D(FVector(0.8f, 1.f, 2.f)); }
	Body->SetupAttachment(RootComponent); Body->SetCollisionProfileName(TEXT("BlockAll")); Body->SetCastShadow(false); Body->RegisterComponent();
	const FLinearColor Cyan(0.3f, 0.9f, 1.f), Orange(1.f, 0.38f, 0.04f), Red(1.f, 0.08f, 0.05f);
	if (SM) // svítící části modelu
	{
		Lit.Add(Prim(Body, TEXT("Cube"), FVector(41, 36, 148), FVector(1, 16, 10), Cyan, 3.f));                // displej
		Lit.Add(Prim(Body, TEXT("Cube"), FVector(41, 0, 197), FVector(1, 92, 11), Orange, 2.5f));              // cedule
		Lit.Add(Prim(Body, TEXT("Cube"), FVector(30, -12, 115), FVector(1, 64, 116), FLinearColor(0.15f, 0.35f, 0.4f), 0.35f)); // nasvícená výloha
		Lit.Add(Prim(Body, TEXT("Cube"), FVector(41, 36, 89), FVector(1, 3, 8), Red, 4.f));                     // mincovník
	}
	Glow = NewObject<UPointLightComponent>(this);
	Glow->SetupAttachment(RootComponent); Glow->SetRelativeLocation(FVector(110, 0, 150));
	Glow->SetIntensityUnits(ELightUnits::Candelas); Glow->SetIntensity(4.f); Glow->SetAttenuationRadius(450.f); Glow->SetLightColor(Cyan); Glow->SetCastShadows(false);
	Glow->RegisterComponent();
	// hologramy nabídky (vznáší se před automatem jako výzva E)
	for (int32 I = 0; I < LunarShop::Count; ++I)
	{
		USceneComponent* Hr = NewObject<USceneComponent>(this);
		Hr->SetupAttachment(RootComponent); Hr->SetRelativeLocation(FVector(85, 0, 150)); Hr->RegisterComponent();
		if (I == 0) // tři náboje
		{
			for (int32 K = -1; K <= 1; ++K)
			{
				Prim(Hr, TEXT("Cylinder"), FVector(0, K * 9.f, 0), FVector(6, 6, 16), Orange, 2.2f);
				Prim(Hr, TEXT("Cone"), FVector(0, K * 9.f, 12), FVector(6, 6, 8), FLinearColor(1.f, 0.75f, 0.4f), 2.5f);
			}
			Prim(Hr, TEXT("Cube"), FVector(0, 0, -10), FVector(10, 30, 4), Cyan, 1.5f);
		}
		else if (I == 1) // lékárnička s křížem
		{
			Prim(Hr, TEXT("Cube"), FVector::ZeroVector, FVector(12, 30, 22), FLinearColor(0.85f, 0.9f, 0.95f), 1.6f);
			Prim(Hr, TEXT("Cube"), FVector(0, 0, 13), FVector(4, 12, 4), FLinearColor(0.6f, 0.6f, 0.65f), 1.f);
			for (const float S : { -1.f, 1.f })
			{
				Prim(Hr, TEXT("Cube"), FVector(S * 6.5f, 0, 0), FVector(1, 16, 5), Red, 4.f);
				Prim(Hr, TEXT("Cube"), FVector(S * 6.5f, 0, 0), FVector(1, 5, 16), Red, 4.f);
			}
		}
		else if (I == 3) // kelímek kávy s párou
		{
			Prim(Hr, TEXT("Cylinder"), FVector::ZeroVector, FVector(14, 14, 20), FLinearColor(0.95f, 0.9f, 0.8f), 1.6f);
			Prim(Hr, TEXT("Cylinder"), FVector(0, 0, 9), FVector(12, 12, 2), FLinearColor(0.35f, 0.18f, 0.08f), 1.2f);
			Prim(Hr, TEXT("Cube"), FVector(0, 10, 0), FVector(3, 5, 10), FLinearColor(0.95f, 0.9f, 0.8f), 1.6f);
			for (int32 K = 0; K < 3; ++K) { Prim(Hr, TEXT("Sphere"), FVector(0, -3.f + K * 3.f, 16.f + K * 6.f), FVector(4, 4, 6), FLinearColor(0.7f, 0.8f, 0.9f), 0.8f); }
		}
		else if (I == 4) // polaroid: tělo, objektiv, blesk
		{
			Prim(Hr, TEXT("Cube"), FVector::ZeroVector, FVector(14, 30, 22), FLinearColor(0.9f, 0.88f, 0.82f), 1.6f);
			Prim(Hr, TEXT("Cylinder"), FVector(9, 0, -1), FVector(13, 13, 6), FLinearColor(0.1f, 0.1f, 0.12f), 1.2f, FRotator(90.f, 0.f, 0.f));
			Prim(Hr, TEXT("Cube"), FVector(8, 9, 8), FVector(2, 8, 5), Cyan, 4.f);
			Prim(Hr, TEXT("Cube"), FVector(0, 0, -13), FVector(4, 26, 3), Red, 2.5f);
		}
		else if (I == 5) // kazeta filmu
		{
			Prim(Hr, TEXT("Cube"), FVector::ZeroVector, FVector(6, 24, 20), FLinearColor(0.15f, 0.15f, 0.18f), 1.2f);
			Prim(Hr, TEXT("Cube"), FVector(3.5f, 0, 0), FVector(1, 18, 14), Orange, 2.5f);
		}
		else // lahvička a dvě tobolky
		{
			Prim(Hr, TEXT("Cylinder"), FVector(0, -6, 0), FVector(14, 14, 22), FLinearColor(0.75f, 0.45f, 1.f), 1.6f);
			Prim(Hr, TEXT("Cylinder"), FVector(0, -6, 13), FVector(15, 15, 5), FLinearColor(0.95f, 0.95f, 1.f), 2.f);
			for (const float S : { 0.f, 1.f })
			{
				const FVector C(0, 12 + S * 2, 4 + S * 12);
				const FRotator R(0, 0, 60.f - S * 100.f);
				Prim(Hr, TEXT("Cylinder"), C, FVector(4.5f, 4.5f, 7), S ? Red : Cyan, 2.5f, R);
				Prim(Hr, TEXT("Sphere"), C + R.RotateVector(FVector(0, 0, 3.5f)), FVector(4.5f, 4.5f, 4.5f), S ? Red : Cyan, 2.5f);
				Prim(Hr, TEXT("Sphere"), C - R.RotateVector(FVector(0, 0, 3.5f)), FVector(4.5f, 4.5f, 4.5f), FLinearColor(0.9f, 0.9f, 0.95f), 2.f);
			}
		}
		Holo.Add(Hr);
	}
}

bool ALunarVending::Prompt(const FVector& P, FVector& At, FString& Label) const
{
	if (FVector::Dist(P, GetActorLocation() + GetActorForwardVector() * 60.0 + FVector(0, 0, 100)) > 240.f) { return false; }
	const LunarShop::FItem& It = LunarShop::Items[Offer];
	At = GetActorLocation() + GetActorForwardVector() * 85.0 + FVector(0, 0, 200);
	Label = FString::Printf(TEXT("Koupit: %s  %.0f kr   (páčidlem přepneš)"), It.Name, It.Price);
	return true;
}

bool ALunarVending::Use(const FVector& P)
{
	FVector A; FString L;
	if (!Prompt(P, A, L)) { return false; }
	ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	const LunarShop::FItem& It = LunarShop::Items[Offer];
	if (!Eco) { return true; }
	if (Eco->GetCredits() < It.Price)
	{
		Eco->ShowMessage(FText::FromString(FString::Printf(TEXT("Automat chce %.0f kr. Máš %.0f."), It.Price, Eco->GetCredits())), 2.5f);
		LunarAudio::Play2D(this, TEXT("SFX_Clunk"), 0.3f, 0.6f);
		return true;
	}
	if (Offer == 0 && LunarShop::Ammo(Eco) + It.Amount > LunarShop::MaxAmmo)
	{
		Eco->ShowMessage(FText::FromString(FString::Printf(TEXT("Víc nábojů neuneseš (nejvýš %d, máš %d)."), LunarShop::MaxAmmo, LunarShop::Ammo(Eco))), 2.5f);
		LunarAudio::Play2D(this, TEXT("SFX_Clunk"), 0.3f, 0.6f);
		return true;
	}
	Eco->AddCredits(-It.Price);
	Give(Offer, false);
	return true;
}

void ALunarVending::Give(int32 I, bool bFree)
{
	ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	if (!Eco) { return; }
	const LunarShop::FItem& It = LunarShop::Items[I];
	if (I == 3) // káva: vypije se hned (minutu rychlejší výdrž), občas jen prázdný kelímek se vzkazem
	{
		if (FMath::RandRange(0, 5) == 0) { Eco->ShowMessage(FText::FromString(TEXT("Kelímek je prázdný. Na dně je fixou napsáno: JE TU S TEBOU.")), 5.f, TEXT("blip_ghost")); }
		else
		{
			if (AMyProjectCharacter* Me = Cast<AMyProjectCharacter>(GetWorld()->GetFirstPlayerController() ? GetWorld()->GetFirstPlayerController()->GetPawn() : nullptr)) { Me->CoffeeT = 60.f; }
			Eco->ShowMessage(FText::FromString(TEXT("Káva. Hořká, vlažná, ale funguje: minutu se rychleji vydýcháš.")), 3.f);
		}
		LunarAudio::Play2D(this, TEXT("SFX_Buy"), 0.5f, 1.2f); Pop = 1.f;
		return;
	}
	if (I == 0) { LunarShop::Ammo(Eco); }
	if (I == 4) // polaroid: druhý foťák nemá smysl, přidá se jen film
	{
		Eco->SetLevel(TEXT("polaroid"), 1); Eco->SetLevel(TEXT("film"), Eco->GetLevel(TEXT("film")) + 5);
		Eco->ShowMessage(FText::FromString(FString::Printf(TEXT("%sPolaroid. [C] fotit (filmu: %d). Fotka ukáže i to, co oko nevidí."), bFree ? TEXT("Automat se zakuckal a vyplivl: ") : TEXT(""), Eco->GetLevel(TEXT("film")))), 5.f);
		LunarAudio::Play2D(this, TEXT("SFX_Buy"), 0.5f, 1.f); Pop = 1.f;
		return;
	}
	Eco->SetLevel(It.Level, Eco->GetLevel(It.Level) + It.Amount);
	const TCHAR* Key = I == 0 ? TEXT("") : I == 1 ? TEXT("  [5] použít") : I == 5 ? TEXT("  [C] fotit") : TEXT("  [6] použít");
	Eco->ShowMessage(FText::FromString(FString::Printf(TEXT("%s%s  (máš %d)%s"), bFree ? TEXT("Automat se zakuckal a něco vyplivl: ") : TEXT("Automat vydal: "), It.Name, Eco->GetLevel(It.Level), Key)), 3.f);
	LunarAudio::Play2D(this, TEXT("SFX_Buy"), 0.5f, bFree ? 0.8f : 1.f);
	Pop = 1.f;
}

void ALunarVending::Whack()
{
	Shake = 1.f; Pop = 1.f; Swap = 0.18f;
	LunarAudio::Play2D(this, TEXT("SFX_Clunk"), 0.6f, 0.5f);
	if (FMath::RandRange(0, 7) == 0) { Give(FMath::RandRange(0, LunarShop::Count - 1), true); }
}

void ALunarVending::Tick(float Dt)
{
	Super::Tick(Dt);
	T += Dt;
	if (Swap > 0.f) { Swap -= Dt; if (Swap <= 0.f) { Offer = (Offer + 1) % LunarShop::Count; } }
	Shake = FMath::Max(0.f, Shake - Dt * 2.5f); Pop = FMath::Max(0.f, Pop - Dt * 3.f);
	if (Body)
	{
		const float S = Shake * Shake;
		Body->SetRelativeLocationAndRotation(FVector(FMath::FRandRange(-3.f, 3.f) * S, FMath::FRandRange(-4.f, 4.f) * S, 0.f),
			FRotator(FMath::Sin(T * 47.f) * 2.5f * S, 0.f, FMath::Sin(T * 61.f) * 3.f * S));
		const float Sc = 1.f + 0.07f * FMath::Sin(Pop * PI);
		Body->SetRelativeScale3D(Body->GetStaticMesh() && Body->GetStaticMesh()->GetName() == TEXT("Cube") ? FVector(0.8f, 1.f, 2.f) * Sc : FVector(Sc));
	}
	const ADayNightDirector* DN = TActorIterator<ADayNightDirector>(GetWorld()) ? *TActorIterator<ADayNightDirector>(GetWorld()) : nullptr;
	const bool bNight = DN && DN->IsDark();                                       // v noci zlobí: displej vypadává, hologram se trhá, občas chrčí
	if (bNight && FMath::FRand() < Dt * 0.12f) { LunarAudio::Play2D(this, TEXT("SFX_Static_Burst"), 0.12f, 0.6f); Shake = FMath::Max(Shake, 0.25f); }
	if (ULunarEconomySubsystem* TEco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>(); TEco && TEco->GetLevel(TEXT("tip_vend")) == 0) // tip při prvním setkání
	{
		const APawn* Pt = GetWorld()->GetFirstPlayerController() ? GetWorld()->GetFirstPlayerController()->GetPawn() : nullptr;
		if (Pt && FVector::Dist(Pt->GetActorLocation(), GetActorLocation()) < 420.f)
		{
			TEco->SetLevel(TEXT("tip_vend"), 1);
			TEco->ShowMessage(FText::FromString(TEXT("Automat: E koupí, co se před ním vznáší. Když zlobí, dej mu ránu páčidlem (3, LMB). Lékárnička 5, prášky 6.")), 7.f);
		}
	}
	if (bNight) // jednou za hru v noci: z automatu promluví zpomalený zkreslený Tomáš
	{
		ULunarEconomySubsystem* VEco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
		const APawn* Pw = GetWorld()->GetFirstPlayerController() ? GetWorld()->GetFirstPlayerController()->GetPawn() : nullptr;
		if (VEco && Pw && VEco->GetLevel(TEXT("vend_voice")) == 0 && FVector::Dist(Pw->GetActorLocation(), GetActorLocation()) < 450.f && FMath::FRand() < Dt * 0.25f)
		{
			VEco->SetLevel(TEXT("vend_voice"), 1); Shake = 1.f;
			if (USoundBase* S = LunarAudio::Load(TEXT("VO_Call_7"))) { UGameplayStatics::PlaySoundAtLocation(this, S, GetActorLocation() + FVector(0, 0, 150), 0.9f, 0.55f, 0.f, LunarAudio::Att(1500.f)); }
			VEco->ShowMessage(FText::FromString(TEXT("Z automatu zachrčí zpomalený hlas: „...ne-ku-puj... si... to...“")), 5.f, TEXT("blip_ghost"));
		}
	}
	const bool bFlick = (Shake > 0.2f && FMath::FRand() < 0.5f) || (bNight && FMath::FRand() < 0.25f);
	for (UStaticMeshComponent* L : Lit) { if (L) { L->SetVisibility(!bFlick); } }
	if (Glow) { Glow->SetIntensity(bFlick ? 0.5f : 4.f + 0.6f * FMath::Sin(T * 3.f)); }
	for (int32 I = 0; I < Holo.Num(); ++I)
	{
		if (!Holo[I]) { continue; }
		const bool bOn = I == Offer && Swap <= 0.f && !(Shake > 0.4f && FMath::FRand() < 0.4f);
		Holo[I]->SetVisibility(bOn, true);
		Holo[I]->SetRelativeLocationAndRotation(FVector(85, 0, 150 + FMath::Sin(T * 2.f) * 5.f), FRotator(0.f, T * 70.f, 0.f));
		Holo[I]->SetRelativeScale3D(FVector(1.f + 0.35f * FMath::Sin(Pop * PI)) * (bNight && FMath::FRand() < 0.15f ? FVector(FMath::FRandRange(0.6f, 1.5f), FMath::FRandRange(0.6f, 1.5f), 0.2f) : FVector::OneVector));
		if (bNight && FMath::FRand() < 0.1f) { Holo[I]->SetVisibility(false, true); }
	}
}

// lunar.vendtest [shot]: nabídka, rána páčidlem přepne, nákup všech tří, použití lékárničky a prášků, náboje.
static FAutoConsoleCommandWithWorldAndArgs GVendTest(TEXT("lunar.vendtest"), TEXT("Headless test of the vending machine"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* W)
	{
		static FTimerHandle H1; static int32 N = 0; static bool bShot = false; N = 0; bShot = Args.Contains(TEXT("shot"));
		W->GetTimerManager().SetTimer(H1, FTimerDelegate::CreateLambda([W]()
		{
			++N;
			ALunarVending* V = ALunarVending::Get(W);
			ULunarEconomySubsystem* E = W->GetSubsystem<ULunarEconomySubsystem>();
			AMyProjectCharacter* Me = Cast<AMyProjectCharacter>(W->GetFirstPlayerController()->GetPawn());
			if (!V || !E || !Me) { UE_LOG(LogTemp, Display, TEXT("Lunar: vendtest missing v=%d"), V != nullptr); if (!GIsEditor) { FPlatformMisc::RequestExit(false); } return; }
			auto Shot = [&](const TCHAR* Nm) { if (bShot) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Screenshots/vend_%02d_%s.png"), N, Nm), true, false); } };
			if (N == 1)
			{
				const FVector From = V->GetActorLocation() + V->GetActorForwardVector() * 230.0 + FVector(0, 0, 100);
				Me->SetActorLocation(From); Me->SetActorRotation(FRotator(0.f, (-V->GetActorForwardVector()).Rotation().Yaw, 0.f));
				W->GetFirstPlayerController()->SetControlRotation((-V->GetActorForwardVector()).Rotation() + FRotator(-8.f, 0.f, 0.f));
				E->AddCredits(10000.0);
			}
			if (N >= 2 && N <= 4)
			{
				const int32 Before = E->GetLevel(LunarShop::Items[V->Offer].Level);
				const bool bUse = V->Use(Me->GetActorLocation());
				UE_LOG(LogTemp, Display, TEXT("Lunar: vendtest buy offer=%d use=%d %d->%d credits=%.0f"), V->Offer, bUse, Before, E->GetLevel(LunarShop::Items[V->Offer].Level), E->GetCredits());
				Shot(*FString::Printf(TEXT("offer%d"), V->Offer));
				V->Whack();
			}
			if (N == 5)
			{
				Me->HP = 30.f; E->SetLevel(TEXT("bell_contacts"), 2);
				LunarShop::UseItem(E, Me, 0); LunarShop::UseItem(E, Me, 1);
				const int32 A0 = LunarShop::Ammo(E); const bool bT = LunarShop::TakeAmmo(E);
				UE_LOG(LogTemp, Display, TEXT("Lunar: vendtest use hp=%.0f contacts=%d medkit=%d pills=%d ammo %d->%d take=%d offer=%d"),
					Me->HP, E->GetLevel(TEXT("bell_contacts")), E->GetLevel(TEXT("medkit")), E->GetLevel(TEXT("pills")), A0, E->GetLevel(TEXT("ammo")), bT, V->Offer);
			}
			if (N == 6) { V->Whack(); Shot(TEXT("whack")); }
			if (N >= 7 && N <= 13 && N % 2 == 1) // záběry interiéru: hala k oknům, šestiúhelník, zvenku na okno, hala k automatu
			{
				FVector Base = V->GetActorLocation(); for (const ALunarStation* St : TActorRange<ALunarStation>(W)) { if (St->Kind == 3) { Base = St->GetActorLocation(); } }
				const FVector Pos[4] = { FVector(-310, -350, 300), FVector(LunarBase::HexX - 150, 250, 170), FVector(-280, -1500, 230), FVector(2212, -1366, 540) };
				const FVector Look[4] = { FVector(-310, 560, 470), FVector(2047, -1080, 380), FVector(-280, -560, 150), FVector(2404, -1699, 540) };
				const int32 I = (N - 7) / 2;
				Me->SetActorLocation(Base + Pos[I]); Me->SetActorRotation(FRotator(0.f, (Look[I] - Pos[I]).Rotation().Yaw, 0.f));
				W->GetFirstPlayerController()->SetControlRotation((Look[I] - Pos[I]).Rotation());
			}
			if (N == 14) { UE_LOG(LogTemp, Display, TEXT("Lunar: vendtest pod z=%.0f (floor %.0f)"), Me->GetActorLocation().Z - (V->GetActorLocation().Z - 2.0), LunarPod::PodFloor); }
			if (N >= 8 && N <= 14 && N % 2 == 0) { Shot(*FString::Printf(TEXT("view%d"), (N - 8) / 2)); }
			if (N == 16) { if (!GIsEditor) { FPlatformMisc::RequestExit(false); } }
		}), 1.5f, true, 4.f);
	}));

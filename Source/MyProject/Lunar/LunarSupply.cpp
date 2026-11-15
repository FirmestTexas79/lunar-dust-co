#include "Lunar/LunarSupply.h"
#include "Lunar/LunarPlanet.h"
#include "Lunar/LunarHUD.h"
#include "Lunar/LunarAudio.h"
#include "Lunar/LunarVisual.h"
#include "Lunar/LunarDread.h"
#include "Lunar/LunarLeviathan.h"
#include "Lunar/LunarPower.h"
#include "Lunar/LunarDayOne.h"
#include "Lunar/DayNightDirector.h"
#include "Lunar/LunarEconomySubsystem.h"
#include "MyProjectCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Canvas.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"

namespace { ALunarPlanet* SpPlanet(const UWorld* W) { return W && TActorIterator<ALunarPlanet>(const_cast<UWorld*>(W)) ? *TActorIterator<ALunarPlanet>(const_cast<UWorld*>(W)) : nullptr; } }

ALunarSupply::ALunarSupply()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

ALunarSupply* ALunarSupply::Get(const UWorld* W)
{
	return W && TActorIterator<ALunarSupply>(const_cast<UWorld*>(W)) ? *TActorIterator<ALunarSupply>(const_cast<UWorld*>(W)) : nullptr;
}

void ALunarSupply::Make()
{
	auto Mk = [&](const TCHAR* M, bool bCollide) -> UStaticMeshComponent*
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
		C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, M)); C->SetupAttachment(RootComponent);
		C->SetCollisionProfileName(bCollide ? TEXT("BlockAll") : TEXT("NoCollision")); C->RegisterComponent(); return C;
	};
	Rocket = Mk(TEXT("/Game/Art/Meshes/SM_Supply_Rocket.SM_Supply_Rocket"), true);
	Crate = Mk(TEXT("/Game/Art/Meshes/SM_Supply_Crate.SM_Supply_Crate"), true);
	Lid = Mk(TEXT("/Game/Art/Meshes/SM_Supply_Lid.SM_Supply_Lid"), false);
	Flame = Mk(TEXT("/Engine/BasicShapes/Cone.Cone"), false); Flame->AttachToComponent(Rocket, FAttachmentTransformRules::KeepRelativeTransform);
	LunarVisual::Tint(Flame, FLinearColor(1.f, 0.6f, 0.15f), 30.f);
	Beam = Mk(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), false); Beam->bNeverDistanceCull = true; Beam->SetCastShadow(false);
	LunarVisual::Tint(Beam, FLinearColor(1.f, 0.55f, 0.1f), 10.f);
	FlameLight = NewObject<UPointLightComponent>(this); FlameLight->SetupAttachment(Rocket); FlameLight->SetRelativeLocation(FVector(0.f, 0.f, -100.f));
	FlameLight->SetLightColor(FLinearColor(1.f, 0.6f, 0.2f)); FlameLight->SetAttenuationRadius(3000.f); FlameLight->SetCastShadows(false); FlameLight->RegisterComponent();
	Beacon = NewObject<UPointLightComponent>(this); Beacon->SetupAttachment(Rocket); Beacon->SetRelativeLocation(FVector(0.f, 0.f, 470.f));
	Beacon->SetLightColor(FLinearColor(0.2f, 1.f, 0.3f)); Beacon->SetAttenuationRadius(1500.f); Beacon->SetCastShadows(false); Beacon->RegisterComponent();
	for (UStaticMeshComponent* C : { Rocket, Crate, Lid, Beam }) { C->SetVisibility(false, true); }
}

void ALunarSupply::Land(bool bInFake, bool bInNear)
{
	ALunarPlanet* Pl = SpPlanet(GetWorld());
	ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const APawn* Me = PC ? PC->GetPawn() : nullptr;
	if (!Pl || !Eco || !Me) { return; }
	if (!Rocket) { Make(); }
	bFake = bInFake; bNear = bInNear;
	FVector D;
	if (bNear) { const FVector U = (Me->GetActorLocation() - Pl->Center()).GetSafeNormal(); FVector F = Me->GetActorForwardVector(); F = (F - U * FVector::DotProduct(F, U)).GetSafeNormal(); D = (Me->GetActorLocation() + F * 2500.f - Pl->Center()).GetSafeNormal(); }
	else { const double A = FMath::FRandRange(0.5f, 0.8f), Az = FMath::FRandRange(0.f, 6.283f); D = FVector(FMath::Sin(A) * FMath::Cos(Az), FMath::Sin(A) * FMath::Sin(Az), FMath::Cos(A)); }
	Up = D; Ground = Pl->SurfacePoint(D) + D * 10.0;
	Rot = FRotationMatrix::MakeFromZ(Up).ToQuat();
	State = 1; T = 0.f; LidT = 0.f;
	Rocket->SetVisibility(true, true); Crate->SetVisibility(false); Lid->SetVisibility(false); Beam->SetVisibility(false);
	Crate->SetWorldLocationAndRotation(Ground + Rot.RotateVector(FVector(260.f, 0.f, 0.f)), Rot);
	Lid->SetWorldLocationAndRotation(Crate->GetComponentLocation(), Rot);
	Flame->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -60.f), FRotator(180.f, 0.f, 0.f)); Flame->SetRelativeScale3D(FVector(0.8f, 0.8f, 2.2f)); Flame->SetVisibility(true);
	Beam->SetWorldLocationAndRotation(Ground + Up * 1500.f, Rot); Beam->SetWorldScale3D(FVector(0.25f, 0.25f, 30.f));
	Beacon->SetLightColor(FLinearColor(0.2f, 1.f, 0.3f));
	LunarAudio::Play2D(this, TEXT("SFX_Asteroid_Incoming"), 0.6f, 0.7f);
	Eco->ShowMessage(FText::FromString(bFake ? FString(TEXT("RADAR: přistává zásobovací raketa firmy. Firma žádnou neposílala."))
		: FString(TEXT("Firma posílá zásobovací raketu za dobrou práci. Přistává kousek od základny (maják, značka na mapě M)."))), 6.f);
	UE_LOG(LogTemp, Display, TEXT("Lunar: supply land fake=%d at %s"), bFake, *Ground.ToString());
}

void ALunarSupply::OnContract(bool bOk)
{
	ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	if (!Eco) { return; }
	const int32 R = FMath::Max(0, Eco->GetLevel(TEXT("rating")) + (bOk ? 1 : -1));
	Eco->SetLevel(TEXT("rating"), R);
	if (bOk && R > 0 && R % 2 == 0) { DropIn = 40.f; }
}

void ALunarSupply::Open()
{
	ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	AMyProjectCharacter* Me = PC ? Cast<AMyProjectCharacter>(PC->GetPawn()) : nullptr;
	if (!Eco) { return; }
	State = 3; LidT = 0.f;
	LunarAudio::Play2D(this, TEXT("SFX_Hatch"), 0.8f, 1.1f);
	if (bFake)
	{
		Eco->ShowMessage(FText::FromString(TEXT("Bedna je prázdná. Víko je zevnitř poškrábané. Škrábance jsou čerstvé.")), 7.f);
		LunarAudio::Play2D(this, TEXT("SFX_Amb_Whisper"), 0.8f, 0.7f);
		if (ALunarLeviathan* Lv = ALunarLeviathan::Get(GetWorld())) { Lv->StartPeek(); }
		Beacon->SetLightColor(FLinearColor(1.f, 0.1f, 0.05f));
		return;
	}
	Eco->BaseO2 = FMath::Min(LunarPower::O2Cap(Eco), Eco->BaseO2 + 4.0);
	Eco->Energy = FMath::Min(LunarPower::EnergyCap(Eco), Eco->Energy + 10.0);
	Eco->AddCredits(600); Eco->RecordIncome(600);
	if (Me) { Me->Battery = 100.f; Me->O2 = 100.f; }
	Eco->SetLevel(TEXT("rivets"), Eco->GetLevel(TEXT("rivets")) + 60);   // speciální nýty do nýtovačky jen odsud a ze zakázek
	Eco->ShowMessage(FText::FromString(TEXT("ZÁSOBY: 4 kg kyslíku a 10 kWh do základny, 600 kr, plná láhev, baterka a 60 speciálních nýtů. Firma děkuje za spolehlivost.")), 6.f);
	LunarAudio::Play2D(this, TEXT("SFX_Upgrade"), 0.7f);
}

void ALunarSupply::Tick(float Dt)
{
	Super::Tick(Dt);
	ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	const ADayNightDirector* DN = TActorIterator<ADayNightDirector>(GetWorld()) ? *TActorIterator<ADayNightDirector>(GetWorld()) : nullptr;
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const APawn* Me = PC ? PC->GetPawn() : nullptr;
	if (!Eco || !DN || !Me || Eco->IsMenuOpen() || ALunarDayOne::IsActive(GetWorld())) { return; }
	if (DropIn > 0.f) { DropIn -= Dt; if (DropIn <= 0.f && State == 0) { Land(false); } }
	const bool bDark = DN->IsDark();
	if (!bDark && bWasDark && State == 3) { State = 0; for (UStaticMeshComponent* C : { Rocket, Crate, Lid, Beam }) { C->SetVisibility(false, true); } Rocket->SetCollisionEnabled(ECollisionEnabled::NoCollision); }   // ráno odvezou
	bWasDark = bDark;
	FakeRoll -= Dt;
	if (FakeRoll <= 0.f) // raketa, kterou nikdo neposlal: v noci od 4. dne, velká událost režie
	{
		FakeRoll = 60.f;
		if (State == 0 && bDark && DN->GetDay() >= 4 && Eco->GetLevel(TEXT("fake_rocket_day")) < DN->GetDay() - 1 && FMath::FRand() < 0.2f && ALunarDread::Ask(GetWorld(), EDread::Major, TEXT("cizí raketa")))
		{
			Eco->SetLevel(TEXT("fake_rocket_day"), DN->GetDay()); Land(true);
		}
	}
	if (State == 0) { return; }
	T += Dt;
	if (State == 1) // sestup: 14 s z 300 m, zpomaluje, plamen a světlo, pak náraz
	{
		const float A = FMath::Clamp(T / 14.f, 0.f, 1.f), H = 30000.f * FMath::Square(1.f - A);
		Rocket->SetWorldLocationAndRotation(Ground + Up * H, Rot);
		Rocket->SetCollisionEnabled(A < 1.f ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics);
		Flame->SetRelativeScale3D(FVector(0.8f, 0.8f, 1.5f + FMath::FRand() * 1.4f));
		FlameLight->SetIntensity(20000.f * (0.7f + 0.3f * FMath::FRand()));
		if (A >= 1.f)
		{
			State = 2; Flame->SetVisibility(false); FlameLight->SetIntensity(0.f);
			Crate->SetVisibility(true); Lid->SetVisibility(true); Beam->SetVisibility(true);
			LunarAudio::Play2D(this, TEXT("SFX_Cine_Boom"), FVector::Dist(Me->GetActorLocation(), Ground) < 6000.f ? 0.8f : 0.35f, 0.7f);
		}
	}
	Beacon->SetIntensity(FMath::Fmod(T, 1.2f) < 0.3f ? 3000.f : 0.f);
	if (State == 3 && LidT < 1.f) { LidT += Dt * 1.5f; Lid->SetWorldLocationAndRotation(Crate->GetComponentLocation() + Up * (60.f * LidT) + Rot.RotateVector(FVector(-70.f * LidT, 0.f, 0.f)), Rot * FQuat(FVector::RightVector, -1.2f * LidT)); }
	if (State == 2 && FVector::Dist(Me->GetActorLocation(), Crate->GetComponentLocation()) < 250.f && PC->WasInputKeyJustPressed(EKeys::E)) { Open(); }
}

void ALunarSupply::Draw(ALunarHUD* H)
{
	UCanvas* C = H ? H->GetCv() : nullptr;
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const APawn* Me = PC ? PC->GetPawn() : nullptr;
	if (!C || !Me || State != 2 || !Crate || FVector::Dist(Me->GetActorLocation(), Crate->GetComponentLocation()) > 250.f) { return; }
	const float S = C->SizeY / 720.f;
	UFont* F = ALunarHUD::TermFont();
	const FString P = TEXT("[E] otevřít bednu se zásobami");
	float TW = 0.f, TH = 0.f; C->StrLen(F, P, TW, TH); TW *= 0.6f * S;
	H->DrawRect(FLinearColor(0.02f, 0.015f, 0.01f, 0.8f), C->SizeX * 0.5f - TW * 0.5f - 12.f * S, C->SizeY * 0.62f - 6.f * S, TW + 24.f * S, 34.f * S);
	H->DrawText(P, FLinearColor(1.f, 0.62f, 0.16f), C->SizeX * 0.5f - TW * 0.5f, C->SizeY * 0.62f, F, 0.6f * S);
}

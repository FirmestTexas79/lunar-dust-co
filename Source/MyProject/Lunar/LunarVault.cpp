#include "Lunar/LunarVault.h"
#include "Lunar/LunarPlanet.h"
#include "Lunar/LunarHUD.h"
#include "Lunar/LunarAudio.h"
#include "Lunar/LunarFear.h"
#include "Lunar/LunarVisual.h"
#include "Lunar/LunarEconomySubsystem.h"
#include "MyProjectCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/AudioComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Engine/StaticMesh.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Camera/PlayerCameraManager.h"
#include "EngineUtils.h"
#include "UnrealClient.h"
#include "TimerManager.h"
#include "HAL/IConsoleManager.h"

namespace
{
	ALunarPlanet* VPlanet(const UWorld* W) { return W && TActorIterator<ALunarPlanet>(const_cast<UWorld*>(W)) ? *TActorIterator<ALunarPlanet>(const_cast<UWorld*>(W)) : nullptr; }
	// Z Blenderu (make_vault_blender.py): metry -> cm, Y se při importu FBX zrcadlí.
	const FVector VCryst[3] = { FVector(-1151.f, -437.f, -601.f), FVector(-313.f, 77.f, -1050.f), FVector(-3404.f, 700.f, -2342.f) };
	const FVector VChamber(-2400.f, 0.f, -2160.f);
	const FVector VShaft(0.f, 0.f, -230.f);
	const FVector VDoor(500.f, 0.f, 520.f), VBook(0.f, 0.f, 181.5f), VRift(-260.f, 0.f, 440.f), VOrrery(60.f, 0.f, 690.f);
	const float VRingOff[5] = { 14.f, 8.f, 2.f, -4.f, 18.f };
	const float VTurns[5] = { 3.f, -2.f, 4.f, -3.f, 1.5f };
	const FRotator VOrrBase[5] = { FRotator(10.f, 90.f, 45.f), FRotator(-40.f, -30.f, 20.f), FRotator(30.f, 60.f, 0.f), FRotator(90.f, 0.f, 0.f), FRotator::ZeroRotator };
	const float VOrrW[5] = { 0.35f, -0.5f, 0.62f, -0.8f, 0.4f };
	const TCHAR* const VLines[] = {
		TEXT("...ČTENÁŘI. Neboj se. Kdybych ti chtěl ublížit, nemusel bych mluvit."),
		TEXT("Byl jsem tu dřív, než se Měsíc utrhl od Země. Tahle kostka ležela na dně oceánu, který se teprve učil být mokrý."),
		TEXT("Pak do Země narazil cizí svět. Kus se odtrhl a odletěl vzhůru. A s ním já, Kodex a všechno, co jste si nestihli zapsat."),
		TEXT("Měsíc, který zametáš, patří Cthulhuovi. Odjakživa. Je to jeho noční stolek."),
		TEXT("Tvůj šéf Elon Tusk s ním hrál Magic: The Gathering. O Mars. Cthulhu hrál modro-černou kontrolu. Tusk si balíček koupil hotový a pak tvrdil, že ho postavil sám."),
		TEXT("Prohrál. Mars nemá, tak dluh splácí úklidem Cthulhuova stolku. Tedy... ty ho splácíš. Zametač číslo %d."),
		TEXT("Prach, který vysaješ, Tusk prodává dole na Zemi. Dělá z něj čipy a lidé si je kupují do hlavy. Dluh splácí a ještě na tom vydělá."),
		TEXT("Jenže měsíční prach jsou Cthulhuovy sny. Tusk prodává cizí sny. Na splátky. S předplatným."),
		TEXT("Bytosti, které tě v noci sledují? Ta na obloze jen počítá hvězdy, aby žádná neutekla. Ten, co píše do prachu, je notář. Píše dlužní úpis."),
		TEXT("Ten, co chodí blíž, když se nedíváš, je inspektor. Hledá zloděje snů. Zatím našel jen tebe, protože Tusk sem nikdy nepřiletěl."),
		TEXT("Nejsme zlí, Čtenáři. Jsme údržba vesmíru. Někdo musí hlídat, aby se hvězdy neodšroubovaly."),
		TEXT("Čupakabra pije kozí krev. Sasquatch se schovává v lese. Kraken potápí lodě. Čtyři jezdci apokalypsy mají aspoň pevný harmonogram."),
		TEXT("Elon Tusk je horší než oni všichni dohromady. Oni aspoň neprodávají vstupenky."),
		TEXT("Kodex, který držíš, je návod, jak sestavit Mechanického Boha. Tusk ho chce. Proto platí zametače, aby kopali."),
		TEXT("Zametej dál, Čtenáři. Ale až se tě zeptá, co jsi našel pod Obrazcem..."),
		TEXT("...řekni mu, že jen prach.") };
	constexpr int32 VNumLines = UE_ARRAY_COUNT(VLines);
	float Ease(float A) { A = FMath::Clamp(A, 0.f, 1.f); return A * A * (3.f - 2.f * A); }
	TArray<FString> Wrap(const FString& S, int32 Max)
	{
		TArray<FString> Out; FString Cur; TArray<FString> Words; S.ParseIntoArray(Words, TEXT(" "));
		for (const FString& Wd : Words) { if (Cur.Len() + Wd.Len() + 1 > Max && !Cur.IsEmpty()) { Out.Add(Cur); Cur.Reset(); } Cur += (Cur.IsEmpty() ? TEXT("") : TEXT(" ")) + Wd; }
		if (!Cur.IsEmpty()) { Out.Add(Cur); }
		return Out;
	}
}

ALunarVault::ALunarVault()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

ALunarVault* ALunarVault::Get(const UWorld* W)
{
	return W && TActorIterator<ALunarVault>(const_cast<UWorld*>(W)) ? *TActorIterator<ALunarVault>(const_cast<UWorld*>(W)) : nullptr;
}

FVector ALunarVault::L2W(const FVector& Local, bool bChamber) const
{
	return bChamber && Chamber ? Chamber->GetComponentTransform().TransformPosition(Local) : GetActorTransform().TransformPosition(Local);
}

void ALunarVault::Build(ALunarPlanet* Pl)
{
	const FVector G = ALunarPlanet::GlyphCenter();
	SetActorLocationAndRotation(Pl->SurfacePoint(G), FRotationMatrix::MakeFromZ(G).ToQuat());
	auto Mk = [&](USceneComponent* Parent, const TCHAR* Name, bool bCollide) -> UStaticMeshComponent*
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
		C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Art/Meshes/SM_%s.SM_%s"), Name, Name)));
		C->SetupAttachment(Parent); C->SetCollisionProfileName(bCollide ? TEXT("BlockAll") : TEXT("NoCollision")); C->RegisterComponent(); return C;
	};
	auto Light = [&](USceneComponent* Parent, const FVector& At, const FLinearColor& Col, float I, float R) -> UPointLightComponent*
	{
		UPointLightComponent* L = NewObject<UPointLightComponent>(this); L->SetupAttachment(Parent); L->SetRelativeLocation(At);
		L->SetLightColor(Col); L->SetIntensity(I); L->SetAttenuationRadius(R); L->SetCastShadows(false); L->RegisterComponent(); return L;
	};
	Hole = Mk(RootComponent, TEXT("Vault_Hole"), false);
	Cave = Mk(RootComponent, TEXT("Vault_Cave"), true); Cave->bCastShadowAsTwoSided = true; Cave->bNeverDistanceCull = true;
	Light(RootComponent, FVector(60.f, -60.f, -170.f), FLinearColor(1.f, 0.62f, 0.3f), 1500.f, 900.f);     // lucerna pod světlíkem
	Chamber = NewObject<USceneComponent>(this); Chamber->SetupAttachment(RootComponent);
	const FVector UpC = (VChamber - FVector(0.f, 0.f, -15000.f)).GetSafeNormal();
	Chamber->SetRelativeLocationAndRotation(VChamber, FRotationMatrix::MakeFromZX(UpC, FVector::ForwardVector).ToQuat()); Chamber->RegisterComponent();
	Shell = Mk(Chamber, TEXT("Vault_Shell"), true); Shell->bCastShadowAsTwoSided = true;
	Light(Chamber, FVector(900.f, 300.f, 1100.f), FLinearColor(0.35f, 0.5f, 0.75f), 2500.f, 2600.f);      // studené světlo v dómu
	RoomLight = Light(Chamber, FVector(0.f, 0.f, 880.f), FLinearColor(0.9f, 0.8f, 0.6f), 300.f, 1100.f);
	for (int32 I = 0; I < 3; ++I)
	{
		Cryst.Add(Mk(RootComponent, TEXT("Vault_Crystal"), false)); Cryst[I]->SetRelativeLocation(VCryst[I] + FVector(0.f, 0.f, 4.f)); Cryst[I]->SetRelativeScale3D(FVector(1.6f)); LunarVisual::Tint(Cryst[I], FLinearColor(0.2f, 0.55f, 1.f), 6.f);
		CrLights.Add(Light(RootComponent, VCryst[I] + FVector(0.f, 0.f, 45.f), FLinearColor(0.2f, 0.5f, 1.f), 1200.f, 650.f));
	}
	static const TCHAR* const RN[5] = { TEXT("Vault_Ring0"), TEXT("Vault_Ring1"), TEXT("Vault_Ring2"), TEXT("Vault_Ring3"), TEXT("Vault_Core") };
	for (int32 I = 0; I < 5; ++I)
	{
		Rings.Add(Mk(Chamber, RN[I], true));
		DoorTf.Add(FTransform(FQuat::Identity, VDoor + FVector(VRingOff[I], 0.f, 0.f)));
		Rings[I]->SetRelativeTransform(DoorTf[I]);
	}
	for (int32 K = 0; K < 3; ++K)
	{
		const float A = FMath::DegreesToRadians(90.f + 120.f * K);
		UStaticMeshComponent* S = Mk(Rings[4], TEXT("Vault_Crystal"), false);
		S->SetRelativeLocationAndRotation(FVector(14.f, -FMath::Cos(A) * 36.f, FMath::Sin(A) * 36.f), FRotator(-90.f, 0.f, 0.f)); S->SetVisibility(false); LunarVisual::Tint(S, FLinearColor(0.2f, 0.55f, 1.f), 8.f);
		Sockets.Add(S);
	}
	CoreLight = Light(Rings[4], FVector(80.f, 0.f, 0.f), FLinearColor(0.2f, 0.5f, 1.f), 0.f, 900.f);
	Book = Mk(Chamber, TEXT("Vault_Book"), false); Book->SetRelativeLocationAndRotation(VBook, FRotator(0.f, 0.f, 0.f));
	Cover = Mk(Book, TEXT("Vault_BookCover"), false); Cover->SetRelativeLocation(FVector(0.f, 17.f, 2.4f));
	RiftRoot = NewObject<USceneComponent>(this); RiftRoot->SetupAttachment(Chamber); RiftRoot->SetRelativeLocation(VRift); RiftRoot->RegisterComponent();
	Rift = Mk(RiftRoot, TEXT("Vault_Rift"), false); Rift->SetRelativeScale3D(FVector(1.05f));
	static const FVector EyeAt[11] = { FVector(42.f, 0.f, 30.f), FVector(34.f, 42.f, 118.f), FVector(32.f, -40.f, 92.f), FVector(30.f, -30.f, -88.f), FVector(32.f, 44.f, -40.f), FVector(26.f, 18.f, 188.f), FVector(28.f, -8.f, -160.f),
		FVector(10.f, 150.f, 170.f), FVector(5.f, -165.f, 60.f), FVector(15.f, 135.f, -150.f), FVector(0.f, -120.f, 240.f) };
	static const float EyeS[11] = { 0.36f, 0.16f, 0.13f, 0.15f, 0.12f, 0.1f, 0.11f, 0.2f, 0.17f, 0.14f, 0.12f };
	for (int32 I = 0; I < 11; ++I)
	{
		UStaticMeshComponent* Sk = Mk(RiftRoot, TEXT("Vault_Socket"), false); Sk->SetRelativeLocation(EyeAt[I] - FVector(6.f, 0.f, 0.f));
		UStaticMeshComponent* E = Mk(RiftRoot, TEXT("Vault_Eye"), false); E->SetRelativeLocation(EyeAt[I]); E->SetRelativeScale3D(FVector(EyeS[I]));
		Sk->SetRelativeScale3D(FVector(EyeS[I])); Eyes.Add(E); Eyes.Add(Sk); Blink.Add(FMath::FRandRange(0.5f, 4.f));
	}
	for (int32 C = 0; C < 6; ++C)
	{
		const float A = FMath::DegreesToRadians(15.f + 60.f * C);
		const FVector Dir = FVector(0.55f, FMath::Cos(A), FMath::Sin(A) * 0.8f).GetSafeNormal();
		USceneComponent* Parent = RiftRoot;
		for (int32 J = 0; J < 6; ++J)
		{
			UStaticMeshComponent* S = Mk(Parent, TEXT("Vault_TentSeg"), false);
			if (J == 0) { S->SetRelativeLocationAndRotation(FVector(8.f, FMath::Cos(A) * 70.f, FMath::Sin(A) * 185.f), FRotationMatrix::MakeFromZ(Dir).Rotator()); S->SetRelativeScale3D(FVector(0.85f)); }
			else { S->SetRelativeLocation(FVector(0.f, 0.f, 98.f)); S->SetRelativeScale3D(FVector(0.8f)); }
			Segs.Add(S); Parent = S;
		}
	}
	RiftLight = Light(RiftRoot, FVector(120.f, 0.f, 0.f), FLinearColor(0.35f, 1.f, 0.3f), 0.f, 1400.f);
	Void = LunarAudio::MakeLoop(RiftRoot, TEXT("SFX_Void_Loop"), 0.7f, 3000.f);
	RiftRoot->SetVisibility(false, true);
	bBuilt = true;
}

void ALunarVault::Persist()
{
	ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	if (!Eco) { return; }
	int32 Bits = 0; for (int32 I = 0; I < 3; ++I) { if (Cryst.IsValidIndex(I) && !Cryst[I]->IsVisible()) { Bits |= 1 << I; } }
	Eco->SetLevel(TEXT("vault_cr"), Bits); Eco->SetLevel(TEXT("vault_open"), State >= 1 ? 1 : 0);
}

void ALunarVault::GiveCrystals()
{
	for (int32 I = 0; I < 3; ++I) { Cryst[I]->SetVisibility(false); CrLights[I]->SetIntensity(0.f); }
	Persist();
}

void ALunarVault::OpenNow()
{
	if (!bBuilt) { return; }
	GiveCrystals(); State = 1; OT = 0.f;
	for (UStaticMeshComponent* S : Sockets) { S->SetVisibility(true); }
	LunarAudio::Play2D(this, TEXT("SFX_Unlock"), 0.9f, 0.7f);
	Persist();
}

void ALunarVault::StartBook()
{
	if (!bBuilt) { return; }
	if (State < 2) { State = 2; OT = 20.f; for (UStaticMeshComponent* S : Sockets) { S->SetVisibility(true); } GiveCrystals(); }
	Phase = 1; PT = 0.f; Line = 0; LineT = 0.f;
	LunarAudio::Play2D(this, TEXT("SFX_Metal_Drag"), 0.6f, 1.4f);
}

void ALunarVault::ResetAll()
{
	State = 0; OT = 0.f; Phase = 0;
	for (int32 I = 0; I < 3; ++I) { Cryst[I]->SetVisibility(true); CrLights[I]->SetIntensity(1200.f); }
	for (int32 I = 0; I < 5; ++I) { Rings[I]->SetRelativeTransform(DoorTf[I]); Rings[I]->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics); }
	for (UStaticMeshComponent* S : Sockets) { S->SetVisibility(false); }
	CoreLight->SetIntensity(0.f); Cover->SetRelativeRotation(FRotator::ZeroRotator); RiftRoot->SetVisibility(false, true);
	if (ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>()) { Eco->SetLevel(TEXT("vault_elder"), 0); }
	Persist();
}

void ALunarVault::PlaceLocal(const FVector& At, const FVector& Look, bool bChamber, float Pitch)
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	AMyProjectCharacter* Me = PC ? Cast<AMyProjectCharacter>(PC->GetPawn()) : nullptr;
	const ALunarPlanet* Pl = VPlanet(GetWorld());
	if (!Me || !Pl) { return; }
	const FVector A = L2W(At, bChamber), L = L2W(Look, bChamber), Up = (A - Pl->Center()).GetSafeNormal();
	FVector Flat = L - A; Flat = (Flat - Up * FVector::DotProduct(Flat, Up)).GetSafeNormal();
	Me->SetActorLocation(A, false, nullptr, ETeleportType::TeleportPhysics);
	if (!Flat.IsNearlyZero()) { Me->SetActorRotation(FRotationMatrix::MakeFromXZ(Flat, Up).Rotator()); }
	Me->GetCharacterMovement()->StopMovementImmediately();
	Me->PlanetLookDown(Pitch);
}

void ALunarVault::Face(const FVector& Target, float Pitch)
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	AMyProjectCharacter* Me = PC ? Cast<AMyProjectCharacter>(PC->GetPawn()) : nullptr;
	const ALunarPlanet* Pl = VPlanet(GetWorld());
	if (!Me || !Pl) { return; }
	const FVector A = Me->GetActorLocation(), Up = (A - Pl->Center()).GetSafeNormal();
	FVector Flat = Target - A; Flat = (Flat - Up * FVector::DotProduct(Flat, Up)).GetSafeNormal();
	if (!Flat.IsNearlyZero()) { Me->SetActorRotation(FRotationMatrix::MakeFromXZ(Flat, Up).Rotator()); }
	Me->PlanetLookDown(Pitch);
}

void ALunarVault::GoHole() { PlaceLocal(FVector(700.f, 0.f, 150.f), FVector::ZeroVector, false, 12.f); }
void ALunarVault::GoDown() { PlaceLocal(VShaft + FVector(0.f, 0.f, 100.f), VShaft + FVector(0.f, -500.f, -60.f), false, 5.f); }
void ALunarVault::GoDoor() { PlaceLocal(FVector(1100.f, 0.f, 110.f), VDoor, true, -12.f); }
void ALunarVault::GoBook() { PlaceLocal(FVector(150.f, 0.f, 165.f), VBook, true, 25.f); }

void ALunarVault::Teleport(int32 Where)
{
	if (Where == 1) { GoDown(); LunarAudio::Play2D(this, TEXT("SFX_Amb_Creak"), 0.7f, 0.6f); }
	else
	{
		PlaceLocal(FVector(380.f, 160.f, 140.f), FVector(1200.f, 300.f, 0.f), false, 0.f);
		LunarAudio::Play2D(this, TEXT("SFX_Hatch"), 0.5f, 0.7f);
	}
}

void ALunarVault::TickRift(float Dt, const FVector& EyeW)
{
	for (int32 I = 0; I < Eyes.Num(); I += 2)   // oči sledují hráče a mrkají
	{
		UStaticMeshComponent* E = Eyes[I]; const int32 K = I / 2;
		const FVector To = EyeW - E->GetComponentLocation();
		E->SetWorldRotation(FRotationMatrix::MakeFromXZ(To, RiftRoot->GetUpVector()).Rotator());
		Blink[K] -= Dt;
		float Lid = 1.f;
		if (Blink[K] < 0.f) { const float B = -Blink[K] / 0.22f; Lid = FMath::Abs(B * 2.f - 1.f); if (B >= 1.f) { Blink[K] = FMath::FRandRange(1.2f, 5.f) * (K == 0 ? 1.6f : 1.f); } }
		const float S = E->GetRelativeScale3D().X;
		E->SetRelativeScale3D(FVector(S, S, S * FMath::Max(0.06f, Lid)));
	}
	for (int32 I = 0; I < Segs.Num(); ++I)       // chapadla: vlna od kořene ke špičce
	{
		const int32 C = I / 6, J = I % 6;
		if (J == 0) { continue; }
		const float Ph = C * 1.7f;
		Segs[I]->SetRelativeRotation(FRotator(22.f * FMath::Sin(T * 1.3f + J * 0.8f + Ph), 0.f, 18.f * FMath::Sin(T * 0.9f + J * 0.6f + Ph * 2.f)));
	}
	Rift->SetRelativeScale3D(FVector(1.05f) * FVector(1.f + 0.05f * FMath::Sin(T * 3.f), 1.f + 0.04f * FMath::Sin(T * 2.3f + 1.f), 1.f + 0.02f * FMath::Sin(T * 1.7f)));
	RiftLight->SetIntensity((Phase == 4 ? 3500.f : 2000.f) * (0.75f + 0.25f * FMath::Sin(T * 2.1f)));
}

void ALunarVault::Tick(float Dt)
{
	Super::Tick(Dt);
	ALunarPlanet* Pl = VPlanet(GetWorld());
	ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	AMyProjectCharacter* Me = PC ? Cast<AMyProjectCharacter>(PC->GetPawn()) : nullptr;
	if (!Pl || !Eco || !Me) { return; }
	if (!bBuilt) { Build(Pl); }
	if (!bLoaded)
	{
		bLoaded = true;
		const int32 Bits = Eco->GetLevel(TEXT("vault_cr"));
		for (int32 I = 0; I < 3; ++I) { if (Bits & (1 << I)) { Cryst[I]->SetVisibility(false); CrLights[I]->SetIntensity(0.f); } }
		if (Eco->GetLevel(TEXT("vault_open"))) { State = 2; OT = 20.f; for (UStaticMeshComponent* S : Sockets) { S->SetVisibility(true); } }
	}
	T += Dt;
	const FVector P = Me->GetActorLocation();
	const bool bUnder = FVector::Dist(P, Pl->Center()) < FVector::Dist(GetActorLocation(), Pl->Center()) - 150.0;
	const bool bE = PC->WasInputKeyJustPressed(EKeys::E) && !Eco->IsMenuOpen();
	// přechod tmou (dolů / nahoru)
	if (FadeTo)
	{
		const float Before = Fade; Fade += Dt * 1.6f;
		if (Before < 0.5f && Fade >= 0.5f) { Teleport(FadeTo); }
		if (Fade >= 1.f) { FadeTo = 0; Fade = 0.f; }
	}
	else if (bE && !bUnder && FVector::Dist(P, GetActorLocation()) < 450.f) { FadeTo = 1; Fade = 0.f; }
	else if (bE && bUnder && FVector::Dist(P, L2W(VShaft, false)) < 260.f) { FadeTo = 2; Fade = 0.f; }
	// krystaly
	for (int32 I = 0; I < 3; ++I)
	{
		if (!Cryst[I]->IsVisible()) { continue; }
		CrLights[I]->SetIntensity(1000.f + 300.f * FMath::Sin(T * 2.f + I));
		Cryst[I]->AddLocalRotation(FRotator(0.f, Dt * 20.f, 0.f));
		if (bE && FVector::Dist(P, Cryst[I]->GetComponentLocation()) < 230.f)
		{
			Cryst[I]->SetVisibility(false); CrLights[I]->SetIntensity(0.f); Persist();
			int32 N = 0; for (int32 K = 0; K < 3; ++K) { N += Cryst[K]->IsVisible() ? 0 : 1; }
			LunarAudio::Play2D(this, TEXT("SFX_Upgrade"), 0.6f, 0.6f);
			Eco->ShowMessage(FText::FromString(FString::Printf(TEXT("MODRÝ KRYSTAL (%d/3). Je teplý a tiše bzučí. Ve dveřích kostky jsou tři prázdná lůžka."), N)), 6.f);
		}
	}
	// dveře: vložit krystaly, otáčení obručí, odpojení, orloj
	const FVector DoorW = L2W(VDoor, true);
	if (State == 0 && bE && FVector::Dist(P, DoorW) < 520.f)
	{
		int32 N = 0; for (int32 K = 0; K < 3; ++K) { N += Cryst[K]->IsVisible() ? 0 : 1; }
		if (N == 3) { OpenNow(); }
		else { Eco->ShowMessage(FText::FromString(FString::Printf(TEXT("Ve středu dveří jsou tři prázdná lůžka. Krystaly: %d/3. Hledej v jeskyni."), N)), 5.f); LunarAudio::Play2D(this, TEXT("SFX_Clunk"), 0.4f, 0.6f); }
	}
	if (State >= 1)
	{
		OT += Dt;
		CoreLight->SetIntensity(FMath::Min(1.f, OT) * (2200.f + 500.f * FMath::Sin(T * 3.f)));
		RoomLight->SetIntensity(State == 2 ? 1400.f : 300.f + 1100.f * FMath::Clamp((OT - 9.f) / 3.f, 0.f, 1.f));
		const float Spin = Ease((OT - 1.2f) / 7.8f);
		if (State == 1 && OT > 1.2f && OT < 9.f) { ClunkT -= Dt; if (ClunkT <= 0.f) { ClunkT = 0.85f; LunarAudio::PlayAt(this, TEXT("SFX_Clunk"), DoorW, 0.8f, 3500.f); } }
		if (State == 1 && OT - Dt < 1.2f && OT >= 1.2f) { LunarAudio::Play2D(this, TEXT("SFX_Quake_Loop"), 0.4f, 0.5f); }
		if (State == 1 && OT - Dt < 9.f && OT >= 9.f) { LunarAudio::Play2D(this, TEXT("SFX_Door_Open"), 0.9f, 0.5f); for (UStaticMeshComponent* R : Rings) { R->SetCollisionEnabled(ECollisionEnabled::NoCollision); } }
		for (int32 I = 0; I < 5; ++I)
		{
			const FQuat Door = FQuat(FVector::ForwardVector, VTurns[I] * 2.f * PI * Spin);
			const float Tt = State == 2 ? T : OT;
			const FQuat Orr = FQuat(FVector::UpVector, VOrrW[I] * Tt) * VOrrBase[I].Quaternion() * FQuat(FVector::ForwardVector, 0.6f * VOrrW[I] * Tt);
			const float D = State == 2 ? 1.f : Ease((OT - 9.f - I * 0.35f) / 3.f);
			const FVector Loc = FMath::Lerp(DoorTf[I].GetLocation(), VOrrery, D) + FVector(0.f, 0.f, 120.f * FMath::Sin(D * PI));
			Rings[I]->SetRelativeLocationAndRotation(Loc, FQuat::Slerp(Door, Orr, D));
		}
		if (State == 1 && OT > 13.5f) { State = 2; Persist(); Eco->ShowMessage(FText::FromString(TEXT("Obruče visí nad podstavcem a otáčejí se jako orloj. Uprostřed leží kniha.")), 6.f); }
	}
	// Kodex a Prastarý
	const FVector BookW = Book->GetComponentLocation();
	if (Phase == 0 && State == 2 && bE && FVector::Dist(P, BookW) < 260.f) { StartBook(); }
	else if (Phase > 0)
	{
		PT += Dt;
		if (Phase == 1) { Cover->SetRelativeRotation(FQuat(FVector::ForwardVector, PI * Ease(PT / 1.2f)).Rotator()); if (PT > 1.3f) { Phase = 2; PT = 0.f; LunarAudio::Play2D(this, TEXT("SFX_Amb_Whisper"), 0.6f, 0.8f); } }
		else if (Phase == 2) { if ((PT > 2.f && bE) || PT > (bTest ? 3.f : 14.f)) { Phase = 3; PT = 0.f; RiftRoot->SetVisibility(true, true); Face(L2W(VRift, true), -14.f); LunarAudio::Play2D(this, TEXT("SFX_Cine_Crack"), 1.f, 0.6f); LunarAudio::SetOn(Void, true, 1.f); } }
		else if (Phase == 3) { if (PT > 3.f) { Phase = 4; PT = 0.f; Line = 0; LineT = 0.f; LunarAudio::Play2D(this, TEXT("SFX_Amb_Whisper"), 0.9f, 0.5f); } }
		else if (Phase == 4)
		{
			LineT += Dt;
			if ((LineT > 1.2f && bE) || LineT > (bTest ? 2.5f : 16.f)) { ++Line; LineT = 0.f; LunarAudio::Play2D(this, TEXT("SFX_Amb_Whisper"), 0.4f, 0.6f + 0.05f * (Line % 5)); }
			if (Line >= VNumLines || FVector::Dist(P, BookW) > 2500.f) { Phase = 5; PT = 0.f; LunarAudio::Play2D(this, TEXT("SFX_Cine_Boom"), 0.6f, 0.5f); }
		}
		else if (Phase == 5 && PT > 2.5f)
		{
			Phase = 0; RiftRoot->SetVisibility(false, true); LunarAudio::SetOn(Void, false, 1.f); Cover->SetRelativeRotation(FRotator::ZeroRotator);
			if (!Eco->GetLevel(TEXT("vault_elder"))) { Eco->SetLevel(TEXT("vault_elder"), 1); ALunarHUD::Achieve(9); }
			Eco->ShowMessage(FText::FromString(TEXT("Trhlina se zavřela. Kodex je zase jen kniha. Prach na tvých rukávech ale chvíli svítí.")), 7.f);
		}
		if (Phase >= 3)
		{
			const float S = Phase == 3 ? Ease(PT / 2.5f) : Phase == 5 ? 1.f - Ease(PT / 2.2f) : 1.f;
			RiftRoot->SetRelativeScale3D(FVector(1.f, FMath::Max(0.02f, S), 0.45f + 0.55f * S));
			TickRift(Dt, PC->PlayerCameraManager ? PC->PlayerCameraManager->GetCameraLocation() : P);
		}
	}
}

void ALunarVault::DrawPrompt(ALunarHUD* H, const FString& Text) const
{
	UCanvas* C = H->GetCv(); const float S = C->SizeY / 720.f; UFont* F = ALunarHUD::TermFont();
	float TW = 0.f, TH = 0.f; C->StrLen(F, Text, TW, TH); TW *= 0.6f * S;
	H->DrawRect(FLinearColor(0.02f, 0.015f, 0.01f, 0.8f), C->SizeX * 0.5f - TW * 0.5f - 12.f * S, C->SizeY * 0.62f - 6.f * S, TW + 24.f * S, 34.f * S);
	H->DrawText(Text, FLinearColor(1.f, 0.62f, 0.16f), C->SizeX * 0.5f - TW * 0.5f, C->SizeY * 0.62f, F, 0.6f * S);
}

void ALunarVault::Draw(ALunarHUD* H)
{
	UCanvas* C = H ? H->GetCv() : nullptr;
	const ALunarPlanet* Pl = VPlanet(GetWorld());
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const APawn* Me = PC ? PC->GetPawn() : nullptr;
	if (!C || !Pl || !Me || !bBuilt) { return; }
	const float S = C->SizeY / 720.f; UFont* F = ALunarHUD::TermFont();
	const FVector P = Me->GetActorLocation();
	const bool bUnder = FVector::Dist(P, Pl->Center()) < FVector::Dist(GetActorLocation(), Pl->Center()) - 150.0;
	if (FadeTo) { H->DrawRect(FLinearColor(0.f, 0.f, 0.f, 1.f - FMath::Abs(Fade - 0.5f) * 2.f), 0.f, 0.f, C->SizeX, C->SizeY); return; }
	if (Phase == 0)
	{
		if (!bUnder && FVector::Dist(P, GetActorLocation()) < 450.f) { DrawPrompt(H, TEXT("[E] sestoupit do trhliny")); }
		else if (bUnder && FVector::Dist(P, L2W(VShaft, false)) < 260.f) { DrawPrompt(H, TEXT("[E] vylézt nahoru")); }
		else if (State == 0 && FVector::Dist(P, L2W(VDoor, true)) < 520.f) { DrawPrompt(H, TEXT("[E] dveře kostky (tři lůžka)")); }
		else if (State == 2 && FVector::Dist(P, Book->GetComponentLocation()) < 260.f) { DrawPrompt(H, TEXT("[E] otevřít Kodex")); }
		else { for (int32 I = 0; I < 3; ++I) { if (Cryst[I]->IsVisible() && FVector::Dist(P, Cryst[I]->GetComponentLocation()) < 230.f) { DrawPrompt(H, TEXT("[E] vzít modrý krystal")); break; } } }
		return;
	}
	if (Phase == 2)   // stránky Kodexu
	{
		H->DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.75f), 0.f, 0.f, C->SizeX, C->SizeY);
		const float PH = 560.f * S, PW = PH * 0.8f, X0 = C->SizeX * 0.5f - PW, Y0 = 50.f * S;
		H->DrawRect(FLinearColor(0.18f, 0.11f, 0.04f, 1.f), X0 - 14.f * S, Y0 - 14.f * S, PW * 2.f + 28.f * S, PH + 28.f * S);
		if (UTexture2D* L = H->UiTex(TEXT("vault_page_l"))) { H->DrawTexture(L, X0, Y0, PW, PH, 0.f, 0.f, 1.f, 1.f); }
		if (UTexture2D* R = H->UiTex(TEXT("vault_page_r"))) { H->DrawTexture(R, X0 + PW, Y0, PW, PH, 0.f, 0.f, 1.f, 1.f); }
		H->DrawRect(FLinearColor(0.05f, 0.03f, 0.01f, 1.f), C->SizeX * 0.5f - 3.f * S, Y0, 6.f * S, PH);
		H->DrawText(TEXT("KODEX NEKONEČNA  -  jak sestavit Mechanického Boha"), FLinearColor(1.f, 0.75f, 0.35f), X0, Y0 + PH + 22.f * S, F, 0.6f * S);
		if (PT > 2.f) { H->DrawText(TEXT("[E] číst dál"), FLinearColor(0.7f, 0.6f, 0.45f), X0 + PW * 2.f - 120.f * S, Y0 + PH + 22.f * S, F, 0.55f * S); }
		// písmena na stránkách se hýbou
		const float Gl = 0.12f + 0.1f * FMath::Sin(PT * 5.f);
		H->DrawRect(FLinearColor(0.2f, 1.f, 0.4f, Gl * FMath::Clamp(PT / 4.f, 0.f, 1.f)), X0, Y0, PW * 2.f, PH);
		return;
	}
	if (Phase >= 3)   // telepatie: zelená mlha na okrajích, glyfy se skládají do slov
	{
		const float A = Phase == 3 ? FMath::Clamp(PT / 3.f, 0.f, 1.f) : Phase == 5 ? 1.f - FMath::Clamp(PT / 2.5f, 0.f, 1.f) : 1.f;
		const float Pulse = 0.5f + 0.5f * FMath::Sin(T * 1.7f);
		for (int32 K = 0; K < 6; ++K)
		{
			const float Bw = (40.f + 22.f * K) * S, Al = A * (0.11f + 0.05f * Pulse);
			H->DrawRect(FLinearColor(0.02f, 0.12f, 0.04f, Al), 0.f, 0.f, Bw, C->SizeY); H->DrawRect(FLinearColor(0.02f, 0.12f, 0.04f, Al), C->SizeX - Bw, 0.f, Bw, C->SizeY);
			H->DrawRect(FLinearColor(0.02f, 0.12f, 0.04f, Al), 0.f, 0.f, C->SizeX, Bw * 0.6f); H->DrawRect(FLinearColor(0.02f, 0.12f, 0.04f, Al), 0.f, C->SizeY - Bw * 0.6f, C->SizeX, Bw * 0.6f);
		}
		if (Phase == 4 && Line < VNumLines)
		{
			FString Txt = VLines[Line];
			if (Txt.Contains(TEXT("%d"))) { Txt = Txt.Replace(TEXT("%d"), *FString::FromInt(ALunarFear::Sweeper(GetWorld()))); }
			static const TCHAR Gly[] = TEXT("#$%&*+=?@<>/\\|~^{}[]");
			const int32 Shown = FMath::FloorToInt(LineT * 45.f);
			FRandomStream R(FMath::FloorToInt(T * 14.f) + Line * 97);
			FString Out = Txt;
			for (int32 I = 0; I < Out.Len(); ++I) { if (I >= Shown && Out[I] != TEXT(' ')) { Out[I] = Gly[R.RandRange(0, UE_ARRAY_COUNT(Gly) - 2)]; } }
			const TArray<FString> Rows = Wrap(Out, 62);
			const float Y0 = C->SizeY * 0.66f, RowH = 30.f * S;
			H->DrawRect(FLinearColor(0.f, 0.02f, 0.f, 0.55f), C->SizeX * 0.5f - 470.f * S, Y0 - 44.f * S, 940.f * S, (Rows.Num() * 30.f + 64.f) * S);
			H->DrawText(TEXT("PRASTARÝ"), FLinearColor(0.45f, 1.f, 0.35f, 0.6f + 0.4f * Pulse), C->SizeX * 0.5f - 450.f * S, Y0 - 36.f * S, F, 0.55f * S);
			for (int32 I = 0; I < Rows.Num(); ++I)
			{
				const float Jx = FMath::Sin(T * 7.f + I) * 1.5f * S;
				H->DrawText(Rows[I], FLinearColor(0.6f, 1.f, 0.55f), C->SizeX * 0.5f - 450.f * S + Jx, Y0 + I * RowH, F, 0.62f * S);
			}
			if (LineT > 1.2f) { H->DrawText(TEXT("[E] dál"), FLinearColor(0.35f, 0.7f, 0.35f), C->SizeX * 0.5f + 380.f * S, Y0 + Rows.Num() * RowH + 2.f * S, F, 0.5f * S); }
		}
	}
}

// lunar.vault give|open|book|reset|hole|down|door|bookpos
static FAutoConsoleCommandWithWorldAndArgs GVaultCmd(TEXT("lunar.vault"), TEXT("lunar.vault give|open|book|reset|hole|down|door|bookpos"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
	{
		ALunarVault* V = ALunarVault::Get(W); if (!V || !A.Num()) { return; }
		const FString C = A[0];
		if (C == TEXT("give")) { V->GiveCrystals(); } else if (C == TEXT("open")) { V->OpenNow(); } else if (C == TEXT("book")) { V->StartBook(); }
		else if (C == TEXT("reset")) { V->ResetAll(); } else if (C == TEXT("hole")) { V->GoHole(); } else if (C == TEXT("down")) { V->GoDown(); }
		else if (C == TEXT("door")) { V->GoDoor(); } else if (C == TEXT("bookpos")) { V->GoBook(); }
	}));

// lunar.vaulttest: trhlina, jeskyně, krystal, dveře a otáčení obručí, orloj, Kodex, Prastarý (screenshoty vault_*.png)
static FAutoConsoleCommandWithWorld GVaultTest(TEXT("lunar.vaulttest"), TEXT("Vault test"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* W)
	{
		static FTimerHandle H1; static int32 N = 0; N = 0;
		W->GetTimerManager().SetTimer(H1, FTimerDelegate::CreateLambda([W]()
		{
			++N;
			ALunarVault* V = ALunarVault::Get(W);
			auto Shot = [&](const TCHAR* Name) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Screenshots/vault_%02d_%s.png"), N, Name), true, false); };
			if (!V) { if (N > 40) { W->GetTimerManager().ClearTimer(H1); } return; }
			V->bTest = true;
			switch (N)
			{
			case 6: V->ResetAll(); V->GoHole(); break;
			case 8: Shot(TEXT("hole")); break;
			case 9: V->GoDown(); break;
			case 10: Shot(TEXT("shaft")); break;
			case 11: case 13: case 15:
			{
				static const TCHAR* const Grp[3][7] = { { TEXT("StaticMeshActor"), TEXT(""), TEXT(""), TEXT(""), TEXT(""), TEXT(""), TEXT("") },
					{ TEXT("LunarStation"), TEXT("LunarHideSpot"), TEXT("BP_Nest_C"), TEXT("DustZone"), TEXT("QuestGiver"), TEXT("LunarVending"), TEXT("LunarVehicle") },
					{ TEXT("LunarRadio"), TEXT("LunarMycelium"), TEXT("LunarDayOne"), TEXT("LunarAmbience"), TEXT("LunarTerrain"), TEXT("LunarSky"), TEXT("") } };
				const int32 G = (N - 11) / 2;
				for (TActorIterator<AActor> It(W); It; ++It) { const FString Cn = It->GetClass()->GetName(); for (const TCHAR* Gn : Grp[G]) { if (*Gn && Cn == Gn) { It->SetActorHiddenInGame(true); } } }
				break;
			}
			case 12: Shot(TEXT("hide_sma")); break;
			case 14: Shot(TEXT("hide_world")); break;
			case 16: Shot(TEXT("hide_misc")); break;
			case 17: GEngine->Exec(W, TEXT("ShowFlag.Translucency 1")); V->PlaceLocal(FVector(-941.f, -284.f, -516.f), VCryst[0], false, 15.f); break;
			case 18: Shot(TEXT("crystal")); break;
			case 19: V->PlaceLocal(FVector(-1100.f, -360.f, -1750.f), FVector(-1500.f, 0.f, -2000.f), false, 0.f); break;
			case 20: Shot(TEXT("passage")); break;
			case 21: V->GoDoor(); break;
			case 22: Shot(TEXT("door")); break;
			case 23: V->OpenNow(); break;
			case 27: Shot(TEXT("spin")); break;
			case 34: Shot(TEXT("detach")); break;
			case 37: V->PlaceLocal(FVector(380.f, 0.f, 420.f), VOrrery, true, -30.f); break;
			case 38: Shot(TEXT("orrery")); break;
			case 39: V->GoBook(); break;
			case 40: Shot(TEXT("pedestal")); break;
			case 41: V->StartBook(); break;
			case 44: Shot(TEXT("pages")); break;
			case 47: Shot(TEXT("rift")); break;
			case 50: Shot(TEXT("elder")); break;
			case 51: V->PlaceLocal(FVector(-20.f, 330.f, 165.f), FVector(-260.f, 0.f, 420.f), true, -8.f); break;
			case 52: Shot(TEXT("elder_side")); break;
			case 53:
			{
				const APawn* Me = W->GetFirstPlayerController() ? W->GetFirstPlayerController()->GetPawn() : nullptr;
				UE_LOG(LogTemp, Display, TEXT("Lunar: vaulttest state=%d phase=%d line=%d me=%s"), V->State, V->Phase, V->Line, Me ? *Me->GetActorLocation().ToString() : TEXT("-"));
				W->GetTimerManager().ClearTimer(H1); GEngine->Exec(W, TEXT("quit")); break;
			}
			default: break;
			}
		}), 1.f, true);
	}));

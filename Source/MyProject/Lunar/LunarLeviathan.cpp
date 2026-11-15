#include "Lunar/LunarLeviathan.h"
#include "Lunar/LunarPower.h"
#include "Lunar/LunarPlanet.h"
#include "Lunar/LunarDread.h"
#include "Lunar/LunarAudio.h"
#include "Lunar/LunarVisual.h"
#include "Lunar/LunarDayOne.h"
#include "Lunar/DayNightDirector.h"
#include "Lunar/LunarEconomySubsystem.h"
#include "MyProjectCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Engine/Engine.h"
#include "UnrealClient.h"
#include "TimerManager.h"
#include "Lunar/LunarHUD.h"
#include "Lunar/LunarAmbience.h"
#include "Engine/DirectionalLight.h"
#include "Components/SpotLightComponent.h"

float ALunarLeviathan::SunShade = 1.f;

ALunarLeviathan::ALunarLeviathan()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

ALunarLeviathan* ALunarLeviathan::Get(const UWorld* W)
{
	return W && TActorIterator<ALunarLeviathan>(const_cast<UWorld*>(W)) ? *TActorIterator<ALunarLeviathan>(const_cast<UWorld*>(W)) : nullptr;
}

void ALunarLeviathan::Show(bool bOn)
{
	if (!Body)
	{
		auto Mk = [&](const TCHAR* M, const FVector& Loc, float S) -> UStaticMeshComponent*
		{
			UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
			C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, M)); C->SetupAttachment(RootComponent);
			C->SetRelativeLocation(Loc); C->SetRelativeScale3D(FVector(S));
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetCastShadow(false); C->bNeverDistanceCull = true; C->SetBoundsScale(4.f);
			C->RegisterComponent(); return C;
		};
		Body = Mk(TEXT("/Game/Art/Meshes/SM_Leviathan.SM_Leviathan"), FVector::ZeroVector, 1.f);
		Halo = Mk(TEXT("/Game/Art/Meshes/SM_Leviathan_Halo.SM_Leviathan_Halo"), FVector::ZeroVector, 1.f);
		Eye = Mk(TEXT("/Engine/BasicShapes/Sphere.Sphere"), FVector(150.f, 0.f, 0.f), 1.1f);
		LunarVisual::Tint(Halo, FLinearColor(0.85f, 0.95f, 0.1f), 6.f);
		LunarVisual::Tint(Eye, FLinearColor(1.f, 0.85f, 0.2f), 25.f);
	}
	Body->SetVisibility(bOn); Halo->SetVisibility(bOn); Eye->SetVisibility(bOn);
}

bool ALunarLeviathan::Frame(APawn*& Me, FVector& P, FVector& U) const
{
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	Me = PC ? PC->GetPawn() : nullptr;
	const ALunarPlanet* Pl = TActorIterator<ALunarPlanet>(GetWorld()) ? *TActorIterator<ALunarPlanet>(GetWorld()) : nullptr;
	if (!Me || !Pl) { return false; }
	P = Me->GetActorLocation(); U = (P - Pl->Center()).GetSafeNormal();
	return true;
}

void ALunarLeviathan::TrailerPath(const FVector& InFrom, const FVector& InCtrl, const FVector& InTo, const FVector& InUp)
{
	From = InFrom; Ctrl = InCtrl; To = InTo; Up = InUp; Side = FVector::CrossProduct(InUp, (InTo - InFrom).GetSafeNormal()); Face = -Side;
	Mode = 1; T = 0.f; Len = 80.f; Prog = 0.f; Speed = 1.f; Look = 0.f; LitT = 0.f; StareT = -1.f; bNoticed = false;
	SetActorScale3D(FVector(1.f)); Show(false); ShowFlyer(true); TickFlyer();
}

void ALunarLeviathan::StartFly(bool bAhead)
{
	APawn* Me; FVector P, U;
	if (!Frame(Me, P, U)) { return; }
	FVector Away = bAhead ? Me->GetActorForwardVector() : FMath::VRand();
	// ve dne proletí přímo před Sluncem: na pár vteřin zastíní Měsíc i základnu
	const ADirectionalLight* SunA = TActorIterator<ADirectionalLight>(GetWorld()) ? *TActorIterator<ADirectionalLight>(GetWorld()) : nullptr;
	const ADayNightDirector* DN = TActorIterator<ADayNightDirector>(GetWorld()) ? *TActorIterator<ADayNightDirector>(GetWorld()) : nullptr;
	const FVector ToSun = SunA ? -SunA->GetActorForwardVector() : U;
	const bool bSun = !bAhead && SunA && DN && !DN->IsDark() && FVector::DotProduct(ToSun, U) > 0.2f;
	if (bSun) { Away = ToSun; }
	Away = (Away - U * FVector::DotProduct(Away, U)).GetSafeNormal();
	if (Away.IsNearlyZero()) { Away = FVector::CrossProduct(U, FVector::RightVector).GetSafeNormal(); }
	const FVector S = FVector::CrossProduct(U, Away);
	// oblouk přes oblohu: začne nízko nad obzorem, přepluje vysoko nad hlavou (asi 900 m) a zmizí za obzorem na druhé straně
	const FVector Mid = bSun ? P + ToSun * 95000.f : P + U * 90000.f + Away * 45000.f;   // střed oblouku, kterým projde hlava
	From = Mid - S * 420000.f - U * 60000.f + Away * 120000.f; To = Mid + S * 420000.f - U * 60000.f - Away * 60000.f;
	Ctrl = Mid * 2.f - (From + To) * 0.5f;   // Bézierova křivka projde v půlce přesně bodem Mid
	Up = U; Side = S; Face = -Away;
	Mode = 1; T = 0.f; Len = 80.f;   // pomalu: 80 s
	Prog = 0.f; Speed = 1.f; Look = 0.f; LitT = 0.f; StareT = -1.f; bNoticed = false;
	SetActorScale3D(FVector(1.f));
	Show(false); ShowFlyer(true); TickFlyer();
	LunarAudio::Play2D(this, TEXT("SFX_Leviathan"), 0.55f, 0.85f);
	UE_LOG(LogTemp, Display, TEXT("Lunar: leviathan fly"));
}

FVector ALunarLeviathan::PathAt(float A) const
{
	const float B = 1.f - A;
	return From * B * B + Ctrl * 2.f * A * B + To * A * A;   // kvadratická Bézierova křivka
}

void ALunarLeviathan::ShowFlyer(bool bOn)
{
	if (!FHead && bOn)
	{
		auto Mk = [&](const TCHAR* N) -> UStaticMeshComponent*
		{
			UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
			C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Art/Meshes/SM_%s.SM_%s"), N, N)));
			C->SetupAttachment(RootComponent); C->SetUsingAbsoluteLocation(true); C->SetUsingAbsoluteRotation(true); C->SetUsingAbsoluteScale(true);
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetCastShadow(false); C->bNeverDistanceCull = true; C->SetBoundsScale(6.f);
			C->RegisterComponent(); return C;
		};
		FHead = Mk(TEXT("Leviathan_Head")); FJaw = Mk(TEXT("Leviathan_Jaw")); FTail = Mk(TEXT("Leviathan_Tail"));
		for (int32 I = 0; I < 14; ++I) { FSegs.Add(Mk(TEXT("Leviathan_Seg"))); }
		for (int32 I = 0; I < 4; ++I) { FFins.Add(Mk(TEXT("Leviathan_Fin"))); }
		for (int32 I = 0; I < 6; ++I)
		{
			UStaticMeshComponent* E = Mk(TEXT("Leviathan_Seg")); E->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")));
			LunarVisual::Tint(E, FLinearColor(1.f, 0.85f, 0.2f), 25.f); FEyes.Add(E);
		}
	}
	if (!FHead) { return; }
	for (UStaticMeshComponent* C : { FHead, FJaw, FTail }) { C->SetVisibility(bOn); }
	for (UStaticMeshComponent* C : FSegs) { C->SetVisibility(bOn); }
	for (UStaticMeshComponent* C : FFins) { C->SetVisibility(bOn); }
	for (UStaticMeshComponent* C : FEyes) { C->SetVisibility(bOn); }
}

// Páteř sleduje oblouk; vlna běží od hlavy k ocasu (svisle jako velryba, trochu do boku), ploutve pomalu mávají ve vlně,
// tělo se v zatáčce naklání, čelist se občas pootevře. Všechno pomalé - stovky metrů těla se nedají hnout rychle.
void ALunarLeviathan::TickFlyer()
{
	if (!FHead) { return; }
	const float S = FScale, SegL = 600.f * S, PathLen = FMath::Max(1.f, float(FVector::Dist(From, Ctrl) + FVector::Dist(Ctrl, To)));
	const float AHead = FMath::Lerp(-0.08f, 1.25f, Prog / Len);
	const int32 N = FSegs.Num();
	TArray<FVector> Pts; Pts.SetNum(N + 2);
	float Acc = 0.f;
	for (int32 I = 0; I < N + 2; ++I)   // 0 = hlava, 1..N články, N+1 ocas
	{
		const float Taper = 1.f - 0.5f * FMath::Clamp(float(I - 1) / N, 0.f, 1.f);
		const float A = AHead - Acc / PathLen;
		const float Wave = FMath::Sin(0.55f * I - 0.9f * T), Wave2 = FMath::Sin(0.4f * I - 0.6f * T + 1.f);
		Pts[I] = PathAt(A) + Up * (220.f * S * Wave * (0.3f + 0.7f * FMath::Clamp(I / 4.f, 0.f, 1.f))) + Side * (90.f * S * Wave2);
		Acc += SegL * (I == 0 ? 1.f : Taper);
	}
	const FVector Fwd0 = (PathAt(AHead + 0.01f) - PathAt(AHead)).GetSafeNormal();
	const float Bank = 12.f * FMath::Sin(T * 0.25f);
	auto Orient = [&](const FVector& Dir) { return FQuat(Dir, FMath::DegreesToRadians(Bank)) * FRotationMatrix::MakeFromXZ(Dir, Up).ToQuat(); };
	// hlava: dívá se mírně dolů (k Měsíci), pomalu kývá
	FVector HD = (Pts[0] - Pts[1]).GetSafeNormal();
	if (Look > 0.f) // všiml si tě: hlava se pomalu stočí k hráči
	{
		FVector VE; FRotator R;
		if (const APlayerController* PC = GetWorld()->GetFirstPlayerController()) { PC->GetPlayerViewPoint(VE, R); HD = FMath::Lerp(HD, (VE - Pts[0]).GetSafeNormal(), Look * 0.85f).GetSafeNormal(); }
	}
	const FQuat HQ = Orient(HD) * FQuat(FVector::RightVector, FMath::DegreesToRadians(8.f + 6.f * FMath::Sin(T * 0.5f)));
	FHead->SetWorldLocationAndRotation(Pts[0], HQ); FHead->SetWorldScale3D(FVector(S * 1.3f));
	const float JawOpen = FMath::Max(FMath::Max(0.f, FMath::Sin(T * 0.22f)) * 22.f, Look * 34.f);
	FJaw->SetWorldLocationAndRotation(Pts[0] + HQ.RotateVector(FVector(0.f, 0.f, -160.f)) * S, HQ * FQuat(FVector::RightVector, FMath::DegreesToRadians(JawOpen))); FJaw->SetWorldScale3D(FVector(S * 1.3f));
	static const FVector EyeL[6] = { FVector(650.f, 210.f, 40.f), FVector(520.f, 210.f, 15.f), FVector(390.f, 210.f, -10.f), FVector(650.f, -210.f, 40.f), FVector(520.f, -210.f, 15.f), FVector(390.f, -210.f, -10.f) };
	for (int32 K = 0; K < 6; ++K) { FEyes[K]->SetWorldLocation(Pts[0] + HQ.RotateVector(EyeL[K] * 1.3f) * S); FEyes[K]->SetWorldScale3D(FVector(0.55f * S * (K % 3 == 0 ? 1.4f : 1.f) * (1.f + 1.1f * Look))); }
	for (int32 I = 0; I < N; ++I)
	{
		const float Taper = 1.f - 0.5f * float(I) / N;
		const FVector D = (Pts[I] - Pts[I + 1]).GetSafeNormal();   // článek I+1 míří k předchozímu
		FSegs[I]->SetWorldLocationAndRotation(Pts[I + 1], Orient(D)); FSegs[I]->SetWorldScale3D(FVector(S * Taper));
	}
	const FVector TD = (Pts[N - 1] - Pts[N]).GetSafeNormal();
	FTail->SetWorldLocationAndRotation(Pts[N], Orient(TD) * FQuat(FVector::RightVector, FMath::DegreesToRadians(18.f * FMath::Sin(0.55f * N - 0.9f * T)))); FTail->SetWorldScale3D(FVector(S * 0.5f));
	static const int32 FinSeg[2] = { 2, 5 };
	for (int32 K = 0; K < 4; ++K)
	{
		const int32 Sg = FinSeg[K / 2]; const float Sd = K % 2 ? -1.f : 1.f, Sz = (K / 2 == 0 ? 1.f : 0.7f) * (1.f - 0.5f * float(Sg) / N);
		const FQuat SQ = FSegs[Sg]->GetComponentQuat();
		const float Flap = 28.f * FMath::Sin(0.7f * T - 0.8f * Sg) + 6.f;   // pomalý mohutný mávnutí
		const FQuat Q = SQ * FQuat(FVector::ForwardVector, FMath::DegreesToRadians(Sd * Flap));
		FFins[K]->SetWorldLocationAndRotation(FSegs[Sg]->GetComponentLocation() + SQ.RotateVector(FVector(300.f, Sd * 260.f, 40.f)) * S * Sz, Q);
		FFins[K]->SetWorldScale3D(FVector(S * Sz, Sd * S * Sz, S * Sz));
	}
	(void)Fwd0;
	const float Dt = GetWorld()->GetDeltaSeconds();
	// stín: tělo zakryje Slunce (úhlová velikost článku proti směru ke Slunci)
	bool bCover = false;
	const ADirectionalLight* SunA = TActorIterator<ADirectionalLight>(GetWorld()) ? *TActorIterator<ADirectionalLight>(GetWorld()) : nullptr;
	FVector VE; FRotator ER;
	if (SunA && GetWorld()->GetFirstPlayerController())
	{
		GetWorld()->GetFirstPlayerController()->GetPlayerViewPoint(VE, ER);
		const FVector ToSun = -SunA->GetActorForwardVector();
		for (int32 I = 0; I < N + 1 && !bCover; ++I)
		{
			const FVector V = Pts[I] - VE; const float D = V.Size();
			bCover = D > 1.f && FMath::Acos(FMath::Clamp(FVector::DotProduct(V / D, ToSun), -1.f, 1.f)) < FMath::Atan(380.f * S / D);
		}
	}
	if (bCover && ShadeT <= 0.f) { if (ALunarAmbience* Am = ALunarAmbience::Get(GetWorld())) { Am->TestFlicker(); } LunarAudio::Play2D(this, TEXT("SFX_Leviathan"), 0.5f, 0.45f); }
	ShadeT = bCover ? 1.f : ShadeT - Dt;
	SunShade = FMath::FInterpTo(SunShade, bCover ? 0.06f : 1.f, Dt, bCover ? 3.f : 1.2f);
	for (const float Ts : { 26.f, 44.f }) { if (T >= Ts && T - Dt < Ts) { LunarAudio::Play2D(this, TEXT("SFX_Leviathan"), 0.7f, 0.5f); } }   // hluboký zpěv, když je nad hlavou
}

void ALunarLeviathan::StartPeek(bool bAtBase)
{
	APawn* Me; FVector P, U;
	if (!Frame(Me, P, U)) { return; }
	FVector F = Me->GetActorForwardVector(); F = (F - U * FVector::DotProduct(F, U)).GetSafeNormal();
	const ALunarPlanet* BPl = TActorIterator<ALunarPlanet>(GetWorld()) ? *TActorIterator<ALunarPlanet>(GetWorld()) : nullptr;
	if (bAtBase && BPl) { P = BPl->PoleTop(); U = FVector::UpVector; F = FVector(0.0, 1.0, 0.0); }   // za předním vchodem základny, čelem k ní
	From = P + F * 90000.f - U * 32000.f;   // 900 m před tebou, oko 320 m pod obzorem (schované za Měsícem)
	To = P + F * 90000.f + U * 3000.f;
	Up = U; Face = -F;
	Mode = 2; T = 0.f; Len = 24.f; ShowFlyer(false);
	SetActorScale3D(FVector(18.f));   // lebka přes 100 m, svatozář přes půl oblohy
	Show(true);
	LunarAudio::Play2D(this, TEXT("SFX_Leviathan"), 0.9f, 0.7f);
	UE_LOG(LogTemp, Display, TEXT("Lunar: leviathan peek"));
}

void ALunarLeviathan::Tick(float Dt)
{
	Super::Tick(Dt);
	ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	const ADayNightDirector* DN = TActorIterator<ADayNightDirector>(GetWorld()) ? *TActorIterator<ADayNightDirector>(GetWorld()) : nullptr;
	APawn* Me; FVector P, U;
	if (!Eco || !DN || !Frame(Me, P, U)) { return; }
	if (Mode == 0)
	{
		if (Eco->IsMenuOpen() || ALunarDayOne::IsActive(GetWorld())) { return; }
		const ALunarPlanet* Pl = TActorIterator<ALunarPlanet>(GetWorld()) ? *TActorIterator<ALunarPlanet>(GetWorld()) : nullptr;
		const bool bOut = Pl && !Pl->IsInBase(P);
		FlyIn -= bOut && DN->GetDay() >= 2 ? Dt : 0.f;
		if (FlyIn <= 0.f) { FlyIn = FMath::FRandRange(480.f, 840.f); StartFly(); return; }
		PeekRoll -= Dt;
		const ALunarPower* Pw = ALunarPower::Get(GetWorld());
		if (PeekRoll <= 0.f && Pw && Pw->bBurning && DN->IsDark() && DN->GetDay() >= 2) // reaktor svítí do tmy: bytost se chodí dívat na základnu
		{
			PeekRoll = 40.f;
			if (FMath::FRand() < 0.35f && ALunarDread::Ask(GetWorld(), EDread::Minor, TEXT("bytost: reaktor ji láká"))) { StartPeek(true); Eco->ShowMessage(FText::FromString(TEXT("Reaktor svítí do tmy. Nad obzorem se něco zvedlo a dívá se na základnu.")), 6.f); }
			return;
		}
		if (PeekRoll <= 0.f)
		{
			PeekRoll = 45.f;
			if (bOut && DN->IsDark() && DN->GetDay() >= 3 && ALunarDread::Ask(GetWorld(), EDread::Major, TEXT("bytost za obzorem"))) { StartPeek(); }
		}
		return;
	}
	T += Dt;
	const float A = FMath::Clamp(T / Len, 0.f, 1.f);
	FVector Loc;
	if (Mode == 1)
	{
		AMyProjectCharacter* Ch = Cast<AMyProjectCharacter>(Me);
		if (!bNoticed && Ch && Ch->bFlash && FHead) // baterka míří na hlavu nebo tělo (kužel ~5°)
		{
			FVector VE; FRotator R; GetWorld()->GetFirstPlayerController()->GetPlayerViewPoint(VE, R);
			bool bHit = false;
			for (int32 I = -1; I < FSegs.Num() && !bHit; I += 3)
			{
				const FVector V = (I < 0 ? FHead : FSegs[I])->GetComponentLocation() - VE;
				bHit = FVector::DotProduct(V.GetSafeNormal(), R.Vector()) > FMath::Cos(FMath::DegreesToRadians(5.f));
			}
			LitT = bHit ? LitT + Dt : FMath::Max(0.f, LitT - Dt * 0.5f);
			if (LitT > 1.2f) { Notice(); }
		}
		if (StareT >= 0.f) // zpomalí na pětinu, 4 s se otáčí, zírá, po 11 s se odvrátí a zrychlí
		{
			StareT += Dt;
			Look = StareT < 4.f ? FMath::SmoothStep(0.f, 4.f, StareT) : StareT < 11.f ? 1.f : 1.f - FMath::SmoothStep(11.f, 15.f, StareT);
			Speed = FMath::FInterpTo(Speed, StareT < 12.f ? 0.18f : 1.f, Dt, 0.8f);
			if (StareT > 16.f) { StareT = -1.f; Look = 0.f; }
		}
		Prog += Dt * Speed;
		TickFlyer();
		if (Prog >= Len) { Mode = 0; ShowFlyer(false); SunShade = 1.f; }
		return;
	}
	else // vynoří se (8 s), zírá (8 s), zapadne (8 s)
	{
		const float H = T < 8.f ? FMath::SmoothStep(0.f, 1.f, T / 8.f) : T < 16.f ? 1.f : 1.f - FMath::SmoothStep(0.f, 1.f, (T - 16.f) / 8.f);
		Loc = FMath::Lerp(From, To, H);
		Face = (P - Loc - Up * FVector::DotProduct(P - Loc, Up)).GetSafeNormal();
		if (Eye) { Eye->SetRelativeScale3D(FVector(T > 8.f && T < 16.f ? 1.4f + 0.2f * FMath::Sin(T * 9.f) : 1.1f)); }
	}
	SetActorLocationAndRotation(Loc, FRotationMatrix::MakeFromXZ(Face, Up).Rotator() + FRotator(0.f, 0.f, 4.f * FMath::Sin(T * 0.4f)));
	if (Halo) { Halo->SetRelativeRotation(FRotator(0.f, 0.f, T * 6.f)); }
	if (T >= Len) { Mode = 0; Show(false); }
}

void ALunarLeviathan::Notice()
{
	if (Mode != 1 || bNoticed) { return; }
	bNoticed = true; StareT = 0.f;
	LunarAudio::Play2D(this, TEXT("SFX_Leviathan"), 1.f, 0.38f);
	if (AMyProjectCharacter* Ch = Cast<AMyProjectCharacter>(GetWorld()->GetFirstPlayerController() ? GetWorld()->GetFirstPlayerController()->GetPawn() : nullptr))
	{
		Ch->bFlash = false; if (Ch->Flash) { Ch->Flash->SetVisibility(false); }   // baterka zhasne sama
	}
	if (ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>())
	{
		Eco->SetLevel(TEXT("lev_lit"), Eco->GetLevel(TEXT("lev_lit")) + 1);
		Eco->ShowMessage(FText::FromString(TEXT("...")), 3.f, TEXT("blip_ghost"));
	}
	ALunarHUD::Achieve(10);
	UE_LOG(LogTemp, Display, TEXT("Lunar: leviathan noticed"));
}

static FAutoConsoleCommandWithWorldAndArgs GSkyCmd(TEXT("lunar.sky"), TEXT("lunar.sky fly|peek - bytost z oblohy"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
	{
		ALunarLeviathan* L = ALunarLeviathan::Get(W);
		if (!L || !A.Num()) { return; }
		if (A[0] == TEXT("fly")) { L->StartFly(); } else if (A[0] == TEXT("notice")) { L->Notice(); } else { L->StartPeek(); }
	}));

// lunar.leviathantest: průlet a vynoření za obzorem, screenshoty lev_*.png
static FAutoConsoleCommandWithWorld GLevTest(TEXT("lunar.leviathantest"), TEXT("Leviathan test"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* W)
	{
		static FTimerHandle H1; static int32 N = 0; N = 0;
		W->GetTimerManager().SetTimer(H1, FTimerDelegate::CreateLambda([W]()
		{
			++N;
			ALunarLeviathan* L = ALunarLeviathan::Get(W);
			auto Shot = [&](const TCHAR* Nm) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Screenshots/lev_%02d_%s.png"), N, Nm), true, false); };
			if (!L) { return; }
			if (N == 1) { GEngine->Exec(W, TEXT("lunar.night")); GEngine->Exec(W, TEXT("lunar.dig ash")); }
			auto LookUp = [&](float Deg) { if (APlayerController* PC = W->GetFirstPlayerController()) { if (AMyProjectCharacter* Me = Cast<AMyProjectCharacter>(PC->GetPawn())) { Me->PlanetLookDown(-Deg); } } };
			if (N == 3) { LookUp(4.f); L->StartPeek(); }
			if (N == 6) { Shot(TEXT("peek_rise")); }
			if (N == 10) { Shot(TEXT("peek_stare")); }
			if (N == 13) // vyrytý obrazec pod prachem: z výšky dolů (testovací pozice má Měsíc skoro celý uklizený)
			{
				const ALunarPlanet* Pl = TActorIterator<ALunarPlanet>(W) ? *TActorIterator<ALunarPlanet>(W) : nullptr;
				APlayerController* PC = W->GetFirstPlayerController();
				AMyProjectCharacter* Me = PC ? Cast<AMyProjectCharacter>(PC->GetPawn()) : nullptr;
				if (Pl && Me)
				{
					const FVector G = ALunarPlanet::GlyphCenter();
					const FVector East = FVector::CrossProduct(FVector::UpVector, G).GetSafeNormal(), North = FVector::CrossProduct(G, East);
					Me->SetActorLocation(Pl->SurfacePoint(G) + G * 7000.f - North * 4000.f, false, nullptr, ETeleportType::TeleportPhysics);
					Me->SetActorRotation(FRotationMatrix::MakeFromXZ(North, G).Rotator());
					Me->PlanetLookDown(60.f);
				}
			}
			if (N == 14) { Shot(TEXT("glyph")); }
			if (N == 20) { LookUp(35.f); L->StartFly(true); L->Prog = L->T = 28.f; }
			if (N == 22) { Shot(TEXT("fly_a")); L->Notice(); }
			if (N == 25) { Shot(TEXT("fly_b")); }
			if (N == 28) { Shot(TEXT("fly_stare")); UE_LOG(LogTemp, Display, TEXT("Lunar: leviathantest noticed=%d prog=%.1f t=%.1f"), L->bNoticed, L->T, L->T); }
			if (N == 29) { L->Mode = 0; GEngine->Exec(W, TEXT("lunar.day")); }
			if (N == 30) { L->StartFly(); L->Prog = L->T = 34.5f; LookUp(50.f); }
			if (N == 32) { Shot(TEXT("shade")); }
			if (N == 31) { UE_LOG(LogTemp, Display, TEXT("Lunar: leviathantest day shade=%.2f"), ALunarLeviathan::SunShade); }
			if (N == 33) { if (!GIsEditor) { FPlatformMisc::RequestExit(false); } }
		}), 1.5f, true, 4.f);
	}));

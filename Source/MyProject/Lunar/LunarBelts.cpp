#include "Lunar/LunarBelts.h"
#include "Lunar/LunarPlanet.h"
#include "Lunar/LunarStation.h"
#include "Lunar/LunarEconomySubsystem.h"
#include "Lunar/LunarVisual.h"
#include "MyProjectCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "TimerManager.h"

ALunarBelts::ALunarBelts()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Ghost = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Ghost"));
	Ghost->SetupAttachment(RootComponent);
	Ghost->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Ghost->SetCastShadow(false);
	Ghost->SetVisibility(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (Cube.Succeeded()) { Ghost->SetStaticMesh(Cube.Object); }
}

void ALunarBelts::Snap(const FVector& P, FVector& OutPos, FVector& OutUp) const
{
	const ALunarPlanet* Pl = Planet.Get();
	if (!Pl) { OutPos = P; OutUp = FVector::UpVector; return; }
	const FVector Rad = (P - Pl->Center()).GetSafeNormal();
	OutPos = Pl->Center() + Rad * Pl->SurfaceRadius(Rad);
	OutUp = Pl->IsOnPlatform(OutPos) ? FVector::UpVector : Rad;
}

bool ALunarBelts::CanAccept(const FSeg& S, float T) const
{
	for (const FItem& It : S.Items) { if (FMath::Abs(It.P - T) < BeltGap) { return false; } }
	return true;
}

void ALunarBelts::Place(FItem& It, const FSeg& S)
{
	if (!It.M) { return; }
	const FVector Pos = S.Pos + S.Dir * ((It.P - 0.5f) * BeltLen) + S.Up * 34.f;
	It.M->SetWorldLocationAndRotation(Pos, FRotationMatrix::MakeFromXZ(S.Dir, S.Up).Rotator());
}

void ALunarBelts::AddItem(FSeg& S, float T, UStaticMeshComponent* M)
{
	int32 At = 0;
	while (At < S.Items.Num() && S.Items[At].P > T) { ++At; } // seřazeno od předního
	S.Items.Insert({ T, M }, At);
	Place(S.Items[At], S);
}

int32 ALunarBelts::Nearest(const FVector& P, float MaxDist, float& OutT) const
{
	int32 Best = -1; float BestD = MaxDist;
	for (int32 I = 0; I < Segs.Num(); ++I)
	{
		const FSeg& S = Segs[I];
		if (!S.bAlive) { continue; }
		const float T = FMath::Clamp(static_cast<float>(FVector::DotProduct(P - Back(S), S.Dir)) / BeltLen, 0.f, 1.f);
		const float D = static_cast<float>(FVector::Dist(P, Back(S) + S.Dir * (T * BeltLen)));
		if (D < BestD) { BestD = D; Best = I; OutT = T; }
	}
	return Best;
}

// Propojení nového kusu: konec na začátek (řetěz), nebo bokem do těla jiného pásu (do hlavního pásu se zasune); obojím směrem.
void ALunarBelts::Link(int32 Id)
{
	FSeg& N = Segs[Id];
	for (int32 I = 0; I < Segs.Num(); ++I)
	{
		if (I == Id || !Segs[I].bAlive) { continue; }
		FSeg& X = Segs[I];
		const float Dot = static_cast<float>(FVector::DotProduct(N.Dir, X.Dir));
		if (N.Next < 0 && Dot > 0.3f && FVector::Dist(Front(N), Back(X)) < 40.f) { N.Next = I; N.T = 0.f; }
		if (X.Next < 0 && Dot > 0.3f && FVector::Dist(Front(X), Back(N)) < 40.f) { X.Next = Id; X.T = 0.f; }
		if (FMath::Abs(Dot) < 0.7f)
		{
			if (N.Next < 0) // nový pás se opírá čelem o bok X
			{
				const float T = static_cast<float>(FVector::DotProduct(Front(N) - Back(X), X.Dir)) / BeltLen;
				if (T > 0.1f && T < 0.9f && FVector::Dist(Front(N), Back(X) + X.Dir * (T * BeltLen)) < 60.f) { N.Next = I; N.T = T; }
			}
			if (X.Next < 0) // X se opírá čelem o bok nového pásu
			{
				const float T = static_cast<float>(FVector::DotProduct(Front(X) - Back(N), N.Dir)) / BeltLen;
				if (T > 0.1f && T < 0.9f && FVector::Dist(Front(X), Back(N) + N.Dir * (T * BeltLen)) < 60.f) { X.Next = Id; X.T = T; }
			}
		}
	}
}

int32 ALunarBelts::AddSeg(const FVector& WorldPos, const FVector& Dir)
{
	FSeg S;
	Snap(WorldPos, S.Pos, S.Up);
	S.Dir = (Dir - S.Up * FVector::DotProduct(Dir, S.Up)).GetSafeNormal();
	if (S.Dir.IsNearlyZero()) { S.Dir = FVector::CrossProduct(S.Up, FVector::RightVector).GetSafeNormal(); }
	S.Mesh = NewObject<UStaticMeshComponent>(this);
	S.Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Art/Meshes/SM_Belt.SM_Belt")));
	S.Mesh->SetupAttachment(RootComponent);
	S.Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision); // po pásech se chodí; cíl se hledá výpočtem
	S.Mesh->SetCastShadow(false);
	S.Mesh->RegisterComponent();
	S.Mesh->SetWorldLocationAndRotation(S.Pos, FRotationMatrix::MakeFromXZ(S.Dir, S.Up).Rotator());
	Segs.Add(S);
	Link(Segs.Num() - 1);
	return Segs.Num() - 1;
}

void ALunarBelts::Remove(int32 Id)
{
	FSeg& S = Segs[Id];
	for (FItem& It : S.Items) { if (It.M) { It.M->DestroyComponent(); } }
	S.Items.Reset();
	if (S.Mesh) { S.Mesh->DestroyComponent(); S.Mesh = nullptr; }
	S.bAlive = false;
	for (FSeg& X : Segs) { if (X.Next == Id) { X.Next = -1; } }
	if (LastId == Id) { LastId = -1; }
}

bool ALunarBelts::PutCanister(const FVector& Aim)
{
	float T = 0.f;
	const int32 Id = Nearest(Aim, 70.f, T);
	if (Id < 0 || !CanAccept(Segs[Id], T)) { return false; }
	UStaticMeshComponent* M = NewObject<UStaticMeshComponent>(this);
	M->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")));
	M->SetupAttachment(RootComponent);
	M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	M->SetCastShadow(false);
	M->SetWorldScale3D(FVector(0.25f, 0.25f, 0.4f)); // kanystr 40 cm
	M->RegisterComponent();
	LunarVisual::Tint(M, FLinearColor(1.f, 0.38f, 0.04f));
	AddItem(Segs[Id], T, M);
	return true;
}

void ALunarBelts::Tick(float Dt)
{
	Super::Tick(Dt);
	for (int32 I = 0; I < Segs.Num(); ++I)
	{
		FSeg& S = Segs[I];
		if (!S.bAlive || S.Items.Num() == 0) { continue; }
		for (int32 K = 0; K < S.Items.Num(); ++K)
		{
			const float Limit = K == 0 ? 1.f : S.Items[K - 1].P - BeltGap;
			S.Items[K].P = FMath::Max(S.Items[K].P, FMath::Min(S.Items[K].P + Dt / BeltTimeS, Limit));
		}
		if (S.Items[0].P >= 1.f) // přední zboží na konci kusu: na další kus, nebo do stanice
		{
			bool bDone = false;
			if (S.Next >= 0 && Segs[S.Next].bAlive)
			{
				FSeg& N = Segs[S.Next];
				if (CanAccept(N, S.T)) { UStaticMeshComponent* M = S.Items[0].M; S.Items.RemoveAt(0); AddItem(N, S.T, M); bDone = true; }
			}
			else
			{
				for (const FSink& K : Sinks)
				{
					if (K.S.IsValid() && FVector::Dist(Front(S), K.P) < 100.f) { K.S->Receive(1.0); if (S.Items[0].M) { S.Items[0].M->DestroyComponent(); } S.Items.RemoveAt(0); bDone = true; break; }
				}
			}
			(void)bDone;
		}
		for (FItem& It : S.Items) { Place(It, S); }
	}
}

void ALunarBelts::HideGhost() { if (Ghost) { Ghost->SetVisibility(false); } }

void ALunarBelts::BuildTick(APlayerController* PC, AMyProjectCharacter* Ch, ULunarEconomySubsystem* Eco, bool bHeld, bool bRemove, bool bRotate, int32 BuyN)
{
	if (BuyN > 0)
	{
		const double Cost = 20.0 * BuyN;
		if (Eco->GetCredits() >= Cost) { Eco->AddCredits(-Cost); Eco->AddStock(1, BuyN); }
		else { Eco->ShowMessage(FText::FromString(FString::Printf(TEXT("Na to potřebuješ %.0f kreditů."), Cost)), 3.f); }
	}
	if (bRotate) { BuildRot = (BuildRot + 1) & 3; }
	FVector VL; FRotator VR;
	PC->GetPlayerViewPoint(VL, VR);
	FHitResult H;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(BeltAim), false, Ch);
	if (!Planet.IsValid() || !GetWorld()->LineTraceSingleByChannel(H, VL, VL + VR.Vector() * 650.f, ECC_Visibility, Q)) { HideGhost(); return; }
	const FVector A = H.ImpactPoint;
	if (bRemove)
	{
		float T = 0.f;
		const int32 Id = Nearest(A, 80.f, T);
		if (Id >= 0) { Remove(Id); Eco->AddStock(1, 1); }
		return;
	}
	// kam se postaví další kus: pokračování řetězu (rovně nebo o 90°), nebo nový začátek pod mířidlem
	FVector Pos, Up, Dir; bool bOk = true;
	if (LastId >= 0 && Segs[LastId].bAlive && FVector::Dist(Front(Segs[LastId]), A) <= 300.f)
	{
		const FSeg& X = Segs[LastId];
		const FVector Fr = Front(X), To = (A - Fr).GetSafeNormal();
		float BestDot = -2.f; FVector Best = X.Dir;
		for (const float Ang : { 0.f, 90.f, -90.f })
		{
			const FVector D = X.Dir.RotateAngleAxis(Ang, X.Up);
			const float Dt = static_cast<float>(FVector::DotProduct(D, To));
			if (Dt > BestDot) { BestDot = Dt; Best = D; }
		}
		if (FVector::Dist(Fr, A) < 70.f) { HideGhost(); return; } // ještě jsi nedotáhl kurzor dál
		Snap(Fr + Best * (BeltLen * 0.5f), Pos, Up);
		Dir = Best;
	}
	else
	{
		LastId = -1;
		Snap(A, Pos, Up);
		FVector D0 = VR.Vector() - Up * FVector::DotProduct(VR.Vector(), Up);
		if (D0.IsNearlyZero()) { D0 = FVector::CrossProduct(Up, FVector::RightVector); }
		Dir = D0.GetSafeNormal().RotateAngleAxis(90.f * BuildRot, Up);
		// začátek poblíž volného konce pásu: naváže na něj
		for (int32 I = 0; I < Segs.Num(); ++I)
		{
			if (Segs[I].bAlive && Segs[I].Next < 0 && FVector::Dist(Front(Segs[I]), A) < 120.f) { LastId = I; HideGhost(); return; }
		}
	}
	Dir = (Dir - Up * FVector::DotProduct(Dir, Up)).GetSafeNormal();
	for (const FSeg& S : Segs) { if (S.bAlive && FVector::Dist(S.Pos, Pos) < 40.f) { bOk = false; } }
	if (Ghost)
	{
		Ghost->SetVisibility(true);
		Ghost->SetWorldLocationAndRotation(Pos + Up * 3.f, FRotationMatrix::MakeFromXZ(Dir, Up).Rotator());
		Ghost->SetWorldScale3D(FVector(1.f, 0.9f, 0.04f));
		LunarVisual::Tint(Ghost, bOk && Eco->GetStock(1) > 0 ? FLinearColor(0.1f, 0.9f, 0.3f) : FLinearColor(0.9f, 0.1f, 0.1f));
	}
	if (bHeld && bOk)
	{
		if (Eco->GetStock(1) <= 0) { Eco->ShowMessage(FText::FromString(TEXT("Došly pásy. Kup další klávesou B (Shift = 10).")), 3.f); return; }
		const int32 Id = AddSeg(Pos, Dir);
		Eco->AddStock(1, -1);
		LastId = Segs[Id].Next >= 0 ? -1 : Id;
	}
}

// lunar.belttest: hlavní pás od vstupu stanice (6 kusů) a boční větev (3 kusy) do jeho třetího kusu; po jednom kanystru na každý konec.
// Za pár sekund musí oba dojet a prodat se (kredity +10).
static FAutoConsoleCommandWithWorld GBeltTest(TEXT("lunar.belttest"), TEXT("Headless check of gridless belts, side merge and the dust station"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* W)
	{
		static FTimerHandle H1, H2;
		W->GetTimerManager().SetTimer(H1, FTimerDelegate::CreateLambda([W]()
		{
			ALunarBelts* B = TActorIterator<ALunarBelts>(W) ? *TActorIterator<ALunarBelts>(W) : nullptr;
			ALunarStation* St = nullptr;
			for (ALunarStation* S : TActorRange<ALunarStation>(W)) { if (S->Kind == 2) { St = S; } }
			ULunarEconomySubsystem* Eco = W->GetSubsystem<ULunarEconomySubsystem>();
			if (!B || !St || !Eco) { UE_LOG(LogTemp, Display, TEXT("Lunar: belttest missing belts/station")); return; }
			const FVector Mouth = St->GetActorLocation() + FVector(140, 0, 0), Dn(-1, 0, 0);
			TArray<FVector> Main, Side;
			for (int32 K = 5; K >= 0; --K) { Main.Add(Mouth + FVector(50 + 100 * K, 0, 0)); }
			for (int32 K = 2; K >= 0; --K) { Side.Add(Mouth + FVector(250, 100 + 100 * K, 0)); }
			for (const FVector& P : Main) { B->AddSeg(P, Dn); }
			for (const FVector& P : Side) { B->AddSeg(P, FVector(0, -1, 0)); }
			const bool b1 = B->PutCanister(Mouth + FVector(600, 0, 0)), b2 = B->PutCanister(Mouth + FVector(250, 300, 0));
			UE_LOG(LogTemp, Display, TEXT("Lunar: belttest placed main=%d side=%d put=%d,%d credits=%.1f"), Main.Num(), Side.Num(), b1, b2, Eco->GetCredits());
			static int32 N = 0;
			W->GetTimerManager().SetTimer(H2, FTimerDelegate::CreateLambda([W]()
			{
				ULunarEconomySubsystem* E = W->GetSubsystem<ULunarEconomySubsystem>();
				UE_LOG(LogTemp, Display, TEXT("Lunar: belttest t=%d credits=%.1f"), N * 2, E->GetCredits());
				if (++N > 7) { FPlatformMisc::RequestExit(false); }
			}), 2.f, true);
		}), 6.f, false);
	}));

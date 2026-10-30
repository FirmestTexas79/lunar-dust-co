#include "Lunar/LunarRobots.h"
#include "Lunar/LunarPlanet.h"
#include "Lunar/LunarBelts.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Lunar/LunarAudio.h"
#include "Lunar/LunarEconomySubsystem.h"
#include "EngineUtils.h"
#include "TimerManager.h"
#include "HAL/IConsoleManager.h"
#include "Components/AudioComponent.h"

ALunarRobots::ALunarRobots()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

FVector ALunarRobots::UpAt(const FVector& P) const
{
	const ALunarPlanet* Pl = Planet.Get();
	return !Pl || Pl->IsOnPlatform(P) ? FVector::UpVector : (P - Pl->Center()).GetSafeNormal();
}

// spirála kolem kontejneru v tečné rovině, promítnutá na povrch: poloměr roste o Spacing za otáčku
FVector ALunarRobots::Spiral(const FBot& B, float Theta) const
{
	const ALunarPlanet* Pl = Planet.Get();
	if (!Pl) { return B.Home; }
	const FVector H = (B.Home - Pl->Center()).GetSafeNormal();
	FVector T1 = FVector::CrossProduct(H, FVector::ForwardVector);
	if (T1.SizeSquared() < 1e-4) { T1 = FVector::CrossProduct(H, FVector::RightVector); }
	T1.Normalize();
	const FVector T2 = FVector::CrossProduct(H, T1);
	const double R = LunarRobot::RMin + LunarRobot::Spacing * Theta / (2.0 * UE_DOUBLE_PI);
	return Pl->SurfacePoint(H * Pl->Radius + (T1 * FMath::Cos(Theta) + T2 * FMath::Sin(Theta)) * R);
}

// krok po povrchu (po hlavní kružnici) z From k To o Dist cm
FVector ALunarRobots::StepTo(const FVector& From, const FVector& To, float Dist) const
{
	const ALunarPlanet* Pl = Planet.Get();
	if (!Pl) { return To; }
	const FVector A = (From - Pl->Center()).GetSafeNormal(), B = (To - Pl->Center()).GetSafeNormal();
	const double Ang = FMath::Acos(FMath::Clamp(FVector::DotProduct(A, B), -1.0, 1.0)), Arc = Ang * Pl->Radius;
	if (Arc <= Dist || Ang < 1e-6) { return Pl->SurfacePoint(B); }
	const FVector Axis = FVector::CrossProduct(A, B).GetSafeNormal();
	return Pl->SurfacePoint(A.RotateAngleAxis(FMath::RadiansToDegrees(Ang * Dist / Arc), Axis));
}

bool ALunarRobots::Blocked(const FVector& P) const
{
	const ALunarPlanet* Pl = Planet.Get();
	if (!Pl) { return false; }
	const FVector L = P - Pl->PoleTop();
	if (FMath::Abs(L.Z) < 2000.0 && LunarBase::Inside(L.X, L.Y, 60.0)) { return true; }          // budova základny
	if (const ALunarBelts* Bl = Belts.Get(); Bl && Bl->NearBelt(P, 40.f)) { return true; }         // pásy a lisy (bez kolize, jen výpočtem)
	FCollisionQueryParams Q(SCENE_QUERY_STAT(RobotAvoid), false);
	const FVector Up = UpAt(P);
	return GetWorld()->OverlapAnyTestByChannel(P + Up * 50.0, FQuat::Identity, ECC_WorldStatic, FCollisionShape::MakeSphere(35.f), Q); // stanice, garáž, depo
}

// ponytail: místní objíždění (tykadla), ne hledání cesty; na hluboké kouty U by bylo potřeba A* po mřížce
FVector ALunarRobots::Move(FBot& B, const FVector& To, float Dist) const
{
	const ALunarPlanet* Pl = Planet.Get();
	const FVector Direct = StepTo(B.Pos, To, Dist);
	if (!Pl || !Blocked(Direct) || Blocked(B.Pos)) { return Direct; }                            // volno (nebo už stojí v překážce: ať z ní vyjede)
	const FVector Up = UpAt(B.Pos), Dir = (Direct - B.Pos).GetSafeNormal();
	for (const float A : { 35.f, 70.f, 105.f, 140.f })
	{
		for (const float S : { B.Side, -B.Side })
		{
			const FVector C = Pl->SurfacePoint(B.Pos + Dir.RotateAngleAxis(A * S, Up) * Dist - Pl->Center());
			if (!Blocked(C)) { B.Side = S; return C; }
		}
	}
	return B.Pos; // zaseknutý: počká
}

void ALunarRobots::Add(const FVector& Home, float Theta)
{
	FBot B;
	B.Home = Home; B.Theta = Theta;
	B.Pos = Planet.IsValid() ? StepTo(Home, Spiral(B, 0.f), 120.f) : Home; // vyjede od kontejneru
	B.Fwd = FVector::ForwardVector;
	B.State = EState::Back;
	B.Mesh = NewObject<UStaticMeshComponent>(this);
	B.Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Art/Meshes/SM_Robot.SM_Robot")));
	B.Mesh->SetupAttachment(RootComponent);
	B.Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision); // robot sám nikoho neblokuje; překážky objíždí (Move)
	B.Mesh->SetCastShadow(false);
	B.Mesh->SetWorldScale3D(FVector(1.2f)); // stejné měřítko jako starý pozemní robot
	B.Mesh->RegisterComponent();
	B.Servo = LunarAudio::MakeLoop(B.Mesh, TEXT("SFX_Robot_Servo_Loop"), 0.1f, 900.f); // jízda: servo a pípání (potichu, je jich hodně)
	B.Suck = LunarAudio::MakeLoop(B.Mesh, TEXT("SFX_Robot_Suction_Loop"), 0.08f, 900.f); // sání jen při zametání
	Bots.Add(B);
}

int32 ALunarRobots::RemoveAt(const FVector& Home, int32 Max, double& OutKg)
{
	int32 N = 0;
	for (int32 I = Bots.Num() - 1; I >= 0 && (Max < 0 || N < Max); --I)
	{
		FBot& B = Bots[I];
		if (FVector::Dist(B.Home, Home) >= 60.0) { continue; }
		OutKg += B.Kg;
		for (UActorComponent* C : { static_cast<UActorComponent*>(B.Servo), static_cast<UActorComponent*>(B.Suck), static_cast<UActorComponent*>(B.Mesh) }) { if (C) { C->DestroyComponent(); } }
		Bots.RemoveAt(I); ++N;
	}
	return N;
}

void ALunarRobots::Export(TArray<FVector>& OutHome, TArray<float>& OutTheta) const
{
	for (const FBot& B : Bots) { OutHome.Add(B.Home); OutTheta.Add(B.Theta); }
}

int32 ALunarRobots::CountAt(const FVector& Home) const
{
	int32 N = 0;
	for (const FBot& B : Bots) { N += FVector::Dist(B.Home, Home) < 60.0 ? 1 : 0; }
	return N;
}

void ALunarRobots::Tick(float Dt)
{
	Super::Tick(Dt);
	ALunarPlanet* Pl = Planet.Get();
	ALunarBelts* Bl = Belts.Get();
	if (!Pl) { return; }
	const ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	const float RMax = LunarRobot::Reach(Eco ? Eco->RobotReachLevel : 0);
	for (FBot& B : Bots)
	{
		const FVector Old = B.Pos;
		const float Step = LunarRobot::Speed * Dt;
		switch (B.State)
		{
		case EState::Sweep:
		{
			const double R = LunarRobot::RMin + LunarRobot::Spacing * B.Theta / (2.0 * UE_DOUBLE_PI);
			B.Theta += Step / FMath::Max(R, 50.0);
			if (R > RMax) // konec spirály: znovu od kontejneru, nebo odpočinek, když už kolem nic není
			{
				B.State = B.PassKg < 0.2 ? EState::Idle : EState::Back;
				B.Wait = 30.f; B.Theta = 0.f; B.PassKg = 0.0;
				break;
			}
			B.Pos = Spiral(B, B.Theta);
			if (Blocked(B.Pos)) // spirála vede přes překážku: přeskočit ten kus spirály a k dalšímu volnému místu dojet objížděním
			{
				for (int32 K = 0; K < 400 && Blocked(Spiral(B, B.Theta)); ++K) { B.Theta += 30.f / FMath::Max(R, 50.0); }
				B.Pos = Old; B.State = EState::Back;
				break;
			}
			double Got = 0.0;
			const FVector Up = UpAt(B.Pos), Fwd = (B.Pos - Old).GetSafeNormal();
			if (Pl->VacuumStroke(Old, B.Pos, FVector::CrossProduct(Up, Fwd), LunarRobot::Width, 30.0, LunarRobot::Cap - B.Kg, Got, B.Carry)) { B.Kg += Got; B.PassKg += Got; }
			if (B.Kg >= LunarRobot::Cap - 0.01) { B.State = EState::Return; }
			break;
		}
		case EState::Return: // plný: k domovskému kontejneru a vysypat
			B.Pos = Move(B, B.Home, Step * 1.5f);
			if (FVector::Dist(B.Pos, B.Home) < 140.0)
			{
				B.Pos = Old;
				B.Wait -= Dt;
				if (B.Wait > 0.f) { break; }
				const int32 Id = Bl ? Bl->ContainerNear(B.Home, 60.f) : -1;
				B.Kg -= Id >= 0 ? Bl->ContainerAdd(Id, B.Kg) : 0.0;
				if (B.Kg < 0.01) { B.Kg = 0.0; B.State = EState::Back; } else { B.Wait = 3.f; } // kontejner plný nebo zbořený: počká
			}
			break;
		case EState::Back:
		{
			const FVector T = Spiral(B, B.Theta);
			B.Pos = Move(B, T, Step * 1.5f);
			if (FVector::Dist(B.Pos, T) < 40.0) { B.State = EState::Sweep; }
			break;
		}
		case EState::Idle:
			B.Wait -= Dt;
			if (B.Wait <= 0.f) { B.State = EState::Back; }
			break;
		}
		const FVector Up = UpAt(B.Pos);
		FVector Fwd = B.Pos - Old;
		Fwd -= Up * FVector::DotProduct(Fwd, Up);
		if (Fwd.SizeSquared() > 0.01) { B.Fwd = Fwd.GetSafeNormal(); }
		LunarAudio::SetOn(B.Servo, B.State != EState::Idle);
		LunarAudio::SetOn(B.Suck, B.State == EState::Sweep);
		if (B.Mesh) { B.Mesh->SetWorldLocationAndRotation(B.Pos, FRotationMatrix::MakeFromXZ(B.Fwd - Up * FVector::DotProduct(B.Fwd, Up), Up).Rotator()); }
	}
}

// lunar.robottest: kontejner, tři roboti, jeden se odebere, pak všichni (jako při zboření kontejneru)
static FAutoConsoleCommandWithWorld GRobotTest(TEXT("lunar.robottest"), TEXT("Headless check: add and remove container robots"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* W)
	{
		static FTimerHandle H;
		W->GetTimerManager().SetTimer(H, FTimerDelegate::CreateLambda([W]()
		{
			ALunarRobots* R = TActorIterator<ALunarRobots>(W) ? *TActorIterator<ALunarRobots>(W) : nullptr;
			ALunarPlanet* P = TActorIterator<ALunarPlanet>(W) ? *TActorIterator<ALunarPlanet>(W) : nullptr;
			if (!R || !P) { UE_LOG(LogTemp, Display, TEXT("Lunar: robottest missing robots/planet")); FPlatformMisc::RequestExit(false); return; }
			const FVector Home = P->PoleTop() + FVector(0, 3300, 0);
			for (int32 K = 0; K < 3; ++K) { R->Add(Home, 10.f * K); }
			const int32 A = R->CountAt(Home);
			double Kg = 0.0;
			const int32 One = R->RemoveAt(Home, 1, Kg), B = R->CountAt(Home), All = R->RemoveAt(Home, -1, Kg), C = R->CountAt(Home);
			UE_LOG(LogTemp, Display, TEXT("Lunar: robottest added=%d removedOne=%d left=%d removedAll=%d left=%d (expect 3 1 2 2 0)"), A, One, B, All, C);
			FPlatformMisc::RequestExit(false);
		}), 6.f, false);
	}));

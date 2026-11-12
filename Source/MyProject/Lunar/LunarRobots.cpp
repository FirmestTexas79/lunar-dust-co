#include "Lunar/LunarRobots.h"
#include "Lunar/LunarPlanet.h"
#include "Lunar/LunarBelts.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Lunar/LunarAudio.h"
#include "Lunar/LunarFx.h"
#include "Lunar/LunarVisual.h"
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

// A* po mřížce 50 cm v tečné rovině mezi startem a cílem (gnómonická projekce, jako Spiral); překážky zjišťuje Blocked() líně.
// ponytail: max 4000 rozvinutých buněk; dál se jede k nejbližší dosažené buňce a za chvíli se hledá znovu
bool ALunarRobots::FindPath(const FVector& From, const FVector& To, TArray<FVector>& Out) const
{
	Out.Reset();
	const ALunarPlanet* Pl = Planet.Get();
	if (!Pl) { return false; }
	const FVector C = Pl->Center(), Hm = ((From - C).GetSafeNormal() + (To - C).GetSafeNormal()).GetSafeNormal();
	FVector T1 = FVector::CrossProduct(Hm, FVector::ForwardVector);
	if (T1.SizeSquared() < 1e-4) { T1 = FVector::CrossProduct(Hm, FVector::RightVector); }
	T1.Normalize();
	const FVector T2 = FVector::CrossProduct(Hm, T1);
	const double R = Pl->Radius, Cell = 50.0;
	auto ToXY = [&](const FVector& P) { const FVector V = (P - C).GetSafeNormal(); const double D = FMath::Max(FVector::DotProduct(V, Hm), 0.2); return FVector2D(R * FVector::DotProduct(V, T1) / D, R * FVector::DotProduct(V, T2) / D); };
	const FVector2D A = ToXY(From), B = ToXY(To);
	const FVector2D Lo(FMath::Min(A.X, B.X) - 1000.0, FMath::Min(A.Y, B.Y) - 1000.0);
	const int32 W = FMath::Clamp(FMath::CeilToInt((FMath::Abs(A.X - B.X) + 2000.0) / Cell), 4, 200), H = FMath::Clamp(FMath::CeilToInt((FMath::Abs(A.Y - B.Y) + 2000.0) / Cell), 4, 200);
	auto Idx = [&](const FVector2D& P) { return FIntPoint(FMath::Clamp(FMath::RoundToInt((P.X - Lo.X) / Cell), 0, W - 1), FMath::Clamp(FMath::RoundToInt((P.Y - Lo.Y) / Cell), 0, H - 1)); };
	auto World = [&](int32 X, int32 Y) { return Pl->SurfacePoint(Hm * R + T1 * (Lo.X + X * Cell) + T2 * (Lo.Y + Y * Cell)); };
	const FIntPoint S = Idx(A), G = Idx(B);
	TArray<float> Cost; Cost.Init(1e30f, W * H);
	TArray<int32> Par; Par.Init(-1, W * H);
	TArray<int8> Blk; Blk.Init(-1, W * H);
	struct FNode { int32 I; float F; };
	TArray<FNode> Open;
	auto Less = [](const FNode& X, const FNode& Y) { return X.F < Y.F; };
	auto Hd = [&](int32 I) { return Cell * FVector2D(I % W - G.X, I / W - G.Y).Size(); };
	const int32 SI = S.X + S.Y * W, GI = G.X + G.Y * W;
	Cost[SI] = 0.f; Open.HeapPush({ SI, static_cast<float>(Hd(SI)) }, Less);
	int32 Best = SI, N = 0;
	while (Open.Num() > 0 && N < 4000)
	{
		FNode Cur; Open.HeapPop(Cur, Less);
		if (Cur.F > Cost[Cur.I] + Hd(Cur.I) + 1.f) { continue; }
		++N;
		if (Hd(Cur.I) < Hd(Best)) { Best = Cur.I; }
		if (Cur.I == GI) { break; }
		const int32 X = Cur.I % W, Y = Cur.I / W;
		for (int32 D = 0; D < 8; ++D)
		{
			static const int32 DX[8] = { 1, -1, 0, 0, 1, 1, -1, -1 }, DY[8] = { 0, 0, 1, -1, 1, -1, 1, -1 };
			const int32 NX = X + DX[D], NY = Y + DY[D];
			if (NX < 0 || NY < 0 || NX >= W || NY >= H) { continue; }
			const int32 NI = NX + NY * W;
			if (Blk[NI] < 0) { Blk[NI] = Blocked(World(NX, NY)) ? 1 : 0; }
			if (Blk[NI]) { continue; }
			if (D >= 4) // úhlopříčně jen když nejsou zablokované obě sousední hrany (žádné řezání rohů)
			{
				const int32 A1 = NX + Y * W, A2 = X + NY * W;
				if (Blk[A1] < 0) { Blk[A1] = Blocked(World(NX, Y)) ? 1 : 0; }
				if (Blk[A2] < 0) { Blk[A2] = Blocked(World(X, NY)) ? 1 : 0; }
				if (Blk[A1] || Blk[A2]) { continue; }
			}
			const float NC = Cost[Cur.I] + (D < 4 ? Cell : Cell * 1.4142f);
			if (NC < Cost[NI]) { Cost[NI] = NC; Par[NI] = Cur.I; Open.HeapPush({ NI, NC + static_cast<float>(Hd(NI)) }, Less); }
		}
	}
	const int32 End = Cost[GI] < 1e29f ? GI : Best;
	for (int32 I = End; I >= 0 && I != SI; I = Par[I]) { Out.Insert(World(I % W, I / W), 0); }
	if (End == GI) { Out.Add(To); }
	return End == GI;
}

FVector ALunarRobots::Move(FBot& B, const FVector& To, float Dist) const
{
	const ALunarPlanet* Pl = Planet.Get();
	if (!Pl) { return To; }
	B.Repath -= GetWorld()->GetDeltaSeconds();
	if ((B.Path.Num() == 0 && B.Repath <= 0.f) || FVector::Dist(B.PathGoal, To) > 60.0 || (B.PathI >= B.Path.Num() && FVector::Dist(B.Pos, To) > 150.0 && B.Repath <= 0.f))
	{
		FindPath(B.Pos, To, B.Path); B.PathI = 0; B.PathGoal = To; B.Repath = 1.5f;
	}
	FVector P = B.Pos; float Left = Dist;
	while (Left > 0.f && B.PathI < B.Path.Num())
	{
		const FVector T = B.Path[B.PathI];
		const float D = static_cast<float>(FVector::Dist(P, T));
		if (D <= Left + 1.f) { P = T; Left -= D; ++B.PathI; continue; }
		P = Pl->SurfacePoint(P + (T - P) / D * Left - Pl->Center()); Left = 0.f; // rovný krok k bodu cesty, pak zpět na povrch
	}
	return P;
}

void ALunarRobots::Add(const FVector& Home, float Theta)
{
	FBot B;
	B.Home = Home; B.Theta = Theta;
	if (const ALunarBelts* Bl = Belts.Get()) { const int32 Id = Bl->ContainerNear(Home, 300.f); if (Id >= 0) { B.Home = Bl->ContainerPos(Id); } } // domov = skutečná poloha kontejneru (po načtení savu se mohla posunout)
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
		for (UActorComponent* C : { static_cast<UActorComponent*>(B.Servo), static_cast<UActorComponent*>(B.Suck), static_cast<UActorComponent*>(B.Cocoon), static_cast<UActorComponent*>(B.Mesh) }) { if (C) { C->DestroyComponent(); } }
		Bots.RemoveAt(I); ++N;
	}
	return N;
}

void ALunarRobots::Stun(int32 Index, float Secs)
{
	if (!Bots.IsValidIndex(Index)) { return; }
	FBot& B = Bots[Index];
	B.Stun = FMath::Max(B.Stun, Secs);
	if (!B.Cocoon && B.Mesh)
	{
		B.Cocoon = NewObject<UStaticMeshComponent>(this);
		B.Cocoon->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")));
		B.Cocoon->SetupAttachment(B.Mesh);
		B.Cocoon->SetCollisionEnabled(ECollisionEnabled::NoCollision); B.Cocoon->SetCastShadow(false);
		B.Cocoon->RegisterComponent();
		B.Cocoon->SetRelativeLocation(FVector(0, 0, 35)); B.Cocoon->SetRelativeScale3D(FVector(0.95f, 0.8f, 0.7f));
		LunarVisual::Tint(B.Cocoon, FLinearColor(0.85f, 0.88f, 0.92f), 0.35f);
	}
	LunarAudio::PlayAt(this, TEXT("SFX_Stun"), B.Pos, 0.9f, 3000.f);
}

int32 ALunarRobots::Owned(const UWorld* W, int32 Stock)
{
	int32 N = Stock;
	for (const ALunarRobots* R : TActorRange<ALunarRobots>(const_cast<UWorld*>(W))) { N += R->Count(); }
	return N;
}

bool ALunarRobots::StunnedNear(const FVector& P, float R, FVector& Out) const
{
	for (const FBot& B : Bots) { if (B.Stun > 0.f && FVector::Dist(B.Pos, P) < R) { Out = B.Pos + UpAt(B.Pos) * 80.0; return true; } }
	return false;
}

int32 ALunarRobots::Aimed(const FVector& From, const FVector& Dir, float MaxDist) const
{
	int32 Best = -1; float BestD = MaxDist;
	for (int32 I = 0; I < Bots.Num(); ++I)
	{
		const FVector To = Bots[I].Pos + UpAt(Bots[I].Pos) * 45.0 - From;
		const float D = static_cast<float>(To.Size());
		if (D < BestD && FVector::DotProduct(To / FMath::Max(D, 1.f), Dir) > 0.93f) { Best = I; BestD = D; }
	}
	return Best;
}

double ALunarRobots::Pick(int32 Index)
{
	if (!Bots.IsValidIndex(Index)) { return 0.0; }
	double Kg = 0.0;
	FBot& B = Bots[Index];
	Kg = B.Kg;
	for (UActorComponent* C : { static_cast<UActorComponent*>(B.Servo), static_cast<UActorComponent*>(B.Suck), static_cast<UActorComponent*>(B.Cocoon), static_cast<UActorComponent*>(B.Mesh) }) { if (C) { C->DestroyComponent(); } }
	Bots.RemoveAt(Index);
	return Kg;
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
	if (const ULunarEconomySubsystem* EcoE = GetWorld()->GetSubsystem<ULunarEconomySubsystem>(); EcoE && EcoE->bEmergency) { return; } // nouzové napájení: roboti stojí
	ALunarPlanet* Pl = Planet.Get();
	ALunarBelts* Bl = Belts.Get();
	if (!Pl) { return; }
	const ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	const float RMax = LunarRobot::Reach(Eco ? Eco->RobotReachLevel : 0);
	for (FBot& B : Bots)
	{
		if (B.Stun > 0.f) // omráčený pavučinou: stojí, třese se a jiskří
		{
			B.Stun -= Dt; B.Spark -= Dt;
			LunarAudio::SetOn(B.Servo, false); LunarAudio::SetOn(B.Suck, false);
			const FVector SUp = UpAt(B.Pos);
			if (B.Spark <= 0.f) { B.Spark = FMath::FRandRange(0.3f, 0.7f); LunarFx::Burst(GetWorld(), B.Pos + SUp * 70.0, FLinearColor(0.4f, 0.8f, 3.f), 3); }
			if (B.Mesh) { B.Mesh->SetWorldRotation(FRotationMatrix::MakeFromXZ(B.Fwd, (SUp + FVector::CrossProduct(SUp, B.Fwd) * FMath::Sin(B.Stun * 23.f) * 0.06f).GetSafeNormal()).Rotator()); }
			if (B.Stun <= 0.f && B.Cocoon) { B.Cocoon->DestroyComponent(); B.Cocoon = nullptr; LunarFx::Burst(GetWorld(), B.Pos + SUp * 50.0, FLinearColor(0.9f, 0.9f, 0.95f), 6); }
			continue;
		}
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
				B.Pos = Old; B.State = EState::Back; B.Path.Reset();
				break;
			}
			double Got = 0.0;
			const FVector Up = UpAt(B.Pos), Fwd = (B.Pos - Old).GetSafeNormal();
			if (Pl->VacuumStroke(Old, B.Pos, FVector::CrossProduct(Up, Fwd), LunarRobot::Width, 30.0, LunarRobot::Cap - B.Kg, Got, B.Carry)) { B.Kg += Got; B.PassKg += Got; }
			if (B.Kg >= LunarRobot::Cap - 0.01) { B.State = EState::Return; B.Path.Reset(); }
			break;
		}
		case EState::Return: // plný: k domovskému kontejneru a vysypat
			B.Pos = Move(B, B.Home, Step * 1.5f);
			if (FVector::Dist(B.Pos, B.Home) < 140.0 || (B.PathI >= B.Path.Num() && B.Path.Num() > 0 && FVector::Dist(B.Pos, B.Home) < 300.0))
			{
				B.Pos = Old;
				B.Wait -= Dt;
				if (B.Wait > 0.f) { break; }
				const int32 Id = Bl ? Bl->ContainerNear(B.Home, 60.f) : -1;
				B.Kg -= Id >= 0 ? Bl->ContainerAdd(Id, B.Kg) : 0.0;
				if (B.Kg < 0.01) { B.Kg = 0.0; B.State = EState::Back; B.Path.Reset(); } else { B.Wait = 3.f; } // kontejner plný nebo zbořený: počká
			}
			break;
		case EState::Back:
		{
			const FVector T = Spiral(B, B.Theta);
			B.Pos = Move(B, T, Step * 1.5f);
			if (FVector::Dist(B.Pos, T) < 40.0 || B.PathI >= B.Path.Num()) { B.State = EState::Sweep; B.Path.Reset(); } // dojel (nebo co nejblíž)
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
			if (!R || !P) { UE_LOG(LogTemp, Display, TEXT("Lunar: robottest missing robots/planet")); if (!GIsEditor) { FPlatformMisc::RequestExit(false); } return; }
			const FVector Home = P->PoleTop() + FVector(0, 3300, 0);
			for (int32 K = 0; K < 3; ++K) { R->Add(Home, 10.f * K); }
			const int32 A = R->CountAt(Home);
			double Kg = 0.0;
			const int32 One = R->RemoveAt(Home, 1, Kg), B = R->CountAt(Home), All = R->RemoveAt(Home, -1, Kg), C = R->CountAt(Home);
			UE_LOG(LogTemp, Display, TEXT("Lunar: robottest added=%d removedOne=%d left=%d removedAll=%d left=%d (expect 3 1 2 2 0)"), A, One, B, All, C);
			// pathing: kontejner, z něj pás se zatáčkou kolem, dva roboti; 30 s se loguje, kolik ujeli (zaseknutý = skoro nic)
			ALunarBelts* Bl = TActorIterator<ALunarBelts>(W) ? *TActorIterator<ALunarBelts>(W) : nullptr;
			if (!Bl) { if (!GIsEditor) { FPlatformMisc::RequestExit(false); } return; }
			Bl->Clear();
			const FVector O = P->PoleTop() + FVector(0, 5200, 0);
			const int32 Ct = Bl->AddSeg(O, FVector(1, 0, 0), 3);
			for (int32 I = 1; I <= 6; ++I) { Bl->AddSeg(O + FVector(100.0 * I, 0, 0), FVector(1, 0, 0)); }
			Bl->AddSeg(O + FVector(700, 0, 0), FVector(1, 0, 0), -1);
			for (int32 I = 1; I <= 6; ++I) { Bl->AddSeg(O + FVector(750, -50.0 - 100.0 * I, 0), FVector(0, -1, 0)); }
			R->Add(Bl->ContainerPos(Ct), 0.f); R->Add(Bl->ContainerPos(Ct), 9.f);
			static FTimerHandle H2; static int32 N = 0; static TArray<FVector> Last; N = 0; Last.Reset();
			W->GetTimerManager().SetTimer(H2, FTimerDelegate::CreateLambda([W, R]()
			{
				FString S;
				for (int32 I = 0; I < R->Count(); ++I) { const FVector Q = R->BotPos(I); S += FString::Printf(TEXT(" %.0f%s"), Last.IsValidIndex(I) ? FVector::Dist(Q, Last[I]) : 0.0, *R->Debug(I)); if (Last.IsValidIndex(I)) { Last[I] = Q; } else { Last.Add(Q); } }
				UE_LOG(LogTemp, Display, TEXT("Lunar: robottest t=%d moved(cm/2s):%s"), N * 2, *S);
				if (++N > 15) { if (!GIsEditor) { FPlatformMisc::RequestExit(false); } }
			}), 2.f, true);
		}), 6.f, false);
	}));

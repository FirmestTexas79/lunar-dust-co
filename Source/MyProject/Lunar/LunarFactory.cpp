#include "Lunar/LunarFactory.h"
#include "Lunar/LunarStation.h"
#include "Lunar/LunarVisual.h"
#include "EngineUtils.h"
#include "Lunar/DroneTerminal.h"
#include "Lunar/LunarVisual.h"
#include "EngineUtils.h"
#include "Lunar/LunarFx.h"
#include "Lunar/LunarEconomySubsystem.h"
#include "Lunar/DustZone.h" // LunarEconomySubsystem.h needs the complete type
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"

ALunarFactory::ALunarFactory()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Ghost = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Ghost"));
	Ghost->SetupAttachment(RootComponent);
	Ghost->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Ghost->SetCastShadow(false);
	Ghost->SetVisibility(false);
	GhostArrow = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GhostArrow"));
	GhostArrow->SetupAttachment(RootComponent);
	GhostArrow->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GhostArrow->SetCastShadow(false);
	GhostArrow->SetVisibility(false);
}

double ALunarFactory::Cost(EFab Type)
{
	return Type == EFab::Belt ? 20.0 : Type == EFab::Press ? 800.0 : Type == EFab::Seller ? 200.0 : 0.0;
}

FText ALunarFactory::NameOf(EFab Type)
{
	return FText::FromString(Type == EFab::Belt ? TEXT("Pás") : Type == EFab::Press ? TEXT("Továrna na cihly") : TEXT("Prodejní plošina"));
}

UStaticMesh* ALunarFactory::MeshOf(EFab Type) const
{
	const TCHAR* Path = Type == EFab::Belt ? TEXT("/Game/Art/Meshes/SM_Belt.SM_Belt") : Type == EFab::Press ? TEXT("/Game/Art/Meshes/SM_Press.SM_Press") : TEXT("/Game/Art/Meshes/SM_SellPad.SM_SellPad");
	return LoadObject<UStaticMesh>(nullptr, Path);
}

void ALunarFactory::RefreshCurve(const FIntPoint& C)
{
	FFabCell* Cell = Cells.Find(C);
	if (!Cell || Cell->Type != EFab::Belt || !Cell->Mesh) { return; }
	uint8 Curve = 0, Feed = Cell->Dir;
	bool bStraight = false;
	for (uint8 K = 0; K < 4; ++K) // neighbour at C + K pointing back into C moves with direction K + 2
	{
		const FFabCell* F = Cells.Find(C + DirVec(K));
		if (!F || F->Type != EFab::Belt || F->Dir != ((K + 2) & 3)) { continue; }
		const uint8 Fd = (K + 2) & 3;
		if (Fd == Cell->Dir) { bStraight = true; }
		else if (((Fd + 1) & 3) == Cell->Dir) { Curve = 1; Feed = Fd; }
		else if (((Fd + 3) & 3) == Cell->Dir) { Curve = 2; Feed = Fd; }
	}
	if (bStraight) { Curve = 0; }
	Cell->Curve = Curve; Cell->Feed = Feed;
	// Blender +Y is -Y in Unreal, so the Blender "L" model turns right in the game
	UStaticMesh* M = Curve == 0 ? MeshOf(EFab::Belt) : LoadObject<UStaticMesh>(nullptr, Curve == 1 ? TEXT("/Game/Art/Meshes/SM_BeltCurveR.SM_BeltCurveR") : TEXT("/Game/Art/Meshes/SM_BeltCurveL.SM_BeltCurveL"));
	if (!M) { Cell->Curve = 0; M = MeshOf(EFab::Belt); }
	if (Cell->Mesh->GetStaticMesh() != M) { Cell->Mesh->SetStaticMesh(M); }
	Cell->Mesh->SetWorldRotation(FRotator(0.f, (Cell->Curve ? Feed : Cell->Dir) * 90.f, 0.f));
}

UStaticMesh* ALunarFactory::ItemMeshOf(int8 Item) const
{
	if (Item == 2) { return LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")); }
	return LoadObject<UStaticMesh>(nullptr, Item == 1 ? TEXT("/Game/Art/Meshes/SM_Brick.SM_Brick") : TEXT("/Game/Art/Meshes/SM_DustBag.SM_DustBag"));
}

bool ALunarFactory::Place(EFab Type, const FIntPoint& C, uint8 Dir, float Z, bool bAnimate)
{
	if (Type == EFab::None || !IsFree(C)) { return false; }
	Dir &= 3;
	if (Type == EFab::Belt) // auto-connect: a belt that led nowhere turns to the new one, the new one continues the line / leaves a terminal / takes a press output
	{
		for (uint8 D = 0; D < 4; ++D)
		{
			const FIntPoint N = C + DirVec(D);
			FFabCell* B = Cells.Find(N);
			if (!B) { continue; }
			if (B->Type == EFab::Belt && B->Dir != ((D + 2) & 3) && !Cells.Contains(N + DirVec(B->Dir)) && !Sinks.Contains(N + DirVec(B->Dir)))
			{
				B->Dir = (D + 2) & 3; B->Prog = 0.f;
				if (B->Mesh) { B->Mesh->SetWorldRotation(FRotator(0.f, B->Dir * 90.f, 0.f)); }
			}
			if (B->Type == EFab::Belt && B->Dir == ((D + 2) & 3) && Dir == D) { Dir = B->Dir; } // feeder behind and we point back into it: continue its line
			if (B->Type == EFab::Press && N + DirVec(B->Dir) == C) { Dir = B->Dir; }
		}
		for (TActorIterator<ADroneTerminal> It(GetWorld()); It; ++It)
		{
			const FIntPoint T = CellOf(It->GetActorLocation());
			for (uint8 D = 0; D < 4; ++D) { if (T + DirVec(D) == C && !Cells.Contains(C + DirVec(D))) { Dir = D; } }
		}
	}
	FFabCell& Cell = Cells.Add(C);
	Cell.Type = Type; Cell.Dir = Dir; Cell.Z = Z;
	Cell.Mesh = NewObject<UStaticMeshComponent>(this);
	Cell.Mesh->SetupAttachment(RootComponent);
	Cell.Mesh->SetStaticMesh(MeshOf(Type));
	Cell.Mesh->SetWorldLocationAndRotation(CenterOf(C, Z), FRotator(0.f, Cell.Dir * 90.f, 0.f));
	if (Type == EFab::Belt) // you walk over belts; build mode still finds them (visibility)
	{
		Cell.Mesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Cell.Mesh->SetCollisionResponseToAllChannels(ECR_Ignore);
		Cell.Mesh->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	}
	else { Cell.Mesh->SetCollisionProfileName(TEXT("BlockAll")); }
	Cell.Mesh->RegisterComponent();
	if (Type == EFab::Belt) { RefreshCurve(C); }
	for (uint8 D = 0; D < 4; ++D) { RefreshCurve(C + DirVec(D)); }
	if (bAnimate)
	{
		Cell.Age = 0.f;
		Cell.Mesh->SetWorldScale3D(FVector(0.05f));
		// ponytail: engine spheres, no Niagara. Sparks start in a ball around the cell and fly to its centre.
		UStaticMesh* Ball = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
		const FVector Ctr = CenterOf(C, Z) + FVector(0, 0, 40);
		for (int32 I = 0; Ball && I < 18; ++I)
		{
			UStaticMeshComponent* S = NewObject<UStaticMeshComponent>(this);
			S->SetupAttachment(RootComponent);
			S->SetStaticMesh(Ball);
			S->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			S->SetCastShadow(false);
			S->SetWorldScale3D(FVector(0.07f));
			S->RegisterComponent();
			LunarVisual::Tint(S, FLinearColor(0.3f, 1.2f, 6.f));
			Sparks.Add({ S, Ctr + FMath::VRand() * FMath::FRandRange(90.f, 180.f), Ctr + FVector(FMath::FRandRange(-35.f, 35.f), FMath::FRandRange(-35.f, 35.f), FMath::FRandRange(-20.f, 30.f)), -FMath::FRandRange(0.f, 0.3f) });
		}
	}
	return true;
}

EFab ALunarFactory::Remove(const FIntPoint& C)
{
	FFabCell* Cell = Cells.Find(C);
	if (!Cell) { return EFab::None; }
	const EFab Type = Cell->Type;
	if (Cell->Mesh) { Cell->Mesh->DestroyComponent(); }
	if (Cell->ItemMesh) { Cell->ItemMesh->DestroyComponent(); }
	Cells.Remove(C);
	for (uint8 D = 0; D < 4; ++D) { RefreshCurve(C + DirVec(D)); }
	return Type;
}

void ALunarFactory::ShowGhost(EFab Type, const FIntPoint& C, uint8 Dir, float Z, bool bValid)
{
	if (Type == EFab::None) { Ghost->SetVisibility(false); GhostArrow->SetVisibility(false); return; }
	if (!GhostOk)
	{
		if (UMaterialInterface* Glass = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/EngineDebugMaterials/M_SimpleUnlitTranslucent.M_SimpleUnlitTranslucent")))
		{
			GhostOk = UMaterialInstanceDynamic::Create(Glass, this);
			GhostOk->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.15f, 0.95f, 0.3f, 0.35f));
			GhostBad = UMaterialInstanceDynamic::Create(Glass, this);
			GhostBad->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.f, 0.2f, 0.15f, 0.35f));
		}
	}
	if (GhostType != Type) { Ghost->SetStaticMesh(MeshOf(Type)); GhostType = Type; }
	if (UMaterialInstanceDynamic* M = bValid ? GhostOk : GhostBad) { Ghost->SetMaterial(0, M); }
	Ghost->SetWorldLocationAndRotation(CenterOf(C, Z) + FVector(0, 0, 1), FRotator(0.f, (Dir & 3) * 90.f, 0.f));
	Ghost->SetVisibility(true);
	// arrow: belts and the factory show where they lead (the factory's output side)
	if (Type != EFab::Seller)
	{
		if (!GhostArrow->GetStaticMesh()) { GhostArrow->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Art/Meshes/SM_Arrow.SM_Arrow"))); }
		if (UMaterialInstanceDynamic* M = bValid ? GhostOk : GhostBad) { GhostArrow->SetMaterial(0, M); }
		GhostArrow->SetWorldLocationAndRotation(CenterOf(C, Z) + FVector(0, 0, Type == EFab::Press ? 190.0 : 60.0), FRotator(0.f, (Dir & 3) * 90.f, 0.f));
		GhostArrow->SetVisibility(true);
	}
	else { GhostArrow->SetVisibility(false); }
}

void ALunarFactory::Link(ADroneTerminal* Terminal, const FIntPoint& C) { Links.Add(Terminal, C); }
void ALunarFactory::Unlink(ADroneTerminal* Terminal) { Links.Remove(Terminal); }

bool ALunarFactory::LinkOf(ADroneTerminal* Terminal, FIntPoint& Out) const
{
	const FIntPoint* P = Links.Find(Terminal);
	if (!P || !IsBelt(*P)) { return false; }
	Out = *P;
	return true;
}

bool ALunarFactory::OutCell(ADroneTerminal* Terminal, FIntPoint& Out) const
{
	if (LinkOf(Terminal, Out)) { return true; }
	const FIntPoint T = CellOf(Terminal->GetActorLocation());
	for (uint8 D = 0; D < 4; ++D)
	{
		const FFabCell* C = Cells.Find(T + DirVec(D));
		if (C && C->Type == EFab::Belt && C->Dir == D) { Out = T + DirVec(D); return true; }
	}
	return false;
}

FVector ALunarFactory::DropPoint(ADroneTerminal* Terminal) const
{
	FIntPoint L;
	if (LinkOf(Terminal, L)) { return CenterOf(L, Cells.Find(L)->Z); }
	return Terminal->GetActorLocation();
}

bool ALunarFactory::Offer(const FIntPoint& C, int8 Item)
{
	FFabCell* Cell = Cells.Find(C);
	if (!Cell || Cell->Type != EFab::Belt || Cell->Item >= 0) { return false; }
	Cell->Item = Item;
	Cell->Prog = 0.f;
	UpdateItem(C, *Cell);
	return true;
}

void ALunarFactory::Sold(double Credits, double Dust)
{
	if (ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>())
	{
		Eco->SellDirect(Dust);                // credits = dust, counts as delivered dust
		Eco->AddCredits(Credits - Dust);      // bricks are worth more
		Eco->RecordIncome(Credits - Dust);
	}
}

bool ALunarFactory::TerminalInput(ADroneTerminal* Terminal, double Dust)
{
	FIntPoint Out;
	if (!OutCell(Terminal, Out)) { return false; }
	Stored.FindOrAdd(Terminal) += Dust;
	return true;
}

void ALunarFactory::UpdateItem(const FIntPoint& C, FFabCell& Cell)
{
	if (Cell.Item < 0) { if (Cell.ItemMesh) { Cell.ItemMesh->SetVisibility(false); } return; }
	if (!Cell.ItemMesh)
	{
		Cell.ItemMesh = NewObject<UStaticMeshComponent>(this);
		Cell.ItemMesh->SetupAttachment(RootComponent);
		Cell.ItemMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Cell.ItemMesh->RegisterComponent();
	}
	UStaticMesh* M = ItemMeshOf(Cell.Item);
	if (Cell.ItemMesh->GetStaticMesh() != M)
	{
		Cell.ItemMesh->SetStaticMesh(M);
		if (Cell.Item == 2) { Cell.ItemMesh->SetRelativeScale3D(FVector(0.25f, 0.25f, 0.4f)); LunarVisual::Tint(Cell.ItemMesh, FLinearColor(1.f, 0.38f, 0.04f)); } // kanystr 40 cm
		else { Cell.ItemMesh->SetRelativeScale3D(FVector(1.f)); }
	}
	const FIntPoint D = DirVec(Cell.Dir);
	FVector Pos = CenterOf(C, Cell.Z) + FVector(D.X, D.Y, 0) * (Cell.Prog - 0.5) * CellSize + FVector(0, 0, 34);
	float Yaw = Cell.Dir * 90.f;
	if (Cell.Curve)
	{
		// quarter circle around the corner: local frame = entering along +X from the -X edge, turning to +Y (left) or -Y (right), then rotated by the feed direction
		const float S = Cell.Curve == 1 ? 1.f : -1.f;
		const float A = FMath::DegreesToRadians(-90.f + 90.f * Cell.Prog);
		const FVector Loc(-0.5f + 0.5f * FMath::Cos(A), S * (0.5f + 0.5f * FMath::Sin(A)), 0.f);
		const FVector W = FRotator(0.f, Cell.Feed * 90.f, 0.f).RotateVector(Loc * CellSize);
		Pos = CenterOf(C, Cell.Z) + FVector(W.X, W.Y, 34.f);
		Yaw = Cell.Feed * 90.f + S * (90.f * Cell.Prog);
	}
	Cell.ItemMesh->SetWorldLocationAndRotation(Pos, FRotator(0.f, Yaw, 0.f));
	Cell.ItemMesh->SetVisibility(true);
}

void ALunarFactory::Tick(float Dt)
{
	Super::Tick(Dt);
	// materialize: a new building grows from the ground while blue sparks fly into it
	for (TPair<FIntPoint, FFabCell>& P : Cells)
	{
		FFabCell& Cell = P.Value;
		if (Cell.Age >= BuildTime || !Cell.Mesh) { continue; }
		Cell.Age += Dt;
		const float A = FMath::Clamp(Cell.Age / BuildTime, 0.f, 1.f);
		const float E = 1.f - FMath::Square(1.f - A); // ease out
		Cell.Mesh->SetWorldScale3D(FVector(FMath::Lerp(0.5f, 1.f, E), FMath::Lerp(0.5f, 1.f, E), FMath::Max(0.03f, E)));
	}
	for (int32 I = Sparks.Num() - 1; I >= 0; --I)
	{
		FSpark& S = Sparks[I];
		S.T += Dt / (BuildTime * 0.8f);
		if (S.T >= 1.f || !S.C) { if (S.C) { S.C->DestroyComponent(); } Sparks.RemoveAtSwap(I); continue; }
		if (S.T < 0.f) { S.C->SetVisibility(false); continue; }
		S.C->SetVisibility(true);
		S.C->SetWorldLocation(FMath::Lerp(S.From, S.To, S.T * S.T));
		S.C->SetWorldScale3D(FVector(0.07f * (1.f - S.T * 0.6f)));
	}
	// terminals: pack waiting dust into bags on their outgoing belt
	for (auto It = Stored.CreateIterator(); It; ++It)
	{
		ADroneTerminal* Term = It.Key().Get();
		if (!Term) { It.RemoveCurrent(); continue; }
		if (It.Value() < BagDust) { continue; }
		FIntPoint Out;
		if (OutCell(Term, Out) && Offer(Out, 0)) { It.Value() -= BagDust; }
	}
	// belts and presses. ponytail: map order, an item can move a little faster across cells updated later in the same frame
	for (TPair<FIntPoint, FFabCell>& P : Cells)
	{
		FFabCell& Cell = P.Value;
		if (Cell.Type == EFab::Press)
		{
			if (Cell.Buffer < BrickDust) { Cell.Timer = 0.f; continue; }
			Cell.Timer += Dt;
			if (Cell.Timer >= PressTime && Offer(P.Key + DirVec(Cell.Dir), 1)) { Cell.Buffer -= BrickDust; Cell.Timer = 0.f; LunarFx::Burst(GetWorld(), CenterOf(P.Key, Cell.Z) + FVector(0, 0, 130), FLinearColor(1.f, 0.55f, 0.1f), 8); } // brick done: orange sparks
			else if (FMath::Fmod(Cell.Timer, 0.7f) < Dt) { LunarFx::Burst(GetWorld(), CenterOf(P.Key, Cell.Z) + FVector(20, 0, 160), FLinearColor(0.9f, 0.9f, 0.95f), 2); } // steam while pressing
			continue;
		}
		if (Cell.Type != EFab::Belt || Cell.Item < 0) { continue; }
		Cell.Prog = FMath::Min(1.f, Cell.Prog + Dt / BeltTime);
		if (Cell.Prog >= 1.f)
		{
			const FIntPoint N = P.Key + DirVec(Cell.Dir);
			FFabCell* Next = Cells.Find(N);
			bool bGone = false;
			if (Next && Next->Type == EFab::Belt && Next->Item < 0) { Next->Item = Cell.Item; Next->Prog = 0.f; UpdateItem(N, *Next); bGone = true; }
			else if (Next && Next->Type == EFab::Press && Cell.Item != 1 && Next->Buffer < 2 * BrickDust) { Next->Buffer += Cell.Item == 2 ? 1.0 : BagDust; bGone = true; }
			else if (!Next && Sinks.Contains(N) && Sinks[N].IsValid()) { Sinks[N]->Receive(Cell.Item == 1 ? BrickDust : Cell.Item == 2 ? 1.0 : BagDust); bGone = true; }
			else if (Next && Next->Type == EFab::Seller) { if (Cell.Item == 1) { LunarFx::Burst(GetWorld(), CenterOf(N, Next->Z) + FVector(0, 0, 60), FLinearColor(1.f, 0.8f, 0.2f), 10); } Sold(Cell.Item == 1 ? BrickValue : BagDust, Cell.Item == 1 ? BrickDust : BagDust); bGone = true; }
			if (bGone) { Cell.Item = -1; Cell.Prog = 0.f; }
		}
		UpdateItem(P.Key, Cell);
	}
}

// lunar.fabtest: builds terminal -> 3 belts -> press -> belt -> sell pad next to the spawn, puts 100 dust into the terminal,
// logs the credits and what lies on the belts every 5 s for 40 s, then quits (headless check of the factory).
#include "Lunar/LunarTypes.h"
#include "TimerManager.h"
#include "HAL/IConsoleManager.h"
#include "EngineUtils.h"
static FAutoConsoleCommandWithWorld GFabTest(TEXT("lunar.fabtest"), TEXT("Headless check of belts, press and sell pad"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* W)
	{
		static FTimerHandle H1, H2;
		W->GetTimerManager().SetTimer(H1, FTimerDelegate::CreateLambda([W]()
		{
			ALunarFactory* F = TActorIterator<ALunarFactory>(W) ? *TActorIterator<ALunarFactory>(W) : nullptr;
			if (!F) { UE_LOG(LogTemp, Display, TEXT("Lunar: fabtest no factory")); return; }
			const float Z = LunarArena::Floor.Z;
			const FIntPoint T(20, -58); // world 2050, -5750
			ADroneTerminal* Term = W->SpawnActor<ADroneTerminal>(F->CenterOf(T, Z), FRotator::ZeroRotator);
			for (int32 I = 1; I <= 3; ++I) { F->Place(EFab::Belt, T + FIntPoint(I, 0), 0, Z); }
			F->Place(EFab::Press, T + FIntPoint(4, 0), 0, Z);
			F->Place(EFab::Belt, T + FIntPoint(5, 0), 0, Z);
			F->Place(EFab::Seller, T + FIntPoint(6, 0), 0, Z);
			const bool bOk = Term && F->TerminalInput(Term, 100.0);
			ULunarEconomySubsystem* Eco = W->GetSubsystem<ULunarEconomySubsystem>();
			UE_LOG(LogTemp, Display, TEXT("Lunar: fabtest built, terminal takes dust=%d credits=%.1f"), bOk, Eco ? Eco->GetCredits() : -1.0);
			static int32 N = 0;
			W->GetTimerManager().SetTimer(H2, FTimerDelegate::CreateLambda([W, F]()
			{
				FString S;
				for (const TPair<FIntPoint, FFabCell>& P : F->GetCells()) { S += FString::Printf(TEXT("[%d,%d t%d i%d b%.0f] "), P.Key.X, P.Key.Y, (int32)P.Value.Type, P.Value.Item, P.Value.Buffer); }
				ULunarEconomySubsystem* Eco = W->GetSubsystem<ULunarEconomySubsystem>();
				UE_LOG(LogTemp, Display, TEXT("Lunar: fabtest t=%d credits=%.1f %s"), N * 5, Eco ? Eco->GetCredits() : -1.0, *S);
				if (++N > 12) { FPlatformMisc::RequestExit(false); }
			}), 5.f, true);
		}), 3.f, false);
	}));

// lunar.canistertest: pás od přijímače prachu, tři kanystry na něm; po ~10 s musí být prodané (kredity +15).
static FAutoConsoleCommandWithWorld GCanTest(TEXT("lunar.canistertest"), TEXT("Headless check of canisters on a belt into the dust station"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* W)
	{
		static FTimerHandle H1, H2;
		W->GetTimerManager().SetTimer(H1, FTimerDelegate::CreateLambda([W]()
		{
			ALunarFactory* F = TActorIterator<ALunarFactory>(W) ? *TActorIterator<ALunarFactory>(W) : nullptr;
			ALunarStation* St = nullptr;
			for (ALunarStation* S : TActorRange<ALunarStation>(W)) { if (S->Kind == 2) { St = S; } }
			ULunarEconomySubsystem* Eco = W->GetSubsystem<ULunarEconomySubsystem>();
			if (!F || !St || !Eco) { UE_LOG(LogTemp, Display, TEXT("Lunar: canistertest missing factory/station")); return; }
			const FIntPoint Sink = ALunarFactory::CellOf(St->GetActorLocation() + FVector(140, 0, 0));
			for (int32 I = 3; I >= 1; --I) { F->Place(EFab::Belt, Sink + FIntPoint(I, 0), 2, St->GetActorLocation().Z); }
			int32 Put = 0;
			for (int32 I = 0; I < 3; ++I) { Put += F->PutCanister(Sink + FIntPoint(3, 0)) ? 1 : 0; }
			UE_LOG(LogTemp, Display, TEXT("Lunar: canistertest sink=%d,%d"), Sink.X, Sink.Y);
			UE_LOG(LogTemp, Display, TEXT("Lunar: canistertest placed (first only fits per cell) put=%d credits=%.1f"), Put, Eco->GetCredits());
			static int32 N = 0;
			W->GetTimerManager().SetTimer(H2, FTimerDelegate::CreateLambda([W, F, Sink, St]()
			{
				ULunarEconomySubsystem* E = W->GetSubsystem<ULunarEconomySubsystem>();
				F->PutCanister(Sink + FIntPoint(3, 0));
				FString Dump;
				for (const TPair<FIntPoint, FFabCell>& P : F->GetCells()) { Dump += FString::Printf(TEXT("[%d,%d t%d d%d i%d p%.2f] "), P.Key.X, P.Key.Y, (int32)P.Value.Type, P.Value.Dir, P.Value.Item, P.Value.Prog); }
				UE_LOG(LogTemp, Display, TEXT("Lunar: canistertest t=%d credits=%.1f machine=%.1f %s"), N * 2, E->GetCredits(), E->MachineKg, *Dump);
				if (++N > 8) { FPlatformMisc::RequestExit(false); }
			}), 2.f, true);
		}), 6.f, false);
	}));

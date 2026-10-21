#include "Lunar/LunarFactory.h"
#include "Lunar/DroneTerminal.h"
#include "Lunar/LunarEconomySubsystem.h"
#include "Lunar/DustZone.h" // LunarEconomySubsystem.h needs the complete type
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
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
}

double ALunarFactory::Cost(EFab Type)
{
	return Type == EFab::Belt ? 20.0 : Type == EFab::Press ? 800.0 : Type == EFab::Seller ? 200.0 : 0.0;
}

FText ALunarFactory::NameOf(EFab Type)
{
	return FText::FromString(Type == EFab::Belt ? TEXT("Pás") : Type == EFab::Press ? TEXT("Lis na cihly") : TEXT("Prodejní plošina"));
}

UStaticMesh* ALunarFactory::MeshOf(EFab Type) const
{
	const TCHAR* Path = Type == EFab::Belt ? TEXT("/Game/Art/Meshes/SM_Belt.SM_Belt") : Type == EFab::Press ? TEXT("/Game/Art/Meshes/SM_Press.SM_Press") : TEXT("/Game/Art/Meshes/SM_SellPad.SM_SellPad");
	return LoadObject<UStaticMesh>(nullptr, Path);
}

UStaticMesh* ALunarFactory::ItemMeshOf(int8 Item) const
{
	return LoadObject<UStaticMesh>(nullptr, Item == 1 ? TEXT("/Game/Art/Meshes/SM_Brick.SM_Brick") : TEXT("/Game/Art/Meshes/SM_DustBag.SM_DustBag"));
}

bool ALunarFactory::Place(EFab Type, const FIntPoint& C, uint8 Dir, float Z)
{
	if (Type == EFab::None || !IsFree(C)) { return false; }
	FFabCell& Cell = Cells.Add(C);
	Cell.Type = Type; Cell.Dir = Dir & 3; Cell.Z = Z;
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
	return Type;
}

void ALunarFactory::ShowGhost(EFab Type, const FIntPoint& C, uint8 Dir, float Z, bool bValid)
{
	if (Type == EFab::None) { Ghost->SetVisibility(false); return; }
	if (!GhostOk)
	{
		if (UMaterialInterface* Glass = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/EngineDebugMaterials/M_SimpleUnlitTranslucent.M_SimpleUnlitTranslucent")))
		{
			GhostOk = UMaterialInstanceDynamic::Create(Glass, this);
			GhostOk->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.2f, 0.7f, 1.f, 0.35f));
			GhostBad = UMaterialInstanceDynamic::Create(Glass, this);
			GhostBad->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.f, 0.2f, 0.15f, 0.35f));
		}
	}
	if (GhostType != Type) { Ghost->SetStaticMesh(MeshOf(Type)); GhostType = Type; }
	if (UMaterialInstanceDynamic* M = bValid ? GhostOk : GhostBad) { Ghost->SetMaterial(0, M); }
	Ghost->SetWorldLocationAndRotation(CenterOf(C, Z) + FVector(0, 0, 1), FRotator(0.f, (Dir & 3) * 90.f, 0.f));
	Ghost->SetVisibility(true);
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
	}
}

bool ALunarFactory::TerminalInput(ADroneTerminal* Terminal, double Dust)
{
	const FIntPoint T = CellOf(Terminal->GetActorLocation());
	for (uint8 D = 0; D < 4; ++D)
	{
		const FFabCell* Out = Cells.Find(T + DirVec(D));
		if (Out && Out->Type == EFab::Belt && Out->Dir == D)
		{
			Stored.FindOrAdd(Terminal) += Dust;
			return true;
		}
	}
	return false;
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
	if (Cell.ItemMesh->GetStaticMesh() != M) { Cell.ItemMesh->SetStaticMesh(M); }
	const FIntPoint D = DirVec(Cell.Dir);
	const FVector Pos = CenterOf(C, Cell.Z) + FVector(D.X, D.Y, 0) * (Cell.Prog - 0.5) * CellSize + FVector(0, 0, 34);
	Cell.ItemMesh->SetWorldLocationAndRotation(Pos, FRotator(0.f, Cell.Dir * 90.f, 0.f));
	Cell.ItemMesh->SetVisibility(true);
}

void ALunarFactory::Tick(float Dt)
{
	Super::Tick(Dt);
	// terminals: pack waiting dust into bags on their outgoing belt
	for (auto It = Stored.CreateIterator(); It; ++It)
	{
		ADroneTerminal* Term = It.Key().Get();
		if (!Term) { It.RemoveCurrent(); continue; }
		if (It.Value() < BagDust) { continue; }
		const FIntPoint T = CellOf(Term->GetActorLocation());
		for (uint8 D = 0; D < 4; ++D)
		{
			const FFabCell* Out = Cells.Find(T + DirVec(D));
			if (Out && Out->Type == EFab::Belt && Out->Dir == D && Offer(T + DirVec(D), 0)) { It.Value() -= BagDust; break; }
		}
	}
	// belts and presses. ponytail: map order, an item can move a little faster across cells updated later in the same frame
	for (TPair<FIntPoint, FFabCell>& P : Cells)
	{
		FFabCell& Cell = P.Value;
		if (Cell.Type == EFab::Press)
		{
			if (Cell.Buffer < BrickDust) { Cell.Timer = 0.f; continue; }
			Cell.Timer += Dt;
			if (Cell.Timer >= PressTime && Offer(P.Key + DirVec(Cell.Dir), 1)) { Cell.Buffer -= BrickDust; Cell.Timer = 0.f; }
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
			else if (Next && Next->Type == EFab::Press && Cell.Item == 0 && Next->Buffer < 2 * BrickDust) { Next->Buffer += BagDust; bGone = true; }
			else if (Next && Next->Type == EFab::Seller) { Sold(Cell.Item == 1 ? BrickValue : BagDust, Cell.Item == 1 ? BrickDust : BagDust); bGone = true; }
			if (bGone) { Cell.Item = -1; Cell.Prog = 0.f; }
		}
		UpdateItem(P.Key, Cell);
	}
}

// lunar.fabtest: builds terminal -> 3 belts -> press -> belt -> sell pad next to the spawn, puts 20 dust into the terminal,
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
			const bool bOk = Term && F->TerminalInput(Term, 20.0);
			ULunarEconomySubsystem* Eco = W->GetSubsystem<ULunarEconomySubsystem>();
			UE_LOG(LogTemp, Display, TEXT("Lunar: fabtest built, terminal takes dust=%d credits=%.1f"), bOk, Eco ? Eco->GetCredits() : -1.0);
			static int32 N = 0;
			W->GetTimerManager().SetTimer(H2, FTimerDelegate::CreateLambda([W, F]()
			{
				FString S;
				for (const TPair<FIntPoint, FFabCell>& P : F->GetCells()) { S += FString::Printf(TEXT("[%d,%d t%d i%d b%.0f] "), P.Key.X, P.Key.Y, (int32)P.Value.Type, P.Value.Item, P.Value.Buffer); }
				ULunarEconomySubsystem* Eco = W->GetSubsystem<ULunarEconomySubsystem>();
				UE_LOG(LogTemp, Display, TEXT("Lunar: fabtest t=%d credits=%.1f %s"), N * 5, Eco ? Eco->GetCredits() : -1.0, *S);
				if (++N > 8) { FPlatformMisc::RequestExit(false); }
			}), 5.f, true);
		}), 3.f, false);
	}));

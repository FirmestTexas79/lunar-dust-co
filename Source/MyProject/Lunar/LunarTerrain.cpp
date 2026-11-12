#include "Lunar/LunarTerrain.h"
#include "Lunar/LunarTypes.h"
#include "Lunar/DustZone.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "TimerManager.h"
#include "HAL/IConsoleManager.h"
#include "Engine/Engine.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Engine/StaticMeshActor.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"

namespace
{
	int32 FloorDiv(int32 A, int32 B) { return FMath::FloorToInt(static_cast<float>(A) / B); }
}

ALunarTerrain::ALunarTerrain()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

// The three locations as rectangles (world cm): 1 the small base, 2 the surroundings north of it, 3 the crater east of 2.
// Neighbours share an edge, so an unlocked neighbour joins the open space; outside the unlocked ones is a barrier.
// ponytail: hardcoded rectangles, move to settings when the level is designed.
static const FBox2D GRegions[3] = {
	FBox2D(FVector2D(-1000.0, -8500.0), FVector2D(3000.0, -4000.0)),
	FBox2D(FVector2D(-6000.0, -4000.0), FVector2D(8000.0, 9000.0)),
	FBox2D(FVector2D(8000.0, -6000.0), FVector2D(22000.0, 6000.0)) };

int32 ALunarTerrain::RegionOf(double WX, double WY)
{
	for (int32 I = 0; I < 3; ++I)
	{
		if (WX >= GRegions[I].Min.X && WX < GRegions[I].Max.X && WY >= GRegions[I].Min.Y && WY < GRegions[I].Max.Y) { return I; }
	}
	return -1;
}

void ALunarTerrain::MarkDust(int32 CX, int32 CY)
{
	DirtyDust.Add(FIntPoint(CX / TileCells, CY / TileCells));
	if (CX > 0) { DirtyDust.Add(FIntPoint((CX - 1) / TileCells, CY / TileCells)); }
	if (CY > 0) { DirtyDust.Add(FIntPoint(CX / TileCells, (CY - 1) / TileCells)); }
	if (CX + 1 < NCX) { DirtyDust.Add(FIntPoint((CX + 1) / TileCells, CY / TileCells)); }
	if (CY + 1 < NCY) { DirtyDust.Add(FIntPoint(CX / TileCells, (CY + 1) / TileCells)); }
}

void ALunarTerrain::BuildBarriers()
{
	for (const TWeakObjectPtr<AActor>& A : Barriers) { if (A.IsValid()) { A->Destroy(); } }
	Barriers.Reset();
	static bool bBarriersOn = false; // ponytail: barriers off for testing (the planet has none)
	if (!bBarriersOn) { return; }
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UMaterialInterface* Glass = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/EngineDebugMaterials/M_SimpleUnlitTranslucent.M_SimpleUnlitTranslucent"));
	if (!Cube) { return; }
	UMaterialInstanceDynamic* MI = Glass ? UMaterialInstanceDynamic::Create(Glass, this) : nullptr;
	if (MI) { MI->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.2f, 0.55f, 1.f, 0.06f)); }
	constexpr double Step = 250.0, Eps = 10.0, Bottom = -100.0, Top = 10000.0; // from under the crust up to 100 m
	auto Wall = [&](const FVector2D& A, const FVector2D& B)
	{
		const FVector2D Mid = (A + B) * 0.5;
		const double Len = (B - A).Size();
		AStaticMeshActor* W = GetWorld()->SpawnActor<AStaticMeshActor>(FVector(Mid.X, Mid.Y, GetActorLocation().Z + (Bottom + Top) * 0.5), FRotator::ZeroRotator);
		if (!W) { return; }
		UStaticMeshComponent* M = W->GetStaticMeshComponent();
		M->SetMobility(EComponentMobility::Movable);
		M->SetStaticMesh(Cube);
		if (MI) { M->SetMaterial(0, MI); }
		M->SetCastShadow(false);
		M->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore); // blocks walking, not aiming
		const double Z = (Top - Bottom) / 100.0;
		W->SetActorScale3D(FMath::IsNearlyEqual(A.Y, B.Y) ? FVector(Len / 100.0, 0.2, Z) : FVector(0.2, Len / 100.0, Z));
		Barriers.Add(W);
	};
	for (const FBox2D& R : GRegions)
	{
		const FVector2D Corner[4] = { R.Min, FVector2D(R.Max.X, R.Min.Y), R.Max, FVector2D(R.Min.X, R.Max.Y) }; // counter-clockwise
		for (int32 E = 0; E < 4; ++E)
		{
			const FVector2D P0 = Corner[E], P1 = Corner[(E + 1) % 4];
			const double Len = (P1 - P0).Size();
			const FVector2D D = (P1 - P0) / Len, Out(D.Y, -D.X);
			// a piece of edge gets a wall where the inside is open and the outside is not
			bool bRun = false;
			FVector2D RunStart = P0;
			for (double S = 0.0; S < Len; S += Step)
			{
				const FVector2D A = P0 + D * S, Mid = P0 + D * FMath::Min(S + Step * 0.5, Len);
				const FVector2D In = Mid - Out * Eps, Ou = Mid + Out * Eps;
				const bool bWall = IsOpenAt(In.X, In.Y) && !IsOpenAt(Ou.X, Ou.Y);
				if (bWall && !bRun) { bRun = true; RunStart = A; }
				if (!bWall && bRun) { bRun = false; Wall(RunStart, A); }
			}
			if (bRun) { Wall(RunStart, P1); }
		}
	}
}

bool ALunarTerrain::IsProtected(int32 X, int32 Y, int32 Z) const
{
	if (X < 0 || X >= NX || Y < 0 || Y >= NY || Z >= NZ - 1) { return true; }
	const double WX = GetActorLocation().X + (X + 0.5) * V, WY = GetActorLocation().Y + (Y + 0.5) * V;
	if (!IsOpenAt(WX, WY)) { return true; }
	return Z < CrustDepth && !InDigSpot(WX, WY); // the crust holds the surface together
}

bool ALunarTerrain::InDigSpot(double WX, double WY)
{
	for (const FVector2D& Spot : LunarArena::ZoneCenter)
	{
		if (FMath::Abs(WX - Spot.X) <= 250.0 && FMath::Abs(WY - Spot.Y) <= 250.0) { return true; }
	}
	return false;
}

bool ALunarTerrain::IsDug(int32 X, int32 Y, int32 Z) const
{
	const TSet<int32>* S = Dug.Find(FIntVector(FloorDiv(X, C), FloorDiv(Y, C), FloorDiv(Z, C)));
	return S && S->Contains((Z - FloorDiv(Z, C) * C) * C * C + (Y - FloorDiv(Y, C) * C) * C + (X - FloorDiv(X, C) * C));
}

FIntVector ALunarTerrain::ToVoxel(const FVector& W) const
{
	const FVector L = W - GetActorLocation();
	return FIntVector(FMath::FloorToInt(L.X / V), FMath::FloorToInt(L.Y / V), FMath::FloorToInt(-L.Z / V));
}

void ALunarTerrain::MarkDirty(int32 X, int32 Y, int32 Z)
{
	Dirty.Add(FIntVector(FloorDiv(X, C), FloorDiv(Y, C), FloorDiv(Z, C)));
}

void ALunarTerrain::TileOf(const FIntVector& CC)
{
	DirtyTiles.Add(FIntPoint(FloorDiv(CC.X, TileChunks), FloorDiv(CC.Y, TileChunks)));
}

bool ALunarTerrain::DigVoxel(int32 X, int32 Y, int32 Z)
{
	if (Z < 0 || IsProtected(X, Y, Z) || IsDug(X, Y, Z)) { return false; }
	const FIntVector CC(FloorDiv(X, C), FloorDiv(Y, C), FloorDiv(Z, C));
	TSet<int32>& S = Dug.FindOrAdd(CC);
	S.Add((Z - CC.Z * C) * C * C + (Y - CC.Y * C) * C + (X - CC.X * C));
	if (CC.Z == 0 && S.Num() == 1) { TileOf(CC); } // this chunk column now draws its own top, the tile must leave it out
	if (Z == 0) // a new hole at the surface: the 25 cm cell above it now feeds the hole instead of growing a layer
	{
		const FIntPoint Cell(FloorDiv(X, SedCell), FloorDiv(Y, SedCell));
		if (!PitCells.Contains(Cell)) { PitCells.Add(Cell); MarkDust(Cell.X, Cell.Y); }
	}
	// the chunk itself and the chunks of the six neighbours (their faces next to this voxel change)
	MarkDirty(X, Y, Z); MarkDirty(X + 1, Y, Z); MarkDirty(X - 1, Y, Z); MarkDirty(X, Y + 1, Z); MarkDirty(X, Y - 1, Z); MarkDirty(X, Y, Z + 1); MarkDirty(X, Y, Z - 1);
	return true;
}

void ALunarTerrain::FillVoxel(int32 X, int32 Y, int32 Z)
{
	const FIntVector CC(FloorDiv(X, C), FloorDiv(Y, C), FloorDiv(Z, C));
	if (TSet<int32>* S = Dug.Find(CC))
	{
		S->Remove((Z - CC.Z * C) * C * C + (Y - CC.Y * C) * C + (X - CC.X * C));
		if (S->Num() == 0) { Dug.Remove(CC); if (CC.Z == 0) { TileOf(CC); } }
	}
	MarkDirty(X, Y, Z); MarkDirty(X + 1, Y, Z); MarkDirty(X - 1, Y, Z); MarkDirty(X, Y + 1, Z); MarkDirty(X, Y - 1, Z); MarkDirty(X, Y, Z + 1); MarkDirty(X, Y, Z - 1);
}

bool ALunarTerrain::DigAtView(const FVector& Eye, const FVector& Dir, int32 Width, double MaxDust, double& OutDust, int32& OutVoxels)
{
	OutDust = 0.0; OutVoxels = 0; bLastLocked = false; bLastCrust = false;
	bool bHitCrust = false;
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(Dig), true); // complex: the meshes only have triangle collision
	if (!GetWorld()->LineTraceSingleByChannel(Hit, Eye, Eye + Dir * 250.f, ECC_Visibility, Params) || Hit.GetActor() != this) { return false; }
	const FIntVector Vx = ToVoxel(Hit.ImpactPoint - Hit.ImpactNormal * (V * 0.5f * Width)); // the bit sits inside the material, its face on the surface
	if (Vx.X >= 0 && Vx.X < NX && Vx.Y >= 0 && Vx.Y < NY) { bLastLocked = !IsOpenAt(GetActorLocation().X + (Vx.X + 0.5) * V, GetActorLocation().Y + (Vx.Y + 0.5) * V); }
	const int32 H0 = Width / 2;
	for (int32 Z = Vx.Z - H0; Z < Vx.Z - H0 + Width; ++Z)
	{
		for (int32 Y = Vx.Y - H0; Y < Vx.Y - H0 + Width; ++Y)
		{
			for (int32 X = Vx.X - H0; X < Vx.X - H0 + Width; ++X)
			{
				if (Z < 0 || IsDug(X, Y, Z)) { continue; }
				if (IsProtected(X, Y, Z)) { bHitCrust = true; continue; }
				const double Dust = DustPerVoxel * (1.0 + Z * V / 1000.0); // ponytail: +100 % per 10 m depth
				if (OutDust + Dust > MaxDust) { return OutVoxels > 0; }
				DigVoxel(X, Y, Z);
				OutDust += Dust; ++OutVoxels;
			}
		}
	}
	bLastCrust = OutVoxels == 0 && bHitCrust && !bLastLocked;
	return OutVoxels > 0;
}

int32 ALunarTerrain::DustLevel(int32 CX, int32 CY) const
{
	return FMath::Clamp(FMath::FloorToInt(CellDust[CY * NCX + CX] / MaxCellDust * 8.f), 0, 8);
}

bool ALunarTerrain::VacuumAtView(const FVector& Eye, const FVector& Dir, double Budget, double& OutDust, FVector& OutPoint)
{
	OutDust = 0.0; bLastLocked = false;
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(Vacuum), true);
	if (!GetWorld()->LineTraceSingleByChannel(Hit, Eye, Eye + Dir * 350.f, ECC_Visibility, Params) || Hit.GetActor() != this) { return false; }
	OutPoint = Hit.ImpactPoint;
	const FVector L = Hit.ImpactPoint - GetActorLocation();
	const int32 CX = FMath::FloorToInt(L.X / (V * SedCell)), CY = FMath::FloorToInt(L.Y / (V * SedCell));
	if (CX < 0 || CX >= NCX || CY < 0 || CY >= NCY) { return false; }
	if (!IsOpenAt(Hit.ImpactPoint.X, Hit.ImpactPoint.Y)) { bLastLocked = true; return false; }
	// The aimed cell first, then the ring of its 8 neighbours (a 75 cm nozzle).
	for (int32 Ring = 0; Ring < 2 && OutDust < Budget; ++Ring)
	{
		for (int32 DY = -Ring; DY <= Ring; ++DY)
		{
			for (int32 DX = -Ring; DX <= Ring; ++DX)
			{
				const int32 X = CX + DX, Y = CY + DY;
				if (FMath::Max(FMath::Abs(DX), FMath::Abs(DY)) != Ring || X < 0 || X >= NCX || Y < 0 || Y >= NCY) { continue; }
				const int32 Before = DustLevel(X, Y);
				float& D = CellDust[Y * NCX + X];
				const float Take = FMath::Min<float>(D, Budget - OutDust);
				D -= Take; OutDust += Take;
				if (DustLevel(X, Y) != Before) { MarkDust(X, Y); }
			}
		}
	}
	return OutDust > 0.0;
}
void ALunarTerrain::BeginPlay()
{
	Super::BeginPlay();
	if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
	{
		Mat = UMaterialInstanceDynamic::Create(Base, this);
		Mat->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.09f, 0.09f, 0.09f)); // bare crust: dark
		MatDust = UMaterialInstanceDynamic::Create(Base, this);
		MatDust->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.30f, 0.29f, 0.27f)); // dust: light grey
	}
	CellDust.Init(0.f, NCX * NCY); // a location gets full dust when it opens. ponytail: the dust map is not saved
	CellRegion.SetNumUninitialized(NCX * NCY);
	for (int32 Y = 0; Y < NCY; ++Y)
	{
		for (int32 X = 0; X < NCX; ++X) { CellRegion[Y * NCX + X] = (int8)RegionOf(GetActorLocation().X + (X + 0.5) * V * SedCell, GetActorLocation().Y + (Y + 0.5) * V * SedCell); }
	}
	for (int32 TY = 0; TY < FMath::DivideAndRoundUp(NY / C, TileChunks); ++TY)
	{
		for (int32 TX = 0; TX < FMath::DivideAndRoundUp(NX / C, TileChunks); ++TX) { BuildTile(FIntPoint(TX, TY)); BuildDustTile(FIntPoint(TX, TY)); } // the ground must exist before the player is put on it
	}
}

void ALunarTerrain::Tick(float Dt)
{
	Super::Tick(Dt);
	int32 Budget = 24; // chunk rebuilds per frame
	for (auto It = Dirty.CreateIterator(); It && Budget > 0; ++It, --Budget)
	{
		BuildChunk(*It);
		It.RemoveCurrent();
	}
	Budget = Dirty.Num() == 0 ? 3 : 0; // tiles only after all chunks: a tile that leaves out a chunk whose mesh is not built yet would be a hole to fall through
	for (auto It = DirtyTiles.CreateIterator(); It && Budget > 0; ++It, --Budget)
	{
		BuildTile(*It);
		It.RemoveCurrent();
	}
	Budget = 4; // dust layer rebuilds per frame
	for (auto It = DirtyDust.CreateIterator(); It && Budget > 0; ++It, --Budget)
	{
		BuildDustTile(*It);
		It.RemoveCurrent();
	}
	// A location is open as soon as one of its dust zones is unlocked (the shop sells them).
	ZoneTimer += Dt;
	if (ZoneTimer > 0.5f)
	{
		ZoneTimer = 0.f;
		bool bNew[3] = { true, false, false };
		for (ADustZone* Z : TActorRange<ADustZone>(GetWorld()))
		{
			const int32 R = RegionOf(Z->GetActorLocation().X, Z->GetActorLocation().Y);
			if (Z->bUnlocked && R >= 0) { bNew[R] = true; }
		}
		bool bChanged = false;
		for (int32 I = 0; I < 3; ++I)
		{
			if (bNew[I] && !bDusted[I]) // just opened: full of dust at once
			{
				bDusted[I] = bChanged = true;
				for (int32 C2 = 0; C2 < CellDust.Num(); ++C2) { if (CellRegion[C2] == I) { CellDust[C2] = MaxCellDust; } }
			}
			bOpen[I] = bNew[I];
		}
		if (bChanged)
		{
			for (int32 TY = 0; TY < FMath::DivideAndRoundUp(NCY, TileCells); ++TY) { for (int32 TX = 0; TX < FMath::DivideAndRoundUp(NCX, TileCells); ++TX) { DirtyDust.Add(FIntPoint(TX, TY)); } }
			BuildBarriers();
		}
	}
	// Dust settles everywhere: every 25 cm cell fills up in FillSeconds. A cell over a hole lays every half cell of dust as one voxel layer
	// on all its 5 x 5 columns (on each column's floor, so a zigzag bottom stays zigzag) until the hole is full.
	SedTimer += Dt;
	if (SedTimer < 0.5f) { return; }
	const float Grow = SedTimer * MaxCellDust / FMath::Max(1.f, FillSeconds);
	SedTimer = 0.f;
	for (int32 I = 0; I < CellDust.Num(); ++I)
	{
		float& D = CellDust[I];
		if (D >= MaxCellDust || CellRegion[I] < 0 || !bOpen[CellRegion[I]]) { continue; } // no dust outside the unlocked locations
		const int32 Before = FMath::FloorToInt(D / MaxCellDust * 8.f);
		D = FMath::Min(MaxCellDust, D + Grow);
		if (FMath::FloorToInt(D / MaxCellDust * 8.f) != Before) { MarkDust(I % NCX, I / NCX); }
	}
	const float LayerDust = MaxCellDust * 0.5f;
	for (auto It = PitCells.CreateIterator(); It; ++It)
	{
		float& D = CellDust[It->Y * NCX + It->X];
		if (D < LayerDust) { continue; }
		D -= LayerDust;
		bool bFilled = false;
		for (int32 LY = 0; LY < SedCell; ++LY)
		{
			for (int32 LX = 0; LX < SedCell; ++LX)
			{
				const int32 X = It->X * SedCell + LX, Y = It->Y * SedCell + LY;
				int32 Z = 0;
				while (Z < NZ && IsDug(X, Y, Z)) { ++Z; }
				if (Z > 0 && Z < NZ) { FillVoxel(X, Y, Z - 1); bFilled = true; } // air reachable from the sky above the first solid voxel
			}
		}
		if (!bFilled) { MarkDust(It->X, It->Y); It.RemoveCurrent(); } // hole full: the cell grows a layer again
	}
}

// The dust layer of one 20 m tile: one quad per run of equal dust level in every 25 cm row, higher = more dust. No collision (feet stand on the crust).
void ALunarTerrain::BuildDustTile(const FIntPoint& T)
{
	TArray<FVector> Vtx, Nrm;
	TArray<int32> Tri;
	const float S = V * SedCell;
	auto Level = [&](int32 X, int32 Y) { return (X < 0 || X >= NCX || Y < 0 || Y >= NCY || PitCells.Contains(FIntPoint(X, Y))) ? 0 : DustLevel(X, Y); };
	auto Height = [&](int32 L) { return L == 0 ? 0.f : 0.5f + (DustHeight - 0.5f) * L / 8.f; };
	// A side wall facing its normal: O corner, Axis 0 = X / 1 = Y normal, along the other ground axis (S), up (Hgt).
	auto Side = [&](const FVector& O, int32 Axis, int32 NSign, float Hgt)
	{
		const FVector Along = Axis == 0 ? FVector(0.0, S, 0.0) : FVector(S, 0.0, 0.0), Up(0.0, 0.0, Hgt);
		FVector Q[4];
		if (Axis == 0) { Q[0] = O; Q[1] = O + Along; Q[2] = O + Along + Up; Q[3] = O + Up; } // X normal: U = Y, W = Z
		else { Q[0] = O; Q[1] = O + Up; Q[2] = O + Up + Along; Q[3] = O + Along; }           // Y normal: U = Z, W = X
		if (NSign < 0) { Swap(Q[1], Q[3]); }
		FVector N(0.0); N[Axis] = NSign;
		const int32 B = Vtx.Num();
		for (const FVector& P : Q) { Vtx.Add(P); Nrm.Add(N); }
		Tri.Append({ B, B + 2, B + 1, B, B + 3, B + 2 });
	};
	const int32 X0 = T.X * TileCells, X1 = FMath::Min(X0 + TileCells, NCX), Y0 = T.Y * TileCells, Y1 = FMath::Min(Y0 + TileCells, NCY);
	for (int32 Y = Y0; Y < Y1; ++Y)
	{
		int32 X = X0;
		while (X < X1)
		{
			const int32 L = Level(X, Y), Start = X;
			while (X < X1 && Level(X, Y) == L) { ++X; }
			if (L == 0) { continue; } // clean: the dark crust shows
			const float H = Height(L);
			const FVector O(Start * S, Y * S, H), U((X - Start) * S, 0.0, 0.0), W(0.0, S, 0.0);
			const int32 B = Vtx.Num();
			Vtx.Add(O); Vtx.Add(O + U); Vtx.Add(O + U + W); Vtx.Add(O + W);
			for (int32 K = 0; K < 4; ++K) { Nrm.Add(FVector(0, 0, 1)); }
			Tri.Append({ B, B + 2, B + 1, B, B + 3, B + 2 });
		}
	}
	// side walls where a neighbour has less dust (the higher cell owns the wall)
	for (int32 Y = Y0; Y < Y1; ++Y)
	{
		for (int32 X = X0; X < X1; ++X)
		{
			const int32 L = Level(X, Y);
			if (L == 0) { continue; }
			const float H = Height(L);
			const float HX1 = Height(Level(X + 1, Y)), HX0 = Height(Level(X - 1, Y)), HY1 = Height(Level(X, Y + 1)), HY0 = Height(Level(X, Y - 1));
			if (HX1 < H) { Side(FVector((X + 1) * S, Y * S, HX1), 0, 1, H - HX1); }
			if (HX0 < H) { Side(FVector(X * S, Y * S, HX0), 0, -1, H - HX0); }
			if (HY1 < H) { Side(FVector(X * S, (Y + 1) * S, HY1), 1, 1, H - HY1); }
			if (HY0 < H) { Side(FVector(X * S, Y * S, HY0), 1, -1, H - HY0); }
		}
	}
	UProceduralMeshComponent** Found = DustTiles.Find(T);
	if (!Found)
	{
		UProceduralMeshComponent* PM = NewObject<UProceduralMeshComponent>(this);
		PM->SetupAttachment(RootComponent);
		PM->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		PM->SetCastShadow(false);
		PM->RegisterComponent();
		PM->SetRelativeLocation(FVector::ZeroVector);
		if (MatDust) { PM->SetMaterial(0, MatDust); }
		Found = &DustTiles.Add(T, PM);
	}
	if (Vtx.Num() == 0) { (*Found)->ClearMeshSection(0); return; }
	(*Found)->CreateMeshSection(0, Vtx, Tri, Nrm, TArray<FVector2D>(), TArray<FColor>(), TArray<FProcMeshTangent>(), false);
}
// The flat surface: one quad per run of untouched chunk columns in every chunk row of the tile.
void ALunarTerrain::BuildTile(const FIntPoint& T)
{
	TArray<FVector> Vtx, Nrm;
	TArray<int32> Tri;
	const int32 NChX = NX / C, NChY = NY / C; // chunk columns
	const int32 CX0 = T.X * TileChunks, CX1 = FMath::Min(CX0 + TileChunks, NChX), CY0 = T.Y * TileChunks, CY1 = FMath::Min(CY0 + TileChunks, NChY);
	for (int32 CY = CY0; CY < CY1; ++CY)
	{
		int32 CX = CX0;
		while (CX < CX1)
		{
			if (Dug.Contains(FIntVector(CX, CY, 0))) { ++CX; continue; }
			const int32 Start = CX;
			while (CX < CX1 && !Dug.Contains(FIntVector(CX, CY, 0))) { ++CX; }
			const FVector O(Start * C * V, CY * C * V, 0.0), U((CX - Start) * C * V, 0.0, 0.0), W(0.0, C * V, 0.0);
			const int32 B = Vtx.Num();
			Vtx.Add(O); Vtx.Add(O + U); Vtx.Add(O + U + W); Vtx.Add(O + W);
			for (int32 K = 0; K < 4; ++K) { Nrm.Add(FVector(0, 0, 1)); }
			Tri.Append({ B, B + 2, B + 1, B, B + 3, B + 2 }); // UE front face: counter-clockwise seen from the normal side
		}
	}
	UProceduralMeshComponent** Found = Tiles.Find(T);
	if (!Found)
	{
		UProceduralMeshComponent* PM = NewObject<UProceduralMeshComponent>(this);
		PM->SetupAttachment(RootComponent);
		PM->bUseAsyncCooking = false; // simple quads: cook at once so the ground is there when the player is put on it
		PM->bUseComplexAsSimpleCollision = true;
		PM->RegisterComponent();
		PM->SetRelativeLocation(FVector::ZeroVector);
		if (Mat) { PM->SetMaterial(0, Mat); }
		Found = &Tiles.Add(T, PM);
	}
	if (Vtx.Num() == 0) { (*Found)->ClearMeshSection(0); return; }
	(*Found)->CreateMeshSection(0, Vtx, Tri, Nrm, TArray<FVector2D>(), TArray<FColor>(), TArray<FProcMeshTangent>(), true);
}

void ALunarTerrain::BuildChunk(const FIntVector& CC)
{
	TArray<FVector> Vtx, Nrm;
	TArray<int32> Tri;
	// A rectangle on a voxel boundary (Size voxels wide), facing its normal (see the index order below).
	auto Quad = [&](FVector O, int32 Axis, int32 NSign, float Size)
	{
		FVector U(0.0), W(0.0), N(0.0);
		U[(Axis + 1) % 3] = V * Size; W[(Axis + 2) % 3] = V * Size; N[Axis] = NSign;
		FVector Q[4] = { O, O + U, O + U + W, O + W };
		if (NSign < 0) { Q[1] = O + W; Q[3] = O + U; }
		const int32 B = Vtx.Num();
		for (const FVector& P : Q) { Vtx.Add(P); Nrm.Add(N); }
		Tri.Append({ B, B + 2, B + 1, B, B + 3, B + 2 }); // UE front face: counter-clockwise seen from the normal side
	};
	// Does the voxel next to a dug one need a wall face? Anything solid: not air above the surface, not dug (the world border and bottom count as solid).
	auto Wall = [&](int32 X, int32 Y, int32 Z) { return Z >= 0 && !IsDug(X, Y, Z); };
	struct FDir { int32 DX, DY, DZ, Axis, Sign; };
	static const FDir Dirs[6] = { { 1, 0, 0, 0, 1 }, { -1, 0, 0, 0, -1 }, { 0, 1, 0, 1, 1 }, { 0, -1, 0, 1, -1 }, { 0, 0, 1, 2, -1 }, { 0, 0, -1, 2, 1 } };

	if (const TSet<int32>* S = Dug.Find(CC))
	{
		for (const int32 Idx : *S)
		{
			const int32 X = CC.X * C + Idx % C, Y = CC.Y * C + (Idx / C) % C, Z = CC.Z * C + Idx / (C * C);
			for (const FDir& D : Dirs)
			{
				if (!Wall(X + D.DX, Y + D.DY, Z + D.DZ)) { continue; }
				FVector O(X * V, Y * V, -(Z + 1) * V); // min corner of the dug voxel
				O[D.Axis] += D.Sign > 0 ? V : 0.f;
				Quad(O, D.Axis, -D.Sign, 1.f);
			}
		}
		if (CC.Z == 0) // this chunk column is left out of the surface tile: it draws the top faces of its undug columns itself
		{
			for (int32 LY = 0; LY < C; ++LY)
			{
				for (int32 LX = 0; LX < C; ++LX)
				{
					const int32 X = CC.X * C + LX, Y = CC.Y * C + LY;
					if (!IsDug(X, Y, 0)) { Quad(FVector(X * V, Y * V, 0.0), 2, 1, 1.f); }
				}
			}
		}
	}

	UProceduralMeshComponent** Found = Meshes.Find(CC);
	if (!Found)
	{
		if (Vtx.Num() == 0) { return; }
		UProceduralMeshComponent* PM = NewObject<UProceduralMeshComponent>(this);
		PM->SetupAttachment(RootComponent);
		PM->bUseAsyncCooking = CC.Z > 1; // the ground the player stands on is cooked at once, deeper chunks in the background
		PM->bUseComplexAsSimpleCollision = true;
		PM->SetCastShadow(true);
		PM->RegisterComponent();
		PM->SetRelativeLocation(FVector::ZeroVector);
		if (Mat) { PM->SetMaterial(0, Mat); }
		Found = &Meshes.Add(CC, PM);
	}
	if (Vtx.Num() == 0) { (*Found)->DestroyComponent(); Meshes.Remove(CC); return; } // filled back by sediment: free the component
	(*Found)->CreateMeshSection(0, Vtx, Tri, Nrm, TArray<FVector2D>(), TArray<FColor>(), TArray<FProcMeshTangent>(), true);
}

// lunar.digtest: after 4 s digs one 2x2x2 bit and vacuums the dust layer near the spawn, logs the result, then quits (headless check).
static FAutoConsoleCommandWithWorld GDigTest(TEXT("lunar.digtest"), TEXT("Digs and vacuums a test bit near the spawn and exits"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* W)
	{
		FTimerHandle H;
		W->GetTimerManager().SetTimer(H, FTimerDelegate::CreateLambda([W]()
		{
			for (ALunarTerrain* T : TActorRange<ALunarTerrain>(W))
			{
				const FVector Mid(LunarArena::ZoneCenter[0].X, LunarArena::ZoneCenter[0].Y, LunarArena::Floor.Z); // the base dig spot
				double D = 0.0; int32 N = 0;
				const bool bOk = T->DigAtView(Mid + FVector(0, 0, 100), FVector(0, 0, -1), 2, 1000.0, D, N);
				UE_LOG(LogTemp, Display, TEXT("Lunar: digtest 2x2x2 bit: ok=%d voxels=%d dust=%.3f"), bOk, N, D);
				double V = 0.0; FVector P;
				const bool bV = T->VacuumAtView(Mid + FVector(200, 0, 100), FVector(0, 0, -1), 5.0, V, P);
				UE_LOG(LogTemp, Display, TEXT("Lunar: vacuum ok=%d dust=%.3f"), bV, V);
				const bool bLocked = T->VacuumAtView(FVector(20000, 0, LunarArena::Floor.Z + 100), FVector(0, 0, -1), 5.0, V, P);
				UE_LOG(LogTemp, Display, TEXT("Lunar: vacuum in crater (locked) ok=%d locked=%d"), bLocked, T->bLastLocked);
			}
			FTimerHandle H2;
			W->GetTimerManager().SetTimer(H2, FTimerDelegate::CreateLambda([]() { if (!GIsEditor) { FPlatformMisc::RequestExit(false); } }), 8.f, false);
		}), 4.f, false);
	}));

// lunar.where: logs the player's position, movement mode and what is below every second for 12 s, then quits (headless check of the spawn).
static FAutoConsoleCommandWithWorld GWhere(TEXT("lunar.where"), TEXT("Logs where the player is"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* W)
	{
		static FTimerHandle H;
		W->GetTimerManager().SetTimer(H, FTimerDelegate::CreateLambda([W]()
		{
			static int32 N = 0;
			if (ACharacter* P = Cast<ACharacter>(UGameplayStatics::GetPlayerPawn(W, 0)))
			{
				FHitResult Hit;
				W->LineTraceSingleByChannel(Hit, P->GetActorLocation(), P->GetActorLocation() - FVector(0, 0, 3000), ECC_Visibility);
				UE_LOG(LogTemp, Display, TEXT("Lunar: where t=%d loc=%s vel=%s mode=%d below=%s at %s"), N, *P->GetActorLocation().ToString(), *P->GetVelocity().ToString(),
					(int32)P->GetCharacterMovement()->MovementMode, Hit.GetActor() ? *Hit.GetActor()->GetName() : TEXT("nothing"), *Hit.ImpactPoint.ToString());
			}
			else { UE_LOG(LogTemp, Display, TEXT("Lunar: where t=%d no pawn"), N); }
			if (++N >= 12) { if (!GIsEditor) { FPlatformMisc::RequestExit(false); } }
		}), 1.f, true);
	}));

// lunar.shot X Y Up Yaw Pitch [vac]: puts the player there, takes a screenshot (needs rendering, no -nullrhi), then quits.
static FAutoConsoleCommandWithWorldAndArgs GShot(TEXT("lunar.shot"), TEXT("lunar.shot X Y Up Yaw Pitch [vac]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
	{
		if (A.Num() < 5) { return; }
		const FVector Pos(FCString::Atod(*A[0]), FCString::Atod(*A[1]), LunarArena::Floor.Z + FCString::Atod(*A[2]));
		const FRotator Rot(FCString::Atof(*A[4]), FCString::Atof(*A[3]), 0.f);
		const bool bVac = A.Num() > 5;
		FTimerHandle H, H2, H3;
		W->GetTimerManager().SetTimer(H, FTimerDelegate::CreateLambda([W, Pos, Rot]()
		{
			if (APawn* P = UGameplayStatics::GetPlayerPawn(W, 0))
			{
				P->SetActorLocation(Pos);
				if (APlayerController* PC = Cast<APlayerController>(P->GetController())) { PC->SetControlRotation(Rot); }
			}
		}), 3.f, false);
		if (bVac)
		{
			W->GetTimerManager().SetTimer(H2, FTimerDelegate::CreateLambda([W, Pos, Rot]()
			{
				for (ALunarTerrain* T : TActorRange<ALunarTerrain>(W))
				{
					double D = 0.0; FVector P;
					for (int32 I = 0; I < 30; ++I) { T->VacuumAtView(Pos + FVector(0, 0, 50), Rot.Vector(), 4.0, D, P); }
				}
			}), 4.f, false);
		}
		W->GetTimerManager().SetTimer(H3, FTimerDelegate::CreateLambda([W]() { GEngine->Exec(W, TEXT("HighResShot 1280x720")); }), 6.f, false);
		FTimerHandle H4;
		W->GetTimerManager().SetTimer(H4, FTimerDelegate::CreateLambda([]() { if (!GIsEditor) { FPlatformMisc::RequestExit(false); } }), 11.f, false);
	}));

// lunar.probe X1 Y1 X2 Y2: sweeps the player's capsule from A to B (feet on the floor) both ways, logs what blocks it and the base mesh bounds, then quits.
static FAutoConsoleCommandWithWorldAndArgs GProbe(TEXT("lunar.probe"), TEXT("lunar.probe X1 Y1 X2 Y2 [Up]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
	{
		if (A.Num() < 4) { return; }
		const double Up = A.Num() > 4 ? FCString::Atod(*A[4]) : 100.0; // capsule centre above the floor
		const FVector P1(FCString::Atod(*A[0]), FCString::Atod(*A[1]), LunarArena::Floor.Z + Up), P2(FCString::Atod(*A[2]), FCString::Atod(*A[3]), LunarArena::Floor.Z + Up);
		FTimerHandle H;
		W->GetTimerManager().SetTimer(H, FTimerDelegate::CreateLambda([W, P1, P2]()
		{
			FCollisionQueryParams Q(SCENE_QUERY_STAT(Probe), false);
			if (APawn* P = UGameplayStatics::GetPlayerPawn(W, 0)) { Q.AddIgnoredActor(P); }
			for (int32 Dir = 0; Dir < 2; ++Dir)
			{
				const FVector From = Dir ? P2 : P1, To = Dir ? P1 : P2;
				FHitResult Hh;
				const bool bHit = W->SweepSingleByChannel(Hh, From, To, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(34.f, 96.f), Q);
				UE_LOG(LogTemp, Display, TEXT("Lunar: probe %s -> %s: hit=%d %s / %s at %s normal %s"), *From.ToString(), *To.ToString(), bHit,
					Hh.GetActor() ? *Hh.GetActor()->GetName() : TEXT("-"), Hh.GetComponent() ? *Hh.GetComponent()->GetName() : TEXT("-"), *Hh.ImpactPoint.ToString(), *Hh.ImpactNormal.ToString());
			}
			for (TActorIterator<AStaticMeshActor> It(W); It; ++It)
			{
				const UStaticMesh* M = It->GetStaticMeshComponent()->GetStaticMesh();
				if (M && M->GetName().StartsWith(TEXT("SM_Base")))
				{
					const FBox B = It->GetComponentsBoundingBox();
					UE_LOG(LogTemp, Display, TEXT("Lunar: probe mesh %s box %s .. %s collision=%d"), *M->GetName(), *B.Min.ToString(), *B.Max.ToString(), (int32)It->GetStaticMeshComponent()->GetCollisionEnabled());
				}
			}
			if (!GIsEditor) { FPlatformMisc::RequestExit(false); }
		}), 3.f, false);
	}));
// lunar.walk X Y DX DY: puts the player at X,Y, walks in direction DX,DY for 6 s and logs the position every 0.5 s, then quits (headless check of doors).
static FAutoConsoleCommandWithWorldAndArgs GWalk(TEXT("lunar.walk"), TEXT("lunar.walk X Y DX DY"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
	{
		if (A.Num() < 4) { return; }
		const FVector Start(FCString::Atod(*A[0]), FCString::Atod(*A[1]), LunarArena::Floor.Z + 120.0);
		const FVector Dir = FVector(FCString::Atod(*A[2]), FCString::Atod(*A[3]), 0.0).GetSafeNormal();
		static FTimerHandle HStart, HStep, HLog;
		W->GetTimerManager().SetTimer(HStart, FTimerDelegate::CreateLambda([W, Start, Dir]()
		{
			if (APawn* P = UGameplayStatics::GetPlayerPawn(W, 0)) { P->SetActorLocation(Start); }
			W->GetTimerManager().SetTimer(HStep, FTimerDelegate::CreateLambda([W, Dir]()
			{
				if (ACharacter* P = Cast<ACharacter>(UGameplayStatics::GetPlayerPawn(W, 0))) { P->GetCharacterMovement()->RequestDirectMove(Dir * 400.0, false); } // like AI path following: walking with step-up
			}), 0.005f, true);
			W->GetTimerManager().SetTimer(HLog, FTimerDelegate::CreateLambda([W]()
			{
				static int32 N = 0;
				if (APawn* P = UGameplayStatics::GetPlayerPawn(W, 0)) { UE_LOG(LogTemp, Display, TEXT("Lunar: walk t=%.1f loc=%s vel=%s ctrl=%s mode=%d dt=%.4f"), N * 0.5f, *P->GetActorLocation().ToString(), *P->GetVelocity().ToString(), P->GetController() ? *P->GetController()->GetName() : TEXT("-"), (int32)Cast<ACharacter>(P)->GetCharacterMovement()->MovementMode, W->GetDeltaSeconds()); }
				if (++N > 12) { if (!GIsEditor) { FPlatformMisc::RequestExit(false); } }
			}), 0.5f, true);
		}), 3.f, false);
	}));
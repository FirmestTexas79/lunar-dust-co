#include "Lunar/LunarStation.h"
#include "Lunar/LunarEconomySubsystem.h"
#include "Lunar/LunarBasement.h"
#include "Lunar/LunarTools.h"
#include "Lunar/LunarVisual.h"
#include "Lunar/LunarBelts.h"
#include "EngineUtils.h"
#include "Components/StaticMeshComponent.h"
#include "Lunar/LunarPlanet.h"
#include "ProceduralMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/PlayerController.h"

void LunarStationUi::Open(ULunarEconomySubsystem* Eco, APlayerController* PC, int32 Menu)
{
	Eco->StationMenu = Menu;
	PC->bShowMouseCursor = true; PC->SetIgnoreLookInput(true); PC->SetIgnoreMoveInput(true);
	FInputModeGameAndUI Mode;
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	Mode.SetHideCursorDuringCapture(false);
	PC->SetInputMode(Mode);
}

void LunarStationUi::Close(ULunarEconomySubsystem* Eco, APlayerController* PC)
{
	Eco->StationMenu = 0;
	PC->bShowMouseCursor = false; PC->SetIgnoreLookInput(false); PC->SetIgnoreMoveInput(false);
	PC->SetInputMode(FInputModeGameOnly());
}

ALunarStation::ALunarStation()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

UStaticMeshComponent* ALunarStation::Part(const TCHAR* Mesh, FVector Loc, FVector Size, const FLinearColor& Col, FRotator Rot, float Glow)
{
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
	C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"), Mesh, Mesh)));
	C->SetupAttachment(RootComponent);
	C->SetRelativeLocation(Loc); C->SetRelativeRotation(Rot); C->SetRelativeScale3D(Size);
	C->SetCollisionProfileName(Glow > 0.f ? TEXT("NoCollision") : TEXT("BlockAll")); // svítící kusy (okna, panely) neblokují
	C->SetCastShadow(false); // viz LunarPlanet: obrovský svět a virtuální stínové mapy
	C->RegisterComponent();
	LunarVisual::Tint(C, Col, Glow);
	return C;
}

UStaticMeshComponent* ALunarStation::Beam(FVector2D A, FVector2D B, float Z0, float H, float T, const FLinearColor& Col, float Glow)
{
	const FVector2D D = B - A;
	const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X));
	UStaticMeshComponent* C = Part(TEXT("Cube"), FVector((A + B) * 0.5, Z0 + H * 0.5f), FVector((D.Size() + T) / 100.f, T / 100.f, H / 100.f), Col, FRotator(0, Yaw, 0), 0.f);
	if (Glow > 0.f) { LunarVisual::Tint(C, Col, Glow); }
	return C;
}

void ALunarStation::Poly(const TArray<FVector2D>& Pts, float Z, const FLinearColor& Col, float Glow)
{
	UProceduralMeshComponent* M = NewObject<UProceduralMeshComponent>(this);
	M->SetupAttachment(RootComponent);
	M->SetCastShadow(false);
	TArray<FVector> V, Nr; TArray<int32> Tr; TArray<FVector2D> Uv;
	FVector2D C(0, 0);
	for (const FVector2D& P : Pts) { C += P / Pts.Num(); }
	for (int32 Side = 0; Side < 2; ++Side) // obě strany: nahoru i dolů
	{
		const int32 Base = V.Num();
		const float Zs = Side ? Z - 1.5f : Z; // spodní strana o kousek níž, ať se strany nepřekrývají (černá podlaha)
		V.Add(FVector(C, Zs)); Nr.Add(FVector(0, 0, Side ? -1 : 1)); Uv.Add(FVector2D(0, 0));
		for (const FVector2D& P : Pts) { V.Add(FVector(P, Zs)); Nr.Add(FVector(0, 0, Side ? -1 : 1)); Uv.Add(FVector2D(0, 0)); }
		for (int32 K = 0; K < Pts.Num(); ++K)
		{
			const int32 I0 = Base + 1 + K, I1 = Base + 1 + (K + 1) % Pts.Num();
			if (Side) { Tr.Append({ Base, I1, I0 }); } else { Tr.Append({ Base, I0, I1 }); } // UE: přední strana = po směru hodin při pohledu zvenku
		}
	}
	M->CreateMeshSection(0, V, Tr, Nr, Uv, TArray<FColor>(), TArray<FProcMeshTangent>(), false);
	M->RegisterComponent();
	LunarVisual::Tint(M, Col, Glow);
}

namespace
{
	const FLinearColor ScWhite(0.5f, 0.51f, 0.55f), ScOrange(1.f, 0.38f, 0.04f), ScDark(0.08f, 0.09f, 0.11f), ScSteel(0.45f, 0.48f, 0.55f),
		ScBoard(0.2f, 0.22f, 0.26f), ScBlue(0.1f, 0.45f, 0.95f), ScGlass(0.45f, 0.75f, 1.f), ScRed(0.9f, 0.05f, 0.05f), ScFloor(0.14f, 0.15f, 0.18f);
}

void ALunarStation::BuildHouse()
{
	using namespace LunarBase;
	auto Hex = [](double Cx) { TArray<FVector2D> P; for (int32 K = 0; K < 6; ++K) { const double A = FMath::DegreesToRadians(90.0 - 60.0 * K); P.Add(FVector2D(Cx + HexR * FMath::Cos(A), HexR * FMath::Sin(A))); } return P; };
	// vnější zeď s detaily: oranžový pruh, tmavý sokl, (volitelně) okno uprostřed; N = směr ven
	auto Wall = [&](FVector2D A, FVector2D B, float H, FVector2D N, bool bWindow)
	{
		Beam(A, B, 0, H, 20, ScWhite);
		Beam(A + N * 12, B + N * 12, H - 130, 18, 4, ScOrange, 0.3f);
		Beam(A + N * 12, B + N * 12, 330, 14, 4, ScOrange, 0.3f); // pás mezi patry
		Beam(A + N * 12, B + N * 12, 0, 28, 4, ScDark);
		if (bWindow)
		{
			const FVector2D M = (A + B) * 0.5, D = (B - A).GetSafeNormal();
			for (const float Z : { 175.f, 500.f }) { Part(TEXT("Cube"), FVector(M, Z), FVector(FMath::Min(2.8, (B - A).Size() * 0.5 / 100.0), 0.26f, 0.95f), ScGlass, FRotator(0, FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X)), 0), 0.5f); } // okna ve dvou patrech
		}
	};
	for (const double Cx : { -HexX, HexX })
	{
		const TArray<FVector2D> P = Hex(Cx);
		const int32 Skip = Cx > 0 ? 4 : 1; // hrana ke hale
		for (int32 K = 0; K < 6; ++K)
		{
			const FVector2D A = P[K], B = P[(K + 1) % 6];
			Part(TEXT("Cylinder"), FVector(A, 355), FVector(0.36f, 0.36f, 7.1f), ScWhite); // sloupek v rohu
			if (K == Skip) { continue; }
			Wall(A, B, 700, ((A + B) * 0.5 - FVector2D(Cx, 0)).GetSafeNormal(), true);
		}
		const double Jx = Cx > 0 ? HallX : -HallX;
		Beam(FVector2D(Jx, HallY), FVector2D(Jx, HexR * 0.5), 0, 700, 20, ScWhite);      // doplnění mezi halou a hranou šestiúhelníku
		Beam(FVector2D(Jx, -HallY), FVector2D(Jx, -HexR * 0.5), 0, 700, 20, ScWhite);
		Beam(FVector2D(Jx, -HexR * 0.5), FVector2D(Jx, HexR * 0.5), 640, 60, 20, ScWhite); // nad střechou haly
		Poly(P, 3, ScFloor);
		Poly(P, 700, ScWhite);
		Part(TEXT("Cylinder"), FVector(Cx, 0, 715), FVector(3.6f, 3.6f, 0.3f), ScSteel);                       // kopule na střeše
		Part(TEXT("Cylinder"), FVector(Cx, 0, 692), FVector(1.8f, 1.8f, 0.03f), ScWhite, FRotator::ZeroRotator, 0.8f); // světelný kruh na stropě
		UPointLightComponent* L = NewObject<UPointLightComponent>(this);
		L->SetupAttachment(RootComponent); L->SetRelativeLocation(FVector(Cx, 0, 560));
		L->SetIntensityUnits(ELightUnits::Candelas); L->SetIntensity(14.f); L->SetAttenuationRadius(1400.f); L->SetCastShadows(false);
		L->RegisterComponent();
	}
	// hala: zadní zeď (vstup pásu přijímače prochází ven), přední zeď s dveřmi uprostřed
	// zadní zeď má otvor pro tajný výtah (střed x = 270, šířka 134 cm, výška 255 cm); kabina stojí venku za zdí, dveře jsou v rovině zdi
	Wall(FVector2D(-HallX, -HallY), FVector2D(203, -HallY), 640, FVector2D(0, -1), false);
	Wall(FVector2D(337, -HallY), FVector2D(HallX, -HallY), 640, FVector2D(0, -1), false);
	Beam(FVector2D(203, -HallY), FVector2D(337, -HallY), 255, 385, 20, ScWhite);
	Wall(FVector2D(-HallX, HallY), FVector2D(-100, HallY), 640, FVector2D(0, 1), false);
	Wall(FVector2D(100, HallY), FVector2D(HallX, HallY), 640, FVector2D(0, 1), false);
	Beam(FVector2D(-100, HallY), FVector2D(100, HallY), 260, 380, 20, ScWhite);
	for (const FVector2D Wn : { FVector2D(-260, 500), FVector2D(260, 500), FVector2D(0, 500) }) { Part(TEXT("Cube"), FVector(Wn.X, HallY, Wn.Y), FVector(1.5f, 0.26f, 0.9f), ScGlass, FRotator::ZeroRotator, 0.5f); } // okna 2. patra
	for (const float X : { -260.f, 260.f }) { Part(TEXT("Cube"), FVector(X, HallY, 175), FVector(1.5f, 0.26f, 0.9f), ScGlass, FRotator::ZeroRotator, 0.5f); } // okna u dveří
	Part(TEXT("Cube"), FVector(-108, HallY + 12, 130), FVector(0.12f, 0.1f, 2.6f), ScOrange, FRotator::ZeroRotator, 0.3f); // rám dveří
	Part(TEXT("Cube"), FVector(108, HallY + 12, 130), FVector(0.12f, 0.1f, 2.6f), ScOrange, FRotator::ZeroRotator, 0.3f);
	Part(TEXT("Cube"), FVector(0, HallY + 12, 264), FVector(2.3f, 0.1f, 0.1f), ScOrange, FRotator::ZeroRotator, 0.3f);
	for (const float X : { -150.f, 150.f }) { Part(TEXT("Cube"), FVector(X, HallY + 14, 245), FVector(0.25f, 0.06f, 0.12f), ScWhite, FRotator::ZeroRotator, 3.f); } // světla u vchodu
	Text(FVector(0, HallY + 25, 340), 34.f, ScOrange, TEXT("ZÁKLADNA"));
	Part(TEXT("Cube"), FVector(0, 0, 2), FVector(2 * HallX / 100.f, 2 * HallY / 100.f, 0.04f), ScFloor);
	Part(TEXT("Cube"), FVector(0, 0, 650), FVector(2 * HallX / 100.f + 0.2f, 2 * HallY / 100.f + 0.4f, 0.2f), ScWhite); // střecha haly
	for (const float X : { -200.f, 200.f })
	{
		Part(TEXT("Cube"), FVector(X, 0, 637), FVector(1.6f, 0.5f, 0.03f), ScWhite, FRotator::ZeroRotator, 0.8f); // stropní světlo
		UPointLightComponent* L = NewObject<UPointLightComponent>(this);
		L->SetupAttachment(RootComponent); L->SetRelativeLocation(FVector(X, 0, 520));
		L->SetIntensityUnits(ELightUnits::Candelas); L->SetIntensity(10.f); L->SetAttenuationRadius(1100.f); L->SetCastShadows(false);
		L->RegisterComponent();
		Part(TEXT("Cube"), FVector(X, 0, 685), FVector(3.0f, 1.8f, 0.05f), FLinearColor(0.05f, 0.1f, 0.3f), FRotator(0, 0, 18)); // solární panel
		Part(TEXT("Cube"), FVector(X, 0, 668), FVector(0.1f, 0.1f, 0.3f), ScSteel);
	}
	{
		UPointLightComponent* L = NewObject<UPointLightComponent>(this); // světlo před vchodem
		L->SetupAttachment(RootComponent); L->SetRelativeLocation(FVector(0, HallY + 120, 280));
		L->SetIntensityUnits(ELightUnits::Candelas); L->SetIntensity(20.f); L->SetAttenuationRadius(700.f); L->SetCastShadows(false);
		L->RegisterComponent();
	}
	// interiér haly: lavičky, obrazovky na zadní stěně, květiny
	for (const float X : { -270.f, 270.f })
	{
		Part(TEXT("Cube"), FVector(X * 1.12f, 215, 22), FVector(1.0f, 0.45f, 0.44f), ScOrange);
		Part(TEXT("Cube"), FVector(X, -266, 175), FVector(1.3f, 0.04f, 0.75f), ScDark);
		Part(TEXT("Cube"), FVector(X, -262, 175), FVector(1.2f, 0.02f, 0.65f), ScBlue, FRotator::ZeroRotator, 2.f);
	}
	Part(TEXT("Cylinder"), FVector(-385, 230, 25), FVector(0.4f, 0.4f, 0.5f), ScWhite);
	Part(TEXT("Sphere"), FVector(-385, 230, 78), FVector(0.6f, 0.6f, 0.7f), FLinearColor(0.15f, 0.5f, 0.2f));
	Part(TEXT("Cylinder"), FVector(385, 230, 25), FVector(0.4f, 0.4f, 0.5f), ScWhite);
	Part(TEXT("Sphere"), FVector(385, 230, 78), FVector(0.6f, 0.6f, 0.7f), FLinearColor(0.15f, 0.5f, 0.2f));
	// obchod (vlevo): skříňky; dílna (vpravo): bedny a regál
	for (const float Y : { -330.f, 330.f })
	{
		Part(TEXT("Cube"), FVector(-1290, Y, 100), FVector(0.5f, 0.9f, 2.0f), ScWhite);
		Part(TEXT("Cube"), FVector(-1263, Y, 100), FVector(0.02f, 0.06f, 1.9f), ScOrange, FRotator::ZeroRotator, 0.3f);
		Part(TEXT("Cube"), FVector(1260, Y, 40), FVector(0.8f, 0.8f, 0.8f), ScOrange);
		Part(TEXT("Cube"), FVector(1260, Y, 100), FVector(0.6f, 0.6f, 0.4f), ScWhite);
	}
	// střecha: parabolická anténa vlevo, stožár s majákem a menší anténa vpravo
	Part(TEXT("Cylinder"), FVector(-HexX, -200, 770), FVector(0.2f, 0.2f, 1.1f), ScSteel);
	Part(TEXT("Cone"), FVector(-HexX, -200, 850), FVector(1.9f, 1.9f, 0.45f), ScWhite, FRotator(150, 30, 0));
	Part(TEXT("Cylinder"), FVector(-HexX, -200, 850), FVector(0.06f, 0.06f, 1.0f), ScSteel, FRotator(-30, 30, 0));
	Part(TEXT("Sphere"), FVector(-HexX + 20, -188, 895), FVector(0.14f, 0.14f, 0.14f), ScOrange, FRotator::ZeroRotator, 1.f);
	Part(TEXT("Cylinder"), FVector(HexX, 220, 930), FVector(0.14f, 0.14f, 4.4f), ScWhite);
	Part(TEXT("Cube"), FVector(HexX, 220, 1040), FVector(1.2f, 0.06f, 0.06f), ScSteel);
	Part(TEXT("Cube"), FVector(HexX, 220, 960), FVector(0.8f, 0.06f, 0.06f), ScSteel);
	Part(TEXT("Sphere"), FVector(HexX, 220, 1155), FVector(0.24f, 0.24f, 0.24f), ScRed, FRotator::ZeroRotator, 6.f);
	Part(TEXT("Cylinder"), FVector(HexX, -230, 750), FVector(0.12f, 0.12f, 0.6f), ScSteel);
	Part(TEXT("Cone"), FVector(HexX, -230, 790), FVector(1.1f, 1.1f, 0.3f), ScWhite, FRotator(140, 200, 0));
}

void ALunarStation::Build(int32 InKind)
{
	Kind = InKind;
	if (Kind == 3) { BuildHouse(); return; }
	if (Kind == 4) // GARÁŽ: model z Blenderu (vrata k +X, terminál vpravo od vrat), menu vozidel a vylepšení
	{
		UStaticMeshComponent* G = NewObject<UStaticMeshComponent>(this);
		G->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Art/Meshes/SM_Garage.SM_Garage")));
		G->SetupAttachment(RootComponent);
		G->SetCollisionProfileName(TEXT("BlockAll"));
		G->SetCastShadow(false);
		G->RegisterComponent();
		UPointLightComponent* L = NewObject<UPointLightComponent>(this); // světlo nad vraty
		L->SetupAttachment(RootComponent); L->SetRelativeLocation(FVector(330, 0, 300));
		L->SetIntensityUnits(ELightUnits::Candelas); L->SetIntensity(15.f); L->SetAttenuationRadius(900.f); L->SetCastShadows(false);
		L->RegisterComponent();
		Text(FVector(260, 0, 345), 30.f, ScOrange, TEXT("GARÁŽ"));
		Text(FVector(275, 205, 150), 12.f, ScOrange, TEXT("[E] Garáž: vozidla a vylepšení")); // FBX z Blenderu má zrcadlené Y: terminál je u +Y
		return;
	}
	if (Kind == 0) // NÁSTROJE: pult, nástěnka s nástroji, obrazovka, cedule
	{
		Part(TEXT("Cube"), FVector(0, 0, 48), FVector(0.9f, 3.0f, 0.96f), ScWhite);
		Part(TEXT("Cube"), FVector(0, 0, 99), FVector(1.0f, 3.1f, 0.06f), ScOrange);
		Part(TEXT("Cube"), FVector(44, 0, 10), FVector(0.04f, 3.0f, 0.2f), ScDark);
		Part(TEXT("Cube"), FVector(46, 0, 62), FVector(0.02f, 2.6f, 0.05f), ScOrange, FRotator::ZeroRotator, 0.5f);
		Part(TEXT("Cube"), FVector(-60, 0, 165), FVector(0.1f, 3.4f, 1.9f), ScBoard);
		Part(TEXT("Cube"), FVector(-56, 0, 262), FVector(0.14f, 3.5f, 0.08f), ScOrange);
		Part(TEXT("Cube"), FVector(-56, 0, 68), FVector(0.14f, 3.5f, 0.08f), ScOrange);
		for (int32 I = 0; I < 6; ++I) // siluety šesti nástrojů na nástěnce
		{
			const float Y = -135.f + 54.f * I;
			Part(TEXT("Cube"), FVector(-53, Y, 190), FVector(0.03f, 0.03f, 0.55f), ScWhite);
			Part(TEXT("Cube"), FVector(-53, Y, 158), FVector(0.04f, 0.08f + 0.06f * I, 0.1f), ScOrange);
		}
		Part(TEXT("Cube"), FVector(-10, -95, 128), FVector(0.06f, 0.62f, 0.42f), ScDark);
		Part(TEXT("Cube"), FVector(-6, -95, 128), FVector(0.02f, 0.56f, 0.36f), ScBlue, FRotator::ZeroRotator, 2.5f);
		Part(TEXT("Cube"), FVector(-56, 0, 305), FVector(0.2f, 2.8f, 0.45f), ScOrange, FRotator::ZeroRotator, 0.3f);
		Text(FVector(-40, 0, 305), 26.f, ScWhite, TEXT("NÁSTROJE"));
		Text(FVector(52, 0, 118), 12.f, ScOrange, TEXT("[E] Koupit nástroj"));
	}
	else if (Kind == 1) // VYLEPŠENÍ: ponk s robotickou rukou a obrazovkou
	{
		Part(TEXT("Cube"), FVector(0, 0, 45), FVector(1.0f, 2.6f, 0.9f), ScWhite);
		Part(TEXT("Cube"), FVector(0, 0, 93), FVector(1.1f, 2.7f, 0.06f), ScSteel);
		Part(TEXT("Cube"), FVector(51, 0, 62), FVector(0.02f, 2.4f, 0.05f), ScBlue, FRotator::ZeroRotator, 0.8f);
		Part(TEXT("Cylinder"), FVector(-10, -80, 110), FVector(0.5f, 0.5f, 0.3f), ScSteel);
		Part(TEXT("Cylinder"), FVector(-10, -80, 150), FVector(0.15f, 0.15f, 0.6f), ScWhite);
		Part(TEXT("Cube"), FVector(12, -80, 182), FVector(0.5f, 0.12f, 0.12f), ScOrange);
		Part(TEXT("Cone"), FVector(32, -80, 166), FVector(0.18f, 0.18f, 0.25f), ScDark, FRotator(180, 0, 0));
		Part(TEXT("Sphere"), FVector(32, -80, 150), FVector(0.06f, 0.06f, 0.06f), ScBlue, FRotator::ZeroRotator, 5.f);
		Part(TEXT("Cube"), FVector(-55, 0, 170), FVector(0.1f, 3.0f, 1.6f), ScBoard);
		Part(TEXT("Cube"), FVector(-35, 45, 152), FVector(0.08f, 1.2f, 0.75f), ScDark);
		Part(TEXT("Cube"), FVector(-30, 45, 152), FVector(0.02f, 1.12f, 0.67f), ScBlue, FRotator::ZeroRotator, 2.f);
		Part(TEXT("Cube"), FVector(-52, 0, 290), FVector(0.2f, 2.6f, 0.45f), ScBlue, FRotator::ZeroRotator, 0.4f);
		Text(FVector(-36, 0, 290), 26.f, ScWhite, TEXT("VYLEPŠENÍ"));
		Text(FVector(56, 0, 112), 12.f, FLinearColor(0.5f, 0.8f, 1.f), TEXT("[E] Vylepšit"));
	}
	else // PŘIJÍMAČ PRACHU: skříň s lůžkem a kupkou, trychtýř, displej, tlačítko; vzadu žlab ven z budovy na vstup pásu
	{
		Part(TEXT("Cube"), FVector(0, 0, 50), FVector(1.8f, 1.8f, 1.0f), ScWhite);
		Part(TEXT("Cube"), FVector(0, 0, 102), FVector(1.9f, 1.9f, 0.06f), ScOrange);
		Part(TEXT("Cylinder"), FVector(0, 0, 108), FVector(1.5f, 1.5f, 0.08f), ScDark);
		Pile = Part(TEXT("Cone"), FVector(0, 0, 112), FVector(0.2f, 0.2f, 0.05f), LunarVisual::Dust);
		Pile->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		for (int32 K = 0; K < 8; ++K) { Part(TEXT("Cube"), FVector(91, -70.f + 20.f * K, 9), FVector(0.02f, 0.1f, 0.16f), K % 2 ? ScDark : FLinearColor(1.f, 0.8f, 0.05f)); } // výstražné pruhy
		Part(TEXT("Cube"), FVector(-80, 0, 175), FVector(0.25f, 0.45f, 2.5f), ScWhite);
		Part(TEXT("Cone"), FVector(0, 0, 250), FVector(1.3f, 1.3f, 0.9f), ScOrange, FRotator(180, 0, 0));
		Part(TEXT("Cylinder"), FVector(0, 0, 296), FVector(1.34f, 1.34f, 0.04f), ScWhite);
		Part(TEXT("Cube"), FVector(91, 0, 70), FVector(0.04f, 1.2f, 0.45f), ScDark);
		Screen = Text(FVector(97, 0, 72), 10.f, FLinearColor(0.4f, 1.f, 0.5f), TEXT("0.0 kg"));
		Part(TEXT("Cylinder"), FVector(91, 0, 27), FVector(0.38f, 0.38f, 0.04f), ScDark, FRotator(90, 0, 0));
		Button = Part(TEXT("Cylinder"), FVector(94, 0, 27), FVector(0.28f, 0.28f, 0.06f), ScRed, FRotator(90, 0, 0)); // tlačítko PRODAT (musí blokovat kvůli E)
		LunarVisual::Tint(Button, ScRed, 1.2f);
		Text(FVector(98, 0, 44), 7.f, ScWhite, TEXT("PRODAT"));
		Part(TEXT("Cube"), FVector(-140, 0, 40), FVector(1.0f, 0.7f, 0.45f), ScWhite);                       // žlab skrz zadní zeď ven
		Part(TEXT("Cube"), FVector(-140, 0, 64), FVector(1.0f, 0.72f, 0.04f), ScOrange);
		Part(TEXT("Cube"), FVector(-205, 0, 45), FVector(0.3f, 1.1f, 0.9f), ScOrange);                        // vstup pásu venku
		Part(TEXT("Cube"), FVector(-221, 0, 40), FVector(0.04f, 0.8f, 0.5f), ScDark);
		Text(FVector(-250, 0, 112), 12.f, ScOrange, TEXT("VSTUP PÁSU"));
		// druhý vstup vedle hlavních dveří (přední zeď): osy stanice jsou otočené o 90°, takže lx = y domu + 180, ly = -x domu
		Part(TEXT("Cube"), FVector(500, -190, 40), FVector(1.0f, 0.7f, 0.45f), ScWhite);
		Part(TEXT("Cube"), FVector(500, -190, 64), FVector(1.0f, 0.72f, 0.04f), ScOrange);
		Part(TEXT("Cube"), FVector(565, -190, 45), FVector(0.3f, 1.1f, 0.9f), ScOrange);
		Part(TEXT("Cube"), FVector(581, -190, 40), FVector(0.04f, 0.8f, 0.5f), ScDark);
		Text(FVector(610, -190, 112), 12.f, ScOrange, TEXT("VSTUP PÁSU"));
		Part(TEXT("Cube"), FVector(225, -190, 15), FVector(4.5f, 0.6f, 0.3f), ScWhite, FRotator::ZeroRotator, 0.02f);   // žlab uvnitř haly až k přijímači
		Part(TEXT("Cube"), FVector(225, -190, 31), FVector(4.5f, 0.64f, 0.04f), ScOrange, FRotator::ZeroRotator, 0.02f);
		Part(TEXT("Cube"), FVector(0, -140, 15), FVector(0.6f, 1.0f, 0.3f), ScWhite, FRotator::ZeroRotator, 0.02f);
		Part(TEXT("Cube"), FVector(0, -140, 31), FVector(0.64f, 1.0f, 0.04f), ScOrange, FRotator::ZeroRotator, 0.02f);
		for (ALunarBelts* B : TActorRange<ALunarBelts>(GetWorld()))
		{
			B->AddSink(GetActorLocation() - GetActorForwardVector() * 230.0, this, -GetActorForwardVector());      // sem pás doveze tankery (zadní vstup)
			B->AddSink(GetActorLocation() + FVector(190, 590, 0), this, FVector(0, 1, 0));                          // a sem druhý, vedle hlavních dveří
			break;
		}
		Text(FVector(0, 0, 345), 22.f, ScOrange, TEXT("PŘIJÍMAČ PRACHU"));
		Text(FVector(0, 0, 322), 10.f, ScWhite, TEXT("E: vysypat prach   |   E na tlačítko: prodat"));
	}
}

void ALunarStation::Use(ULunarEconomySubsystem* Eco, APlayerController* PC, UPrimitiveComponent* Hit)
{
	if (Kind == 3) { return; }
	if (Kind < 3) { if (ALunarBasement* Bs = ALunarBasement::Get(GetWorld())) { Bs->StationUsed(Kind); if (Bs->InCut()) { return; } } } // tajný výtah: stanice ve správném pořadí (pak cutscéna místo menu stanice)
	if (Kind == 4) { LunarStationUi::Open(Eco, PC, 4); return; }
	if (Kind < 2) { LunarStationUi::Open(Eco, PC, Kind + 1); return; }
	if (Hit == Button)
	{
		if (Eco->MachineKg < 0.01) { Eco->ShowMessage(FText::FromString(TEXT("Přijímač je prázdný. Nejdřív vysyp prach (E na přijímač).")), 3.f); }
		else { Eco->SellMachine(); }
	}
	else if (Eco->Pour() < 0.01) { Eco->ShowMessage(FText::FromString(TEXT("V nástrojích nemáš žádný prach.")), 3.f); }
}

void ALunarStation::Receive(double Kg)
{
	if (ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>()) { Eco->MachineKg += Kg; AutoSell = 1.5f; }
}

void ALunarStation::Tick(float Dt)
{
	Super::Tick(Dt);
	ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	if (Kind == 2 && Eco && AutoSell > 0.f) { AutoSell -= Dt; if (AutoSell <= 0.f) { Eco->SellMachine(); } }
	if (Kind != 2 || !Eco || !Pile) { return; }
	const float Target = static_cast<float>(Eco->MachineKg);
	ShownKg = FMath::FInterpTo(ShownKg, Target, Dt, Target < ShownKg ? 6.f : 3.f); // kupka roste pozvolna, při prodeji se rychle vysaje
	const float Fill = 1.f - FMath::Exp(-ShownKg / 25.f);
	const float H = 3.f + 90.f * Fill, R = 14.f + 62.f * Fill;
	Pile->SetVisibility(ShownKg > 0.02f);
	Pile->SetRelativeScale3D(FVector(R * 2.f / 100.f, R * 2.f / 100.f, H / 100.f));
	Pile->SetRelativeLocation(FVector(0, 0, 110.f + H * 0.5f));
	if (Labels.IsValidIndex(Screen)) { Labels[Screen].S = FString::Printf(TEXT("%.2f kg = %.0f kr"), Target, Target * LunarTools::KrPerKg); }
}

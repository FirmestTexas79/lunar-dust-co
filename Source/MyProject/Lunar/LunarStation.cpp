#include "Lunar/LunarStation.h"
#include "Misc/App.h"
#include "TimerManager.h"
#include "Lunar/LunarSettings.h"
#include "HAL/IConsoleManager.h"
#include "UnrealClient.h"
#include "TimerManager.h"
#include "Misc/Paths.h"
#include "Misc/ConfigCacheIni.h"
#include "Kismet/GameplayStatics.h"
#include "Lunar/LunarAudio.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Kismet/GameplayStatics.h"
#include "Lunar/LunarEconomySubsystem.h"
#include "Lunar/LunarBasement.h"
#include "Lunar/LunarTools.h"
#include "Lunar/LunarVisual.h"
#include "Lunar/LunarFx.h"
#include "Lunar/LunarBelts.h"
#include "Lunar/LunarVending.h"
#include "Lunar/LunarAmbience.h"
#include "Lunar/LunarHUD.h"
#include "Lunar/LunarDread.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Lunar/DayNightDirector.h"
#include "EngineUtils.h"
#include "Components/StaticMeshComponent.h"
#include "Lunar/LunarPlanet.h"
#include "ProceduralMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/AudioComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "MyProjectCharacter.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/PlayerController.h"
#include "Components/TextRenderComponent.h"
#include "Lunar/EnemyUnit.h"
#include "Lunar/LunarContract.h"
#include "Lunar/LunarSupply.h"
#include "Lunar/LunarDig.h"
#include "Lunar/LunarVault.h"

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
	C->SetCastShadow(Kind == 3 && Glow <= 0.f); // budova vrhá stíny (slunce nepronikne zdí, za lampami je tma); jinde ne kvůli VSM
	C->RegisterComponent();
	LunarVisual::Tint(C, Col, Glow);
	return C;
}

UStaticMeshComponent* ALunarStation::Mesh(const TCHAR* Name, FVector Loc, float Yaw)
{
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
	C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Art/Meshes/%s.%s"), Name, Name)));
	C->SetupAttachment(RootComponent);
	C->SetRelativeLocationAndRotation(Loc, FRotator(0.f, Yaw, 0.f));
	C->SetCollisionProfileName(TEXT("BlockAll"));
	C->SetCastShadow(Kind == 3);
	C->RegisterComponent();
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
	M->SetCastShadow(Kind == 3);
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
	M->CreateMeshSection(0, V, Tr, Nr, Uv, TArray<FColor>(), TArray<FProcMeshTangent>(), true); // s kolizí: po střeše šestiúhelníků se dá chodit
	M->RegisterComponent();
	LunarVisual::Tint(M, Col, Glow);
}

using namespace LunarPod;
namespace // ZTRÁTY A NÁLEZY: věci předchozí posádky, které vysavač občas nasaje z prachu (úroveň lost = bitová maska)
{
	struct FLost { const TCHAR* Who; const TCHAR* Name; const TCHAR* Tag; };
	const FLost LostItems[8] = {
		{ TEXT("TOMÁŠ K., velitel"), TEXT("Velitelský odznak"), TEXT("Ohnutý, se stopami zubů. Někdo ho kousal, dokud mohl.") },
		{ TEXT("TOMÁŠ K., velitel"), TEXT("Klíč od kapsle 7"), TEXT("Visačka „7“. Klíč je teplý, i když ležel v prachu.") },
		{ TEXT("PETR, geolog"), TEXT("Lidský zub"), TEXT("Na štítku tužkou: „Petr? Ochutnal. Pak chodil chodbou, která tu není.“") },
		{ TEXT("PETR, geolog"), TEXT("Ohnutá lžička"), TEXT("Uvnitř zelená plíseň. Ve tmě slabě svítí.") },
		{ TEXT("LENKA BLUE, zpěvačka"), TEXT("Kapesní mikrofon"), TEXT("Když na něj dýchneš, šumí v něm její hlas.") },
		{ TEXT("LENKA BLUE, zpěvačka"), TEXT("Modrý vlas v sáčku"), TEXT("Pořád voní. Sáček je zevnitř orosený.") },
		{ TEXT("MIREK, mechanik"), TEXT("Snubní prsten"), TEXT("Gravírování: „M. + J. navždy“. Uvnitř prsten plný prachu.") },
		{ TEXT("MIREK, mechanik"), TEXT("Polaroid posádky"), TEXT("Čtyři lidé před základnou. Za nimi na obzoru vysoká postava bez tváře.") } };
	const FName LostLvl(TEXT("lost"));
}
static int32 PodToday(const UWorld* W);
namespace
{
	const FLinearColor ScWhite(0.5f, 0.51f, 0.55f), ScOrange(1.f, 0.38f, 0.04f), ScDark(0.08f, 0.09f, 0.11f), ScSteel(0.45f, 0.48f, 0.55f),
		ScBoard(0.2f, 0.22f, 0.26f), ScBlue(0.1f, 0.45f, 0.95f), ScGlass(0.45f, 0.75f, 1.f), ScRed(0.9f, 0.05f, 0.05f), ScFloor(0.075f, 0.08f, 0.09f),
		ScInner(0.11f, 0.12f, 0.13f), ScFaded(0.42f, 0.2f, 0.08f), ScGrime(0.2f, 0.19f, 0.18f), ScDust(0.3f, 0.29f, 0.27f), ScCeil(0.06f, 0.065f, 0.075f);
}

static UStaticMeshComponent* NoColM(UStaticMeshComponent* C) { C->SetCollisionEnabled(ECollisionEnabled::NoCollision); return C; }

void ALunarStation::BuildHouse()
{
	using namespace LunarBase;
	auto Hex = [](double Cx) { TArray<FVector2D> P; for (int32 K = 0; K < 6; ++K) { const double A = FMath::DegreesToRadians(90.0 - 60.0 * K); P.Add(FVector2D(Cx + HexR * FMath::Cos(A), HexR * FMath::Sin(A))); } return P; };
	// vnější zeď s detaily: oranžový pruh, tmavý sokl a skutečná okna (otvor 2,8 x 1,2 m se sklem a masivním rámem); N = směr ven.
	// Wins = středy oken (cm od A); RowMask = řady oken. Každá zeď se zapíše do Runs pro vnitřní obklady (BuildInterior).
	UMaterialInterface* GlassM = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_LunarGlass.M_LunarGlass"));
	auto Wall = [&](FVector2D A, FVector2D B, float H, FVector2D N, TArray<float> Wins, int32 RowMask, float DoorU = 0.f, float DoorZ = PodFloor)
	{
		const FVector2D D = (B - A).GetSafeNormal();
		const float Len = (B - A).Size(), Yaw = FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X));
		auto Slab = [&](float U0, float U1, float Z0, float Z1)
		{
			if (U1 - U0 <= 1.f || Z1 - Z0 <= 1.f) { return; }
			Part(TEXT("Cube"), FVector(A + D * ((U0 + U1) * 0.5f), (Z0 + Z1) * 0.5f), FVector((U1 - U0) / 100.f, 0.2f, (Z1 - Z0) / 100.f), ScWhite, FRotator(0, Yaw, 0));
			const float Za = FMath::Max(Z0, 100.f), U0i = FMath::Max(U0, 10.f), U1i = FMath::Min(U1, Len - 10.f); // zevnitř tmavé ocelové obložení (zvenku zůstává bílá)
			if (Z1 - Za > 1.f && U1i - U0i > 1.f) { Part(TEXT("Cube"), FVector(A + D * ((U0i + U1i) * 0.5f) - N * 11.f, (Za + Z1) * 0.5f), FVector((U1i - U0i) / 100.f, 0.01f, (Z1 - Za) / 100.f), ScInner, FRotator(0, Yaw, 0), 0.f)->SetCollisionEnabled(ECollisionEnabled::NoCollision); }
		};
		TArray<FVector2f> Rows;                                                        // 1 = dolní řada oken, 2 = horní
		if (RowMask & 1) { Rows.Add(FVector2f(115.f, 235.f)); }
		if (RowMask & 2) { Rows.Add(FVector2f(440.f, 560.f)); }
		float U = -10.f;                                                               // zeď přesahuje o 10 cm do rohu (jako dřív Beam)
		for (const float C : Wins)
		{
			Slab(U, C - 140.f, 0.f, H);
			float Z = 0.f;
			for (const FVector2f& R : Rows)
			{
				Slab(C - 140.f, C + 140.f, Z, R.X); Z = R.Y;
				UStaticMeshComponent* G = Part(TEXT("Cube"), FVector(A + D * C, (R.X + R.Y) * 0.5f), FVector(2.8f, 0.03f, 1.2f), ScGlass, FRotator(0, Yaw, 0));
				if (GlassM) { UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(GlassM, G); M->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.5f, 0.75f, 0.9f)); M->SetScalarParameterValue(TEXT("Opacity"), 0.16f); G->SetMaterial(0, M); }
				G->SetCastShadow(false); // sklem světlo projde
				Mesh(TEXT("SM_WinFrame"), FVector(A + D * C, R.X), Yaw + 90.f)->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			}
			Slab(C - 140.f, C + 140.f, Z, H);
			U = C + 140.f;
		}
		if (DoorU > 0.f && DoorU > U) // průchod do kapsle v patře (420-640 cm); DoorU 0 = bez průchodu (dřív tu vznikal světlý panel přes výtah)
		{
			Slab(U, DoorU - 70.f, 0.f, H); Slab(DoorU - 70.f, DoorU + 70.f, 0.f, DoorZ); Slab(DoorU - 70.f, DoorU + 70.f, DoorZ + 220.f, H);
			U = DoorU + 70.f;
		}
		Slab(U, Len + 10.f, 0.f, H);
		for (UStaticMeshComponent* Band : { Beam(A + N * 12, B + N * 12, H - 130, 18, 4, ScFaded), Beam(A + N * 12, B + N * 12, 330, 14, 4, ScFaded), Beam(A + N * 12, B + N * 12, 0, 28, 4, ScDark) })
		{
			Band->SetCollisionEnabled(ECollisionEnabled::NoCollision);           // vybledlé pruhy a sokl: jen ozdoba (pruh vedl přes průchod do kapsle)
		}
		Runs.Add({ A, B, -N, H, Wins, DoorU, DoorZ });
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
			Wall(A, B, 700, ((A + B) * 0.5 - FVector2D(Cx, 0)).GetSafeNormal(), { 600.f }, (Cx < 0 && (K == 4 || K == 5)) || (Cx > 0 && K == 1) ? 2 : 3, Cx > 0 && K == 2 ? PodDoorU : 0.f); // za skříňkami a vitrínou jen horní okno; vzadu vpravo průchod do kapsle
		}
		const double Jx = Cx > 0 ? HallX : -HallX;
		Beam(FVector2D(Jx, HallY), FVector2D(Jx, HexR * 0.5), 0, 700, 20, ScWhite);      // doplnění mezi halou a hranou šestiúhelníku
		Beam(FVector2D(Jx, -HallY), FVector2D(Jx, -HexR * 0.5), 0, 700, 20, ScWhite);
		Beam(FVector2D(Jx, -HexR * 0.5), FVector2D(Jx, HexR * 0.5), 640, 60, 20, ScWhite); // nad střechou haly
		Poly(P, 3, ScFloor);
		Poly(P, 700, ScWhite);
		Poly(P, 696, ScCeil);                                                                                  // tmavý podhled
		Part(TEXT("Cylinder"), FVector(Cx, 0, 715), FVector(7.2f, 7.2f, 0.3f), ScSteel);                       // kopule na střeše
		Part(TEXT("Cylinder"), FVector(Cx, 0, 692), FVector(3.6f, 3.6f, 0.03f), ScWhite, FRotator::ZeroRotator, 0.8f); // světelný kruh na stropě
		UPointLightComponent* L = NewObject<UPointLightComponent>(this);
		L->SetupAttachment(RootComponent); L->SetRelativeLocation(FVector(Cx, 0, 560));
		L->SetIntensityUnits(ELightUnits::Candelas); L->SetIntensity(95.f); L->SetAttenuationRadius(2200.f); L->SetCastShadows(true); L->SetLightColor(FLinearColor(1.f, 0.74f, 0.48f));   // styl QD: teplá louže světla
		L->RegisterComponent();
		if (Cx > 0) // VÝBAVA: lampy nad vylepšením a skafandrem (místnost byla moc tmavá)
		{
			for (const FVector& LA : { FVector(HexX + HexAp - 230, 250, 360), FVector(HexX + HexAp - 230, -110, 360), FVector(HexX - 300, 600, 360) })
			{
				UPointLightComponent* V = NewObject<UPointLightComponent>(this);
				V->SetupAttachment(RootComponent); V->SetRelativeLocation(LA);
				V->SetIntensityUnits(ELightUnits::Candelas); V->SetIntensity(45.f); V->SetAttenuationRadius(1000.f); V->SetCastShadows(false);
				V->SetLightColor(FLinearColor(1.f, 0.72f, 0.45f)); V->RegisterComponent();
			}
		}
	}
	// hala: zadní zeď (vstup pásu přijímače prochází ven), přední zeď s dveřmi uprostřed
	// zadní zeď má otvor pro tajný výtah (střed x = LiftX, šířka 134 cm, výška 255 cm); kabina stojí venku za zdí, dveře jsou v rovině zdi
	Wall(FVector2D(-HallX, -HallY), FVector2D(LiftX - 67, -HallY), 640, FVector2D(0, -1), {}, 0, BackDoorX + HallX, 0.f); // zadní servisní vchod
	Wall(FVector2D(LiftX + 67, -HallY), FVector2D(HallX, -HallY), 640, FVector2D(0, -1), {}, 0);
	Beam(FVector2D(LiftX - 67, -HallY), FVector2D(LiftX + 67, -HallY), 255, 385, 20, ScWhite);
	Wall(FVector2D(-HallX, HallY), FVector2D(-100, HallY), 640, FVector2D(0, 1), { 280.f }, 1);
	Wall(FVector2D(100, HallY), FVector2D(HallX, HallY), 640, FVector2D(0, 1), { 420.f }, 1);
	Beam(FVector2D(-100, HallY), FVector2D(100, HallY), 260, 380, 20, ScWhite);
	Part(TEXT("Cube"), FVector(-108, HallY + 12, 130), FVector(0.12f, 0.1f, 2.6f), ScOrange, FRotator::ZeroRotator, 0.3f); // rám dveří
	Part(TEXT("Cube"), FVector(108, HallY + 12, 130), FVector(0.12f, 0.1f, 2.6f), ScOrange, FRotator::ZeroRotator, 0.3f);
	Part(TEXT("Cube"), FVector(0, HallY + 12, 264), FVector(2.3f, 0.1f, 0.1f), ScOrange, FRotator::ZeroRotator, 0.3f);
	Door = Part(TEXT("Cube"), FVector(0, HallY + 4, 130), FVector(2.0f, 0.08f, 2.6f), ScSteel); // posuvné dveře vchodu (Tick)
	for (const float X : { -150.f, 150.f }) { Part(TEXT("Cube"), FVector(X, HallY + 14, 245), FVector(0.25f, 0.06f, 0.12f), ScWhite, FRotator::ZeroRotator, 3.f); } // světla u vchodu
	{ // styl QD: venkovní lampy na fasádě rozlévají teplé louže světla na plošinu (bez stínů, ať to nestojí FPS)
		TArray<TPair<FVector, FVector2D>> Lamps;   // místo na zdi a směr ven
		for (const float X : { -620.f, -340.f, 340.f, 620.f }) { Lamps.Add({ FVector(X, HallY, 440), FVector2D(0, 1) }); }
		for (const double Cx : { -HexX, HexX })
		{
			const TArray<FVector2D> P = Hex(Cx);
			const FVector2D A = P[0], B = Cx > 0 ? P[1] : P[5], M = (A + B) * 0.5, Nn = (M - FVector2D(Cx, 0)).GetSafeNormal();
			Lamps.Add({ FVector(M, 440), Nn });
			const FVector2D B2 = Cx > 0 ? P[2] : P[4], M2 = (B + B2) * 0.5;   // i boční stěna šestiúhelníku
			Lamps.Add({ FVector(M2, 440), (M2 - FVector2D(Cx, 0)).GetSafeNormal() });
		}
		for (const TPair<FVector, FVector2D>& Lp : Lamps)
		{
			const FVector At = Lp.Key + FVector(Lp.Value * 28.f, 0.f), Out = FVector(Lp.Value, 0.f);
			const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(Lp.Value.Y, Lp.Value.X));
			NoColM(Part(TEXT("Cube"), At, FVector(0.18f, 0.5f, 0.14f), ScDark, FRotator(0, Yaw, 0)));                      // stínítko
			NoColM(Part(TEXT("Cube"), At + Out * 2.f - FVector(0, 0, 9), FVector(0.14f, 0.4f, 0.04f), FLinearColor(1.f, 0.7f, 0.4f), FRotator(0, Yaw, 0), 6.f)); // svítící spodek
			UPointLightComponent* L = NewObject<UPointLightComponent>(this);
			L->SetupAttachment(RootComponent); L->SetRelativeLocation(At + Out * 60.f - FVector(0, 0, 40));
			L->SetIntensityUnits(ELightUnits::Candelas); L->SetIntensity(70.f); L->SetAttenuationRadius(1500.f); L->SetCastShadows(false);
			L->SetLightColor(FLinearColor(1.f, 0.66f, 0.38f)); L->RegisterComponent();
		}
	}
	if (UMaterialInterface* ShaftM = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_LightShaft.M_LightShaft"))) // styl QD: paprsky světla do tmy
	{
		auto Shaft = [&](const FVector& Top, const FVector& Bot, float R, float Str)
		{
			const FVector Dv = Top - Bot; const float H = Dv.Size();
			UStaticMeshComponent* C = Part(TEXT("Cone"), (Top + Bot) * 0.5f, FVector(R / 50.f, R / 50.f, H / 100.f), FLinearColor::White, FRotationMatrix::MakeFromZ(Dv).Rotator());
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetCastShadow(false);
			UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(ShaftM, C); C->SetMaterial(0, M);
			const float Z0 = static_cast<float>(GetActorLocation().Z);
			M->SetScalarParameterValue(TEXT("Strength"), Str); M->SetScalarParameterValue(TEXT("Top"), Z0 + Top.Z); M->SetScalarParameterValue(TEXT("Bottom"), Z0 + Bot.Z - 40.f);
		};
		for (const FVector2D& V : { FVector2D(-420, -180), FVector2D(430, 160) }) // průduchy ve stropě haly: mřížka a šikmý paprsek
		{
			Part(TEXT("Cube"), FVector(V, 628), FVector(1.2f, 1.2f, 0.06f), ScDark);
			for (int32 K = -2; K <= 2; ++K) { Part(TEXT("Cube"), FVector(V + FVector2D(K * 22.f, 0), 624), FVector(0.06f, 1.1f, 0.04f), FLinearColor(1.f, 0.85f, 0.6f), FRotator::ZeroRotator, 2.5f); }
			Shaft(FVector(V, 620), FVector(V + FVector2D(140, 90), 0), 130.f, 0.22f);
		}
		for (const double Cx : { -HexX, HexX }) { Shaft(FVector(Cx, 0, 690), FVector(Cx + 60.0, 40.0, 0), 300.f, 0.12f); }   // světlo kopule šestiúhelníku
	}
	Text(FVector(0, HallY + 345, 385), 34.f, ScOrange, TEXT("ZÁKLADNA"));
	Text(FVector(-HallX - 60, 0, 430), 30.f, ScOrange, TEXT("TECHNIKA  -  ENERGIE A KYSLÍK"));          // nad vstupem do levého šestiúhelníku
	{ // obří cedule nad průchodem do výbavy: tmavá deska s modře svítícím rámem (nápis na ni kreslí HUD)
		const FLinearColor Bl(0.3f, 0.65f, 1.f);
		Part(TEXT("Cube"), FVector(HallX - 30, 0, 430), FVector(0.08f, 5.2f, 1.3f), ScDark)->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		for (const float Z : { 365.f, 495.f }) { Part(TEXT("Cube"), FVector(HallX - 36, 0, Z), FVector(0.03f, 5.2f, 0.05f), Bl, FRotator::ZeroRotator, 6.f)->SetCollisionEnabled(ECollisionEnabled::NoCollision); }
		for (const float Y : { -260.f, 260.f }) { Part(TEXT("Cube"), FVector(HallX - 36, Y, 430), FVector(0.03f, 0.05f, 1.3f), Bl, FRotator::ZeroRotator, 6.f)->SetCollisionEnabled(ECollisionEnabled::NoCollision); }
	}
	Text(FVector(HallX - 60, 0, 448), 52.f, FLinearColor(0.5f, 0.8f, 1.f), TEXT("NÁSTROJE  /  VYLEPŠENÍ"));
	Text(FVector(HallX - 60, 0, 395), 24.f, FLinearColor(0.5f, 0.8f, 1.f), TEXT("VÝBAVA  -  TUDY  >>>"));                   // jedno písmeno upadlo (nad komorou)
	{ // přechodová komora před vchodem: model SM_Airlock, kolize z kvádrů (neviditelné), vnější posuvné dveře, světlo stavu
		NoColM(Mesh(TEXT("SM_Airlock"), FVector(0, HallY, 0), 90.f));
		for (const FVector& Wc : { FVector(-140, HallY + 160, 150), FVector(140, HallY + 160, 150) }) { Part(TEXT("Cube"), Wc, FVector(0.2f, 3.2f, 3.0f), ScWhite)->SetVisibility(false); }
		Part(TEXT("Cube"), FVector(0, HallY + 160, 310), FVector(3.0f, 3.2f, 0.2f), ScWhite)->SetVisibility(false);
		OuterDoor = Part(TEXT("Cube"), FVector(0, HallY + 322, 150), FVector(2.6f, 0.08f, 2.9f), ScSteel);
		AirLamp = NewObject<UPointLightComponent>(this);
		AirLamp->SetupAttachment(RootComponent); AirLamp->SetRelativeLocation(FVector(0, HallY + 200, 270));
		AirLamp->SetIntensityUnits(ELightUnits::Candelas); AirLamp->SetIntensity(12.f); AirLamp->SetAttenuationRadius(500.f); AirLamp->SetCastShadows(false); AirLamp->RegisterComponent();
		for (const float X : { -90.f, 90.f }) { AirBulbs.Add(NoColM(Part(TEXT("Cube"), FVector(X, HallY + 328, 245), FVector(0.12f, 0.04f, 0.12f), FLinearColor(0.2f, 1.f, 0.3f), FRotator::ZeroRotator, 5.f))); }
		Text(FVector(0, HallY + 340, 300), 20.f, FLinearColor(0.85f, 0.8f, 0.7f), TEXT("PŘECHODOVÁ KOMORA"));
		// velké tlačítko PŘETLAKOVAT na boční stěně komory: jedním stiskem zavře oboje dveře, přetlakuje a otevře ty druhé
		Part(TEXT("Cube"), FVector(132, HallY + 165, 135), FVector(0.06f, 0.75f, 0.9f), FLinearColor(0.9f, 0.62f, 0.05f));            // žlutá deska
		for (int32 K = 0; K < 4; ++K) { Part(TEXT("Cube"), FVector(128.5f, HallY + 165 - 28 + K * 19, 135), FVector(0.01f, 0.06f, 0.62f), ScDark, FRotator(0.f, 0.f, 30.f))->SetCollisionEnabled(ECollisionEnabled::NoCollision); } // černé šrafy
		Part(TEXT("Cube"), FVector(128, HallY + 165, 135), FVector(0.02f, 0.5f, 0.5f), ScDark)->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		AirBtn = Part(TEXT("Cylinder"), FVector(118, HallY + 165, 135), FVector(0.36f, 0.36f, 0.2f), FLinearColor(0.9f, 0.05f, 0.03f), FRotator(0.f, 0.f, 90.f), 1.2f);
		AirBtn->SetRelativeRotation(FRotator(90.f, 0.f, 0.f));
		Text(FVector(120, HallY + 165, 205), 20.f, FLinearColor(1.f, 0.75f, 0.2f), TEXT("PŘETLAKOVAT  [E]"));
	}
	Part(TEXT("Cube"), FVector(0, 0, 2), FVector(2 * HallX / 100.f, 2 * HallY / 100.f, 0.04f), ScFloor);
	Part(TEXT("Cube"), FVector(0, 0, 650), FVector(2 * HallX / 100.f + 0.2f, 2 * HallY / 100.f + 0.4f, 0.2f), ScWhite); // střecha haly
	Part(TEXT("Cube"), FVector(0, 0, 638), FVector(2 * HallX / 100.f - 0.2f, 2 * HallY / 100.f - 0.2f, 0.02f), ScCeil, FRotator::ZeroRotator, 0.f)->SetCollisionEnabled(ECollisionEnabled::NoCollision); // tmavý podhled haly
	for (const float X : { -400.f, 400.f })
	{
		Mesh(TEXT("SM_CageLamp"), FVector(X, 0, 640), 0.f)->SetCollisionEnabled(ECollisionEnabled::NoCollision); // lampa v kleci (svítí difuzor)
		UStaticMeshComponent* Bulb = Part(TEXT("Cylinder"), FVector(X, 0, 551), FVector(0.33f, 0.33f, 0.02f), FLinearColor(1.f, 0.85f, 0.6f), FRotator::ZeroRotator, 4.f);
		UPointLightComponent* L = NewObject<UPointLightComponent>(this);
		L->SetupAttachment(RootComponent); L->SetRelativeLocation(FVector(X, 0, 520));
		L->SetIntensityUnits(ELightUnits::Candelas); L->SetIntensity(70.f); L->SetAttenuationRadius(1600.f); L->SetCastShadows(true); L->SetLightColor(FLinearColor(1.f, 0.82f, 0.6f));
		L->RegisterComponent();
		if (X > 0.f) { FlickLight = L; FlickBulb = Bulb; } // pravá lampa zlobí (zářivka z backrooms)
		Part(TEXT("Cube"), FVector(X, 0, 685), FVector(3.0f, 1.8f, 0.05f), FLinearColor(0.05f, 0.1f, 0.3f) * (X > 0 ? 0.4f : 1.f), X > 0 ? FRotator(9, 14, 38) : FRotator(0, 0, 18)); // solární panel (pravý utržený z držáku)
		Part(TEXT("Cube"), FVector(X, 0, 668), FVector(0.1f, 0.1f, 0.3f), ScSteel);
	}
	{
		UPointLightComponent* L = NewObject<UPointLightComponent>(this); // světlo před vchodem
		L->SetupAttachment(RootComponent); L->SetRelativeLocation(FVector(0, HallY + 120, 280)); FrontLight = L;
		L->SetIntensityUnits(ELightUnits::Candelas); L->SetIntensity(20.f); L->SetAttenuationRadius(700.f); L->SetCastShadows(false);
		L->RegisterComponent();
	}
	// interiér haly: lavičky u přední zdi, květiny v rozích (zadní zeď je volná: tabule BATSIGNAL a výtah)
	for (const float X : { -600.f, 600.f }) { Part(TEXT("Cube"), FVector(X, HallY - 65, 22), FVector(1.0f, 0.45f, 0.44f), ScOrange); }
	for (const float X : { -HallX + 30, HallX - 30 })
	{
		Part(TEXT("Cylinder"), FVector(X, HallY - 50, 25), FVector(0.4f, 0.4f, 0.5f), ScWhite);
		Part(TEXT("Sphere"), FVector(X, HallY - 50, 78), FVector(0.6f, 0.6f, 0.7f), FLinearColor(0.15f, 0.5f, 0.2f));
	}
	// výzdoba (modely z Tools/make_deco_blender.py): holo stolek se svítící koulí uprostřed haly, šestiúhelník na podlaze a světlo nad ním,
	// skříňky u zdí, větrací mřížky
	{
		const FVector2D HC(HexX - 520.0, 0);                                           // stolek v místnosti s VYLEPŠENÍM (šestiúhelník vpravo), před stanicí
		Mesh(TEXT("SM_HoloTable"), FVector(HC, 2), 0.f)->SetCollisionProfileName(TEXT("BlockAll"));
		Globe = Mesh(TEXT("SM_HoloGlobe"), FVector(HC, 250), 0.f);
		Text(FVector(HC, 375), 11.f, FLinearColor(0.4f, 0.85f, 1.f), TEXT("HOLOMAPA:  zelená = ty   rudá = pavouci   tyrkys = zakázka   žlutá = raketa   fialová = ???"));
		Globe->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		UPointLightComponent* GL = NewObject<UPointLightComponent>(this);
		GL->SetupAttachment(RootComponent); GL->SetRelativeLocation(FVector(HC, 250));
		GL->SetIntensityUnits(ELightUnits::Candelas); GL->SetIntensity(8.f); GL->SetAttenuationRadius(700.f); GL->SetLightColor(FLinearColor(0.3f, 0.7f, 1.f)); GL->SetCastShadows(false);
		GL->RegisterComponent();
		TArray<FVector2D> H6, L6;
		for (int32 K = 0; K < 6; ++K) { const double A = FMath::DegreesToRadians(60.0 * K); H6.Add(HC + FVector2D(FMath::Cos(A), FMath::Sin(A)) * 260.0); L6.Add(HC + FVector2D(FMath::Cos(A), FMath::Sin(A)) * 190.0); }
		for (int32 K = 0; K < 6; ++K)
		{
			Beam(H6[K], H6[(K + 1) % 6], 6, 1, 10, ScOrange, 0.6f);                     // oranžový šestiúhelník na podlaze (nad podlahou, ať nebliká)
			Beam(HC + (H6[K] - HC) * 0.9, HC + (H6[(K + 1) % 6] - HC) * 0.9, 6, 1, 4, ScWhite, 0.4f);
			Beam(L6[K], L6[(K + 1) % 6], 682, 16, 14, ScWhite);                         // rám světla na stropě místnosti (strop 7 m)
		}
		Poly(L6, 688, FLinearColor(0.9f, 0.95f, 1.f), 3.f);                             // šestiúhelníkové světlo nad stolkem
	}
	for (const float X : { -310.f, 310.f }) { Mesh(TEXT("SM_Vent"), FVector(X * 2.1f, HallY - 12, 470), -90.f); }   // skříňky v hale pryč: vrážely do úkrytu, vysílačky a servisního výtahu
	Mesh(TEXT("SM_Vent"), FVector(-250, -HallY + 12, 470), 90.f);
	Mesh(TEXT("SM_Locker"), FVector(-HexX - HexAp + 45, 0, 0), 0.f);
	BuildLocker();
	BuildShelf();
	BuildInterior();
	TArray<UActorComponent*> Before; GetComponents(Before);
	BuildWeathering();
	TArray<UActorComponent*> After; GetComponents(After);
	for (UActorComponent* Cmp : After) { if (!Before.Contains(Cmp)) { if (USceneComponent* Sc = Cast<USceneComponent>(Cmp)) { OldParts.Add(Sc); } } } // opotřebení a obal: v kapitole DEN 1 se schová
	BuildPod();
	for (const float S : { -1.f, 1.f }) { Mesh(TEXT("SM_Vent"), FVector(S * (HexX + HexAp - 14), S * 650.f, 480), S > 0 ? 180.f : 0.f); }
	// obchod (vlevo): skříňky; dílna (vpravo): bedny a regál
	for (const float Y : { -660.f, 660.f })
	{
		Part(TEXT("Cube"), FVector(-HexX - 740, Y, 100), FVector(0.5f, 0.9f, 2.0f), ScWhite);
		Part(TEXT("Cube"), FVector(-HexX - 713, Y, 100), FVector(0.02f, 0.06f, 1.9f), ScOrange, FRotator::ZeroRotator, 0.3f);
		Part(TEXT("Cube"), FVector(HexX + 740, Y, 40), FVector(0.8f, 0.8f, 0.8f), ScOrange);
		Part(TEXT("Cube"), FVector(HexX + 740, Y, 100), FVector(0.6f, 0.6f, 0.4f), ScWhite);
	}
	// střecha: parabolická anténa vlevo, stožár s majákem a menší anténa vpravo
	Part(TEXT("Cylinder"), FVector(-HexX, -400, 770), FVector(0.2f, 0.2f, 1.1f), ScSteel);
	Part(TEXT("Cone"), FVector(-HexX, -400, 850), FVector(1.9f, 1.9f, 0.45f), ScWhite, FRotator(150, 30, 0));
	Part(TEXT("Cylinder"), FVector(-HexX, -400, 850), FVector(0.06f, 0.06f, 1.0f), ScSteel, FRotator(-30, 30, 0));
	Part(TEXT("Sphere"), FVector(-HexX + 20, -388, 895), FVector(0.14f, 0.14f, 0.14f), ScOrange, FRotator::ZeroRotator, 1.f);
	Part(TEXT("Cylinder"), FVector(HexX, 440, 930), FVector(0.14f, 0.14f, 4.4f), ScWhite);
	Part(TEXT("Cube"), FVector(HexX, 440, 1040), FVector(1.2f, 0.06f, 0.06f), ScSteel);
	Part(TEXT("Cube"), FVector(HexX, 440, 960), FVector(0.8f, 0.06f, 0.06f), ScSteel);
	Part(TEXT("Sphere"), FVector(HexX, 440, 1155), FVector(0.24f, 0.24f, 0.24f), ScRed, FRotator::ZeroRotator, 6.f);
	Part(TEXT("Cylinder"), FVector(HexX, -230, 750), FVector(0.12f, 0.12f, 0.6f), ScSteel);
	Part(TEXT("Cone"), FVector(HexX, -460, 790), FVector(1.1f, 1.1f, 0.3f), ScWhite, FRotator(140, 200, 0));
}

void ALunarStation::BuildInterior()
{
	using namespace LunarBase;
	const FLinearColor Red(1.f, 0.06f, 0.04f), Amber(1.f, 0.55f, 0.15f);
	const FVector2D SA(-HexX - HexAp, HexR * 0.5), ShelfC = SA + (FVector2D(-HexX, HexR) - SA).GetSafeNormal() * 600.0; // vitrína s houbami
	auto NoCol = [](UStaticMeshComponent* C) { C->SetCollisionEnabled(ECollisionEnabled::NoCollision); return C; };
	for (const FRun& R : Runs) // podél každé zdi zevnitř: obklad spodku, svazek trubek ve 2,9 m, sloupy kolem oken šestiúhelníků
	{
		const FVector2D D = (R.B - R.A).GetSafeNormal();
		const float Len = (R.B - R.A).Size(), Yaw = FMath::RadiansToDegrees(FMath::Atan2(R.In.Y, R.In.X));
		auto At = [&](float U, float Off) { return R.A + D * U + R.In * (10.f + Off); };
		for (float U = 50.f; U < Len - 20.f; U += 100.f) { if (FVector2D::Distance(At(U, 0), ShelfC) > 240.0 && !(R.DoorU > 0.f && R.DoorZ < 100.f && FMath::Abs(U - R.DoorU) < 100.f)) { NoCol(Mesh(TEXT("SM_WallDado"), FVector(At(U, 0), 0), Yaw)); } }
		const FVector2D BoardC(-HallX + 240.0, -HallY);   // tabule HOTOVÉ ZÓNY (LunarFinale) u zadní zdi: trubky ji obejdou
		for (float U = 100.f; U + 100.f <= Len + 5.f; U += 200.f) { if (FVector2D::Distance(At(U, 0), ShelfC) > 320.0 && FVector2D::Distance(At(U, 0), BoardC) > 260.0) { NoCol(Mesh(TEXT("SM_PipeRun"), FVector(At(U, 0), 290), Yaw)); } }
		{ // styl QD: stěna není rovná plocha - svislá žebra, vedení pod stropem a prověšené kabely mezi žebry
			auto Thin = [&](UStaticMeshComponent* C) { NoCol(C); C->SetCastShadow(false); return C; };
			auto Free = [&](float U) { for (const float C : R.Wins) { if (FMath::Abs(U - C) < 175.f) { return false; } } return !(R.DoorU > 0.f && FMath::Abs(U - R.DoorU) < 130.f) && FVector2D::Distance(At(U, 0), ShelfC) > 260.0; };
			const FVector2D Dn = D; const float WYaw = FMath::RadiansToDegrees(FMath::Atan2(Dn.Y, Dn.X));
			for (float U = 100.f; U < Len - 60.f; U += 200.f) { if (Free(U)) { Thin(Part(TEXT("Cube"), FVector(At(U, -2.f), 330), FVector(0.08f, 0.12f, 5.6f), ScDark, FRotator(0, Yaw, 0))); } }
			Thin(Part(TEXT("Cylinder"), FVector(At(Len * 0.5f, 4.f), 470), FVector(0.07f, 0.07f, (Len - 40.f) / 100.f), ScSteel, FRotator(90, WYaw, 0)));
			Thin(Part(TEXT("Cylinder"), FVector(At(Len * 0.5f, 4.f), 492), FVector(0.04f, 0.04f, (Len - 40.f) / 100.f), ScOrange, FRotator(90, WYaw, 0), 0.05f));
			for (float U = 100.f; U + 400.f < Len - 40.f; U += 400.f)
			{
				if (!Free(U + 200.f)) { continue; }
				FVector Prev = FVector(At(U, 10.f), 440);
				for (int32 K = 1; K <= 4; ++K)
				{
					const float T = K / 4.f;
					const FVector Pt = FVector(At(U + 400.f * T, 10.f), 440.f - 34.f * FMath::Sin(PI * T));
					const FVector Dv = Pt - Prev;
					Thin(Part(TEXT("Cylinder"), (Pt + Prev) * 0.5f, FVector(0.025f, 0.025f, Dv.Size() / 100.f), FLinearColor(0.03f, 0.03f, 0.035f), FRotationMatrix::MakeFromZ(Dv).Rotator()));
					Prev = Pt;
				}
			}
		}
		if (Len < 1000.f) { continue; }
		for (const float C : R.Wins)
		{
			for (const float S : { -1.f, 1.f })
			{
				NoCol(Mesh(TEXT("SM_Column"), FVector(At(C + S * 235.f, 0), 0), Yaw));
				Part(TEXT("Cube"), FVector(At(C + S * 235.f, 32.f), 225), FVector(0.06f, 0.14f, 0.05f), Red, FRotator(0, Yaw, 0), 6.f); // nouzová kontrolka
			}
		}
	}
	// hala: sloupy u dveří a v zadních rozích, příčné nosníky a podélné vaznice pod stropem
	for (const float X : { -160.f, 160.f }) { NoCol(Mesh(TEXT("SM_Column"), FVector(X, HallY - 10, 0), -90.f)); }
	for (const float X : { -760.f, 760.f }) { NoCol(Mesh(TEXT("SM_Column"), FVector(X, -HallY + 10, 0), 90.f)); }
	for (const float X : { -660.f, -200.f, 200.f, 660.f })
	{
		Beam(FVector2D(X, -HallY + 10), FVector2D(X, HallY - 10), 592, 40, 22, ScDark);
		Beam(FVector2D(X, -HallY + 10), FVector2D(X, HallY - 10), 586, 6, 40, ScSteel);
	}
	for (const float Y : { -300.f, 300.f }) { Beam(FVector2D(-HallX, Y), FVector2D(HallX, Y), 606, 26, 16, ScDark); }
	// šestiúhelníky: paprsčité nosníky od světla ke sloupkům v rozích, rudé nouzové světlo nízko u zdi
	for (const double Cx : { -HexX, HexX })
	{
		for (int32 K = 0; K < 6; ++K)
		{
			const double A = FMath::DegreesToRadians(90.0 - 60.0 * K);
			const FVector2D Dir(FMath::Cos(A), FMath::Sin(A));
			Beam(FVector2D(Cx, 0) + Dir * 230.0, FVector2D(Cx, 0) + Dir * HexR * 0.95, 640, 34, 22, ScDark);
			Beam(FVector2D(Cx, 0) + Dir * 230.0, FVector2D(Cx, 0) + Dir * HexR * 0.95, 634, 6, 36, ScSteel);
		}
		UPointLightComponent* L = NewObject<UPointLightComponent>(this);
		L->SetupAttachment(RootComponent); L->SetRelativeLocation(FVector(Cx, Cx < 0 ? -HexR * 0.7 : HexR * 0.7, 80));
		L->SetIntensityUnits(ELightUnits::Candelas); L->SetIntensity(3.f); L->SetAttenuationRadius(900.f); L->SetLightColor(Red); L->SetCastShadows(false);
		L->RegisterComponent();
	}
	// zadní servisní vchod v zadní zdi haly: posuvné dveře (E), rám, stříška a rudé světlo venku
	BackDoor = Part(TEXT("Cube"), FVector(BackDoorX, -HallY - 4, 110), FVector(1.4f, 0.08f, 2.2f), ScSteel);
	for (const float S2 : { -1.f, 1.f })
	{
		for (const float Side : { -1.f, 1.f }) { NoCol(Part(TEXT("Cube"), FVector(BackDoorX + Side * 76.f, -HallY + S2 * 13.f, 115), FVector(0.12f, 0.06f, 2.3f), ScOrange, FRotator::ZeroRotator, 0.2f)); }
		NoCol(Part(TEXT("Cube"), FVector(BackDoorX, -HallY + S2 * 13.f, 226), FVector(1.64f, 0.06f, 0.12f), ScOrange, FRotator::ZeroRotator, 0.2f));
	}
	for (int32 K = 0; K < 7; ++K) { Part(TEXT("Cube"), FVector(BackDoorX - 60 + 20 * K, -HallY + 40, 3), FVector(0.09f, 0.42f, 0.01f), K % 2 ? ScDark : ScOrange, FRotator(0, 45, 0), 0.12f); }
	NoCol(Part(TEXT("Cube"), FVector(BackDoorX, -HallY - 95, 265), FVector(2.2f, 1.7f, 0.08f), ScInner));
	for (const float Side : { -1.f, 1.f }) { NoCol(Part(TEXT("Cylinder"), FVector(BackDoorX + Side * 100.f, -HallY - 170, 132), FVector(0.07f, 0.07f, 2.64f), ScSteel * 0.6f)); }
	NoCol(Part(TEXT("Cube"), FVector(BackDoorX, -HallY - 20, 245), FVector(0.2f, 0.08f, 0.1f), FLinearColor(1.f, 0.08f, 0.04f), FRotator::ZeroRotator, 6.f));
	{
		UPointLightComponent* BL = NewObject<UPointLightComponent>(this);
		BL->SetupAttachment(RootComponent); BL->SetRelativeLocation(FVector(BackDoorX, -HallY - 90, 230));
		BL->SetIntensityUnits(ELightUnits::Candelas); BL->SetIntensity(6.f); BL->SetAttenuationRadius(650.f); BL->SetLightColor(FLinearColor(1.f, 0.12f, 0.06f)); BL->SetCastShadows(false);
		BL->RegisterComponent();
	}
	Text(FVector(BackDoorX, -HallY - 40, 290), 14.f, ScOrange, TEXT("SERVISNÍ VCHOD"));
	Text(FVector(BackDoorX, -HallY + 40, 290), 12.f, FLinearColor(0.85f, 0.8f, 0.7f), TEXT("ZADNÍ VCHOD  /  NA NOC ZAVŘÍT"));
	// kamery nad oběma vchody a dva monitory v hale nad skříňkami u vchodu (zrnité, pomalý snímek)
	{
		UMaterialInterface* PM = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Poster.M_Poster"));
		// KAM 1 na stožáru 15 m před komorou, šikmo a zvýšeně (je vidět celá komora a plošina před ní); KAM 2 nad servisním vchodem v nočním vidění
		const FVector CamPos[2] = { FVector(260, HallY + 1500, 560), FVector(BackDoorX, -HallY - 650, 330) };
		const FVector CamLook[2] = { FVector(0, HallY + 250, 120), FVector(BackDoorX, -HallY, 110) };
		const TCHAR* CamName[2] = { TEXT("KAM 1  /  VCHOD"), TEXT("KAM 2  /  SERVIS") };
		for (int32 I = 0; I < 2; ++I)
		{
			UTextureRenderTarget2D* RT = NewObject<UTextureRenderTarget2D>(this);
			RT->InitAutoFormat(240, 136); RT->UpdateResourceImmediate(true);
			USceneCaptureComponent2D* SC = NewObject<USceneCaptureComponent2D>(this);
			SC->SetupAttachment(RootComponent); SC->SetRelativeLocationAndRotation(CamPos[I], (CamLook[I] - CamPos[I]).Rotation());
			SC->FOVAngle = 75.f; SC->TextureTarget = RT; SC->bCaptureEveryFrame = false; SC->bCaptureOnMovement = false;
			SC->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
			SC->PostProcessSettings.bOverride_AutoExposureBias = true; SC->PostProcessSettings.AutoExposureBias = 1.5f;
			if (I == 1) // noční vidění: zesílené, bez barev, zelené, zrnité
			{
				FPostProcessSettings& PP = SC->PostProcessSettings;
				PP.AutoExposureBias = 7.f;
				PP.bOverride_ColorGamma = true; PP.ColorGamma = FVector4(1.7f, 1.7f, 1.7f, 1.f);   // zesílené stíny
				PP.bOverride_ColorSaturation = true; PP.ColorSaturation = FVector4(0.f, 0.f, 0.f, 1.f);
				PP.bOverride_ColorGain = true; PP.ColorGain = FVector4(0.45f, 1.6f, 0.5f, 1.f);
				PP.bOverride_ColorContrast = true; PP.ColorContrast = FVector4(1.25f, 1.25f, 1.25f, 1.f);
				PP.bOverride_FilmGrainIntensity = true; PP.FilmGrainIntensity = 0.8f;
				PP.bOverride_VignetteIntensity = true; PP.VignetteIntensity = 0.9f;
			}
			SC->RegisterComponent();
			Cams.Add(SC);
			NoCol(Part(TEXT("Cube"), CamPos[I] + FVector(0, 0, 20), FVector(0.3f, 0.2f, 0.15f), ScDark));                    // kamera
			if (I == 0) { Part(TEXT("Cube"), FVector(CamPos[I].X, CamPos[I].Y, CamPos[I].Z * 0.5f), FVector(0.1f, 0.1f, CamPos[I].Z / 100.f), ScDark); }   // stožár kamery
			NoCol(Part(TEXT("Cube"), CamPos[I] + FVector(0, 0, 32), FVector(0.04f, 0.04f, 0.04f), FLinearColor(1.f, 0.05f, 0.03f), FRotator::ZeroRotator, 8.f));
			const FVector Mon(-380.f + I * 150.f, HallY - 45, 420);                                         // nad svazkem trubek (290-330 cm)
			NoCol(Part(TEXT("Cube"), Mon + FVector(0, 4, 0), FVector(1.36f, 0.08f, 0.84f), ScDark)); NoCol(Part(TEXT("Cube"), Mon + FVector(0, 22, 0), FVector(0.1f, 0.36f, 0.1f), ScDark)); // držák do zdi                            // rámeček monitoru
			UStaticMeshComponent* Sc = NoCol(Part(TEXT("Plane"), Mon - FVector(0, 2.5f, 0), FVector(1.24f, 0.72f, 1.f), FLinearColor::White, FRotator(0.f, 180.f, 90.f), 0.f));
			Sc->SetCastShadow(false);
			if (PM) { UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(PM, Sc); M->SetTextureParameterValue(TEXT("Tex"), RT); Sc->SetMaterial(0, M); }
			UStaticMeshComponent* St = NoCol(Part(TEXT("Cube"), Mon - FVector(0, 4.f, 0), FVector(1.24f, 0.01f, 0.72f), FLinearColor(0.5f, 0.5f, 0.52f), FRotator::ZeroRotator, 1.4f)); // šum při výpadku
			St->SetVisibility(false); Statics.Add(St);
			Text(Mon + FVector(0, -30, 52), 8.f, FLinearColor(0.4f, 1.f, 0.5f), CamName[I]);
		}
	}
	// stopy pavouka od zadních dveří dovnitř a zase ven (ukážou se ráno po noci s otevřenými zadními dveřmi)
	Prints = NewObject<USceneComponent>(this); Prints->SetupAttachment(RootComponent); Prints->RegisterComponent();
	for (int32 K = 0; K < 22; ++K)
	{
		const float T = K / 21.f, Back2 = K > 10 ? 1.f : 0.f, U = Back2 > 0.f ? 1.f - (T - 0.5f) * 2.f : T * 2.f;
		const FVector P = FVector(BackDoorX + 40.f * U + Back2 * 60.f + (K % 2 ? 14.f : -14.f), -HallY + 30.f + 420.f * U, 3.5f);
		UStaticMeshComponent* Pr = NoCol(Part(TEXT("Sphere"), P, FVector(0.16f, 0.09f, 0.008f), FLinearColor(0.03f, 0.03f, 0.03f), FRotator(0.f, Back2 > 0.f ? -80.f : 80.f, 0.f)));
		Pr->SetCastShadow(false); Pr->AttachToComponent(Prints, FAttachmentTransformRules::KeepRelativeTransform);
	}
	Prints->SetVisibility(false, true);
	{ // krabice ZTRÁTY A NÁLEZY v sekci NÁKUP pod oknem (E = obsah)
		const FVector2D A(-HexX, HexR), B(-HexX + HexAp, HexR * 0.5), D = (B - A).GetSafeNormal(), In = (FVector2D(-HexX, 0) - (A + B) * 0.5).GetSafeNormal();
		const FVector2D C = A + D * 560.0 + In * 55.0;
		const float Yb = FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X));
		LostBox = Part(TEXT("Cube"), FVector(C, 30), FVector(0.9f, 0.6f, 0.6f), FLinearColor(0.42f, 0.3f, 0.16f), FRotator(0, Yb, 0));
		for (int32 K = 0; K < 3; ++K) { NoCol(Part(TEXT("Cube"), FVector(C, 8.f + K * 22.f), FVector(0.92f, 0.62f, 0.03f), ScDark, FRotator(0, Yb, 0))); }
		NoCol(Part(TEXT("Cube"), FVector(C + In * 31.f, 40), FVector(0.6f, 0.01f, 0.16f), FLinearColor(0.85f, 0.82f, 0.7f), FRotator(0, Yb, 0)));
		Text(FVector(C + In * 45.f, 85), 10.f, FLinearColor(0.85f, 0.8f, 0.7f), TEXT("ZTRÁTY A NÁLEZY"));
		for (int32 K = 0; K < 8; ++K) // nalezené věci leží na víku (2,5x zvětšené, ať jsou vidět), skryté dokud se nenajdou
		{
			const FVector2D Q = C + D * (-33.f + (K % 4) * 22.f) + In * (K < 4 ? -12.f : 12.f);
			UStaticMeshComponent* Lm = Mesh(*FString::Printf(TEXT("SM_Lost_%d"), K + 1), FVector(Q, 60.5f), Yb + 15.f * (K % 3));
			Lm->SetRelativeScale3D(FVector(2.5f)); Lm->SetCollisionEnabled(ECollisionEnabled::NoCollision); Lm->SetVisibility(false);
			LostMeshes.Add(Lm);
		}
	}
	// slabé výplňové světlo bez stínů: tma zůstane jen v koutech a za předměty
	for (const FVector& At : { FVector(0, 0, 320), FVector(-HexX, 0, 360), FVector(HexX, 0, 360) })
	{
		UPointLightComponent* Fill = NewObject<UPointLightComponent>(this);
		Fill->SetupAttachment(RootComponent); Fill->SetRelativeLocation(At);
		Fill->SetIntensityUnits(ELightUnits::Candelas); Fill->SetIntensity(11.f); Fill->SetAttenuationRadius(1500.f); Fill->SetCastShadows(false);
		Fill->SetLightColor(FLinearColor(0.35f, 0.58f, 0.75f));   // studená výplň: stíny do modrozelena Fill->RegisterComponent();
	}
	// výstražné pruhy na podlaze u vchodu a u výtahu
	for (int32 K = 0; K < 10; ++K)
	{
		Part(TEXT("Cube"), FVector(-90 + 20 * K, HallY - 40, 3), FVector(0.09f, 0.42f, 0.01f), K % 2 ? ScDark : ScOrange, FRotator(0, 45, 0), 0.12f);
		if (K < 7) { Part(TEXT("Cube"), FVector(LiftX - 60 + 20 * K, -HallY + 40, 3), FVector(0.09f, 0.42f, 0.01f), K % 2 ? ScDark : ScOrange, FRotator(0, 45, 0), 0.12f); }
	}
	// jantarová světýlka nad vchodem a cedule (kreslí HUD, zeď je zakryje zvenku)
	for (const float X : { -160.f, 160.f }) { Part(TEXT("Cube"), FVector(X, HallY - 50, 430), FVector(0.12f, 0.06f, 0.08f), Amber, FRotator::ZeroRotator, 5.f); }
	const FLinearColor Sign(0.85f, 0.8f, 0.7f);
	{ // BRÁNA VEN (testování ve třídě: hráči nevěděli, kudy ze základny): svítící rám kolem vnitřních dveří, světlo a šipky v podlaze
		const FLinearColor Gate(1.f, 0.55f, 0.08f);
		for (const float X : { -150.f, 150.f })
		{
			Part(TEXT("Cube"), FVector(X, HallY - 30, 160), FVector(0.34f, 0.34f, 3.2f), ScDark);
			Part(TEXT("Cube"), FVector(X, HallY - 48, 160), FVector(0.1f, 0.04f, 3.0f), Gate, FRotator::ZeroRotator, 6.f)->SetCollisionEnabled(ECollisionEnabled::NoCollision);   // svítící pruh na sloupu
			for (int32 K = 0; K < 6; ++K) { Part(TEXT("Cube"), FVector(X, HallY - 48, 30 + K * 50), FVector(0.3f, 0.03f, 0.12f), K % 2 ? ScDark : Gate, FRotator(0, 0, 35), 1.5f)->SetCollisionEnabled(ECollisionEnabled::NoCollision); }
		}
		Part(TEXT("Cube"), FVector(0, HallY - 30, 335), FVector(3.34f, 0.4f, 0.5f), ScDark);
		Part(TEXT("Cube"), FVector(0, HallY - 52, 335), FVector(3.0f, 0.04f, 0.32f), Gate, FRotator::ZeroRotator, 8.f)->SetCollisionEnabled(ECollisionEnabled::NoCollision);   // svítící nadpraží
		UPointLightComponent* GL = NewObject<UPointLightComponent>(this);
		GL->SetupAttachment(RootComponent); GL->SetRelativeLocation(FVector(0, HallY - 160, 300));
		GL->SetIntensityUnits(ELightUnits::Candelas); GL->SetIntensity(45.f); GL->SetAttenuationRadius(900.f); GL->SetLightColor(Gate); GL->SetCastShadows(false); GL->RegisterComponent();
		for (int32 K = 0; K < 4; ++K) // šipky v podlaze od středu haly k bráně
		{
			const double Y = 40.0 + K * 120.0;
			for (const float Sg : { -1.f, 1.f }) { Part(TEXT("Cube"), FVector(Sg * 26.f, Y, 5), FVector(0.75f, 0.14f, 0.01f), Gate, FRotator(0, 90.f - Sg * 45.f, 0), 3.f)->SetCollisionEnabled(ECollisionEnabled::NoCollision); }
		}
		for (int32 K = 0; K < 4; ++K) // a od středu k výbavě (modře)
		{
			const double X = 160.0 + K * 140.0;
			for (const float Sg : { -1.f, 1.f }) { Part(TEXT("Cube"), FVector(X, Sg * 26.f, 5), FVector(0.75f, 0.14f, 0.01f), FLinearColor(0.3f, 0.65f, 1.f), FRotator(0, Sg * 45.f, 0), 3.f)->SetCollisionEnabled(ECollisionEnabled::NoCollision); }
		}
		Text(FVector(0, HallY - 60, 410), 46.f, Gate, TEXT("VÝCHOD VEN"));
		Text(FVector(0, HallY - 60, 372), 17.f, ScWhite, TEXT("v komoře stiskni PŘETLAKOVAT [E]  /  na noc zavřít"));
	}
	Text(FVector(LiftX, -HallY + 45, 290), 13.f, Sign, TEXT("SERVISNÍ VÝTAH  /  MIMO PROVOZ"));
	Text(FVector(-HexX, -HexR + 120, 420), 18.f, Sign, TEXT("SEKCE A  /  NÁKUP"));
	Text(FVector(HexX, -HexR + 120, 420), 18.f, Sign, TEXT("SEKCE B  /  DÍLNA"));
	Text(FVector(-HallX + 60, 0, 520), 14.f, Sign, TEXT("PŘETLAK 0,97 atm"));
	Text(FVector(HallX - 60, 0, 520), 14.f, FLinearColor(0.9f, 0.2f, 0.15f), TEXT("O2: 21 %   ODPOČET SMĚNY: 212"));
}

void ALunarStation::BuildWeathering()
{
	using namespace LunarBase;
	FRandomStream Rs(212);
	auto NoCol = [](UStaticMeshComponent* C) { C->SetCollisionEnabled(ECollisionEnabled::NoCollision); return C; };
	for (const FRun& R : Runs) // zvenku: šmouhy rzi a špíny pod pruhy, závěje prachu u paty zdi, chybějící panely s holými žebry
	{
		const FVector2D D = (R.B - R.A).GetSafeNormal(), Out = -R.In;
		const float Len = (R.B - R.A).Size(), Yaw = FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X));
		auto Free = [&](float U, float Half) { for (const float C : R.Wins) { if (FMath::Abs(U - C) < 140.f + Half) { return false; } } return U > Half + 20.f && U < Len - Half - 20.f; };
		const int32 NS = FMath::RoundToInt(Len / 160.f);
		for (int32 K = 0; K < NS; ++K) // šmouhy stékají od pruhu dolů
		{
			const float U = Rs.FRandRange(30.f, Len - 30.f), W = Rs.FRandRange(8.f, 26.f), Hs = Rs.FRandRange(60.f, 260.f), Top = Rs.FRand() < 0.5f ? R.H - 130.f : 330.f;
			if (!Free(U, W)) { continue; }
			NoCol(Part(TEXT("Cube"), FVector(R.A + D * U + Out * 11.f, Top - Hs * 0.5f), FVector(W / 100.f, 0.01f, Hs / 100.f), Rs.FRand() < 0.4f ? ScFaded * 0.6f : ScGrime, FRotator(0, Yaw, 0)));
		}
		for (int32 K = 0; K < FMath::Max(1, NS / 3); ++K) // závěje
		{
			const float U = Rs.FRandRange(60.f, Len - 60.f), Sz = Rs.FRandRange(1.2f, 2.6f);
			NoCol(Part(TEXT("Sphere"), FVector(R.A + D * U + Out * (20.f + Sz * 18.f), -Sz * 8.f), FVector(Sz * 1.6f, Sz, Sz * 0.45f), ScDust, FRotator(0, Yaw + Rs.FRandRange(-20.f, 20.f), 0)));
		}
		const float U = Rs.FRandRange(150.f, Len - 150.f), Z = Rs.FRandRange(380.f, R.H - 180.f); // chybějící panel
		if (R.H > 600.f && Free(U, 80.f))
		{
			NoCol(Part(TEXT("Cube"), FVector(R.A + D * U + Out * 11.f, Z), FVector(1.4f, 0.01f, 0.9f), ScDark, FRotator(0, Yaw, 0)));
			for (int32 J = -2; J <= 2; ++J) { NoCol(Part(TEXT("Cube"), FVector(R.A + D * (U + J * 28.f) + Out * 13.f, Z), FVector(0.05f, 0.03f, 0.9f), ScSteel * 0.6f, FRotator(0, Yaw, 0))); }
			NoCol(Part(TEXT("Cube"), FVector(R.A + D * (U + 95.f) + Out * 30.f, 6), FVector(1.3f, 0.85f, 0.03f), ScWhite * 0.7f, FRotator(4, Yaw + 20.f, 8))); // panel leží pod ním
		}
		if (Rs.FRand() < 0.5f && R.H > 600.f) // utržený kabel visí ze střechy
		{
			const float Uc = Rs.FRandRange(100.f, Len - 100.f);
			NoCol(Part(TEXT("Cylinder"), FVector(R.A + D * Uc + Out * 24.f, R.H - 220.f), FVector(0.04f, 0.04f, 4.4f), ScDark, FRotator(0, Yaw, Rs.FRandRange(-9.f, 9.f))));
		}
	}
	// technopunkový obal z geometry nodes (Tools/make_base_greebles_gn.py): serepetičky po zdech a střechách, prověšené kabely, kůly
	NoCol(Mesh(TEXT("SM_BaseGreebles"), FVector::ZeroVector, 0.f));
	// neonové cedule (rám SM_GrSign, svítící plocha, nápis kreslí HUD, barevné světlo do prachu)
	auto Neon = [&](FVector2D A, FVector2D B, FVector2D Ref, float U, float Z, const TCHAR* Str, const FLinearColor& Col)
	{
		const FVector2D D = (B - A).GetSafeNormal();
		FVector2D Out(D.Y, -D.X);
		if (FVector2D::DotProduct((A + B) * 0.5 - Ref, Out) < 0.0) { Out = -Out; }
		const FVector2D At = A + D * U + Out * 10.0;
		const float Yo = FMath::RadiansToDegrees(FMath::Atan2(Out.Y, Out.X));
		NoCol(Mesh(TEXT("SM_GrSign"), FVector(At, Z), Yo));
		Part(TEXT("Cube"), FVector(At + Out * 52.0, Z + 40), FVector(0.02f, 2.3f, 0.7f), Col * 0.3f, FRotator(0, Yo, 0), 1.5f);
		Text(FVector(At + Out * 75.0, Z + 40), 30.f, Col, Str);
		UPointLightComponent* L = NewObject<UPointLightComponent>(this);
		L->SetupAttachment(RootComponent); L->SetRelativeLocation(FVector(At + Out * 160.0, Z + 20));
		L->SetIntensityUnits(ELightUnits::Candelas); L->SetIntensity(6.f); L->SetAttenuationRadius(700.f); L->SetLightColor(Col); L->SetCastShadows(false);
		L->RegisterComponent();
		if (UAudioComponent* Hum = LunarAudio::MakeLoop(L, TEXT("SFX_Neon_Hum"), 0.4f, 1100.f)) { Hum->Play(FMath::FRandRange(0.f, 4.f)); } // hluboký tichý brum
	};
	Neon(FVector2D(-HexX, HexR), FVector2D(-HexX + HexAp, HexR * 0.5), FVector2D(-HexX, 0), 600.f, 585.f, TEXT("NÁKUP 24/7"), FLinearColor(0.75f, 1.f, 0.2f));
	Neon(FVector2D(HexX - HexAp, HexR * 0.5), FVector2D(HexX, HexR), FVector2D(HexX, 0), 600.f, 585.f, TEXT("UPGRADE!"), FLinearColor(1.f, 0.35f, 0.08f));
	Neon(FVector2D(-HallX, HallY), FVector2D(-100, HallY), FVector2D(0, 0), 280.f, 262.f, TEXT("PRACH = KREDITY"), FLinearColor(0.3f, 0.9f, 1.f));
	Neon(FVector2D(-HallX, -HallY), FVector2D(473, -HallY), FVector2D(0, 0), 300.f, 430.f, TEXT("HLEDÁME ZAMETAČE"), FLinearColor(1.f, 0.15f, 0.1f));
	// silueta pavouka, která v noci občas přeběhne za oknem (Tick); černá, dvě rudé tečky očí
	Sil = NewObject<USceneComponent>(this); Sil->SetupAttachment(RootComponent); Sil->RegisterComponent();
	auto SilPart = [&](const TCHAR* Msh, const FVector& At, const FVector& Sz, const FRotator& R, const FLinearColor& Cl, float Gl)
	{
		UStaticMeshComponent* C = NoCol(Part(Msh, At, Sz, Cl, R, Gl)); C->AttachToComponent(Sil, FAttachmentTransformRules::KeepRelativeTransform); C->SetCastShadow(false);
	};
	const FLinearColor Blk(0.01f, 0.01f, 0.012f);
	SilPart(TEXT("Sphere"), FVector(0, 0, 130), FVector(1.7f, 1.0f, 0.75f), FRotator::ZeroRotator, Blk, 0.f);
	SilPart(TEXT("Sphere"), FVector(95, 0, 120), FVector(0.7f, 0.6f, 0.55f), FRotator::ZeroRotator, Blk, 0.f);
	for (const float Sd : { -1.f, 1.f })
	{
		SilPart(TEXT("Sphere"), FVector(122, Sd * 12.f, 128), FVector(0.07f, 0.07f, 0.07f), FRotator::ZeroRotator, FLinearColor(1.f, 0.05f, 0.02f), 8.f);
		for (int32 K = 0; K < 4; ++K)
		{
			const FVector Hip(50.f - K * 35.f, Sd * 35.f, 135.f), Knee(70.f - K * 45.f, Sd * 130.f, 190.f), Foot(85.f - K * 55.f, Sd * 175.f, 0.f);
			for (const TPair<FVector, FVector>& Sg : { TPair<FVector, FVector>(Hip, Knee), TPair<FVector, FVector>(Knee, Foot) })
			{
				const FVector Dv = Sg.Value - Sg.Key;
				SilPart(TEXT("Cylinder"), (Sg.Key + Sg.Value) * 0.5f, FVector(0.07f, 0.07f, Dv.Size() / 100.f), FRotationMatrix::MakeFromZ(Dv).Rotator(), Blk, 0.f);
			}
		}
	}
	Sil->SetVisibility(false, true);
	// prasklé okno vlevo od vchodu: paprsky prasklin na skle
	for (int32 K = 0; K < 7; ++K)
	{
		const float A = K * 51.f + 10.f, L = 25.f + (K % 3) * 22.f;
		const FVector2D Dir(FMath::Cos(FMath::DegreesToRadians(A)), FMath::Sin(FMath::DegreesToRadians(A)));
		Part(TEXT("Cube"), FVector(-560 + Dir.X * L * 0.5f, HallY + 3, 195 + Dir.Y * L * 0.5f), FVector(L / 100.f, 0.005f, 0.012f), FLinearColor(0.85f, 0.9f, 0.95f), FRotator(-A, 0, 0), 0.6f);
	}
	// harampádí před základnou: převrácený sud, rozbitá bedna, opuštěný vozík
	NoCol(Part(TEXT("Cylinder"), FVector(-420, HallY + 260, 30), FVector(0.6f, 0.6f, 0.9f), ScFaded, FRotator(0, 30, 90)));
	Part(TEXT("Cube"), FVector(470, HallY + 300, 30), FVector(0.8f, 0.6f, 0.6f), ScFaded * 0.8f, FRotator(0, 23, 11));
	NoCol(Part(TEXT("Cube"), FVector(560, HallY + 360, 4), FVector(0.7f, 0.5f, 0.06f), ScFaded * 0.6f, FRotator(0, -40, 0)));
	NoCol(Part(TEXT("Cube"), FVector(-HexX - 300, HexR + 200, 20), FVector(1.8f, 0.9f, 0.3f), ScSteel * 0.6f, FRotator(0, 70, 6)));
	for (const float S : { -1.f, 1.f }) { NoCol(Part(TEXT("Cylinder"), FVector(-HexX - 300 + S * 50, HexR + 200 + S * 20, 10), FVector(0.3f, 0.3f, 0.1f), ScDark, FRotator(90, 70, 0))); }
}

void ALunarStation::BuildPod()
{
	using namespace LunarBase;
	// pravý šestiúhelník, zadní zeď (K = 2): schody podél zdi zevnitř, plošina v 4,2 m, průchod ve zdi, chodbička ven a obytná kapsle
	const FVector2D A(HexX + HexAp, -HexR * 0.5), B(HexX, -HexR), D = (B - A).GetSafeNormal();
	FVector2D Out(D.Y, -D.X); if (FVector2D::DotProduct((A + B) * 0.5 - FVector2D(HexX, 0), Out) < 0.0) { Out = -Out; }
	const FVector2D In = -Out, Dc = A + D * PodDoorU;
	const float YawD = FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X)), YawO = FMath::RadiansToDegrees(FMath::Atan2(Out.Y, Out.X));
	const FVector Up(0, 0, 1);
	auto P3 = [](const FVector2D& V, float Z) { return FVector(V, Z); };
	auto NoCol = [](UStaticMeshComponent* C) { C->SetCollisionEnabled(ECollisionEnabled::NoCollision); return C; };
	// schody: 21 stupňů po 20 cm, šlapadla s kolizí, schodnice a zábradlí
	for (int32 K = 1; K <= 21; ++K) { Part(TEXT("Cube"), P3(A + D * (120.f + (K - 0.5f) * 30.f) + In * 125.f, K * 20.f - 3.f), FVector(0.32f, 1.3f, 0.06f), ScSteel, FRotator(0, YawD, 0)); }
	const float SLen = FMath::Sqrt(630.f * 630.f + 420.f * 420.f), SPitch = FMath::RadiansToDegrees(FMath::Atan2(420.f, 630.f));
	for (const float W : { 58.f, 192.f })
	{
		NoCol(Part(TEXT("Cube"), P3(A + D * 435.f + In * W, 205.f), FVector(SLen / 100.f, 0.06f, 0.22f), ScDark, FRotator(SPitch, YawD, 0)));
	}
	NoCol(Part(TEXT("Cube"), P3(A + D * 435.f + In * 192.f, 305.f), FVector(SLen / 100.f, 0.04f, 0.04f), ScOrange, FRotator(SPitch, YawD, 0), 0.2f)); // madlo
	for (int32 K = 0; K < 7; ++K) { const float U = 150.f + K * 100.f; NoCol(Part(TEXT("Cube"), P3(A + D * U + In * 192.f, (U - 120.f) / 630.f * 420.f + 50.f), FVector(0.04f, 0.04f, 1.0f), ScDark, FRotator(0, YawD, 0))); }
	// plošina, můstek ke zdi, zábradlí s kolizí
	Part(TEXT("Cube"), P3(A + D * 920.f + In * 125.f, PodFloor - 5.f), FVector(3.7f, 1.3f, 0.1f), ScSteel, FRotator(0, YawD, 0));
	Part(TEXT("Cube"), P3(A + D * PodDoorU + In * 35.f, PodFloor - 5.f), FVector(1.4f, 0.5f, 0.1f), ScSteel, FRotator(0, YawD, 0));
	Part(TEXT("Cube"), P3(A + D * 920.f + In * 192.f, PodFloor + 50.f), FVector(3.7f, 0.04f, 1.0f), ScDark, FRotator(0, YawD, 0));
	Part(TEXT("Cube"), P3(A + D * 1105.f + In * 125.f, PodFloor + 50.f), FVector(0.04f, 1.3f, 1.0f), ScDark, FRotator(0, YawD, 0));
	NoCol(Part(TEXT("Cube"), P3(A + D * 920.f + In * 192.f, PodFloor + 100.f), FVector(3.7f, 0.05f, 0.05f), ScOrange, FRotator(0, YawD, 0), 0.2f));
	// rám průchodu (zevnitř i zvenku) a cedule
	for (const float S : { -1.f, 1.f })
	{
		for (const float Side : { -1.f, 1.f }) { NoCol(Part(TEXT("Cube"), P3(Dc + D * (Side * 76.f) + Out * (S * 13.f), PodFloor + 110.f), FVector(0.12f, 0.06f, 2.3f), ScOrange, FRotator(0, YawD, 0), 0.2f)); }
		NoCol(Part(TEXT("Cube"), P3(Dc + Out * (S * 13.f), PodFloor + 226.f), FVector(1.64f, 0.06f, 0.12f), ScOrange, FRotator(0, YawD, 0), 0.2f));
	}
	Text(P3(Dc + In * 40.f, PodFloor + 250.f), 13.f, FLinearColor(0.85f, 0.8f, 0.7f), TEXT("KAPSLE 7  /  UBYTOVÁNÍ POSÁDKY"));
	// chodbička ze zdi ven (2,55 m)
	const FVector2D Cc = Dc + Out * 137.f;
	Part(TEXT("Cube"), P3(Cc, PodFloor - 5.f), FVector(2.55f, 1.6f, 0.1f), ScSteel, FRotator(0, YawO, 0));
	Part(TEXT("Cube"), P3(Cc, PodFloor + 235.f), FVector(2.55f, 1.8f, 0.1f), ScInner, FRotator(0, YawO, 0));
	for (const float S : { -1.f, 1.f }) { Part(TEXT("Cube"), P3(Cc + D * (S * 85.f), PodFloor + 115.f), FVector(2.55f, 0.1f, 2.4f), ScInner, FRotator(0, YawO, 0)); }
	for (const float T : { 30.f, 137.f, 245.f }) // žebra chodbičky
	{
		for (const float S : { -1.f, 1.f }) { NoCol(Part(TEXT("Cube"), P3(Dc + Out * T + D * (S * 92.f), PodFloor + 115.f), FVector(0.14f, 0.08f, 2.5f), ScDark, FRotator(0, YawO, 0))); }
		NoCol(Part(TEXT("Cube"), P3(Dc + Out * T, PodFloor + 243.f), FVector(0.14f, 1.95f, 0.08f), ScDark, FRotator(0, YawO, 0)));
	}
	// kapsle: osmiboký válec podél Out (4,5 m), osa ve výšce PodFloor + 143, zadní čelo s otvorem pro chodbičku, přední čelo prosklené
	const float Ri = 138.6f, Pw = 115.f, L0 = 265.f, LL = 450.f, Zc = PodFloor + Ri + 4.f;
	const FVector Ax = FVector(Out, 0.f), Side = FVector(D, 0.f), Mid = P3(Dc + Out * (L0 + LL * 0.5f), Zc);
	for (int32 K = 0; K < 8; ++K)
	{
		const float Th = FMath::DegreesToRadians(K * 45.f);
		const FVector Nrm = Side * FMath::Cos(Th) + Up * FMath::Sin(Th);
		UStaticMeshComponent* Pn = Part(TEXT("Cube"), Mid + Nrm * Ri, FVector(LL / 100.f, Pw / 100.f, 0.08f), K % 2 ? FLinearColor(0.16f, 0.17f, 0.19f) : FLinearColor(0.11f, 0.115f, 0.13f), FRotationMatrix::MakeFromXZ(Ax, Nrm).Rotator());
		if (K == 1 || K == 3) { NoCol(Part(TEXT("Cube"), Mid + Nrm * (Ri + 5.f), FVector(LL / 100.f * 0.8f, 0.14f, 0.03f), ScFaded, FRotator(FRotationMatrix::MakeFromXZ(Ax, Nrm).Rotator()))); } // pruh
		(void)Pn;
	}
	for (int32 J = 0; J < 4; ++J) // obruče
	{
		const FVector C = Mid + Ax * (-LL * 0.5f + 20.f + J * (LL - 40.f) / 3.f);
		for (int32 K = 0; K < 8; ++K)
		{
			const float Th = FMath::DegreesToRadians(K * 45.f); const FVector Nrm = Side * FMath::Cos(Th) + Up * FMath::Sin(Th);
			NoCol(Part(TEXT("Cube"), C + Nrm * (Ri + 6.f), FVector(0.16f, Pw / 100.f + 0.02f, 0.05f), ScDark, FRotationMatrix::MakeFromXZ(Ax, Nrm).Rotator()));
		}
	}
	Part(TEXT("Cube"), Mid + Up * (-Ri + 8.f), FVector(LL / 100.f, 2.3f, 0.06f), ScSteel, FRotator(0, YawO, 0));           // rovná podlaha uvnitř
	const FVector Back = P3(Dc + Out * L0, Zc), Front = P3(Dc + Out * (L0 + LL), Zc);
	for (const float S : { -1.f, 1.f }) { Part(TEXT("Cube"), Back + Side * (S * 112.f), FVector(0.08f, 0.56f, 2.8f), ScInner, FRotator(0, YawO, 0)); } // zadní čelo kolem chodbičky
	Part(TEXT("Cube"), Back + Up * 118.f, FVector(0.08f, 2.8f, 0.4f), ScInner, FRotator(0, YawO, 0));
	UStaticMeshComponent* G = Part(TEXT("Cube"), Front, FVector(0.04f, 2.6f, 2.6f), ScGlass, FRotator(0, YawO, 0));          // panoramatické okno
	if (UMaterialInterface* GM = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_LunarGlass.M_LunarGlass"))) { UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(GM, G); M->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.5f, 0.75f, 0.9f)); M->SetScalarParameterValue(TEXT("Opacity"), 0.14f); G->SetMaterial(0, M); }
				G->SetCastShadow(false); // sklem světlo projde
	for (const float S : { -1.f, 1.f })
	{
		NoCol(Part(TEXT("Cube"), Front + Side * (S * 132.f), FVector(0.14f, 0.16f, 2.8f), ScDark, FRotator(0, YawO, 0)));
		NoCol(Part(TEXT("Cube"), Front + Up * (S * 132.f), FVector(0.14f, 2.8f, 0.16f), ScDark, FRotator(0, YawO, 0)));
	}
	NoCol(Part(TEXT("Cube"), Front, FVector(0.1f, 0.06f, 2.7f), ScDark, FRotator(0, YawO, 0)));
	// podpěry do prachu
	for (const float S : { -1.f, 1.f })
	{
		const FVector Top = Mid + Up * (-Ri) + Ax * (S * 140.f), Foot = FVector(FVector2D(Top) + Out * (S * 120.f) + D * 110.f, 0.f), Foot2 = FVector(FVector2D(Top) + Out * (S * 120.f) - D * 110.f, 0.f);
		for (const FVector& F : { Foot, Foot2 })
		{
			const FVector Dv = Top - F;
			NoCol(Part(TEXT("Cylinder"), (Top + F) * 0.5f, FVector(0.14f, 0.14f, Dv.Size() / 100.f), ScSteel * 0.7f, FRotationMatrix::MakeFromZ(Dv).Rotator()));
			NoCol(Part(TEXT("Cube"), F + Up * 5.f, FVector(0.5f, 0.5f, 0.1f), ScDark));
		}
	}
	// vnitřek: kavalec, stolek, lampa, bedna s výbavou (jednou), cedulka
	const FVector Fl = Mid + Up * (-Ri + 11.f);
	Part(TEXT("Cube"), Fl + Ax * 30.f + Side * 90.f + Up * 22.f, FVector(2.0f, 0.75f, 0.44f), ScDark, FRotator(0, YawO, 0));
	NoCol(Part(TEXT("Cube"), Fl + Ax * 30.f + Side * 90.f + Up * 47.f, FVector(1.9f, 0.68f, 0.08f), ScFaded * 0.7f, FRotator(0, YawO, 0)));
	Part(TEXT("Cube"), Fl + Ax * 160.f - Side * 95.f + Up * 38.f, FVector(0.6f, 0.5f, 0.06f), ScSteel, FRotator(0, YawO, 0));
	Dict = Part(TEXT("Cube"), Fl + Ax * 160.f - Side * 95.f + Up * 45.f, FVector(0.12f, 0.06f, 0.04f), ScDark, FRotator(0, YawO + 20.f, 0));   // Tomášův diktafon (po kapitole DEN 1)
	DictLed = NoCol(Part(TEXT("Cube"), Fl + Ax * 160.f - Side * 95.f + Up * 48.f + Ax * 4.f, FVector(0.015f, 0.015f, 0.01f), FLinearColor(1.f, 0.05f, 0.02f), FRotator::ZeroRotator, 8.f));
	PodCrate = Part(TEXT("Cube"), Fl + Ax * (-60.f) - Side * 90.f + Up * 25.f, FVector(0.6f, 0.45f, 0.5f), ScOrange, FRotator(0, YawO + 8.f, 0));
	NoCol(Part(TEXT("Cube"), Mid + Up * (Ri - 14.f), FVector(1.2f, 0.12f, 0.03f), FLinearColor(1.f, 0.8f, 0.55f), FRotator(0, YawO, 0), 3.f));
	UPointLightComponent* L = NewObject<UPointLightComponent>(this);
	L->SetupAttachment(RootComponent); L->SetRelativeLocation(Mid + Up * 90.f);
	L->SetIntensityUnits(ELightUnits::Candelas); L->SetIntensity(9.f); L->SetAttenuationRadius(600.f); L->SetLightColor(FLinearColor(1.f, 0.7f, 0.45f)); L->SetCastShadows(true);
	L->RegisterComponent();
	auto WallTx = [&](const FVector& Loc, const FVector& Facing, float Cm, const FColor& Col, const TCHAR* Str) -> UTextRenderComponent*
	{   // vyškrábané do stěny (svět, ne HUD): čte se zevnitř kapsle, leží na panelu
		UTextRenderComponent* Tx = NewObject<UTextRenderComponent>(this); Tx->SetupAttachment(RootComponent);
		Tx->SetRelativeLocationAndRotation(Loc, Facing.Rotation()); Tx->SetText(FText::FromString(Str)); Tx->SetTextRenderColor(Col);
		Tx->SetHorizontalAlignment(EHTA_Center); Tx->SetVerticalAlignment(EVRTA_TextCenter); Tx->SetWorldSize(Cm);
		Tx->SetCollisionEnabled(ECollisionEnabled::NoCollision); Tx->SetCastShadow(false); Tx->RegisterComponent(); return Tx;
	};
	PodTallyTx = WallTx(Fl + Ax * 160.f - Side * 134.2f + Up * 110.f, Side, 9.f, FColor(150, 145, 130), TEXT("|")); // čárky za přežité dny (Tick)
	{ // Tomášovy čmáranice na zdi naproti kavalci: každou noc jedna přibude (Tick)
		static const TCHAR* Notes[8] = { TEXT("nevěř zvonu"), TEXT("Lenka zpívá jen v noci"), TEXT("dveře na noc ZAVŘÍT. obě."), TEXT("správa = já?"), TEXT("prach si pamatuje kroky"),
			TEXT("212 dní. 213?"), TEXT("v zrcadle někdo stojí. nedívej se dlouho"), TEXT("až to budeš číst, už tu budeš sám") };
		for (int32 K = 0; K < 8; ++K) { PodNoteTx.Add(WallTx(Fl - Side * 134.2f + Ax * (-170.f + (K % 4) * 95.f) + Up * (165.f - (K / 4) * 45.f + (K % 2) * 8.f), Side, 5.5f, FColor(140, 132, 115), TEXT(""))); PodNoteText.Add(Notes[K]); }
	}
	{ // zrcátko nad kavalcem: obraz z kamery (render target), jednou v noci za tebou někdo stojí (vidět jen v zrcadle)
		const FVector MirP = Fl + Ax * 30.f + Side * 132.f + Up * 135.f;
		UTextureRenderTarget2D* RT = NewObject<UTextureRenderTarget2D>(this); RT->InitAutoFormat(112, 140); RT->UpdateResourceImmediate(true);
		MirrorCap = NewObject<USceneCaptureComponent2D>(this);
		MirrorCap->SetupAttachment(RootComponent); MirrorCap->SetRelativeLocationAndRotation(MirP - Side * 6.f, (-Side).Rotation());
		MirrorCap->FOVAngle = 70.f; MirrorCap->TextureTarget = RT; MirrorCap->bCaptureEveryFrame = false; MirrorCap->bCaptureOnMovement = false;
		MirrorCap->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR; MirrorCap->RegisterComponent();
		const float YawM = FMath::RadiansToDegrees(FMath::Atan2(-Side.Y, -Side.X));
		UStaticMeshComponent* Mp = NoCol(Part(TEXT("Plane"), MirP - Side * 0.5f, FVector(-0.46f, 0.6f, 1.f), FLinearColor::White, FRotator(0.f, YawM - 90.f, 90.f), 0.f)); // X záporně = zrcadlově
		Mp->SetCastShadow(false);
		if (UMaterialInterface* PM = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Poster.M_Poster"))) { UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(PM, Mp); M->SetTextureParameterValue(TEXT("Tex"), RT); Mp->SetMaterial(0, M); }
		const FVector GhostAt = Fl + Ax * (-90.f) - Side * 40.f;
		Ghost = NoCol(Part(TEXT("Cylinder"), GhostAt + Up * 85.f, FVector(0.42f, 0.32f, 1.7f), FLinearColor(0.01f, 0.01f, 0.012f)));
		UStaticMeshComponent* Head = NoCol(Part(TEXT("Sphere"), GhostAt + Up * 182.f, FVector(0.32f, 0.3f, 0.36f), FLinearColor(0.01f, 0.01f, 0.012f)));
		Head->AttachToComponent(Ghost, FAttachmentTransformRules::KeepWorldTransform);
		for (UStaticMeshComponent* G2 : { Ghost, Head }) { G2->bVisibleInSceneCaptureOnly = true; G2->SetCastShadow(false); G2->SetVisibility(false); }
	}
	{ // Lenčin zpěv z reproduktoru v kapsli (v noci, když nejsi uvnitř)
		USceneComponent* Spk = NewObject<USceneComponent>(this); Spk->SetupAttachment(RootComponent); Spk->SetRelativeLocation(Mid + Up * 60.f); Spk->RegisterComponent();
		Song = LunarAudio::MakeLoop(Spk, TEXT("VO_LenkaSong_Loop"), 0.55f, 1900.f);
		NoCol(Part(TEXT("Cube"), Mid + Up * 60.f - Side * 128.f + Ax * 120.f, FVector(0.2f, 0.06f, 0.3f), ScDark, FRotator(0, YawO, 0)));   // vytržený reproduktor
	}
	WallTx(Fl + Ax * 30.f + Side * 134.2f + Up * 108.f, -Side, 5.f, FColor(150, 140, 120), TEXT("T. K. - 212 dní. Kdo si přečte tohle, ať nevěří rádiu."));
}

static int32 PodToday(const UWorld* W) { const ADayNightDirector* DN = W && TActorIterator<ADayNightDirector>(const_cast<UWorld*>(W)) ? *TActorIterator<ADayNightDirector>(const_cast<UWorld*>(W)) : nullptr; return DN ? DN->GetDay() : 0; }

bool ALunarStation::PodReady() const // bedna je plná poprvé a pak vždy po 5 dnech (pod_day = den posledního vybrání)
{
	const ULunarEconomySubsystem* Eco = GetWorld() ? GetWorld()->GetSubsystem<ULunarEconomySubsystem>() : nullptr;
	return Eco && (Eco->GetLevel(TEXT("pod_loot")) == 0 || PodToday(GetWorld()) >= Eco->GetLevel(TEXT("pod_day")) + 5);
}

bool ALunarStation::DrawLost(ALunarHUD* H) const
{
	UCanvas* C = H ? H->GetCv() : nullptr;
	const ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	if (!bLostOpen || !C || !Eco || !GEngine) { return false; }
	UFont* F = ALunarHUD::TermFont();
	const float S = C->SizeY / 720.f, W = 860.f * S, Hh = 560.f * S, X = (C->SizeX - W) * 0.5f, Y = (C->SizeY - Hh) * 0.5f;
	const int32 M = Eco->GetLevel(LostLvl);
	int32 Got = 0; for (int32 I = 0; I < 8; ++I) { Got += (M >> I) & 1; }
	H->DrawRect(FLinearColor(0, 0, 0, 0.75f), 0, 0, C->SizeX, C->SizeY);
	H->DrawRect(FLinearColor(0.3f, 0.21f, 0.11f), X - 8 * S, Y - 8 * S, W + 16 * S, Hh + 16 * S);                    // krabice
	H->DrawRect(FLinearColor(0.12f, 0.1f, 0.08f), X, Y, W, Hh);
	H->DrawText(FString::Printf(TEXT("ZTRÁTY A NÁLEZY    %d / 8"), Got), FLinearColor(0.95f, 0.85f, 0.6f), X + 24 * S, Y + 16 * S, F, 0.9f * S);
	H->DrawText(TEXT("[E] zavřít"), FLinearColor(0.6f, 0.55f, 0.45f), X + W - 130 * S, Y + 22 * S, F, 0.6f * S);
	for (int32 I = 0; I < 8; ++I)
	{
		const bool bHave = (M >> I) & 1;
		const float Ry = Y + 70 * S + I * 56 * S;
		H->DrawRect(FLinearColor(0.2f, 0.17f, 0.13f), X + 20 * S, Ry - 2 * S, 50 * S, 50 * S);                                   // políčko
		UTexture2D* Ic = bHave ? H->UiTex(*FString::Printf(TEXT("lost_%d"), I + 1)) : nullptr;
		if (Ic) { H->DrawTexture(Ic, X + 20 * S, Ry - 2 * S, 50 * S, 50 * S, 0.f, 0.f, 1.f, 1.f); }
		else { H->DrawText(TEXT("?"), FLinearColor(0.45f, 0.4f, 0.33f), X + 37 * S, Ry + 8 * S, F, 0.9f * S); }
		if (bHave)
		{
			H->DrawText(FString::Printf(TEXT("%s   (%s)"), LostItems[I].Name, LostItems[I].Who), FLinearColor(0.95f, 0.92f, 0.85f), X + 74 * S, Ry, F, 0.72f * S);
			H->DrawText(LostItems[I].Tag, FLinearColor(0.7f, 0.65f, 0.55f), X + 74 * S, Ry + 24 * S, F, 0.58f * S);
		}
		else { H->DrawText(TEXT("???   ještě leží někde v prachu"), FLinearColor(0.4f, 0.37f, 0.32f), X + 74 * S, Ry + 10 * S, F, 0.65f * S); }
	}
	if (Got == 8) { H->DrawText(TEXT("Teprve teď si všimneš: na polaroidu nejsou čtyři lidé, ale pět. Ten pátý vzadu jsi ty."), FLinearColor(0.95f, 0.3f, 0.25f), X + 24 * S, Y + Hh - 40 * S, F, 0.66f * S); }
	return true;
}

void ALunarStation::AirAuto(ULunarEconomySubsystem* Eco)
{
	auto Msg = [&](const TCHAR* T) { if (Eco) { Eco->ShowMessage(FText::FromString(T), 3.f); } };
	if (AirCycle != 0) { Msg(TEXT("Komora se právě přetlakovává...")); return; }
	const bool bOut = AirP >= 0.5f;                                                  // natlakováno = jdeš ven
	bDoorShut = true; bOuterShut = true; AirCycle = bOut ? -1 : 1;
	if (AirBtn) { LunarAudio::PlayAt(this, TEXT("SFX_Clunk"), AirBtn->GetComponentLocation(), 0.9f, 1500.f); }
	LunarAudio::PlayAt(this, TEXT("SFX_Static_Burst"), OuterDoor->GetComponentLocation(), 0.8f, 1800.f);
	Msg(bOut ? TEXT("ODTLAKOVÁNÍ: obojí dveře zavřeny, za 4 s se otevřou vnější.") : TEXT("NATLAKOVÁNÍ: obojí dveře zavřeny, za 4 s se otevřou vnitřní."));
}

void ALunarStation::AirE(bool bOuter, ULunarEconomySubsystem* Eco)
{
	bool& bShut = bOuter ? bOuterShut : bDoorShut;
	UStaticMeshComponent* Dr = bOuter ? OuterDoor : Door;
	auto Msg = [&](const TCHAR* T) { if (Eco) { Eco->ShowMessage(FText::FromString(T), 3.f); } };
	if (AirCycle != 0) { Msg(TEXT("Komora se právě přetlakovává...")); return; }
	if (!bShut) { bShut = true; LunarAudio::PlayAt(this, TEXT("SFX_Door_Open"), Dr->GetComponentLocation(), 0.9f, 2500.f); return; }   // zavřít jde vždy
	if (bOuter && !bDoorShut) { Msg(TEXT("Nejdřív zavři vnitřní dveře. Jinak se vyfoukne vzduch z celé základny.")); return; }
	if (!bOuter && !bOuterShut) { Msg(TEXT("Nejdřív zavři vnější dveře komory.")); return; }
	if ((bOuter && AirP <= 0.01f) || (!bOuter && AirP >= 0.99f)) { bShut = false; LunarAudio::PlayAt(this, TEXT("SFX_Door_Open"), Dr->GetComponentLocation(), 0.9f, 2500.f); return; }
	AirCycle = bOuter ? -1 : 1;                                                     // syčení: 4 s, pak se dveře samy otevřou
	LunarAudio::PlayAt(this, TEXT("SFX_Static_Burst"), Dr->GetComponentLocation(), 0.8f, 1800.f);
	Msg(bOuter ? TEXT("Odtlakování komory...") : TEXT("Natlakování komory..."));
}

void ALunarStation::SetPrologue(bool bOn)
{
	bPrologue = bOn;
	for (USceneComponent* C : OldParts) { if (C) { C->SetVisibility(!bOn, true); if (UPrimitiveComponent* Pc = Cast<UPrimitiveComponent>(C)) { if (bOn) { Pc->SetCollisionEnabled(ECollisionEnabled::NoCollision); } } } }
	for (UStaticMeshComponent* M : LostMeshes) { if (M) { M->SetVisibility(false); } }
	if (LostBox) { LostBox->SetVisibility(!bOn); }
	if (FlickLight) { FlickLight->SetIntensity(70.f); } if (FlickBulb) { FlickBulb->SetVisibility(true); }
}

FVector ALunarStation::PodStand() const { return Ghost ? Ghost->GetComponentLocation() - FVector(0, 0, 85) : GetActorLocation(); }

bool ALunarStation::PodPrompt(const FVector& Eye, FVector& At, FString& Label) const
{
	const ULunarEconomySubsystem* Eco = GetWorld() ? GetWorld()->GetSubsystem<ULunarEconomySubsystem>() : nullptr;
	if (!PodCrate || !Eco || !PodReady() || FVector::Dist(Eye, PodCrate->GetComponentLocation()) > 230.f) { return false; }
	At = PodCrate->GetComponentLocation() + FVector(0, 0, 50); Label = TEXT("Prohledat bednu");
	return true;
}

void ALunarStation::BuildLocker()
{
	using namespace LunarBase;
	const double Lx = HexX + HexAp - 45.0;                                         // u zadní zdi místnosti s VYLEPŠENÍM, kouká dovnitř (-X)
	UStaticMeshComponent* Lk = Mesh(TEXT("SM_LockerOpen"), FVector(Lx, SecretLockerY, 0), 180.f);
	UStaticMesh* DoorM = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Art/Meshes/SM_LockerDoor.SM_LockerDoor"));
	if (!Lk->GetStaticMesh() || !DoorM) { Lk->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Art/Meshes/SM_Locker.SM_Locker"))); return; } // modely ještě nejsou naimportované
	const float Sg = DoorM->GetBounds().Origin.Y < 0.0 ? -1.f : 1.f;               // na kterou stranu od pantu jde deska (FBX zrcadlí osu Y)
	LockHinge = NewObject<USceneComponent>(this);
	LockHinge->SetupAttachment(Lk); LockHinge->SetRelativeLocation(FVector(35.f, -Sg * 37.f, 0.f)); LockHinge->RegisterComponent();
	LockDoor = NewObject<UStaticMeshComponent>(this);
	LockDoor->SetStaticMesh(DoorM); LockDoor->SetupAttachment(LockHinge);
	LockDoor->SetCollisionProfileName(TEXT("BlockAll")); LockDoor->SetCastShadow(false); LockDoor->RegisterComponent();
	LockYaw = -Sg * 100.f;                                                          // otevře se ven do místnosti
	// duhové tlačítko na poličce (výška 97 cm): tmavý podstavec, šest soustředných prstenců (barvy obíhají v Tick), nahoře nápis
	const FVector B(Lx - 3.0, SecretLockerY, 97.0);
	BtnRoot = NewObject<USceneComponent>(this);
	BtnRoot->SetupAttachment(RootComponent); BtnRoot->SetRelativeLocation(B); BtnRoot->RegisterComponent();
	BtnBase = Part(TEXT("Cylinder"), B + FVector(0, 0, 2), FVector(0.17f, 0.17f, 0.04f), ScDark);
	for (int32 K = 0; K < 6; ++K)
	{
		const float R = 6.6f - 1.05f * K, Hh = 1.4f + 0.25f * K;                   // cm
		UStaticMeshComponent* Rg = Part(TEXT("Cylinder"), B + FVector(0, 0, 4.f + Hh * 0.5f), FVector(R / 50.f, R / 50.f, Hh / 100.f), FLinearColor::Red, FRotator::ZeroRotator, 1.6f);
		Rg->AttachToComponent(BtnRoot, FAttachmentTransformRules::KeepWorldTransform);
		Rings.Add(Rg);
	}
	UTextRenderComponent* Tx = NewObject<UTextRenderComponent>(this);
	Tx->SetupAttachment(BtnRoot);
	Tx->SetRelativeLocationAndRotation(FVector(0, 0, 6.9f), FRotationMatrix::MakeFromXZ(FVector::UpVector, FVector::ForwardVector).Rotator()); // naležato, čte se od dvířek
	Tx->SetText(FText::FromString(TEXT("lolxd"))); Tx->SetTextRenderColor(FColor(18, 10, 28));
	Tx->SetHorizontalAlignment(EHTA_Center); Tx->SetVerticalAlignment(EVRTA_TextCenter); Tx->SetWorldSize(2.6f);
	Tx->SetCollisionEnabled(ECollisionEnabled::NoCollision); Tx->RegisterComponent();
}

void ALunarStation::BuildShelf()
{
	using namespace LunarBase;
	// vitrína ve zdi: 4 x 3 boxíky v betonovém bloku na šikmé zdi levého šestiúhelníku (vlevo, když stojíš u NÁSTROJŮ čelem k nim),
	// každý boxík svítí jinou barvou, na dně se objeví sebraná houba z meteoritu
	const FVector2D A(-HexX - HexAp, HexR * 0.5), Bv(-HexX, HexR), D = (Bv - A).GetSafeNormal(), N(D.Y, -D.X); // N = dovnitř místnosti
	const FRotator Rot(0.f, FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X)), 0.f);
	const FVector2D C0 = A + D * 600.0;                                                  // střed zdi (blok zakryje okno)
	const FLinearColor Concrete(0.2f, 0.2f, 0.21f);
	constexpr float Op = 64.f, Bar = 31.f, Step = Op + Bar, Z0 = 40.f, V0 = 14.f, V1 = 54.f; // otvor, příčka, krok, spodek bloku, hloubka bloku od osy zdi
	const float W = 4 * Op + 5 * Bar, Hh = 3 * Op + 4 * Bar;
	auto Box = [&](float U, float V, float Z, float SU, float SV, float SZ, const FLinearColor& Col, float Glow)
	{
		return Part(TEXT("Cube"), FVector(C0 + D * U + N * V, Z), FVector(SU / 100.f, SV / 100.f, SZ / 100.f), Col, Rot, Glow);
	};
	for (int32 K = 0; K <= 4; ++K) { Box(-W * 0.5f + Bar * 0.5f + Step * K, (V0 + V1) * 0.5f, Z0 + Hh * 0.5f, Bar, V1 - V0, Hh, Concrete, 0.f); } // svislé příčky
	for (int32 K = 0; K <= 3; ++K) { Box(0.f, (V0 + V1) * 0.5f, Z0 + Bar * 0.5f + Step * K, W, V1 - V0, Bar, Concrete, 0.f); }       // vodorovné příčky
	static const FLinearColor Cols[12] = {
		{ 1.f, 0.45f, 0.75f }, { 0.35f, 1.f, 0.75f }, { 0.75f, 0.85f, 1.f }, { 1.f, 0.3f, 0.45f },
		{ 0.25f, 0.9f, 1.f }, { 0.2f, 0.45f, 1.f }, { 0.12f, 0.12f, 0.2f }, { 0.75f, 0.55f, 1.f },
		{ 1.f, 0.55f, 0.35f }, { 1.f, 0.72f, 0.15f }, { 1.f, 0.92f, 0.75f }, { 0.35f, 0.85f, 0.25f } };
	UStaticMesh* SM = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Art/Meshes/SM_MeteorSecret.SM_MeteorSecret"));
	const float Sc = SM ? 30.f / FMath::Max(1.f, static_cast<float>(SM->GetBounds().BoxExtent.Z) * 2.f) : 0.2f; // houba vysoká 30 cm
	for (int32 K = 0; K < 12; ++K) // pořadí: zleva doprava, shora dolů
	{
		const int32 Cl = K % 4, Rw = 2 - K / 4;
		const float U = -W * 0.5f + Bar + Op * 0.5f + Step * Cl, Zb = Z0 + Bar + Step * Rw; // střed otvoru, dno otvoru
		const FLinearColor& Col = Cols[K];
		Box(U, V0 + 2.f, Zb + Op * 0.5f, Op, 4.f, Op, Col, 1.1f);                                      // svítící zadní stěna
		Box(U, (V0 + V1) * 0.5f, Zb + 1.f, Op, V1 - V0, 2.f, Col * 0.5f + FLinearColor(0.1f, 0.1f, 0.1f), 0.25f); // světlé dno
		Box(U, V1 - 3.f, Zb + Op - 2.f, Op - 6.f, 3.f, 2.f, FLinearColor::White, 3.f);                 // světelný pásek nahoře vpředu
		Box(U, V1 + 4.f, Zb - 3.f, Op + 14.f, 9.f, 5.f, FLinearColor(0.13f, 0.13f, 0.14f), 0.f);       // vystouplý parapet
		UPointLightComponent* L = NewObject<UPointLightComponent>(this);
		L->SetupAttachment(RootComponent); L->SetRelativeLocation(FVector(C0 + D * U + N * (V1 - 12.f), Zb + Op - 12.f));
		L->SetIntensityUnits(ELightUnits::Candelas); L->SetIntensity(1.6f); L->SetAttenuationRadius(110.f); L->SetLightColor(Col); L->SetCastShadows(false);
		L->RegisterComponent();
		if (!SM) { continue; }
		UStaticMeshComponent* M = NewObject<UStaticMeshComponent>(this);
		M->SetStaticMesh(SM); M->SetupAttachment(RootComponent);
		M->SetRelativeLocationAndRotation(FVector(C0 + D * U + N * ((V0 + V1) * 0.5f), Zb + 2.0 - SM->GetBounds().Origin.Z * Sc + SM->GetBounds().BoxExtent.Z * Sc), FRotator(0.f, Rot.Yaw - 90.f + 25.f * ((K % 3) - 1), 0.f));
		M->SetRelativeScale3D(FVector(Sc)); M->SetCollisionEnabled(ECollisionEnabled::NoCollision); M->SetCastShadow(false);
		M->SetVisibility(false); M->RegisterComponent();
		Shrooms.Add(M);
	}
	Text(FVector(C0 + N * (V1 + 4.0), Z0 + Hh + 30.f), 14.f, ScOrange, TEXT("VZORKY Z METEORITŮ"));
	ShelfRel = FVector(C0 + N * (V1 + 40.0), Z0 + Hh * 0.5f);
}

FVector ALunarStation::LockerButton() const { return BtnRoot ? BtnRoot->GetComponentLocation() : FVector::ZeroVector; }

int32 ALunarStation::LockerAim(const FVector& Eye, const FVector& Dir) const
{
	if (!LockDoor || !BtnRoot) { return 0; }
	// tlačítko: paprsek pohledu prochází do 30 cm od něj (rozhoduje pohled, ne kolize: obal skříňky tlačítko zakrývá)
	const FVector B = BtnRoot->GetComponentLocation() + GetActorUpVector() * 5.0;
	const double Tb = FVector::DotProduct(B - Eye, Dir);
	if (LockOpen > 0.8f && Tb > 0.0 && Tb < 300.0 && FVector::Dist(Eye + Dir * Tb, B) < 30.0) { return 2; }
	return FVector::Dist(Eye, LockDoor->Bounds.Origin) < 260.f ? 1 : 0;
}

bool ALunarStation::BaseDoorOpen(const UWorld* W)
{
	for (const ALunarStation* St : TActorRange<ALunarStation>(const_cast<UWorld*>(W))) { if (St->Kind == 3) { return (!St->bDoorShut && !St->bOuterShut) || !St->bBackShut; } }
	return true;
}

FVector ALunarStation::BaseDoorFor(const UWorld* W, const FVector& From, FVector& OutSide)
{
	for (const ALunarStation* St : TActorRange<ALunarStation>(const_cast<UWorld*>(W)))
	{
		if (St->Kind != 3) { continue; }
		const FTransform& T = St->GetActorTransform();
		const FVector Front = T.TransformPosition(FVector(0, LunarBase::HallY, 0)), Back = T.TransformPosition(FVector(BackDoorX, -LunarBase::HallY, 0));
		const bool bF = !St->bDoorShut && !St->bOuterShut, bB = !St->bBackShut;   // přední: projde jen přes obě dveře komory
		const bool bUseBack = bF != bB ? bB : FVector::Dist(From, Back) < FVector::Dist(From, Front); // otevřený vchod, jinak bližší
		OutSide = (bUseBack ? Back : Front) + T.TransformVector(FVector(0, bUseBack ? -260.0 : 580.0, 0));   // před komorou
		return bUseBack ? Back : Front;
	}
	OutSide = FVector::ZeroVector; return FVector::ZeroVector;
}

bool ALunarStation::NearOpenDoor(const UWorld* W, const FVector& P, double R)
{
	for (const ALunarStation* St : TActorRange<ALunarStation>(const_cast<UWorld*>(W)))
	{
		if (St->Kind != 3) { continue; }
		const FTransform& T = St->GetActorTransform();
		return (!St->bDoorShut && !St->bOuterShut && (FVector::Dist(P, T.TransformPosition(FVector(0, LunarBase::HallY, 0))) < R || FVector::Dist(P, T.TransformPosition(FVector(0, LunarBase::HallY + 320, 0))) < R || (FMath::Abs(T.InverseTransformPosition(P).X) < 120.0 && FMath::Abs(T.InverseTransformPosition(P).Y - LunarBase::HallY - 160.0) < 200.0))) || (!St->bBackShut && FVector::Dist(P, T.TransformPosition(FVector(BackDoorX, -LunarBase::HallY, 0))) < R);
	}
	return false;
}

FVector ALunarStation::BaseDoorPos(const UWorld* W)
{
	for (const ALunarStation* St : TActorRange<ALunarStation>(const_cast<UWorld*>(W))) { if (St->Kind == 3) { return St->GetActorTransform().TransformPosition(St->bDoorShut && !St->bBackShut ? FVector(BackDoorX, -LunarBase::HallY, 0) : FVector(0, LunarBase::HallY, 0)); } }
	return FVector::ZeroVector;
}

bool ALunarStation::Prompt(const FVector& Eye, const FVector& Dir, FVector& At, FString& Label) const
{
	if (Kind == 4 && Mug && FVector::Dist(Eye, Mug->GetComponentLocation()) < 260.f && FVector::DotProduct(Dir, (Mug->GetComponentLocation() - Eye).GetSafeNormal()) > 0.97f) { At = Mug->GetComponentLocation() + FVector(0, 0, 30); Label = TEXT("Prohlédnout hrnek"); return true; }
	if (Kind == 4) { if (Bench && FVector::Dist(Eye, Bench->GetComponentLocation()) < 230.f) { At = Bench->GetComponentLocation() + FVector(0, 0, 90); Label = TEXT("Nabít baterku"); return true; } return false; }
	if (OuterDoor && FVector::Dist(Eye, OuterDoor->GetComponentLocation()) < 240.f && FVector::Dist(Eye, OuterDoor->GetComponentLocation()) < FVector::Dist(Eye, Door->GetComponentLocation()))
	{
		At = OuterDoor->GetComponentLocation() + FVector(0, 0, 90); Label = bOuterShut ? (AirP > 0.01f ? TEXT("Odtlakovat a otevřít") : TEXT("Otevřít vnější dveře")) : TEXT("Zavřít vnější dveře"); return true;
	}
	if (Door && FVector::Dist(Eye, Door->GetComponentLocation()) < 260.f) { At = GetActorTransform().TransformPosition(FVector(0, LunarBase::HallY - 60, 200)); Label = bDoorShut ? (AirP < 0.99f ? TEXT("Natlakovat a otevřít") : TEXT("Otevřít dveře")) : TEXT("Zavřít dveře"); return true; }
	if (LostBox && !bPrologue && !bLostOpen && FVector::Dist(Eye, LostBox->GetComponentLocation()) < 230.f) { At = LostBox->GetComponentLocation() + FVector(0, 0, 70); Label = TEXT("Ztráty a nálezy"); return true; }
	if (BackDoor && FVector::Dist(Eye, BackDoor->GetComponentLocation()) < 260.f) { At = GetActorTransform().TransformPosition(FVector(BackDoorX, -LunarBase::HallY + 60, 200)); Label = bBackShut ? TEXT("Otevřít zadní dveře") : TEXT("Zavřít zadní dveře"); return true; }
	if (Dict && Dict->IsVisible() && FVector::Dist(Eye, Dict->GetComponentLocation()) < 200.f) { At = Dict->GetComponentLocation() + FVector(0, 0, 40); Label = TEXT("Přehrát diktafon"); return true; }
	if (PodPrompt(Eye, At, Label)) { return true; }
	const int32 A = LockerAim(Eye, Dir);
	if (A == 2) { At = BtnRoot->GetComponentLocation() + GetActorUpVector() * 16.0; Label = TEXT("Zmáčknout"); return true; }
	if (A == 1) { At = LockDoor->Bounds.Origin + GetActorUpVector() * 30.0; Label = bLockOpen ? TEXT("Zavřít") : TEXT("Otevřít"); return true; }
	return false;
}

// GARÁŽ (2x větší než model SM_Garage, stejné tvary z kvádrů): vrata k +X se otevřou před vozidlem, terminál vpravo před vraty,
// uvnitř plakáty (Tools/make_boards.py). Vozidlo, které zajede dovnitř, se vyprázdní a prach se prodá (AMyProjectCharacter).
void ALunarStation::BuildGarage()
{
	auto B = [&](FVector C, FVector S, const FLinearColor& Col, float Glow = 0.f) { return Part(TEXT("Cube"), C, S, Col, FRotator::ZeroRotator, Glow); };
	const FLinearColor Grey(0.32f, 0.33f, 0.36f);
	B(FVector(0, 0, 8), FVector(9.2f, 10.4f, 0.16f), Grey);                                   // podlaha
	B(FVector(-420, 0, 280), FVector(0.4f, 10.f, 5.6f), ScWhite);                             // zadní stěna
	B(FVector(-442, 0, 460), FVector(0.04f, 10.f, 0.36f), ScOrange, 0.3f);
	for (const float Y : { -480.f, 480.f })
	{
		B(FVector(0, Y, 280), FVector(8.8f, 0.4f, 5.6f), ScWhite);                            // boční stěny s pruhem a oknem
		B(FVector(0, Y * 1.046f, 460), FVector(8.8f, 0.04f, 0.36f), ScOrange, 0.3f);
		B(FVector(80, Y * 1.046f, 320), FVector(2.8f, 0.04f, 1.1f), ScGlass, 0.5f);
	}
	for (const float Y : { -400.f, 400.f })
	{
		B(FVector(420, Y, 280), FVector(0.4f, 2.f, 5.6f), ScWhite);                            // sloupy vedle vrat
		B(FVector(442, Y, 460), FVector(0.04f, 2.f, 0.36f), ScOrange, 0.3f);
		B(FVector(442, Y * 0.76f, 240), FVector(0.16f, 0.12f, 4.8f), ScOrange, 0.3f);         // rám vrat
	}
	B(FVector(420, 0, 520), FVector(0.4f, 6.f, 0.8f), ScWhite);                                 // nadpraží
	B(FVector(444, 0, 524), FVector(0.06f, 4.8f, 0.52f), ScOrange, 0.3f);                       // cedule
	Door = B(FVector(424, 0, 240), FVector(0.16f, 5.92f, 4.8f), Grey);                         // rolovací vrata (Tick)
	B(FVector(0, 0, 570), FVector(9.2f, 10.4f, 0.2f), ScWhite);                                 // střecha, lem, klimatizace, maják
	B(FVector(0, 0, 586), FVector(9.4f, 10.6f, 0.12f), ScOrange);
	B(FVector(-200, 240, 630), FVector(2.f, 1.6f, 0.8f), Grey);
	Part(TEXT("Cylinder"), FVector(400, 0, 610), FVector(0.18f, 0.18f, 0.24f), ScOrange, FRotator::ZeroRotator, 3.f);
	B(FVector(500, 410, 120), FVector(0.6f, 1.f, 2.4f), ScWhite);                              // terminál vpravo od vrat
	B(FVector(532, 410, 210), FVector(0.04f, 0.8f, 0.6f), ScBlue, 2.f);
	B(FVector(532, 410, 150), FVector(0.04f, 0.72f, 0.12f), ScOrange);
	// plakáty na zadní stěně uvnitř (rovina z enginu natočená k +X, U doprava, V dolů)
	const TCHAR* Posters[3] = { TEXT("T_Poster_Game"), TEXT("T_Poster_HM"), TEXT("T_Poster_Spider") };
	UMaterialInterface* PM = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Poster.M_Poster"));
	for (int32 K = 0; K < 3; ++K)
	{
		B(FVector(-398, -280.f + 280.f * K, 290), FVector(0.03f, 1.34f, 1.94f), ScDark);         // rámeček
		UStaticMeshComponent* P = Part(TEXT("Plane"), FVector(-396, -280.f + 280.f * K, 290), FVector(1.28f, 1.88f, 1.f), FLinearColor::White, FRotator(0.f, -90.f, 90.f), 0.f);
		P->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		UTexture* T = LoadObject<UTexture>(nullptr, *FString::Printf(TEXT("/Game/Art/Textures/%s.%s"), Posters[K], Posters[K]));
		if (PM && T) { UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(PM, P); M->SetTextureParameterValue(TEXT("Tex"), T); P->SetMaterial(0, M); }
	}
	for (const FVector& At : { FVector(660, 0, 600), FVector(0, 0, 500) })                       // světlo nad vraty a uvnitř
	{
		UPointLightComponent* L = NewObject<UPointLightComponent>(this);
		L->SetupAttachment(RootComponent); L->SetRelativeLocation(At);
		L->SetIntensityUnits(ELightUnits::Candelas); L->SetIntensity(15.f); L->SetAttenuationRadius(1500.f); L->SetCastShadows(false);
		L->RegisterComponent();
	}
	// technopunk a opotřebení (jako základna): stroje na střeše, skříně a žebřík na zdech, neon, výstražné pruhy, reflektory, šmouhy
	auto NoCol = [](UStaticMeshComponent* C) { C->SetCollisionEnabled(ECollisionEnabled::NoCollision); return C; };
	NoCol(Mesh(TEXT("SM_GrTank"), FVector(-230, -260, 592), 30.f));
	NoCol(Mesh(TEXT("SM_GrFan"), FVector(-150, 250, 592), 180.f));
	NoCol(Mesh(TEXT("SM_GrFan"), FVector(120, 250, 592), 180.f));
	NoCol(Mesh(TEXT("SM_GrMast"), FVector(-330, 380, 592), 0.f));
	NoCol(Mesh(TEXT("SM_PipeRun"), FVector(60, -300, 600), 90.f));
	NoCol(Mesh(TEXT("SM_PipeRun"), FVector(-140, -300, 600), 90.f));
	for (const float Sd : { -1.f, 1.f })
	{
		NoCol(Mesh(TEXT("SM_GrBox"), FVector(-200, Sd * 500.f, 60), Sd * 90.f));
		NoCol(Mesh(TEXT("SM_GrBox"), FVector(250, Sd * 500.f, 60), Sd * 90.f));
		NoCol(Mesh(TEXT("SM_PipeRun"), FVector(-100, Sd * 500.f, 380), Sd * 90.f));
		NoCol(Mesh(TEXT("SM_PipeRun"), FVector(100, Sd * 500.f, 380), Sd * 90.f));
		NoCol(Mesh(TEXT("SM_CageLamp"), FVector(470, Sd * 330.f, 560), 0.f));
		NoCol(Part(TEXT("Cylinder"), FVector(470, Sd * 330.f, 471), FVector(0.33f, 0.33f, 0.02f), FLinearColor(1.f, 0.85f, 0.6f), FRotator::ZeroRotator, 4.f));
		for (int32 K = 0; K < 5; ++K) { NoCol(Part(TEXT("Cube"), FVector(-380.f + K * 170.f, Sd * 502.f, 470.f - 60.f * (K % 3)), FVector(0.1f + 0.06f * (K % 2), 0.01f, 1.2f + 0.4f * (K % 3)), FLinearColor(0.2f, 0.19f, 0.18f))); } // šmouhy
	}
	NoCol(Mesh(TEXT("SM_GrLadder"), FVector(-440, -150, 0), 180.f));
	for (int32 K = 0; K < 14; ++K) { Part(TEXT("Cube"), FVector(470, -260.f + 40.f * K, 3), FVector(0.4f, 0.12f, 0.01f), K % 2 ? ScDark : ScOrange, FRotator(0, 45, 0), 0.12f); } // výstražné pruhy před vraty
	Part(TEXT("Cube"), FVector(447, 0, 524), FVector(0.03f, 4.6f, 0.46f), FLinearColor(0.1f, 0.4f, 0.5f), FRotator::ZeroRotator, 1.6f); // neonová cedule
	{
		UPointLightComponent* L = NewObject<UPointLightComponent>(this);
		L->SetupAttachment(RootComponent); L->SetRelativeLocation(FVector(620, 0, 500));
		L->SetIntensityUnits(ELightUnits::Candelas); L->SetIntensity(10.f); L->SetAttenuationRadius(1100.f); L->SetLightColor(FLinearColor(0.3f, 0.9f, 1.f)); L->SetCastShadows(false);
		L->RegisterComponent();
		if (UAudioComponent* Hum = LunarAudio::MakeLoop(L, TEXT("SFX_Neon_Hum"), 0.4f, 1100.f)) { Hum->Play(); }
	}
	Text(FVector(560, 0, 524), 30.f, FLinearColor(0.35f, 0.95f, 1.f), TEXT("GARÁŽ  24/7"));
	// pracovní stůl uvnitř u zadní stěny: nabíječka baterky (E), nářadí na zdi
	Bench = Part(TEXT("Cube"), FVector(-360, 330, 45), FVector(0.7f, 1.8f, 0.9f), ScSteel);
	NoCol(Part(TEXT("Cube"), FVector(-360, 330, 92), FVector(0.74f, 1.84f, 0.05f), ScOrange));
	NoCol(Part(TEXT("Cube"), FVector(-380, 400, 112), FVector(0.25f, 0.3f, 0.35f), ScDark));
	NoCol(Part(TEXT("Cube"), FVector(-366, 400, 118), FVector(0.02f, 0.2f, 0.12f), FLinearColor(0.2f, 1.f, 0.3f), FRotator::ZeroRotator, 3.f)); // nabíječka
	for (int32 K = 0; K < 6; ++K) { NoCol(Part(TEXT("Cube"), FVector(-396, 250.f + K * 30.f, 160.f + 12.f * (K % 2)), FVector(0.03f, 0.04f, 0.3f + 0.1f * (K % 3)), K % 2 ? ScSteel : ScOrange)); } // nářadí
	Text(FVector(-330, 330, 150), 10.f, FLinearColor(0.4f, 1.f, 0.5f), TEXT("[E] NABÍT BATERKU"));
	Mug = Part(TEXT("Cylinder"), FVector(-350, 250, 103), FVector(0.09f, 0.09f, 0.11f), FLinearColor(0.85f, 0.83f, 0.78f));   // Tomášův hrnek
	NoCol(Part(TEXT("Cube"), FVector(-350, 257, 104), FVector(0.02f, 0.04f, 0.06f), FLinearColor(0.85f, 0.83f, 0.78f)));
	Text(FVector(520, 0, 690), 40.f, ScOrange, TEXT("GARÁŽ"));
	Text(FVector(550, 410, 300), 18.f, ScOrange, TEXT("[E] Garáž: vozidla a vylepšení"));
}

void ALunarStation::Build(int32 InKind)
{
	Kind = InKind;
	if (Kind == 3) { BuildHouse(); return; }
	if (Kind == 4) { BuildGarage(); return; }
	if (Kind == 0) // NÁSTROJE: otlučený pult s mříží, nástěnka s nářadím (Tools/make_shops_blender.py), blikající CRT, visící lampa
	{
		Mesh(TEXT("SM_Shop_Tools"), FVector::ZeroVector, 0.f);
		ShopScreen = Part(TEXT("Cube"), FVector(10, 95, 131), FVector(0.02f, 0.5f, 0.32f), FLinearColor(0.25f, 0.9f, 0.45f), FRotator::ZeroRotator, 2.5f);
		ShopScreen->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		ShopLamp = Mesh(TEXT("SM_Shop_Lamp"), FVector(60, -40, 320), 0.f); ShopLamp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		ShopLight = NewObject<UPointLightComponent>(this); ShopLight->SetupAttachment(ShopLamp); ShopLight->SetRelativeLocation(FVector(0, 0, -95));
		ShopLight->SetIntensityUnits(ELightUnits::Candelas); ShopLight->SetIntensity(14.f); ShopLight->SetAttenuationRadius(650.f); ShopLight->SetLightColor(FLinearColor(1.f, 0.78f, 0.5f)); ShopLight->SetCastShadows(false); ShopLight->RegisterComponent();
		Text(FVector(-40, 0, 330), 44.f, ScWhite, TEXT("NÁSTROJE"));   // větší (testeři nápisy přehlíželi)
		Text(FVector(52, 0, 125), 18.f, ScOrange, TEXT("[E] Koupit nástroj"));
	}
	else if (Kind == 1) // VYLEPŠENÍ: ponk se svěrákem a rozebranou helmou, robotické rameno (žije), osciloskop, výkresy
	{
		Mesh(TEXT("SM_Shop_Upgrade"), FVector::ZeroVector, 0.f);
		ShopScreen = Part(TEXT("Cube"), FVector(-18, -45, 152), FVector(0.02f, 1.1f, 0.62f), FLinearColor(0.2f, 0.6f, 1.f), FRotator::ZeroRotator, 2.f);
		ShopScreen->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		ShopArmA = Mesh(TEXT("SM_Shop_ArmA"), FVector(-10, 80, 113), 0.f); ShopArmA->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		ShopArmB = Mesh(TEXT("SM_Shop_ArmB"), FVector::ZeroVector, 0.f); ShopArmB->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		ShopArmB->AttachToComponent(ShopArmA, FAttachmentTransformRules::KeepRelativeTransform); ShopArmB->SetRelativeLocation(FVector(0, 0, 60));
		ShopLight = NewObject<UPointLightComponent>(this); ShopLight->SetupAttachment(ShopArmB); ShopLight->SetRelativeLocation(FVector(55, 0, -5));
		ShopLight->SetIntensityUnits(ELightUnits::Candelas); ShopLight->SetIntensity(0.f); ShopLight->SetAttenuationRadius(300.f); ShopLight->SetLightColor(FLinearColor(0.5f, 0.75f, 1.f)); ShopLight->SetCastShadows(false); ShopLight->RegisterComponent();
		Text(FVector(-36, 0, 320), 44.f, ScWhite, TEXT("VYLEPŠENÍ"));
		Text(FVector(56, 0, 120), 18.f, FLinearColor(0.5f, 0.8f, 1.f), TEXT("[E] Vylepšit"));
	}
	else // PŘIJÍMAČ PRACHU: skříň s lůžkem a kupkou, trychtýř, displej, tlačítko; vzadu žlab ven z budovy na vstup pásu
	{
		// model z Blenderu (Tools/make_deco_blender.py): plošina, oranžový prstenec sání, skříň, trubka ke stropu, terminál vpravo
		{
			UStaticMeshComponent* D = NewObject<UStaticMeshComponent>(this);
			D->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Art/Meshes/SM_Receiver.SM_Receiver")));
			D->SetupAttachment(RootComponent); D->SetCollisionProfileName(TEXT("BlockAll")); D->SetCastShadow(false); D->RegisterComponent();
			ShopLight = NewObject<UPointLightComponent>(this); ShopLight->SetupAttachment(RootComponent); ShopLight->SetRelativeLocation(FVector(-45, 0, 310));   // rudá výstražná lampa nahoře
			ShopLight->SetIntensityUnits(ELightUnits::Candelas); ShopLight->SetIntensity(6.f); ShopLight->SetAttenuationRadius(500.f); ShopLight->SetLightColor(FLinearColor(1.f, 0.08f, 0.03f)); ShopLight->SetCastShadows(false); ShopLight->RegisterComponent();
		}
		if (UStaticMesh* PM = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Art/Meshes/SM_DustPile.SM_DustPile"))) // kupka prachu v QD (Tools/make_dustpile_blender.py), origin dole
		{
			Pile = NewObject<UStaticMeshComponent>(this); Pile->SetStaticMesh(PM); Pile->SetupAttachment(RootComponent);
			Pile->SetRelativeLocation(FVector(62, 0, 47)); Pile->SetCastShadow(false); Pile->RegisterComponent(); bPileMesh = true;
		}
		else { Pile = Part(TEXT("Cone"), FVector(62, 0, 47), FVector(0.2f, 0.2f, 0.05f), LunarVisual::Dust); } // kupka prachu na oranžové podložce před sáním
		Pile->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		// samostatný pultík s tlačítkem PRODAT vlevo od depozitu (z pohledu hráče), s depozitem ho spojuje kabel po zemi
		Part(TEXT("Cube"), FVector(60, 240, 55), FVector(0.6f, 0.6f, 1.1f), ScWhite);
		Part(TEXT("Cube"), FVector(60, 240, 113), FVector(0.66f, 0.66f, 0.06f), ScOrange);
		Part(TEXT("Cube"), FVector(91, 240, 88), FVector(0.02f, 0.46f, 0.3f), ScDark);
		Part(TEXT("Cube"), FVector(92, 240, 88), FVector(0.01f, 0.42f, 0.26f), ScBlue, FRotator::ZeroRotator, 0.6f);
		Screen = Text(FVector(94, 240, 90), 8.f, FLinearColor(0.4f, 1.f, 0.5f), TEXT("0.0 kg"));
		Part(TEXT("Cylinder"), FVector(91, 240, 45), FVector(0.4f, 0.4f, 0.04f), ScDark, FRotator(90, 0, 0));
		Button = Part(TEXT("Cylinder"), FVector(95, 240, 45), FVector(0.32f, 0.32f, 0.08f), ScOrange, FRotator(90, 0, 0)); // tlačítko PRODAT (musí blokovat kvůli E)
		LunarVisual::Tint(Button, ScOrange, 1.2f);
		Text(FVector(97, 240, 68), 8.f, ScWhite, TEXT("PRODAT"));
		Part(TEXT("Cylinder"), FVector(20, 180, 5), FVector(0.08f, 0.08f, 1.3f), ScDark, FRotator(0, 0, 90)); // kabel k depozitu
		Part(TEXT("Cube"), FVector(20, 118, 20), FVector(0.14f, 0.1f, 0.3f), ScOrange);
		Part(TEXT("Cube"), FVector(-140, 0, 40), FVector(1.0f, 0.7f, 0.45f), ScWhite);                       // žlab skrz zadní zeď ven
		Part(TEXT("Cube"), FVector(-140, 0, 64), FVector(1.0f, 0.72f, 0.04f), ScOrange);
		Part(TEXT("Cube"), FVector(-205, 0, 45), FVector(0.3f, 1.1f, 0.9f), ScOrange);                        // vstup pásu venku
		Part(TEXT("Cube"), FVector(-221, 0, 40), FVector(0.04f, 0.8f, 0.5f), ScDark);
		Text(FVector(-250, 0, 112), 12.f, ScOrange, TEXT("VSTUP PÁSU"));
		// druhý vstup vedle hlavních dveří (přední zeď): osy stanice jsou otočené o 90°, takže lx = y domu + 180, ly = -x domu
		Part(TEXT("Cube"), FVector(1060, -570, 40), FVector(1.0f, 0.7f, 0.45f), ScWhite);
		Part(TEXT("Cube"), FVector(1060, -570, 64), FVector(1.0f, 0.72f, 0.04f), ScOrange);
		Part(TEXT("Cube"), FVector(1125, -570, 45), FVector(0.3f, 1.1f, 0.9f), ScOrange);
		Part(TEXT("Cube"), FVector(1141, -570, 40), FVector(0.04f, 0.8f, 0.5f), ScDark);
		Text(FVector(1170, -570, 112), 12.f, ScOrange, TEXT("VSTUP PÁSU"));
		// přívod z předního vstupu: skrz přední zeď, nahoru po zdi, pod stropem haly k trubce přijímače (nic na podlaze)
		Part(TEXT("Cube"), FVector(1000, -570, 40), FVector(0.4f, 0.5f, 0.45f), ScWhite);                     // průchod zdí
		Part(TEXT("Cube"), FVector(980, -570, 320), FVector(0.45f, 0.45f, 6.0f), ScWhite);                    // nahoru po přední zdi
		Part(TEXT("Cube"), FVector(955, -570, 320), FVector(0.04f, 0.47f, 6.0f), ScOrange, FRotator::ZeroRotator, 0.3f);
		Part(TEXT("Cube"), FVector(470, -570, 600), FVector(10.6f, 0.45f, 0.45f), ScWhite);                   // pod stropem k přijímači
		Part(TEXT("Cube"), FVector(470, -570, 576), FVector(10.6f, 0.47f, 0.04f), ScOrange, FRotator::ZeroRotator, 0.3f);
		Part(TEXT("Cube"), FVector(-45, -285, 600), FVector(0.45f, 5.95f, 0.45f), ScWhite);                    // nad trubku přijímače
		for (const float X : { 980.f, 700.f, 400.f, 100.f }) { Part(TEXT("Cube"), FVector(X, -570, 628), FVector(0.06f, 0.55f, 0.24f), ScSteel); } // úchyty ke stropu
		for (ALunarBelts* B : TActorRange<ALunarBelts>(GetWorld()))
		{
			B->AddSink(GetActorLocation() - GetActorForwardVector() * 230.0, this, -GetActorForwardVector());      // sem pás doveze tankery (zadní vstup)
			B->AddSink(GetActorLocation() + LunarBase::FrontSink, this, FVector(0, 1, 0));                          // a sem druhý, vedle hlavních dveří
			break;
		}
		Text(FVector(0, 0, 360), 34.f, ScOrange, TEXT("PŘIJÍMAČ PRACHU"));
		Text(FVector(0, 0, 325), 15.f, ScWhite, TEXT("[E] vysypat prach   |   [E] na tlačítko: prodat"));
	}
}

void ALunarStation::Use(ULunarEconomySubsystem* Eco, APlayerController* PC, UPrimitiveComponent* Hit, const FVector* HitAt)
{
	const bool bOuterAim = Kind == 3 && OuterDoor && HitAt && FVector::Dist(*HitAt, OuterDoor->GetComponentLocation()) < 240.0 && FVector::Dist(*HitAt, OuterDoor->GetComponentLocation()) < FVector::Dist(*HitAt, Door->GetComponentLocation());
	if (Kind == 3 && AirBtn && (Hit == AirBtn || (HitAt && FVector::Dist(*HitAt, AirBtn->GetComponentLocation()) < 70.0))) { AirAuto(Eco); return; }
	if (bOuterAim || (Kind == 3 && Door && HitAt && FVector::Dist(*HitAt, Door->GetComponentLocation()) < 260.0)) // přechodová komora: vždy jen jedny dveře otevřené
	{
		AirE(bOuterAim, Eco);
		return;
	}
	if (Kind == 3 && LostBox && !bLostOpen && (Hit == LostBox || (HitAt && FVector::Dist(*HitAt, LostBox->GetComponentLocation()) < 120.0)))
	{
		bLostOpen = true; LostOpenT = 0.f;
		if (PC) { PC->SetIgnoreMoveInput(true); }
		LunarAudio::PlayAt(this, TEXT("SFX_Clunk"), LostBox->GetComponentLocation(), 0.5f, 1200.f);
		return;
	}
	if (Kind == 3 && BackDoor && HitAt && FVector::Dist(*HitAt, BackDoor->GetComponentLocation()) < 200.0) // zadní vchod
	{
		bBackShut = !bBackShut;
		LunarAudio::PlayAt(this, TEXT("SFX_Door_Open"), BackDoor->GetComponentLocation(), 0.9f, 2500.f);
		return;
	}
	if (Kind == 3 && Dict && Dict->IsVisible() && (Hit == Dict || (HitAt && FVector::Dist(*HitAt, Dict->GetComponentLocation()) < 60.0))) // Tomášův poslední záznam
	{
		if (USoundBase* Snd = LunarAudio::Load(TEXT("VO_Tomas_Last"))) { UGameplayStatics::PlaySoundAtLocation(this, Snd, Dict->GetComponentLocation(), 1.f, 1.f, 0.f, LunarAudio::Att(900.f)); }
		LunarAudio::PlayAt(this, TEXT("SFX_Cine_Tape"), Dict->GetComponentLocation(), 0.5f, 900.f);
		if (Eco)
		{
			Eco->SetLevel(TEXT("tomas_last"), 1);
			static const TCHAR* Ln[4] = { TEXT("DIKTAFON (T. K.): Den dvě stě dvanáct. Zvon zazvonil potřetí. Petr je pryč. Mirek je pryč."), TEXT("Před chvílí jsem za dveřmi slyšel Lenku. Zpívala tu ukolébavku. Vím, že to není ona. Vím to."),
				TEXT("...Ale stejně jdu otevřít."), TEXT("Jestli tohle někdo najde... nevěř rádiu. A nikdy, nikdy neotvírej, když zpívá.") };
			const float At2[4] = { 0.f, 7.5f, 15.5f, 19.5f };
			for (int32 K = 0; K < 4; ++K)
			{
				FTimerHandle Th; TWeakObjectPtr<ULunarEconomySubsystem> WE(Eco); const FString Line = Ln[K];
				GetWorldTimerManager().SetTimer(Th, FTimerDelegate::CreateLambda([WE, Line]() { if (WE.IsValid()) { WE->ShowMessage(FText::FromString(Line), 8.f, TEXT("blip_ghost")); } }), FMath::Max(0.01f, At2[K]), false);
			}
		}
		return;
	}
	if (Kind == 3 && PodCrate && Eco && (Hit == PodCrate || (HitAt && FVector::Dist(*HitAt, PodCrate->GetComponentLocation()) < 120.0)) && PodReady()) // bedna v kapsli
	{
		const bool bFirst = Eco->GetLevel(TEXT("pod_loot")) == 0;
		Eco->SetLevel(TEXT("pod_loot"), 1); Eco->SetLevel(TEXT("pod_day"), PodToday(GetWorld()));
		LunarShop::Ammo(Eco); Eco->SetLevel(TEXT("ammo"), Eco->GetLevel(TEXT("ammo")) + 20);
		const bool bMed = bFirst || FMath::RandBool();
		if (bMed) { Eco->SetLevel(TEXT("medkit"), Eco->GetLevel(TEXT("medkit")) + 1); }
		if (bFirst) { Eco->SetLevel(TEXT("pills"), Eco->GetLevel(TEXT("pills")) + 1); }
		LunarAudio::PlayAt(this, TEXT("SFX_Clunk"), PodCrate->GetComponentLocation(), 0.6f, 1500.f);
		Eco->ShowMessage(FText::FromString(bFirst ? TEXT("V bedně: lékárnička, prášky a 20 nábojů. Na víku je vyškrábáno: NEZAVÍREJ OČI, KDYŽ ZVONÍ.")
			: bMed ? TEXT("Bedna je zase plná. Lékárnička a 20 nábojů. Kdo ji doplňuje?") : TEXT("Bedna je zase plná. 20 nábojů. Kdo ji doplňuje?")), 5.f);
		return;
	}
	if (Kind == 3) // budova: skříňka za VYLEPŠENÍM a duhové tlačítko v ní
	{
		if (!LockDoor || !BtnRoot) { return; }
		FVector Eye = HitAt ? *HitAt : FVector::ZeroVector, Dir = FVector::ForwardVector;
		if (PC) { FRotator R; PC->GetPlayerViewPoint(Eye, R); Dir = R.Vector(); }
		const int32 Aim = (Hit == BtnBase && LockOpen > 0.8f) ? 2 : LockerAim(Eye, Dir);
		if (Aim == 2) // tlačítko: odemkne (poprvé s cutscénou) a otevře výtah do sklepa
		{
			BtnPress = 1.f;
			LunarAudio::Play2D(this, TEXT("SFX_Clunk"), 0.8f, 1.9f);
			if (ALunarBasement* Bs = ALunarBasement::Get(GetWorld()))
			{
				if (!Bs->bUnlocked) { Bs->Unlock(); }
				else { Bs->OpenHallLift(); Eco->ShowMessage(FText::FromString(TEXT("lolxd. Někde v hale se otevřel výtah.")), 3.f); }
			}
		}
		else if (Aim == 1)
		{
			bLockOpen = !bLockOpen;
			LunarAudio::Play2D(this, TEXT("SFX_Clunk"), 0.5f, bLockOpen ? 1.25f : 0.9f);
		}
		return;
	}
	if (Kind == 4 && Mug && (Hit == Mug || (HitAt && FVector::Dist(*HitAt, Mug->GetComponentLocation()) < 30.0)))
	{
		if (Eco) { Eco->SetLevel(TEXT("mug_seen"), 1); Eco->ShowMessage(FText::FromString(TEXT("Na dně hrnku je vyškrábáno: 212. A pod tím menší: T. K. - poslední káva.")), 5.f); }
		LunarAudio::PlayAt(this, TEXT("SFX_Clunk"), Mug->GetComponentLocation(), 0.4f, 1200.f);
		return;
	}
	if (Kind == 4 && Bench && HitAt && FVector::Dist(*HitAt, Bench->GetComponentLocation()) < 170.0) // pracovní stůl: baterka hned plná
	{
		if (AMyProjectCharacter* Me = PC ? Cast<AMyProjectCharacter>(PC->GetPawn()) : nullptr) { Me->Battery = 100.f; }
		LunarAudio::PlayAt(this, TEXT("SFX_Unlock"), Bench->GetComponentLocation(), 0.6f, 1500.f);
		if (Eco) { Eco->ShowMessage(FText::FromString(TEXT("Baterka nabitá. Nabíječka u stolu je rychlejší než v hale.")), 3.f); }
		return;
	}
	if (Kind == 4) { LunarStationUi::Open(Eco, PC, 4); return; }
	if (Kind < 2) { LunarStationUi::Open(Eco, PC, Kind + 1); return; }
	if (Hit == Button || (HitAt && Button && FVector::Dist(*HitAt, Button->GetComponentLocation()) < 35.0)) // kolize modelu depozitu tlačítko obalí: stačí mířit kousek od něj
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
	if (ShopScreen || ShopArmA || ShopLamp || (Kind == 2 && ShopLight)) // život u obchodů: blikající CRT, rameno se samo hýbe a občas cukne, lampa se houpe
	{
		const float Tm = GetWorld()->GetTimeSeconds();
		ShopT -= Dt;
		if (UMaterialInstanceDynamic* M = ShopScreen ? Cast<UMaterialInstanceDynamic>(ShopScreen->GetMaterial(0)) : nullptr)
		{
			const bool bDrop = FMath::Fmod(Tm * 0.37f, 1.f) < 0.04f || (ShopT < 0.3f && ShopT > 0.f);
			M->SetScalarParameterValue(TEXT("Glow"), bDrop ? 0.3f : 2.2f + 0.4f * FMath::Sin(Tm * 31.f));
		}
		if (Kind == 2 && ShopLight) { ShopLight->SetIntensity(3.f + 5.f * FMath::Square(FMath::Sin(Tm * 1.4f))); }
		if (ShopLamp) { ShopLamp->SetRelativeRotation(FRotator(4.f * FMath::Sin(Tm * 0.9f), 0.f, 3.f * FMath::Sin(Tm * 0.7f + 1.f))); if (ShopLight) { ShopLight->SetIntensity(FMath::Fmod(Tm * 0.53f, 1.f) < 0.03f ? 2.f : 14.f); } }
		if (ShopArmA && ShopArmB)
		{
			if (ShopT <= 0.f) { ShopT = FMath::FRandRange(4.f, 9.f); }
			const float Twitch = ShopT < 0.35f ? FMath::Sin(ShopT * 60.f) * 14.f : 0.f;   // cuknutí, jako by o něčem vědělo
			ShopArmA->SetRelativeRotation(FRotator(-15.f + 10.f * FMath::Sin(Tm * 0.6f) + Twitch, 25.f * FMath::Sin(Tm * 0.25f), 0.f));
			ShopArmB->SetRelativeRotation(FRotator(-35.f + 15.f * FMath::Sin(Tm * 0.8f + 1.f) - Twitch, 0.f, 20.f * FMath::Sin(Tm * 1.3f)));
			if (ShopLight) { ShopLight->SetIntensity(ShopT < 0.35f && FMath::FRand() < 0.5f ? 60.f : 0.f); }   // jiskra z klepeta
		}
	}
	ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	if (Kind == 2 && Eco && AutoSell > 0.f) { AutoSell -= Dt; if (AutoSell <= 0.f) { Eco->SellMachine(); } }
	if (FrontLight && !bPrologue) // světlo nad vchodem dodělává: slabé, občas na chvíli zhasne
	{
		FrontT -= Dt;
		if (FrontT < -0.25f) { FrontT = FMath::FRandRange(1.5f, 7.f); }
		FrontLight->SetIntensity(FrontT < 0.f ? 0.f : 9.f + FMath::FRand() * 2.f);
	}
	if (PodCrate && Eco && Eco->GetLevel(TEXT("pod_seen")) == 0) // první návštěva kapsle: rádio v hale zašumí
	{
		const APawn* Me = GetWorld()->GetFirstPlayerController() ? GetWorld()->GetFirstPlayerController()->GetPawn() : nullptr;
		if (Me && FVector::Dist(Me->GetActorLocation(), PodCrate->GetComponentLocation()) < 380.f)
		{
			Eco->SetLevel(TEXT("pod_seen"), 1);
			LunarAudio::Play2D(this, TEXT("SFX_Radio_Static"), 0.5f, 0.8f);
			Eco->ShowMessage(FText::FromString(TEXT("Z haly zašumí rádio: „...vidím tě v sedmičce. Nesahej na jeho věci.“")), 6.f, TEXT("blip_ghost"));
		}
	}
	if (Kind == 3 && Eco && !bPrologue) // noc: výpadek proudu (od 3. dne asi každou třetí noc) a silueta za oknem
	{
		const ADayNightDirector* DN = TActorIterator<ADayNightDirector>(GetWorld()) ? *TActorIterator<ADayNightDirector>(GetWorld()) : nullptr;
		const bool bDark = DN && DN->IsDark();
		if (bDark && !bOutNight && DN->GetDay() >= 3 && !Eco->bEmergency && FMath::FRand() < Dt / 40.f && ALunarDread::Ask(GetWorld(), EDread::Major, TEXT("výpadek proudu")))   // režie hororu: jen na vrcholu napětí, jednou za noc
		{
			Eco->bEmergency = true; Eco->SetLevel(TEXT("outage_seen"), 1);   // stejný stav jako nouzová páka: světla rudnou, stroje stojí
			LunarAudio::Play2D(this, TEXT("SFX_PowerDown"), 0.9f, 0.8f);
			Eco->ShowMessage(FText::FromString(TEXT("VÝPADEK PROUDU. Základna jede jen na rudá nouzová světla. Nouzová páka v dílně obnoví napájení.")), 6.f, TEXT("blip_ghost"));
		}
		if (bDark) { bBackNight |= !bBackShut; bOutNight |= Eco->bEmergency; }
		if (bDark && !bWasDark && Prints) { Prints->SetVisibility(false, true); }
		if (!bDark && bWasDark && DN) // ráno: statistika noci, případně stopy v prachu
		{
			FString M = FString::Printf(TEXT("Noc %d přežita. Zavřené dveře: %d ze 2. Výpadek proudu: %s."), FMath::Max(1, DN->GetDay() - 1), (bDoorShut ? 1 : 0) + (bBackShut ? 1 : 0), bOutNight ? TEXT("ano") : TEXT("ne"));
			if (bBackNight && Prints) { Prints->SetVisibility(true, true); M += TEXT("  V prachu na podlaze vedou stopy od zadních dveří dovnitř... a zase ven."); }
			Eco->ShowMessage(FText::FromString(M), 7.f);
			bBackNight = false; bOutNight = false;
		}
		if (bDark && bDoorShut && (CreepCool -= Dt) < 0.f && FMath::FRand() < Dt * 0.03f && ALunarDread::Ask(GetWorld(), EDread::Minor, TEXT("dveře se pootevřely"))) // přední dveře se samy pootevřou
		{
			CreepT = 3.5f; CreepCool = 150.f;
			if (Door) { LunarAudio::PlayAt(this, TEXT("SFX_Amb_Creak"), Door->GetComponentLocation(), 0.8f, 2500.f); }
			Eco->ShowMessage(FText::FromString(TEXT("Přední dveře se samy pootevřely... a zase zavřely.")), 4.f, TEXT("blip_ghost"));
		}
		if ((PAT -= Dt) < 0.f) // hlášení z reproduktoru v hale (pro posádku, která tu už není)
		{
			PAT = FMath::FRandRange(160.f, 320.f);
			const APawn* Pa = GetWorld()->GetFirstPlayerController() ? GetWorld()->GetFirstPlayerController()->GetPawn() : nullptr;
			if (Pa && LunarBase::Inside(Pa->GetActorLocation().X - GetActorLocation().X, Pa->GetActorLocation().Y - GetActorLocation().Y, 0.0))
			{
				static const TCHAR* PA[5] = { TEXT("Připomínáme: noční směna končí v 6:00."), TEXT("Posádka sekce B, hlaste se u správce stanice."), TEXT("Kapsle 7: teplota normální. Obyvatelé: 1."),
					TEXT("Dnes je den 1. Vítejte na směně."), TEXT("Upozornění: v hale je nadlimitní množství prachu. Děkujeme za pochopení.") };
				LunarAudio::PlayAt(this, TEXT("blip_base"), GetActorTransform().TransformPosition(FVector(0, 0, 560)), 0.7f, 2500.f);
				Eco->ShowMessage(FText::FromString(FString::Printf(TEXT("REPRODUKTOR: „%s“"), PA[FMath::RandRange(0, 4)])), 5.f, TEXT("blip_base"));
			}
		}
		for (int32 I = 0; I < Statics.Num(); ++I) // výpadek kamery: šum, pak tam něco stojí
		{
			if (Glitch[I] > 0.f)
			{
				Glitch[I] -= Dt;
				if (Statics[I]) { Statics[I]->SetVisibility(FMath::FRand() < 0.85f); }
				if (Glitch[I] <= 0.f)
				{
					if (Statics[I]) { Statics[I]->SetVisibility(false); }
					if (bDark && Sil && SilRun < 0.f)
					{
						const FVector2D DoorAt = I == 0 ? FVector2D(0, LunarBase::HallY + 320) : FVector2D(BackDoorX, -LunarBase::HallY - 320);
						SilA = DoorAt; SilB = DoorAt + FVector2D(1, 0); SilRun = 0.f; Sil->SetVisibility(true, true);
					}
				}
			}
		}
		if (bDark && Statics.Num() == 2 && Glitch[0] <= 0.f && Glitch[1] <= 0.f && FMath::FRand() < Dt * 0.03f && ALunarDread::Ask(GetWorld(), EDread::Minor, TEXT("výpadek kamery"))) { Glitch[FMath::RandRange(0, 1)] = 3.f; }
		bWasDark = bDark;
		if (bDark && BackDoor && FMath::FRand() < Dt * 0.02f && ALunarDread::Ask(GetWorld(), EDread::Minor, TEXT("škrábání vzadu"))) // něco obchází základnu a zkouší to zezadu
		{
			LunarAudio::PlayAt(this, FMath::RandBool() ? TEXT("SFX_Chitin") : TEXT("SFX_Amb_Knock"), BackDoor->GetComponentLocation(), 0.8f, 2600.f);
			if (GetWorld()->GetTimeSeconds() - BackMsgT > 90.0) { BackMsgT = GetWorld()->GetTimeSeconds(); Eco->ShowMessage(FText::FromString(bBackShut ? TEXT("Něco škrábe na zadní dveře.") : TEXT("Zadní dveře jsou otevřené. A něco je za nimi.")), 4.f, TEXT("blip_ghost")); }
		}
		const APawn* Pc = GetWorld()->GetFirstPlayerController() ? GetWorld()->GetFirstPlayerController()->GetPawn() : nullptr;
		if (Cams.Num() && Pc && FVector::Dist(Pc->GetActorLocation(), GetActorTransform().TransformPosition(FVector(-310, LunarBase::HallY, 420))) < 1600.f && (CamT -= Dt) < 0.f)
		{
			CamT = 0.12f; CamI = (CamI + 1) % Cams.Num();                             // monitory v hale: snímek z jedné kamery za druhou
			if (Cams[CamI]) { Cams[CamI]->CaptureScene(); }
		}
		if (Song && PodCrate && Pc)
		{
			const float Dp = FVector::Dist(Pc->GetActorLocation(), PodCrate->GetComponentLocation());
			const bool bIn = LunarBase::Inside(Pc->GetActorLocation().X - GetActorLocation().X, Pc->GetActorLocation().Y - GetActorLocation().Y, 0.0);
			const bool bSing = bDark && bIn && Dp > 380.f;
			if (bSing != bSongOn) { bSongOn = bSing; LunarAudio::SetOn(Song, bSing, 1.5f); }
			if (bDark && Dp < 380.f && Eco->GetLevel(TEXT("pod_song")) == 0 && Eco->GetLevel(TEXT("pod_seen")) > 0)
			{
				Eco->SetLevel(TEXT("pod_song"), 1);
				Eco->ShowMessage(FText::FromString(TEXT("Zpěv utichl. Reproduktor je vytržený ze zdi a dráty jsou ještě teplé.")), 5.f, TEXT("blip_ghost"));
			}
		}
		const APawn* Pw = GetWorld()->GetFirstPlayerController() ? GetWorld()->GetFirstPlayerController()->GetPawn() : nullptr;
		if (Sil && SilRun < 0.f && bDark && Pw && LunarBase::Inside(Pw->GetActorLocation().X - GetActorLocation().X, Pw->GetActorLocation().Y - GetActorLocation().Y, 0.0))
		{
			SilT -= Dt;
			TArray<const FRun*> Wr; for (const FRun& R : Runs) { if (R.Wins.Num()) { Wr.Add(&R); } }
			if (SilT <= 0.f && Wr.Num() && !ALunarDread::Ask(GetWorld(), EDread::Minor, TEXT("silueta za oknem"))) { SilT = 8.f; }   // režie nedovolila: zkusí to za chvíli
			else if (SilT <= 0.f && Wr.Num())
			{
				const FRun& R = *Wr[FMath::RandRange(0, Wr.Num() - 1)];
				const FVector2D D = (R.B - R.A).GetSafeNormal(), C = R.A + D * R.Wins[0] - R.In * 320.f;
				const float Sg = FMath::RandBool() ? 1.f : -1.f;
				SilA = C - D * (550.f * Sg); SilB = C + D * (550.f * Sg); SilRun = 0.f; SilT = FMath::FRandRange(50.f, 120.f);
				Sil->SetVisibility(true, true);
				LunarAudio::PlayAt(this, TEXT("SFX_Chitin"), GetActorTransform().TransformPosition(FVector(C, 50.f)), 0.35f, 1500.f);
			}
		}
		if (Sil && SilRun >= 0.f)
		{
			SilRun += Dt / 1.6f;
			const FVector2D P = FMath::Lerp(SilA, SilB, SilRun), D = (SilB - SilA).GetSafeNormal();
			Sil->SetRelativeLocationAndRotation(FVector(P, 6.f * FMath::Abs(FMath::Sin(SilRun * 30.f))), FRotator(0.f, FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X)), 0.f));
			if (SilRun >= 1.f) { SilRun = -1.f; Sil->SetVisibility(false, true); }
		}
	}
	if (Dict && (DictT -= Dt) < 0.f) // diktafon jen po dohrání kapitoly DEN 1 (ini), ne v ní; kontrolka bliká
	{
		DictT = 0.5f;
		int32 Done = 0; GConfig->GetInt(TEXT("Lunar"), TEXT("DayOne"), Done, GGameUserSettingsIni);
		const bool bShow = Done > 0 && !bPrologue;
		Dict->SetVisibility(bShow); Dict->SetCollisionEnabled(bShow ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
		if (DictLed) { DictLed->SetVisibility(bShow && FMath::Fmod(GetWorld()->GetTimeSeconds(), 1.0) < 0.5); }
	}
	if (Kind == 3 && Eco && PodCrate && Eco->GetLevel(TEXT("tip_pod")) == 0 && (TipT -= Dt) < 0.f) // tip: schody do kapsle (jednou)
	{
		TipT = 0.5f;
		const APawn* Pt = GetWorld()->GetFirstPlayerController() ? GetWorld()->GetFirstPlayerController()->GetPawn() : nullptr;
		const FVector2D SA(LunarBase::HexX + LunarBase::HexAp, -LunarBase::HexR * 0.5), SB(LunarBase::HexX, -LunarBase::HexR);
		const FVector Foot = GetActorTransform().TransformPosition(FVector(SA + (SB - SA).GetSafeNormal() * 200.0 + (FVector2D(LunarBase::HexX, 0) - (SA + SB) * 0.5).GetSafeNormal() * 125.0, 0.0));
		if (Pt && FVector::Dist(Pt->GetActorLocation(), Foot) < 450.f)
		{
			Eco->SetLevel(TEXT("tip_pod"), 1);
			Eco->ShowMessage(FText::FromString(TEXT("Schody u zadní zdi dílny vedou nahoru do obytné kapsle 7.")), 5.f);
		}
	}
	if (PodCrate && PodTallyTx) // čárky ve skupinách po pěti; v noci občas kroky v kapsli, když tam nejsi
	{
		const int32 Days = FMath::Clamp(PodToday(GetWorld()), 1, 60);
		FString T; for (int32 I = 1; I <= Days; ++I) { T += (I % 5 == 0) ? TEXT("/ ") : TEXT("|"); }
		if (Days != PodDaysShown)   // jen při změně dne: SetText přestaví render stav
		{
			PodDaysShown = Days; PodTallyTx->SetText(FText::FromString(T));
			for (int32 I = 0; I < PodNoteTx.Num(); ++I) { PodNoteTx[I]->SetText(FText::FromString(I < Days - 1 ? PodNoteText[I] : FString())); }
		}
		const ADayNightDirector* DN = TActorIterator<ADayNightDirector>(GetWorld()) ? *TActorIterator<ADayNightDirector>(GetWorld()) : nullptr;
		const APawn* Pw = GetWorld()->GetFirstPlayerController() ? GetWorld()->GetFirstPlayerController()->GetPawn() : nullptr;
		if (MirrorCap && Pw && FVector::Dist(Pw->GetActorLocation(), PodCrate->GetComponentLocation()) < 420.f) // v kapsli: zrcadlo žije
		{
			if ((MirrorT -= Dt) < 0.f) { MirrorT = 0.08f; MirrorCap->CaptureScene(); }
			InPodT += Dt;
			if (Ghost && DN && DN->IsDark() && InPodT > 4.f && GhostT < 0.f && Eco && Eco->GetLevel(TEXT("mirror_ghost")) == 0)
			{
				Eco->SetLevel(TEXT("mirror_ghost"), 1); GhostT = 2.2f; Ghost->SetVisibility(true, true);
				LunarAudio::PlayAt(this, TEXT("SFX_Cine_Breath"), Ghost->GetComponentLocation(), 0.35f, 900.f);
			}
		}
		else { InPodT = 0.f; }
		if (GhostT >= 0.f) { GhostT -= Dt; if (GhostT < 0.f && Ghost) { Ghost->SetVisibility(false, true); GhostT = -2.f; } }
		if (DN && DN->IsDark() && Pw && FVector::Dist(Pw->GetActorLocation(), PodCrate->GetComponentLocation()) > 900.f && FMath::FRand() < Dt * 0.015f)
		{
			LunarAudio::PlayAt(this, FMath::RandBool() ? TEXT("SFX_Amb_Steps") : TEXT("SFX_Amb_Knock"), PodCrate->GetComponentLocation(), 0.7f, 3000.f);
		}
	}
	if (Kind == 3 && Eco) // ZTRÁTY A NÁLEZY
	{
		for (int32 I = 0; I < LostMeshes.Num(); ++I) { if (LostMeshes[I]) { LostMeshes[I]->SetVisibility(((Eco->GetLevel(LostLvl) >> I) & 1) != 0); } }
		APlayerController* LPC = GetWorld()->GetFirstPlayerController();
		const APawn* Lp = LPC ? LPC->GetPawn() : nullptr;
		const int32 M = Eco->GetLevel(LostLvl);
		if (Lp && !bPrologue && M != 0xFF && Eco->IsVacuuming() && Eco->bPlanetTools && !LunarBase::Inside(Lp->GetActorLocation().X - GetActorLocation().X, Lp->GetActorLocation().Y - GetActorLocation().Y, 0.0) && FMath::FRand() < Dt / 140.f)
		{
			int32 Free[8]; int32 Nf = 0; for (int32 I = 0; I < 8; ++I) { if (!(M & (1 << I))) { Free[Nf++] = I; } }
			const int32 I = Free[FMath::RandRange(0, Nf - 1)];
			Eco->SetLevel(LostLvl, M | (1 << I));
			LunarAudio::Play2D(this, TEXT("SFX_Clunk"), 0.6f, 1.7f);
			Eco->ShowMessage(FText::FromString(FString::Printf(TEXT("Vysavač zachrastil a něco nasál: %s. Odnes to do krabice ZTRÁTY A NÁLEZY (sekce NÁKUP)."), LostItems[I].Name)), 6.f);
		}
		if (bLostOpen)
		{
			LostOpenT += Dt;
			if (LPC && LostOpenT > 0.3f && (LPC->WasInputKeyJustPressed(EKeys::E) || LPC->WasInputKeyJustPressed(EKeys::BackSpace) || LPC->WasInputKeyJustPressed(EKeys::Escape))) { bLostOpen = false; LPC->SetIgnoreMoveInput(false); }
		}
	}
	if (FlickLight && !bPrologue) // vadná zářivka v hale: většinou svítí, občas zakoktá sérií záblesků
	{
		FlickT -= Dt;
		const bool bOn = FlickT > 0.f ? true : FlickT > -0.9f ? FMath::FRand() < 0.45f : (FlickT = FMath::FRandRange(3.f, 11.f), true);
		FlickLight->SetIntensity(bOn ? 70.f : 2.f);
		if (FlickBulb) { FlickBulb->SetVisibility(bOn); }
	}
	if (LockHinge) // dvířka skříňky se pomalu otevřou / zavřou, tlačítko se při zmáčknutí zamáčkne a jeho barvy obíhají
	{
		LockOpen = FMath::FInterpConstantTo(LockOpen, bLockOpen ? 1.f : 0.f, Dt, 1.7f);
		LockHinge->SetRelativeRotation(FRotator(0.f, LockYaw * FMath::SmoothStep(0.f, 1.f, LockOpen), 0.f));
		BtnPress = FMath::Max(0.f, BtnPress - Dt * 2.5f);
		BtnRoot->SetRelativeLocation(FVector(LunarBase::HexX + LunarBase::HexAp - 48.0, LunarBase::SecretLockerY, 97.0 - 1.4 * FMath::Sin(BtnPress * PI)));
		const float Tm = GetWorld()->GetTimeSeconds();
		for (int32 K = 0; K < Rings.Num() && LockOpen > 0.f; ++K)
		{
			if (UMaterialInstanceDynamic* M = Cast<UMaterialInstanceDynamic>(Rings[K]->GetMaterial(0)))
			{
				const float Hue = FMath::Frac(K / 6.f + Tm * 0.12f);
				M->SetVectorParameterValue(TEXT("Color"), FLinearColor::MakeFromHSV8(static_cast<uint8>(Hue * 255.f), 235, 255));
			}
		}
	}
	if (Shrooms.Num() && Eco && Eco->GetLevel(FName(TEXT("shrooms"))) != ShownShrooms) // houby na poličce = kolik jich hráč sebral
	{
		ShownShrooms = Eco->GetLevel(FName(TEXT("shrooms")));
		for (int32 K = 0; K < Shrooms.Num(); ++K) { Shrooms[K]->SetVisibility(K < ShownShrooms); }
	}
	if (Globe && (GlobeT -= Dt) <= 0.f) // HOLOMAPA: na kouli body - ty, pavouci, zakázka, raketa, vrak, ???
	{
		GlobeT = 0.2f;
		const ALunarPlanet* Pl = TActorIterator<ALunarPlanet>(GetWorld()) ? *TActorIterator<ALunarPlanet>(GetWorld()) : nullptr;
		const APawn* Pw = GetWorld()->GetFirstPlayerController() ? GetWorld()->GetFirstPlayerController()->GetPawn() : nullptr;
		if (Pl && Pw)
		{
			struct FDot { FVector D; FLinearColor C; float S; };
			TArray<FDot> Dots;
			const float Tm = GetWorld()->GetTimeSeconds(), Blink = FMath::Fmod(Tm, 0.8f) < 0.5f ? 1.f : 0.25f;
			auto Dir = [&](const FVector& P) { return (P - Pl->Center()).GetSafeNormal(); };
			Dots.Add({ FVector::UpVector, FLinearColor(1.f, 0.45f, 0.05f), 0.07f });                                        // základna
			Dots.Add({ Dir(Pw->GetActorLocation()), FLinearColor(0.2f, 1.f, 0.3f) * Blink, 0.06f });                         // ty
			if (const ALunarContract* Ct = ALunarContract::Get(GetWorld())) { TArray<FVector> Pts; Ct->MapPoints(Pts); for (const FVector& P : Pts) { Dots.Add({ Dir(P), FLinearColor(0.1f, 0.9f, 1.f), 0.05f }); } }
			if (const ALunarSupply* Sp = ALunarSupply::Get(GetWorld()); Sp && Sp->HasRocket()) { Dots.Add({ Dir(Sp->RocketAt()), FLinearColor(1.f, 0.8f, 0.1f) * Blink, 0.06f }); }
			Dots.Add({ ALunarDig::WreckDir(), FLinearColor(0.8f, 0.8f, 0.85f), 0.04f });                                   // vrak 211
			Dots.Add({ ALunarPlanet::GlyphCenter(), FLinearColor(0.6f, 0.15f, 1.f) * (0.5f + 0.5f * FMath::Sin(Tm * 2.f)), 0.05f }); // ???
			int32 Sp = 0; for (const AEnemyUnit* E : TActorRange<AEnemyUnit>(GetWorld())) { if (!E->IsDead() && Sp++ < 30) { Dots.Add({ Dir(E->GetActorLocation()), FLinearColor(1.f, 0.05f, 0.03f), 0.035f }); } }
			while (GlobeDots.Num() < Dots.Num())
			{
				UStaticMeshComponent* M = NewObject<UStaticMeshComponent>(this); M->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")));
				M->SetupAttachment(Globe); M->SetCollisionEnabled(ECollisionEnabled::NoCollision); M->SetCastShadow(false); M->RegisterComponent();
				LunarVisual::Tint(M, FLinearColor::White, 6.f); GlobeDots.Add(M);
			}
			for (int32 I = 0; I < GlobeDots.Num(); ++I)
			{
				UStaticMeshComponent* M = GlobeDots[I]; const bool bOn = I < Dots.Num(); M->SetVisibility(bOn);
				if (!bOn) { continue; }
				M->SetRelativeLocation(Dots[I].D * 97.f); M->SetRelativeScale3D(FVector(Dots[I].S * 2.2f));
				if (UMaterialInstanceDynamic* Md = Cast<UMaterialInstanceDynamic>(M->GetMaterial(0))) { Md->SetVectorParameterValue(TEXT("Color"), Dots[I].C); }
			}
		}
	}
	if (Globe) { Globe->AddLocalRotation(FRotator(0.f, 14.f * Dt, 0.f)); Globe->SetRelativeLocation(FVector(LunarBase::HexX - 520.0, 0, 250.f + 6.f * FMath::Sin(GetWorld()->GetTimeSeconds() * 1.3f))); } // holo koule se otáčí a vznáší
	if (Kind == 3 && Door) // posuvné dveře vchodu: zajedou doprava do zdi
	{
		CreepT -= Dt;
		DoorOpen = FMath::FInterpConstantTo(DoorOpen, bDoorShut ? (CreepT > 0.f ? 0.12f : 0.f) : 1.f, Dt, CreepT > 0.f ? 0.3f : 1.6f); // v noci se samy pootevřou
		Door->SetRelativeLocation(FVector(205.f * FMath::SmoothStep(0.f, 1.f, DoorOpen), LunarBase::HallY + 4, 130));
		if (OuterDoor) // přechodová komora
		{
			if (AirCycle != 0)
			{
				AirP = FMath::Clamp(AirP + AirCycle * Dt / 4.f, 0.f, 1.f);
				if (FMath::FRand() < Dt * 6.f) { LunarAudio::PlayAt(this, TEXT("SFX_Static_Burst"), OuterDoor->GetComponentLocation() - FVector(0, 0, 0), 0.25f, 1200.f); }
				if ((AirCycle > 0 && AirP >= 1.f) || (AirCycle < 0 && AirP <= 0.f)) { (AirCycle > 0 ? bDoorShut : bOuterShut) = false; AirCycle = 0; LunarAudio::PlayAt(this, TEXT("SFX_Clunk"), OuterDoor->GetComponentLocation(), 0.8f, 1800.f); }
			}
			else if (!bOuterShut) { AirP = 0.f; } else if (!bDoorShut) { AirP = 1.f; }
			OuterOpen = FMath::FInterpConstantTo(OuterOpen, bOuterShut ? 0.f : 1.f, Dt, 1.4f);
			OuterDoor->SetRelativeLocation(FVector(280.f * FMath::SmoothStep(0.f, 1.f, OuterOpen), LunarBase::HallY + 322, 150));
			const bool bBlink = AirCycle != 0 && FMath::Fmod(GetWorld()->GetTimeSeconds(), 0.5) < 0.25;
			const FLinearColor Lc = AirCycle != 0 ? (bBlink ? FLinearColor(1.f, 0.5f, 0.05f) : FLinearColor(0.2f, 0.1f, 0.f)) : AirP >= 0.99f ? FLinearColor(0.2f, 1.f, 0.3f) : FLinearColor(1.f, 0.1f, 0.05f);
			if (AirLamp) { AirLamp->SetLightColor(Lc); }
			for (UStaticMeshComponent* Bl : AirBulbs) { if (UMaterialInstanceDynamic* M = Bl ? Cast<UMaterialInstanceDynamic>(Bl->GetMaterial(0)) : nullptr) { M->SetVectorParameterValue(TEXT("Color"), Lc); } } // stávající MID, ne nový každý snímek
		}
		if (BackDoor) { BackOpen = FMath::FInterpConstantTo(BackOpen, bBackShut ? 0.f : 1.f, Dt, 1.6f); BackDoor->SetRelativeLocation(FVector(BackDoorX + 145.f * FMath::SmoothStep(0.f, 1.f, BackOpen), -LunarBase::HallY - 4, 110)); }
		Door->SetCollisionEnabled(DoorOpen > 0.6f ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics);
	}
	if (Kind == 4 && Door && Eco) // vrata: otevřou se, když přijede vozidlo (do 12 m před vraty) nebo když je hráč uvnitř
	{
		bool bOpen = false;
		if (const APawn* P = UGameplayStatics::GetPlayerPawn(this, 0))
		{
			const FVector L = GetActorTransform().InverseTransformPosition(P->GetActorLocation());
			bOpen = (Eco->bDriving && L.X > -400.f && L.X < 1600.f && FMath::Abs(L.Y) < 700.f) || (L.X > -420.f && L.X < 900.f && FMath::Abs(L.Y) < 460.f && FMath::Abs(L.Z) < 600.f); // i pěšky: dojdi k vratům
		}
		const float Prev = DoorOpen;
		DoorOpen = FMath::FInterpConstantTo(DoorOpen, bOpen ? 1.f : 0.f, Dt, 0.8f);
		if (DoorOpen != Prev)
		{
			const float H = FMath::Lerp(4.8f, 0.3f, DoorOpen);                                   // vrata se srolují nahoru pod nadpraží
			Door->SetRelativeScale3D(FVector(0.16f, 5.92f, H)); Door->SetRelativeLocation(FVector(424, 0, 480.f - H * 50.f));
			if (Prev == 0.f || Prev == 1.f) { LunarAudio::PlayAt(this, TEXT("SFX_Door_Open"), Door->GetComponentLocation(), 0.8f, 2500.f); }
		}
	}
	if (Kind != 2 || !Eco || !Pile) { return; }
	const float Target = static_cast<float>(Eco->MachineKg);
	if (Target - ShownKg > 0.05f && FMath::FRand() < Dt * 10.f) { LunarFx::Burst(GetWorld(), Pile->GetComponentLocation() + FVector(0, 0, 25), FLinearColor(0.62f, 0.52f, 0.42f), 4); } // sype se: obláčky nad kupkou
	ShownKg = FMath::FInterpTo(ShownKg, Target, Dt, Target < ShownKg ? 6.f : 3.f); // kupka roste pozvolna, při prodeji se rychle vysaje
	const float Fill = 1.f - FMath::Exp(-ShownKg / 25.f);
	const float H = 3.f + 90.f * Fill, R = 14.f + 62.f * Fill;
	Pile->SetVisibility(ShownKg > 0.02f);
	if (bPileMesh) // model: průměr 1 m, výška 35 cm, origin dole; pomalu se točí, ať je vidět, že se sype
	{
		Pile->SetRelativeScale3D(FVector(R * 0.75f / 100.f, R * 0.75f / 100.f, H * 0.5f / 35.f));
		Pile->SetRelativeLocationAndRotation(FVector(62, 0, 47.f), FRotator(0.f, ShownKg * 9.f, 0.f));
	}
	else
	{
		Pile->SetRelativeScale3D(FVector(R * 0.75f / 100.f, R * 0.75f / 100.f, H * 0.5f / 100.f));
		Pile->SetRelativeLocation(FVector(62, 0, 47.f + H * 0.25f)); // na podložce (60 x 120 cm), roste s prachem v přijímači
	}
	if (Labels.IsValidIndex(Screen)) { Labels[Screen].S = FString::Printf(TEXT("%.2f kg = %.0f kr"), Target, Target * LunarTools::KrPerKg); }
}

// lunar.losttest [shot]: všech 8 nálezů, záběr na krabici s věcmi na víku, pak otevřený panel.
static FAutoConsoleCommandWithWorldAndArgs GLostTest(TEXT("lunar.losttest"), TEXT("Lost and found: all items, box shot and panel shot"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* W)
	{
		static FTimerHandle H1; static int32 N = 0; static bool bShot = false; N = 0; bShot = Args.Contains(TEXT("shot"));
		W->GetTimerManager().SetTimer(H1, FTimerDelegate::CreateLambda([W]()
		{
			++N;
			ALunarStation* House = nullptr; for (ALunarStation* St : TActorRange<ALunarStation>(W)) { if (St->Kind == 3) { House = St; } }
			ULunarEconomySubsystem* E = W->GetSubsystem<ULunarEconomySubsystem>();
			APlayerController* PC = W->GetFirstPlayerController();
			APawn* Me = PC ? PC->GetPawn() : nullptr;
			if (!House || !E || !Me || !House->LostBox) { UE_LOG(LogTemp, Display, TEXT("Lunar: losttest missing")); if (!GIsEditor) { FPlatformMisc::RequestExit(false); } return; }
			auto Shot = [&](const TCHAR* Nm) { if (bShot) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Screenshots/lost_%02d_%s.png"), N, Nm), true, false); } };
			const FVector Box = House->LostBox->GetComponentLocation();
			const FVector Toward = (House->GetActorLocation() + FVector(-LunarBase::HexX, 0, 0) - Box).GetSafeNormal2D();
			if (N == 1) { E->SetLevel(TEXT("lost"), 0xFF); const FVector From = Box + Toward * 150.0 + FVector(0, 0, 120); Me->SetActorLocation(From); Me->SetActorRotation(FRotator(0, (-Toward).Rotation().Yaw, 0)); PC->SetControlRotation(FRotator(-35.f, (-Toward).Rotation().Yaw, 0.f)); }
			if (N == 3) { Shot(TEXT("box")); }
			if (N == 4) { House->bLostOpen = true; House->LostOpenT = 0.f; UE_LOG(LogTemp, Display, TEXT("Lunar: losttest open=%d"), House->bLostOpen); }
			if (N == 5) { Shot(TEXT("panel")); }
			if (N == 7) { if (!GIsEditor) { FPlatformMisc::RequestExit(false); } }
		}), 1.5f, true, 4.f);
	}));

// lunar.airtest [shot]: přechodová komora (cyklus ven a dovnitř, stav do logu), pak zatmění Slunce (záběr ve dne venku).
static FAutoConsoleCommandWithWorldAndArgs GAirTest(TEXT("lunar.airtest"), TEXT("Airlock cycle and eclipse shots"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* W)
	{
		static FTimerHandle H1; static int32 N = 0; static bool bShot = false; N = 0; bShot = Args.Contains(TEXT("shot"));
		W->GetTimerManager().SetTimer(H1, FTimerDelegate::CreateLambda([W]()
		{
			++N;
			ALunarStation* House = nullptr; for (ALunarStation* St : TActorRange<ALunarStation>(W)) { if (St->Kind == 3) { House = St; } }
			ULunarEconomySubsystem* E = W->GetSubsystem<ULunarEconomySubsystem>();
			APlayerController* PC = W->GetFirstPlayerController(); APawn* Me = PC ? PC->GetPawn() : nullptr;
			if (!House || !E || !Me) { if (!GIsEditor) { FPlatformMisc::RequestExit(false); } return; }
			auto Shot = [&](const TCHAR* Nm) { if (bShot) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Screenshots/air_%02d_%s.png"), N, Nm), true, false); } };
			auto Log = [&](const TCHAR* Wh) { UE_LOG(LogTemp, Display, TEXT("Lunar: airtest %s inner=%d outer=%d P=%.2f cycle=%d baseopen=%d"), Wh, !House->bDoorShut, !House->bOuterShut, House->AirP, House->AirCycle, ALunarStation::BaseDoorOpen(W)); };
			const FVector Out = House->GetActorTransform().TransformPosition(FVector(250, LunarBase::HallY + 900, 160));
			if (N == 1) { Me->SetActorLocation(Out); Me->SetActorRotation(FRotator(0, (House->GetActorLocation() - Out).Rotation().Yaw, 0)); Log(TEXT("start")); }
			if (N == 2) { Shot(TEXT("outside")); House->AirE(true, E); Log(TEXT("outer E (inner open)")); }
			if (N == 3) { House->AirE(false, E); Log(TEXT("inner closed")); House->AirE(true, E); Log(TEXT("outer E")); }
			if (N == 7) { Log(TEXT("after cycle")); Shot(TEXT("outeropen")); }
			if (N == 8) { House->AirE(true, E); House->AirE(false, E); Log(TEXT("outer closed, inner E")); }
			if (N == 12) { Log(TEXT("after pressurize")); }
			if (N == 13) { if (ALunarAmbience* A = ALunarAmbience::Get(W)) { A->StartEclipse(); } }
			if (N == 25) { Shot(TEXT("eclipse")); UE_LOG(LogTemp, Display, TEXT("Lunar: airtest eclipse dark=%d emergency=%d"), ADayNightDirector::bEclipse, E->bEmergency); }
			if (N == 27) { if (!GIsEditor) { FPlatformMisc::RequestExit(false); } }
		}), 1.5f, true, 4.f);
	}));

// lunar.fixtest: obchody, tlačítko komory, kapsle (nápisy, zrcadlo), skříň v hale, horní pruh dne (screenshoty fix_*.png)
static FAutoConsoleCommandWithWorld GFixTest(TEXT("lunar.fixtest"), TEXT("Shots of shops, airlock button, pod"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* W)
	{
		static FTimerHandle H1; static int32 N = 0; N = 0;
		W->GetTimerManager().SetTimer(H1, FTimerDelegate::CreateLambda([W]()
		{
			++N;
			APlayerController* PC = W->GetFirstPlayerController();
			AMyProjectCharacter* Me = PC ? Cast<AMyProjectCharacter>(PC->GetPawn()) : nullptr;
			if (!Me) { return; }
			auto Shot = [&](const TCHAR* Nm) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Screenshots/fix_%02d_%s.png"), N, Nm), true, false); };
			auto At = [&](int32 K, const FVector& Loc, const FVector& Look, float Pitch)
			{
				for (ALunarStation* St : TActorRange<ALunarStation>(W))
				{
					if (St->Kind != K) { continue; }
					const FVector A = St->GetActorTransform().TransformPosition(Loc), L = St->GetActorTransform().TransformPosition(Look);
					Me->SetActorLocation(A, false, nullptr, ETeleportType::TeleportPhysics);
					FVector F = L - A; F.Z = 0.f; Me->SetActorRotation(F.Rotation()); Me->PlanetLookDown(Pitch); Me->GetCharacterMovement()->StopMovementImmediately();
					break;
				}
			};
			switch (N)
			{
			case 4: At(0, FVector(380, 0, 110), FVector(0, 0, 150), 6.f); break;
			case 6: Shot(TEXT("technika")); break;
			case 7: At(3, FVector(1900, 100, 160), FVector(2878, 50, 140), 6.f); break;
			case 9: Shot(TEXT("vybava")); break;
			case 10: At(3, FVector(1500, -900, 160), FVector(1300, 900, 140), 5.f); break;
			case 12: Shot(TEXT("vybava2")); break;
			case 13: At(3, FVector(150, 100, 140), FVector(150, -460, 140), -5.f); break;
			case 15: Shot(TEXT("prijimac")); break;
			case 16: At(3, FVector(1319 + 260, -150, 160), FVector(1319, 0, 250), -8.f); break;
			case 18: Shot(TEXT("holomapa")); break;
			case 19: if (ALunarVault* V = ALunarVault::Get(W)) { V->bTest = true; } GEngine->Exec(W, TEXT("lunar.vault bookpos")); GEngine->Exec(W, TEXT("lunar.vault book")); break;
			case 20: Shot(TEXT("kodex_open")); break;
			case 26: Shot(TEXT("prastary")); break;
			case 27: GEngine->Exec(W, TEXT("quit")); W->GetTimerManager().ClearTimer(H1); break;
			default: break;
			}
		}), 1.f, true);
	}));

// lunar.looktest: srovnání retro filtru KRONIKA (styl Queen's Domain) zapnuto / vypnuto na 4 místech, snímky look_*.png
static FAutoConsoleCommandWithWorld GLookTest(TEXT("lunar.looktest"), TEXT("Retro filter on/off comparison shots"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* W)
	{
		static FTimerHandle H1; static int32 N = 0; N = 0;
		W->GetTimerManager().SetTimer(H1, FTimerDelegate::CreateLambda([W]()
		{
			++N;
			APlayerController* PC = W->GetFirstPlayerController();
			AMyProjectCharacter* Me = PC ? Cast<AMyProjectCharacter>(PC->GetPawn()) : nullptr;
			const ALunarPlanet* Pl = TActorIterator<ALunarPlanet>(W) ? *TActorIterator<ALunarPlanet>(W) : nullptr;
			if (!Me || !Pl) { return; }
			static const TCHAR* Names[6] = { TEXT("hala"), TEXT("vybava"), TEXT("den"), TEXT("noc"), TEXT("halastrop"), TEXT("dlazba") };
			auto Retro = [&](bool bOn) { LunarSettings::Get().bRetro = bOn; LunarSettings::Get().Retro = 3; LunarSettings::Apply(W); };
			auto At = [&](int32 K, const FVector& Loc, const FVector& Look, float Pitch)
			{
				for (ALunarStation* St : TActorRange<ALunarStation>(W))
				{
					if (St->Kind != K) { continue; }
					const FVector A = St->GetActorTransform().TransformPosition(Loc), L = St->GetActorTransform().TransformPosition(Look);
					Me->SetActorLocation(A, false, nullptr, ETeleportType::TeleportPhysics);
					FVector F = L - A; F.Z = 0.f; Me->SetActorRotation(F.Rotation()); Me->PlanetLookDown(Pitch); Me->GetCharacterMovement()->StopMovementImmediately();
					break;
				}
			};
			const int32 Loc = (N - 2) / 6, Step = (N - 2) % 6;
			if (N < 2) { return; }
			if (Loc >= 6) { GEngine->Exec(W, TEXT("quit")); W->GetTimerManager().ClearTimer(H1); return; }
			if (Step == 0)
			{
				Retro(true);
				if (Loc == 0) { At(0, FVector(380, 0, 110), FVector(0, 0, 150), 6.f); }
				if (Loc == 1) { At(3, FVector(1900, 100, 160), FVector(2878, 50, 140), 6.f); }
				if (Loc == 4) { GEngine->Exec(W, TEXT("lunar.day")); At(3, FVector(150, 420, 170), FVector(-420, -180, 300), -12.f); }
				if (Loc == 5) { GEngine->Exec(W, TEXT("lunar.cleanall")); At(3, FVector(0, 1210, 170), FVector(300, 2060, 0), 35.f); }  // plošina před komorou
				if (Loc == 2 || Loc == 3)
				{
					if (Loc == 3) { GEngine->Exec(W, TEXT("lunar.night")); }
					Me->SetActorLocationAndRotation(Pl->PoleTop() + FVector(0, 3600, 120), FRotator(0, Loc == 2 ? -90.f : 60.f, 0), false, nullptr, ETeleportType::TeleportPhysics);
					Me->GetCharacterMovement()->StopMovementImmediately(); Me->PlanetLookDown(Loc == 2 ? 4.f : 2.f);
				}
			}
			if (Step == 3 && Loc == 5) { const FVector Lp = Me->GetActorLocation() - Pl->PoleTop(); UE_LOG(LogTemp, Display, TEXT("Lunar: looktest pad=%d local=(%.0f,%.0f,%.0f)"), Pl->IsOnPad(Me->GetActorLocation()) ? 1 : 0, Lp.X, Lp.Y, Lp.Z); }
			if (Step == 3) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Screenshots/look_%d_%s_on.png"), Loc, Names[Loc]), true, false); }
			if (Step == 4) { Retro(false); }
			if (Step == 5) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Screenshots/look_%d_%s_off.png"), Loc, Names[Loc]), true, false); }
		}), 1.f, true);
	}));

// lunar.layoutdump: obrysy všeho uvnitř základny do logu (plán interiéru, Tools/plot_layout.py)
static FAutoConsoleCommandWithWorld GLayoutDump(TEXT("lunar.layoutdump"), TEXT("Dump base interior layout"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* W0)
	{
		static FTimerHandle H; TWeakObjectPtr<UWorld> WW = W0;
		W0->GetTimerManager().SetTimer(H, FTimerDelegate::CreateLambda([WW]() { UWorld* W = WW.Get(); if (!W) { return; }   // až po vzniku základny (příkaz z -ExecCmds běží hned)
		const ALunarPlanet* Pl = TActorIterator<ALunarPlanet>(W) ? *TActorIterator<ALunarPlanet>(W) : nullptr;
		if (!Pl) { return; }
		for (TActorIterator<AActor> It(W); It; ++It)
		{
			TArray<UPrimitiveComponent*> Cs; It->GetComponents<UPrimitiveComponent>(Cs);
			for (UPrimitiveComponent* C : Cs)
			{
				if (!C->IsRegistered() || !C->IsVisible() || C->bHiddenInGame) { continue; }
				const FVector L = C->Bounds.Origin - Pl->PoleTop();
				if (!LunarBase::Inside(L.X, L.Y, 200.0) || L.Z > 700.0 || L.Z < -50.0 || C->Bounds.BoxExtent.X > 1500.0) { continue; }
				const UStaticMeshComponent* Sm = Cast<UStaticMeshComponent>(C);
				UE_LOG(LogTemp, Display, TEXT("LAYOUT|%s|%s|%.0f|%.0f|%.0f|%.0f|%.0f|%.0f|%s"), *It->GetClass()->GetName(), *C->GetName(), L.X, L.Y, L.Z, C->Bounds.BoxExtent.X, C->Bounds.BoxExtent.Y, C->Bounds.BoxExtent.Z, Sm && Sm->GetStaticMesh() ? *Sm->GetStaticMesh()->GetName() : TEXT("-"));
			}
		}
		if (FApp::IsUnattended()) { FPlatformMisc::RequestExit(false); }
		}), 8.f, false);
	}));

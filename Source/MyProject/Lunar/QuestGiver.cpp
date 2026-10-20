#include "Lunar/QuestGiver.h"
#include "Lunar/LunarVisual.h"
#include "Lunar/DustZone.h"
#include "Lunar/LunarEconomySubsystem.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	enum class EGoal : uint8 { Deliver, Dig, Days };
	struct FQuest { const TCHAR* Id; const TCHAR* Name; EGoal Goal; int32 Target; double Reward; FLinearColor Color; const TCHAR* Locked; const TCHAR* Intro; const TCHAR* Progress; const TCHAR* Done; const TCHAR* After; };
	// ponytail: three quests in code, all "count something since you accepted". Move to settings/data assets when there are more.
	const FQuest Quests[] = {
		{ TEXT("net"), TEXT("Pavel (Netlink)"), EGoal::Deliver, 400, 250.0, FLinearColor(0.1f, 0.6f, 1.f),
		  TEXT(""),
		  TEXT("Pavel: Tady Netlink. Doru\u010d do depa 400 prachu a po\u0161lu ti 250 kredit\u016f."),
		  TEXT("Pavel: Zat\u00edm doru\u010deno #1 z #2 prachu. Prod\u00e1vej v depu (F)."),
		  TEXT("Pavel: Skv\u011bl\u00e9, 250 kredit\u016f je tv\u00fdch. Pr\u00fd na kraji pole le\u017e\u00ed astronaut, zkus ho naj\u00edt."),
		  TEXT("Pavel: Hlas se, kdyby n\u011bco.") },
		{ TEXT("ghost"), TEXT("Duch astronauta"), EGoal::Dig, 20000, 500.0, FLinearColor(0.85f, 0.88f, 0.95f),
		  TEXT("Duch: ...\u0161um... Nejd\u0159\u00edv vy\u0159i\u010f v\u011bci s Pavlem..."),
		  TEXT("Duch: To jsem j\u00e1, tv\u016fj kolega. Dve\u0159e lodi se zasekly pod prachem. Vyvrtej 20000 kosti\u010dek (Q, vrta\u010dka v obchod\u011b)."),
		  TEXT("Duch: Vyvrt\u00e1no #1 z #2 kosti\u010dek. Dr\u017e Q."),
		  TEXT("Duch: Dve\u0159e povolily. Z trezoru lodi m\u00e1\u0161 500 kredit\u016f. D\u011bkuju ti."),
		  TEXT("Duch: Kone\u010dn\u011b klid...") },
		{ TEXT("alien"), TEXT("Hodn\u00fd mimozem\u0161\u0165an"), EGoal::Days, 2, 1000.0, FLinearColor(0.3f, 0.95f, 0.4f),
		  TEXT("Mimozem\u0161\u0165an: Bzz... zat\u00edm nemluv\u00edm, pomoz nejd\u0159\u00edv astronautovi."),
		  TEXT("Mimozem\u0161\u0165an: Tv\u00e9 pole je sladk\u00e9. P\u0159e\u017eij 2 noci a d\u00e1m ti 1000 kredit\u016f."),
		  TEXT("Mimozem\u0161\u0165an: P\u0159e\u017eito #1 z #2 noc\u00ed. Bra\u0148 z\u00e1kladnu."),
		  TEXT("Mimozem\u0161\u0165an: Obst\u00e1l jsi. 1000 kredit\u016f. Mimozemsk\u00e9 sou\u010d\u00e1stky ti d\u00e1m p\u0159\u00ed\u0161t\u011b."),
		  TEXT("Mimozem\u0161\u0165an: Bzz, p\u0159\u00edtel.") },
	};
	int32 Raw(ULunarEconomySubsystem* Eco, EGoal G)
	{
		return G == EGoal::Deliver ? static_cast<int32>(Eco->GetDeliveredDust()) : G == EGoal::Dig ? Eco->GetLevel(FName(TEXT("stat_dug"))) : Eco->GetDay();
	}
}

AQuestGiver::AQuestGiver()
{
	PrimaryActorTick.bCanEverTick = true;
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	RootComponent = Body;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (Cube.Succeeded()) { Body->SetStaticMesh(Cube.Object); }
	Body->SetRelativeScale3D(FVector(0.6, 0.6, 1.8)); // placeholder person; replace with own model
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Label = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Label"));
	Label->SetupAttachment(Body);
	Label->SetRelativeLocation(FVector(0, 0, 70)); // ponytail: relative to the scaled body (about 1.3 m over the head)
	Label->SetRelativeScale3D(FVector(1.0 / 0.6, 1.0 / 0.6, 1.0 / 1.8));
	Label->SetHorizontalAlignment(EHTA_Center);
	Label->SetWorldSize(34.f);
}

void AQuestGiver::BeginPlay()
{
	Super::BeginPlay();
	const FQuest& Q = Quests[FMath::Clamp(QuestIndex, 0, 2)];
	LunarVisual::Tint(Body, Q.Color);
	Label->SetText(FText::FromString(Q.Name));
	Label->SetTextRenderColor(Q.Color.ToFColor(true));
}

void AQuestGiver::Tick(float Dt)
{
	Super::Tick(Dt);
	if (const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0))
	{
		FRotator R = (Cam->GetCameraLocation() - Label->GetComponentLocation()).Rotation();
		R.Pitch = 0.f; R.Roll = 0.f;
		Label->SetWorldRotation(R); // the label always faces the player
	}
}

void AQuestGiver::Talk(ULunarEconomySubsystem* Eco)
{
	if (!Eco) { return; }
	const int32 Idx = FMath::Clamp(QuestIndex, 0, 2);
	const FQuest& Q = Quests[Idx];
	const TCHAR* Voices[] = { TEXT("blip_pavel"), TEXT("blip_ghost"), TEXT("blip_alien") };
	auto Say = [Eco, Idx, &Voices](const FString& S) { Eco->ShowMessage(FText::FromString(S), 9.f, FName(Voices[Idx])); };
	const FName Key(*FString::Printf(TEXT("q_%s"), Q.Id)), Base(*FString::Printf(TEXT("qb_%s"), Q.Id));
	if (Idx > 0 && Eco->GetLevel(FName(*FString::Printf(TEXT("q_%s"), Quests[Idx - 1].Id))) < 2) { Say(Q.Locked); return; }
	const int32 State = Eco->GetLevel(Key);
	if (State == 0)
	{
		Eco->SetLevel(Key, 1);
		Eco->SetLevel(Base, Raw(Eco, Q.Goal));
		Say(Q.Intro);
		OnQuestEvent(0);
	}
	else if (State == 1)
	{
		const int32 Cur = Raw(Eco, Q.Goal) - Eco->GetLevel(Base);
		if (Cur >= Q.Target)
		{
			Eco->AddCredits(Q.Reward);
			Eco->SetLevel(Key, 2);
			Say(Q.Done);
			OnQuestEvent(1);
		}
		else { Say(FString(Q.Progress).Replace(TEXT("#1"), *FString::FromInt(Cur)).Replace(TEXT("#2"), *FString::FromInt(Q.Target))); }
	}
	else { Say(Q.After); }
}
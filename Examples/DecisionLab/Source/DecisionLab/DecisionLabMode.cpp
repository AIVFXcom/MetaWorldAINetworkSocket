// Copyright 2026 AIVFX INC. All rights reserved.
#include "DecisionLabMode.h"
#include "MWDecisionComponent.h"
#include "BTTask_MWExternalDecision.h"
#include "AIController.h"
#include "BehaviorTree/BehaviorTree.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BehaviorTree/BlackboardData.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Name.h"
#include "BehaviorTree/Composites/BTComposite_Sequence.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/DefaultPawn.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace Lab
{
    const FName Key(TEXT("Decision"));
    struct FScene { bool Rain; bool Combat; const TCHAR* Expected; };
    constexpr FScene Scenes[] = {
        {false, false, TEXT("Patrol")}, {true, false, TEXT("SeekShelter")},
        {false, true, TEXT("TakeCover")}, {true, true, TEXT("TakeCover")}
    };
}

ADecisionLabMode::ADecisionLabMode()
{
    PrimaryActorTick.bCanEverTick = true;
}

void ADecisionLabMode::BeginPlay()
{
    Super::BeginPlay();
    AAIController* Controller = GetWorld()->SpawnActor<AAIController>();
    ADefaultPawn* Pawn = GetWorld()->SpawnActor<ADefaultPawn>(FVector(500,0,0), FRotator::ZeroRotator);
    if (!Controller || !Pawn) { Finish(false); return; }
    Controller->Possess(Pawn);
    Signal = Pawn;
    Socket = NewObject<UMWDecisionComponent>(Pawn);
    Socket->RegisterComponent();
    Tree = NewObject<UBehaviorTree>(this);
    UBlackboardData* Schema = NewObject<UBlackboardData>(Tree);
    FBlackboardEntry Entry;
    Entry.EntryName = Lab::Key;
    Entry.KeyType = NewObject<UBlackboardKeyType_Name>(Schema);
    Schema->Keys.Add(Entry);
    UBlackboardComponent* Instance = nullptr;
    if (!Controller->UseBlackboard(Schema, Instance)) { Finish(false); return; }
    Board = Instance;
    Tree->BlackboardAsset = Schema;
    UBTComposite_Sequence* Root = NewObject<UBTComposite_Sequence>(Tree);
    Tree->RootNode = Root;
    UBTTask_MWExternalDecision* Task = NewObject<UBTTask_MWExternalDecision>(Tree);
    Task->SetOutputKey(Lab::Key);
    Root->Children.AddDefaulted_GetRef().ChildTask = Task;
    Runner = NewObject<UBehaviorTreeComponent>(Controller);
    Runner->RegisterComponent();
    Runner->CacheBlackboardComponent(Board);
}

void ADecisionLabMode::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (bFinished || !Runner) return;
    const Lab::FScene& Scene = Lab::Scenes[Index % UE_ARRAY_COUNT(Lab::Scenes)];
    const bool TCP = Index >= static_cast<int32>(UE_ARRAY_COUNT(Lab::Scenes));
    if (!bWaiting)
    {
        Signal->Tags.Remove(TEXT("MW.Rain"));
        Signal->Tags.Remove(TEXT("MW.Combat"));
        if (Scene.Rain) Signal->Tags.Add(TEXT("MW.Rain"));
        if (Scene.Combat) Signal->Tags.Add(TEXT("MW.Combat"));
        Socket->Transport = TCP ? EMWAITransport::TCP : EMWAITransport::WebSocket;
        Board->ClearValue(Lab::Key);
        Started = FPlatformTime::Seconds();
        Runner->StartTree(*Tree, EBTExecutionMode::SingleRun);
        bWaiting = true;
        return;
    }
    const double Elapsed = FPlatformTime::Seconds()-Started;
    if (Elapsed < 12 && (Runner->IsRunning() || Socket->IsPending())) return;
    const FName Answer = Board->GetValueAsName(Lab::Key);
    const FString Report = FString::Printf(TEXT("%s rain=%d combat=%d blackboard=%s %.0fms %s"),
        TCP ? TEXT("TCP") : TEXT("WS"), Scene.Rain, Scene.Combat, *Answer.ToString(),
        Elapsed * 1000, *Socket->LastError);
    UE_LOG(LogTemp, Display, TEXT("MWLAB %s"), *Report);
    if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 60, FColor::Cyan, Report);
    if (Answer != FName(Scene.Expected) || Elapsed >= 12) { Finish(false); return; }
    bWaiting = false;
    if (++Index == 2*static_cast<int32>(UE_ARRAY_COUNT(Lab::Scenes))) Finish(true);
}

void ADecisionLabMode::Finish(bool Passed)
{
    bFinished = true;
    UE_LOG(LogTemp, Display, TEXT("MWLAB %s"), Passed ? TEXT("PASS") : TEXT("FAIL"));
    if (FParse::Param(FCommandLine::Get(), TEXT("MWLabExit")))
        FPlatformMisc::RequestExitWithStatus(false, Passed ? 0 : 1);
}

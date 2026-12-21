// Copyright 2026 AIVFX INC. All rights reserved.
#include "BTTask_MWExternalDecision.h"
#include "MWDecisionComponent.h"
#include "AIController.h"
#include "GameFramework/Pawn.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Name.h"

UBTTask_MWExternalDecision::UBTTask_MWExternalDecision(const FObjectInitializer& Init) : Super(Init)
{
    NodeName = TEXT("Meta World - Ask External AI");
    bCreateNodeInstance = true;
    bNotifyTick = true;
    BlackboardKey.AddNameFilter(this, GET_MEMBER_NAME_CHECKED(UBTTask_MWExternalDecision, BlackboardKey));
}

EBTNodeResult::Type UBTTask_MWExternalDecision::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8*)
{
    UBlackboardComponent* Board = OwnerComp.GetBlackboardComponent();
    AAIController* AI = OwnerComp.GetAIOwner();
    const FName Key = GetSelectedBlackboardKey();
    if (!Board || Key.IsNone() || Board->GetKeyType(Board->GetKeyID(Key)) != UBlackboardKeyType_Name::StaticClass())
        return EBTNodeResult::Failed;

    Board->ClearValue(Key);
    if (!AI) return EBTNodeResult::Failed;
    UMWDecisionComponent* Socket = AI->GetPawn() ? AI->GetPawn()->FindComponentByClass<UMWDecisionComponent>() : nullptr;
    if (!Socket) Socket = AI->FindComponentByClass<UMWDecisionComponent>();
    if (!Socket || !Socket->RequestDecision()) return EBTNodeResult::Failed;
    Active = Socket;
    RequestGeneration = Socket->GetGeneration();
    return EBTNodeResult::InProgress;
}

void UBTTask_MWExternalDecision::TickTask(UBehaviorTreeComponent& OwnerComp, uint8*, float)
{
    UMWDecisionComponent* Socket = Active.Get();
    if (!Socket || Socket->GetGeneration() != RequestGeneration)
    {
        Active.Reset();
        FinishLatentTask(OwnerComp, EBTNodeResult::Failed);
        return;
    }
    if (Socket->IsPending()) return;
    Active.Reset();
    UBlackboardComponent* Board = OwnerComp.GetBlackboardComponent();
    if (!Board || Socket->LastAction.IsNone())
    {
        FinishLatentTask(OwnerComp, EBTNodeResult::Failed);
        return;
    }
    Board->SetValueAsName(GetSelectedBlackboardKey(), Socket->LastAction);
    FinishLatentTask(OwnerComp, EBTNodeResult::Succeeded);
}

EBTNodeResult::Type UBTTask_MWExternalDecision::AbortTask(UBehaviorTreeComponent&, uint8*)
{
    if (Active.IsValid() && Active->GetGeneration() == RequestGeneration && Active->IsPending())
        Active->CancelDecision();
    Active.Reset();
    return EBTNodeResult::Aborted;
}

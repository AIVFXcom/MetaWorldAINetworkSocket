// Copyright 2026 AIVFX INC. All rights reserved.
#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/Tasks/BTTask_BlackboardBase.h"
#include "BTTask_MWExternalDecision.generated.h"

class UMWDecisionComponent;

/** Writes a validated Name to the selected Blackboard key. Errors fail the task. */
UCLASS(meta=(DisplayName="Meta World - Ask External AI"))
class METAWORLDAINETWORKSOCKET_API UBTTask_MWExternalDecision : public UBTTask_BlackboardBase
{
    GENERATED_BODY()
public:
    UBTTask_MWExternalDecision(const FObjectInitializer& Init);
    void SetOutputKey(FName Name) { BlackboardKey.SelectedKeyName = Name; }
protected:
    virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* Memory) override;
    virtual EBTNodeResult::Type AbortTask(UBehaviorTreeComponent& OwnerComp, uint8* Memory) override;
    virtual void TickTask(UBehaviorTreeComponent& OwnerComp, uint8* Memory, float DeltaSeconds) override;
private:
    TWeakObjectPtr<UMWDecisionComponent> Active;
    uint64 RequestGeneration = 0;
};

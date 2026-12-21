// Copyright 2026 AIVFX INC. All rights reserved.
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "DecisionLabMode.generated.h"

class UMWDecisionComponent;
class UBehaviorTree;
class UBehaviorTreeComponent;
class UBlackboardComponent;

UCLASS()
class ADecisionLabMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    ADecisionLabMode();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
private:
    UPROPERTY() TObjectPtr<UMWDecisionComponent> Socket;
    UPROPERTY() TObjectPtr<UBehaviorTree> Tree;
    UPROPERTY() TObjectPtr<UBehaviorTreeComponent> Runner;
    UPROPERTY() TObjectPtr<UBlackboardComponent> Board;
    UPROPERTY() TObjectPtr<AActor> Signal;
    int32 Index = 0;
    bool bWaiting = false;
    bool bFinished = false;
    double Started = 0;
    void Finish(bool Passed);
};

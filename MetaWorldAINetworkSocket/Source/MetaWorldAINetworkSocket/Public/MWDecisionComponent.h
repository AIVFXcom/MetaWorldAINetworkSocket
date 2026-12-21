// Copyright 2026 AIVFX INC. All rights reserved.
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "MWDecisionComponent.generated.h"

class IWebSocket;
class FSocket;

UENUM(BlueprintType)
enum class EMWAITransport : uint8
{
    WebSocket, TCP
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FMWDecisionResult, FName, Action, FString, Error);

/** One nonblocking request at a time. Attach to a controlled pawn or AI controller. */
UCLASS(ClassGroup=(AI), meta=(BlueprintSpawnableComponent, DisplayName="Meta World AI Network Socket"))
class METAWORLDAINETWORKSOCKET_API UMWDecisionComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UMWDecisionComponent();

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI Socket")
    EMWAITransport Transport = EMWAITransport::WebSocket;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI Socket")
    FString WebSocketURL = TEXT("ws://127.0.0.1:18187");

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI Socket")
    FString TcpAddress = TEXT("127.0.0.1");

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI Socket", meta=(ClampMin="1", ClampMax="65535"))
    int32 TcpPort = 18188;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI Socket", meta=(ClampMin="0.1", ClampMax="60"))
    float TimeoutSeconds = 8.f;

    /** Scan active level actors tagged MW.Rain or MW.Combat at decision time. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI Socket|Observation")
    bool bObserveTags = true;

    /** Centimeters from the controlled pawn. Zero makes combat global. Rain is global. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI Socket|Observation", meta=(ClampMin="0"))
    float CombatRadius = 3000.f;

    /** Optional short state description. Never include keys or personal data. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI Socket|Observation")
    FString Context;

    /** Only these names can enter the Blackboard. Keep in sync with the external service. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI Socket")
    TArray<FName> AllowedActions;

    UPROPERTY(BlueprintAssignable, Category="AI Socket")
    FMWDecisionResult OnDecision;

    UPROPERTY(BlueprintReadOnly, Category="AI Socket")
    FName LastAction;

    UPROPERTY(BlueprintReadOnly, Category="AI Socket")
    FString LastError;

    UFUNCTION(BlueprintCallable, Category="AI Socket")
    void SetEnvironment(bool Raining, bool Combat);

    UFUNCTION(BlueprintCallable, Category="AI Socket")
    void ObserveEnvironment(bool& Raining, bool& Combat) const;

    /** True means a request started. OnDecision fires later, with None on failure. */
    UFUNCTION(BlueprintCallable, Category="AI Socket")
    bool RequestDecision();

    UFUNCTION(BlueprintCallable, Category="AI Socket")
    void CancelDecision();

    UFUNCTION(BlueprintPure, Category="AI Socket")
    bool IsPending() const { return bPending; }

    uint64 GetGeneration() const { return Generation; }

    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* Tick) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void OnUnregister() override;

private:
    bool bRainSignal = false;
    bool bCombatSignal = false;
    bool bPending = false;
    uint64 Generation = 0;
    double Deadline = 0;
    FString RequestId;
    TArray<FName> Choices;
    TSharedPtr<IWebSocket> Web;
    FSocket* Tcp = nullptr;
    TArray<uint8> Outgoing;
    TArray<uint8> Incoming;
    int32 Sent = 0;
    FString WebReply;
    FString WebError;
    bool bReceived = false;
    void PollTcp();
    void CloseTransport();
    void Parse(const FString& Text);
    void Complete(FName Action, FString Error);
};

// Copyright 2026 AIVFX INC. All rights reserved.
#include "MWDecisionComponent.h"
#include "AIController.h"
#include "GameFramework/Pawn.h"
#include "EngineUtils.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"
#include "Policies/CondensedJsonPrintPolicy.h"
#include "IWebSocket.h"
#include "WebSocketsModule.h"
#include "IPAddress.h"
#include "SocketSubsystem.h"
#include "Sockets.h"

namespace MWNetwork
{
    constexpr int32 MaxBytes = 8192;
    static bool ValidName(const FString& S)
    {
        if (S.IsEmpty() || S.Len() > 48) return false;
        for (TCHAR C : S)
            if (!(FChar::IsAlnum(C) || C == '_' || C == '-')) return false;
        return true;
    }
}

UMWDecisionComponent::UMWDecisionComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = false;
    AllowedActions = { TEXT("Patrol"), TEXT("SeekShelter"), TEXT("TakeCover") };
}

void UMWDecisionComponent::SetEnvironment(bool Raining, bool Combat)
{
    bRainSignal = Raining;
    bCombatSignal = Combat;
}

void UMWDecisionComponent::ObserveEnvironment(bool& Raining, bool& Combat) const
{
    Raining = bRainSignal;
    Combat = bCombatSignal;
    if (!bObserveTags || !GetWorld() || !GetOwner()) return;
    const AAIController* Controller = Cast<AAIController>(GetOwner());
    const AActor* Subject = Controller && Controller->GetPawn() ? Controller->GetPawn() : GetOwner();
    const FVector Origin = Subject->GetActorLocation();
    static const FName RainTag(TEXT("MW.Rain"));
    static const FName BattleTag(TEXT("MW.Combat"));
    for (TActorIterator<AActor> It(GetWorld()); It && !(Raining && Combat); ++It)
    {
        Raining |= It->ActorHasTag(RainTag);
        if (It->ActorHasTag(BattleTag) && (CombatRadius <= 0.f ||
            FVector::DistSquared(Origin, It->GetActorLocation()) <= FMath::Square(CombatRadius)))
            Combat = true;
    }
}

bool UMWDecisionComponent::RequestDecision()
{
    if (bPending) return false;
    ++Generation;
    LastAction = NAME_None;
    LastError.Reset();
    auto Reject = [this](const TCHAR* Why) { LastError = Why; CloseTransport(); return false; };
    if (!IsRegistered() || !GetWorld() || !GetOwner()) return Reject(TEXT("No active world"));
    if (AllowedActions.Num() < 1 || AllowedActions.Num() > 16 || Context.Len() > 256)
        return Reject(TEXT("Invalid action count or context length"));
    TArray<TSharedPtr<FJsonValue>> Names;
    Choices = AllowedActions;
    for (FName Name : Choices)
    {
        if (Name.IsNone() || !MWNetwork::ValidName(Name.ToString())) return Reject(TEXT("Invalid action name"));
        Names.Add(MakeShared<FJsonValueString>(Name.ToString()));
    }
    bool Rain = false, Combat = false;
    ObserveEnvironment(Rain, Combat);
    RequestId = FGuid::NewGuid().ToString(EGuidFormats::Digits);
    const auto Data = MakeShared<FJsonObject>();
    Data->SetNumberField(TEXT("version"), 1);
    Data->SetStringField(TEXT("id"), RequestId);
    Data->SetBoolField(TEXT("rain"), Rain);
    Data->SetBoolField(TEXT("combat"), Combat);
    Data->SetStringField(TEXT("context"), Context);
    Data->SetArrayField(TEXT("actions"), Names);
    FString Payload;
    auto Writer = TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Payload);
    if (!FJsonSerializer::Serialize(Data, Writer)) return Reject(TEXT("Cannot serialize state"));

    Deadline = FPlatformTime::Seconds() + FMath::Clamp(TimeoutSeconds, 0.1f, 60.f);
    if (Transport == EMWAITransport::WebSocket)
    {
#if WITH_WEBSOCKETS
        if (!(WebSocketURL.StartsWith(TEXT("ws://")) || WebSocketURL.StartsWith(TEXT("wss://"))))
            return Reject(TEXT("Expected ws:// or wss://"));
        Web = FWebSocketsModule::Get().CreateWebSocket(WebSocketURL);
        Web->SetTextMessageMemoryLimit(MWNetwork::MaxBytes);
        const uint64 Ticket = Generation;
        Web->OnConnected().AddWeakLambda(this, [this, Ticket, Payload]()
        {
            if (bPending && Generation == Ticket && Web) Web->Send(Payload);
        });
        Web->OnMessage().AddWeakLambda(this, [this, Ticket](const FString& Message)
        {
            if (bPending && Ticket == Generation && !bReceived)
            {
                bReceived = true;
                WebReply = Message;
            }
        });
        Web->OnConnectionError().AddWeakLambda(this, [this, Ticket](const FString&)
        {
            if (bPending && Ticket == Generation) WebError = TEXT("WebSocket connection failed");
        });
        Web->OnClosed().AddWeakLambda(this, [this, Ticket](int32, const FString&, bool)
        {
            if (bPending && Ticket == Generation) WebError = TEXT("WebSocket closed before reply");
        });
        bPending = true;
        Web->Connect();
#else
        return Reject(TEXT("WebSocket support unavailable"));
#endif
    }
    else
    {
        ISocketSubsystem* Net = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
        if (!Net || TcpPort < 1 || TcpPort > 65535) return Reject(TEXT("Invalid TCP endpoint"));
        auto Addr = Net->CreateInternetAddr();
        bool Valid = false;
        Addr->SetIp(*TcpAddress, Valid);
        Addr->SetPort(TcpPort);
        if (!Valid) return Reject(TEXT("TCP requires a numeric IP address"));
        Tcp = Net->CreateSocket(NAME_Stream, TEXT("Meta World AI"), Addr->GetProtocolType());
        if (!Tcp || !Tcp->SetNonBlocking(true)) return Reject(TEXT("TCP socket unavailable"));
        if (!Tcp->Connect(*Addr))
        {
            const ESocketErrors E = Net->GetLastErrorCode();
            if (E != SE_EWOULDBLOCK && E != SE_EINPROGRESS && E != SE_EALREADY)
                return Reject(TEXT("TCP connect failed"));
        }
        FTCHARToUTF8 Bytes(*Payload);
        Outgoing.Append(reinterpret_cast<const uint8*>(Bytes.Get()), Bytes.Length());
        Outgoing.Add('\n');
        bPending = true;
    }
    SetComponentTickEnabled(true);
    return true;
}

void UMWDecisionComponent::PollTcp()
{
    const ESocketConnectionState State = Tcp->GetConnectionState();
    if (State == SCS_ConnectionError) { Complete(NAME_None, TEXT("TCP connection failed")); return; }
    if (State != SCS_Connected) return;
    if (Sent < Outgoing.Num())
    {
        int32 Count = 0;
        if (!Tcp->Send(Outgoing.GetData()+Sent, Outgoing.Num()-Sent, Count))
        {
            if (ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM)->GetLastErrorCode() != SE_EWOULDBLOCK)
                Complete(NAME_None, TEXT("TCP send failed"));
            return;
        }
        Sent += Count;
        if (Sent < Outgoing.Num()) return;
    }
    uint8 Buffer[2048];
    int32 N = 0;
    if (!Tcp->Recv(Buffer, sizeof(Buffer), N))
    {
        if (ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM)->GetLastErrorCode() != SE_EWOULDBLOCK)
            Complete(NAME_None, TEXT("TCP read failed"));
        return;
    }
    for (int32 I = 0; I < N; ++I)
    {
        if (Buffer[I] == '\n')
        {
            if (!Incoming.Num()) { Complete(NAME_None, TEXT("Empty response")); return; }
            FUTF8ToTCHAR Text(reinterpret_cast<const ANSICHAR*>(Incoming.GetData()), Incoming.Num());
            Parse(FString(Text.Length(), Text.Get()));
            return;
        }
        if (Incoming.Num() >= MWNetwork::MaxBytes || Buffer[I] == 0)
        {
            Complete(NAME_None, TEXT("Invalid TCP frame")); return;
        }
        Incoming.Add(Buffer[I]);
    }
}

void UMWDecisionComponent::TickComponent(float Dt, ELevelTick Kind, FActorComponentTickFunction* Tick)
{
    Super::TickComponent(Dt, Kind, Tick);
    if (!bPending) return;
    if (FPlatformTime::Seconds() >= Deadline) { Complete(NAME_None, TEXT("Decision timed out")); return; }
    if (Tcp) { PollTcp(); return; }
    if (bReceived) { Parse(WebReply); return; }
    if (!WebError.IsEmpty()) Complete(NAME_None, WebError);
}

void UMWDecisionComponent::Parse(const FString& Text)
{
    TSharedPtr<FJsonObject> Obj;
    FString Id, Action;
    if (Text.Len() > MWNetwork::MaxBytes || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Obj)
        || !Obj || !Obj->TryGetStringField(TEXT("id"), Id) || Id != RequestId
        || !Obj->TryGetStringField(TEXT("action"), Action))
    {
        Complete(NAME_None, TEXT("Malformed or mismatched reply")); return;
    }
    for (FName Choice : Choices)
    {
        if (Choice.ToString().Equals(Action, ESearchCase::CaseSensitive))
        {
            Complete(Choice, FString()); return;
        }
    }
    Complete(NAME_None, TEXT("Decision not in action list"));
}

void UMWDecisionComponent::CloseTransport()
{
    bPending = false;
    SetComponentTickEnabled(false);
#if WITH_WEBSOCKETS
    if (Web)
    {
        Web->OnConnected().RemoveAll(this);
        Web->OnConnectionError().RemoveAll(this);
        Web->OnClosed().RemoveAll(this);
        Web->OnMessage().RemoveAll(this);
        Web->Close();
        Web.Reset();
    }
#endif
    if (Tcp)
    {
        Tcp->Close();
        ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM)->DestroySocket(Tcp);
        Tcp = nullptr;
    }
    Sent = 0;
    Outgoing.Reset();
    Incoming.Reset();
    WebReply.Reset();
    WebError.Reset();
    bReceived = false;
}

void UMWDecisionComponent::Complete(FName Action, FString Error)
{
    CloseTransport();
    LastAction = Action;
    LastError = Error;
    OnDecision.Broadcast(Action, Error);
}

void UMWDecisionComponent::CancelDecision()
{
    if (!bPending) return;
    ++Generation;
    CloseTransport();
    LastAction = NAME_None;
    LastError = TEXT("Cancelled");
}

void UMWDecisionComponent::EndPlay(const EEndPlayReason::Type Reason)
{
    CancelDecision();
    Super::EndPlay(Reason);
}

void UMWDecisionComponent::OnUnregister()
{
    CancelDecision();
    Super::OnUnregister();
}

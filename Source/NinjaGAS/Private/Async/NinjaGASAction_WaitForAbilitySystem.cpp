// Ninja Bear Studio Inc. 2024, all rights reserved.
#include "Async/NinjaGASAction_WaitForAbilitySystem.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "TimerManager.h"
#include "UnrealEngine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerState.h"
#include "UObject/Package.h"

UNinjaGASAction_WaitForAbilitySystem* UNinjaGASAction_WaitForAbilitySystem::CreateAction(AActor* AbilityOwner, const float CheckInterval, const float MaxWait)
{
	UWorld* World = GEngine->GetWorldFromContextObject(AbilityOwner, EGetWorldErrorMode::ReturnNull);
	if (!IsValid(World))
	{
		return nullptr;
	}

	if (!IsValid(AbilityOwner))
	{
		return nullptr;
	}

	UNinjaGASAction_WaitForAbilitySystem* NewAction = NewObject<UNinjaGASAction_WaitForAbilitySystem>(GetTransientPackage(), StaticClass());
	NewAction->AbilityOwnerPtr = AbilityOwner;	
	NewAction->SetWorld(World);
	NewAction->SetTimerParameters(CheckInterval, MaxWait);
	NewAction->RegisterWithGameInstance(World->GetGameInstance());
	return NewAction;
}

UWorld* UNinjaGASAction_WaitForAbilitySystem::GetWorld() const
{
	return WorldPtr.Get();
}

void UNinjaGASAction_WaitForAbilitySystem::Activate()
{
	if (bFinished)
	{
		return;
	}

	const AActor* AbilityOwner = GetAbilityOwner();
	const UWorld* World = GetWorld();
	
	if (!IsValid(AbilityOwner) || !IsValid(World))
	{
		Cancel();
		return;
	}

	if (!bStarted)
	{
		bStarted = true;
		StartTime = World->GetTimeSeconds();
	}

	const UAbilitySystemComponent* AbilityComponent = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(AbilityOwner);
	const AActor* Avatar = IsValid(AbilityComponent) ? AbilityComponent->GetAvatarActor() : nullptr;
	if (IsValid(Avatar) && !Avatar->IsA<APlayerState>())
	{
		bFinished = true;
		OnCompleted.Broadcast();
		FinishWaiting();
	}
	else if (World->GetTimeSeconds() - StartTime >= MaxWait)
	{
		bFinished = true;
		OnTimedOut.Broadcast();
		FinishWaiting();
	}
	else if (!LookupHandle.IsValid())
	{
		World->GetTimerManager().SetTimer(LookupHandle, this, &ThisClass::Activate, CheckInterval, true);
	}
}

void UNinjaGASAction_WaitForAbilitySystem::Cancel()
{
	if (bFinished)
	{
		return;
	}

	bFinished = true;
	OnCancelled.Broadcast();
	FinishWaiting();
}

void UNinjaGASAction_WaitForAbilitySystem::FinishWaiting()
{
	const UWorld* World = GetWorld();
	if (IsValid(World) && LookupHandle.IsValid())
	{
		World->GetTimerManager().ClearTimer(LookupHandle);
	}
	
	LookupHandle.Invalidate();
	SetReadyToDestroy();
}

AActor* UNinjaGASAction_WaitForAbilitySystem::GetAbilityOwner() const
{
	return AbilityOwnerPtr.IsValid() ? AbilityOwnerPtr.Get() : nullptr;
}

void UNinjaGASAction_WaitForAbilitySystem::SetWorld(UWorld* World)
{
	WorldPtr = World;
}

void UNinjaGASAction_WaitForAbilitySystem::SetTimerParameters(const float InCheckInterval, const float InMaxWait)
{
	CheckInterval = FMath::Max(InCheckInterval, 0.01f);
	MaxWait = FMath::Max(InMaxWait, 0.f);
}

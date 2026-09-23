// Ninja Bear Studio Inc. 2024, all rights reserved.
#include "AI/BehaviorTree/BTService_SelectGameplayAbility.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "AIController.h"
#include "Abilities/GameplayAbility.h"
#include "BehaviorTree/BlackboardComponent.h"

UBTService_SelectGameplayAbility::UBTService_SelectGameplayAbility(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	NodeName = "Select Gameplay Ability";
	bNotifyTick = false;
	bNotifyBecomeRelevant = true;

	const TSubclassOf<UGameplayAbility> GameplayAbilityClass = UGameplayAbility::StaticClass();
	AbilityClassKey.AddClassFilter(this, GET_MEMBER_NAME_CHECKED(ThisClass, AbilityClassKey), GameplayAbilityClass);
}

void UBTService_SelectGameplayAbility::InitializeFromAsset(UBehaviorTree& Asset)
{
	Super::InitializeFromAsset(Asset);

	const UBlackboardData* BBAsset = GetBlackboardAsset();
	if (ensure(BBAsset))
	{
		AbilityClassKey.ResolveSelectedKey(*BBAsset);
	}	
}

void UBTService_SelectGameplayAbility::OnBecomeRelevant(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	Super::OnBecomeRelevant(OwnerComp, NodeMemory);
	UBlackboardComponent* MyBlackboard = OwnerComp.GetBlackboardComponent();
	if (!IsValid(MyBlackboard))
	{
		return;
	}

	TArray<TSubclassOf<UGameplayAbility>> AvailableAbilities;
	for (const TSubclassOf<UGameplayAbility>& AbilityClass : Abilities)
	{
		if (CanBeActivated(OwnerComp, AbilityClass))
		{
			AvailableAbilities.Add(AbilityClass);
		}
	}

	if (AvailableAbilities.IsEmpty())
	{
		MyBlackboard->ClearValue(AbilityClassKey.GetSelectedKeyID());
		return;
	}

	const TSubclassOf<UGameplayAbility> AbilityClass = AvailableAbilities[FMath::RandRange(0, AvailableAbilities.Num() - 1)];
	MyBlackboard->SetValueAsClass(AbilityClassKey.SelectedKeyName, AbilityClass);	
}

bool UBTService_SelectGameplayAbility::CanBeActivated(const UBehaviorTreeComponent& OwnerComp, const TSubclassOf<UGameplayAbility>& AbilityClass)
{
	const AAIController* BotController = OwnerComp.GetAIOwner();
	const UAbilitySystemComponent* AbilityComponent = IsValid(BotController)
		? UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(BotController->GetPawn()) : nullptr;
	if (!IsValid(AbilityComponent))
	{
		return false;
	}

	const FGameplayAbilitySpec* Spec = AbilityComponent->FindAbilitySpecFromClass(AbilityClass);
	if (!Spec)
	{
		return false;
	}

	const FGameplayAbilityActorInfo* ActorInfo = AbilityComponent->AbilityActorInfo.Get();
	const UGameplayAbility* Ability = Spec->GetPrimaryInstance() ? Spec->GetPrimaryInstance() : Spec->Ability.Get();
	return Ability && ActorInfo && Ability->CanActivateAbility(Spec->Handle, ActorInfo);
}

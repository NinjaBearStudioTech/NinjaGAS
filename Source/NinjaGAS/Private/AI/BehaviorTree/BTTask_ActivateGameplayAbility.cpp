// Ninja Bear Studio Inc. 2024, all rights reserved.
#include "AI/BehaviorTree/BTTask_ActivateGameplayAbility.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "AIController.h"
#include "Abilities/GameplayAbility.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Class.h"
#include "Runtime/Launch/Resources/Version.h"

UBTTask_ActivateGameplayAbility::UBTTask_ActivateGameplayAbility()
{
    NodeName = "Activate Gameplay Ability";
	bNotifyTick = false;
	bNotifyTaskFinished = true;
	bWaitForAbilityToEnd = true;
    bTreatCancelledAbilityAsSuccess = false;
	ActivationMode = EAgentAbilityActivationMode::GameplayTags;
    AbilityClass = nullptr;
    AbilityTriggerTags = FGameplayTagContainer::EmptyContainer;
	
	const TSubclassOf<UGameplayAbility> GameplayAbilityClass = UGameplayAbility::StaticClass();
	AbilityClassKey.AddClassFilter(this, GET_MEMBER_NAME_CHECKED(ThisClass, AbilityClassKey), GameplayAbilityClass);
}

void UBTTask_ActivateGameplayAbility::InitializeFromAsset(UBehaviorTree& Asset)
{
    Super::InitializeFromAsset(Asset);

    if (ActivationMode == EAgentAbilityActivationMode::BlackboardClass)
    {
        const UBlackboardData* BBAsset = GetBlackboardAsset();
        if (ensure(BBAsset))
        {
            AbilityClassKey.ResolveSelectedKey(*BBAsset);
        }
    }
}

void UBTTask_ActivateGameplayAbility::InitializeMemory(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, const EBTMemoryInit::Type InitType) const
{
    FExecuteGameplayAbilityMemory* MyMemory = InitializeNodeMemory<FExecuteGameplayAbilityMemory>(NodeMemory, InitType);
    check(MyMemory);

    MyMemory->AbilityComponent.Reset();
    MyMemory->AbilityCallbackDelegateHandle.Reset();
}

void UBTTask_ActivateGameplayAbility::CleanupMemory(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTMemoryClear::Type CleanupType) const
{
	FExecuteGameplayAbilityMemory* MyMemory = CastInstanceNodeMemory<FExecuteGameplayAbilityMemory>(NodeMemory);
	check(MyMemory);
	UnbindAbilityEnd(*MyMemory);
	CleanupNodeMemory<FExecuteGameplayAbilityMemory>(NodeMemory, CleanupType);
}

EBTNodeResult::Type UBTTask_ActivateGameplayAbility::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	FExecuteGameplayAbilityMemory* MyMemory = CastInstanceNodeMemory<FExecuteGameplayAbilityMemory>(NodeMemory);
	check(MyMemory);

    const AAIController* BotController = OwnerComp.GetAIOwner();
    if (IsValid(BotController))
    {
        bool bActivated = false;
        
        UAbilitySystemComponent* AbilityComponent = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(BotController->GetPawn());
        if (IsValid(AbilityComponent))
        {
			TSubclassOf<UGameplayAbility> SelectedAbilityClass = AbilityClass;
			MyMemory->AbilityComponent = AbilityComponent;
            switch(ActivationMode)
            {
            	case EAgentAbilityActivationMode::BlackboardClass:
                {
					UBlackboardComponent* Blackboard = OwnerComp.GetBlackboardComponent();
					SelectedAbilityClass = IsValid(Blackboard)
						? Blackboard->GetValue<UBlackboardKeyType_Class>(AbilityClassKey.GetSelectedKeyID()) : nullptr;
                }
				case EAgentAbilityActivationMode::AbilityClass:
                {
					if (!IsValid(SelectedAbilityClass))
					{
						break;
					}

                    if (bWaitForAbilityToEnd)
                    {
                        MyMemory->AbilityCallbackDelegateHandle = AbilityComponent->OnAbilityEnded.AddUObject(
							this, &ThisClass::OnAbilityEnded_Class, &OwnerComp, SelectedAbilityClass);
                    }
                    
					bActivated = AbilityComponent->TryActivateAbilityByClass(SelectedAbilityClass);
                    break;
                }
				case EAgentAbilityActivationMode::GameplayTags:
                {
                    if (bWaitForAbilityToEnd)
                    {
                        MyMemory->AbilityCallbackDelegateHandle = AbilityComponent->OnAbilityEnded.AddUObject(
                        	this, &ThisClass::OnAbilityEnded_Tags, &OwnerComp);
                    }
                    
                    bActivated = AbilityComponent->TryActivateAbilitiesByTag(AbilityTriggerTags);
                    break;
                }
            }
        }

        const EBTNodeResult::Type SuccessResultValue = bWaitForAbilityToEnd ? EBTNodeResult::InProgress : EBTNodeResult::Succeeded;
        return bActivated ? SuccessResultValue : EBTNodeResult::Failed; 
    }

	return EBTNodeResult::Failed;
}

// ReSharper disable once CppMemberFunctionMayBeConst
void UBTTask_ActivateGameplayAbility::OnAbilityEnded_Class(const FAbilityEndedData& Data, UBehaviorTreeComponent* OwnerComp,
	const TSubclassOf<UGameplayAbility> SelectedAbilityClass)
{
    if (IsValid(Data.AbilityThatEnded) && IsValid(SelectedAbilityClass) && Data.AbilityThatEnded->IsA(SelectedAbilityClass))
    {
        HandleFinishedAbility(Data, OwnerComp);
    }
}

// ReSharper disable once CppMemberFunctionMayBeConst
void UBTTask_ActivateGameplayAbility::OnAbilityEnded_Tags(const FAbilityEndedData& Data, UBehaviorTreeComponent* OwnerComp)
{
	if (!IsValid(Data.AbilityThatEnded))
	{
		return;
	}

	FGameplayTagContainer AbilityThatEndedTags;

#if ENGINE_MINOR_VERSION < 5
	AbilityThatEndedTags.AppendTags(Data.AbilityThatEnded->AbilityTags);
#else
	AbilityThatEndedTags.AppendTags(Data.AbilityThatEnded->GetAssetTags());
#endif
	
    if (AbilityThatEndedTags.HasAll(AbilityTriggerTags))
    {
        HandleFinishedAbility(Data, OwnerComp);
    }
}

void UBTTask_ActivateGameplayAbility::HandleFinishedAbility(const FAbilityEndedData& Data,
    UBehaviorTreeComponent* OwnerComp) const
{
    const AAIController* BotController = OwnerComp->GetAIOwner();
    const AActor* BehaviorOwner = IsValid(BotController) ? BotController->GetPawn() : nullptr;
    const AActor* AbilityOwner = Data.AbilityThatEnded->GetAvatarActorFromActorInfo();

    if (AbilityOwner == BehaviorOwner)
    {
        const EBTNodeResult::Type CancelResult = bTreatCancelledAbilityAsSuccess ? EBTNodeResult::Succeeded : EBTNodeResult::Failed;
        const EBTNodeResult::Type TaskResult = Data.bWasCancelled ? CancelResult : EBTNodeResult::Succeeded;    
        FinishLatentTask(*OwnerComp, TaskResult);
    }
}

void UBTTask_ActivateGameplayAbility::OnTaskFinished(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory,
    const EBTNodeResult::Type TaskResult)
{
    FExecuteGameplayAbilityMemory* MyMemory = CastInstanceNodeMemory<FExecuteGameplayAbilityMemory>(NodeMemory);
    check(MyMemory);
	UnbindAbilityEnd(*MyMemory);
}

void UBTTask_ActivateGameplayAbility::UnbindAbilityEnd(FExecuteGameplayAbilityMemory& Memory)
{
	if (UAbilitySystemComponent* AbilityComponent = Memory.AbilityComponent.Get();
		IsValid(AbilityComponent) && Memory.AbilityCallbackDelegateHandle.IsValid())
	{
		AbilityComponent->OnAbilityEnded.Remove(Memory.AbilityCallbackDelegateHandle);
	}
	Memory.AbilityCallbackDelegateHandle.Reset();
	Memory.AbilityComponent.Reset();
}

uint16 UBTTask_ActivateGameplayAbility::GetInstanceMemorySize() const
{
    return sizeof(FExecuteGameplayAbilityMemory);
}

FString UBTTask_ActivateGameplayAbility::GetStaticDescription() const
{
    const FString KeyDesc = AbilityClassKey.IsSet() ? AbilityClassKey.SelectedKeyName.ToString() : TEXT("invalid");
    const UEnum* ActivationEnum = StaticEnum<EAgentAbilityActivationMode>();
    const int32 EnumValue = static_cast<int32>(ActivationMode);

	FString Note = TEXT("");
	if (ActivationMode == EAgentAbilityActivationMode::BlackboardClass)
	{
		Note = AbilityClassKey.IsSet() ? AbilityClassKey.SelectedKeyName.ToString() : TEXT("invalid");
	}
	else if (ActivationMode == EAgentAbilityActivationMode::AbilityClass)
	{
		Note = *GetNameSafe(AbilityClass);
	}
	else if (ActivationMode == EAgentAbilityActivationMode::AbilityClass)
	{
		Note = AbilityTriggerTags.ToStringSimple();
	}
	
    return FString::Printf(TEXT("%s:\n%s : %s")
        , *Super::GetStaticDescription()
        , *ActivationEnum->GetDisplayNameTextByIndex(EnumValue).ToString()
        , *Note);
}

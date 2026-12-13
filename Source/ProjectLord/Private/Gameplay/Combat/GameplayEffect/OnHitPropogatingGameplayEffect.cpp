// Copyright (c) Project Contributors. All Rights Reserved.

#include "Gameplay/Combat/GameplayEffect/OnHitPropogatingGameplayEffect.h"

#include "Gameplay/LordAbilitySystemComponent.h"
#include "Gameplay/Combat/CombatComponent.h"

void UOnHitPropogatingGameplayEffect::OnHitIncoming_Native(AActor* SelfActor, UCombatComponent* SelfCombatComponent, AActor* AttackingActor, UCombatComponent* AttackingCombatComponent) const
{
	Super::OnHitIncoming_Native(SelfActor, SelfCombatComponent, AttackingActor, AttackingCombatComponent);

	auto ASC = SelfCombatComponent->GetAbilitySubsystemComponent();
	if (!ensure(ASC))
	{
		return;
	}

	for (auto Effect : SelfAppliedEffects_OnIncomingHit)
	{
		auto SpecHandle = ASC->MakeOutgoingSpec(Effect, 1, ASC->MakeEffectContext());
		if (ensure(SpecHandle.IsValid()))
		{
			ASC->ApplyGameplayEffectSpecToSelf(*SpecHandle.Data);
		}
	}

	auto AttackerASC = AttackingCombatComponent->GetAbilitySubsystemComponent();
	if (!ensure(AttackerASC))
	{
		return;
	}

	for (auto Effect : AttackerAppliedEffects_OnIncomingHit)
	{
		auto SpecHandle = ASC->MakeOutgoingSpec(Effect, 1, ASC->MakeEffectContext());
		if (ensure(SpecHandle.IsValid()))
		{
			ASC->ApplyGameplayEffectSpecToTarget(*SpecHandle.Data, AttackerASC);
		}
	}
}

void UOnHitPropogatingGameplayEffect::OnHitOutgoing_Native(AActor* SelfActor, UCombatComponent* SelfCombatComponent, AActor* TargetActor, UCombatComponent* TargetCombatComponent) const
{
	Super::OnHitOutgoing_Native(SelfActor, SelfCombatComponent, TargetActor, TargetCombatComponent);

	auto ASC = SelfCombatComponent->GetAbilitySubsystemComponent();
	if (!ensure(ASC))
	{
		return;
	}

	for (auto Effect : SelfAppliedEffects_OnOutgoingHit)
	{
		auto SpecHandle = ASC->MakeOutgoingSpec(Effect, 1, ASC->MakeEffectContext());
		if (ensure(SpecHandle.IsValid()))
		{
			ASC->ApplyGameplayEffectSpecToSelf(*SpecHandle.Data);
		}
	}

	auto TargetASC = TargetCombatComponent->GetAbilitySubsystemComponent();
	if (!ensure(TargetASC))
	{
		return;
	}

	for (auto Effect : TargetAppliedEffects_OnOutgoingHit)
	{
		auto SpecHandle = ASC->MakeOutgoingSpec(Effect, 1, ASC->MakeEffectContext());
		if (ensure(SpecHandle.IsValid()))
		{
			ASC->ApplyGameplayEffectSpecToTarget(*SpecHandle.Data, TargetASC);
		}
	}
}

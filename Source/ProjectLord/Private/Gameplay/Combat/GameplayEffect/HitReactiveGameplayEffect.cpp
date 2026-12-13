// Copyright (c) Project Contributors. All Rights Reserved.

#include "Gameplay/Combat/GameplayEffect/HitReactiveGameplayEffect.h"

#include "Gameplay/Combat/CombatComponent.h"

void UHitReactiveGameplayEffect::NotifyHitIncoming(AActor* SelfActor, UCombatComponent* SelfCombatComponent, AActor* AttackingActor, UCombatComponent* AttackingCombatComponent) const
{
	OnHitIncoming_Native(SelfActor, SelfCombatComponent, AttackingActor, AttackingCombatComponent);
}

void UHitReactiveGameplayEffect::NotifyHitOutgoing(AActor* SelfActor, UCombatComponent* SelfCombatComponent, AActor* TargetActor, UCombatComponent* TargetCombatComponent) const
{
	OnHitOutgoing_Native(SelfActor, SelfCombatComponent, TargetActor, TargetCombatComponent);
}

void UHitReactiveGameplayEffect::OnHitIncoming_Native(AActor* SelfActor, UCombatComponent* SelfCombatComponent, AActor* AttackingActor, UCombatComponent* AttackingCombatComponent) const
{
	OnHitIncoming(SelfActor, SelfCombatComponent, AttackingActor, AttackingCombatComponent);
}

void UHitReactiveGameplayEffect::OnHitOutgoing_Native(AActor* SelfActor, UCombatComponent* SelfCombatComponent, AActor* TargetActor, UCombatComponent* TargetCombatComponent) const
{
	OnHitOutgoing(SelfActor, SelfCombatComponent, TargetActor, TargetCombatComponent);
}

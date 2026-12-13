// Copyright (c) Project Contributors. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

#include "Gameplay/Combat/GameplayEffect/HitReactiveGameplayEffect.h"

#include "OnHitPropogatingGameplayEffect.generated.h"

UCLASS(Blueprintable)
class PROJECTLORD_API UOnHitPropogatingGameplayEffect : public UHitReactiveGameplayEffect
{
    GENERATED_BODY()

protected:

    virtual void OnHitIncoming_Native(AActor* SelfActor, UCombatComponent* SelfCombatComponent, AActor* AttackingActor, UCombatComponent* AttackingCombatComponent) const override;

    virtual void OnHitOutgoing_Native(AActor* SelfActor, UCombatComponent* SelfCombatComponent, AActor* TargetActor, UCombatComponent* TargetCombatComponent) const override;

    // Effects to apply to self when a hit is received.
    UPROPERTY(EditDefaultsOnly, Category = "OnHitEffects")
    TArray<TSubclassOf<UGameplayEffect>> SelfAppliedEffects_OnIncomingHit;

    // Effects to apply to attacker when a hit is received.
    UPROPERTY(EditDefaultsOnly, Category = "OnHitEffects")
    TArray<TSubclassOf<UGameplayEffect>> AttackerAppliedEffects_OnIncomingHit;

    // Effects to apply to self when a hit is dealt.
    UPROPERTY(EditDefaultsOnly, Category = "OnHitEffects")
    TArray<TSubclassOf<UGameplayEffect>> SelfAppliedEffects_OnOutgoingHit;

    // Effects to apply to target when a hit is dealt.
    UPROPERTY(EditDefaultsOnly, Category = "OnHitEffects")
    TArray<TSubclassOf<UGameplayEffect>> TargetAppliedEffects_OnOutgoingHit;
    
};

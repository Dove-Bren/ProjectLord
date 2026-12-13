// Copyright (c) Project Contributors. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

#include "GameplayEffect.h"

#include "HitReactiveGameplayEffect.generated.h"

class UCombatComponent;

// Gameplay effect that wants to be notified to possible react to
// the actor it's attached getting attacked or attacking something
UCLASS(Blueprintable)
class PROJECTLORD_API UHitReactiveGameplayEffect : public UGameplayEffect
{
    GENERATED_BODY()

public:

    UFUNCTION(BlueprintCallable)
    void NotifyHitIncoming(AActor* SelfActor, UCombatComponent* SelfCombatComponent, AActor* AttackingActor, UCombatComponent* AttackingCombatComponent) const;

    UFUNCTION(BlueprintCallable)
    void NotifyHitOutgoing(AActor* SelfActor, UCombatComponent* SelfCombatComponent, AActor* TargetActor, UCombatComponent* TargetCombatComponent) const;

protected:


    UFUNCTION(BlueprintImplementableEvent)
    void OnHitIncoming(AActor* SelfActor, UCombatComponent* SelfCombatComponent, AActor* AttackingActor, UCombatComponent* AttackingCombatComponent) const;
    virtual void OnHitIncoming_Native(AActor* SelfActor, UCombatComponent* SelfCombatComponent, AActor* AttackingActor, UCombatComponent* AttackingCombatComponent) const;

    UFUNCTION(BlueprintImplementableEvent)
    void OnHitOutgoing(AActor* SelfActor, UCombatComponent* SelfCombatComponent, AActor* TargetActor, UCombatComponent* TargetCombatComponent) const;
    virtual void OnHitOutgoing_Native(AActor* SelfActor, UCombatComponent* SelfCombatComponent, AActor* TargetActor, UCombatComponent* TargetCombatComponent) const;
};

// Copyright (c) Project Contributors. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

#include "Gameplay/GameTeamState.h"
#include "UI/ViewModels/LordViewModelBase.h"

#include "GameTeamStateViewModel.generated.h"

class UVMGold;
class UVMUnit;
class UVMRewardFlag;
class UVMPlayerSpell;

UCLASS(BlueprintType)
class PROJECTLORD_API UVMGameTeamState : public UVMLordBase
{
    GENERATED_BODY()

public:
    UVMGameTeamState();

    void Setup(class AGameTeamState* State);

    EGameTeam GetTeam() const { return Team; }
    void SetTeam(EGameTeam InTeam) { UE_MVVM_SET_PROPERTY_VALUE(Team, InTeam); }

    UVMGold* GetGoldVM() const { return GoldVM; }

    TArray<UVMUnit*> GetTeamUnits() const { return TeamUnitVMs; }
    void UpdateTeamUnits(TArray<UVMUnit*> InVMs) { UE_MVVM_SET_PROPERTY_VALUE(TeamUnitVMs, InVMs); }

    TArray<UVMRewardFlag*> GetTeamFlags() const { return TeamFlagVMs; }
    void UpdateTeamFlags(TArray<UVMRewardFlag*> InVMs) { UE_MVVM_SET_PROPERTY_VALUE(TeamFlagVMs, InVMs); }

    TArray<UVMPlayerSpell*> GetTeamSpells() const { return TeamSpellVMs; }
    void UpdateTeamSpells(TArray<UVMPlayerSpell*> InVMs) { UE_MVVM_SET_PROPERTY_VALUE(TeamSpellVMs, InVMs); }

    int GetTaxableBuildingGold() const { return TaxableBuildingGold; }
    void SetTaxableBuildingGold(int InGold) { UE_MVVM_SET_PROPERTY_VALUE(TaxableBuildingGold, InGold); }

    UFUNCTION(BlueprintCallable)
    void SelectCastle();

protected:
    UPROPERTY(FieldNotify, BlueprintReadOnly, Getter, Category = "TeamState")
    EGameTeam Team;

    UPROPERTY(FieldNotify, BlueprintReadOnly, Getter, Category = "TeamState")
    TObjectPtr<UVMGold> GoldVM;

    UPROPERTY(FieldNotify, BlueprintReadOnly, Getter=GetTeamUnits, Category = "TeamState")
    TArray<UVMUnit*> TeamUnitVMs;

    UPROPERTY(FieldNotify, BlueprintReadOnly, Getter = GetTeamFlags, Category = "TeamState")
    TArray<UVMRewardFlag*> TeamFlagVMs;

    UPROPERTY(FieldNotify, BlueprintReadOnly, Getter = GetTeamSpells, Category = "TeamState")
    TArray<UVMPlayerSpell*> TeamSpellVMs;

    UPROPERTY()
    TWeakObjectPtr<class AGameTeamState> ParentState;

    UPROPERTY(FieldNotify, BlueprintReadOnly, Getter = GetTaxableBuildingGold, Category = "TeamState")
    int TaxableBuildingGold;
};

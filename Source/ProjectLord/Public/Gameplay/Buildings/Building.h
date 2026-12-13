// Copyright (c) Project Contributors. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagAssetInterface.h"

#include "Gameplay/Attributes/BuildingAttributeSet.h"
#include "Gameplay/Buildings/BuildingTypes.h"
#include "Gameplay/GameTeam.h"

#include "Building.generated.h"

class UBuildingType;
class ULordAbilitySystemComponent;
class UCombatComponent;
class ABuildingController;
class USelectionComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UBuildingActionQueueComponent;
class UVMGold;
class UVMLevel;
class UVMCombatData;
class UUnitType;
class UActorFadeComponent;
class UNavModifierComponent;
class UBoxComponent;
class UFogOfWarComponent;
class UMinimapComponent;
class UPlayerSpell;
class UVMBuilding;
class UWidgetComponent;

enum class ELandscapePaint : uint8;

DECLARE_MULTICAST_DELEGATE_OneParam(FOnBuildingDestroyed, ABuilding*);
DECLARE_MULTICAST_DELEGATE_OneParam(FOnBuildingLevelChanged, int);
DECLARE_MULTICAST_DELEGATE_OneParam(FOnBuildingAvailableLevelChanged, int);
DECLARE_MULTICAST_DELEGATE_OneParam(FOnBuildingNeedsRepairsChanged, bool);
DECLARE_MULTICAST_DELEGATE_TwoParams(FOnBuildingHealthChanged, int /*Health*/, int /*MaxHealth*/);
DECLARE_MULTICAST_DELEGATE(FOnBuildingSpellsChanged);
DECLARE_MULTICAST_DELEGATE_OneParam(FOnBuildingGoldChanged, int);

UCLASS(Blueprintable)
class PROJECTLORD_API ABuilding : public APawn, public IGameplayTagAssetInterface
{
    GENERATED_BODY()

public:
    ABuilding();

    UBuildingType* GetBuildingType() const { return BuildingType; }

    FOnBuildingDestroyed OnBuildingDestroyed;
    FOnBuildingLevelChanged OnBuildingLevelChanged;
    FOnBuildingAvailableLevelChanged OnBuildingAvailableLevelChanged;
    FOnBuildingNeedsRepairsChanged OnBuildingNeedsRepairsChanged;
    FOnBuildingHealthChanged OnBuildingHealthChanged;
    FOnBuildingSpellsChanged OnBuildingSpellsChanged;
    FOnBuildingGoldChanged OnBuildingGoldChanged;

    UFUNCTION(BlueprintPure)
    ABuildingController* GetBuildingController() const;

    UFUNCTION(BlueprintPure)
    FText GetBuildingName() const;

    UFUNCTION(BlueprintPure)
    EGameTeam GetTeam() const { return Team; }

    UFUNCTION(BlueprintCallable)
    void Server_SetTeam(EGameTeam InTeam);

    UFUNCTION(BlueprintPure)
    int GetBuildingLevel() const { return BuildingLevel; }

    UFUNCTION(BlueprintPure)
    int GetBuildingAvailableLevel() const { return BuildingAvailableLevel; }

    UFUNCTION(BlueprintPure)
    int GetBuildingMaxLevel() const { return MaxLevel; }

    UFUNCTION(BlueprintPure)
    bool IsMaxLevel() const { return GetBuildingLevel() >= GetBuildingMaxLevel(); }

    // Does not do cost-checking
    UFUNCTION(BlueprintPure)
    bool CanLevelUp() const;

    UFUNCTION(BlueprintPure)
    int GetLevelUpCost() const;

    UFUNCTION(BlueprintCallable)
    void Server_StartLevelUp();

    UFUNCTION(BlueprintPure)
    int GetBuildingGold() const { return BuildingGold; }

    UFUNCTION(BlueprintCallable)
    virtual void Server_SetBuildingGold(int InGold);

    UFUNCTION(BlueprintCallable)
    virtual void Server_AddBuildingGold(int InGold);

    UFUNCTION(BlueprintCallable)
    int Server_CollectBuildingGold();

    UFUNCTION(BlueprintPure)
    bool CanDepositTaxesHere() const { return bCanAcceptTaxes; }

    UFUNCTION(BlueprintPure)
    int GetBuildingHealth() const;
    UFUNCTION(BlueprintPure)
    int GetBuildingMaxHealth() const;
    UFUNCTION(BlueprintPure)
    bool AtFullHealth() const { return GetBuildingHealth() >= GetBuildingMaxHealth(); }
    UFUNCTION(BlueprintPure)
    int GetGoldGeneratedPerDay() const;

    UFUNCTION(BlueprintCallable)
    void Server_PlaceExitingUnit(AUnit* Unit);

    UFUNCTION(BlueprintCallable)
    void Server_AddBuildingPlayerSpell(UPlayerSpell* Spell);



    UFUNCTION(BlueprintPure)
    FVector GetBuildingEntrance() const;

    UFUNCTION(BlueprintPure)
    UBuildingAttributeSet* GetBuildingAttributeSet() const { return BuildingAttributeSet; }

    UFUNCTION(BlueprintPure)
    UCombatAttributeSet* GetCombatAttributeSet() const { return BuildingAttributeSet; }

    UFUNCTION(BlueprintPure)
    UStaticMesh* GetBuildingMesh() const;

    UFUNCTION(BlueprintPure)
    bool IsUnderConstruction() const { return GetBuildingLevel() < GetBuildingAvailableLevel(); }

    UFUNCTION(BlueprintPure)
    virtual bool WantsRepair() const { return !AtFullHealth(); }

    UFUNCTION(BlueprintPure)
    virtual bool WantsTaxCollection() const;

    UFUNCTION(BlueprintNativeEvent)
    void HandleBuildingPlacement();

    UFUNCTION(BlueprintCallable)
    void ClearFoliageAround();

    UFUNCTION(BlueprintCallable)
    void PaintFoundation();

    UFUNCTION(BlueprintCallable)
    virtual void RefreshMesh();

    // Called by a repairer every time they repair the building
    UFUNCTION(BlueprintCallable)
    virtual void NotifyRepairAction();

    UFUNCTION(BlueprintCallable)
    virtual void NotifyRepairComplete();

    UFUNCTION(BlueprintPure)
    UStaticMeshComponent* GetBuildingMeshComponent() const { return BuildingMesh; }

    UFUNCTION(BlueprintPure)
    UCombatComponent* GetCombatComponent() const { return CombatComponent; }

    UFUNCTION(BlueprintPure)
    TArray<UPlayerSpell*> GetBuildingPlayerSpells() const { return BuildingPlayerSpells; }

    UFUNCTION(BlueprintPure)
    UVMBuilding* GetBuildingVM() const { return BuildingVM; }

    UFUNCTION(BlueprintPure)
    ELandscapePaint GetFoundationType() const { return FoundationType; }

protected:

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Building|Definition")
    UBoxComponent* Collision;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Building|Definition")
    UStaticMeshComponent* BuildingMesh;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Building|Definition")
    UNavModifierComponent* NavMeshMod;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Building|Definition")
    UActorFadeComponent* ConstructionFadeComponent;

    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Fog of War")
    TObjectPtr<UFogOfWarComponent> FogOfWarComponent;

    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Map")
    TObjectPtr<UMinimapComponent> MinimapComponent;
    
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly)
    TObjectPtr<UWidgetComponent> HealthbarWidgetComponent;

    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Creature")
    TObjectPtr<UStaticMeshComponent> SelectionRingComponent;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Building|Definition")
    TObjectPtr<UBuildingType> BuildingType;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Building|Definition")
    FText BuildingCustomName;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Building|Definition")
    int MaxLevel;

    // Meshes to match to each level of the building. There should be one entry in here
    // every 'MaxLevel' -- aka if MaxLevel is 3, there should be 3 entries.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Building|Definition")
    TArray<UStaticMesh*> BuildingLevelMeshes;

    // Meshes to cycle through when constructing the building. Mesh will be
    // selected automatically based on how far along construction is and how many
    // construction meshes are available.
    // For example, if there are 3 meshes, the first will be shown from 0-33%,
    // the second from 33% to 66%, and the third from 66% to 100%. At that point,
    // the first level mesh will be shown.
    // There should always be at least 1 of these.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Building|Definition")
    TArray<UStaticMesh*> BuildingConstructionMeshes;

    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Replicated, Category = "Building|Definition")
    FVector BuildingEntranceOffset;

    UPROPERTY(EditDefaultsOnly, Category = "Building|Definition", meta = (RequiredAssetDataTags = "RowStructure=/Script/ProjectLord.AttributeBaseValue"))
    TObjectPtr<UDataTable> BuildingAttributeValues;

    UPROPERTY(EditDefaultsOnly, Category = "Building|Definition", meta = (RequiredAssetDataTags = "RowStructure=/Script/ProjectLord.AttributeBaseValue"))
    TArray<UDataTable*> BuildingLevelAttributeValues;

    // Upgrade cost to go from level [index+1] -> [index+2].
    // For example, the first element is for the cost from building lvl 1 to 2.
    // If a value for the specific upgrade a building is trying to make isn't in here, defaults to
    // 500 gold.
    UPROPERTY(EditDefaultsOnly, Category = "Building|Definition", meta = (RequiredAssetDataTags = "RowStructure=/Script/ProjectLord.AttributeBaseValue"))
    TArray<int> BuildingUpgradeCosts;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Building|Definition")
    TOptional<UBuildingType*> RubbleBuildingType;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Building|Definition")
    bool bIndestructible = false;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Building|Definition")
    bool bToastWhenConstructed;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Building|Definition")
    bool bToastWhenDestroyed;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Building|Definition")
    bool bCanAcceptTaxes;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Building|Definition")
    ELandscapePaint FoundationType;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_Team, Category = "Team")
    EGameTeam Team;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Abilities")
    TObjectPtr<ULordAbilitySystemComponent> AbilitySystemComponent;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Building|Definition|Attributes")
    TObjectPtr<UBuildingAttributeSet> BuildingAttributeSet;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Combat")
    TObjectPtr<UCombatComponent> CombatComponent;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Selection")
    TObjectPtr<USelectionComponent> SelectionComponent;

    UPROPERTY(VisibleInstanceOnly, BlueprintReadWrite, Category = "Combat")
    TArray<UPlayerSpell*> BuildingPlayerSpells;

    UPROPERTY(VisibleInstanceOnly, BlueprintReadWrite, ReplicatedUsing = OnRep_BuildingGold, Category = "Building|Contents")
    int BuildingGold;

    // Active, functioning level of the building.
    // Note: can be 0 when building hasn't been built yet.
    UPROPERTY(VisibleInstanceOnly, BlueprintReadWrite, ReplicatedUsing = OnRep_BuildingLevel, Category = "Building")
    int BuildingLevel;

    // Level that the building can get to, if repaired enough
    UPROPERTY(VisibleInstanceOnly, BlueprintReadWrite, ReplicatedUsing = OnRep_BuildingAvailableLevel, Category = "Building")
    int BuildingAvailableLevel;

    UPROPERTY()
    TObjectPtr<UVMBuilding> BuildingVM;

    UPROPERTY()
    TObjectPtr<UVMGold> GoldVM;

    UPROPERTY()
    TObjectPtr<UVMLevel> LevelVM;

    UPROPERTY()
    TObjectPtr<UVMCombatData> CombatVM;

    virtual void Server_SetupBaseAttributes();
    virtual void SetupSelectionData(USelectionComponent* InSelectionComponent);
    virtual void SetupViewModel();
    void SetupHealthbar();
    virtual void Server_SetAvailableLevel(int InAvailableLevel);

    void Server_SetLevel(int InLevel) { BuildingLevel = InLevel; OnRep_BuildingLevel(); }

    UFUNCTION(NetMulticast, Reliable)
    void HandleBuildingUpgraded();

    UFUNCTION(NetMulticast, Reliable)
    void HandleBuildingUpgradeStarted();

    UFUNCTION(BlueprintImplementableEvent)
    void OnRepairActionReceived();

    UFUNCTION(BlueprintImplementableEvent)
    void OnRepairComplete();

    UFUNCTION(BlueprintImplementableEvent)
    void OnUpgradeComplete();

    UFUNCTION(BlueprintNativeEvent, BlueprintCallable)
    void RefreshHealthbarVisibility();

    UFUNCTION()
    virtual void HandleDeath();

    UFUNCTION()
    virtual void HandleGameDayChanged(int GameDay);

    UFUNCTION()
    virtual void HandleHealthChanged(int Health, int MaxHealth);

    virtual void ServerTick(float DeltaSeconds);
    virtual void ClientTick(float DeltaSeconds);

    UFUNCTION(BlueprintImplementableEvent, meta = (DisplayName = "ServerTick"))
    void BP_ServerTick(float DeltaSeconds);

    UFUNCTION(BlueprintImplementableEvent, meta = (DisplayName = "ClientTick"))
    void BP_ClientTick(float DeltaSeconds);

    void EnableBuildingFade();
    void EndBuildingFade();

    UFUNCTION()
    void OnRep_Team(EGameTeam OldTeam);

    UFUNCTION()
    void OnRep_BuildingGold();

    UFUNCTION()
    void OnRep_BuildingLevel();

    UFUNCTION()
    void OnRep_BuildingAvailableLevel();

private:
    void HandleGameStateReady();

public:
    virtual void BeginPlay() override;
    virtual void PostNetInit();
    virtual void EndPlay(EEndPlayReason::Type Reason) override;
    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    // Tag Interface
    virtual void GetOwnedGameplayTags(FGameplayTagContainer& TagContainer) const override;
    virtual bool HasMatchingGameplayTag(FGameplayTag Tag) const override;
    virtual bool HasAllMatchingGameplayTags(const FGameplayTagContainer& TagContainer) const override;
    virtual bool HasAnyMatchingGameplayTags(const FGameplayTagContainer& TagContainer) const override;
    // End tag interface
};

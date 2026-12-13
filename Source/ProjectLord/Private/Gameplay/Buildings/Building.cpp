// Copyright (c) Project Contributors. All Rights Reserved.

#include "Gameplay/Buildings/Building.h"

#include "Components/StaticMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "NavModifierComponent.h"
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "NavAreas/NavArea_Obstacle.h"
#include "Engine/OverlapResult.h"
#include "Net/UnrealNetwork.h"

#include "LordLogging.h"
#include "Gameplay/LordAbilitySystemComponent.h"
#include "Gameplay/Map/FogOfWarComponent.h"
#include "Gameplay/Map/FogOfWarSubsystem.h"
#include "Gameplay/GameTeam.h"
#include "Gameplay/GameTeamState.h"
#include "Gameplay/Map/LandscapePainter.h"
#include "Gameplay/Player/LordPlayerController.h"
#include "Gameplay/Map/MinimapComponent.h"
#include "Gameplay/LordGameplayTags.h"
#include "Gameplay/LordGameState.h"
#include "Gameplay/Interaction/SelectionComponent.h"
#include "Gameplay/AI/BuildingController.h"
#include "Gameplay/Attributes/CombatAttributeSet.h"
#include "Gameplay/Attributes/AttributeBaseValue.h"
#include "Gameplay/ActorFadeComponent.h"
#include "Gameplay/Combat/CombatComponent.h"
#include "Gameplay/Combat/GameplayEffect/UntargetableGameplayEffect.h"
#include "Gameplay/Units/Unit.h"
#include "UI/InspectWidget.h"
#include "UI/ToastNotification.h"
#include "UI/WidgetBlueprintClassRegistry.h"
#include "UI/Units/HealthBarBase.h"
#include "UI/ViewModels/SelectionViewModel.h"
#include "UI/ViewModels/SelectionActionTreeViewModel.h"
#include "UI/ViewModels/Buildings/BuildingViewModel.h"
#include "UI/ViewModels/Generic/CombatDataViewModel.h"
#include "UI/ViewModels/Generic/GoldViewModel.h"
#include "UI/ViewModels/Generic/InspectableViewModel.h"
#include "UI/ViewModels/Generic/LevelViewModel.h"

ABuilding::ABuilding()
{
    // Set up defaults
    Team = EGameTeam::Neutral;
    FoundationType = ELandscapePaint::TownFoundation;
    MaxLevel = 1;
    BuildingLevel = 1; // This is for map buildings that are already built. Set back to 0 in placement logic.
    BuildingAvailableLevel = 1;
    bToastWhenConstructed = false;
    bToastWhenDestroyed = false;

    BuildingMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Building Mesh"));
    BuildingMesh->SetMobility(EComponentMobility::Stationary);
    BuildingMesh->SetCollisionObjectType(ECC_Pawn);
    BuildingMesh->SetCanEverAffectNavigation(false);
    RootComponent = BuildingMesh;

    Collision = CreateDefaultSubobject<UBoxComponent>(TEXT("Collision"));
    Collision->SetupAttachment(RootComponent);

    NavMeshMod = CreateDefaultSubobject<UNavModifierComponent>(TEXT("NavMeshMod"));
    NavMeshMod->SetAreaClass(UNavArea_Obstacle::StaticClass());

    // GAS
    AbilitySystemComponent = CreateDefaultSubobject<ULordAbilitySystemComponent>(TEXT("AbilitySubsystem"));
    AbilitySystemComponent->SetIsReplicated(true);
    AbilitySystemComponent->SetReplicationMode(EGameplayEffectReplicationMode::Full); // I think full, because we want to see things everywhere?

    BuildingAttributeSet = CreateDefaultSubobject<UBuildingAttributeSet>(TEXT("BuildingAttributeSet"));

    CombatComponent = CreateDefaultSubobject<UCombatComponent>(TEXT("Combat"));

    SelectionComponent = CreateDefaultSubobject<USelectionComponent>(TEXT("Selection"));
    SelectionComponent->SetSelectable(true);

    SelectionRingComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Selection Ring"));
    SelectionRingComponent->SetupAttachment(RootComponent);
    SelectionRingComponent->SetVisibility(false);
    SelectionRingComponent->SetCollisionProfileName(TEXT("NoCollision"));

    ConstructionFadeComponent = CreateDefaultSubobject<UActorFadeComponent>(TEXT("ConstructionFade"));

    FogOfWarComponent = CreateDefaultSubobject<UFogOfWarComponent>(TEXT("Fog of War"));

    MinimapComponent = CreateDefaultSubobject<UMinimapComponent>(TEXT("Minimap"));

    HealthbarWidgetComponent = CreateDefaultSubobject<UWidgetComponent>(TEXT("Healthbar"));
    HealthbarWidgetComponent->SetupAttachment(RootComponent);
    HealthbarWidgetComponent->SetWidgetSpace(EWidgetSpace::Screen);
    HealthbarWidgetComponent->SetDrawAtDesiredSize(true);

    AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = true;
}

void ABuilding::Server_SetTeam(EGameTeam InTeam)
{
    if (Team == InTeam)
    {
        return;
    }

    // Clean up old team
    if (auto State = GetWorld()->GetGameState<ALordGameState>())
    {
        if (AGameTeamState* TeamState = State->GetTeam(GetTeam()))
        {
            TeamState->RemoveBuilding(this);
        }
    }

    const auto OldTeam = Team;
    Team = InTeam;
    OnRep_Team(OldTeam);

    // relookup team state now that it's changed and add ourselves
    if (auto State = GetWorld()->GetGameState<ALordGameState>())
    {
        if (AGameTeamState* TeamState = State->GetTeam(GetTeam()))
        {
            TeamState->AddBuilding(this);
        }
    }
}

bool ABuilding::CanLevelUp() const
{
    return !IsMaxLevel()
        && !IsUnderConstruction()
        && GetBuildingHealth() >= GetBuildingMaxHealth();
}

int ABuilding::GetLevelUpCost() const
{
    // 1->2 is index 0. 2->3 is index 1.
    const int Index = FMath::Max(0, GetBuildingLevel() - 1);
    return BuildingUpgradeCosts.Num() > Index
        ? BuildingUpgradeCosts[Index]
        : 500;
}

void ABuilding::Server_StartLevelUp()
{
    if (ensure(CanLevelUp()))
    {
        // We want to keep current health the same, so save it and restore it
        const int Health = GetBuildingHealth();
        Server_SetAvailableLevel(GetBuildingLevel() + 1); // Updates health values

        // restore
        AbilitySystemComponent->SetNumericAttributeBase(BuildingAttributeSet->GetHealthAttribute(),
            Health);

        HandleBuildingUpgradeStarted();
    }
}

void ABuilding::Server_SetAvailableLevel(int InAvailableLevel)
{
    BuildingAvailableLevel = InAvailableLevel;
    Server_SetupBaseAttributes();
    OnRep_BuildingAvailableLevel();
}

void ABuilding::Server_AddBuildingPlayerSpell(UPlayerSpell* Spell)
{
    if (!BuildingPlayerSpells.Contains(Spell))
    {
        BuildingPlayerSpells.Add(Spell);
        OnBuildingSpellsChanged.Broadcast();
    }
}

void ABuilding::Server_SetBuildingGold(int InGold)
{
    BuildingGold = InGold;
    OnRep_BuildingGold();
}

void ABuilding::Server_AddBuildingGold(int InGold)
{
    Server_SetBuildingGold(FMath::Max(GetBuildingGold() + InGold));
}

int ABuilding::Server_CollectBuildingGold()
{
    const int Gold = GetBuildingGold();
    Server_SetBuildingGold(0);

    // Notify of collection
    if (auto State = GetWorld()->GetGameState<ALordGameState>())
    {
        if (AGameTeamState* TeamState = State->GetTeam(GetTeam()))
        {
            TeamState->NotifyBuildingTaxCollected(this);
        }
    }

    return Gold;
}

void ABuilding::Server_PlaceExitingUnit(AUnit* Unit)
{
    Unit->SetActorLocation(GetBuildingEntrance());
}

FVector ABuilding::GetBuildingEntrance() const
{
	return GetActorLocation() + BuildingEntranceOffset;
}

UStaticMesh* ABuilding::GetBuildingMesh() const
{
    // TODO: Construction, and picking from BuildingConstructionMeshes if
    // being build.
    // if (BuildingLevel == 0) ...

    const int LevelToUse = FMath::Max(BuildingLevel, 1); // TODO remove when above happens
    // Note: should only allow to fail in preview mode?
    if (ensure(LevelToUse - 1 < BuildingLevelMeshes.Num()))
    {
        return BuildingLevelMeshes[LevelToUse - 1];
    }

    return nullptr;
}

void ABuilding::RefreshMesh()
{
    if (BuildingMesh)
    {
        if (BuildingMesh->SetStaticMesh(GetBuildingMesh()))
        {
            auto Extent = BuildingMesh->GetBounds().BoxExtent;
            auto BuildingRotation = GetActorRotation();
            Collision->SetBoxExtent(Extent * FVector(2, 2, 1));
            Collision->SetRelativeLocation(FVector(0, 0, Extent.Z));
            BuildingEntranceOffset = FVector(0, (Extent.X + 50), 0).RotateAngleAxis(BuildingRotation.Yaw, FVector(0, 0, 1));
            NavMeshMod->UpdateNavigationBounds();

            // Want it to be 1x (+20 margin) the building and ring component mesh is expected to be 100x100 (so half-width is 50)
            const float XScale = (Extent.X + 20) / 50.0f;
            const float YScale = (Extent.Y + 20) / 50.0f;
            SelectionRingComponent->SetRelativeLocation(FVector(0, 0, 1));
            SelectionRingComponent->SetWorldScale3D(FVector(XScale, YScale, 1));
        }
    }
}

bool ABuilding::WantsTaxCollection() const
{
    return GetBuildingGold() > 0;
}

void ABuilding::NotifyRepairAction()
{
    RefreshMesh();

    OnRepairActionReceived();
}

void ABuilding::NotifyRepairComplete()
{
    // Newly constructed?
    if (BuildingLevel < BuildingAvailableLevel)
    {
        HandleBuildingUpgraded();
    }

    RefreshMesh();

    // Notify team state
    // TODO maybe make event and make team state listen to all buildings?
    if (auto State = GetWorld()->GetGameState<ALordGameState>())
    {
        if (AGameTeamState* TeamState = State->GetTeam(GetTeam()))
        {
            TeamState->NotifyBuildingRepairComplete(this);
        }
    }

    OnRepairComplete();
}

void ABuilding::HandleBuildingUpgraded_Implementation()
{
    if (HasAuthority())
    {
        // Update building level
        Server_SetLevel(BuildingAvailableLevel);
    }

    if (bToastWhenConstructed)
    if (auto State = GetWorld()->GetGameState<ALordGameState>())
    {
        if (AGameTeamState* TeamState = State->GetTeam(GetTeam()))
        {
            if (auto LordController = TeamState->GetPrimaryPlayerController())
            {
                const auto ToastType = BuildingAvailableLevel == 1 ? EToastNotificationType::ConstructionComplete
                                        : EToastNotificationType::UpgradeComplete;
                LordController->AddToastNotification(FToastNotification(ToastType, BuildingType->BuildingIcon, GetBuildingName(), SelectionComponent));
            }
        }
    }

    EndBuildingFade();
    RefreshMesh();

    OnUpgradeComplete();
}

void ABuilding::HandleBuildingUpgradeStarted_Implementation()
{
    // Start mesh blending again
    EnableBuildingFade();
}

void ABuilding::BeginPlay()
{
    Super::BeginPlay();

    if (ensure(AbilitySystemComponent))
    {
        AbilitySystemComponent->InitAbilityActorInfo(this, this);
    }

    if (HasAuthority())
    {

        Server_SetupBaseAttributes();

        if (bIndestructible)
        {
            CombatComponent->SetInvulnerable(true);

            // Also make untargetable
            auto SpecHandle = AbilitySystemComponent->MakeOutgoingSpec(UGEUntargetable::StaticClass(), 1, AbilitySystemComponent->MakeEffectContext());
            if (ensure(SpecHandle.IsValid()))
            {
                AbilitySystemComponent->ApplyGameplayEffectSpecToSelf(*SpecHandle.Data);
            }
        }

        auto State = GetWorld()->GetGameState<ALordGameState>();
        if (ensure(State))
        {
            if (State->OnGameStateReady.IsComplete())
            {
                HandleGameStateReady();
            }
            else
            {
                State->OnGameStateReady.OnCompleteUObject(this, &ThisClass::HandleGameStateReady);
            }
        }
    }

    bool bIgnored;
    AbilitySystemComponent->GetGameplayAttributeValueChangeDelegate(BuildingAttributeSet->GetSightAttribute())
        .AddWeakLambda(this, [this](const FOnAttributeChangeData& ChangeData)
            {
                FogOfWarComponent->SetRevealRadius(ChangeData.NewValue);
            });
    FogOfWarComponent->SetRevealRadius(AbilitySystemComponent->GetGameplayAttributeValue(BuildingAttributeSet->GetSightAttribute(), bIgnored));
    FogOfWarComponent->SetTeam(GetTeam());

    MinimapComponent->SetTeam(GetTeam());

    CombatComponent->OnDeath.AddDynamic(this, &ABuilding::HandleDeath);
    CombatComponent->OnHealthChange.AddDynamic(this, &ABuilding::HandleHealthChanged);

    RefreshMesh();

    ConstructionFadeComponent->Activate();

    // Before selection data, so we can reuse VMs
    SetupViewModel();

    // Set up selection Data
    SetupSelectionData(SelectionComponent);

    SetupHealthbar();

    // Connect to game time
    if (auto State = GetWorld()->GetGameState<ALordGameState>())
    {
        State->OnGameDayChange.AddDynamic(this, &ABuilding::HandleGameDayChanged);
    }

    if (HasAuthority())
    {
        ClearFoliageAround();
        PaintFoundation();
    }
}

void ABuilding::PostNetInit()
{
    Super::PostNetInit();

    ClearFoliageAround();
    PaintFoundation();
    if (!AtFullHealth())
    {
        EnableBuildingFade();
    }
}

void ABuilding::EndPlay(EEndPlayReason::Type Reason)
{
    Super::EndPlay(Reason);

    if (IsValid(CombatComponent))
    {
        CombatComponent->OnDeath.RemoveAll(this);
    }

    if (auto State = GetWorld()->GetGameState<ALordGameState>())
    {
        State->OnGameDayChange.RemoveAll(this);
    }

    if (ensure(AbilitySystemComponent))
    {
        AbilitySystemComponent->GetGameplayAttributeValueChangeDelegate(BuildingAttributeSet->GetSightAttribute())
            .RemoveAll(this);
    }
}

void ABuilding::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);

    RefreshMesh();
}

void ABuilding::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    if (HasAuthority())
    {
        ServerTick(DeltaSeconds);
    }

    ClientTick(DeltaSeconds);
}

void ABuilding::ServerTick(float DeltaSeconds)
{
    BP_ServerTick(DeltaSeconds);
}

void ABuilding::ClientTick(float DeltaSeconds)
{
    // TODO: This doesn't need to happen every frame
    auto FogSubsystem = GetWorld()->GetSubsystem<UFogOfWarSubsystem>();
    if (FogSubsystem)
    {
        if (auto PC = Cast<ALordPlayerController>(GetGameInstance()->GetFirstLocalPlayerController()))
        {
            if (PC->PlayerStateReady.IsComplete() && PC->TeamStateReady.IsComplete())
            {
                SetActorHiddenInGame(FogSubsystem->IsInFog(PC->GetTeam(), GetActorLocation()));
            }
        }
    }

    // Adjust healthbar position in world to be outside bounds.
    // Felt easier than adjusting screen space offsets through widget params
    if (auto PC = Cast<ALordPlayerController>(GetGameInstance()->GetFirstLocalPlayerController()))
    {
        auto Extent = BuildingMesh->GetBounds().BoxExtent;
        auto Rot = FRotator(0, PC->GetControlRotation().Yaw, 0);
        auto ToCamera = FRotationMatrix(Rot).GetUnitAxis(EAxis::X) * -1.0;
        const auto MaxHExtent = FMath::Max(Extent.X, Extent.Y);
        HealthbarWidgetComponent->SetRelativeLocation(ToCamera * (MaxHExtent + 20));

    }

    BP_ClientTick(DeltaSeconds);
}

void ABuilding::EnableBuildingFade()
{
    ConstructionFadeComponent->FadeDynamic(GetBuildingMeshComponent(), [this]() -> float {
        return (float)GetBuildingHealth() / (float)GetBuildingMaxHealth();
    });
}

void ABuilding::EndBuildingFade()
{
    ConstructionFadeComponent->EndFade(1.0f);
}

void ABuilding::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);

    DOREPLIFETIME(ThisClass, Team);
    DOREPLIFETIME(ThisClass, BuildingEntranceOffset);
    DOREPLIFETIME(ThisClass, BuildingGold);
    DOREPLIFETIME(ThisClass, BuildingLevel);
    DOREPLIFETIME(ThisClass, BuildingAvailableLevel);
}

void ABuilding::OnRep_Team(EGameTeam OldTeam)
{
    SelectionComponent->SetTeam(Team);
    FogOfWarComponent->SetTeam(Team);
    MinimapComponent->SetTeam(Team);
    if (UHealthBarBase* Widget = Cast<UHealthBarBase>(HealthbarWidgetComponent->GetWidget()))
    {
        Widget->ReceiveTeam(GetTeam());
    }
}

void ABuilding::OnRep_BuildingGold()
{
    if (GoldVM)
    {
        GoldVM->SetGold(BuildingGold);
    }
    OnBuildingGoldChanged.Broadcast(BuildingGold);

    if (auto State = GetWorld()->GetGameState<ALordGameState>())
    {
        if (AGameTeamState* TeamState = State->GetTeam(GetTeam()))
        {
            TeamState->NotifyBuildingGoldChanged(this);
        }
    }
}

void ABuilding::OnRep_BuildingLevel()
{
    RefreshMesh();
    OnBuildingLevelChanged.Broadcast(BuildingLevel);
}

void ABuilding::OnRep_BuildingAvailableLevel()
{
    OnBuildingAvailableLevelChanged.Broadcast(GetBuildingAvailableLevel());
}

void ABuilding::GetOwnedGameplayTags(FGameplayTagContainer& TagContainer) const
{
    if (ensure(AbilitySystemComponent))
    {
        AbilitySystemComponent->GetOwnedGameplayTags(TagContainer);
    }
}

bool ABuilding::HasMatchingGameplayTag(FGameplayTag Tag) const
{
    if (ensure(AbilitySystemComponent))
    {
        return AbilitySystemComponent->HasMatchingGameplayTag(Tag);
    }
    return false;
}

bool ABuilding::HasAllMatchingGameplayTags(const FGameplayTagContainer& TagContainer) const
{
    if (ensure(AbilitySystemComponent))
    {
        return AbilitySystemComponent->HasAllMatchingGameplayTags(TagContainer);
    }
    return false;
}

bool ABuilding::HasAnyMatchingGameplayTags(const FGameplayTagContainer& TagContainer) const
{
    if (ensure(AbilitySystemComponent))
    {
        return AbilitySystemComponent->HasAnyMatchingGameplayTags(TagContainer);
    }
    return false;
}

void ABuilding::Server_SetupBaseAttributes()
{
    // Note: using 'available' level here on purpose
    const int LevelIdx = FMath::Max(0, GetBuildingAvailableLevel() - 1);
    if (ensure(BuildingLevelAttributeValues.Num() >= LevelIdx))
    {
        FString Context = TEXT("DefaultBuildingAttributeIter");
        const auto& LevelMap = BuildingLevelAttributeValues[LevelIdx];
        LevelMap->ForeachRow<FAttributeBaseValue>(Context, [this](const FName& Key, const FAttributeBaseValue& Value)
            {
                if (!AbilitySystemComponent->HasAttributeSetForAttribute(Value.Attribute))
                {
                    UE_LOG(LordBuilding, Error, TEXT("Building [%s]'s base attribute specifies a value for [%s]%s, but building does not have that attribute"),
                        *GetDebugName(this),
                        *Key.ToString(),
                        *Value.Attribute.AttributeName
                    );
                    return;
                }

                double AttributeValue = Value.BaseValue;
                if (Value.Variation > 0)
                {
                    const int Variation = FMath::FloorToInt(Value.Variation);
                    AttributeValue += FMath::RandRange(-Variation, Variation);
                }

                AbilitySystemComponent->SetNumericAttributeBase(Value.Attribute, AttributeValue);

            });
    }
}

void ABuilding::SetupSelectionData(USelectionComponent* InSelectionComponent)
{
    // All of this never changes
    InSelectionComponent->SetTeam(GetTeam());
    InSelectionComponent->SetName(GetBuildingName());
    InSelectionComponent->SetDesc(GetBuildingType()->BuildingDescription);
    InSelectionComponent->SetIcon(GetBuildingType()->BuildingIcon);

    InSelectionComponent->SetCombatDataVM(CombatVM);

    InSelectionComponent->SetGoldVM(GoldVM);

    const UWidgetBlueprintClassRegistry* WidgetBlueprints = UWidgetBlueprintClassRegistry::Get();
    const TSubclassOf<UInspectWidget> BuildingInspectWidgetClass = WidgetBlueprints ? WidgetBlueprints->BuildingInspectWidget.LoadSynchronous() : nullptr;
    if (ensure(BuildingInspectWidgetClass))
    {
        auto InspectVM = UVMInspectable::Make(this, BuildingInspectWidgetClass, FGetInspectVM::CreateWeakLambda(this, [this]() {
            return BuildingVM;
        }));
        InSelectionComponent->SetInspectVM(InspectVM);
    }

    OnBuildingLevelChanged.AddWeakLambda(this, [this, InSelectionComponent](int NewLevel)
        {
            // TODO: Want to issue selection refreshes
            /*if (auto Tree = InSelectionComponent->GetActionTreeVM())
            {
                Tree->RefreshPage();
            }*/
        });

    InSelectionComponent->OnSelected.AddWeakLambda(this, [this]()
        {
            SelectionRingComponent->SetVisibility(true);
        });
    InSelectionComponent->OnDeselected.AddWeakLambda(this, [this]()
        {
            SelectionRingComponent->SetVisibility(false);
        });
}

void ABuilding::SetupViewModel()
{
    CombatVM = UVMCombatData::Make(this, CombatComponent);

    GoldVM = CreateLordVM<UVMGold>(this);
    GoldVM->SetGold(BuildingGold);
    GoldVM->SetGoldGeneration(GetGoldGeneratedPerDay());
    AbilitySystemComponent->GetGameplayAttributeValueChangeDelegate(BuildingAttributeSet->GetGoldGenerationAttribute())
        .AddWeakLambda(this, [this](const FOnAttributeChangeData& ChangeData)
            {
                GoldVM->SetGoldGeneration(ChangeData.NewValue);
            });

    LevelVM = CreateLordVM<UVMLevel>(this);
    LevelVM->SetLevel(GetBuildingLevel());

    OnBuildingLevelChanged.AddWeakLambda(this, [this](int NewLevel)
    {
        LevelVM->SetLevel(NewLevel);
    });

    BuildingVM = CreateLordVM<UVMBuilding>(this);

    auto Type = GetBuildingType();
    if (ensure(Type))
    {
        BuildingVM->SetName(Type->BuildingName);
        BuildingVM->SetDescription(Type->BuildingDescription);
        BuildingVM->SetIcon(Type->BuildingIcon);
    }
    BuildingVM->SetCustomName(BuildingCustomName);
    BuildingVM->SetTeam(GetTeam());

    BuildingVM->SetLevelVM(LevelVM);
    BuildingVM->SetGoldVM(GoldVM);
    BuildingVM->SetCombatVM(CombatVM);
}

void ABuilding::SetupHealthbar()
{
    if (!ensure(BuildingVM))
    {
        // Need building VM
        return;
    }

    const UWidgetBlueprintClassRegistry* WidgetBlueprints = UWidgetBlueprintClassRegistry::Get();
    const TSubclassOf<UHealthBarBase> HealthBarWidgetClass = WidgetBlueprints ? WidgetBlueprints->UnitMiniHealthBarWidget.LoadSynchronous() : nullptr;
    if (!ensure(WidgetBlueprints) || !ensure(HealthBarWidgetClass))
    {
        return;
    }

    HealthbarWidgetComponent->SetWidgetClass(HealthBarWidgetClass);

    //FinishAddComponent(HealthbarWidgetComponent, true, FTransform{ FVector{0.f, 0.f, -100.f} });
    HealthbarWidgetComponent->Activate();

    if (UHealthBarBase* Widget = Cast<UHealthBarBase>(HealthbarWidgetComponent->GetWidget()))
    {
        Widget->ReceiveTeam(GetTeam());
        Widget->ReceiveCombatVM(BuildingVM->GetCombatVM());
    }

    SelectionComponent->OnHovered.AddUObject(this, &ThisClass::RefreshHealthbarVisibility);
    SelectionComponent->OnUnhovered.AddUObject(this, &ThisClass::RefreshHealthbarVisibility);
    SelectionComponent->OnSelected.AddUObject(this, &ThisClass::RefreshHealthbarVisibility);
    SelectionComponent->OnDeselected.AddUObject(this, &ThisClass::RefreshHealthbarVisibility);
    RefreshHealthbarVisibility();
}

void ABuilding::RefreshHealthbarVisibility_Implementation()
{
    if (ensure(HealthbarWidgetComponent))
    {
        HealthbarWidgetComponent->SetVisibility(SelectionComponent->IsSelected() || SelectionComponent->IsHovered());
    }
}

ABuildingController* ABuilding::GetBuildingController() const
{
    return Cast<ABuildingController>(GetController());
}

FText ABuilding::GetBuildingName() const
{
    if (!BuildingCustomName.IsEmpty())
    {
        return BuildingCustomName;
    }

    auto Def = GetBuildingType();
    return Def->BuildingName;
}

int ABuilding::GetBuildingHealth() const
{
    bool bIgnored;
    return FMath::FloorToInt(AbilitySystemComponent->GetGameplayAttributeValue(BuildingAttributeSet->GetHealthAttribute(), bIgnored));
}

int ABuilding::GetBuildingMaxHealth() const
{
    bool bIgnored;
    return FMath::FloorToInt(AbilitySystemComponent->GetGameplayAttributeValue(BuildingAttributeSet->GetMaxHealthAttribute(), bIgnored));
}

int ABuilding::GetGoldGeneratedPerDay() const
{
    bool bIgnored;
    return FMath::FloorToInt(AbilitySystemComponent->GetGameplayAttributeValue(BuildingAttributeSet->GetGoldGenerationAttribute(), bIgnored));
}

void ABuilding::HandleDeath()
{
    // TODO: Spawn break effects?

    if (bToastWhenDestroyed)
    if (auto State = GetWorld()->GetGameState<ALordGameState>())
    {
        if (AGameTeamState* TeamState = State->GetTeam(GetTeam()))
        {
            if (auto LordController = TeamState->GetPrimaryPlayerController())
            {
                LordController->AddToastNotification(FToastNotification(EToastNotificationType::BuildingDestroyed, BuildingType->BuildingIcon, GetBuildingName(), SelectionComponent));
            }
        }
    }

    if (RubbleBuildingType.IsSet() && HasAuthority())
    {
        FActorSpawnParameters Params;
        Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        FTransform Transform(GetActorTransform());
        auto PlacedBuilding = GetWorld()->SpawnActor<ABuilding>(RubbleBuildingType.GetValue()->BuildingClass, Transform, Params);
        if (ensure(PlacedBuilding))
        {
            // Rubble buildings are always neutral. Is that a safe assumption?
            PlacedBuilding->Server_SetTeam(EGameTeam::Neutral);
        }
    }

    OnBuildingDestroyed.Broadcast(this);

    this->Destroy();
}

void ABuilding::HandleGameDayChanged(int GameDay)
{
    if (HasAuthority() && GameDay > 0)
    {
        const int Generated = GetGoldGeneratedPerDay();
        if (Generated > 0)
        {
            Server_SetBuildingGold(GetBuildingGold() + Generated);
        }
    }
}

void ABuilding::HandleHealthChanged(int Health, int MaxHealth)
{
    OnBuildingHealthChanged.Broadcast(Health, MaxHealth);
    if (!AtFullHealth())
    {
        OnBuildingNeedsRepairsChanged.Broadcast(true);
    }
}

void ABuilding::HandleBuildingPlacement_Implementation()
{
    if (HasAuthority())
    {
        Server_SetLevel(0);
        Server_SetAvailableLevel(1);
        AbilitySystemComponent->SetNumericAttributeBase(BuildingAttributeSet->GetHealthAttribute(),
            (int) ((float) GetBuildingMaxHealth() * 0.1f));
    }
    EnableBuildingFade();
}

void ABuilding::ClearFoliageAround()
{
    // Do 3x the size of the actual building (one building's length on each side)
    auto Extent = BuildingMesh->GetBounds().BoxExtent;
    auto Shape = FCollisionShape::MakeBox(Extent * 3);

    TArray<FOverlapResult> Overlaps;
    FCollisionObjectQueryParams ObjectParams;
    ObjectParams.AddObjectTypesToQuery(ECC_GameTraceChannel2); // Foliage custom channel
    if (GetWorld()->OverlapMultiByObjectType(Overlaps, GetActorLocation(), FQuat::Identity, ObjectParams, Shape))
    {
        for (auto& Overlap : Overlaps)
        {
            if (auto ISC = Cast<UInstancedStaticMeshComponent>(Overlap.GetComponent()))
            {
                ISC->RemoveInstance(Overlap.GetItemIndex());
            }
        }
    }
}

void ABuilding::PaintFoundation()
{
    auto LandscapePainter = ALandscapePainter::GetLandscapePainter(this);
    if (ensure(LandscapePainter))
    {
        LandscapePainter->Paint(GetFoundationType(), GetActorLocation(), BuildingMesh->GetBounds().SphereRadius * 1.5);
    }
}

void ABuilding::HandleGameStateReady()
{
    // Trigger a 'team change' to register with team
    {
        const EGameTeam RealTeam = GetTeam();
        Team = EGameTeam::Neutral == RealTeam ? EGameTeam::Monster : EGameTeam::Neutral;
        Server_SetTeam(RealTeam);
    }
}

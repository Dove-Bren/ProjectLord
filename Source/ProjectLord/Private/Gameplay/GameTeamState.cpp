// Copyright (c) Project Contributors. All Rights Reserved.

#include "Gameplay/GameTeamState.h"

#include "Net/UnrealNetwork.h"

#include "Gameplay/Map/GameLevelSettings.h"
#include "Gameplay/LordGameState.h"
#include "Gameplay/Player/LordPlayerController.h"
#include "Gameplay/AI/MonsterTeamController.h"
#include "Gameplay/Buildings/Building.h"
#include "Gameplay/Buildings/Castle.h"
#include "Gameplay/Buildings/BuildingTypes.h"
#include "Gameplay/Combat/PlayerSpell/PlayerSpell.h"
#include "Gameplay/Units/Unit.h"
#include "Gameplay/Units/UnitTypes.h"
#include "UI/ViewModels/GameTeamStateViewModel.h"

AGameTeamState::AGameTeamState()
{
    bReplicates = true;
    bAlwaysRelevant = true;

	Gold = 0;
}

void AGameTeamState::PostInitProperties()
{
    Super::PostInitProperties();

    ViewModel = CreateLordVM<UVMGameTeamState>(this);
    ViewModel->Setup(this);
}

void AGameTeamState::BeginPlay()
{
    Super::BeginPlay();

    OnTeamBuildingsChanged.AddUObject(this, &ThisClass::RefreshSpells);

    if (HasAuthority())
    {
        auto GameState = GetWorld()->GetGameState<ALordGameState>();
        const auto Settings = GameState->GetLevelSettings();
        if (ensureMsgf(Settings, TEXT("No LevelSettings found in world. Add one!")))
        {
            AddGold(Settings->GetStartingGold());
        }
    }
}

void AGameTeamState::PostNetInit()
{
    Super::PostNetInit();

    UE_LOG(LogTemp, Display, TEXT("GameTeamState PostNetInit"));
}

void AGameTeamState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);

    DOREPLIFETIME(ThisClass, Team);
    DOREPLIFETIME(ThisClass, Gold);
    DOREPLIFETIME(ThisClass, DeadHeroCount);
    DOREPLIFETIME(ThisClass, TeamCastle);
    DOREPLIFETIME(ThisClass, TeamUnits);
    DOREPLIFETIME(ThisClass, TeamBuildings);
    DOREPLIFETIME(ThisClass, TeamFlags);
}

void AGameTeamState::SetTeam(EGameTeam InTeam)
{
    if (InTeam != Team)
    {
        Team = InTeam;
        OnRep_Team();
    }
}

int AGameTeamState::AddGold(int InChange)
{
    Gold = FMath::Clamp(Gold + InChange, 0, 9999999);
    OnRep_Gold();
    return Gold;
}

void AGameTeamState::SetCastle(ACastle* Castle)
{
    if (!TeamCastle.IsExplicitlyNull())
    {
        RemoveBuilding(TeamCastle.Get());
    }
    TeamCastle = Castle;
    OnRep_TeamCastle();
    if (Castle)
    {
        AddBuilding(Castle);
    }
}

void AGameTeamState::SetTeamCenterLocation(FVector Center)
{
    TeamCenterLocation = Center;
}

void AGameTeamState::SetPrimaryPlayerController(ALordPlayerController* InController)
{
    PrimaryController = InController;
}

void AGameTeamState::SetPrimaryMonsterController(AMonsterTeamController* InController)
{
    MonsterController = InController;
}

void AGameTeamState::AddUnit(AUnit* Unit)
{
    if (!TeamUnits.Contains(Unit))
    {
        TeamUnits.Add(Unit);
        Unit->OnUnitFinalDeath.AddDynamic(this, &AGameTeamState::OnUnitFinalDeath);

        OnRep_TeamUnits();
    }
}

void AGameTeamState::RemoveUnit(AUnit* Unit)
{
    if (TeamUnits.Remove(Unit))
    {
        OnRep_TeamUnits();
        Unit->OnUnitFinalDeath.RemoveAll(this);

        // Clean up worker maps
        NotifyRepairWorkerAbandoned(Unit, nullptr);
    }
}

void AGameTeamState::AddBuilding(ABuilding* Building)
{
    if (!TeamBuildings.Contains(Building))
    {
        TeamBuildings.Add(Building);
        Building->OnBuildingDestroyed.AddUObject(this, &ThisClass::RemoveBuilding);
        Building->OnBuildingSpellsChanged.AddUObject(this, &ThisClass::RefreshSpells);
        OnRep_TeamBuildings();
    }
}

void AGameTeamState::RemoveBuilding(ABuilding* Building)
{
    if (TeamBuildings.Remove(Building))
    {
        OnRep_TeamBuildings();
        Building->OnBuildingDestroyed.RemoveAll(this);
        Building->OnBuildingSpellsChanged.RemoveAll(this);

        // Clean up worker maps
        RepairWorkers.Remove(Building);
    }
}

void AGameTeamState::AddFlag(ARewardFlag* Flag)
{
    TeamFlags.Add(Flag);
    OnRep_TeamFlags();
}

void AGameTeamState::RemoveFlag(ARewardFlag* Flag)
{
    if (TeamFlags.Remove(Flag))
    {
        OnRep_TeamFlags();
    }
}

void AGameTeamState::AddDeadHero(/*TODO: Saved, trimmed hero info?*/)
{
    DeadHeroCount++;
}

TArray<AUnit*> AGameTeamState::GetTeamUnitsOfClass(TSubclassOf<AUnit> Type) const
{
    TArray<AUnit*> Units;
    for (auto Unit : TeamUnits)
    {
        if (Unit->IsA(Type))
        {
            Units.Add(Unit);
        }
    }
    return Units;
}

TArray<AUnit*> AGameTeamState::GetTeamUnitsOfType(const UUnitType* Type) const
{
    return GetTeamUnitsOfClass(Type->UnitClass);
}

TArray<ABuilding*> AGameTeamState::GetTeamBuildingsOfClass(TSubclassOf<ABuilding> Type) const
{
    TArray<ABuilding*> Buildings;
    for (auto Building : TeamBuildings)
    {
        if (Building && Building->IsA(Type))
        {
            Buildings.Add(Building);
        }
    }
    return Buildings;
}

TArray<ABuilding*> AGameTeamState::GetTeamBuildingsOfType(const UBuildingType* Type) const
{
    return GetTeamBuildingsOfClass(Type->BuildingClass);
}

ABuilding* AGameTeamState::GetNextBuildingToRepair(AUnit* Worker)
{
    // Iterate buildings, looking for ones that need repaired.
    // Note: iterate from closest to unit to furthest
    if (!ensure(!TeamBuildings.IsEmpty())) // At least castle should be there
    {
        return nullptr;
    }

    auto UnitPos = Worker->GetActorLocation();
    TeamBuildings.Sort([UnitPos](const ABuilding& Left, const ABuilding& Right)
        {
            // return if Left should come before Right
            return FVector::DistSquaredXY(UnitPos, Left.GetActorLocation())
                < FVector::DistSquaredXY(UnitPos, Right.GetActorLocation());
        });

    for (auto Building : TeamBuildings)
    {
        if (Building->WantsRepair())
        {
            auto& Workers = RepairWorkers.FindOrAdd(Building);
            constexpr int RepairWorkersPerBuilding = 2;
            if (Workers.Num() < RepairWorkersPerBuilding)
            {
                Workers.Add(Worker);
                return Building;
            }
        }
    }

    return nullptr;
}

void AGameTeamState::NotifyBuildingRepairComplete(ABuilding* Building)
{
    RepairWorkers.Remove(Building);
}

void AGameTeamState::NotifyRepairWorkerAbandoned(AUnit* Worker, ABuilding* BuildingOptional)
{
    if (BuildingOptional)
    {
        auto& Workers = RepairWorkers.FindOrAdd(BuildingOptional);
        Workers.Remove(Worker);
    }
    else
    {
        for (auto& [Building, Workers] : RepairWorkers)
        {
            Workers.Remove(Worker);
        }
    }
}

ABuilding* AGameTeamState::GetNextBuildingToTax(AUnit* Worker)
{
    // Iterate buildings, looking for ones that need repaired.
    // Note: iterate from closest to unit to furthest
    if (!ensure(!TeamBuildings.IsEmpty())) // At least castle should be there
    {
        return nullptr;
    }

    auto UnitPos = Worker->GetActorLocation();
    TeamBuildings.Sort([UnitPos](const ABuilding& Left, const ABuilding& Right)
        {
            // return if Left should come before Right
            return FVector::DistSquaredXY(UnitPos, Left.GetActorLocation())
                < FVector::DistSquaredXY(UnitPos, Right.GetActorLocation());
        });

    for (auto Building : TeamBuildings)
    {
        if (Building->WantsTaxCollection())
        {
            auto& Workers = TaxWorkers.FindOrAdd(Building);
            constexpr int TaxWorkersPerBuilding = 1;
            if (Workers.Num() < TaxWorkersPerBuilding)
            {
                Workers.Add(Worker);
                return Building;
            }
        }
    }

    return nullptr;
}

void AGameTeamState::NotifyBuildingTaxCollected(ABuilding* Building)
{
    TaxWorkers.Remove(Building);
}

void AGameTeamState::NotifyTaxWorkerAbandoned(AUnit* Worker, ABuilding* BuildingOptional)
{
    if (BuildingOptional)
    {
        auto& Workers = TaxWorkers.FindOrAdd(BuildingOptional);
        Workers.Remove(Worker);
    }
    else
    {
        for (auto& [Building, Workers] : TaxWorkers)
        {
            Workers.Remove(Worker);
        }
    }
}

int AGameTeamState::GetTotalTaxableBuildingGold() const
{
    int Sum = 0;

    for (auto Building : TeamBuildings)
    {
        if (Building && Building->WantsTaxCollection())
        {
            Sum += Building->GetBuildingGold();
        }
    }

    return Sum;
}

int AGameTeamState::CollectTotalTaxableBuildingGold()
{
    int Sum = 0;

    if (ensure(HasAuthority()))
    {
        for (auto Building : TeamBuildings)
        {
            if (Building && Building->WantsTaxCollection())
            {
                Sum += Building->Server_CollectBuildingGold();
            }
        }
    }

    return Sum;
}

void AGameTeamState::OnUnitFinalDeath(AUnit* Unit)
{
    RemoveUnit(Unit);
}

void AGameTeamState::RefreshSpells()
{
    TArray<UPlayerSpell*> OldList = CurrentSpells; // Copy
    TSet<UPlayerSpell*> NewList = DiscoverSpellsFromBuildings();

    bool bChanged = false;
    for (auto Spell : NewList)
    {
        if (!OldList.Remove(Spell))
        {
            // Old list didn't have; found a new one
            bChanged = true;
            break;
        }
    }

    if (!bChanged && !OldList.IsEmpty())
    {
        // Something got removed
        bChanged = true;
    }

    if (bChanged)
    {
        CurrentSpells.Empty();
        for (auto Spell : NewList)
        {
            CurrentSpells.Add(Spell);
        }

        OnTeamSpellsChanged.Broadcast();
    }

}

TSet<UPlayerSpell*> AGameTeamState::DiscoverSpellsFromBuildings() const
{
    TSet<UPlayerSpell*> Spells;
    for (const auto Building : TeamBuildings)
    {
        if (!Building) continue;
        Spells.Append(Building->GetBuildingPlayerSpells());
    }
    return Spells;
}

void AGameTeamState::NotifyBuildingGoldChanged(ABuilding* Building)
{
    OnTeamTaxableGoldChanged.Broadcast(GetTotalTaxableBuildingGold());
}

void AGameTeamState::OnRep_Team()
{
    if (ViewModel)
    {
        ViewModel->SetTeam(Team);
    }
    // else BeginPlay hasn't been hit yet and it will be picked up later
}

void AGameTeamState::OnRep_Gold()
{
    OnTeamGoldChanged.Broadcast(Gold);
}

void AGameTeamState::OnRep_DeadHeroCount()
{

}

void AGameTeamState::OnRep_TeamCastle()
{

}

void AGameTeamState::OnRep_TeamUnits()
{
    OnTeamUnitsChanged.Broadcast();
}

void AGameTeamState::OnRep_TeamBuildings()
{
    OnTeamBuildingsChanged.Broadcast();
}

void AGameTeamState::OnRep_TeamFlags()
{
    OnTeamFlagsChanged.Broadcast();
}


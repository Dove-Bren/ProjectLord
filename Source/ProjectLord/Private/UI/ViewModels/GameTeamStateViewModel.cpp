// Copyright (c) Project Contributors. All Rights Reserved.

#include "UI/ViewModels/GameTeamStateViewModel.h"

#include "Gameplay/Player/LordPlayerController.h"
#include "Gameplay/Interaction/SelectionComponent.h"
#include "Gameplay/Buildings/Building.h"
#include "Gameplay/Buildings/Castle.h"
#include "Gameplay/Combat/PlayerSpell/PlayerSpell.h"
#include "Gameplay/Units/RewardFlag.h"
#include "Gameplay/Units/Unit.h"
#include "UI/ViewModels/PlayerSpellViewModel.h"
#include "UI/ViewModels/Generic/GoldViewModel.h"

UVMGameTeamState::UVMGameTeamState()
{
	GoldVM = CreateDefaultSubobject<UVMGold>(TEXT("Gold SubVM"));
}

void UVMGameTeamState::Setup(AGameTeamState* State)
{
	ParentState = State;

	SetTeam(State->GetTeam());

	State->OnTeamGoldChanged.AddWeakLambda(this, [this](int NewGold)
		{
			GoldVM->SetGold(NewGold);
		});
	GoldVM->SetGold(State->GetGold());

	auto UpdateUnits = [this]()
		{
			TArray<UVMUnit*> VMs;
			if (auto TeamState = ParentState.Pin())
			{
				for (auto Unit : TeamState->GetUnits())
				{
					if (!Unit) continue;
					VMs.Add(Unit->GetUnitVM());
				}
			}
			UpdateTeamUnits(MoveTemp(VMs));
		};
	State->OnTeamUnitsChanged.AddWeakLambda(this, UpdateUnits);
	UpdateUnits();

	auto UpdateFlags = [this]()
		{
			TArray<UVMRewardFlag*> VMs;
			if (auto TeamState = ParentState.Pin())
			{
				for (auto Flag : TeamState->GetFlags())
				{
					if (!Flag) continue;
					VMs.Add(Flag->GetViewModel());
				}
			}
			UpdateTeamFlags(MoveTemp(VMs));
		};
	State->OnTeamFlagsChanged.AddWeakLambda(this, UpdateFlags);
	UpdateFlags();

	auto UpdateSpellPricing = [this](int NewGold)
		{
			for (auto SpellVM : GetTeamSpells())
			{
				SpellVM->SetCanAfford(SpellVM->GetBaseCost() <= NewGold);
			}
		};
	State->OnTeamGoldChanged.AddWeakLambda(this, UpdateSpellPricing);
	UpdateSpellPricing(State->GetGold());

	auto UpdateSpells = [this]()
		{
			TArray<UVMPlayerSpell*> VMs;
			if (auto TeamState = ParentState.Pin())
			{
				const int Gold = TeamState->GetGold();
				for (auto Spell : TeamState->GetCurrentSpells())
				{
					auto VM = Spell->MakeViewModel(this);
					VM->SetCanAfford(VM->GetBaseCost() <= Gold);
					VMs.Add(VM);
				}
			}
			UpdateTeamSpells(MoveTemp(VMs));
		};
	State->OnTeamSpellsChanged.AddWeakLambda(this, UpdateSpells);
	UpdateSpells();

	State->OnTeamTaxableGoldChanged.AddUObject(this, &ThisClass::SetTaxableBuildingGold);
	SetTaxableBuildingGold(State->GetTotalTaxableBuildingGold());
}

void UVMGameTeamState::SelectCastle()
{
	if (ensure(ParentState.IsValid()))
	{
		auto Controller = GetWorld()->GetFirstPlayerController<ALordPlayerController>();
		auto Castle = ParentState->GetCastle();
		if (ensure(Controller && Castle))
		{
			auto Selection = Castle->GetComponentByClass<USelectionComponent>();
			if (Selection)
			{
				Controller->SetSelection(Selection);
			}
		}
	}
}

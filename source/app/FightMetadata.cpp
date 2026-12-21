#include "sdk/game/mkutils.h"
#include "FightMetadata.h"

#include "sdk/core/Features.h"
#include "sdk/game/mk12.h"
#include "sdk/game/mk12_enums.h"
#include "sdk/patch/GamePatchManager.h"
#include "AppFeatures.h"
#include "AppSettings.h"

namespace FightMetadata {
	MK12::FKlassicLadderSecretFightData* __fastcall SetupSecretFightConditionsProxy(MK12::FKlassicLadderSecretFightData* mSecretFightData)
	{
		MK12::UKlassicTowerSecretFightData* mKlassicTowerSecretFightInstance = (MK12::UKlassicTowerSecretFightData*)(((uint64_t)(mSecretFightData)) - MK12::KlassicTowerSecretFightDataOffset);

		if (SettingsMgr->ShouldLog(Log::Debug))
		{
			printf("SecretFightData @ %p\n", mSecretFightData);
			printf("KlassicTowerSecretFightData @ %p\n", mKlassicTowerSecretFightInstance);
		}

		MK12::FKlassicLadderSecretFightData* mSecretFightDataRet = MK12::SetupSecretFightConditions(mSecretFightData);

		if (!Features::IsActive(AppFeature::FightMetadataLog))
			return mSecretFightDataRet;

		if (mKlassicTowerSecretFightInstance)
		{
			MK12::FMissionBuildStep_KlassicTowerSecretFight& secretFightRules = mKlassicTowerSecretFightInstance->mSecretFightRulesBuildStep;

			printf("Floyd mDifficultyMaps are ");

			for (int i = 0; i < secretFightRules.mDifficultyMap.ElementsCount; i++)
			{
				printf("%02X ", secretFightRules.mDifficultyMap.Data[i]);
			}

			printf("\n");
		}

		char FightingStatCondition[]		= "LadderSecretFightCondition_FightingStatCondition";
		char MultiFightingStatCondition[]	= "LadderSecretFightCondition_MultiFightingStatCondition";
		char MoveTraceCondition[]			= "LadderSecretFightCondition_MoveTraceConditions";
		char ProfileStatCondition[]			= "LadderSecretFightCondition_ProfileStatCondition";

		// Start deserialization
		for (int i = 0; i < mSecretFightData->mConditions.ElementsCount; i++)
		{
			MK12::FKlassicLadderSecretFightCondition* CurrentCondition = MK12UE::TArrayHelpers::index<MK12::FKlassicLadderSecretFightCondition>(mSecretFightData->mConditions, i);
			if (!CurrentCondition || !CurrentCondition->StructPtrType || !CurrentCondition->StructPtrInstance)
				continue;

			MK12UE::FName* ScriptType = MK12::NameTableIndexToFName(&CurrentCondition->StructPtrType->ScriptClass);
			if (!ScriptType)
				continue;

			printf("Floyd Challenge %d - %s\n\tType %s\n", CurrentCondition->Index, MK12::EnumMaps::Find(MK12::EnumMaps::FloydChallengeMap, CurrentCondition->Index), FNAME_STR(ScriptType));

			if (!CurrentCondition->enable)
			{
				printf("Disabled!");
				continue;
			}

			if (strncmp(ScriptType->Name, FightingStatCondition, ScriptType->GetSize()) == 0)
			{
				MK12::FLadderSecretFightCondition_FightingStatCondition* RetypedCondition = static_cast<MK12::FLadderSecretFightCondition_FightingStatCondition*>(CurrentCondition->StructPtrInstance);
				MK12::Remake::SecretFight::PrintTypedConditions(RetypedCondition);
			}
			else if (strncmp(ScriptType->Name, MultiFightingStatCondition, ScriptType->GetSize()) == 0)
			{
				MK12::FLadderSecretFightCondition_MultiFightingStatCondition* RetypedCondition = static_cast<MK12::FLadderSecretFightCondition_MultiFightingStatCondition*>(CurrentCondition->StructPtrInstance);
				MK12::Remake::SecretFight::PrintTypedConditions(RetypedCondition);
			}
			else if (strncmp(ScriptType->Name, MoveTraceCondition, ScriptType->GetSize()) == 0)
			{
				MK12::FLadderSecretFightCondition_MoveTraceConditions* RetypedCondition = static_cast<MK12::FLadderSecretFightCondition_MoveTraceConditions*>(CurrentCondition->StructPtrInstance);
				MK12::Remake::SecretFight::PrintTypedConditions(RetypedCondition);
			}
			else if (strncmp(ScriptType->Name, ProfileStatCondition, ScriptType->GetSize()) == 0)
			{
				MK12::FLadderSecretFightCondition_ProfileStatCondition* RetypedCondition = static_cast<MK12::FLadderSecretFightCondition_ProfileStatCondition*>(CurrentCondition->StructPtrInstance);
				MK12::Remake::SecretFight::PrintTypedConditions(RetypedCondition);
			}

			if (!CurrentCondition->CanCheckDuringFight)
			{
				printf("* Notification pops up after the match!\n");
			}

			printf("\n");
		}

		return mSecretFightDataRet;
	}

	bool Hook()
	{
		printf("\n==ExtractFightMetadataFromSecretFightSetupStage==\n");

		uint64_t patAddr = GamePatcher->ResolvePattern(AppSettingsMgr->pSecretFightCondPat, "SecretFightConditionSetup");
		if (!patAddr)
			return false;

		//uint8_t SecretFightDataOffset = *((uint8_t*)(CallAddr - 0x5)); // Should point to 0x70
		//MK12::KlassicTowerSecretFightDataOffset = GetOffsetFromOpCode((uint64_t)lpPattern, -0x5, 1);
		//MK12::KlassicTowerSecretFightDataOffset = GetOffsetFromOpCode((uint64_t)lpPattern, +56, 1); // 0x80
		MK12::KlassicTowerSecretFightDataOffset = (uint8_t)ProcessPatch::GetMemberOffset(patAddr + 61); // lea rcx, [rbx+80h] // 0x80
		if (!MK12::KlassicTowerSecretFightDataOffset)
		{
			printfError("[Secret Fight]::offset not found");
			return false;
		}

		GamePatcher->ProxyCallAt(patAddr + 77, SetupSecretFightConditionsProxy, &MK12::SetupSecretFightConditions, PATCH_JUMP, "SecretFightConditionSetup");
		printfSuccess("SecretFightConditionSetup Proxied");

		return true;
	}
}

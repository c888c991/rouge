#pragma once

#include "RougeTypes.h"

namespace RougeCombat
{
	inline TArray<bool> PlanWave(const FWaveRow& Wave, FRandomStream& Random)
	{
		TArray<bool> Elite;
		TArray<int32> Ordinary;
		int32 Count = 0;
		for (int32 Index = 0; Index < Wave.EnemyCount; ++Index)
		{
			if (Elite.Add_GetRef(Random.FRand() < Wave.EliteChance))
			{
				++Count;
			}
			else
			{
				Ordinary.Add(Index);
			}
		}
		while (Count < Wave.EliteCount && !Ordinary.IsEmpty())
		{
			const int32 Pick = Random.RandRange(0, Ordinary.Num() - 1);
			Elite[Ordinary[Pick]] = true;
			Ordinary.RemoveAtSwap(Pick);
			++Count;
		}
		return Elite;
	}

	inline int32 RollGold(const FWaveRow& Wave, const FGreyboxTuningRow& Tuning, FRandomStream& Random)
	{
		return Random.FRand() < Wave.GoldDropChance ? FMath::RoundToInt(Tuning.EnemyGoldDropAmount) : 0;
	}
}

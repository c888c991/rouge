#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "RougeConfigValidator.generated.h"

class UDataTable;

/**
 * 配置表强制校验。所有函数返回 true 表示通过，错误信息写入 OutErrors。
 * 与 Tools/validate_config.py 保持同一套规则，二者应同时通过。
 */
UCLASS()
class ROUGE_API URougeConfigValidator : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** 全量校验，逐项调用下面四个子校验 */
	UFUNCTION(BlueprintCallable, Category = "Rouge|Config")
	static bool ValidateAll(
		const UDataTable* ArchetypeTable,
		const UDataTable* SkillTable,
		const UDataTable* GrowthTable,
		const UDataTable* StateWeightTable,
		const UDataTable* FloorTable,
		const UDataTable* WaveTable,
		const UDataTable* RiskTable,
		const UDataTable* ShopTable,
		TArray<FString>& OutErrors);

	/** 六选一：恰好 6 个非通用流派，每流派恰好 1 个启动技能，启动技能 1 级低强度且不进入普通池 */
	UFUNCTION(BlueprintCallable, Category = "Rouge|Config")
	static bool ValidateSkillDraft(const UDataTable* ArchetypeTable, const UDataTable* SkillTable, TArray<FString>& OutErrors);

	/** 成长参数：基础权重合计 1、主导封顶、保底间隔、三态权重与格子区间连续 */
	UFUNCTION(BlueprintCallable, Category = "Rouge|Config")
	static bool ValidateGrowth(const UDataTable* GrowthTable, const UDataTable* StateWeightTable, TArray<FString>& OutErrors);

	/** 楼层：5 层、普通层 3 波、Boss 层 1 波、层末商店与楼顶撤离点、波次行数与编号连续 */
	UFUNCTION(BlueprintCallable, Category = "Rouge|Config")
	static bool ValidateFloors(const UDataTable* FloorTable, const UDataTable* WaveTable, TArray<FString>& OutErrors);

	/** 风险线：阈值递增、流派存在、缓解品存在且为风险缓解类 */
	UFUNCTION(BlueprintCallable, Category = "Rouge|Config")
	static bool ValidateRiskLines(const UDataTable* RiskTable, const UDataTable* ArchetypeTable, const UDataTable* ShopTable, TArray<FString>& OutErrors);

	/** 灰盒占位调参表（M3 起）：容量、风险增长/缓解、词条概率与效果、武器改造强度；
	 *  与 Tools/validate_config.py 的 check_greybox_tuning 保持同一套规则。 */
	UFUNCTION(BlueprintCallable, Category = "Rouge|Config")
	static bool ValidateGreyboxTuning(const UDataTable* TuningTable, TArray<FString>& OutErrors);
};

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "RougeTypes.h"
#include "RougeTuningLibrary.generated.h"

/**
 * 灰盒占位调参表的唯一读取入口。
 * 表里没有的数值一律从这里读，不允许在别处写死。
 */
UCLASS()
class ROUGE_API URougeTuningLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** 灰盒调参表资产路径（编辑器内导入 DT_GreyboxTuning.csv 后生成） */
	static const TCHAR* GreyboxTuningTablePath;

	/** 读取灰盒调参表；找不到资产时返回结构体默认值并输出警告 */
	UFUNCTION(BlueprintCallable, Category = "Rouge|Tuning")
	static FGreyboxTuningRow GetGreyboxTuning(UObject* WorldContextObject);
};

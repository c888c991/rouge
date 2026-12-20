#include "RougeTuningLibrary.h"

#include "Engine/DataTable.h"
#include "Engine/World.h"

const TCHAR* URougeTuningLibrary::GreyboxTuningTablePath =
	TEXT("/Game/Greybox/Data/DT_GreyboxTuning.DT_GreyboxTuning");

FGreyboxTuningRow URougeTuningLibrary::GetGreyboxTuning(UObject* WorldContextObject)
{
	FGreyboxTuningRow Result;

	const UDataTable* Table = LoadObject<UDataTable>(nullptr, GreyboxTuningTablePath);
	if (!Table)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("未找到灰盒调参表 %s，使用结构体默认值（请在编辑器中导入 Config/Data/DT_GreyboxTuning.csv）"),
			GreyboxTuningTablePath);
		return Result;
	}

	const FGreyboxTuningRow* Row = Table->FindRow<FGreyboxTuningRow>(FName(TEXT("Default")), TEXT("RougeTuningLibrary"));
	if (!Row)
	{
		UE_LOG(LogTemp, Warning, TEXT("灰盒调参表缺少 RowName=Default 的行，使用结构体默认值"));
		return Result;
	}

	return *Row;
}

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GreyboxGameMode.generated.h"

/** 灰盒关卡默认游戏模式：第一人称灰盒角色 */
UCLASS()
class ROUGE_API AGreyboxGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AGreyboxGameMode();
};

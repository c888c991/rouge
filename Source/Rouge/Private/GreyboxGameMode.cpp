#include "GreyboxGameMode.h"

#include "GreyboxCharacter.h"

AGreyboxGameMode::AGreyboxGameMode()
{
	DefaultPawnClass = AGreyboxCharacter::StaticClass();
}

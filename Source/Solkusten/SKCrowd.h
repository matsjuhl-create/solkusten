// Riktiga människor: klär en figur i en slumpad person från Epics City Sample Crowd (MetaHuman-baserad).
// Den osynliga UE5-figuren under sköter animationerna, och personen följer dess skelett.
#pragma once

#include "CoreMinimal.h"

class ACharacter;
class AActor;

namespace SKCrowd
{
	SOLKUSTEN_API AActor* Dress(ACharacter* Character, int32 Seed, bool bWantMale = false);
}

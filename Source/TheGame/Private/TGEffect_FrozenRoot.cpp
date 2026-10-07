#include "TGEffect_FrozenRoot.h"
#include "TGUnit.h"

UTGEffect_FrozenRoot::UTGEffect_FrozenRoot()
{
	BaseDurationRounds = 1; // Заморозка ног длится 1 ход
}

void UTGEffect_FrozenRoot::OnApplied_Implementation(ATGUnit* Target)
{
	if (Target) Target->bIsRooted = true; // Приковали ко льду
}

void UTGEffect_FrozenRoot::OnRemoved_Implementation(ATGUnit* Target)
{
	if (Target) Target->bIsRooted = false; // Оттаял
}
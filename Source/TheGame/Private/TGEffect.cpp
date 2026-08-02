#include "TGEffect.h"

UTGEffect::UTGEffect()
{
	BaseDurationRounds = 1;
	CurrentDuration = 1;
}

// Пустые реализации перенесены сюда, чтобы компилятор не ругался на VTable
void UTGEffect::OnApplied_Implementation(ATGUnit* Target) {}
void UTGEffect::OnTurnStart_Implementation(ATGUnit* Target) {}
void UTGEffect::OnRemoved_Implementation(ATGUnit* Target) {}
#pragma once

#include "Core/Globals/_enum.h" // ActionSkillType

class CHARACTER;

// Per-class skill dispatch: ExecuteSkill routes to one of these by character
// class, and each runs the chosen skill's client-side cast (action, effects,
// network request). Extracted from ZzzInterface.cpp.
namespace GameLogic::Combat
{
    // One skill of each class can be cast while the hero walks: it plays and the hero goes on walking, instead of stopping to cast. Turn it off here.
    extern bool g_bMoveWhileCasting;

    // True while the hero is walking and a skill of that kind is playing (the movement loop keeps the skill animation instead of the walk one).
    extern bool g_bMoveCastActive;

    // The skills which can be cast walking: the Twisting Slash (Blade Knight and Magic Gladiator), the Ice Storm (Soul Master), the Fire Burst (Dark Lord), the Triple Shot (Elf),
    // the Chain Lightning (Summoner) and the Dragon Roar (Rage Fighter).
    bool IsMoveCastSkill(int skill);

    // Until when (GetTickCount) the hero keeps the shield up while it walks: the Defense skill is cast walking and the guard pose stays for as long as the effect of the skill lasts.
    extern unsigned long g_dwShieldUpUntil;

    // How long the shield stays up after the Defense skill, in milliseconds (the duration of its effect on the server).
    constexpr unsigned long ShieldUpMilliseconds = 4000;

    // True when the hero is walking now and the skill is one of the skills above (and the feature is on).
    bool ShouldMoveWhileCasting(CHARACTER* c, int skill);

    void AttackElf(CHARACTER* c, int Skill, float Distance);
    void AttackKnight(CHARACTER* c, ActionSkillType Skill, float Distance);
    void AttackWizard(CHARACTER* c, int Skill, float Distance);
    void AttackCommon(CHARACTER* c, int Skill, float Distance);
}

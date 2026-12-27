#pragma once

#include "Engine/Objects/CharacterEnums.h"

#include "PopupSource.h"

/**
 * @param characterIndex                Index of a character.
 * @param skill                         A skill.
 * @return                              Subject with a popup that describes the skill, its masteries and the character's
 *                                      bonus.
 * @offset 0x417BB5
 */
[[nodiscard]] PopupSubject skillSubject(int characterIndex, Skill skill);

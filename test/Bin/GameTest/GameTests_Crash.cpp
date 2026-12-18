#include <cstdio>

#include "Testing/Game/GameTest.h"

#include "Engine/Engine.h"
#include "Engine/EngineGlobals.h"
#include "Engine/EngineIocContainer.h"
#include "Engine/MapEnums.h"
#include "Engine/Party.h"
#include "Engine/Objects/Actor.h"
#include "Engine/Objects/NPC.h"
#include "Engine/Spells/SpellEnumFunctions.h"
#include "Engine/Tables/NPCTable.h"
#include "Engine/TurnEngine/TurnEngine.h"

#include "GUI/GUIWindow.h"
#include "GUI/UI/UIRest.h"

#include "GameTestCommon.h"

GAME_TEST(Crashes, QuixoteTurnInFromHirelingPanel) {
    // Turning in Sir Charles Quixote's Wromthrax quest from the hireling panel aborts the game.
    game.startNewGame();
    game.teleportTo(MAP_ERATHIA, Vec3f(-9750, 8640, 480), 0); // In front of Quixote's residence.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressGuiButton("HouseNpcDialogue_Option0"); // His first topic, he joins the party.
    game.tick();
    ASSERT_TRUE(pNPCStats->pNPCData[17].flags & NPC_HIRED);
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick(2);
    pParty->_questBits.set(QBIT_WROMTHRAX_KILLED); // Wromthrax is dead.
    game.pressGuiButton("Game_Hireling2"); // Margaret is the first hireling, Quixote the second.
    game.tick(2);
    game.pressGuiButton("NpcDialogue_Option0"); // The turn-in topic dismisses him while his dialogue is open.
    game.tick(2);
}

GAME_TEST(Crashes, PartyDiesInRestScreen) {
    // Burning to death on lava while waiting in the rest screen aborts the game.
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    game.teleportTo(MAP_PIT, Vec3f(-7300, -11300, 1), 0); // On the lava floor.
    game.pressAndReleaseKey(PlatformKey::KEY_R);
    game.tick();
    ASSERT_EQ(current_screen_type, SCREEN_REST);
    for (int i = 0; i < 500; i++) {
        if (current_screen_type == SCREEN_REST && currentRestType == REST_NONE)
            game.pressGuiButton("Rest_WaitTillDawn");
        game.tick();
    }
}

GAME_TEST(Crashes, SpellbookKeyWhileResting) {
    // Pressing the spellbook key while the party sleeps aborts the game.
    game.startNewGame();
    game.pressAndReleaseKey(PlatformKey::KEY_R);
    game.tick();
    game.pressGuiButton("Rest_RestAndHeal");
    game.tick(4);
    game.pressAndReleaseKey(PlatformKey::KEY_C);
    game.tick();
}

GAME_TEST(Crashes, TurnBasedArmageddonWipesParty) {
    // Armageddon in turn-based mode that takes down the whole party aborts the game.
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    for (Character &character : pParty->pCharacters)
        character.health = 5;
    Character &caster = pParty->pCharacters[3];
    caster.setSkillValue(SKILL_DARK, CombinedSkillValue(10, MASTERY_GRANDMASTER));
    caster.bHaveSpell[SPELL_DARK_ARMAGEDDON] = true;
    caster.mana = 100;
    game.pressAndReleaseKey(PlatformKey::KEY_RETURN);
    for (int i = 0; i < 100; i++) { // Pass until it's the caster's turn.
        if (pParty->hasActiveCharacter() && !pParty->activeCharacter().timeToRecovery) {
            if (pParty->activeCharacterIndex() == 3)
                break;
            game.pressAndReleaseKey(PlatformKey::KEY_B);
        }
        game.tick();
    }
    game.castQuickSpell(3, SPELL_DARK_ARMAGEDDON);
    game.tick(300);
}

GAME_TEST(Crashes, SpellbookUpOnEmptyPage) {
    // Up on a spellbook page with no spells, opened from a page with many, crashes on a null button.
    game.startNewGame();
    Character &sorcerer = pParty->pCharacters[3];
    for (SpellId spell : spellsForMagicSchool(MAGIC_SCHOOL_FIRE))
        sorcerer.bHaveSpell[spell] = true; // Every Fire book read.
    sorcerer.setSkillValue(SKILL_WATER, CombinedSkillValue::novice()); // Water learned, no Water book yet.
    game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_4);
    game.tick();
    game.pressGuiButton("Game_CastSpell");
    game.tick();
    game.pressGuiButton("SpellBook_School2"); // The empty Water page.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_UP);
    game.tick();
}

GAME_TEST(Crashes, AbandonedKeyRebind) {
    // Leaving the key bindings screen while it waits for a key writes into the freed window on every later key press.
    game.startNewGame();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick(2);
    game.pressAndReleaseButton(BUTTON_LEFT, 348, 175); // Options.
    game.tick(2);
    game.pressAndReleaseButton(BUTTON_LEFT, 126, 160); // Keyboard.
    game.tick(2);
    game.pressAndReleaseButton(BUTTON_LEFT, 164, 158); // Rebind "Forward".
    game.tick(2);
    game.pressAndReleaseButton(BUTTON_LEFT, 348, 322); // Return, without pressing a key.
    game.tick(2);
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick(2);
}

GAME_TEST(Crashes, QuickSaveAndQuickLoadTogether) {
    // A quick save made in the frame of a quick load aborts the game every time it's loaded.
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    game.pressAndReleaseKey(PlatformKey::KEY_F5); // Quick save on Emerald Island.
    game.tick();
    game.teleportTo(MAP_SMALL_HOUSE, Vec3f(0, 640, 1), 0);
    game.pressAndReleaseKey(PlatformKey::KEY_F9);
    game.pressAndReleaseKey(PlatformKey::KEY_F5); // Same frame: saves Small House with the loaded party's position.
    game.tick();
    game.skipLoadingScreen();
    game.tick();
    fmt::println("first load fine, map={}", static_cast<int>(engine->_currentLoadedMapId));
    game.pressAndReleaseKey(PlatformKey::KEY_F9);
    game.tick();
    game.skipLoadingScreen();
    game.tick(2);
}

GAME_TEST(Crashes, InventoryThenBookKey) {
    // The calendar key one frame after the inventory key reads a freed button.
    game.startNewGame();
    game.pressAndReleaseKey(PlatformKey::KEY_I);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_T);
    game.tick(2);
}

GAME_TEST(Crashes, LloydsBeaconSlotDoubleClick) {
    // A second click on a Lloyd's Beacon slot one frame after the first spends the mana twice and aborts the game.
    game.startNewGame();
    Character &caster = pParty->pCharacters[3];
    caster.setSkillValue(SKILL_WATER, CombinedSkillValue(10, MASTERY_GRANDMASTER));
    caster.bHaveSpell[SPELL_WATER_LLOYDS_BEACON] = true;
    caster.mana = 45; // Enough for one beacon.
    game.castSpell(3, SPELL_WATER_LLOYDS_BEACON);
    game.tick(2);
    game.doubleClickGuiButton("LloydsBook_Slot0");
    game.tick(2);
}

GAME_TEST(Crashes, ReanimateTargetAndDigitTogether) {
    // Picking a monster for Reanimate and pressing a character's digit in the same frame crashes on a null window.
    game.startNewGame();
    Actor *rat = game.spawnMonster(pParty->pos + Vec3f(0, 400, 0), MONSTER_RAT_A, SPAWN_DUMMY);
    Character &caster = pParty->pCharacters[3];
    caster.setSkillValue(SKILL_DARK, CombinedSkillValue(10, MASTERY_NOVICE));
    caster.bHaveSpell[SPELL_DARK_REANIMATE] = true;
    caster.mana = 100;
    game.castSpell(3, SPELL_DARK_REANIMATE);
    game.tick();
    game.pointMouseAtActor(rat->id);
    game.pressAndReleaseButton(BUTTON_LEFT);
    game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_1);
    game.tick(2);
}

GAME_TEST(Crashes, SpellbookCastAndTabTogether) {
    // Casting from the spellbook and pressing Tab in the same frame crashes on a null spellbook.
    game.startNewGame();
    game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_4);
    game.tick();
    game.pressGuiButton("Game_CastSpell");
    game.tick();
    game.pressGuiButton("SpellBook_Spell0"); // Select.
    game.tick();
    game.pressGuiButton("SpellBook_Spell0"); // Cast, the book closes.
    game.pressAndReleaseKey(PlatformKey::KEY_TAB);
    game.tick(2);
}

GAME_TEST(Crashes, LloydsRecallAndQuestKeyTogether) {
    // Recalling a Lloyd's Beacon and pressing the quest book key in the same frame crashes on a null window.
    game.startNewGame();
    pParty->setHoldingItem(Item(ITEM_SCROLL_LLOYDS_BEACON));
    game.pressGuiButton("Game_Character4", BUTTON_RIGHT);
    game.tick(3);
    game.pressGuiButton("LloydsBook_Slot0"); // Set beacon 0.
    game.tick(2);
    game.tick(100); // Recovery.
    pParty->setHoldingItem(Item(ITEM_SCROLL_LLOYDS_BEACON));
    game.pressGuiButton("Game_Character4", BUTTON_RIGHT);
    game.tick(3);
    game.pressAndReleaseButton(BUTTON_LEFT, 435, 66); // Recall Beacon tab.
    game.tick();
    game.pressGuiButton("LloydsBook_Slot0");
    game.pressAndReleaseKey(PlatformKey::KEY_Q);
    game.tick(2);
}

GAME_TEST(Crashes, InventoryThenQuickLoad) {
    // The quick load key one frame after the inventory key aborts the game.
    game.startNewGame();
    game.pressAndReleaseKey(PlatformKey::KEY_F5);
    game.tick(2);
    game.pressAndReleaseKey(PlatformKey::KEY_I);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_F9);
    game.tick(10);
}

GAME_TEST(Crashes, TurnBasedLastStepAndEscape) {
    // Escape on the frame of the last turn-based movement step reads past the movement icon table.
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    engine->config->debug.NoActors.setValue(false);
    game.pressAndReleaseKey(PlatformKey::KEY_RETURN);
    for (int i = 0; i < 200 && pTurnEngine->turn_stage != TE_MOVEMENT; ++i) {
        if (pTurnEngine->turn_stage == TE_ATTACK && pParty->hasActiveCharacter() && !pParty->activeCharacter().timeToRecovery)
            game.pressAndReleaseKey(PlatformKey::KEY_B);
        game.tick();
    }
    ASSERT_EQ(pTurnEngine->turn_stage, TE_MOVEMENT);
    game.tick(10);
    for (int i = 0; i < 4; ++i) {
        game.pressAndReleaseKey(PlatformKey::KEY_UP);
        game.tick();
    }
    game.pressAndReleaseKey(PlatformKey::KEY_UP); // The last step...
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE); // ...and the game menu in the same frame.
    game.tick(2);
}

GAME_TEST(Crashes, ZombieCharacterScreen) {
    // Opening the character screen of a party member raised by Reanimate writes past the paperdoll feet table.
    game.startNewGame();
    Character &target = pParty->pCharacters[0];
    target.SetCondition(CONDITION_DEAD, 0);
    Character &caster = pParty->pCharacters[3];
    caster.setSkillValue(SKILL_DARK, CombinedSkillValue(10, MASTERY_NOVICE));
    caster.bHaveSpell[SPELL_DARK_REANIMATE] = true;
    caster.mana = 100;
    game.castSpell(3, SPELL_DARK_REANIMATE);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_1); // Reanimate the dead character, who gets a zombie face.
    game.tick(100);
    game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_1); // Select the zombie...
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_1); // ...and open the character screen.
    game.tick(2);
}

GAME_TEST(Crashes, InventoryAndQuestKeysThenArrow) {
    // The inventory and quest book keys in one frame, then an arrow key, run a book handler on the character screen.
    game.startNewGame();
    game.pressAndReleaseKey(PlatformKey::KEY_I); // Handled a frame later.
    game.pressAndReleaseKey(PlatformKey::KEY_Q); // Opens the quest book now.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_RIGHT); // Next page, queued after the inventory that replaces the book.
    game.tick(2);
}

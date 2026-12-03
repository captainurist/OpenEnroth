#include <algorithm>
#include <set>
#include <string>
#include <utility>

#include "Testing/Game/GameTest.h"

#include "Engine/Engine.h"
#include "Engine/EngineIocContainer.h"
#include "Engine/MapEnums.h"
#include "Engine/Party.h"
#include "Engine/SpellFxRenderer.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Objects/Actor.h"
#include "Engine/Objects/MonsterEnumFunctions.h"

#include "GUI/UI/UIDialogue.h"
#include "GUI/UI/UIHouses.h"

#include "Library/Serialization/Serialization.h"

#include "GameTestCommon.h"

// 3000

GAME_TEST(Issues, Issue3002) {
    // Human peasants with a generated name and profession had elf portraits.
    test.prepareForNextTest(10, RANDOM_ENGINE_MERSENNE_TWISTER); // Short frames keep wandering peasants under the cursor.
    auto speakerTape = tapes.custom([] { return houseNpcs.empty() ? -1 : speakingNpcId; });
    auto texturesTape = tapes.hudTextures();
    auto portraitTape = tapes.custom([] { return houseNpcs.empty() ? std::string() : houseNpcs[0].icon->name(); });
    game.startNewGame();
    test.startTaping();
    pParty->_questBits.set(QBIT_EMERALD_ISLAND_MARGARET_TOUR_OFF); // Margaret's tour hints fire where the party lands.

    AccessibleVector<int> expectedSpeakers = {-1};
    std::set<Sex> sexes;
    for (const Actor &peasant : pActors) {
        if (peasant.npcId < 5000)
            continue; // Ids from 5000 up are the NPCs rolled on map load.
        SCOPED_TRACE(fmt::format("actorId={}", peasant.id));
        MonsterType monsterType = monsterTypeForMonsterId(peasant.monsterInfo.id);
        ASSERT_EQ(raceForMonsterType(monsterType), RACE_HUMAN);
        Sex sex = sexForMonsterType(monsterType);
        auto [minPortrait, maxPortrait] = sex == SEX_MALE ? std::pair(2, 100) : std::pair(201, 250);

        game.teleportTo(MAP_EMERALD_ISLAND, peasant.pos - Vec3f(300, 0, 0), 0);
        game.pointMouseAtActor(peasant.id);
        game.pressAndReleaseButton(BUTTON_LEFT);
        game.tick();
        EXPECT_CONTAINS(texturesTape.back(), portraitTape.back());
        int portrait = fromString<int>(portraitTape.back().substr(3)); // Portrait textures are named "npc" plus the portrait id.
        EXPECT_GE(portrait, minPortrait);
        EXPECT_LE(portrait, maxPortrait);

        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
        game.tick();
        expectedSpeakers.push_back(peasant.npcId);
        expectedSpeakers.push_back(-1);
        sexes.insert(sex);
    }

    EXPECT_EQ(speakerTape, expectedSpeakers);
    EXPECT_EQ(sexes, std::set({SEX_MALE, SEX_FEMALE}));
}

GAME_TEST(Issues, Issue3009) {
    // A Divine Restoration potion used on another character's portrait cured the character holding it instead.
    game.startNewGame();
    for (int i = 0; i < 3; i++)
        pParty->pCharacters[i].SetCondition(CONDITION_WEAK, 0);

    auto weakTape = charTapes.haveConditions(CONDITION_WEAK);
    auto activeTape = tapes.activeCharacterIndex();
    auto heldItemTape = tapes.custom([] { return pParty->pPickedItem.itemId; });
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_3);
    game.tick();
    pParty->setHoldingItem(Item(ITEM_POTION_DIVINE_RESTORATION));
    game.pressGuiButton("Game_Character1", BUTTON_RIGHT); // Use the potion on the first character's portrait.
    game.tick();

    EXPECT_EQ(weakTape, tape({true, true, true, false}, {false, true, true, false})); // Only the first character is cured.
    EXPECT_EQ(activeTape, tape(2, 0)); // The third character used the potion and went into recovery.
    EXPECT_EQ(heldItemTape, tape(ITEM_NULL)); // The potion is gone in the frame it was picked up in.
}

GAME_TEST(Issues, Issue3015) {
    // With spawn_count_multiplier at 2, neither Tolberti carried the Control Cube.
    auto mapTape = tapes.map();
    auto tolbertiCountTape = tapes.custom([] { return std::ranges::count(pActors, MONSTER_BLASTERGUY_A, [](const Actor &actor) { return actor.monsterInfo.id; }); });
    auto cubeCarriersTape = tapes.custom([] {
        AccessibleVector<MonsterId> result;
        for (const Actor &actor : pActors)
            if (actor.carriedItemId == ITEM_QUEST_CONTROL_CUBE)
                result.push_back(actor.monsterInfo.id);
        return result;
    });
    auto cubeTape = tapes.hasItem(ITEM_QUEST_CONTROL_CUBE);
    auto blasterTape = tapes.hasItem(ITEM_BLASTER);
    engine->config->gameplay.SpawnCountMultiplier.setValue(2);
    game.startNewGame();
    test.startTaping();
    pParty->_questBits.set(QBIT_TOLBERTI_ASSASSINATION_ACTIVE); // Without it the door opens the Hostel.
    game.teleportTo(MAP_PIT, Vec3f(-7558, -6672, 59), 180); // In front of Tolberti's door.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressGuiButton("Transition_Yes");
    game.skipLoadingScreen();
    ASSERT_EQ(mapTape, tape(MAP_EMERALD_ISLAND, MAP_PIT, MAP_SMALL_HOUSE));

    for (const Actor &actor : pActors)
        if (actor.monsterInfo.id == MONSTER_BLASTERGUY_A)
            Actor::Die(actor.id);
    game.tick(6); // Both Tolbertis fall dead.
    game.teleportTo(MAP_SMALL_HOUSE, Vec3f(-15616, 880, 0), 270); // Next to the bodies.
    for (const Actor &actor : pActors) {
        if (actor.monsterInfo.id != MONSTER_BLASTERGUY_A)
            continue;
        game.pointMouseAtActor(actor.id);
        game.pressAndReleaseButton(BUTTON_LEFT);
        game.tick();
    }

    EXPECT_EQ(tolbertiCountTape, tape(0, 2));
    EXPECT_EQ(cubeCarriersTape, tape<MonsterId>({}, {MONSTER_BLASTERGUY_B, MONSTER_BLASTERGUY_A}, {MONSTER_BLASTERGUY_B}));
    EXPECT_EQ(cubeTape, tape(false, true));
    EXPECT_EQ(blasterTape, tape(false, true));
}

GAME_TEST(Issues, Issue3038) {
    // A sparkle over a portrait kept playing after a new game was started.
    auto animTape = tapes.custom([] { return EngineIocContainer::ResolveSpellFxRenderer()->pCharacterBuffs[0].bRender != 0; });
    game.startNewGame();
    test.startTaping();
    pParty->setHoldingItem(Item(ITEM_HORSESHOE));
    game.pressGuiButton("Game_Character1", BUTTON_RIGHT); // Use the horseshoe on the first character, which starts a sparkle.
    game.tick();
    game.startNewGame();

    EXPECT_EQ(animTape, tape(true, false));
}

GAME_TEST(Issues, Issue3049) {
    // Break Weapon never broke a weapon, and crashed the game when the character had none.
    for (bool armed : {true, false}) {
        test.prepareForNextTest(100, RANDOM_ENGINE_MERSENNE_TWISTER);
        auto specialAttackTape = tapes.specialAttacks();
        auto brokenTape = tapes.custom([] {
            for (InventoryEntry entry : pParty->pCharacters[0].inventory.equipment())
                if (entry->IsBroken())
                    return entry->itemId;
            return ITEM_NULL;
        });

        engine->config->debug.NoActors.setValue(true);
        game.startNewGame();
        test.startTaping();
        prepareForBattleTest();

        Character &knight = pParty->pCharacters[0];
        knight.inventory.clear();
        if (armed)
            knight.inventory.equip(ITEM_SLOT_MAIN_HAND, Item(ITEM_CRUDE_LONGSWORD)); // A common weapon with no damage bonus can't be saved at zero luck.

        engine->config->debug.NoActors.setValue(false);
        game.spawnMonster(pParty->pos + Vec3f(0, 700, 0), MONSTER_GOLEM_B);
        game.tick(200); // The golem walks up and swings.

        ASSERT_TRUE(specialAttackTape.flatten().contains(SPECIAL_ATTACK_BREAK_WEAPON)); // A golem hit triggered Break Weapon.
        EXPECT_EQ(brokenTape, armed ? tape(ITEM_NULL, ITEM_CRUDE_LONGSWORD) : tape(ITEM_NULL));
    }
}

#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>
#include <typeinfo>
#include <vector>

#include "Testing/Game/GameTest.h"

#include "Engine/Engine.h"
#include "Engine/EngineGlobals.h"
#include "Engine/MapEnums.h"
#include "Engine/Party.h"
#include "Engine/Tables/ItemTable.h"

#include "GUI/GUIButton.h"
#include "GUI/GUIWindow.h"

#include "GameTestCommon.h"

struct MonkeySpot {
    MapId map;
    Vec3f pos;
    int yaw;
};

static const std::vector<MonkeySpot> monkeySpots = {
    {MAP_EMERALD_ISLAND, Vec3f(2386, 9696, 960), 180},
    {MAP_EMERALD_ISLAND, Vec3f(11008, 34, 193), 90},
    {MAP_EMERALD_ISLAND, Vec3f(11648, 7430, 96), 90},
    {MAP_EMERALD_ISLAND, Vec3f(13510, 4480, 128), 0},
    {MAP_EMERALD_ISLAND, Vec3f(16154, 8560, 128), 180},
    {MAP_HARMONDALE, Vec3f(-5858, 10324, 0), 0},
    {MAP_HARMONDALE, Vec3f(-13376, 13374, 64), 90},
    {MAP_HARMONDALE, Vec3f(-5184, 13370, 0), 270},
    {MAP_HARMONDALE, Vec3f(-18118, 12544, 480), 180},
    {MAP_ERATHIA, Vec3f(-528, 5710, 1440), 90},
    {MAP_TULAREAN_FOREST, Vec3f(-11514, -10816, 1344), 0},
    {MAP_TULAREAN_FOREST, Vec3f(-12992, -6906, 1344), 90},
    {MAP_TULAREAN_FOREST, Vec3f(-2638, -6646, 1152), 312},
    {MAP_TATALIA, Vec3f(17920, 16652, 3120), 90},
    {MAP_TATALIA, Vec3f(19174, 15056, 3040), 0},
    {MAP_STONE_CITY, Vec3f(-425, -1461, 0), 225},
    {MAP_STONE_CITY, Vec3f(3904, -3334, -5), 270},
    {MAP_MOUNT_NIGHON, Vec3f(5894, -11456, 576), 0},
    {MAP_DEYJA, Vec3f(-19150, 14456, 0), 180},
    {MAP_PIT, Vec3f(3398, -7952, 59), 0},
    {MAP_ARENA, Vec3f(3840, 2810, 193), 270},
    {MAP_MERCENARY_GUILD, Vec3f(896, 2700, 1), 270},
    {MAP_COLONY_ZOD, Vec3f(-13048, 10448, 1400), 180},
    {MAP_CASTLE_HARMONDALE, Vec3f(-3770, 1664, 0), 0},
    {MAP_TULAREAN_CAVES, Vec3f(6380, 5680, 1528), 0},
    {MAP_HIDDEN_TOMB, Vec3f(-300, 64, 1), 0},
};

static const std::vector<PlatformKey> monkeyKeys = {
    PlatformKey::KEY_ESCAPE, PlatformKey::KEY_ESCAPE, PlatformKey::KEY_RETURN, PlatformKey::KEY_SPACE, PlatformKey::KEY_SPACE,
    PlatformKey::KEY_TAB, PlatformKey::KEY_DIGIT_1, PlatformKey::KEY_DIGIT_2, PlatformKey::KEY_DIGIT_3, PlatformKey::KEY_DIGIT_4,
    PlatformKey::KEY_DIGIT_5, PlatformKey::KEY_DIGIT_6, PlatformKey::KEY_A, PlatformKey::KEY_B, PlatformKey::KEY_C, PlatformKey::KEY_D,
    PlatformKey::KEY_H, PlatformKey::KEY_I, PlatformKey::KEY_L, PlatformKey::KEY_M, PlatformKey::KEY_N, PlatformKey::KEY_O,
    PlatformKey::KEY_R, PlatformKey::KEY_S, PlatformKey::KEY_T, PlatformKey::KEY_U, PlatformKey::KEY_X, PlatformKey::KEY_Y,
    PlatformKey::KEY_Z, PlatformKey::KEY_UP, PlatformKey::KEY_DOWN, PlatformKey::KEY_LEFT, PlatformKey::KEY_RIGHT,
    PlatformKey::KEY_PAGEUP, PlatformKey::KEY_PAGEDOWN, PlatformKey::KEY_HOME, PlatformKey::KEY_END, PlatformKey::KEY_INSERT,
    PlatformKey::KEY_DELETE, PlatformKey::KEY_ADD, PlatformKey::KEY_SUBTRACT, PlatformKey::KEY_LEFTBRACKET, PlatformKey::KEY_RIGHTBRACKET,
    PlatformKey::KEY_F5, PlatformKey::KEY_F9, PlatformKey::KEY_BACKSPACE, PlatformKey::KEY_CONTROL,
};

static int envInt(const char *name, int fallback) {
    const char *value = std::getenv(name);
    return value ? std::atoi(value) : fallback;
}

static void monkeySetup(std::mt19937 &rng) {
    pParty->SetGold(200000);
    for (Character &character : pParty->pCharacters) {
        for (int i = 0; i < 8; i++) {
            Item item;
            pItemTable->generateItem(static_cast<ItemTreasureLevel>(1 + rng() % 6), RANDOM_ITEM_ANY, &item);
            character.inventory.tryAdd(item);
        }
    }
}

GAME_TEST(Monkey, RandomInput) {
    // Random input from a new game, to find crashes a player can reach.
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    int seed = envInt("MONKEY_SEED", 1);
    int steps = envInt("MONKEY_STEPS", 3000);
    bool allMagic = envInt("MONKEY_ALLMAGIC", 1);
    std::mt19937 rng(seed);
    auto chance = [&](int percent) { return static_cast<int>(rng() % 100) < percent; };
    engine->config->debug.AllMagic.setValue(allMagic);
    game.startNewGame();
    monkeySetup(rng);

    bool trace = envInt("MONKEY_TRACE", 0);
    for (int step = 0; step < steps; step++) {
        if (trace) {
            const char *menu = pGUIWindow_CurrentMenu ? typeid(*pGUIWindow_CurrentMenu).name() : "-";
            int active = pParty->hasActiveCharacter() ? pParty->activeCharacterIndex() : -1;
            fmt::println("T{} menu={} state={} screen={} pending={} map={} active={} tb={}", step, menu, static_cast<int>(uGameState),
                         static_cast<int>(current_screen_type), engine->_pendingTransition.has_value(), static_cast<int>(engine->_currentLoadedMapId),
                         active, pParty->bTurnBasedModeOn);
        }
        if (trace) {
            std::string chars;
            for (const Character &c : pParty->pCharacters)
                chars += fmt::format("[hp={} act={} rec={} cond={}] ", c.health, c.CanAct(), c.timeToRecovery.ticks(), static_cast<int>(c.GetMajorConditionIdx()));
            fmt::println("C{} pos={},{},{} {}", step, pParty->pos.x, pParty->pos.y, pParty->pos.z, chars);
        }
        if (GetCurrentMenuID() != MENU_NONE) {
            fmt::println("M{} restart from menu {}", step, static_cast<int>(GetCurrentMenuID()));
            game.startNewGame();
            monkeySetup(rng);
            continue;
        }

        bool inMenu = current_screen_type == SCREEN_MENU || current_screen_type == SCREEN_OPTIONS || current_screen_type == SCREEN_VIDEO_OPTIONS ||
                      current_screen_type == SCREEN_KEYBOARD_OPTIONS || current_screen_type == SCREEN_SAVEGAME || current_screen_type == SCREEN_LOADGAME;
        if (inMenu && chance(60)) {
            fmt::println("M{} key ESCAPE (menu) screen={}", step, static_cast<int>(current_screen_type));
            game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
            game.tick();
            continue;
        }

        int roll = rng() % 100;
        if (roll < 15) {
            int n = 1 + rng() % 4;
            fmt::println("M{} tick {}", step, n);
            game.tick(n);
        } else if (roll < 42) {
            PlatformKey key = monkeyKeys[rng() % monkeyKeys.size()];
            fmt::println("M{} key {} screen={}", step, toString(key), static_cast<int>(current_screen_type));
            game.pressAndReleaseKey(key);
            game.tick();
        } else if (roll < 75) {
            std::vector<GUIButton *> buttons;
            for (GUIWindow *window : lWindowList)
                for (GUIButton *button : window->vButtons)
                    buttons.push_back(button);
            Pointi point;
            if (!buttons.empty() && chance(75)) {
                GUIButton *button = buttons[rng() % buttons.size()];
                point = button->rect.center();
                fmt::println("M{} click '{}' at {},{} screen={}", step, button->id, point.x, point.y, static_cast<int>(current_screen_type));
            } else {
                point = Pointi(rng() % 640, rng() % 480);
                fmt::println("M{} click at {},{} screen={}", step, point.x, point.y, static_cast<int>(current_screen_type));
            }
            if (chance(10)) {
                game.pressAndReleaseButton(BUTTON_LEFT, point);
                game.tick();
                game.pressButton(BUTTON_LEFT, point, true);
                game.releaseButton(BUTTON_LEFT, point);
                fmt::println("M{} doubleclick", step);
            } else {
                game.pressAndReleaseButton(BUTTON_LEFT, point);
            }
            game.tick();
        } else if (roll < 84) {
            Pointi point(rng() % 640, rng() % 480);
            int hold = 1 + rng() % 3;
            fmt::println("M{} rightclick at {},{} hold {} screen={}", step, point.x, point.y, hold, static_cast<int>(current_screen_type));
            game.pressButton(BUTTON_RIGHT, point);
            game.tick(hold);
            game.releaseButton(BUTTON_RIGHT, point);
            game.tick();
        } else if (roll < 90) {
            static const PlatformKey moves[] = {PlatformKey::KEY_UP, PlatformKey::KEY_DOWN, PlatformKey::KEY_LEFT, PlatformKey::KEY_RIGHT};
            PlatformKey key = moves[rng() % 4];
            int hold = 3 + rng() % 25;
            fmt::println("M{} hold {} for {}", step, toString(key), hold);
            game.pressKey(key);
            game.tick(hold);
            game.releaseKey(key);
            game.tick();
        } else if (roll < 95) {
            game.tick(2);
            if (current_screen_type == SCREEN_GAME && !pParty->bTurnBasedModeOn && !engine->_pendingTransition && uGameState == GAME_STATE_PLAYING &&
                lWindowList.size() == 1) {
                const MonkeySpot &spot = monkeySpots[rng() % monkeySpots.size()];
                fmt::println("M{} teleport {} {},{},{} {}", step, static_cast<int>(spot.map), spot.pos.x, spot.pos.y, spot.pos.z, spot.yaw);
                game.teleportTo(spot.map, spot.pos, spot.yaw);
                game.tick();
                if (chance(70)) {
                    fmt::println("M{} key SPACE (enter)", step);
                    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
                    game.tick();
                }
            }
        } else {
            PlatformKey key = monkeyKeys[rng() % monkeyKeys.size()];
            Pointi point(rng() % 640, rng() % 480);
            fmt::println("M{} key {} + click {},{} same frame screen={}", step, toString(key), point.x, point.y, static_cast<int>(current_screen_type));
            game.pressAndReleaseKey(key);
            game.pressAndReleaseButton(BUTTON_LEFT, point);
            game.tick();
        }
    }
}

#include "LoadGameScreen.h"

#include "Engine/AssetsManager.h"
#include "Engine/Localization.h"
#include "Engine/SaveLoad.h"

#include "Library/Logger/Logger.h"

#include "Media/Audio/AudioPlayer.h"

#include "SaveLoadScreen.h"

LoadGameScreen::LoadGameScreen(bool ingame) : SaveLoadScreen(SCREEN_LOADGAME, ingame) {
    _reading.setFont(assets->pFontSmallnum.get());
    _reading.setText(localization->str(LSTR_READING));
    _dialog.addChild(&_reading, {17, 191});
    _readTimer.timeout().connect(this, &LoadGameScreen::readSlots);
    _readTimer.startAfterPaint(); // Reading many saves takes a while.

    _slotList.slotDoubleClicked().connect(this, [this] { _saveLoad.click(); });
    _saveLoad.clicked().connect(this, [this] {
        if (checkSelectedSlot())
            _loadChosen.emit(selectedSlot().fileName);
    });
    updateWidgets();
}

void LoadGameScreen::escape() {
    _closeRequested.emit();
}

void LoadGameScreen::quickLoad() {
    if (_readTimer.isActive())
        readSlots(); // The key can come before the menu has read the saves.

    if (!selectSlot(getCurrentQuickSave())) {
        MM_ERROR("LoadGameScreen: no quick save could be found!");
        pAudioPlayer->playUISound(SOUND_error);
    } else if (checkSelectedSlot()) {
        pAudioPlayer->playUISound(SOUND_StartMainChoice02);
        _loadChosen.emit(selectedSlot().fileName);
    }
}

void LoadGameScreen::readSlots() {
    _readTimer.stop();
    _reading.setVisible(false);
    setSlots(loadMenuSlots());
}

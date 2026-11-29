#include "Player.h"
#include <LittleFS.h>

using namespace HardwareConfig;

BuzzerPlayer player;

// Start & Volume

void BuzzerPlayer::begin() {
    _playerMutex = xSemaphoreCreateMutex();
    _tocando = false;
    _posicao = 0;
    _msPorBatida = 500;
    _tempoMusicaDecorrido = 0;
    _modoMidiAoVivo = false;
    _notasAtivas = 0;

    for (uint8_t i = 0; i < NUM_BUZZERS; i++) {
        _midiAtivos[i] = 255;
        _midiAge[i] = 0;
    }

    _hal.begin();
    Serial.println("[BuzzerPlayer] HAL e RMT inicializados.");

    xTaskCreatePinnedToCore(
        BuzzerPlayer::taskWrapper,
        "MusicaTask",
        4096,
        this,
        1,
        nullptr,
        0
    );
}

void BuzzerPlayer::setVolumeGlobal(int porcentagem) {
    _hal.setGlobalVolume(porcentagem);
}

int BuzzerPlayer::getVolumeGlobal() {
    return _hal.getGlobalVolume();
}


// Controle de Reprodução

void BuzzerPlayer::carregarMusica(const String& caminho) {
    stop();

    File file = LittleFS.open(caminho, "r");
    if (!file) return;

    size_t size = file.size();

    if (_playerMutex) xSemaphoreTake(_playerMutex, portMAX_DELAY);
    _bufferMusica.clear();
    _bufferMusica.resize(size);
    if (size > 0) {
        file.read(_bufferMusica.data(), size);
    }
    _posicao = 0;
    if (_playerMutex) xSemaphoreGive(_playerMutex);

    file.close();
}

void BuzzerPlayer::play() {
    if (_playerMutex) xSemaphoreTake(_playerMutex, portMAX_DELAY);
    if (!_bufferMusica.empty()) {
        _tempoMusicaDecorrido = 0;
        _tocando = true;
    }
    if (_playerMutex) xSemaphoreGive(_playerMutex);
}

void BuzzerPlayer::pause() {
    _tocando = false;
    _tempoMusicaDecorrido = 0;
    _hal.silenceAll();
}

void BuzzerPlayer::stop() {
    _tocando = false;
    _posicao = 0;
    _msPorBatida = 500;
    _tempoMusicaDecorrido = 0;
    _hal.silenceAll();
}

void BuzzerPlayer::toggle() {
    if (_tocando) pause();
    else play();
}

bool BuzzerPlayer::isPlaying() {
    return _tocando;
}

size_t BuzzerPlayer::getPosition() {
    return _posicao;
}


// TASK DO SEQUENCIADOR

void BuzzerPlayer::taskWrapper(void* _this) {
    static_cast<BuzzerPlayer*>(_this)->musicaTask();
}

void BuzzerPlayer::musicaTask() {
    while (true) {
        if (!_tocando) {
            vTaskDelay(pdMS_TO_TICKS(30));
            continue;
        }

        uint8_t cmd = 0xF0;
        uint8_t arg1 = 0;
        uint8_t arg2 = 0;
        size_t posInicio = 0;
        bool valido = false;

        if (_playerMutex) xSemaphoreTake(_playerMutex, portMAX_DELAY);

        if (_tocando && !_bufferMusica.empty() && _posicao < _bufferMusica.size()) {
            posInicio = _posicao;
            cmd = _bufferMusica[_posicao++];
            valido = true;

            if (cmd == 0xF0) {
                // Fim da música
            }
            else if (cmd == 0xE0 || (cmd & 0xF0) == 0x90) {
                if (_posicao + 1 < _bufferMusica.size()) {
                    arg1 = _bufferMusica[_posicao++];
                    arg2 = _bufferMusica[_posicao++];
                } else {
                    valido = false;
                }
            }
            else if ((cmd & 0xF0) == 0x80) {
                // Note Off de 1 byte (canal no nibble inferior)
            }
            else if (cmd < 0x80) {
                if (_posicao < _bufferMusica.size()) {
                    arg1 = _bufferMusica[_posicao++];
                } else {
                    valido = false;
                }
            }
            else {
                Serial.printf("[Player] Byte invalido 0x%02X na pos %u\n", cmd, (unsigned)posInicio);
                valido = false;
            }
        }

        if (_playerMutex) xSemaphoreGive(_playerMutex);

        if (!valido || cmd == 0xF0) {
            stop();
            continue;
        }

        if (cmd == 0xE0) {
            _msPorBatida = ((uint16_t)arg1 << 8) | arg2;
        }
        else if ((cmd & 0xF0) == 0x90) {
            uint32_t freq = (arg1 <= 127) ? MIDI_NOTE_FREQ[arg1] : 0;
            _hal.setBuzzer(cmd & 0x0F, freq, arg2);
        }
        else if ((cmd & 0xF0) == 0x80) {
            _hal.setBuzzer(cmd & 0x0F, 0, 0);
        }
        else if (cmd < 0x80) {
            uint16_t pausa = ((uint16_t)cmd << 8) | arg1;
            if (pausa > 4000) {
                Serial.printf("[Player] Pausa longa (%u ms) na pos %u\n", pausa, (unsigned)posInicio);
            }

            while (pausa > 0 && _tocando) {
                uint16_t fatia = (pausa > 10) ? 10 : pausa;
                vTaskDelay(pdMS_TO_TICKS(fatia));

                _tempoMusicaDecorrido += fatia;
                pausa -= fatia;

                uint32_t msBlink = (_msPorBatida > 0) ? _msPorBatida : 500;
                if (msBlink < 300) msBlink *= 2;

                _hal.setLed((_tempoMusicaDecorrido % msBlink) < 40);
            }
        }
    }
}

// Efeitos sonoros & Testes

void BuzzerPlayer::playConnectionSound() {
    bool estavaTocando = _tocando;
    _tocando = false;
    _hal.silenceAll();

    _hal.setBuzzer(1, 523, 127); vTaskDelay(pdMS_TO_TICKS(200));
    _hal.setBuzzer(1, 659, 127); vTaskDelay(pdMS_TO_TICKS(200));
    _hal.setBuzzer(1, 784, 127); vTaskDelay(pdMS_TO_TICKS(300));
    _hal.setBuzzer(1, 0, 0);

    if (estavaTocando) _tocando = true;
}

void BuzzerPlayer::playDisconnectSound() {
    bool estavaTocando = _tocando;
    _tocando = false;
    _hal.silenceAll();

    _hal.setBuzzer(1, 784, 127); vTaskDelay(pdMS_TO_TICKS(150));
    _hal.setBuzzer(1, 659, 127); vTaskDelay(pdMS_TO_TICKS(150));
    _hal.setBuzzer(1, 523, 127); vTaskDelay(pdMS_TO_TICKS(300));
    _hal.setBuzzer(1, 0, 0);

    if (estavaTocando) _tocando = true;
}

void BuzzerPlayer::playEnterMidiSound() {
    bool estavaTocando = _tocando;
    _tocando = false;
    _hal.silenceAll();

    _hal.setBuzzer(1, 523, 127);  vTaskDelay(pdMS_TO_TICKS(100));
    _hal.setBuzzer(1, 1047, 127); vTaskDelay(pdMS_TO_TICKS(300));
    _hal.setBuzzer(1, 0, 0);

    if (estavaTocando) _tocando = true;
}

void BuzzerPlayer::playExitMidiSound() {
    bool estavaTocando = _tocando;
    _tocando = false;
    _hal.silenceAll();

    _hal.setBuzzer(1, 1047, 127); vTaskDelay(pdMS_TO_TICKS(100));
    _hal.setBuzzer(1, 523, 127);  vTaskDelay(pdMS_TO_TICKS(300));
    _hal.setBuzzer(1, 0, 0);

    if (estavaTocando) _tocando = true;
}

void BuzzerPlayer::testBuzzers() {
    stop();

    static constexpr uint16_t NOTAS_TESTE[8] = { 262, 294, 330, 349, 392, 440, 494, 523 };
    static constexpr uint16_t BATIDA_MS = 150;
    static constexpr uint16_t PAUSA_MS = 150;
    static constexpr uint16_t KICK_FREQ = 131;
    static constexpr uint16_t SNARE_FREQ = 196;

    for (uint8_t i = 0; i < 8; i++) {
        _hal.setBuzzer(i + 1, NOTAS_TESTE[i], 127);

        _hal.setBuzzer(0, KICK_FREQ, 127);  vTaskDelay(pdMS_TO_TICKS(BATIDA_MS));
        _hal.setBuzzer(0, 0, 0);            vTaskDelay(pdMS_TO_TICKS(PAUSA_MS));
        _hal.setBuzzer(0, KICK_FREQ, 127);  vTaskDelay(pdMS_TO_TICKS(BATIDA_MS));
        _hal.setBuzzer(0, 0, 0);            vTaskDelay(pdMS_TO_TICKS(PAUSA_MS));
        _hal.setBuzzer(0, SNARE_FREQ, 127); vTaskDelay(pdMS_TO_TICKS(BATIDA_MS));

        _hal.setBuzzer(0, 0, 0);
        _hal.setBuzzer(i + 1, 0, 0);
        vTaskDelay(pdMS_TO_TICKS(200));
    }

    for (uint8_t i = 0; i < 8; i++) {
        _hal.setBuzzer(i + 1, NOTAS_TESTE[i], 127);
    }
    vTaskDelay(pdMS_TO_TICKS(2000));
    _hal.silenceAll();
}

// Teste direti de frequência

void BuzzerPlayer::playTestTone(uint8_t buzzerIndex, uint32_t freq) {
    if (buzzerIndex >= NUM_BUZZERS) return;
    stop();
    _hal.setBuzzer(buzzerIndex, freq, freq > 0 ? 127 : 0);
}

void BuzzerPlayer::playTestHit(uint8_t buzzerIndex, uint32_t freq, uint16_t duracaoMs) {
    if (buzzerIndex >= NUM_BUZZERS) return;
    stop();
    if (freq == 0 || duracaoMs == 0) return;

    _hal.setBuzzer(buzzerIndex, freq, 127);
    vTaskDelay(pdMS_TO_TICKS(duracaoMs));
    _hal.setBuzzer(buzzerIndex, 0, 0);
}


// Modo MIDI ao vivo

void BuzzerPlayer::setModoMidi(bool ativo) {
    if (_playerMutex) xSemaphoreTake(_playerMutex, portMAX_DELAY);

    _modoMidiAoVivo = ativo;
    _notasAtivas = 0;
    _midiState = 0;
    _midiClockCounter = 0;

    for (uint8_t i = 0; i < NUM_BUZZERS; i++) {
        _midiAtivos[i] = 255;
        _midiAge[i] = 0;
    }

    if (_playerMutex) xSemaphoreGive(_playerMutex);

    if (ativo) stop();
    else _hal.silenceAll();
}

bool BuzzerPlayer::isModoMidi() {
    return _modoMidiAoVivo;
}

void BuzzerPlayer::playLiveNote(uint8_t note, uint8_t velocity) {
    if (velocity == 0) {
        stopLiveNote(note);
        return;
    }
    if (note > 127) return;

    if (_playerMutex) xSemaphoreTake(_playerMutex, portMAX_DELAY);

    for (uint8_t i = 1; i < NUM_BUZZERS; i++) {
        if (_midiAtivos[i] == note) {
            if (_playerMutex) xSemaphoreGive(_playerMutex);
            return;
        }
    }

    uint8_t clamped = constrain(note, LIVE_MIDI_MIN_NOTE, LIVE_MIDI_MAX_NOTE);
    int target = map(clamped, LIVE_MIDI_MIN_NOTE, LIVE_MIDI_MAX_NOTE, 1, NUM_BUZZERS - 1);
    int chosen = -1;

    if (_midiAtivos[target] == 255) {
        chosen = target;
    } else {
        for (int offset = 1; offset < NUM_BUZZERS; offset++) {
            int right = target + offset;
            int left = target - offset;
            if (right < NUM_BUZZERS && _midiAtivos[right] == 255) { chosen = right; break; }
            if (left >= 1 && _midiAtivos[left] == 255) { chosen = left; break; }
        }
    }

    // Voice stealing
    bool roubouVoz = false;
    if (chosen == -1) {
        uint32_t menorIdade = UINT32_MAX;
        for (uint8_t i = 1; i < NUM_BUZZERS; i++) {
            if (_midiAge[i] < menorIdade) {
                menorIdade = _midiAge[i];
                chosen = i;
            }
        }
        roubouVoz = true;
    }

    if (chosen >= 1) {
        _midiAtivos[chosen] = note;
        _midiAge[chosen] = ++_midiClockCounter;
        if (!roubouVoz) _notasAtivas++;
    }

    if (_playerMutex) xSemaphoreGive(_playerMutex);

    if (chosen >= 1) {
        _hal.setBuzzer(chosen, MIDI_NOTE_FREQ[note], velocity);
        _hal.setLed(true);
    }
}

void BuzzerPlayer::stopLiveNote(uint8_t note) {
    bool desligarLed = false;

    if (_playerMutex) xSemaphoreTake(_playerMutex, portMAX_DELAY);

    for (uint8_t i = 1; i < NUM_BUZZERS; i++) {
        if (_midiAtivos[i] == note) {
            _midiAtivos[i] = 255;
            _midiAge[i] = 0;
            if (_notasAtivas > 0) _notasAtivas--;
            if (_notasAtivas == 0) desligarLed = true;

            if (_playerMutex) xSemaphoreGive(_playerMutex);
            _hal.setBuzzer(i, 0, 0);
            if (desligarLed) _hal.setLed(false);
            return;
        }
    }

    if (_playerMutex) xSemaphoreGive(_playerMutex);
}

void BuzzerPlayer::processarByteMidi(uint8_t byteLido) {
    if (byteLido >= 0x80) {
        uint8_t status = byteLido & 0xF0;
        if (status == 0x90 || status == 0x80) {
            _midiStatus = status;
            _midiState = 1;
        } else {
            _midiState = 0;
        }
        return;
    }

    if (_midiState == 1) {
        _midiNote = byteLido;
        _midiState = 2;
    } else if (_midiState == 2) {
        if (_midiStatus == 0x90) playLiveNote(_midiNote, byteLido);
        else if (_midiStatus == 0x80) stopLiveNote(_midiNote);
        _midiState = 1;
    }
}
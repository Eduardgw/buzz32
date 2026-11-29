#pragma once

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <vector>
#include "HardwareConfig.h"
#include "BuzzerHal.h"

class BuzzerPlayer {
public:
    static constexpr uint8_t NUM_BUZZERS = HardwareConfig::NUM_BUZZERS;

    void begin();

    void carregarMusica(const String& caminho);
    void play();
    void pause();
    void stop();
    void toggle();
    void testBuzzers();

    void playTestTone(uint8_t buzzerIndex, uint32_t freq);
    void playTestHit(uint8_t buzzerIndex, uint32_t freq, uint16_t duracaoMs = 120);

    void playConnectionSound();
    void playDisconnectSound();
    void playEnterMidiSound();
    void playExitMidiSound();

    bool isPlaying();
    size_t getPosition();

    void setModoMidi(bool ativo);
    bool isModoMidi();
    void processarByteMidi(uint8_t byteLido);

    void setVolumeGlobal(int porcentagem);
    int getVolumeGlobal();

private:
    static void taskWrapper(void* _this);
    void musicaTask();

    void playLiveNote(uint8_t note, uint8_t velocity);
    void stopLiveNote(uint8_t note);

    BuzzerHal _hal;
    SemaphoreHandle_t _playerMutex = nullptr;

    // Sequenciador (.bin)
    std::vector<uint8_t> _bufferMusica;
    volatile bool _tocando = false;
    volatile size_t _posicao = 0;
    uint32_t _msPorBatida = 500;
    uint32_t _tempoMusicaDecorrido = 0;

    bool _modoMidiAoVivo = false;
    uint8_t _midiAtivos[NUM_BUZZERS] = {0};
    uint32_t _midiAge[NUM_BUZZERS] = {0};
    uint32_t _midiClockCounter = 0;
    uint8_t _notasAtivas = 0;

    uint8_t _midiState = 0;
    uint8_t _midiStatus = 0;
    uint8_t _midiNote = 0;
};

extern BuzzerPlayer player;
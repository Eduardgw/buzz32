#pragma once

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include "HardwareConfig.h"

class BuzzerHal {
public:
    void begin();

    void setBuzzer(uint8_t index, uint32_t freq, uint8_t volume = 127);
    void silenceAll();

    void setGlobalVolume(int percent);
    int getGlobalVolume() const;

    void setLed(bool on);

private:
    bool initDrumRmt();
    bool playDrumRmt(uint32_t freq);
    void stopDrumRmt();
    void applyMelodicOutput(uint8_t index, uint32_t freq, uint8_t volume);

    SemaphoreHandle_t _hwMutex = nullptr;

    rmt_item32_t _drumRmtItem = {};
    uint32_t _drumFreqAtual = 0;
    bool _drumRmtReady = false;

    uint32_t _freqAtual[HardwareConfig::NUM_BUZZERS] = {0};
    uint8_t _volAtual[HardwareConfig::NUM_BUZZERS] = {0};

    float _volumeGlobal = 1.0f;
    volatile bool _ledLigado = false;
};
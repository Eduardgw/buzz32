#include "BuzzerHal.h"

using namespace HardwareConfig;

void BuzzerHal::begin() {
    _hwMutex = xSemaphoreCreateMutex();

    // Ancora GPIO 23 e LED em LOW imediatamente no boot
    pinMode(DRUM_GPIO, OUTPUT);
    digitalWrite(DRUM_GPIO, LOW);

    pinMode(LED_PIN, OUTPUT);
    digitalWrite(LED_PIN, LOW);
    _ledLigado = false;

    for (uint8_t i = 0; i < NUM_BUZZERS; i++) {
        _freqAtual[i] = 0;
        _volAtual[i] = 0;
    }

    if (!initDrumRmt()) {
        Serial.println("[BuzzerHal] ERRO ao inicializar RMT da bateria");
    }

    for (uint8_t i = 0; i < MELODIC_BUZZER_COUNT; i++) {
        const auto& cfg = MELODIC_BUZZERS[i];

        ledc_timer_config_t t_cfg = {};
        t_cfg.speed_mode = cfg.mode;
        t_cfg.duty_resolution = LEDC_TIMER_8_BIT;
        t_cfg.timer_num = cfg.timer;
        t_cfg.freq_hz = 2000;
        t_cfg.clk_cfg = LEDC_AUTO_CLK;
        ledc_timer_config(&t_cfg);

        ledc_channel_config_t c_cfg = {};
        c_cfg.gpio_num = cfg.gpio;
        c_cfg.speed_mode = cfg.mode;
        c_cfg.channel = cfg.channel;
        c_cfg.intr_type = LEDC_INTR_DISABLE;
        c_cfg.timer_sel = cfg.timer;
        c_cfg.duty = 0;
        c_cfg.hpoint = 0;
        ledc_channel_config(&c_cfg);
    }
}

bool BuzzerHal::initDrumRmt() {
    rmt_config_t config = {};
    config.rmt_mode = RMT_MODE_TX;
    config.channel = DRUM_RMT_CHANNEL;
    config.gpio_num = DRUM_GPIO;
    config.mem_block_num = 1;
    config.clk_div = DRUM_RMT_CLK_DIV;
    config.tx_config.loop_en = true;
    config.tx_config.carrier_en = false;
    config.tx_config.idle_output_en = true;
    config.tx_config.idle_level = RMT_IDLE_LEVEL_LOW;

    if (rmt_config(&config) != ESP_OK) return false;
    if (rmt_driver_install(DRUM_RMT_CHANNEL, 0, 0) != ESP_OK) return false;

    _drumRmtReady = true;
    stopDrumRmt();
    return true;
}

bool BuzzerHal::playDrumRmt(uint32_t freq) {
    if (!_drumRmtReady) return false;
    if (freq == 0) {
        stopDrumRmt();
        return true;
    }

    if (_drumFreqAtual == freq) {
        return true;
    }

    uint32_t meioPeriodo = (500000UL + (freq / 2)) / freq;
    if (meioPeriodo < 1) meioPeriodo = 1;
    if (meioPeriodo > 32767) meioPeriodo = 32767;

    _drumRmtItem.level0 = 1;
    _drumRmtItem.duration0 = meioPeriodo;
    _drumRmtItem.level1 = 0;
    _drumRmtItem.duration1 = meioPeriodo;

    rmt_set_tx_loop_mode(DRUM_RMT_CHANNEL, false);
    rmt_wait_tx_done(DRUM_RMT_CHANNEL, pdMS_TO_TICKS(35));

    if (rmt_write_items(DRUM_RMT_CHANNEL, &_drumRmtItem, 1, false) != ESP_OK) {
        return false;
    }
    if (rmt_set_tx_loop_mode(DRUM_RMT_CHANNEL, true) != ESP_OK) {
        return false;
    }

    _drumFreqAtual = freq;
    return true;
}

void BuzzerHal::stopDrumRmt() {
    if (!_drumRmtReady) return;

    rmt_set_tx_loop_mode(DRUM_RMT_CHANNEL, false);
    rmt_wait_tx_done(DRUM_RMT_CHANNEL, pdMS_TO_TICKS(35));

    rmt_item32_t silencio = {};
    silencio.level0 = 0;
    silencio.duration0 = 1;
    silencio.level1 = 0;
    silencio.duration1 = 1;

    rmt_write_items(DRUM_RMT_CHANNEL, &silencio, 1, false);
    rmt_wait_tx_done(DRUM_RMT_CHANNEL, pdMS_TO_TICKS(10));

    _drumFreqAtual = 0;
    digitalWrite(DRUM_GPIO, LOW);
}

void BuzzerHal::applyMelodicOutput(uint8_t index, uint32_t freq, uint8_t volume) {
    const auto& cfg = MELODIC_BUZZERS[index - 1];

    if (freq == 0 || volume == 0 || _volumeGlobal <= 0.0f) {
        if (_freqAtual[index] != 0) {
            ledc_set_duty(cfg.mode, cfg.channel, 0);
            ledc_update_duty(cfg.mode, cfg.channel);
            _freqAtual[index] = 0;
            _volAtual[index] = 0;
        }
        return;
    }

    if (_freqAtual[index] != freq) {
        ledc_set_freq(cfg.mode, cfg.timer, freq);
        _freqAtual[index] = freq;
    }

    _volAtual[index] = volume;

    float norm = (volume / 127.0f) * _volumeGlobal;
    float curve = norm * norm;
    uint8_t dutyFinal = (uint8_t)(curve * 127.0f);
    if (dutyFinal < 3) dutyFinal = 3;

    ledc_set_duty(cfg.mode, cfg.channel, dutyFinal);
    ledc_update_duty(cfg.mode, cfg.channel);
}

void BuzzerHal::setBuzzer(uint8_t index, uint32_t freq, uint8_t volume) {
    if (index >= NUM_BUZZERS) return;

    if (_hwMutex && xSemaphoreTake(_hwMutex, pdMS_TO_TICKS(50)) != pdTRUE) return;

    if (index == 0) {
        if (freq == 0 || volume == 0 || _volumeGlobal <= 0.0f) {
            stopDrumRmt();
            _freqAtual[0] = 0;
            _volAtual[0] = 0;
        } else {
            _volAtual[0] = volume;
            if (_freqAtual[0] != freq && playDrumRmt(freq)) {
                _freqAtual[0] = freq;
            }
        }
    } else {
        applyMelodicOutput(index, freq, volume);
    }

    if (_hwMutex) xSemaphoreGive(_hwMutex);
}

void BuzzerHal::silenceAll() {
    if (_hwMutex && xSemaphoreTake(_hwMutex, pdMS_TO_TICKS(50)) != pdTRUE) return;

    stopDrumRmt();
    _freqAtual[0] = 0;
    _volAtual[0] = 0;

    for (uint8_t i = 1; i < NUM_BUZZERS; i++) {
        applyMelodicOutput(i, 0, 0);
    }

    digitalWrite(LED_PIN, LOW);
    _ledLigado = false;

    if (_hwMutex) xSemaphoreGive(_hwMutex);
}

void BuzzerHal::setGlobalVolume(int percent) {
    percent = constrain(percent, 0, 100);

    if (_hwMutex && xSemaphoreTake(_hwMutex, pdMS_TO_TICKS(50)) != pdTRUE) return;

    _volumeGlobal = percent / 100.0f;

    if (_volumeGlobal <= 0.0f) {
        stopDrumRmt();
        _freqAtual[0] = 0;
    }

    for (uint8_t i = 1; i < NUM_BUZZERS; i++) {
        if (_freqAtual[i] > 0 && _volAtual[i] > 0) {
            applyMelodicOutput(i, _freqAtual[i], _volAtual[i]);
        }
    }

    if (_hwMutex) xSemaphoreGive(_hwMutex);
}

int BuzzerHal::getGlobalVolume() const {
    return (int)(_volumeGlobal * 100.0f + 0.5f);
}

void BuzzerHal::setLed(bool on) {
    if (_ledLigado == on) return;

    if (_hwMutex && xSemaphoreTake(_hwMutex, pdMS_TO_TICKS(20)) != pdTRUE) return;
    if (_ledLigado != on) {
        digitalWrite(LED_PIN, on ? HIGH : LOW);
        _ledLigado = on;
    }
    if (_hwMutex) xSemaphoreGive(_hwMutex);
}
#pragma once

#include <Arduino.h>
#include <driver/ledc.h>
#include <driver/rmt.h>

namespace HardwareConfig {

static constexpr uint8_t NUM_BUZZERS = 9;
static constexpr uint8_t MELODIC_BUZZER_COUNT = 8;

// Pinos dedicados
static constexpr uint8_t LED_PIN = 2;
static constexpr gpio_num_t DRUM_GPIO = GPIO_NUM_23;
static constexpr rmt_channel_t DRUM_RMT_CHANNEL = RMT_CHANNEL_0;
static constexpr uint32_t DRUM_RMT_CLK_DIV = 80; // 80 MHz / 80 = 1 MHz (1 us/tick)

// Limites MIDI ao vivo
static constexpr uint8_t LIVE_MIDI_MIN_NOTE = 36;
static constexpr uint8_t LIVE_MIDI_MAX_NOTE = 99;

struct MelodicChannelConfig {
    uint8_t gpio;
    ledc_channel_t channel;
    ledc_timer_t timer;
    ledc_mode_t mode;
};

static constexpr MelodicChannelConfig MELODIC_BUZZERS[MELODIC_BUZZER_COUNT] = {
    // Buzzers 1-4 (Low Speed)
    { 22, LEDC_CHANNEL_0, LEDC_TIMER_0, LEDC_LOW_SPEED_MODE },
    { 21, LEDC_CHANNEL_1, LEDC_TIMER_1, LEDC_LOW_SPEED_MODE },
    { 19, LEDC_CHANNEL_2, LEDC_TIMER_2, LEDC_LOW_SPEED_MODE },
    { 32, LEDC_CHANNEL_3, LEDC_TIMER_3, LEDC_LOW_SPEED_MODE },

    // Buzzers 5-8 (High Speed)
    { 33, LEDC_CHANNEL_0, LEDC_TIMER_0, LEDC_HIGH_SPEED_MODE },
    { 25, LEDC_CHANNEL_1, LEDC_TIMER_1, LEDC_HIGH_SPEED_MODE },
    { 26, LEDC_CHANNEL_2, LEDC_TIMER_2, LEDC_HIGH_SPEED_MODE },
    { 27, LEDC_CHANNEL_3, LEDC_TIMER_3, LEDC_HIGH_SPEED_MODE }
};

static constexpr uint16_t MIDI_NOTE_FREQ[128] = {
      8,     9,     9,    10,    11,    12,    12,    13,
     14,    15,    16,    17,    16,    17,    18,    19,
     21,    22,    23,    25,    26,    28,    29,    31,
     33,    35,    37,    39,    41,    44,    46,    49,
     52,    55,    58,    62,    65,    69,    73,    78,
     82,    87,    92,    98,   104,   110,   117,   123,
    131,   139,   147,   156,   165,   175,   185,   196,
    208,   220,   233,   247,   262,   277,   294,   311,
    330,   349,   370,   392,   415,   440,   466,   494,
    523,   554,   587,   622,   659,   698,   740,   784,
    831,   880,   932,   988,  1047,  1109,  1175,  1245,
   1319,  1397,  1480,  1568,  1661,  1760,  1865,  1976,
   2093,  2217,  2349,  2489,  2637,  2794,  2960,  3136,
   3322,  3520,  3729,  3951,  4186,  4435,  4699,  4978,
   5274,  5588,  5920,  6272,  6645,  7040,  7459,  7902,
   8372,  8870,  9397,  9956, 10548, 11175, 11840, 12544
};

}
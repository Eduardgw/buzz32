# ESP32 9-Channel Buzzer Synthesizer

Polyphonic synthesizer for ESP32 featuring 1 dedicated percussion channel (RMT) and 8 melodic channels (LEDC), LittleFS file playback, Classic Bluetooth (SPP) control, and a live keyboard mode via BLE MIDI.

![Hardware Setup](assets/hardware_setup.webp)


## Pinout (DOIT ESP32 DEVKIT V1 - 30-Pin)
- **Buzzer 0 (Percussion - RMT):** GPIO 23
- **Buzzers 1–8 (Melody - LEDC):** GPIOs 22, 21, 19, 32, 33, 25, 26, 27

## Build Configuration (Arduino IDE)
- **Board:** `ESP32 Dev Module`
- **Core Package:** `esp32 by Espressif Systems` (v3.3.13)
- **Flash Size:** `4MB (32Mb)`

## MIDI to BIN Converter
```bash
cd converter
pip install -r requirements.txt
python midi2bin.py song.mid 9

#include <Arduino.h>
#include "Player.h"
#include "Playlist.h"
#include "BTControl.h"

const uint8_t BUTTON_PIN = 0;

void setup() {
  Serial.begin(115200);
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  
  player.begin();
  playlist.begin();
  btControl.begin();

  if (playlist.getCount() > 0) {
    player.carregarMusica(playlist.getCaminho(0));
  }
}

void loop() {
  btControl.processarEntradas();

  static bool estadoAnt = HIGH;
  static uint32_t ultimoTempo = 0;
  bool estadoAtual = digitalRead(BUTTON_PIN);
  
  if (estadoAtual != estadoAnt && (millis() - ultimoTempo) > 50) {
    ultimoTempo = millis();
    estadoAnt = estadoAtual;
    
    if (estadoAtual == LOW) {
      if (player.isModoMidi()) {
        btControl.pararModoBLEMidi();
      } else {
        player.toggle();
      }
    }
  }

  vTaskDelay(pdMS_TO_TICKS(10)); 
}
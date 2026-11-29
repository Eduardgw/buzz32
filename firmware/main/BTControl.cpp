#include "BTControl.h"
#include "Player.h"
#include "Playlist.h"

#include <BluetoothSerial.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>

#define MIDI_SERVICE_UUID        "03b80e5a-ede8-4b33-a751-6ce34ec4c700"
#define MIDI_CHARACTERISTIC_UUID "7772e5db-3868-4112-a1a9-f2669d106bf3"

BTControlManager btControl;
BluetoothSerial SerialBT;

// --- CALLBACKS BLE MIDI ---
class MyMidiCallbacks: public BLECharacteristicCallbacks {
    void onWrite(BLECharacteristic *pChar) {
        uint8_t* rx = pChar->getData();
        size_t len = pChar->getLength();
        if (len < 2) return;

        bool lastWasData = false;
        for (size_t i = 1; i < len; i++) {
            uint8_t b = rx[i];
            if (b & 0x80) { 
                if (i == 1 || lastWasData) { lastWasData = false; } 
                else { player.processarByteMidi(b); lastWasData = false; }
            } else { 
                player.processarByteMidi(b);
                lastWasData = true;
            }
        }
    }
};

class MyServerCallbacks: public BLEServerCallbacks {
    void onConnect(BLEServer* pServer) {
        // Implementar
    }
    void onDisconnect(BLEServer* pServer) {
        btControl.flagBLEDisconnected = true;
        pServer->startAdvertising(); 
    }
};

// Callback BT Classic
void btCallback(esp_spp_cb_event_t event, esp_spp_cb_param_t *param) {
  if (event == ESP_SPP_SRV_OPEN_EVT) btControl.flagBTClassicConnected = true;
  if (event == ESP_SPP_CLOSE_EVT) btControl.flagBTClassicDisconnected = true;
}

// Helpsss
static void exibirHelp() {
  SerialBT.println("\nComandos");
  SerialBT.println("list                - Lista as musicas instaladas");
  SerialBT.println("play                - Alterna entre Play e Pause");
  SerialBT.println("play <n>            - Toca a musica pelo indice (ex: play 0)");
  SerialBT.println("stop                - Para a reproducao");
  SerialBT.println("vol+ / vol-         - controla o volume em 10%");
  SerialBT.println("vol <0-100>         - Define o volume global (ex: vol 80)");
  SerialBT.println("tone <bz> <hz>      - Toca frequencia continua (ex: tone 0 150)");
  SerialBT.println("hit <bz> <hz> [ms]  - Dispara batida curta (ex: hit 0 180 100)");
  SerialBT.println("midi                - Ativa o modo sintetizador BLE MIDI");
  SerialBT.println("test                - Executa o teste sonoro dos buzzers");
  SerialBT.println("help                - Exibe esta lista de comandos");
  SerialBT.println("============================\n");
}


void BTControlManager::begin() {
  flagBTClassicConnected = false;
  flagBTClassicDisconnected = false;
  flagBLEDisconnected = false;
  
  SerialBT.register_callback(btCallback);
  SerialBT.begin("Buzz32");
}

void BTControlManager::iniciarModoBLEMidi() {
  SerialBT.end(); 
  delay(200);

  player.playEnterMidiSound();

  BLEDevice::init("Buzz32"); 
  BLEServer* pServer = BLEDevice::createServer();
  pServer->setCallbacks(new MyServerCallbacks());
  
  BLEService *pService = pServer->createService(MIDI_SERVICE_UUID);
  BLECharacteristic* pCharacteristic = pService->createCharacteristic(
                      MIDI_CHARACTERISTIC_UUID,
                      BLECharacteristic::PROPERTY_READ   |
                      BLECharacteristic::PROPERTY_WRITE  |
                      BLECharacteristic::PROPERTY_NOTIFY |
                      BLECharacteristic::PROPERTY_WRITE_NR
                    );

  pCharacteristic->setCallbacks(new MyMidiCallbacks());
  pCharacteristic->addDescriptor(new BLE2902());
  
  pService->start();
  
  BLEAdvertising *pAdvertising = pServer->getAdvertising();
  pAdvertising->addServiceUUID(pService->getUUID());
  pAdvertising->start();
  
  player.setModoMidi(true);
}

void BTControlManager::pararModoBLEMidi() {
  BLEDevice::deinit(true); 
  delay(200);
  
  player.playExitMidiSound();
  
  SerialBT.begin("Buzz32"); 
  player.setModoMidi(false);
}

void BTControlManager::processarEntradas() {
  if (flagBTClassicConnected) {
    flagBTClassicConnected = false;
    player.playConnectionSound();
    SerialBT.println("\n[Conectado] Digite 'help' para comandos, 'list' para ver as musicas ou 'midi' para modo sintetizador.");
  }
  if (flagBTClassicDisconnected) {
    flagBTClassicDisconnected = false;
    player.playDisconnectSound();
  }
  if (flagBLEDisconnected) {
    flagBLEDisconnected = false;
    player.playDisconnectSound();
  }

  if (!player.isModoMidi() && SerialBT.available()) {
    String comando = SerialBT.readStringUntil('\n');
    comando.trim();
    comando.toLowerCase();
    
    if (comando == "help" || comando == "?") {
      exibirHelp();
    }
    else if (comando == "midi") {
      iniciarModoBLEMidi();
    }
    else if (comando == "list") {
      playlist.printList(SerialBT);
    }
    else if (comando == "play") {
      player.toggle();
    }
    else if (comando.startsWith("play ")) {
      int index = comando.substring(5).toInt();
      if (index >= 0 && (size_t)index < playlist.getCount()) {
        player.carregarMusica(playlist.getCaminho(index));
        player.play();
        SerialBT.printf("Tocando agora: %s\n", playlist.getNome(index).c_str());
      } else {
        SerialBT.println("Erro: Indice de musica invalido.");
      }
    }
    else if (comando == "stop") {
      player.stop();
      SerialBT.println("Parado.");
    }
    else if (comando == "test") {
      player.testBuzzers();
    }
    else if (comando == "vol+" || comando == "vol +") {
      player.setVolumeGlobal(player.getVolumeGlobal() + 10);
      SerialBT.printf("Volume: %d%%\n", player.getVolumeGlobal());
    }
    else if (comando == "vol-" || comando == "vol -") {
      player.setVolumeGlobal(player.getVolumeGlobal() - 10);
      SerialBT.printf("Volume: %d%%\n", player.getVolumeGlobal());
    }
    else if (comando.startsWith("vol ")) {
      int v = comando.substring(4).toInt();
      player.setVolumeGlobal(v);
      SerialBT.printf("Volume ajustado para: %d%%\n", player.getVolumeGlobal());
    }
    else if (comando.startsWith("tone ")) {
      String args = comando.substring(5);
      args.trim();
      int espaco = args.indexOf(' ');
      if (espaco > 0) {
        int bz = args.substring(0, espaco).toInt();
        int freq = args.substring(espaco + 1).toInt();
        if (bz >= 0 && bz < BuzzerPlayer::NUM_BUZZERS && freq >= 0 && freq <= 15000) {
          player.playTestTone(bz, freq);
          if (freq == 0) {
            SerialBT.printf("Buzzer %d silenciado.\n", bz);
          } else {
            SerialBT.printf("Tocando %d Hz no Buzzer %d (digite 'stop' para parar).\n", freq, bz);
          }
        } else {
          SerialBT.printf("Erro: Use buzzer de 0 a %d e frequencia de 0 a 15000 Hz.\n", BuzzerPlayer::NUM_BUZZERS - 1);
        }
      } else {
        SerialBT.println("Uso: tone <buzzer 0-8> <freq Hz> (ex: tone 0 160)");
      }
    }
    else if (comando.startsWith("hit ")) {
      String args = comando.substring(4);
      args.trim();
      int espaco1 = args.indexOf(' ');
      if (espaco1 > 0) {
        int bz = args.substring(0, espaco1).toInt();
        String resto = args.substring(espaco1 + 1);
        resto.trim();

        int espaco2 = resto.indexOf(' ');
        int freq = 0;
        int duracao = 120;

        if (espaco2 > 0) {
          freq = resto.substring(0, espaco2).toInt();
          duracao = resto.substring(espaco2 + 1).toInt();
        } else {
          freq = resto.toInt();
        }

        if (bz >= 0 && bz < BuzzerPlayer::NUM_BUZZERS && freq >= 20 && freq <= 15000 && duracao >= 10 && duracao <= 3000) {
          SerialBT.printf("Batida: Buzzer %d | %d Hz | %d ms\n", bz, freq, duracao);
          player.playTestHit(bz, freq, duracao);
        } else {
          SerialBT.println("Erro: Parametros invalidos. Ex: hit 0 180 120");
        }
      } else {
        SerialBT.println("Uso: hit <buzzer 0-8> <freq Hz> [duracao ms]");
      }
    }
  }
}
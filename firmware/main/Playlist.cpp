#include "Playlist.h"
#include <LittleFS.h>
#include "BluetoothSerial.h"

PlaylistManager playlist;

void PlaylistManager::begin() {
  if (!LittleFS.begin(true)) {
    Serial.println("Erro ao montar o LittleFS!");
  }
  recarregar();
}

void PlaylistManager::recarregar() {
  _musicas.clear();
  File root = LittleFS.open("/");
  File file = root.openNextFile();

  while (file) {
    String filename = String(file.name());
    if (filename.endsWith(".bin")) {
      String nameOnly = filename;
      nameOnly.replace(".bin", "");
      nameOnly.replace("_", " ");
      _musicas.push_back({nameOnly, "/" + filename});
    }
    file = root.openNextFile();
  }
}

size_t PlaylistManager::getCount() { return _musicas.size(); }
String PlaylistManager::getNome(size_t index) { return (index < _musicas.size()) ? _musicas[index].nome : ""; }
String PlaylistManager::getCaminho(size_t index) { return (index < _musicas.size()) ? _musicas[index].caminho : ""; }

void PlaylistManager::printList(BluetoothSerial& serial) {
  serial.println("\n--- PLAYLIST ---");
  for (size_t i = 0; i < _musicas.size(); i++) {
    serial.printf("[%d] %s\n", i, _musicas[i].nome.c_str());
  }
  serial.println("----------------");
}
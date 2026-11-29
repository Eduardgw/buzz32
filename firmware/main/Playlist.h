#pragma once
#include <Arduino.h>
#include <vector>

struct MusicaInfo {
  String nome;
  String caminho;
};

class PlaylistManager {
public:
    void begin();
    void recarregar();
    size_t getCount();
    String getNome(size_t index);
    String getCaminho(size_t index);
    void printList(class BluetoothSerial& serial);
    
private:
    std::vector<MusicaInfo> _musicas;
};

extern PlaylistManager playlist;
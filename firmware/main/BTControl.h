#pragma once
#include <Arduino.h>

class BTControlManager {
public:
    void begin();
    void processarEntradas();
    void pararModoBLEMidi();

    // Flags públicas para sincronizar com as interrupções de rádio
    volatile bool flagBTClassicConnected;
    volatile bool flagBTClassicDisconnected;
    volatile bool flagBLEDisconnected;
    
private:
    void iniciarModoBLEMidi();
};

extern BTControlManager btControl;
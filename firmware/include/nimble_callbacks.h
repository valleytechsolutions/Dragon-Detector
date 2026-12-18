#pragma once
#include <NimBLEDevice.h>
// Callback objects are owned by the application on both wrapper versions.
inline void setBleCallbacks(NimBLEClient* client,NimBLEClientCallbacks& callbacks){
#ifdef BOARD_ESP_MOSAICO
  client->setCallbacks(callbacks);
#else
  client->setClientCallbacks(&callbacks,false);
#endif
}
inline void setBleCallbacks(NimBLEServer* server,NimBLEServerCallbacks& callbacks){
#ifdef BOARD_ESP_MOSAICO
  server->setCallbacks(callbacks);
#else
  server->setCallbacks(&callbacks,false);
#endif
}
inline void setBleCallbacks(NimBLECharacteristic* characteristic,NimBLECharacteristicCallbacks& callbacks){
#ifdef BOARD_ESP_MOSAICO
  characteristic->setCallbacks(callbacks);
#else
  characteristic->setCallbacks(&callbacks);
#endif
}
inline void setBleCallbacks(NimBLEScan* scan,NimBLEScanCallbacks& callbacks,bool duplicates){
#ifdef BOARD_ESP_MOSAICO
  scan->setCallbacks(callbacks,duplicates);
#else
  scan->setScanCallbacks(&callbacks,duplicates);
#endif
}

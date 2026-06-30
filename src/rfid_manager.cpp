/**
 * @file rfid_manager.cpp
 * @brief RC522 RFID UID reader wrapper.
 */

#include "rfid_manager.h"
#include "pins.h"
#include <SPI.h>
#include <MFRC522.h>

RfidManager rfid;
static MFRC522 mfrc522(PIN_RFID_CS, PIN_RFID_RST);

/** @brief Initialize RC522 on the shared SPI bus. */
void RfidManager::begin() {
  pinMode(PIN_RFID_CS, OUTPUT);
  digitalWrite(PIN_RFID_CS, HIGH);
  mfrc522.PCD_Init();
}

/** @brief Return UID for a newly presented card, uppercase hex string. */
bool RfidManager::readUid(String& uidOut) {
  if (!mfrc522.PICC_IsNewCardPresent()) return false;
  if (!mfrc522.PICC_ReadCardSerial()) return false;
  String uid;
  for (byte i = 0; i < mfrc522.uid.size; i++) {
    if (mfrc522.uid.uidByte[i] < 0x10) uid += "0";
    uid += String(mfrc522.uid.uidByte[i], HEX);
  }
  uid.toUpperCase();
  uidOut = uid;
  mfrc522.PICC_HaltA();
  mfrc522.PCD_StopCrypto1();
  return true;
}

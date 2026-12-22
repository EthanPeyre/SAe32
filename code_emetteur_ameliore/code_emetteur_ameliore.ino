#include <SPI.h>
#include <RH_RF95.h>
#include <M5Stack.h>

#define RFM95_CS 5
#define RFM95_DIO0 36
RH_RF95 rf95(RFM95_CS, RFM95_DIO0);

// ===== Paramètres à faire varier pour les tests =====
#define CANAL 0          // test canal : mets 1 côté Tx seulement
#define EIT_MS 1000      // espace inter-trame : 5000, 10000, 0...
#define TAILLE_TRAME 32  // 2 (AA 55, version de base) ou 32 (00 01 ... 1F)
#define NUMEROTER 0      // 1 = le 1er octet porte le numéro de la trame
// =====================================================

#define EMISSION 0
#define DELAI 1

uint8_t state;
uint8_t txbuf[RH_RF95_MAX_MESSAGE_LEN];
uint32_t nbTrames = 0;

void gererEcran() {
  if (M5.Lcd.getCursorY() > 220) {
    M5.Lcd.fillScreen(BLACK);
    M5.Lcd.setCursor(0, 0);
  }
}

void setup() {
  M5.begin();
  M5.Power.begin();
  M5.Lcd.println("Tx ameliore M5");
  delay(1000);

  if (!rf95.init())
    M5.Lcd.println("init M5 failed");
  else
    M5.Lcd.println("init M5 OK");

  rf95.setModemConfig(RH_RF95::Bw125Cr45Sf128); // SF7
  rf95.setFrequency(867.7 + CANAL * 0.2);
  M5.Lcd.printf("Canal %d | EIT %d ms | %d octets\n", CANAL, EIT_MS, TAILLE_TRAME);

  state = EMISSION;
}

void loop() {
  gererEcran();

  switch (state) {
    case EMISSION:
      if (TAILLE_TRAME == 2) {
        txbuf[0] = 0xAA;
        txbuf[1] = 0x55;
      } else {
        for (uint8_t i = 0; i < TAILLE_TRAME; i++) txbuf[i] = i;
      }
      nbTrames++;
      if (NUMEROTER) txbuf[0] = (uint8_t)nbTrames;   // première trame = 1

      rf95.send(txbuf, TAILLE_TRAME);
      rf95.waitPacketSent();
      M5.Lcd.printf("Emis #%lu\n", nbTrames);
      state = DELAI;
      break;

    case DELAI:
      delay(EIT_MS);
      state = EMISSION;
      break;
  }
}
#include <SPI.h>
#include <RH_RF95.h>
#include <M5Stack.h>

#define RFM95_CS 5
#define RFM95_DIO0 36
RH_RF95 rf95(RFM95_CS, RFM95_DIO0);

// États
#define ECOUTE 1
#define TEST_RX 2
#define AFFICHAGE 3

uint8_t state;
uint8_t rxbuf[RH_RF95_MAX_MESSAGE_LEN];
uint8_t rxlen;
int rxFrames = 0;

void gererEcran() {
  if (M5.Lcd.getCursorY() > 220) {
    M5.Lcd.fillScreen(BLACK);
    M5.Lcd.setCursor(0, 0);
  }
}

void setup() {
  M5.begin();
  M5.Power.begin();
  M5.Lcd.println("Rx simple M5");

  if (!rf95.init())
    M5.Lcd.println("init M5 failed");
  else
    M5.Lcd.println("init M5 OK");

  rf95.setModemConfig(RH_RF95::Bw125Cr45Sf128);
  rf95.setFrequency(867.7);

  state = ECOUTE;
}

void loop() {
  gererEcran();
  switch (state) {
    case ECOUTE:
      rf95.setModeRx();          // active la réception
      state = TEST_RX;
      break;

    case TEST_RX:
      if (rf95.available())      // trame reçue ?
        state = AFFICHAGE;
      break;

    case AFFICHAGE:
      rxlen = sizeof(rxbuf);     // à remettre à jour avant chaque recv
      if (rf95.recv(rxbuf, &rxlen)) {
        rxFrames++;
        M5.Lcd.printf("Trame[%d] %d octets : ", rxFrames, rxlen);
        for (uint8_t j = 0; j < rxlen; j++)
          M5.Lcd.printf("%02X ", rxbuf[j]);
        M5.Lcd.println();
      }
      state = ECOUTE;            // retour à l'écoute
      break;
  }
}
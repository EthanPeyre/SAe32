#include <SPI.h>
#include <RH_RF95.h>
#include <M5Stack.h>

#define RFM95_CS 5
#define RFM95_DIO0 36
RH_RF95 rf95(RFM95_CS, RFM95_DIO0);

#define CANAL 0   // doit être identique au Tx

#define ECOUTE 1
#define TEST_RX 2
#define AFFICHAGE 3

uint8_t state;
uint8_t rxbuf[RH_RF95_MAX_MESSAGE_LEN];
uint8_t rxlen;
uint32_t rxFrames = 0;
uint32_t tDerniere = 0;

void setup() {
  M5.begin();
  M5.Power.begin();
  M5.Lcd.println("Rx ameliore M5");

  if (!rf95.init())
    M5.Lcd.println("init M5 failed");
  else
    M5.Lcd.println("init M5 OK");

  rf95.setModemConfig(RH_RF95::Bw125Cr45Sf128);
  rf95.setFrequency(867.7 + CANAL * 0.2);
  M5.Lcd.printf("Canal %d\n", CANAL);

  state = ECOUTE;
}

void loop() {
  switch (state) {
    case ECOUTE:
      rf95.setModeRx();
      state = TEST_RX;
      break;

    case TEST_RX:
      if (rf95.available()) state = AFFICHAGE;
      break;

    case AFFICHAGE:
      rxlen = sizeof(rxbuf);
      if (rf95.recv(rxbuf, &rxlen)) {
        uint32_t maintenant = millis();
        rxFrames++;

        if (rxFrames % 6 == 0) {          // efface l'écran régulièrement
          M5.Lcd.fillScreen(BLACK);
          M5.Lcd.setCursor(0, 0);
        }

        M5.Lcd.printf("#%lu (%d o) +%lu ms\n", rxFrames, rxlen,
                      rxFrames > 1 ? maintenant - tDerniere : 0);
        for (uint8_t j = 0; j < rxlen; j++)
          M5.Lcd.printf("%02X", rxbuf[j]);
        M5.Lcd.println();

        tDerniere = maintenant;
      }
      state = ECOUTE;
      break;
  }
}
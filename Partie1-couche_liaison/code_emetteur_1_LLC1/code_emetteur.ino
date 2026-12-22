#include <SPI.h>
#include <RH_RF95.h>
#include <M5Stack.h>

#define RFM95_CS 5     // M5Stack LoRa
#define RFM95_DIO0 36
RH_RF95 rf95(RFM95_CS, RFM95_DIO0);

// États
#define EMISSION 0
#define DELAI 1

uint8_t state;
uint8_t txbuf[RH_RF95_MAX_MESSAGE_LEN];

void gererEcran() {
  if (M5.Lcd.getCursorY() > 220) {
    M5.Lcd.fillScreen(BLACK);
    M5.Lcd.setCursor(0, 0);
  }
}

void setup() {
  M5.begin();
  M5.Power.begin();
  M5.Lcd.println("Tx simple M5");
  delay(1000);

  if (!rf95.init())
    M5.Lcd.println("init M5 failed");
  else
    M5.Lcd.println("init M5 OK");

  rf95.setModemConfig(RH_RF95::Bw125Cr45Sf128); // SF7
  rf95.setFrequency(867.7);

  state = EMISSION;
}

void loop() {
  gererEcran();
  switch (state) {
    case EMISSION:
      M5.Lcd.println("EMISSION");
      txbuf[0] = 0xAA;
      txbuf[1] = 0x55;
      rf95.send(txbuf, 2);
      rf95.waitPacketSent();
      state = DELAI;
      break;

    case DELAI:
      M5.Lcd.println("DELAI");
      delay(1000); // EIT
      state = EMISSION;
      break;
  }
}
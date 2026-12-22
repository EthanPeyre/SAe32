#include <SPI.h>
#include <RH_RF95.h>
#include <M5Stack.h>

#define RFM95_CS 5
#define RFM95_DIO0 36
RH_RF95 rf95(RFM95_CS, RFM95_DIO0);



// ===== Paramètres =====
#define CANAL 3
#define SF 8
#define CRC_RADIO 0
// ===== Simulation d'erreur sur l'ACK (1re émission de chaque ACK) =====
#define SIM_ACK_OCTET -1   // -1 aucune | 0 type | 1 NumSeq | 2 FCS
// ======================================================================

#define E0 0
#define E1 1
#define E2 2
#define E3 3
#define TYPE_DATA 1
#define TYPE_ACK 2
#define LONG_DATA 21
#define LONG_ACK 3

uint8_t state, RxSeq, FCSc, i;
bool nouvelle;
uint8_t txbuf[RH_RF95_MAX_MESSAGE_LEN];
uint8_t rxbuf[RH_RF95_MAX_MESSAGE_LEN];
uint8_t rxlen;

void gererEcran() {
  if (M5.Lcd.getCursorY() > 220) {
    M5.Lcd.fillScreen(BLACK);
    M5.Lcd.setCursor(0, 0);
  }
}

void setup() {
  M5.begin();
  M5.Power.begin();
  M5.Lcd.println("Rx LLC3 + XOR");

  if (!rf95.init())
    M5.Lcd.println("init M5 failed");
  else
    M5.Lcd.println("init M5 OK");

  RH_RF95::ModemConfig cfg = { 0x72, (uint8_t)((SF << 4) | (CRC_RADIO ? 0x04 : 0x00)), 0x04 };
  rf95.setModemRegisters(&cfg);
  rf95.setFrequency(867.1 + CANAL * 0.2);
  M5.Lcd.printf("Canal %d SF%d CRC radio %d\n", CANAL, SF, CRC_RADIO);

  RxSeq = 255;
  state = E0;
}

void loop() {
  gererEcran();

  switch (state) {

    case E0:
      rf95.setModeRx();
      state = E1;
      break;

    case E1:   // attente + contrôle du FCS
      if (rf95.available()) {
        rxlen = sizeof(rxbuf);
        if (rf95.recv(rxbuf, &rxlen) && rxlen == LONG_DATA && rxbuf[0] == TYPE_DATA) {
          FCSc = 0;
          for (i = 0; i < 20; i++) FCSc ^= rxbuf[i];
          if (FCSc == rxbuf[20]) {
            state = E2;                                  // trame juste
          } else {
            M5.Lcd.println("Trame fausse (FCS) : absorbee");
            state = E0;
          }
        } else {
          M5.Lcd.printf("Trame ignoree (%d o)\n", rxlen);
          state = E0;
        }
      }
      break;

    case E2:   // affichage ou duplication
      nouvelle = (rxbuf[1] != RxSeq);
      if (nouvelle) {
        RxSeq = rxbuf[1];
        M5.Lcd.printf("DATA %d OK: ", rxbuf[1]);
        for (i = 0; i < rxlen; i++) M5.Lcd.printf("%02X", rxbuf[i]);
        M5.Lcd.println();
      } else {
        M5.Lcd.printf("Duplication DATA %d\n", rxbuf[1]);
      }
      state = E3;
      break;

    case E3:   // ACK + XOR
      txbuf[0] = TYPE_ACK;
      txbuf[1] = rxbuf[1];
      txbuf[2] = txbuf[0] ^ txbuf[1];
      if (nouvelle && SIM_ACK_OCTET >= 0) {
        txbuf[SIM_ACK_OCTET] ^= 0x01;
        M5.Lcd.printf("  (ACK errone simule, octet %d)\n", SIM_ACK_OCTET);
      }
      rf95.send(txbuf, LONG_ACK);
      rf95.waitPacketSent();
      state = E0;
      break;

    default:
      state = E0;
      break;
  }
}
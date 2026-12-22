#include <SPI.h>
#include <RH_RF95.h>
#include <M5Stack.h>

#define RFM95_CS 5
#define RFM95_DIO0 36
RH_RF95 rf95(RFM95_CS, RFM95_DIO0);

// ===== Paramètres (identiques au Tx pour CANAL et SF) =====
#define CANAL 3
#define SF 8

// ===== Simulateurs d'erreurs (mettre UN SEUL à 1 à la fois) =====
#define SIM_PERTE_ACK 0         // n'envoie pas l'ACK à la 1re réception (→ duplication)
#define SIM_ACK_MAUVAIS_NUM 0   // ACK avec un mauvais numéro
#define SIM_ACK_MAUVAIS_TYPE 0  // ACK avec un type différent de 2
// ================================================================

#define E0 0
#define E1 1
#define E2 2
#define E3 3
#define TYPE_DATA 1
#define TYPE_ACK 2

uint8_t state, RxSeq;
bool envoyerAck;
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
  M5.Lcd.println("Rx LLC3 data-ack");

  if (!rf95.init())
    M5.Lcd.println("init M5 failed");
  else
    M5.Lcd.println("init M5 OK");

  RH_RF95::ModemConfig cfg = { 0x72, (uint8_t)((SF << 4) | 0x04), 0x04 };
  rf95.setModemRegisters(&cfg);
  rf95.setFrequency(867.1 + CANAL * 0.2);
  M5.Lcd.printf("Canal %d SF%d\n", CANAL, SF);

  RxSeq = 255;      // aucune trame reçue : 0 - 1 = 255 sur 8 bits
  state = E0;
}

void loop() {
  gererEcran();

  switch (state) {

    case E0:   // mise en réception
      rf95.setModeRx();
      state = E1;
      break;

    case E1:   // attente d'une trame
      if (rf95.available()) {
        rxlen = sizeof(rxbuf);
        if (rf95.recv(rxbuf, &rxlen) && rxlen >= 2 && rxbuf[0] == TYPE_DATA)
          state = E2;       // c'est une DATA
        else
          state = E0;       // autre chose : on se remet en réception
      }
      break;

    case E2:   // affichage (ou détection de duplication)
      envoyerAck = true;
      if (rxbuf[1] != RxSeq) {
        RxSeq = rxbuf[1];
        M5.Lcd.printf("DATA %d (%d o): ", rxbuf[1], rxlen);
        for (uint8_t j = 0; j < rxlen; j++) M5.Lcd.printf("%02X ", rxbuf[j]);
        M5.Lcd.println();
        if (SIM_PERTE_ACK) {
          envoyerAck = false;
          M5.Lcd.println("  (ACK non envoye)");
        }
      } else {
        M5.Lcd.printf("Duplication DATA %d\n", rxbuf[1]);
      }
      state = envoyerAck ? E3 : E0;
      break;

    case E3:   // envoi de l'ACK
      txbuf[0] = SIM_ACK_MAUVAIS_TYPE ? 3 : TYPE_ACK;
      txbuf[1] = SIM_ACK_MAUVAIS_NUM ? rxbuf[1] + 1 : rxbuf[1];
      rf95.send(txbuf, 2);
      rf95.waitPacketSent();
      M5.Lcd.printf("  ACK %d envoye\n", txbuf[1]);
      state = E0;
      break;

    default:
      state = E0;
      break;
  }
}
#include <SPI.h>
#include <RH_RF95.h>
#include <M5Stack.h>

#define RFM95_CS 5
#define RFM95_DIO0 36
RH_RF95 rf95(RFM95_CS, RFM95_DIO0);

// ===== Paramètres (identiques sur Tx et Rx pour CANAL et SF) =====
#define CANAL 3          // fréquence = 867.1 + CANAL*0.2 MHz
#define SF 8             // 7 à 10
#define TIMEOUT_ACK 40  // chien de garde en ms (à augmenter si SF monte)
#define CREDIT_MAX 5     // nombre max d'émissions par trame
#define EIT_MS 1000      // pause entre deux DATA différentes
// ================================================================

#define E0 0
#define E1 1
#define E2 2
#define E3 3
#define E4 4
#define E5 5
#define TYPE_DATA 1
#define TYPE_ACK 2

uint8_t state, TxSeq, credit;
uint32_t attente;                 // heure d'expiration du CdG (32 bits !)
uint8_t txbuf[RH_RF95_MAX_MESSAGE_LEN];
uint8_t rxbuf[RH_RF95_MAX_MESSAGE_LEN];
uint8_t rxlen;

void gererEcran() {               // efface l'écran quand il est plein
  if (M5.Lcd.getCursorY() > 220) {
    M5.Lcd.fillScreen(BLACK);
    M5.Lcd.setCursor(0, 0);
  }
}

void setup() {
  M5.begin();
  M5.Power.begin();
  M5.Lcd.println("Tx LLC3 data-ack");

  if (!rf95.init())
    M5.Lcd.println("init M5 failed");
  else
    M5.Lcd.println("init M5 OK");

  RH_RF95::ModemConfig cfg = { 0x72, (uint8_t)((SF << 4) | 0x04), 0x04 };
  rf95.setModemRegisters(&cfg);
  rf95.setFrequency(867.1 + CANAL * 0.2);
  M5.Lcd.printf("Canal %d SF%d CdG %d ms\n", CANAL, SF, TIMEOUT_ACK);

  TxSeq = 0;
  credit = CREDIT_MAX;
  state = E0;
  delay(2000);
}

void loop() {
  gererEcran();

  switch (state) {

    case E0:   // émission de la DATA
      M5.Lcd.printf("DATA %d (essai %d)\n", TxSeq, CREDIT_MAX - credit + 1);
      txbuf[0] = TYPE_DATA;
      txbuf[1] = TxSeq;
      txbuf[2] = 0xAA;
      txbuf[3] = 0x55;
      rf95.send(txbuf, 4);
      rf95.waitPacketSent();
      credit--;
      state = E1;
      break;

    case E1:   // armement du chien de garde
      attente = millis() + TIMEOUT_ACK;
      state = E2;
      break;

    case E2:   // activer la réception pour l'ACK
      rf95.setModeRx();
      state = E3;
      break;

    case E3:   // attente non bloquante de l'ACK
      if (millis() > attente) {
        state = E5;                       // CdG expiré
      } else if (rf95.available()) {
        rxlen = sizeof(rxbuf);
        if (rf95.recv(rxbuf, &rxlen) && rxlen >= 2
            && rxbuf[0] == TYPE_ACK && rxbuf[1] == TxSeq) {
          state = E4;                     // bon ACK, bon numéro
        } else {
          M5.Lcd.println("Trame ignoree");
          state = E2;                     // mauvaise trame : on réécoute
        }
      }
      break;

    case E4:   // succès
      M5.Lcd.printf("ACK %d recu\n", TxSeq);
      TxSeq++;                            // uint8_t : repasse à 0 après 255
      credit = CREDIT_MAX;
      delay(EIT_MS);
      state = E0;
      break;

    case E5:   // échec de cet essai
      if (credit == 0) {
        M5.Lcd.printf("ECHEC DATA %d\n", TxSeq);
        TxSeq++;
        credit = CREDIT_MAX;
        delay(EIT_MS);
      } else {
        M5.Lcd.printf("CdG expire, retry\n");
      }
      state = E0;
      break;

    default:
      state = E0;
      break;
  }
}
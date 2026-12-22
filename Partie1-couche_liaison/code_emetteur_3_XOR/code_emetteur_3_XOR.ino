#include <SPI.h>
#include <RH_RF95.h>
#include <M5Stack.h>

#define RFM95_CS 5
#define RFM95_DIO0 36
RH_RF95 rf95(RFM95_CS, RFM95_DIO0);

// =======test limite XOR ======
//#define SIM_OCTET2 -1
//===============================

// ===== Paramètres (CANAL, SF, CRC_RADIO identiques sur Tx et Rx) =====
#define CANAL 3
#define SF 8
#define CRC_RADIO 0        // 0 = CRC matériel désactivé
#define TIMEOUT_ACK 500    // ~165 ms d'aller-retour en SF8 ; à augmenter si SF9+
#define CREDIT_MAX 5
#define EIT_MS 1000
// ===== Simulation d'erreur sur la DATA (1er essai de chaque trame) =====
#define SIM_OCTET -1       // -1 aucune | 0 type | 1 NumSeq | 2..19 payload | 20 FCS
#define SIM_LONGUEUR 0     // 1 = émet 20 octets au lieu de 21
// =======================================================================

#define E0 0
#define E1 1
#define E2 2
#define E3 3
#define E4 4
#define E5 5
#define TYPE_DATA 1
#define TYPE_ACK 2
#define LONG_DATA 21
#define LONG_ACK 3

uint8_t state, TxSeq, credit, FCS, i, lg;
bool premier;
uint32_t attente;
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
  M5.Lcd.println("Tx LLC3 + XOR");

  if (!rf95.init())
    M5.Lcd.println("init M5 failed");
  else
    M5.Lcd.println("init M5 OK");

  RH_RF95::ModemConfig cfg = { 0x72, (uint8_t)((SF << 4) | (CRC_RADIO ? 0x04 : 0x00)), 0x04 };
  rf95.setModemRegisters(&cfg);
  rf95.setFrequency(867.1 + CANAL * 0.2);
  M5.Lcd.printf("Canal %d SF%d CRC radio %d\n", CANAL, SF, CRC_RADIO);

  TxSeq = 0;
  credit = CREDIT_MAX;
  state = E0;
  delay(2000);
}

void loop() {
  gererEcran();

  switch (state) {

    case E0:   // formatage + calcul du XOR + émission
      M5.Lcd.printf("DATA %d (essai %d)\n", TxSeq, CREDIT_MAX - credit + 1);
      txbuf[0] = TYPE_DATA;
      txbuf[1] = TxSeq;
      for (i = 2; i < 20; i++) txbuf[i] = 255;
      FCS = 0;
      for (i = 0; i < 20; i++) FCS ^= txbuf[i];
      txbuf[20] = FCS;

      premier = (credit == CREDIT_MAX);
      if (premier && SIM_OCTET >= 0) { // test limite = if (premier && SIM_OCTET2 >= 0) txbuf[SIM_OCTET2] ^= 0x01;
        txbuf[SIM_OCTET] ^= 0x01;      // inverse 1 bit APRÈS le calcul du FCS
        M5.Lcd.printf("  (erreur simulee octet %d)\n", SIM_OCTET);
      }
      lg = (premier && SIM_LONGUEUR) ? LONG_DATA - 1 : LONG_DATA;

      rf95.send(txbuf, lg);
      rf95.waitPacketSent();
      credit--;
      state = E1;
      break;

    case E1:   // armement du chien de garde
      attente = millis() + TIMEOUT_ACK;
      state = E2;
      break;

    case E2:   // activer la réception
      rf95.setModeRx();
      state = E3;
      break;

    case E3:   // attente non bloquante de l'ACK
      if (millis() > attente) {
        state = E5;
      } else if (rf95.available()) {
        rxlen = sizeof(rxbuf);
        if (rf95.recv(rxbuf, &rxlen) && rxlen == LONG_ACK
            && rxbuf[0] == TYPE_ACK && rxbuf[1] == TxSeq) {
          if ((rxbuf[0] ^ rxbuf[1]) == rxbuf[2]) {
            state = E4;                          // ACK juste
          } else {
            M5.Lcd.println("ACK errone (XOR)");  // peut être un NACK déguisé
            state = E5;
          }
        } else {
          M5.Lcd.println("Trame ignoree");
          state = E2;
        }
      }
      break;

    case E4:
      M5.Lcd.printf("ACK %d OK\n", TxSeq);
      TxSeq++;
      credit = CREDIT_MAX;
      delay(EIT_MS);
      state = E0;
      break;

    case E5:
      if (credit == 0) {
        M5.Lcd.printf("ECHEC DATA %d\n", TxSeq);
        TxSeq++;
        credit = CREDIT_MAX;
        delay(EIT_MS);
      } else {
        M5.Lcd.println("Nouvelle tentative");
      }
      state = E0;
      break;

    default:
      state = E0;
      break;
  }
}
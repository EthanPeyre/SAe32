#include <SPI.h>
#include <RH_RF95.h>
#include <M5Stack.h>

#define RFM95_CS 5
#define RFM95_DIO0 36
RH_RF95 rf95(RFM95_CS, RFM95_DIO0);

// ===== Paramètres =====
#define MY_ADR 3             // adresse du nœud : 1 à 9 (différente sur chaque émetteur)
#define ADR_PUITS 0
#define CANAL 3             // identique sur TOUS les nœuds
#define SF 8                // identique sur TOUS les nœuds
#define TIMEOUT_ACK 300     // DATA + ACK ~ 125 ms en SF8 : prévoir large
#define CREDIT_MAX 5
#define EIT_MIN 5           // flux de trames à émettre : délai aléatoire (ms)
#define EIT_MAX 100         // augmente-le pour diminuer la charge
#define BACKOFF_BASE 500    // fenêtre de backoff (ms)
#define BACKOFF_EXPO 0      // 1 = backoff exponentiel (fenêtre x2 à chaque échec)
// ======================

#define E0 0
#define E1 1
#define E2 2
#define E3 3
#define E4 4
#define E5 5
#define TYPE_DATA 1
#define TYPE_ACK 2

uint8_t state, TxSeq, credit, n;
bool NewFrame;
uint16_t EIT;
uint32_t backoff, fenetre, attente;
uint32_t nbOK = 0, nbEchec = 0, nbRetx = 0;   // statistiques pour le rapport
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
  M5.Lcd.printf("Tx ALOHA  @%d\n", MY_ADR);

  if (!rf95.init())
    M5.Lcd.println("init M5 failed");
  else
    M5.Lcd.println("init M5 OK");

  RH_RF95::ModemConfig cfg = { 0x72, (uint8_t)((SF << 4) | 0x04), 0x04 };
  rf95.setModemRegisters(&cfg);
  rf95.setFrequency(867.1 + CANAL * 0.2);
  M5.Lcd.printf("Canal %d SF%d expo=%d\n", CANAL, SF, BACKOFF_EXPO);

  randomSeed(esp_random());   // chaque M5 tire des valeurs différentes
  TxSeq = 0;
  credit = CREDIT_MAX;
  NewFrame = true;
  state = E0;
  delay(2000);
}

void loop() {
  gererEcran();

  switch (state) {

    case E0:   // émission (avec EIT aléatoire si nouvelle trame)
      if (NewFrame) {
        EIT = random(EIT_MIN, EIT_MAX);
        delay(EIT);                       // arrivée d'une nouvelle trame à émettre
        NewFrame = false;
      }
      M5.Lcd.printf("DATA %d (essai %d)\n", TxSeq, CREDIT_MAX - credit + 1);
      txbuf[0] = MY_ADR;
      txbuf[1] = ADR_PUITS;
      txbuf[2] = TYPE_DATA;
      txbuf[3] = TxSeq;
      txbuf[4] = 0xAA;
      txbuf[5] = 0x55;
      rf95.send(txbuf, 6);
      rf95.waitPacketSent();
      credit--;
      state = E1;
      break;

    case E1:   // armement du chien de garde
      attente = millis() + TIMEOUT_ACK;
      state = E2;
      break;

    case E2:   // écoute de l'ACK
      rf95.setModeRx();
      state = E3;
      break;

    case E3:   // attente non bloquante
      if (millis() > attente) {
        state = E5;                              // collision potentielle
      } else if (rf95.available()) {
        rxlen = sizeof(rxbuf);
        if (rf95.recv(rxbuf, &rxlen) && rxlen == 4
            && rxbuf[2] == TYPE_ACK && rxbuf[3] == TxSeq && rxbuf[1] == MY_ADR) {
          state = E4;                            // ACK juste, bon NumSeq, pour moi
        } else {
          state = E2;                            // mauvaise trame : on réécoute
        }
      }
      break;

    case E4:   // succès
      nbOK++;
      M5.Lcd.printf("ACK %d OK | OK:%lu ECH:%lu RETX:%lu\n", TxSeq, nbOK, nbEchec, nbRetx);
      TxSeq++;
      credit = CREDIT_MAX;
      NewFrame = true;
      state = E0;
      break;

    case E5:   // échec : crédit + backoff aléatoire
      if (credit == 0) {
        nbEchec++;
        M5.Lcd.printf("ECHEC DATA %d | OK:%lu ECH:%lu RETX:%lu\n", TxSeq, nbOK, nbEchec, nbRetx);
        TxSeq++;
        credit = CREDIT_MAX;
        NewFrame = true;
      } else {
        nbRetx++;
        n = CREDIT_MAX - credit;                 // nombre d'échecs de cette trame
        if (BACKOFF_EXPO) {
          fenetre = (uint32_t)BACKOFF_BASE << (n - 1);   // 100, 200, 400, 800...
          if (fenetre > 3000) fenetre = 3000;
        } else {
          fenetre = BACKOFF_BASE;
        }
        backoff = random(0, fenetre);
        M5.Lcd.printf("Echec %d -> backoff %lu ms (fenetre %lu)\n", n, backoff, fenetre);
        delay(backoff);
      }
      state = E0;
      break;

    default:
      state = E0;
      break;
  }
}
#include <SPI.h>
#include <RH_RF95.h>
#include <M5Stack.h>
#include <stdarg.h>

#define RFM95_CS 5
#define RFM95_DIO0 36
RH_RF95 rf95(RFM95_CS, RFM95_DIO0);

// ===== Paramètres =====
#define CANAL 3
#define SF 8
#define CRC_RADIO 0
#define COULEURS 1         // 0 = tout en blanc
// ===== Simulation d'erreurs côté Rx (laisser à -1 / 0 : c'est le Tx qui choisit le scénario) =====
#define SIM_OCTET -1
#define SIM_OCTET2 -1
#define SIM_MASQUE 0xDA
#define SIM_LONGUEUR 0
// ================================================================

#define ECOUTE 1
#define TEST_RX 2
#define AFFICHAGE 3

uint8_t state;
uint32_t rxFrames = 0, nbJuste = 0, nbCorr = 0, nbNonCorr = 0, nbRedond = 0, nbLong = 0;
bool affichagePause = false;
uint16_t Sr, SPr, Sc, SPc;
uint8_t rxbuf[RH_RF95_MAX_MESSAGE_LEN];
uint8_t rxlen;

void aff(uint16_t couleur, const char *fmt, ...) {
  char buf[128];
  va_list args;
  va_start(args, fmt);
  vsnprintf(buf, sizeof(buf), fmt, args);
  va_end(args);
  Serial.print(buf);
  if (!affichagePause) {
    M5.Lcd.setTextColor(COULEURS ? couleur : WHITE, BLACK);
    M5.Lcd.print(buf);
  }
}

void gererEcran() {
  if (affichagePause) return;
  if (M5.Lcd.getCursorY() > 150) {
    M5.Lcd.fillScreen(BLACK);
    M5.Lcd.setCursor(0, 0);
  }
}

void afficherHex(uint16_t c) {
  char h[2 * 24 + 1];
  h[0] = 0;
  uint8_t n = rxlen > 24 ? 24 : rxlen;
  for (uint8_t k = 0; k < n; k++) sprintf(h + 2 * k, "%02X", rxbuf[k]);
  aff(c, "%s\n", h);
}

void afficherStats() {
  aff(WHITE, "J:%lu C:%lu X:%lu R:%lu L:%lu\n", (unsigned long)nbJuste, (unsigned long)nbCorr,
      (unsigned long)nbNonCorr, (unsigned long)nbRedond, (unsigned long)nbLong);
}

void calculer() {
  Sr  = rxbuf[20] | (rxbuf[21] << 8);
  SPr = rxbuf[22] | (rxbuf[23] << 8);
  Sc = 0;
  SPc = 0;
  for (uint8_t k = 0; k < 20; k++) {
    Sc  += rxbuf[k];
    SPc += rxbuf[k] * (k + 1);
  }
}

void analyser() {
  calculer();
  aff(WHITE, "Sr=%u Sc=%u SPr=%u SPc=%u\n", Sr, Sc, SPr, SPc);

  if (Sr == Sc && SPr == SPc) { nbJuste++; aff(GREEN, "Trame juste\n"); return; }
  if (Sr == Sc)               { nbRedond++; aff(YELLOW, "Erreur sur SP (donnees OK)\n"); return; }

  int erreur = (int)Sc - (int)Sr;
  int diff   = (int)SPc - (int)SPr;
  aff(ORANGE, "Correction utile !\n");

  if (diff == 0)          { nbRedond++;  aff(YELLOW, "Erreur sur S (donnees OK)\n"); return; }
  if (diff % erreur != 0) { nbNonCorr++; aff(RED, "Non corrigeable\n"); return; }

  int rang = diff / erreur;
  if (rang < 1 || rang > 20) { nbNonCorr++; aff(RED, "Non corrigeable (rang)\n"); return; }

  int corrige = (int)rxbuf[rang - 1] - erreur;
  if (corrige < 0 || corrige > 255) { nbNonCorr++; aff(RED, "Non corrigeable (valeur)\n"); return; }

  aff(ORANGE, "Erreur=%d Rang=%d\n", erreur, rang);
  aff(ORANGE, "Correction %02X -> %02X\n", rxbuf[rang - 1], corrige);
  rxbuf[rang - 1] = corrige;

  calculer();   // vérification après correction
  if (Sr == Sc && SPr == SPc) {
    nbCorr++;
    aff(GREEN, "=> Trame corrigee OK\n");
    afficherHex(GREEN);
  } else {
    nbNonCorr++;
    aff(RED, "=> Echec de correction\n");
  }
}

void setup() {
  Serial.begin(115200);
  M5.begin();
  M5.Power.begin();
  aff(CYAN, "Rx Reed-Solomon\n");

  if (!rf95.init()) aff(RED, "init M5 failed\n");
  else              aff(GREEN, "init M5 OK\n");

  RH_RF95::ModemConfig cfg = { 0x72, (uint8_t)((SF << 4) | (CRC_RADIO ? 0x04 : 0x00)), 0x04 };
  rf95.setModemRegisters(&cfg);
  rf95.setFrequency(867.1 + CANAL * 0.2);
  aff(WHITE, "Canal %d SF%d CRC radio %d\n", CANAL, SF, CRC_RADIO);
  aff(WHITE, "A:pause ecran  B:RAZ compteurs\n");
  aff(WHITE, "J juste C corrigee X non corr.\nR redondance L longueur\n");

  state = ECOUTE;
}

void loop() {
  M5.update();
  if (M5.BtnA.wasPressed()) {
    affichagePause = !affichagePause;
    if (!affichagePause) {
      M5.Lcd.fillScreen(BLACK);
      M5.Lcd.setCursor(0, 0);
    }
  }
  if (M5.BtnB.wasPressed()) {
    rxFrames = nbJuste = nbCorr = nbNonCorr = nbRedond = nbLong = 0;
    aff(YELLOW, "-- compteurs remis a zero --\n");
  }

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
        rxFrames++;
        gererEcran();

        if (SIM_LONGUEUR) rxlen = 23;
        if (SIM_OCTET  >= 0) rxbuf[SIM_OCTET]  ^= SIM_MASQUE;
        if (SIM_OCTET2 >= 0) rxbuf[SIM_OCTET2] ^= SIM_MASQUE;

        aff(CYAN, "#%lu (%d o)\n", (unsigned long)rxFrames, rxlen);
        afficherHex(WHITE);

        if (rxlen != 24) {
          nbLong++;
          aff(RED, "Erreur de longueur : %d !\n", rxlen);
        } else {
          analyser();
        }
        afficherStats();
      }
      state = ECOUTE;
      break;
  }
}
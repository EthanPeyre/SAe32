#include <M5Stack.h>
#include <SimpleWiNo.h>

#define MAX_DATA_LEN      64
#define MULTICAST_ADDRESS 0x0010   // identique sur toutes les cartes
#define NODE_ADDRESS      0x0002   // à changer sur chaque carte (0x0002, 0x0003...)
#define TTL_MAX           7        // 4.3
#define TABLE_SIZE        10       // 4.6

#define DEBUG_TTL                  // à commenter pour couper l'affichage détaillé

SimpleWiNo wino;

// 4.4 : numéro de séquence du prochain paquet émis
uint8_t nseq = 0;

// 4.6 : identifiant d'un paquet = {adresse source, numéro de séquence}
typedef struct {
  uint16_t srcAddr;
  uint8_t  sqn;
} identifiant;

identifiant table[TABLE_SIZE];   // mémoire des paquets déjà routés
int indexTable = 0;              // prochaine place libre

// 4.6 : retourne 1 si le paquet est déjà dans la table, sinon l'enregistre et retourne 0
int isPacketRouted(identifiant id) {
  for (int k = 0; k < TABLE_SIZE; k++) {
    if (table[k].srcAddr == id.srcAddr && table[k].sqn == id.sqn) return 1;
  }
  table[indexTable] = id;
  indexTable++;
  if (indexTable == TABLE_SIZE) indexTable = 0;
  return 0;
}

// Journal : moniteur série + écran (l'écran est effacé quand il est plein)
void afficher(const char* msg) {
  BSP_SERIAL.println(msg);
  if (M5.Lcd.getCursorY() > 220) {
    M5.Lcd.fillScreen(BLACK);
    M5.Lcd.setCursor(0, 0);
  }
  M5.Lcd.println(msg);
}

// Bouton A : affiche la table sur l'écran du M5Stack (lecture seule)
void afficherTable() {
  M5.Lcd.fillScreen(BLACK);
  M5.Lcd.setCursor(0, 0);
  M5.Lcd.printf("Table  (node 0x%X)\n", NODE_ADDRESS);
  for (int k = 0; k < TABLE_SIZE; k++) {
    if (table[k].srcAddr == 0xFFFF) {
      M5.Lcd.printf("%d: vide", k);
    } else {
      M5.Lcd.printf("%d: src=0x%X seq=%d", k, table[k].srcAddr, table[k].sqn);
    }
    if (k == indexTable) M5.Lcd.print(" <");   // prochaine place libre
    M5.Lcd.println();
  }
}

// Bouton B (ou moniteur série) : construit et envoie un paquet
void envoyer() {
  uint8_t data[MAX_DATA_LEN + 1];
  uint8_t len = 0;

  wino.encodeUi16(MULTICAST_ADDRESS, &data[len]);   // @dst
  len += 2;
  data[len] = 0;                                    // ttl initial
  len += 1;
  wino.encodeUi16(NODE_ADDRESS, &data[len]);        // @src
  len += 2;
  data[len] = nseq;                                 // nseq
  len += 1;
  memcpy(&data[len], "test", 4);                    // payload
  len += 4;

  identifiant monId = { NODE_ADDRESS, nseq };       // la source enregistre son paquet
  isPacketRouted(monId);

  char buf[30];
  snprintf(buf, sizeof(buf), "Envoi seq=%d", nseq);
  afficher(buf);
  nseq++;
  wino.send(0xFFFF, data, len);                     // broadcast niveau 2
}

void setup(void)
{
  M5.begin();
  M5.Lcd.setTextSize(2);            // texte lisible pour la présentation
  BSP_BOARD_INIT();
  BSP_SERIAL.begin(115200);

  wino.init();
  wino.set(NODE_SHORT_ADDRESS, NODE_ADDRESS);
  wino.set(NODE_PANID, 0xcafe);
  wino.set(NODE_TXPOWER, 4);
  wino.set(NODE_FREQUENCY, 868100000);
  wino.set(NODE_BANDWIDTH, 125000);
  wino.set(NODE_SPREADING_FACTOR, 7);

  // 4.6 : table vide (0xFFFF n'est l'adresse d'aucun nœud)
  for (int k = 0; k < TABLE_SIZE; k++) table[k].srcAddr = 0xFFFF;

  char buf[40];
  snprintf(buf, sizeof(buf), "Adresse : 0x%X", wino.get(NODE_SHORT_ADDRESS));
  afficher(buf);
}

void loop(void)
{
  uint8_t data[MAX_DATA_LEN + 1];   // +1 pour le '\0' d'affichage
  uint8_t len = 0;
  uint16_t srcMacAddr;
  char buf[40];
  int i;

  wino.process();
  M5.update();                      // lit l'état des boutons (obligatoire)

  // ---------- Boutons ----------
  if (M5.BtnA.wasPressed()) afficherTable();
  if (M5.BtnB.wasPressed()) envoyer();

  // ---------- Émission aussi possible depuis le moniteur série ----------
  if (BSP_SERIAL.available() > 0) {
    while (BSP_SERIAL.available() > 0) BSP_SERIAL.read();
    envoyer();
  }

  // ---------- Réception ----------
  if (wino.recv(&srcMacAddr, data, &len)) {
    i = 0;
    uint16_t multicastAddress = wino.decodeUi16(&data[i]);
    i += 2;
    uint8_t ttl = data[i];
    i += 1;
    uint16_t srcAddr = wino.decodeUi16(&data[i]);
    i += 2;
    uint8_t seq = data[i];
    i += 1;                                           // i = début de la payload

#ifdef DEBUG_TTL
    snprintf(buf, sizeof(buf), "ttl=%d src=0x%X seq=%d", ttl, srcAddr, seq);
    afficher(buf);
#endif

    identifiant id = { srcAddr, seq };
    if (multicastAddress == MULTICAST_ADDRESS && ttl <= TTL_MAX && !isPacketRouted(id)) {
      data[len] = '\0';
      afficher((char*)&data[i]);                      // payload
      data[2] = ttl + 1;                              // le TTL est toujours à l'octet 2
      wino.send(0xFFFF, data, len);                   // relais
    } else {
      afficher("Ignore");
    }
  }
}

// node 2

#include <M5Stack.h>
#include <SimpleWiNo.h>


#define MAX_DATA_LEN      64
#define MULTICAST_ADDRESS 0x0010   // identique sur toutes les cartes
#define NODE_ADDRESS      0x0001   // à changer sur chaque carte (0x0002, 0x0003...)
#define TTL_MAX 7 // TTL pour la 4.3


#define DEBUG_TTL   // à commenter pour désactiver l'affichage détaillé


SimpleWiNo wino;


// Affiche sur le moniteur série ET sur l'écran du M5Stack
void afficher(const char* msg) {
  BSP_SERIAL.println(msg);
  M5.Lcd.println(msg);
}


void setup(void)
{
  M5.begin();                          // en premier
  BSP_BOARD_INIT();
  BSP_SERIAL.begin(115200);            // pas de while(!BSP_SERIAL)
  wino.init();
  wino.set(NODE_SHORT_ADDRESS, NODE_ADDRESS);
  wino.set(NODE_PANID, 0xcafe);
  wino.set(NODE_TXPOWER, 4);
  wino.set(NODE_FREQUENCY, 868100000);
  wino.set(NODE_BANDWIDTH, 125000);
  wino.set(NODE_SPREADING_FACTOR, 7);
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


  // Émission : dès qu'on tape quelque chose dans le moniteur série
  if (BSP_SERIAL.available() > 0) {
    while (BSP_SERIAL.available() > 0) BSP_SERIAL.read();


    len = 0;
    wino.encodeUi16(MULTICAST_ADDRESS, &data[len]);  // en-tête : @dst
    len += 2;
    data[len] = 0;                                   // ttl initial (nouveau) 4.3
    len += 1;
    memcpy(&data[len], "test", 4);                   // payload
    len += 4;


    afficher("Envoi du paquet...");
    wino.send(0xFFFF, data, len);                    // broadcast niveau 2
    afficher("Envoye !");
  }


  // Réception
  if (wino.recv(&srcMacAddr, data, &len)) {
    i = 0;
    uint16_t multicastAddress = wino.decodeUi16(&data[i]);   // 1. on lit d'abord
    i += 2;
        uint8_t ttl = data[i];                           // lecture du ttl (nouveau) 4.3
    i += 1;


// Macros debug TTL
#ifdef DEBUG_TTL
    snprintf(buf, sizeof(buf), "Recu de 0x%X ttl=%d", srcMacAddr, ttl);
    afficher(buf);
#endif


    snprintf(buf, sizeof(buf), "Recu de 0x%X @dst=0x%X", srcMacAddr, multicastAddress);
    afficher(buf);                                           // 2. puis on affiche


    if (multicastAddress == MULTICAST_ADDRESS && ttl <= TTL_MAX) {
      data[len] = '\0';
      afficher((char*)&data[i]);                     // payload (maintenant à l'indice 3)
      data[i - 1] = ttl + 1;                         // incrément du ttl (nouveau)
      wino.send(0xFFFF, data, len);                  // réémission
    } else {
      afficher("Ignore");
    }
  }
}

//Node 1

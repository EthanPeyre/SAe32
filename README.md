# SAÉ 32 – Applications communicantes (M5Stack + LoRa)

Projet du BUT R&T 2e année (IUT de Blagnac), réalisé en équipe de 3
(Clément Massiot, Lisa-Marie Rakotoson, Ethan Peyre).

## Objectif
Concevoir, programmer et tester des protocoles de communication radio,
du simple envoi de trame jusqu'à un réseau de nœuds qui se relaient les messages.

## Matériel et outils
M5Stack (ESP32), module LoRa RFM95 (868 MHz), RadioHead, SimpleWiNo, Arduino IDE.

## Partie 1 : couche liaison
1. LLC1 simplex : trame de 2 octets émise sans acquittement
2. LLC3 Data-ACK : numéro de séquence, ACK, réémission après temporisation
3. FCS (XOR) : détection de trames altérées
   + extension : correction d'une erreur par trame (type Reed-Solomon simplifié)
4. ALOHA aléatoire : plusieurs émetteurs, adresses source/destination, backoff

## Partie 2 : routage par inondation (6 sprints)
multicast, TTL, adresse source + numéro de séquence,
non re-routage, table des 10 derniers paquets.

## Structure du dépôt
partie1-liaison/ · partie2-routage/ · docs/ (schémas)

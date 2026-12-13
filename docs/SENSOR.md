# Mode capteur (branche `sensor-mode`)

Nœud capteur autonome : BMP280 ou BME280 sur I2C (VDD, GND, SDA, SCL), mesures envoyées dans l'ADVERT MeshCore,
veille profonde (processeur et radio) entre deux envois.

```bash
pio run -t upload
```

Les fichiers de `release/` sont ceux du projet d'origine et ne contiennent pas ce mode.

## Mise en service (console série 115200, ou app MeshCore)

```
nodetype sensor            (console série uniquement)
password admin <15 caractères max>
set name MonCapteur        (27 octets max, 19 visibles si la position est publiée)
set sensor.region capteur87
set sensor.interval 10     (1 à 240 minutes)
```

**Le capteur endormi est injoignable.** Il reste éveillé 2 minutes après mise sous tension ou `RST`
(et 2 minutes après chaque frappe en console) : c'est le moment de le régler. `sleep off` le garde éveillé.

## Portée des envois

- `set sensor.region <nom>` (11 caractères max) : flood limité à la région. Un répéteur ne le relaie que s'il la connaît :
  `region put <nom>`, `region allowf <nom>`, `region save`.
- `set sensor.region off` : zéro saut, personne ne relaie.

La région limite le relais, pas la lecture : **les mesures circulent en clair**.

**Les valeurs lues par Home Assistant ne sont pas authentifiées.** L'ADVERT est signé (Ed25519), mais les modèles
Home Assistant ne peuvent pas vérifier la signature : ils se fient à la clé publique, qui est connue de tous.
Quelqu'un à portée radio de l'observer, ou pouvant écrire sur le broker MQTT, peut injecter de fausses mesures
ou rejouer d'anciennes. Ne pas utiliser ces valeurs pour une automatisation sensible (chauffage, alarme, hors-gel).

## Format des mesures

Champs `feat1` (bits 0-15) et `feat2` (bits 16-31) de l'ADVERT, voir `src/mesh/SensorPayload.h`.

| Bits | Contenu |
|---|---|
| 0-10 | température : 0,1 °C + 400 (2047 = absent) |
| 11-17 | humidité en % (127 = absent, BMP280) |
| 18-30 | pression : 0,1 hPa - 3000, ou batterie : 0,01 V |
| 31 | 1 = le champ précédent est la batterie |

La batterie part au premier envoi après démarrage, puis un envoi sur six (à la place de la pression).

## Home Assistant

Rien à changer sur le serveur MQTT. L'observer doit publier le paquet brut en JSON (champ `raw`, hexadécimal).

1. Relever la clé publique du capteur : `get public.key`.
2. Générer la configuration : `python3 tools/gen_homeassistant.py <clé> > meshcore_sensor.yaml`
   (modèle sans clé : `docs/homeassistant/meshcore_sensor.yaml`).
3. Adapter `state_topic` au topic de l'observer, ajouter à `configuration.yaml`, redémarrer Home Assistant.

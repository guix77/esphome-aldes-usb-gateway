# ESPHome Aldes USB gateway

[English](README.md) · [Français](README.fr.md) · [Español](README.es.md) · [Português](README.pt.md) · [Italiano](README.it.md)

<sub>Il progetto non è affiliato, approvato o sponsorizzato da Aldes.</sub>

**Un gateway USB indipendente che collega localmente le apparecchiature Aldes supportate a Home Assistant, con ESP32-S3 ed ESPHome.** Consulta temperature e consumi e controlla l’impianto senza cloud Aldes.

Ho dedicato centinaia di ore di lavoro e investito in hardware per questo progetto e i suoi predecessori<sup>[1](https://github.com/guix77/homeassistant-aldes),[2](https://github.com/guix77/esphome-aldes-tone)</sup>. Se desideri sostenere il mio lavoro e contribuire agli sviluppi futuri, puoi offrirmi un caffè.

<div align="center">

[![Buy Me a Coffee](https://img.shields.io/badge/Buy_Me_a_Coffee-FFDD00?logo=buymeacoffee&logoColor=000000)](https://buymeacoffee.com/guix77)

</div>

## Hardware e compatibilità

Servono una **[ESP32-S3 DevKitC-1 con modulo WROOM-1 N16R8](https://www.amazon.fr/dp/B0DMN5T1GQ?tag=guix77-21)** (link affiliato), con 16 MB di flash e 8 MB di PSRAM, e un cavo USB dati.

- **T.One AIR:** validato su un impianto con tre termostati, K1–K3.
- **T.One AquaAIR:** sperimentale. Anche il raffreddamento e K4–K6 non hanno una validazione hardware equivalente.
- **Altre apparecchiature Aldes, incluso T.Flow:** esplorazione con Discovery; nessun supporto di controllo dichiarato.

Consulta la [compatibilità dettagliata](docs/compatibility.md).

## Installazione

Installa da un computer con Chrome o Edge, senza ESPHome Device Builder o strumenti da riga di comando. È necessario Home Assistant 2026.11 o successivo.

1. Lascia la pompa scollegata dalla scheda. Collega il computer alla porta **COM** (USB/UART) della scheda consigliata.
2. Apri l’[installer Web](https://guix77.github.io/esphome-aldes-usb-gateway/), scegli AIR o AquaAIR e il numero di termostati configurati.
3. Fai clic su **Connect**, seleziona la porta della scheda e installa il firmware.
4. Inserisci i dati della rete Wi-Fi nell’installer.
5. In Home Assistant, aggiungi il dispositivo ESPHome rilevato. Una chiave di cifratura individuale viene configurata automaticamente; anche il fuso orario proviene da Home Assistant.
6. Per T.One AIR e AquaAIR, **togli l’alimentazione elettrica alla pompa e attendi 5 minuti**. Scollega il computer, collega la porta **USB** (USB nativa/OTG) della scheda alla porta USB della pompa con il cavo dati, quindi **ripristina l’alimentazione della pompa**. Attendi la connessione e verifica le temperature prima di controllare l’impianto.

Questa è attualmente l’unica procedura nota che garantisce uno stato iniziale corretto dell’host USB della pompa. Gli aggiornamenti successivi si effettuano via OTA da Home Assistant, senza spegnere la pompa né ripetere questa procedura.

Non combinare alimentazioni senza verificare il cablaggio. Consulta le [precauzioni di alimentazione](docs/hardware-validation.md#usb-and-power). Per problemi o reinstallazione, consulta la [guida Web dettagliata](docs/web-installation.md).

## Uso e aggiornamenti

Il firmware Web offre comandi utente, temperature di zona, modalità Air, informazioni e annullamento delle ferie, oltre alle letture di energia e costi della pompa. Le letture energetiche vengono richieste ogni 15 minuti. I costi sono stime della pompa, non fatture storiche.

I comandi sono abilitati con le protezioni del controllore. Il firmware Web non include strumenti di sviluppo, acquisizioni tecniche avanzate o modifiche temporanee automatiche di K1.

Installa gli aggiornamenti proposti dall’entità **Firmware update** in Home Assistant. Mantengono modello, numero di zone, Wi-Fi e chiave API. Se il gateway è occupato, attendi prima di riprovare. Per cambiare modello o numero di zone, usa nuovamente l’installer Web.

## Uso avanzato e sviluppo

Per personalizzare il dispositivo e accedere a funzionalità aggiuntive, anche sperimentali, consulta l’[installazione YAML](docs/installation.md). Le [opzioni di configurazione](docs/configuration.md) e il [catalogo delle entità](docs/entities.md) sono il riferimento tecnico.

**[Discovery](docs/discovery.md)** permette di osservare dati USB di altre apparecchiature Aldes senza trasmissioni applicative. Per contribuire alla conoscenza del protocollo o al codice, consulta l’[analisi del protocollo](research/protocol/protocol-analysis.md) e la [guida di sviluppo](docs/development.md).

## Contributi e licenza

Contributi e osservazioni sono benvenuti. Consulta i [contributi](CONTRIBUTING.md), il [changelog](CHANGELOG.md) e l’[indice della documentazione](docs/README.md).

Lavoro originale: MIT, Copyright (c) 2026 Guillaume Duveau. Il materiale derivato da lavori Apache-2.0 conserva licenza e attribuzioni: [LICENSE](LICENSE), [NOTICE](NOTICE), [crediti e riferimenti](docs/references.md).

# ESPHome Aldes USB Gateway

[English](README.md) · [Français](README.fr.md) · [Español](README.es.md) · [Português](README.pt.md) · [Italiano](README.it.md)

Un gateway USB indipendente per l’interoperabilità locale tra apparecchiature Aldes supportate e Home Assistant, con ESP32-S3 ed ESPHome. Consulta temperature e consumi e controlla facoltativamente l’impianto senza cloud Aldes. Il progetto non è affiliato, approvato o sponsorizzato da Aldes.

[![Buy Me a Coffee](https://img.shields.io/badge/Buy_Me_a_Coffee-Support-FFDD00?logo=buymeacoffee&logoColor=000000)](https://buymeacoffee.com/guix77)

## Hardware e compatibilità

Servono un **[ESP32-S3 DevKitC-1 con modulo WROOM-1 N16R8](https://www.amazon.fr/dp/B0DMN5T1GQ?tag=guix77-21)** (link affiliato) (16 MB flash, 8 MB PSRAM octal), un cavo USB dati ed ESPHome Device Builder o CLI. La versione ESPHome di riferimento è **2026.11.0**. Identifica i due connettori: **USB/UART per la prima installazione**, **USB nativa/OTG per la pompa**. Verifica l’alimentazione nella guida di installazione.

- **T.One AIR:** validato su un impianto con tre termostati K1–K3, negli scenari documentati.
- **T.One AquaAIR:** sperimentale, senza equivalente validazione hardware. Anche raffrescamento e K4–K6 non hanno una qualifica equivalente.
- **Altri dispositivi Aldes, incluso T.Flow:** nessun supporto di controllo dichiarato. Gli utenti avanzati possono esplorarne l’interfaccia USB con Discovery.

Consulta [compatibilità e limiti di validazione](docs/compatibility.md) prima di collegare il dispositivo.

## Installazione

1. Scegli la [configurazione AIR](examples/air.yaml) o la [configurazione AquaAIR sperimentale](examples/aquaair.yaml).
2. Adatta nome del dispositivo, numero e nomi dei termostati e fuso orario; conserva Wi-Fi e una chiave API unica nel file locale `secrets.yaml`.
3. Segui la [guida di installazione](docs/installation.md) per Device Builder o CLI, prima installazione USB/UART e aggiornamenti via rete.

Gli esempi usano pacchetti remoti fissati per versione. Il tag pubblico deve esistere per caricarli; sono disponibili esempi locali per sviluppo. Inizia in sola lettura: scritture disattivate per impostazione predefinita. Per aggiornare, conserva lo stesso YAML locale, cambia tag del pacchetto, valida, compila e installa.

## Funzioni quotidiane

- Termostati e temperature di zona, modalità Air globale, spegnimento individuale e ripristino di un setpoint confermato.
- Acquisizione energetica ogni 15 minuti, stime dei costi dell’apparecchio, programmi settimanali in sola lettura e informazioni/azioni vacanze supportate.
- Letture tecniche su richiesta, con permessi espliciti quando è necessaria una variazione temporanea K1 per tornare al funzionamento normale.

Le funzioni dipendono dal modello e dalle prove hardware. I costi possono essere ricalcolati dopo cambi tariffari: non sono fatture storiche. Non viene dedotta la posizione fisica delle serrande. Consulta [configurazione](docs/configuration.md), [entità](docs/entities.md) e [protezioni di acquisizione](docs/automatic-acquisition.md).

## Uso avanzato, Discovery e sviluppo

**Discovery** cattura i dati USB grezzi ricevuti e i diagnostici USB, con trasmissione applicativa vietata. Non implementa T.Flow né altri protocolli applicativi. Usa la [guida Discovery](docs/discovery.md) e la [configurazione Discovery](examples/discovery.yaml); ogni dispositivo conserva un unico YAML locale e sceglie un profilo.

Per studiare il protocollo, consulta [analisi del protocollo](docs/protocol-analysis.md), mappe esaustive e catture anonimizzate. Per modificare il codice, usare esempi completi ed eseguire test, vedi [sviluppo](docs/development.md) e [architettura](docs/architecture.md).

## Contributi e licenza

Contributi e osservazioni sono benvenuti in ogni lingua. Usa Issues per bug riproducibili e proposte tecniche, Discussions quando abilitate per ricerca e forum comunitari per assistenza generale. Codice e documentazione tecnica comune sono in inglese. Nessuna garanzia sui tempi di risposta o sul supporto individuale. Vedi [contributi](CONTRIBUTING.md), [changelog](CHANGELOG.md) e [indice documentale](docs/README.md).

Lavoro originale: MIT, Copyright (c) 2026 Guillaume Duveau. Gli elementi derivati da Apache-2.0 mantengono licenza e attribuzioni. Vedi [LICENSE](LICENSE), [NOTICE](NOTICE) e [provenienza](docs/references.md).

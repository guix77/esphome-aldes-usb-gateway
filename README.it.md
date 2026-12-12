# ESPHome Aldes USB gateway

[English](README.md) · [Français](README.fr.md) · [Español](README.es.md) · [Português](README.pt.md) · [Italiano](README.it.md)

<sub>Il progetto non è affiliato, approvato o sponsorizzato da Aldes.</sub>

**Un gateway USB indipendente che collega localmente le apparecchiature Aldes supportate a Home Assistant, con ESP32-S3 ed ESPHome.** Consulta temperature e consumi e controlla l’impianto senza cloud Aldes.

## Hardware e compatibilità

Servono una **[ESP32-S3 DevKitC-1 con modulo WROOM-1 N16R8](https://www.amazon.fr/dp/B0DMN5T1GQ?tag=guix77-21)** (link affiliato), con 16 MB di flash e 8 MB di PSRAM, e un cavo USB dati.

- **T.One AIR:** validato su impianti con tre e sei termostati, fino a K6. Consulta il [registro di validazione hardware](research/validation/validation.md#first-community-hardware-validation-hugz-six-zone-reading--4-december-2026).
- **T.One AquaAIR:** supporto standard; validazione hardware parziale e contributi su impianti a [cinque zone](research/validation/validation.md#aquaair-field-feedback--6-december-2026) e [sei zone](research/validation/validation.md#aquaair-ecs-and-navigation-handoff-10-december-2026), con limiti specifici per ogni funzione.
- **T.Flow Hygro+ con VMC integrata:** Benjamin segnala USB stabile, modalità Auto/Boost/Comfort/Vacation e modifiche della temperatura tra 50 e 65 °C funzionanti su un B200-FAN con v0.5.0. Installazione Web, adozione e OTA disponibili. Nano e Hygro+ senza VMC restano sperimentali, solo tramite pacchetti. Consulta la [guida T.Flow](docs/tflow.md).
- **InspirAIR Top:** profilo sperimentale di sola lettura; ruolo e compatibilità USB non verificati. Solo pacchetto ESPHome locale; consulta la [guida InspirAIR](docs/inspirair.md).
- **Altre apparecchiature Aldes:** Discovery consente un’esplorazione passiva generica, senza stabilire la compatibilità di alcun modello.

Discovery ha ricevuto trame e mostrato diagnostiche sull’impianto AIR di riferimento; gli altri modelli restano da esplorare.

Consulta il [registro di validazione hardware](research/validation/validation.md).

## Installazione

### Installazione Web (consigliata)

Installa il gateway direttamente dal browser, senza ESPHome Device Builder né riga di comando.

**[Apri l’installer Web](https://guix77.github.io/esphome-aldes-usb-gateway/)**

### Installazione e personalizzazione con ESPHome

- [Adotta un gateway installato dal Web](docs/installation.md#adoption-into-esphome)
- [Installa direttamente con i pacchetti ESPHome](docs/installation.md#esphome-packages-installation)

## Uso e aggiornamenti

Per T.One, il firmware Web offre comandi utente, temperature di zona, modalità Air, informazioni e annullamento delle ferie, oltre alle letture di energia e costi della pompa. Le letture energetiche vengono richieste ogni ora. I costi sono stime della pompa, non fatture storiche.

AquaAIR espone anche la modalità e il livello dell’acqua calda sanitaria. Entrambi i modelli sono disponibili nell’installatore Web.

T.Flow Hygro+ con VMC integrata offre dati sull’acqua calda, Auto/Boost/Comfort/Vacation e temperatura di 50–65 °C. Le altre varianti T.Flow e InspirAIR restano escluse dalla distribuzione Web.

I comandi sono abilitati con le protezioni del controllore. Il firmware Web non include strumenti di sviluppo, acquisizioni tecniche avanzate o modifiche temporanee automatiche di K1.

Gli aggiornamenti del firmware sono proposti in Home Assistant.

Consulta la [guida all’uso](docs/usage.md) per comandi e dati quotidiani.

## Uso avanzato e sviluppo

Personalizza il dispositivo ed esplora funzionalità aggiuntive, anche sperimentali, con le [opzioni di configurazione](docs/configuration.md) e il [catalogo delle entità](docs/entities.md).

**[Discovery](docs/discovery.md)** permette di osservare dati USB di altre apparecchiature Aldes senza trasmissioni applicative. Per contribuire alla conoscenza del protocollo o al codice, consulta l’[analisi del protocollo](research/reports/README.md) e la [guida di sviluppo](docs/development.md).

Vedi anche il [registro delle modifiche](CHANGELOG.md), l’[indice della documentazione](docs/README.md) e i progetti precedenti: [homeassistant-aldes](https://github.com/guix77/homeassistant-aldes) e [esphome-aldes-tone](https://github.com/guix77/esphome-aldes-tone).

## Ringraziamenti

Questa integrazione si basa sulle ricerche storiche della comunità e sui progetti precedenti dedicati agli apparecchi Aldes.

Questi contributi precedenti hanno contribuito a rendere possibile questa implementazione ESPHome:

- **[Alexandre (kikisarem)](https://github.com/kikisarem/aldes-pilot-community)**, il cui lavoro sul gateway USB T.One e sul controllo locale costituisce una base essenziale di questa implementazione ESPHome.
- **[tiagfernandes](https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974/505)**, per le acquisizioni USB di riferimento e le prime identificazioni dei dati dei termostati.
- **[djtef](https://github.com/djtef/toug)**, per il lavoro di analisi dei protocolli USB e Modbus della T.One.
- **[RD13](https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974/619)**, per le ricerche sui rapporti di programmazione, le misure tecniche e i consumi energetici.
- **[Yann Doublet](https://github.com/YannDoublet/Open-connect-box)**, per il lavoro pionieristico sulla comunicazione USB e sulla decodifica del T.Flow.
- **[Neuvidor](https://github.com/Neuvidor/Open-connect-box)**, che ha avviato le ricerche della comunità sul T.Flow, per le numerose ulteriori scoperte sul suo protocollo.
- **[benjaminsavoie33](https://github.com/guix77/esphome-aldes-usb-gateway/discussions/2#discussioncomment-20299712)**, per il primo riscontro hardware positivo T.Flow della comunità.
- **[saniho](https://github.com/saniho/aldes-bridge)**, per il lavoro sugli scambi con l’infrastruttura Aldes e sulle corrispondenze tra le modalità di funzionamento.
- **[Yanis (arreus)](https://github.com/kikisarem/aldes-pilot-community/pull/2)**, per aver esteso il supporto alle zone K5 e K6.

Grazie a tutti i collaboratori passati e attuali, sul [forum HACF](https://forum.hacf.fr/) e in questo progetto, per le ricerche, gli sviluppi, le prove hardware, le acquisizioni, i riscontri e i contributi alla manutenzione.

I contributi e le relative fonti sono descritti nella [documentazione di ricerca](research/sources.md).

Lavoro originale: MIT, Copyright (c) 2026 Guillaume Duveau. Gli adattamenti di Aldes Pilot Community mantengono Apache-2.0 e quelli di Open-connect-box, MIT; il firmware compilato include il runtime ESPHome sotto GPLv3 e le licenze delle dipendenze. Vedere [LICENSE](LICENSE), [NOTICE](NOTICE) e le [licenze di terze parti](licenses/).

## Contribuire al progetto

### Prova la tua apparecchiatura

Possiedi un apparecchio Aldes? Aiuta a validare le funzionalità esistenti e ad ampliare la compatibilità a nuovi modelli.

[Scopri cosa occorre validare](research/validation/community-validation.md)

### Partecipa alle ricerche

Restano aperte diverse sfide tecniche: connettività USB, acquisizione dei rapporti, decodifica dei protocolli ed esplorazione di nuove apparecchiature.

[Scopri le ricerche in corso](TODO.md#open-protocol-research)

### Una domanda, un’osservazione o un risultato da condividere?

Unisciti alla comunità su GitHub per parlare dei tuoi impianti, condividere esperienze e far avanzare le ricerche.

[Partecipa alle discussioni](https://github.com/guix77/esphome-aldes-usb-gateway/discussions)

Le modalità di partecipazione, inclusi i contributi al codice, sono nella [guida ai contributi](CONTRIBUTING.md).

### Sostenere il mio lavoro

Dedico molto tempo allo sviluppo, alle prove hardware e alla manutenzione di questo gateway. Se desideri sostenere il mio lavoro e contribuire agli sviluppi futuri, puoi offrirmi un caffè.

<div align="center">

[![Buy Me a Coffee](https://img.shields.io/badge/Buy_Me_a_Coffee-FFDD00?logo=buymeacoffee&logoColor=000000)](https://buymeacoffee.com/guix77)

</div>

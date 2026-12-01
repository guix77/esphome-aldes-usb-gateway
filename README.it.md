# ESPHome Aldes USB gateway

[English](README.md) · [Français](README.fr.md) · [Español](README.es.md) · [Português](README.pt.md) · [Italiano](README.it.md)

<sub>Il progetto non è affiliato, approvato o sponsorizzato da Aldes.</sub>

**Un gateway USB indipendente che collega localmente le apparecchiature Aldes supportate a Home Assistant, con ESP32-S3 ed ESPHome.** Consulta temperature e consumi e controlla l’impianto senza cloud Aldes.

## Hardware e compatibilità

Servono una **[ESP32-S3 DevKitC-1 con modulo WROOM-1 N16R8](https://www.amazon.fr/dp/B0DMN5T1GQ?tag=guix77-21)** (link affiliato), con 16 MB di flash e 8 MB di PSRAM, e un cavo USB dati.

- **T.One AIR:** validato su un impianto con tre termostati, K1–K3.
- **T.One AquaAIR:** sperimentale. Anche il raffreddamento e K4–K6 non hanno una validazione hardware equivalente.
- **T.Flow:** è disponibile dal checkout del repository un profilo sperimentale di sola lettura. Espone temperature, potenza, indicatori di funzionamento e contatori energetici decodificati dalla comunità. Non è stato provato su hardware: la compatibilità con ogni modello o firmware T.Flow, incluso Nano, non è accertata. Il profilo non è disponibile nell’installatore Web. Consulta la [guida T.Flow](docs/tflow.md) per installazione e limitazioni.
- **Altre apparecchiature Aldes:** Discovery consente un’esplorazione passiva generica, senza stabilire la compatibilità di alcun modello.

Discovery ha ricevuto trame e mostrato diagnostiche sull’impianto AIR di riferimento; gli altri modelli restano da esplorare.

Consulta il [registro di validazione hardware](research/validation/validation.md).

## Installazione

[Guida all’installazione Web](docs/installation.md#web-installation) · [Adotta in ESPHome](docs/installation.md#adoption-into-esphome) · [Installa con i pacchetti ESPHome](docs/installation.md#esphome-packages-installation)

Per l’installazione Web usa un computer con Chrome o Edge, senza ESPHome Device Builder o strumenti da riga di comando. È necessario Home Assistant 2026.11 o successivo.

1. Lascia la pompa scollegata dalla scheda. Collega il computer alla porta **COM** (USB/UART) della scheda consigliata.
2. Apri l’[installer Web](https://guix77.github.io/esphome-aldes-usb-gateway/), scegli AIR o AquaAIR e il numero di termostati configurati.
3. Fai clic su **Connect**, seleziona la porta della scheda e installa il firmware.
4. Inserisci i dati della rete Wi-Fi nell’installer.
5. In Home Assistant, aggiungi il dispositivo ESPHome rilevato. Una chiave di cifratura individuale viene configurata automaticamente; anche il fuso orario proviene da Home Assistant.
6. Per T.One AIR e AquaAIR, **togli l’alimentazione elettrica alla pompa e attendi 5 minuti**. Scollega il computer, collega la porta **USB** (USB nativa/OTG) della scheda alla porta USB della pompa con il cavo dati, quindi **ripristina l’alimentazione della pompa**. Attendi la connessione e verifica le temperature prima di controllare l’impianto.

Questa è attualmente l’unica procedura nota che garantisce uno stato iniziale corretto dell’host USB della pompa. Gli aggiornamenti successivi si effettuano via OTA da Home Assistant, senza spegnere la pompa né ripetere questa procedura.

Non combinare alimentazioni senza verificare il cablaggio. Consulta le [precauzioni di alimentazione](docs/troubleshooting.md#usb-connections-and-power). Per problemi o reinstallazione, consulta la [guida Web dettagliata](docs/installation.md#web-installation).

## Uso e aggiornamenti

Il firmware Web offre comandi utente, temperature di zona, modalità Air, informazioni e annullamento delle ferie, oltre alle letture di energia e costi della pompa. Le letture energetiche vengono richieste ogni ora. I costi sono stime della pompa, non fatture storiche.

AquaAIR espone anche la modalità e il livello dell’acqua calda sanitaria; il supporto rimane sperimentale.

I comandi sono abilitati con le protezioni del controllore. Il firmware Web non include strumenti di sviluppo, acquisizioni tecniche avanzate o modifiche temporanee automatiche di K1.

Installa gli aggiornamenti proposti dall’entità **Firmware update** in Home Assistant. Mantengono modello, numero di zone, Wi-Fi e chiave API. L’aggiornamento non verifica le operazioni in corso: attendi la fine di comandi e acquisizioni prima di avviarlo. Per cambiare modello o numero di zone, usa nuovamente l’installer Web.

Consulta la [guida all’uso](docs/usage.md) per comandi e dati quotidiani.

## Uso avanzato e sviluppo

Per personalizzare il dispositivo e accedere a funzionalità aggiuntive, anche sperimentali, consulta l’[installazione YAML](docs/installation.md). Le [opzioni di configurazione](docs/configuration.md) e il [catalogo delle entità](docs/entities.md) sono il riferimento tecnico.

**[Discovery](docs/discovery.md)** permette di osservare dati USB di altre apparecchiature Aldes senza trasmissioni applicative. Per contribuire alla conoscenza del protocollo o al codice, consulta l’[analisi del protocollo](research/reports/README.md) e la [guida di sviluppo](docs/development.md).

Vedi anche il [registro delle modifiche](CHANGELOG.md), l’[indice della documentazione](docs/README.md) e i progetti precedenti: [homeassistant-aldes](https://github.com/guix77/homeassistant-aldes) e [esphome-aldes-tone](https://github.com/guix77/esphome-aldes-tone).

## Ringraziamenti

Questo progetto prosegue diversi anni di ricerca e sviluppo condotti dalla comunità intorno alle apparecchiature Aldes.

Un grande grazie a:

- **[Alexandre (kikisarem)](https://github.com/kikisarem/aldes-pilot-community)**, il cui lavoro sul gateway USB T.One e sul controllo locale costituisce una base essenziale di questa implementazione ESPHome.
- **[tiagfernandes](https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974/505)**, per le acquisizioni USB di riferimento e le prime identificazioni dei dati dei termostati.
- **[djtef](https://github.com/djtef/toug)**, per il lavoro di reverse engineering dei protocolli USB e Modbus della T.One.
- **[RD13](https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974/619)**, per le ricerche sui rapporti di programmazione, le misure tecniche e i consumi energetici.
- **[Yann Doublet](https://github.com/YannDoublet/Open-connect-box)**, per il lavoro pionieristico sulla comunicazione USB e sulla decodifica del T.Flow.
- **[Neuvidor](https://github.com/Neuvidor/Open-connect-box)**, che ha avviato le ricerche della comunità sul T.Flow, per le numerose ulteriori scoperte sul suo protocollo.
- **[saniho](https://github.com/saniho/aldes-bridge)**, per il lavoro sugli scambi con l’infrastruttura Aldes e sulle corrispondenze tra le modalità di funzionamento.
- **[Yanis (arreus)](https://github.com/kikisarem/aldes-pilot-community/pull/2)**, per aver esteso il supporto alle zone K5 e K6.

Grazie anche a tutti i partecipanti del [forum HACF](https://forum.hacf.fr/) che hanno condiviso osservazioni, esperimenti e conoscenze nel corso degli anni.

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

# ESPHome Aldes USB gateway

[English](README.md) · [Français](README.fr.md) · [Español](README.es.md) · [Português](README.pt.md) · [Italiano](README.it.md)

<sub>Este projeto não é afiliado, apoiado ou patrocinado pela Aldes.</sub>

**Uma gateway USB independente que liga equipamentos Aldes compatíveis ao Home Assistant localmente, com um ESP32-S3 e ESPHome.** Consulte temperaturas e consumos e controle a instalação sem a nuvem Aldes.

## Hardware e compatibilidade

É necessária uma **[ESP32-S3 DevKitC-1 com módulo WROOM-1 N16R8](https://www.amazon.fr/dp/B0DMN5T1GQ?tag=guix77-21)** (link de afiliado), com 16 MB de flash e 8 MB de PSRAM, e um cabo USB de dados.

- **T.One AIR:** validado numa instalação com três termóstatos, K1–K3.
- **T.One AquaAIR:** experimental. O arrefecimento e K4–K6 também não têm validação física equivalente.
- **T.Flow:** existe um perfil experimental só de leitura, disponível a partir de uma cópia do repositório. Expõe temperaturas, potência, indicadores de funcionamento e contadores de energia descodificados pela comunidade. Ainda não foi testado em hardware: a compatibilidade com cada modelo ou firmware T.Flow, incluindo o Nano, não está estabelecida. O instalador Web não disponibiliza este perfil. Consulte o [guia T.Flow](docs/tflow.md) para instalação e limitações.
- **Outros equipamentos Aldes:** o Discovery permite exploração passiva genérica, mas não estabelece a compatibilidade de qualquer modelo.

O Discovery recebeu tramas e apresentou diagnósticos na instalação AIR de referência; os outros modelos continuam por explorar.

Consulte o [registo de validação física](research/validation/validation.md).

## Instalação

[Guia de instalação Web](docs/installation.md#web-installation) · [Adotar no ESPHome](docs/installation.md#adoption-into-esphome) · [Instalar com pacotes ESPHome](docs/installation.md#esphome-packages-installation)

Para a instalação Web, utilize um computador com Chrome ou Edge, sem ESPHome Device Builder ou ferramentas de linha de comandos. É necessário Home Assistant 2026.11 ou posterior.

1. Mantenha a bomba desligada da placa. Ligue o computador à porta **COM** (USB/UART) da placa recomendada.
2. Abra o [instalador Web](https://guix77.github.io/esphome-aldes-usb-gateway/), escolha AIR ou AquaAIR e o número de termóstatos configurados.
3. Clique em **Connect**, selecione a porta da placa e instale o firmware.
4. Introduza os dados da rede Wi-Fi no instalador.
5. No Home Assistant, adicione o dispositivo ESPHome descoberto. Uma chave de encriptação individual é configurada automaticamente; o fuso horário também vem do Home Assistant.
6. Para T.One AIR e AquaAIR, **corte a alimentação elétrica da bomba e aguarde 5 minutos**. Desligue o computador, ligue a porta **USB** (USB nativo/OTG) da placa à porta USB da bomba com o cabo de dados e **volte a ligar a alimentação da bomba**. Aguarde a ligação e verifique as temperaturas antes de controlar o equipamento.

Este é atualmente o único procedimento conhecido que garante um estado inicial correto do anfitrião USB da bomba. As atualizações seguintes são feitas por OTA pelo Home Assistant, sem desligar a bomba nem repetir este procedimento.

Não combine fontes de alimentação sem verificar a cablagem. Consulte as [precauções de alimentação](docs/troubleshooting.md#usb-connections-and-power). Para resolver problemas ou reinstalar, consulte o [guia Web detalhado](docs/installation.md#web-installation).

## Utilização e atualizações

O firmware Web disponibiliza comandos de utilizador, temperaturas das zonas, modo Air, informações e cancelamento de férias, além das leituras de energia e custos da bomba. As leituras energéticas são pedidas a cada hora. Os custos são estimativas da bomba, não faturas históricas.

AquaAIR também disponibiliza o modo e o nível de água quente sanitária; o suporte continua experimental.

Os comandos estão ativados com as proteções do controlador. O firmware Web não inclui ferramentas de desenvolvimento, aquisições técnicas avançadas nem alterações temporárias automáticas de K1.

Instale as atualizações propostas pela entidade **Firmware update** no Home Assistant. Conservam o modelo, o número de zonas, o Wi-Fi e a chave API. A atualização não verifica operações em curso; aguarde pelo fim dos comandos e aquisições antes de a iniciar. Para mudar de modelo ou de número de zonas, utilize novamente o instalador Web.

Consulte o [guia de utilização](docs/usage.md) para comandos e dados do dia a dia.

## Utilização avançada e desenvolvimento

Para personalizar o dispositivo e aceder a funcionalidades adicionais, incluindo experimentais, consulte a [instalação YAML](docs/installation.md). As [opções de configuração](docs/configuration.md) e o [catálogo de entidades](docs/entities.md) são a referência técnica.

**[Discovery](docs/discovery.md)** permite observar dados USB de outros equipamentos Aldes sem transmissão de aplicação. Para contribuir para o conhecimento do protocolo ou para o código, consulte a [análise do protocolo](research/reports/README.md) e o [guia de desenvolvimento](docs/development.md).

Consulte também o [registo de alterações](CHANGELOG.md), o [índice da documentação](docs/README.md) e os projetos anteriores: [homeassistant-aldes](https://github.com/guix77/homeassistant-aldes) e [esphome-aldes-tone](https://github.com/guix77/esphome-aldes-tone).

## Agradecimentos

Este projeto dá continuidade a vários anos de investigação e desenvolvimento realizados pela comunidade em torno dos equipamentos Aldes.

Um grande obrigado a:

- **[Alexandre (kikisarem)](https://github.com/kikisarem/aldes-pilot-community)**, cujos trabalhos sobre a gateway USB T.One e o controlo local constituem uma base essencial desta implementação ESPHome.
- **[tiagfernandes](https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974/505)**, pelas capturas USB de referência e pelas primeiras identificações dos dados dos termóstatos.
- **[djtef](https://github.com/djtef/toug)**, pelos trabalhos de engenharia inversa dos protocolos USB e Modbus da T.One.
- **[RD13](https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974/619)**, pelas investigações sobre os relatórios de programação, as medições técnicas e os consumos energéticos.
- **[Yann Doublet](https://github.com/YannDoublet/Open-connect-box)**, pelos trabalhos pioneiros sobre a comunicação USB e a descodificação do T.Flow.
- **[Neuvidor](https://github.com/Neuvidor/Open-connect-box)**, impulsionador das investigações comunitárias sobre o T.Flow, pelas muitas descobertas adicionais sobre o seu protocolo.
- **[saniho](https://github.com/saniho/aldes-bridge)**, pelos trabalhos sobre as comunicações com a infraestrutura Aldes e as correspondências entre modos de funcionamento.
- **[Yanis (arreus)](https://github.com/kikisarem/aldes-pilot-community/pull/2)**, por alargar o suporte às zonas K5 e K6.

Obrigado também a todos os participantes do [fórum HACF](https://forum.hacf.fr/) que partilharam observações, experiências e conhecimentos ao longo dos anos.

As contribuições e as respetivas fontes estão detalhadas na [documentação de investigação](research/sources.md).

Trabalho original: MIT, Copyright (c) 2026 Guillaume Duveau. As adaptações de Aldes Pilot Community mantêm Apache-2.0 e as de Open-connect-box, MIT; o firmware compilado inclui o runtime ESPHome sob GPLv3 e as licenças das dependências. Consulte [LICENSE](LICENSE), [NOTICE](NOTICE) e as [licenças de terceiros](licenses/).

## Contribuir para o projeto

### Teste o seu equipamento

Tem um equipamento Aldes? Ajude a validar as funcionalidades existentes e a alargar a compatibilidade a novos modelos.

[Ver o que precisa de validação](research/validation/community-validation.md)

### Participe nas investigações

Continuam em aberto vários desafios técnicos: conectividade USB, aquisição de relatórios, descodificação de protocolos e exploração de novos equipamentos.

[Descobrir as investigações em curso](TODO.md#open-protocol-research)

### Uma pergunta, uma observação ou um resultado para partilhar?

Junte-se à comunidade no GitHub para conversar sobre as suas instalações, partilhar experiências e fazer avançar as investigações.

[Participar nas discussões](https://github.com/guix77/esphome-aldes-usb-gateway/discussions)

As formas de participação, incluindo contribuições para o código, estão no [guia de contribuição](CONTRIBUTING.md).

### Apoiar o meu trabalho

Dedico muito tempo ao desenvolvimento, aos testes de hardware e à manutenção desta gateway. Se quiser apoiar o meu trabalho e contribuir para futuros desenvolvimentos, pode oferecer-me um café.

<div align="center">

[![Buy Me a Coffee](https://img.shields.io/badge/Buy_Me_a_Coffee-FFDD00?logo=buymeacoffee&logoColor=000000)](https://buymeacoffee.com/guix77)

</div>

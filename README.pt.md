# ESPHome Aldes USB gateway

[English](README.md) · [Français](README.fr.md) · [Español](README.es.md) · [Português](README.pt.md) · [Italiano](README.it.md)

<sub>Este projeto não é afiliado, apoiado ou patrocinado pela Aldes.</sub>

**Uma gateway USB independente que liga equipamentos Aldes compatíveis ao Home Assistant localmente, com um ESP32-S3 e ESPHome.** Consulte temperaturas e consumos e controle a instalação sem a nuvem Aldes.

## Hardware e compatibilidade

É necessária uma **[ESP32-S3 DevKitC-1 com módulo WROOM-1 N16R8](https://www.amazon.fr/dp/B0DMN5T1GQ?tag=guix77-21)** (link de afiliado), com 16 MB de flash e 8 MB de PSRAM, e um cabo USB de dados.

- **T.One AIR:** validado em instalações com três e seis termóstatos, até K6. Consulte o [registo de validação física](research/validation/validation.md#first-community-hardware-validation-hugz-six-zone-reading--4-december-2026).
- **T.One AquaAIR:** suporte padrão; [validação parcial numa instalação de cinco zonas](research/validation/validation.md#aquaair-field-feedback--6-december-2026).
- **T.Flow:** existe um perfil experimental de telemetria e controlo, disponível a partir de uma cópia do repositório. Expõe telemetria comunitária e comandos nativos de temperatura/modo cuja escrita ainda não foi validada fisicamente nesta gateway. Um [primeiro resultado positivo de hardware da comunidade](research/topics/tflow/README.md#first-community-hardware-feedback--10-december-2026) abrange uma instalação Hygro+ com uma correção CDC local. A compatibilidade universal, incluindo o Nano, e a validação física do patch integrado continuam por estabelecer. O instalador Web não disponibiliza este perfil. Consulte o [guia T.Flow](docs/tflow.md) para instalação e limitações.
- **Outros equipamentos Aldes:** o Discovery permite exploração passiva genérica, mas não estabelece a compatibilidade de qualquer modelo.

O Discovery recebeu tramas e apresentou diagnósticos na instalação AIR de referência; os outros modelos continuam por explorar.

Consulte o [registo de validação física](research/validation/validation.md).

## Instalação

### Instalação Web (recomendada)

Instale a gateway diretamente no navegador, sem ESPHome Device Builder nem linha de comandos.

**[Abrir o instalador Web](https://guix77.github.io/esphome-aldes-usb-gateway/)**

### Instalação e personalização com ESPHome

- [Adotar uma gateway instalada pela Web](docs/installation.md#adoption-into-esphome)
- [Instalar diretamente com pacotes ESPHome](docs/installation.md#esphome-packages-installation)

## Utilização e atualizações

O firmware Web disponibiliza comandos de utilizador, temperaturas das zonas, modo Air, informações e cancelamento de férias, além das leituras de energia e custos da bomba. As leituras energéticas são pedidas a cada hora. Os custos são estimativas da bomba, não faturas históricas.

AquaAIR também disponibiliza o modo e o nível de água quente sanitária. Ambos os modelos estão disponíveis no instalador Web.

Os comandos estão ativados com as proteções do controlador. O firmware Web não inclui ferramentas de desenvolvimento, aquisições técnicas avançadas nem alterações temporárias automáticas de K1.

As atualizações do firmware são disponibilizadas no Home Assistant.

Consulte o [guia de utilização](docs/usage.md) para comandos e dados do dia a dia.

## Utilização avançada e desenvolvimento

Personalize o dispositivo e explore funcionalidades adicionais, incluindo experimentais, com as [opções de configuração](docs/configuration.md) e o [catálogo de entidades](docs/entities.md).

**[Discovery](docs/discovery.md)** permite observar dados USB de outros equipamentos Aldes sem transmissão de aplicação. Para contribuir para o conhecimento do protocolo ou para o código, consulte a [análise do protocolo](research/reports/README.md) e o [guia de desenvolvimento](docs/development.md).

Consulte também o [registo de alterações](CHANGELOG.md), o [índice da documentação](docs/README.md) e os projetos anteriores: [homeassistant-aldes](https://github.com/guix77/homeassistant-aldes) e [esphome-aldes-tone](https://github.com/guix77/esphome-aldes-tone).

## Agradecimentos

Esta integração baseia-se na investigação histórica da comunidade e em projetos anteriores sobre equipamentos Aldes.

Estas contribuições anteriores ajudaram a tornar possível esta implementação ESPHome:

- **[Alexandre (kikisarem)](https://github.com/kikisarem/aldes-pilot-community)**, cujos trabalhos sobre a gateway USB T.One e o controlo local constituem uma base essencial desta implementação ESPHome.
- **[tiagfernandes](https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974/505)**, pelas capturas USB de referência e pelas primeiras identificações dos dados dos termóstatos.
- **[djtef](https://github.com/djtef/toug)**, pelos trabalhos de análise dos protocolos USB e Modbus da T.One.
- **[RD13](https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974/619)**, pelas investigações sobre os relatórios de programação, as medições técnicas e os consumos energéticos.
- **[Yann Doublet](https://github.com/YannDoublet/Open-connect-box)**, pelos trabalhos pioneiros sobre a comunicação USB e a descodificação do T.Flow.
- **[Neuvidor](https://github.com/Neuvidor/Open-connect-box)**, impulsionador das investigações comunitárias sobre o T.Flow, pelas muitas descobertas adicionais sobre o seu protocolo.
- **[benjaminsavoie33](https://github.com/guix77/esphome-aldes-usb-gateway/discussions/2#discussioncomment-20299712)**, pelo primeiro resultado positivo de hardware T.Flow da comunidade com uma correção CDC local.
- **[saniho](https://github.com/saniho/aldes-bridge)**, pelos trabalhos sobre as comunicações com a infraestrutura Aldes e as correspondências entre modos de funcionamento.
- **[Yanis (arreus)](https://github.com/kikisarem/aldes-pilot-community/pull/2)**, por alargar o suporte às zonas K5 e K6.

Obrigado a todos os colaboradores passados e atuais, no [fórum HACF](https://forum.hacf.fr/) e neste projeto, pela investigação, desenvolvimento, testes de hardware, capturas, feedback e contribuições para a manutenção.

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

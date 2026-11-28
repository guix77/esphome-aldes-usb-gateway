# ESPHome Aldes USB Gateway

[English](README.md) · [Français](README.fr.md) · [Español](README.es.md) · [Português](README.pt.md) · [Italiano](README.it.md)

Uma gateway USB independente para a interoperabilidade local entre equipamentos Aldes compatíveis e o Home Assistant, com um ESP32-S3 e ESPHome. Consulte temperaturas e consumos e controle opcionalmente a instalação sem a nuvem Aldes. Este projeto não é afiliado, apoiado ou patrocinado pela Aldes.

[![Buy Me a Coffee](https://img.shields.io/badge/Buy_Me_a_Coffee-Support-FFDD00?logo=buymeacoffee&logoColor=000000)](https://buymeacoffee.com/guix77)

## Hardware e compatibilidade

É necessário um **[ESP32-S3 DevKitC-1 com módulo WROOM-1 N16R8](https://www.amazon.fr/dp/B0DMN5T1GQ?tag=guix77-21)** (link de afiliado) (16 MB flash, 8 MB PSRAM octal), cabo USB de dados e ESPHome Device Builder ou CLI. A versão ESPHome de referência é **2026.11.0**. Identifique os dois conectores: **USB/UART para a primeira instalação**, **USB nativo/OTG para a bomba**. Verifique a alimentação no guia de instalação.

- **T.One AIR:** validado numa instalação com três termóstatos K1–K3, nos cenários documentados.
- **T.One AquaAIR:** experimental, sem validação equivalente em hardware. Arrefecimento e K4–K6 também não têm qualificação equivalente.
- **Outros equipamentos Aldes, incluindo T.Flow:** não é anunciado suporte de controlo. Utilizadores avançados podem explorar a interface USB com Discovery.

Consulte a [compatibilidade e os limites de validação](docs/compatibility.md) antes de ligar o equipamento.

## Instalação

1. Escolha a [configuração AIR](examples/air.yaml) ou a [configuração AquaAIR experimental](examples/aquaair.yaml).
2. Adapte o nome do dispositivo, número e nomes dos termóstatos e fuso horário; guarde Wi-Fi e uma chave API única no ficheiro local `secrets.yaml`.
3. Siga o [guia de instalação](docs/installation.md) para Device Builder ou CLI, primeira instalação por USB/UART e atualizações pela rede.

Os exemplos usam pacotes remotos fixados por versão. A etiqueta pública tem de existir para os carregar; existem exemplos locais de desenvolvimento. Comece só em leitura: escritas desativadas por omissão. Para atualizar, conserve o mesmo YAML local, altere a etiqueta do pacote, valide, compile e instale.

## Funcionalidades do dia a dia

- Termóstatos e temperaturas por zona, modo Air global, desligamento individual e reposição de um valor confirmado.
- Aquisição energética a cada 15 minutos, estimativas de custos do equipamento, programas semanais só de leitura e informações/ações de férias suportadas.
- Leituras técnicas a pedido, com permissões explícitas quando uma alteração temporária de K1 é necessária para regressar ao funcionamento normal.

As funcionalidades dependem do modelo e da evidência de hardware. Os custos podem ser recalculados após alteração de tarifas: não são faturas históricas. Não se deduz a posição física das comportas. Consulte [configuração](docs/configuration.md), [entidades](docs/entities.md) e [proteções de aquisição](docs/automatic-acquisition.md).

## Utilização avançada, Discovery e desenvolvimento

**Discovery** captura os dados USB brutos recebidos e os diagnósticos USB, com transmissão aplicacional proibida. Não implementa T.Flow nem outro protocolo aplicacional. Use o [guia Discovery](docs/discovery.md) e a [configuração Discovery](examples/discovery.yaml); cada dispositivo mantém um único YAML local e escolhe um perfil.

Para investigar o protocolo, consulte [análise do protocolo](docs/protocol-analysis.md), mapas exaustivos e capturas anonimizadas. Para alterar código, usar exemplos completos e executar testes, veja [desenvolvimento](docs/development.md) e [arquitetura](docs/architecture.md).

## Contribuições e licença

São bem-vindas contribuições e observações em todas as línguas. Use Issues para erros reproduzíveis e propostas técnicas, Discussions quando ativadas para investigação e fóruns comunitários para ajuda geral. Código e documentação técnica comum estão em inglês. Sem prazo de resposta ou apoio individual garantidos. Consulte [contribuições](CONTRIBUTING.md), [changelog](CHANGELOG.md) e [índice documental](docs/README.md).

Trabalho original: MIT, Copyright (c) 2026 Guillaume Duveau. Os elementos derivados de Apache-2.0 conservam licença e atribuições. Veja [LICENSE](LICENSE), [NOTICE](NOTICE) e [proveniência](docs/references.md).

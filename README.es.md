# ESPHome Aldes USB Gateway

[English](README.md) · [Français](README.fr.md) · [Español](README.es.md) · [Português](README.pt.md) · [Italiano](README.it.md)

Una pasarela USB independiente para la interoperabilidad local entre los equipos Aldes compatibles y Home Assistant, con un ESP32-S3 y ESPHome. Consulte temperaturas y consumos y controle opcionalmente su instalación sin la nube de Aldes. Este proyecto no está afiliado, respaldado ni patrocinado por Aldes.

[![Buy Me a Coffee](https://img.shields.io/badge/Buy_Me_a_Coffee-Support-FFDD00?logo=buymeacoffee&logoColor=000000)](https://buymeacoffee.com/guix77)

## Hardware y compatibilidad

Necesita un **[ESP32-S3 DevKitC-1 con módulo WROOM-1 N16R8](https://www.amazon.fr/dp/B0DMN5T1GQ?tag=guix77-21)** (enlace de afiliado) (16 MB flash, 8 MB PSRAM octal), un cable USB de datos y ESPHome Device Builder o CLI. La versión ESPHome de referencia es **2026.11.0**. Identifique ambos puertos: **USB/UART para la primera instalación**, **USB nativo/OTG para la bomba**. Compruebe la alimentación en la guía de instalación.

- **T.One AIR:** validado en una instalación de tres termostatos K1–K3, en los escenarios documentados.
- **T.One AquaAIR:** experimental, sin validación equivalente en hardware. Refrigeración y K4–K6 tampoco tienen una cualificación equivalente.
- **Otros equipos Aldes, incluido T.Flow:** no se anuncia soporte de control. Los usuarios avanzados pueden explorar su interfaz USB con Discovery.

Consulte la [compatibilidad y los límites de validación](docs/compatibility.md) antes de conectar el equipo.

## Instalación

1. Elija la [configuración AIR](examples/air.yaml) o la [configuración AquaAIR experimental](examples/aquaair.yaml).
2. Adapte el nombre del dispositivo, número y nombres de termostatos y zona horaria; guarde Wi-Fi y una clave API única en su archivo local `secrets.yaml`.
3. Siga la [guía de instalación](docs/installation.md) para Device Builder o CLI, primera instalación por USB/UART y actualizaciones por red.

Los ejemplos usan paquetes remotos fijados por versión. La etiqueta pública debe existir para cargarlos; hay ejemplos locales para desarrollo. Empiece en solo lectura: las escrituras están desactivadas por defecto. Para actualizar, conserve el mismo YAML local, cambie la etiqueta del paquete, valide, compile e instale.

## Funciones de uso diario

- Termostatos y temperaturas por zona, modo Air global, apagado individual y restauración de una consigna confirmada.
- Adquisición energética cada 15 minutos, estimaciones de costes del equipo, programas semanales de solo lectura e información/acciones de vacaciones compatibles.
- Lecturas técnicas bajo demanda, con permisos explícitos cuando sea necesario cambiar temporalmente K1 para volver al funcionamiento normal.

Las funciones dependen del modelo y la evidencia de hardware. Los costes pueden recalcularse al cambiar tarifas: no son facturas históricas. No se deduce la posición física de las compuertas. Consulte [configuración](docs/configuration.md), [entidades](docs/entities.md) y [protecciones de adquisición](docs/automatic-acquisition.md).

## Uso avanzado, Discovery y desarrollo

**Discovery** captura los datos USB brutos recibidos y diagnósticos USB, con transmisión de aplicación prohibida. No implementa T.Flow ni otro protocolo de aplicación. Use la [guía Discovery](docs/discovery.md) y la [configuración Discovery](examples/discovery.yaml); cada dispositivo conserva un único YAML local y elige un perfil.

Para investigar el protocolo, consulte [análisis del protocolo](docs/protocol-analysis.md), mapas exhaustivos y capturas anonimizadas. Para modificar código, usar ejemplos completos y ejecutar pruebas, vea [desarrollo](docs/development.md) y [arquitectura](docs/architecture.md).

## Contribuciones y licencia

Se aceptan contribuciones y observaciones en cualquier idioma. Use Issues para errores reproducibles y propuestas técnicas, Discussions cuando estén habilitadas para investigación y foros comunitarios para ayuda general. Código y documentación técnica común están en inglés. No se garantiza plazo de respuesta ni soporte individual. Consulte [contribuciones](CONTRIBUTING.md), [changelog](CHANGELOG.md) e [índice documental](docs/README.md).

Trabajo original: MIT, Copyright (c) 2026 Guillaume Duveau. Los elementos derivados de Apache-2.0 conservan licencia y atribuciones. Vea [LICENSE](LICENSE), [NOTICE](NOTICE) y [procedencia](docs/references.md).

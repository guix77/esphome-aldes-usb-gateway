# ESPHome Aldes USB gateway

[English](README.md) · [Français](README.fr.md) · [Español](README.es.md) · [Português](README.pt.md) · [Italiano](README.it.md)

<sub>Este proyecto no está afiliado, respaldado ni patrocinado por Aldes.</sub>

**Una pasarela USB independiente que conecta los equipos Aldes compatibles con Home Assistant en local, mediante un ESP32-S3 y ESPHome.** Consulte temperaturas y consumos y controle su instalación sin la nube de Aldes.

He dedicado cientos de horas de trabajo e invertido en material para este proyecto y sus predecesores<sup>[1](https://github.com/guix77/homeassistant-aldes),[2](https://github.com/guix77/esphome-aldes-tone)</sup>. Si desea apoyar mi trabajo y contribuir a futuros desarrollos, puede invitarme a un café.

<div align="center">

[![Buy Me a Coffee](https://img.shields.io/badge/Buy_Me_a_Coffee-FFDD00?logo=buymeacoffee&logoColor=000000)](https://buymeacoffee.com/guix77)

</div>

## Hardware y compatibilidad

Necesita una **[ESP32-S3 DevKitC-1 con módulo WROOM-1 N16R8](https://www.amazon.fr/dp/B0DMN5T1GQ?tag=guix77-21)** (enlace de afiliado), con 16 MB de flash y 8 MB de PSRAM, y un cable USB de datos.

- **T.One AIR:** validado en una instalación con tres termostatos, K1–K3.
- **T.One AquaAIR:** experimental. La refrigeración y K4–K6 tampoco tienen una validación física equivalente.
- **T.Flow:** hay un perfil experimental de solo lectura disponible desde una copia del repositorio. Expone temperaturas, potencia, indicadores de funcionamiento y contadores de energía decodificados por la comunidad. No se ha probado en hardware: la compatibilidad con cada modelo o firmware T.Flow, incluido Nano, no está establecida. El instalador Web no ofrece este perfil. Consulte la [guía de T.Flow](docs/tflow.md) para la instalación y las limitaciones.
- **Otros equipos Aldes:** Discovery permite una exploración pasiva genérica, pero no establece la compatibilidad de ningún modelo.

Discovery ha recibido tramas y mostrado diagnósticos en la instalación AIR de referencia; los demás modelos siguen pendientes de exploración.

Consulte el [registro de validación física](research/validation/validation.md).

## Instalación

[Guía de instalación Web](docs/installation.md#web-installation) · [Adoptar en ESPHome](docs/installation.md#adoption-into-esphome) · [Instalar con paquetes ESPHome](docs/installation.md#esphome-packages-installation)

Para la instalación Web, utilice un ordenador con Chrome o Edge, sin ESPHome Device Builder ni herramientas de línea de comandos. Se requiere Home Assistant 2026.11 o posterior.

1. Mantenga la bomba desconectada de la placa. Conecte el ordenador al puerto **COM** (USB/UART) de la placa recomendada.
2. Abra el [instalador Web](https://guix77.github.io/esphome-aldes-usb-gateway/), seleccione AIR o AquaAIR y el número de termostatos configurados.
3. Pulse **Connect**, seleccione el puerto de la placa e instale el firmware.
4. Introduzca los datos de su red Wi-Fi en el instalador.
5. En Home Assistant, añada el dispositivo ESPHome descubierto. Se configura automáticamente una clave de cifrado individual; la zona horaria también procede de Home Assistant.
6. Para T.One AIR y AquaAIR, **corte la alimentación eléctrica de la bomba y espere 5 minutos**. Desconecte el ordenador, conecte el puerto **USB** (USB nativo/OTG) de la placa al puerto USB de la bomba con el cable de datos y **vuelva a conectar la alimentación de la bomba**. Espere la conexión y compruebe las temperaturas antes de controlar el equipo.

Actualmente, este es el único procedimiento conocido que garantiza un estado inicial correcto del host USB de la bomba. Las actualizaciones posteriores se realizan por OTA desde Home Assistant, sin apagar la bomba ni repetir este procedimiento.

No combine fuentes de alimentación sin comprobar el cableado. Consulte las [precauciones de alimentación](docs/troubleshooting.md#usb-connections-and-power). Para resolver problemas o reinstalar, consulte la [guía Web detallada](docs/installation.md#web-installation).

## Uso y actualizaciones

El firmware Web ofrece controles de usuario, temperaturas de zona, modo Air, información y cancelación de vacaciones, y lecturas de energía y costes de la bomba. Las lecturas energéticas se solicitan cada hora. Los costes son estimaciones de la bomba, no facturas históricas.

AquaAIR también ofrece el modo y el nivel de agua caliente sanitaria; su compatibilidad sigue siendo experimental.

Los controles están habilitados con las protecciones del controlador. El firmware Web no incluye herramientas de desarrollo, adquisiciones técnicas avanzadas ni cambios temporales automáticos de K1.

Instale las actualizaciones propuestas mediante la entidad **Firmware update** de Home Assistant. Conservan el modelo, el número de zonas, el Wi-Fi y la clave API. La actualización no comprueba las operaciones en curso; espere a que terminen los comandos y las adquisiciones antes de iniciarla. Para cambiar de modelo o de número de zonas, vuelva a utilizar el instalador Web.

Consulte la [guía de uso](docs/usage.md) para los controles y datos cotidianos.

## Uso avanzado y desarrollo

Para personalizar el dispositivo y acceder a funciones adicionales, incluidas experimentales, consulte la [instalación YAML](docs/installation.md). Las [opciones de configuración](docs/configuration.md) y el [catálogo de entidades](docs/entities.md) son la referencia técnica.

**[Discovery](docs/discovery.md)** permite observar datos USB de otros equipos Aldes sin transmisión de aplicación. Para contribuir al conocimiento del protocolo o al código, consulte el [análisis del protocolo](research/reports/README.md) y la [guía de desarrollo](docs/development.md).

## Contribuciones y licencia

Las contribuciones y observaciones son bienvenidas. Consulte las [contribuciones](CONTRIBUTING.md), el [changelog](CHANGELOG.md) y el [índice documental](docs/README.md).

Trabajo original: MIT, Copyright (c) 2026 Guillaume Duveau. El material derivado de trabajos Apache-2.0 conserva su licencia y atribuciones: [LICENSE](LICENSE), [NOTICE](NOTICE), [créditos y referencias](research/sources.md).

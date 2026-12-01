# ESPHome Aldes USB gateway

[English](README.md) · [Français](README.fr.md) · [Español](README.es.md) · [Português](README.pt.md) · [Italiano](README.it.md)

<sub>Este proyecto no está afiliado, respaldado ni patrocinado por Aldes.</sub>

**Una pasarela USB independiente que conecta los equipos Aldes compatibles con Home Assistant en local, mediante un ESP32-S3 y ESPHome.** Consulte temperaturas y consumos y controle su instalación sin la nube de Aldes.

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

Véanse también el [registro de cambios](CHANGELOG.md), el [índice de documentación](docs/README.md) y los proyectos anteriores: [homeassistant-aldes](https://github.com/guix77/homeassistant-aldes) y [esphome-aldes-tone](https://github.com/guix77/esphome-aldes-tone).

## Agradecimientos

Este proyecto da continuidad a varios años de investigación y desarrollo de la comunidad en torno a los equipos Aldes.

Muchas gracias a:

- **[Alexandre (kikisarem)](https://github.com/kikisarem/aldes-pilot-community)**, cuyos trabajos sobre la pasarela USB T.One y el control local constituyen una base esencial de esta implementación ESPHome.
- **[tiagfernandes](https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974/505)**, por sus capturas USB de referencia y sus primeras identificaciones de los datos de los termostatos.
- **[djtef](https://github.com/djtef/toug)**, por sus trabajos de ingeniería inversa de los protocolos USB y Modbus de la T.One.
- **[RD13](https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974/619)**, por sus investigaciones sobre los informes de programación, las medidas técnicas y los consumos energéticos.
- **[Yann Doublet](https://github.com/YannDoublet/Open-connect-box)**, por sus trabajos pioneros sobre la comunicación USB y la decodificación del T.Flow.
- **[Neuvidor](https://github.com/Neuvidor/Open-connect-box)**, impulsor de las investigaciones comunitarias sobre el T.Flow, por sus numerosos descubrimientos adicionales sobre su protocolo.
- **[saniho](https://github.com/saniho/aldes-bridge)**, por sus trabajos sobre los intercambios con la infraestructura Aldes y las correspondencias entre modos de funcionamiento.
- **[Yanis (arreus)](https://github.com/kikisarem/aldes-pilot-community/pull/2)**, por ampliar el soporte a las zonas K5 y K6.

Gracias también a todos los participantes del [foro HACF](https://forum.hacf.fr/) que han compartido observaciones, experimentos y conocimientos a lo largo de los años.

Las contribuciones y sus fuentes se detallan en la [documentación de investigación](research/sources.md).

Trabajo original: MIT, Copyright (c) 2026 Guillaume Duveau. Las adaptaciones de Aldes Pilot Community conservan Apache-2.0 y las de Open-connect-box, MIT; el firmware compilado incluye el runtime ESPHome bajo GPLv3 y las licencias de sus dependencias. Véanse [LICENSE](LICENSE), [NOTICE](NOTICE) y las [licencias de terceros](licenses/).

## Contribuir al proyecto

### Pruebe su equipo

¿Tiene un equipo Aldes? Ayude a validar las funciones existentes y a ampliar la compatibilidad a nuevos modelos.

[Ver qué necesita validación](research/validation/community-validation.md)

### Participe en las investigaciones

Quedan varios retos técnicos abiertos: conectividad USB, adquisición de informes, decodificación de protocolos y exploración de nuevos equipos.

[Descubrir las investigaciones en curso](TODO.md#open-protocol-research)

### ¿Tiene una pregunta, una observación o un resultado que compartir?

Únase a la comunidad en GitHub para hablar de sus instalaciones, compartir experiencias y hacer avanzar las investigaciones.

[Unirse a las discusiones](https://github.com/guix77/esphome-aldes-usb-gateway/discussions)

Las formas de participar, incluidas las contribuciones al código, se describen en la [guía de contribución](CONTRIBUTING.md).

### Apoyar mi trabajo

Dedico mucho tiempo al desarrollo, las pruebas de hardware y el mantenimiento de esta pasarela. Si desea apoyar mi trabajo y contribuir a futuros desarrollos, puede invitarme a un café.

<div align="center">

[![Buy Me a Coffee](https://img.shields.io/badge/Buy_Me_a_Coffee-FFDD00?logo=buymeacoffee&logoColor=000000)](https://buymeacoffee.com/guix77)

</div>

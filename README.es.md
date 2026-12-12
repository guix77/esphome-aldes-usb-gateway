# ESPHome Aldes USB gateway

[English](README.md) · [Français](README.fr.md) · [Español](README.es.md) · [Português](README.pt.md) · [Italiano](README.it.md)

<sub>Este proyecto no está afiliado, respaldado ni patrocinado por Aldes.</sub>

**Una pasarela USB independiente que conecta los equipos Aldes compatibles con Home Assistant en local, mediante un ESP32-S3 y ESPHome.** Consulte temperaturas y consumos y controle su instalación sin la nube de Aldes.

## Hardware y compatibilidad

Necesita una **[ESP32-S3 DevKitC-1 con módulo WROOM-1 N16R8](https://www.amazon.fr/dp/B0DMN5T1GQ?tag=guix77-21)** (enlace de afiliado), con 16 MB de flash y 8 MB de PSRAM, y un cable USB de datos.

- **T.One AIR:** validado en instalaciones con tres y seis termostatos, hasta K6. Consulte el [registro de validación física](research/validation/validation.md#first-community-hardware-validation-hugz-six-zone-reading--4-december-2026).
- **T.One AquaAIR:** compatibilidad estándar; validación física parcial y contribuciones en instalaciones de [cinco zonas](research/validation/validation.md#aquaair-field-feedback--6-december-2026) y [seis zonas](research/validation/validation.md#aquaair-ecs-and-navigation-handoff-10-december-2026), con límites propios de cada función.
- **T.Flow Hygro+ con VMC integrada:** Benjamin informa de USB estable, modos Auto/Boost/Comfort/Vacation y cambios de consigna entre 50 y 65 °C funcionales en un B200-FAN con v0.5.0. Instalación Web, adopción y OTA disponibles. Nano y Hygro+ sin VMC siguen siendo experimentales, solo mediante paquetes. Consulte la [guía de T.Flow](docs/tflow.md).
- **InspirAIR Top:** perfil experimental de solo lectura; rol y compatibilidad USB sin verificar. Solo paquete ESPHome local; consulte la [guía InspirAIR](docs/inspirair.md).
- **Otros equipos Aldes:** Discovery permite una exploración pasiva genérica, pero no establece la compatibilidad de ningún modelo.

Discovery ha recibido tramas y mostrado diagnósticos en la instalación AIR de referencia; los demás modelos siguen pendientes de exploración.

Consulte el [registro de validación física](research/validation/validation.md).

## Instalación

### Instalación Web (recomendada)

Instale la pasarela directamente desde su navegador, sin ESPHome Device Builder ni línea de comandos.

**[Acceder al instalador Web](https://guix77.github.io/esphome-aldes-usb-gateway/)**

### Instalación y personalización con ESPHome

- [Adoptar una pasarela instalada desde la Web](docs/installation.md#adoption-into-esphome)
- [Instalar directamente con paquetes ESPHome](docs/installation.md#esphome-packages-installation)

## Uso y actualizaciones

Para T.One, el firmware Web ofrece controles de usuario, temperaturas de zona, modo Air, información y cancelación de vacaciones, y lecturas de energía y costes de la bomba. Las lecturas energéticas se solicitan cada hora. Los costes son estimaciones de la bomba, no facturas históricas.

AquaAIR también ofrece el modo y el nivel de agua caliente sanitaria. Ambos modelos están disponibles en el instalador Web.

T.Flow Hygro+ con VMC integrada ofrece datos de agua caliente, Auto/Boost/Comfort/Vacation y una consigna de 50–65 °C. Las demás variantes T.Flow e InspirAIR quedan fuera de la distribución Web.

Los controles están habilitados con las protecciones del controlador. El firmware Web no incluye herramientas de desarrollo, adquisiciones técnicas avanzadas ni cambios temporales automáticos de K1.

Las actualizaciones del firmware se ofrecen en Home Assistant.

Consulte la [guía de uso](docs/usage.md) para los controles y datos cotidianos.

## Uso avanzado y desarrollo

Personalice el dispositivo y explore funciones adicionales, incluidas las experimentales, con las [opciones de configuración](docs/configuration.md) y el [catálogo de entidades](docs/entities.md).

**[Discovery](docs/discovery.md)** permite observar datos USB de otros equipos Aldes sin transmisión de aplicación. Para contribuir al conocimiento del protocolo o al código, consulte el [análisis del protocolo](research/reports/README.md) y la [guía de desarrollo](docs/development.md).

Véanse también el [registro de cambios](CHANGELOG.md), el [índice de documentación](docs/README.md) y los proyectos anteriores: [homeassistant-aldes](https://github.com/guix77/homeassistant-aldes) y [esphome-aldes-tone](https://github.com/guix77/esphome-aldes-tone).

## Agradecimientos

Esta integración se apoya en las investigaciones históricas de la comunidad y en proyectos anteriores sobre equipos Aldes.

Estas contribuciones anteriores ayudaron a hacer posible esta implementación ESPHome:

- **[Alexandre (kikisarem)](https://github.com/kikisarem/aldes-pilot-community)**, cuyos trabajos sobre la pasarela USB T.One y el control local constituyen una base esencial de esta implementación ESPHome.
- **[tiagfernandes](https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974/505)**, por sus capturas USB de referencia y sus primeras identificaciones de los datos de los termostatos.
- **[djtef](https://github.com/djtef/toug)**, por sus trabajos de análisis de los protocolos USB y Modbus de la T.One.
- **[RD13](https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974/619)**, por sus investigaciones sobre los informes de programación, las medidas técnicas y los consumos energéticos.
- **[Yann Doublet](https://github.com/YannDoublet/Open-connect-box)**, por sus trabajos pioneros sobre la comunicación USB y la decodificación del T.Flow.
- **[Neuvidor](https://github.com/Neuvidor/Open-connect-box)**, impulsor de las investigaciones comunitarias sobre el T.Flow, por sus numerosos descubrimientos adicionales sobre su protocolo.
- **[benjaminsavoie33](https://github.com/guix77/esphome-aldes-usb-gateway/discussions/2#discussioncomment-20299712)**, por el primer resultado positivo de hardware T.Flow de la comunidad.
- **[saniho](https://github.com/saniho/aldes-bridge)**, por sus trabajos sobre los intercambios con la infraestructura Aldes y las correspondencias entre modos de funcionamiento.
- **[Yanis (arreus)](https://github.com/kikisarem/aldes-pilot-community/pull/2)**, por ampliar el soporte a las zonas K5 y K6.

Gracias a todos los colaboradores pasados y actuales, en el [foro HACF](https://forum.hacf.fr/) y en este proyecto, por sus investigaciones, desarrollos, pruebas de hardware, capturas, comentarios y contribuciones al mantenimiento.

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

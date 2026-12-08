# ⚡ Analizador de Redes Eléctricas IoT & SCADA (ESP32 + MQTT + Node-RED)

![PlatformIO](https://img.shields.io/badge/PlatformIO-ESP32-orange?logo=platformio&logoColor=white)
![Framework](https://img.shields.io/badge/Framework-Arduino-00979D?logo=arduino&logoColor=white)
![MQTT](https://img.shields.io/badge/Protocol-MQTT-660066)
![Node-RED](https://img.shields.io/badge/SCADA-Node--RED-8F0000)
![License](https://img.shields.io/badge/License-MIT-blue)

Sistema embebido de monitoreo y análisis de parámetros eléctricos en tiempo real basado en **ESP32**. El equipo realiza la adquisición local de tensión y corriente, procesa variables eléctricas, las visualiza en una interfaz táctil **TFT ILI9341** y transmite la telemetría vía **MQTT** hacia un sistema **SCADA en Node-RED** y un dashboard web personalizado.

---

## 📋 Tabla de Contenidos
- [Características Principales](#-características-principales)
- [Arquitectura del Sistema](#-arquitectura-del-sistema)
- [Hardware y Componentes (BOM)](#-hardware-y-componentes-bom)
- [Pinout y Conexiones](#-pinout-y-conexiones)
- [Estructura del Proyecto](#-estructura-del-proyecto)
- [Instalación y Configuración](#-instalación-y-configuración)
- [Telemetría MQTT](#-telemetría-mqtt)
- [Interfaz SCADA (Node-RED)](#-interfaz-scada-node-red)
- [Autor](#-autor)

---

## 🚀 Características Principales
* **Medición en Tiempo Real:** Adquisición de tensión AC (`V_RMS`), corriente AC (`I_RMS`), potencia activa (`P`), potencia aparente (`S`) y factor de potencia (`cos φ`).
* **Interfaz Hombre-Máquina (HMI) Local:** Visualización gráfica de parámetros en pantalla TFT SPI de 2.4" (240x320 px) con soporte táctil resistivo (`XPT2046`).
* **Conectividad IoT:** Publicación periódica de métricas en formato JSON mediante protocolo **MQTT**.
* **Supervisión SCADA:** Panel de control remoto desarrollado en **Node-RED** con medidores analógicos (*gauges*), gráficos históricos y alertas de umbral.

---

## 🏗️ Arquitectura del Sistema

* **Red Eléctrica**
  * `──►` **Sensor de Tensión (ZMPT101B)** `──►` **ESP32 (ADC + DSP)**
  * `──►` **Sensor de Corriente (ACS712 / SCT-013)** `──►` **ESP32 (ADC + DSP)**
* **ESP32 (ADC + DSP)**
  * `──►` **Display TFT ILI9341** *(Visualización HMI local)*
  * `──►` **Broker MQTT** `──►` **SCADA Node-RED / HTML** *(Monitoreo y registro)*

---

## 🛠️ Hardware y Componentes (BOM)

| Componente | Modelo / Especificación | Función |
| :--- | :--- | :--- |
| **Microcontrolador** | ESP32 DevKit V1 (`esp32dev`) | Procesamiento DSP, control TFT y Wi-Fi/MQTT |
| **Sensor de Tensión** | Módulo ZMPT101B | Aislamiento galvánico y acondicionamiento de señal AC |
| **Sensor de Corriente** | Módulo ACS712 (Efecto Hall) / SCT-013 | Medición de corriente de carga |
| **Display Táctil** | TFT SPI 240x320 (`ILI9341` + `XPT2046`) | Visualización local de parámetros eléctricos |
| **Acondicionamiento** | Divisor resistivo / Filtros RC | Adaptación de niveles de tensión al ADC del ESP32 (0 - 3.3V) |

---

## 🔌 Pinout y Conexiones

> **Nota:** Ajustar los pines según la configuración definida en `include/User_Setup.h` o `src/main.cpp`.

| Periférico | Pin Módulo | Pin ESP32 | Protocolo / Tipo |
| :--- | :--- | :--- | :--- |
| **TFT Display** | `CS` / `DC` / `RST` | `GPIO 5` / `GPIO 2` / `GPIO 4` | SPI |
| **TFT SPI Bus** | `MOSI` / `MISO` / `SCK` | `GPIO 23` / `GPIO 19` / `GPIO 18` | SPI |
| **Touch Controller** | `T_CS` | `GPIO 15` | SPI |
| **Sensor Tensión** | `OUT` | `GPIO 34` | Entrada Analógica (ADC1) |
| **Sensor Corriente** | `OUT` | `GPIO 35` | Entrada Analógica (ADC1) |

---

## 📂 Estructura del Proyecto

```text
├── include/               # Archivos de cabecera (.h) y configuraciones
├── lib/                   # Librerías locales personalizadas
├── node-red/              # Flujos exportados de Node-RED (flows.json) y vistas HTML
├── src/
│   └── main.cpp           # Código fuente principal (adquisición, HMI y MQTT)
├── platformio.ini         # Configuración del entorno PlatformIO y dependencias
└── README.md              # Documentación del proyecto                                                 

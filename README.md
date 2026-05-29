# STM32F4 Bare-Metal RTOS Sensor Hub

A robust, multi-tasking Sensor Hub application built from scratch for the **STM32F407** microcontroller. 

This project completely bypasses the ST HAL (Hardware Abstraction Layer) library. Instead, it utilizes **direct hardware register manipulation** to achieve maximum performance and memory efficiency, perfectly integrated with **FreeRTOS** and **SEGGER SystemView** for real-time profiling.

---

## 🚀 Key Features

* **Zero-HAL Bare-Metal Architecture**: Direct memory-mapped register access for RCC, GPIO, NVIC, USART, I2C, and SPI.
* **Anti-Lockup I2C Sequence**: Implements a highly reliable hardware initialization sequence (GPIO first, APB later + Software Reset) to completely eliminate the infamous I2C Busy-Flag lockup issue.
* **Precise Byte-Accessible NVIC Routing**: Utilizes Cortex-M4's Little-Endian byte-addressable characteristics (`uint8_t*`) for precise Interrupt Priority Register (IPR) configuration without Read-Modify-Write overhead.
* **Thread-Safe DMA UART CLI**: Features a non-blocking Command Line Interface. Incoming characters are queued via ISR, and outgoing strings are handled by a dedicated Print Daemon task using **DMA1 Stream 6**, ensuring the FreeRTOS scheduler is never blocked by slow serial transmissions.
* **Real-time Profiling**: Fully instrumented with **SEGGER SystemView** using `SysDesc` callbacks for accurate cycle-level tracing of Custom ISRs (`ISR_DMA1_S6`, `ISR_USART2`) and FreeRTOS tasks.

---

## ⚙️ Software Architecture

The system is strictly designed under Cortex-M NVIC priority boundary rules (`configMAX_SYSCALL_INTERRUPT_PRIORITY = 5`) and operates using three main FreeRTOS tasks:

1. **`CLI_Core_Task`** (Priority: 2)
   - Blocks on `uart_rx_queue` waiting for user input from the USART2 ISR.
   - Parses tokens and executes system commands.
2. **`Sensor_Task`** (Priority: 1)
   - Periodically triggers SPI1 transfers to fetch environmental data.
   - Updates the global payload protected by `sensor_mutex`.
3. **`Print_Task`** (Priority: 0)
   - Acts as a Print Daemon. Blocks on `print_queue`.
   - Directly configures DMA registers to transmit strings over USART2 and sleeps via `dma_sem` until the transfer-complete ISR wakes it up.

---

## 🔌 Hardware Pinout & Peripherals

| Peripheral | Pins / Function | Description |
| :--- | :--- | :--- |
| **USART2** | `PA2` (TX), `PA3` (RX) | Command Line Interface (115200 8N1). AF7. |
| **I2C1** | `PB6` (SCL), `PB7` (SDA) | Communication with DS1307 RTC. Open-Drain, Pull-up, AF4. |
| **SPI1** | `PA5` (SCK), `PA6` (MISO), `PA7` (MOSI) | Sensor payload acquisition. Master mode, AF5. |
| **GPIO** | `PA4` (CS) | Software-controlled Chip Select for SPI. |
| **DMA1** | `Stream 6, Channel 4` | Memory-to-Peripheral transfers for USART2 TX. |

---

## 💻 CLI Commands

Connect to the board via a Serial Terminal (e.g., Tera Term, PuTTY) at `115200` baud rate to interact with the system:

* `help` - Shows the list of all available commands.
* `get_time` - Reads the current real-time clock data (HH:MM:SS) from the I2C DS1307 module.
* `set_time <hh> <mm> <ss>` - Updates the RTC time (e.g., `set_time 14 30 00`).
* `get_sensor` - Safely acquires the latest Temperature, Humidity, and Status code from the shared SPI payload.

---

## 📊 System Tracing (SEGGER SystemView)

This project is fully compatible with SEGGER SystemView. 
<img width="2557" height="1381" alt="螢幕擷取畫面 2026-05-29 175802" src="https://github.com/user-attachments/assets/ee9a1a11-b1e2-4939-afed-8742ea33a571" />


## 🛠️ Build & Flash

1. Clone this repository:
   ```bash
   git clone [https://github.com/your-username/STM32F4-SensorHub-FreeRTOS.git](https://github.com/your-username/STM32F4-SensorHub-FreeRTOS.git)

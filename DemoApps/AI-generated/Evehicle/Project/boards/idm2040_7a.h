#ifndef BOARDS_IDM2040_7A_H
#define BOARDS_IDM2040_7A_H
/* Application board profile: RP2040 + 8 MiB W25Q64JV on IDM2040-7A.
   Reuse SDK RP2040 boot/UART defaults and the existing EveApps SPI HAL. */
// pico_cmake_set_default PICO_PLATFORM = rp2040
// pico_cmake_set_default PICO_FLASH_SIZE_BYTES = (8 * 1024 * 1024)
#define PICO_FLASH_SIZE_BYTES (8 * 1024 * 1024)
#define PICO_DEFAULT_SPI 0
#define PICO_DEFAULT_SPI_RX_PIN 4
#define PICO_DEFAULT_SPI_CSN_PIN 5
#define PICO_DEFAULT_SPI_SCK_PIN 2
#define PICO_DEFAULT_SPI_TX_PIN 3
#include "boards/pico.h"
#endif

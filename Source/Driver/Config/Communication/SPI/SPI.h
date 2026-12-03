#ifndef _SPI_H_
#define _SPI_H_

#include "SPI_header.h"
#include "DMA.h"
#include "queue.h"
#include "init_static.h"
#include "Interrupt.h"

typedef enum
{
    SPI1,
    SPI2,
    SPI3
} SPIx_t;

typedef enum
{
    master,
    slave
} SPI_mode_t;

typedef enum
{
    mode1,
    mode2,
    mode3,
    mode4
} SPI_sampling_mode_t;

typedef enum
{
    APBx_freq_div_2,
    APBx_freq_div_4,
    APBx_freq_div_8,
    APBx_freq_div_16,
    APBx_freq_div_32,
    APBx_freq_div_64,
    APBx_freq_div_128,
    APBx_freq_div_256
} SPI_baudrate_t;

extern volatile bool SPI_init_state[3];
extern volatile SPI_mode_t SPI_mode_en[3];
extern volatile queue_t SPI_recv_queue_arr[3];

bool SPI_init(SPIx_t SPIx_en, SPI_mode_t mode_en, SPI_sampling_mode_t SPI_sampling_mode_en, SPI_baudrate_t baudrate_t);
bool SPI_send(SPIx_t SPIx_en, const uint8_t *str, uint32_t length_u32);
bool SPI_read(SPIx_t SPIx_en, uint8_t *buf, uint32_t length_u32);

#endif

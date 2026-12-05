#include "SPI.h"

typedef struct
{
    GPIO_ENABLE_t GPIOx_en;
    uint8_t pos_u8;
} GPIO_SPI_t;

SPI_t * const SPI[3] = 
{
    (SPI_t *)0x40013000,
    (SPI_t *)0x40003800,
    (SPI_t *)0x40003C00
};

volatile bool SPI_init_state[3] = 
{
    NOT_INITTED,
    NOT_INITTED,
    NOT_INITTED
};

static const stream_channel_t SPI_Stream_info_tx_st[3] =
{
	// SPI1
	{
		.DMAx = DMA2,
		.stream = Stream_3,
		.channel = 3
	},
	// SPI2
	{
		.DMAx = DMA1,
		.stream = Stream_4,
		.channel = 0
	},
	// SPI3
	{
		.DMAx = DMA1,
		.stream = Stream_7,
		.channel = 0
	}
};

static const stream_channel_t SPI_Stream_info_rx_st[3] =
{
	// SPI1
	{
		.DMAx = DMA2,
		.stream = Stream_0,
		.channel = 3
	},
	// SPI2
	{
		.DMAx = DMA1,
		.stream = Stream_3,
		.channel = 0
	},
	// SPI3
	{
		.DMAx = DMA1,
		.stream = Stream_2,
		.channel = 0
	}
};

volatile SPI_mode_t SPI_mode_en[3];
volatile queue_t SPI_recv_queue_arr[3];
static buffer_t buffer_info_tx_st[3];
static buffer_t buffer_info_rx_st[3];

static RCC_APBxENR_enable_t RCC_APBxENR_SPI_arr[3] =
{
	{&RCC_reg->APB2ENR, 12U},
	{&RCC_reg->APB1ENR, 14U},
	{&RCC_reg->APB1ENR, 15U}
};

bool SPI_init(SPIx_t SPIx_en, SPI_mode_t mode_en, SPI_sampling_mode_t SPI_sampling_mode_en, SPI_baudrate_t baudrate_t)
{
    static bool is_Init_done_once[3] = {false, false, false};

	static const GPIO_SPI_t GPIO_SPI_MISO_st[3] =
	{
	    {GPIOAEN, 6U}, // {GPIOBEN, 4U}
	    {GPIOCEN, 2U}, // {GPIOBEN, 14U}
	    {GPIOCEN, 11U} // {GPIOBEN, 4U}
	};

	static const GPIO_SPI_t GPIO_SPI_MOSI_st[3] =
	{
	    {GPIOAEN, 7U}, // {GPIOBEN, 5U}
	    {GPIOCEN, 3U}, // {GPIOBEN, 15U}
	    {GPIOCEN, 12U} // {GPIOBEN, 5U}
	};

	static const GPIO_SPI_t GPIO_SPI_NSS_st[3] =
	{
	    {GPIOAEN, 4U}, // {GPIOAEN, 15U}
	    {GPIOBEN, 12U}, // {GPIOBEN, 9U}
	    {GPIOAEN, 15U} // {GPIOAEN, 4U}
	};

	static const GPIO_SPI_t GPIO_SPI_SCK_st[3] =
	{
	    {GPIOAEN, 5U}, // {GPIOBEN, 3U}
	    {GPIOBEN, 10U}, // {GPIOBEN, 13U}
	    {GPIOCEN, 10U} // {GPIOBEN, 3U}
	};

	static const AFRx_t SPI_GPIO_AFx[3] =
	{
	    AF5,
	    AF5,
	    AF6
	};

	static const peripheral_Selection_t SPIx_Interrupt_line[3] =
	{
		SPI1_Interrupt,
		SPI2_Interrupt,
		SPI3_Interrupt
	};
	
	DMA_direct_param_t DMA_direct_param_tx_st = (DMA_direct_param_t)
	{
		{
			.DMAx = SPI_Stream_info_tx_st[SPIx_en].DMAx,
			.stream = SPI_Stream_info_tx_st[SPIx_en].stream,
			.channel = SPI_Stream_info_tx_st[SPIx_en].channel
		},
		{
			.double_buffer_en = disable,
			.circular_mode_en = disable,
			.peri_data_size = byte,
			.mem_data_size = byte,
			.peri_mode = fixed,
			.mem_mode = not_fixed
		},
		{
			.dir = mem_to_peri,
			.flow_controller = DMA
		},
		{
			.stream_priority = low,
			.interrupt_en_u8 = (TCIE | DMEIE)
		}
	};

    DMA_direct_param_t DMA_direct_param_rx_st = (DMA_direct_param_t)
	{
		{
			.DMAx = SPI_Stream_info_rx_st[SPIx_en].DMAx,
			.stream = SPI_Stream_info_rx_st[SPIx_en].stream,
			.channel = SPI_Stream_info_rx_st[SPIx_en].channel
		},
		{
			.double_buffer_en = disable,
			.circular_mode_en = enable,
			.peri_data_size = byte,
			.mem_data_size = byte,
			.peri_mode = fixed,
			.mem_mode = not_fixed
		},
		{
			.dir = peri_to_mem,
			.flow_controller = DMA
		},
		{
			.stream_priority = medium,
			.interrupt_en_u8 = (TCIE | DMEIE)
		}
	};
	
	// Reset Init flag
    SPI_init_state[SPIx_en] = NOT_INITTED;

	if (!is_Init_done_once[SPIx_en])
	{
    	// Enable clock
		SET_BIT(*RCC_APBxENR_SPI_arr[SPIx_en].reg_u32_ptr, RCC_APBxENR_SPI_arr[SPIx_en].pos);

		// Enable Interrupt line
    	NVIC_ISER_setVal(SPIx_Interrupt_line[SPIx_en]);
		// Enable interrupt
		// Enable Error interrupt
		SET_BIT(SPI[SPIx_en]->CR2, 5U); // ERRIE bit

		buffer_info_tx_st[SPIx_en].peri_addr = &SPI[SPIx_en]->DR;
		buffer_info_rx_st[SPIx_en].peri_addr = &SPI[SPIx_en]->DR;
		buffer_info_rx_st[SPIx_en].mem0_addr = (volatile uint32_t *)SPI_recv_queue_arr[SPIx_en].buf;
		buffer_info_rx_st[SPIx_en].data_length = sizeof(SPI_recv_queue_arr[SPIx_en].buf);

		is_Init_done_once[SPIx_en] = true;
	}
	
    // Check if BUSY
    if (
		(
			// Check Tx buffer empty
			READ_REG(SPI[SPIx_en]->SR, 1UL, 1U)
			// Check Rx buffer empty
			&& (!READ_REG(SPI[SPIx_en]->SR, 1UL, 0U))
		)
		// Check SPI (or I2S) not busy
		&& (!READ_REG(SPI[SPIx_en]->SR, 1UL, 7U))
	)
    {
        // Disable SPI
        CLEAR_BIT(SPI[SPIx_en]->CR1, 6U); // SPE bit
		SPI_recv_queue_arr[SPIx_en].front = 0;
		SPI_recv_queue_arr[SPIx_en].rear = 0;
		SPI_recv_queue_arr[SPIx_en].overrun = 0;
        //Setup GPIO
        GPIO_setup(GPIO_SPI_MISO_st[SPIx_en].GPIOx_en, GPIO_SPI_MISO_st[SPIx_en].pos_u8, AF, SPI_GPIO_AFx[SPIx_en], PP, NoP);
        GPIO_setup(GPIO_SPI_MOSI_st[SPIx_en].GPIOx_en, GPIO_SPI_MOSI_st[SPIx_en].pos_u8, AF, SPI_GPIO_AFx[SPIx_en], PP, NoP);
        GPIO_setup(GPIO_SPI_NSS_st[SPIx_en].GPIOx_en, GPIO_SPI_NSS_st[SPIx_en].pos_u8, AF, SPI_GPIO_AFx[SPIx_en], PP, PU);
        GPIO_setup(GPIO_SPI_SCK_st[SPIx_en].GPIOx_en, GPIO_SPI_SCK_st[SPIx_en].pos_u8, AF, SPI_GPIO_AFx[SPIx_en], PP, NoP);
        // Disable DMA
		CLEAR_BIT(SPI[SPIx_en]->CR2, 0U); // RXDMAEN bit
		CLEAR_BIT(SPI[SPIx_en]->CR2, 1U); // TXDMAEN bit
        // Set sampling mode
        WRITE_REG(SPI[SPIx_en]->CR1, 3UL, 0U, SPI_sampling_mode_en); // Write CPOL and CPHA
        // Setup Data frame format
        CLEAR_BIT(SPI[SPIx_en]->CR1, 11U); // 8-bit length - DFF register
        // Setup Frame format
        CLEAR_BIT(SPI[SPIx_en]->CR1, 7U); // MSB transmitted first - LSBFIRST register
        // Disable Software NSS pin management
        CLEAR_BIT(SPI[SPIx_en]->CR1, 9U); // SSM bit
        // Setup Frame format
        CLEAR_BIT(SPI[SPIx_en]->CR2, 4U); // FRF bit

        if (master == mode_en)
        {
            // Set Baudrate
            WRITE_REG(SPI[SPIx_en]->CR1, 7UL, 3U, baudrate_t); // Write BR
            // Set SS output enable
            SET_BIT(SPI[SPIx_en]->CR2, 2U); // SSOE bit - SS output is enabled in master mode
            // Master selection
            SET_BIT(SPI[SPIx_en]->CR1, 2U); // MSTR bit - Master configuration
			DMA_direct_param_tx_st.data_info_st.circular_mode_en = disable;
        }
        else
        {
            // Clear SS output enable
            CLEAR_BIT(SPI[SPIx_en]->CR2, 2U); // SSOE bit - SS output is disabled in slave mode
            // Slave selection
            CLEAR_BIT(SPI[SPIx_en]->CR1, 2U); // MSTR bit - Master configuration
			DMA_direct_param_tx_st.data_info_st.circular_mode_en = enable;
        }

		// Setting for DMA
		if ((NOT_OK == DMA_direct_init(DMA_direct_param_tx_st)) || (NOT_OK == DMA_direct_init(DMA_direct_param_rx_st)))
		{
			return NOT_OK;
		}

		// Clear Rx buffer BEFORE starting DMA to avoid race conditions
		for (unsigned int i = 0; i < sizeof(SPI_recv_queue_arr[SPIx_en].buf); i++)
    	{
    	    SPI_recv_queue_arr[SPIx_en].buf[i] = 0;
    	}

		// Enable DMA
		SET_BIT(SPI[SPIx_en]->CR2, 0U); // RXDMAEN bit
		SET_BIT(SPI[SPIx_en]->CR2, 1U); // TXDMAEN bit
		// Setup DMA Rx
		DMA_transfer(SPI_Stream_info_rx_st[SPIx_en], buffer_info_rx_st[SPIx_en]);

		if (slave == mode_en)
        {
			// Set EXTI to catch when Communication finish
			Ex_Interrupt(GPIO_SPI_NSS_st[SPIx_en].GPIOx_en, GPIO_SPI_NSS_st[SPIx_en].pos_u8, Rising_Edge);

			// Enable SPI
        	SET_BIT(SPI[SPIx_en]->CR1, 6U); // SPE bit
        }
		else
		{
			//Disable EXTI
			CLEAR_BIT(EXTI_reg->RTSR, GPIO_SPI_NSS_st[SPIx_en].pos_u8);
            CLEAR_BIT(EXTI_reg->FTSR, GPIO_SPI_NSS_st[SPIx_en].pos_u8);
        	CLEAR_BIT(EXTI_reg->IMR, GPIO_SPI_NSS_st[SPIx_en].pos_u8);
		}

		SPI_mode_en[SPIx_en] = mode_en;
        // Set Init flag
        SPI_init_state[SPIx_en] = INITTED;
    }
    else
    {
        return NOT_OK;
    }

    return OK;
}

bool SPI_send(SPIx_t SPIx_en, const uint8_t *str, uint32_t length_u32)
{
	// Check if BUSY
	if (
		(
			(
				(
					(slave == SPI_mode_en[SPIx_en])
					   // Check Tx buffer empty
					|| READ_REG(SPI[SPIx_en]->SR, 1UL, 1U)
				)
				// Check Rx buffer empty
				&& (!READ_REG(SPI[SPIx_en]->SR, 1UL, 0U))
			)
			// Check SPI (or I2S) not busy
			&& (!READ_REG(SPI[SPIx_en]->SR, 1UL, 7U))
			&& (INITTED == SPI_init_state[SPIx_en])
		)
		&& (NULL != str)
		&& (0 != length_u32)
		&& ((SPI1 <= SPIx_en) && (SPI3 >= SPIx_en))
	)
	{
        buffer_info_tx_st[SPIx_en].data_length = length_u32;
		buffer_info_tx_st[SPIx_en].mem0_addr = (volatile uint32_t *)str;

		// Setup DMA tx
		DMA_transfer(SPI_Stream_info_tx_st[SPIx_en], buffer_info_tx_st[SPIx_en]);

		if (master == SPI_mode_en[SPIx_en])
		{
			// Enable SPI
        	SET_BIT(SPI[SPIx_en]->CR1, 6U); // SPE bit
		}
	}
	else
	{
		return NOT_OK;
	}

	return OK;
}

bool SPI_read(SPIx_t SPIx_en, uint8_t *buf, uint32_t length_u32)
{
	// Check if BUSY
	if (
		(
			(
				(
					(slave == SPI_mode_en[SPIx_en])
					   // Check Tx buffer empty
					|| READ_REG(SPI[SPIx_en]->SR, 1UL, 1U)
				)
				// Check Rx buffer empty
				&& (!READ_REG(SPI[SPIx_en]->SR, 1UL, 0U))
			)
			// Check SPI (or I2S) not busy
			&& (!READ_REG(SPI[SPIx_en]->SR, 1UL, 7U))
			&& (INITTED == SPI_init_state[SPIx_en])
		)
		&& (NULL != buf)
		&& (0 != length_u32)
		&& ((SPI1 <= SPIx_en) && (SPI3 >= SPIx_en))
	)
	{
		uint32_t temp_length_u32 = 0;
		uint32_t ndtr_u32 = DMA_reg[SPI_Stream_info_rx_st[SPIx_en].DMAx]->S[SPI_Stream_info_rx_st[SPIx_en].stream].NDTR;

		if (sizeof(SPI_recv_queue_arr[SPIx_en].buf) == ndtr_u32)
		{
			// No new data
			if (0 == SPI_recv_queue_arr[SPIx_en].overrun)
			{
				return NOT_OK;
			}
			else
			{
				SPI_recv_queue_arr[SPIx_en].rear = sizeof(SPI_recv_queue_arr[SPIx_en].buf) - 1;
			}
		}
		else
		{
			SPI_recv_queue_arr[SPIx_en].rear = sizeof(SPI_recv_queue_arr[SPIx_en].buf) - ndtr_u32 - 1;
		}
		
		if (
			(SPI_recv_queue_arr[SPIx_en].front == ((SPI_recv_queue_arr[SPIx_en].rear + 1) % sizeof(SPI_recv_queue_arr[SPIx_en].buf)))
			&& (0 == SPI_recv_queue_arr[SPIx_en].overrun)
		)
		{
			return NOT_OK;
		}

		if (SPI_recv_queue_arr[SPIx_en].front <= SPI_recv_queue_arr[SPIx_en].rear)
		{
			if (0 == SPI_recv_queue_arr[SPIx_en].overrun)
			{
				temp_length_u32 = SPI_recv_queue_arr[SPIx_en].rear - SPI_recv_queue_arr[SPIx_en].front + 1;
			}
			else
			{
				temp_length_u32 = sizeof(SPI_recv_queue_arr[SPIx_en].buf);
			}
		}
		else
		{
			if (0 == SPI_recv_queue_arr[SPIx_en].overrun)
			{
				return NOT_OK;
			}
			else
			{
				temp_length_u32 = sizeof(SPI_recv_queue_arr[SPIx_en].buf) - SPI_recv_queue_arr[SPIx_en].front + SPI_recv_queue_arr[SPIx_en].rear + 1;
			}
		}

		if (temp_length_u32 > length_u32)
		{
			temp_length_u32 = length_u32;
		}
		else
		{
			// do nothing
		}

		for (uint32_t i = 0; i < temp_length_u32; i ++)
		{
			buf[temp_length_u32 - 1 - i] = SPI_recv_queue_arr[SPIx_en].buf[(sizeof(SPI_recv_queue_arr[SPIx_en].buf) + SPI_recv_queue_arr[SPIx_en].rear - i) % sizeof(SPI_recv_queue_arr[SPIx_en].buf)];
		}

		SPI_recv_queue_arr[SPIx_en].front = (SPI_recv_queue_arr[SPIx_en].rear + 1) % sizeof(SPI_recv_queue_arr[SPIx_en].buf);
		SPI_recv_queue_arr[SPIx_en].overrun = 0;
	}
	else
	{
		return NOT_OK;
	}

	return OK;
}

#include "GPIO.h"
#include "SPI.h"

int main(void)
{
    const uint8_t buf[5] = {48, 49, 50, 51, 52};

    GPIO_setup(GPIOEEN, 3, IN, AF0, PP, PU);
    SPI_init(SPI1, master, mode1, APBx_freq_div_16);

    while (1)
    {
        if (0 == GPIO_IN_getVal(GPIOEEN, 3))
        {
            SPI_master_send_recv(SPI1, buf, 5UL);
        }
        else
        {
            // do nothing
        }
    }
    
    return 0;
}

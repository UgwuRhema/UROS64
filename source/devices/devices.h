#ifndef DEVICES_H
#define DEVICES_H

enum uart_parity_t
{
	UART_PARITY_NONE,
	UART_PARITY_ODD,
	UART_PARITY_EVEN
};

/*for the universal asynchronous 
 * reciever and transmitter*/
struct uart_config_t
{
	uint16_t base_port; /*0x3f8*/
	uint32_t input_clock_hz;
	uint32_t baud_rate;
	uint16_t divisor;
	uint8_t data_bits; /*8*/
	uint8_t stop_bits;
	enum uart_parity_t parity;
	int fifo_enabled;
	uint8_t fifo_trigger_level;
	int irq_enabled;
	int rx_irq_enabled;
	int mcr_out2_rts_dtr;
	uint8_t reg_ier;
	uint8_t reg_icr;
	uint8_t reg_fcr;
	uint8_t reg_mcr;
};

/*for the programmable interval timer*/
struct pit_config_t
{
	uint32_t oscillator_hz;
	uint32_t frequency_hz;
	uint32_t divisor;
	uint8_t command;
};

#endif

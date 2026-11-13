#include "./blue.h"
#include "driver/gpio.h"
#include "driver/uart.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "string.h"
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

typedef uint8_t u8;
typedef uint64_t u64;
typedef unsigned int uint;

#define _CONCAT(X, Y) X ## Y
#define CONCAT(X, Y) _CONCAT(X, Y)

#define _STRINGFY(X) # X
#define STRINGFY(X) _STRINGFY(X)

#define LENGTH(ARR) (sizeof(ARR)/sizeof((ARR)[0]))

#define LED_INTERNO GPIO_NUM_2

#define PISCA_GPIO LED_INTERNO

#define PERNA_1 4
#define PERNA_2 16
#define PERNA_3 12
#define PERNA_4 13

#define OLHOS \
	X(A, 33) \
	X(B, 34) \
	X(C, 32) \
	X(D, 35)

enum Olho : u8 {
#define X(T, N) CONCAT(OLHO_, T) = N,
OLHOS
#undef X
};

enum Olho olhos_gpio[] = {
#define X(T, ...) CONCAT(OLHO_, T),
	OLHOS
#undef X
};

const char *olhos_nome[] = {
#define X(T, ...) STRINGFY(T),
	OLHOS
#undef X
};

bool olhos[LENGTH(olhos_nome)] = {false};

// Define o número da porta UART a ser usada (UART1)
#define UART_PORT_NUM UART_NUM_1
// Define a taxa de transmissão (baud rate) para a comunicação UART
#define UART_BAUD_RATE 115200
// Define o pino para transmissão de dados (TX)
#define UART_TX_PIN GPIO_NUM_1
// Define o pino para recepção de dados (RX)
#define UART_RX_PIN GPIO_NUM_3
// Define o tamanho do buffer de recepção de dados
#define BUF_SIZE 1024

void setup_uart_1() {
	// Estrutura de configuração da UART
	uart_config_t uart_config = {
		.baud_rate = UART_BAUD_RATE,           // Define a taxa de transmissão (baud rate)
		.data_bits = UART_DATA_8_BITS,         // Define o número de bits de dados (8 bits)
		.parity = UART_PARITY_ODD,         // Define a paridade (sem paridade)
		.stop_bits = UART_STOP_BITS_1,         // Define o número de bits de parada (1 bit)
		.flow_ctrl = UART_HW_FLOWCTRL_DISABLE, // Desabilita o controle de fluxo por hardware
	};

	// Configura a UART com os parâmetros definidos na estrutura uart_config
	uart_param_config(UART_PORT_NUM, &uart_config);

	// Define os pinos para TX e RX, e define que os outros pinos (RTS e CTS) não serão usados
	uart_set_pin(UART_PORT_NUM, UART_TX_PIN, UART_RX_PIN, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);

	// Instala o driver da UART, definindo o tamanho do buffer de recepção e transmissão
	uart_driver_install(UART_PORT_NUM, BUF_SIZE * 2, 0, 0, NULL, 0);
}

void app_main(void) {
	// setup_uart_1();

	b_start();

	gpio_config(&(gpio_config_t){
			.pin_bit_mask = (1ULL << PISCA_GPIO),
			.mode = GPIO_MODE_OUTPUT,
			.pull_up_en = GPIO_PULLUP_DISABLE,
			.pull_down_en = GPIO_PULLDOWN_DISABLE,
			.intr_type = GPIO_INTR_DISABLE});

	gpio_config(&(gpio_config_t){
			.pin_bit_mask = (1ULL << PERNA_1) | (1ULL << PERNA_2) | (1ULL << PERNA_3) | (1ULL << PERNA_4),
			.mode = GPIO_MODE_OUTPUT,
			.pull_up_en = GPIO_PULLUP_DISABLE,
			.pull_down_en = GPIO_PULLDOWN_DISABLE,
			.intr_type = GPIO_INTR_DISABLE});

	u64 olho_mask = 0;
	for (uint i = 0; i < LENGTH(olhos); i++) {
		olho_mask |= 1ULL << olhos_gpio[i];
	}
	gpio_config(&(gpio_config_t){
			.pin_bit_mask = olho_mask,
			.mode = GPIO_MODE_INPUT,
			.pull_up_en = GPIO_PULLUP_DISABLE,
			.pull_down_en = GPIO_PULLDOWN_DISABLE,
			.intr_type = GPIO_INTR_DISABLE});

	while (true) {
		gpio_set_level(PERNA_1, 0);
		gpio_set_level(PERNA_2, 0);
		gpio_set_level(PERNA_3, 0);
		gpio_set_level(PERNA_4, 0);

		if (false) {
			static u64 loop_count = 0;
			printf("\nLOOP: %lld\n", loop_count++);

			uint piscadas = 1;
			for (uint i = 0; i < LENGTH(olhos); i++) {
				piscadas += olhos[i];
				printf("%s: %s\n", olhos_nome[i], olhos[i] ? "<0>" : "---");
			}

			gpio_set_level(PISCA_GPIO, loop_count % piscadas == 0);
		}

		for (uint i = 0; i < LENGTH(olhos); i++) {
			olhos[i] = !gpio_get_level(olhos_gpio[i]);
		}

		char cmd;
		if (xQueueReceive(blue_msgs, &cmd, 10) == pdPASS) {
			int a = 0, b = 0, c = 0, d = 0;

			switch (cmd) {
			case 'S':
				a = 0;
				b = 0;
				c = 0;
				d = 0;
				break;

			case 'B':
				a = 1;
				b = 0;
				c = 1;
				d = 0;
				break;

			case 'F':
				a = 0;
				b = 1;
				c = 0;
				d = 1;
				break;

			case 'R':
				a = 1;
				b = 0;
				c = 0;
				d = 1;
				break;

			case 'L':
				a = 0;
				b = 1;
				c = 1;
				d = 0;
				break;
			}

			gpio_set_level(PERNA_1, a);
			gpio_set_level(PERNA_2, b);
			gpio_set_level(PERNA_3, c);
			gpio_set_level(PERNA_4, d);
		}

		vTaskDelay(pdMS_TO_TICKS(200));
	}
}

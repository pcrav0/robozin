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
#include <string.h>
#include <strings.h>
#include "driver/rtc_io.h"
#include <assert.h>
#include <time.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "esp_timer.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_rom_sys.h"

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

#define VIRAR_TEMPO 50

#define PERNA_1 4
#define PERNA_2 16
#define PERNA_3 12
#define PERNA_4 13

// nome, gpio, direcao
#define OLHOS \
	X(B, 34, TRAS) \
	X(D, 35, FRENTE)

//	X(A, 33, FRENTE)
//	X(C, 32, DIREITA)

#define ORELHA_FRENTE 0
#define ORELHA_TRAS 1

// nome, trig, echo, direcao
#define ORELHAS \
	X(A, 5, 18, FRENTE) \
	X(B, 19, 21, TRAS)

#define ORELHA_PERTO 300

#define VEL1_GPIO 25
#define VEL2_GPIO 26

#define HC_SR04_TIMEOUT_US 30000

#define SOUND_SPEED 0.034

enum Direcao : u8 {
	PARADO,
	FRENTE,
	TRAS,
	DIREITA,
	ESQUERDA,
};

enum Olho : u8 {
#define X(T, N, ...) CONCAT(OLHO_, T) = N,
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

enum Direcao olhos_direcao[] = {
#define X(T, G, D) D,
	OLHOS
#undef X
};

bool olhos[LENGTH(olhos_nome)] = {false};

static struct Orelha {
	char nome;
	u8 trig, echo;
	u8 perto;
	enum Direcao direcao;
} orelhas[] = {
#define X(N, T, E, D)	  \
	{.nome = STRINGFY(N)[0], .trig = T, .echo = E, .perto = false, .direcao = D},
ORELHAS
#undef X
};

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

void olho_thread(void *) {
  while (true) {
	  vTaskDelay(1);

    for (uint i = 0; i < LENGTH(olhos); i++) {
      olhos[i] = !gpio_get_level(olhos_gpio[i]);
    }
  }
}

void orelha_thread(void *) {
  while (true) {
    vTaskDelay(1);

    for (u64 i = 0; i < LENGTH(orelhas); i++) {
	    struct Orelha *it = &orelhas[i];

      gpio_set_level(it->trig, 0);
      esp_rom_delay_us(2);
      gpio_set_level(it->trig, 1);
      esp_rom_delay_us(10);
      gpio_set_level(it->trig, 0);

      u64 timeout = esp_timer_get_time();
      while (gpio_get_level(it->echo) == 0) {
        if ((esp_timer_get_time() - timeout) > HC_SR04_TIMEOUT_US) {
          it->perto = false;
          continue;
        }
      }

      u64 start = esp_timer_get_time();
      while (gpio_get_level(it->echo) == 1) {
        if ((esp_timer_get_time() - start) > HC_SR04_TIMEOUT_US) {
          it->perto = false;
          continue;
        }
      }

      u64 end = esp_timer_get_time();

      u64 distancia = (end - start) * 343 / 2000;
      it->perto = distancia <= ORELHA_PERTO;
    }
  }
}

enum Estado : u8 {
	NORMAL,
	PROCURAR,
	ATACAR,
	FUGIR,
};

const char *estado_nome(enum Estado estado) {
	switch (estado) {
	case NORMAL: return "NORMAL";
	case PROCURAR: return "PROCURAR";
	case ATACAR: return "ATACAR";
	case FUGIR: return "FUGIR";
	default:
		assert(false);
	}
}

struct {
	enum Estado tipo;
	u64 tempo;
	enum Direcao direcao_x;
	enum Direcao direcao_y;
} estado = {.tipo = NORMAL};

u8 movimento_mapa[][4] = {
	[PARADO]   = {0, 0, 0, 0},
	[FRENTE]   = {0, 1, 1, 0},
	[TRAS]     = {1, 0, 0, 1},
	[DIREITA]  = {0, 1, 0, 1},
	[ESQUERDA] = {1, 0, 1, 0},
};

const char *movimento_nome(enum Direcao dir) {
	switch (dir) {
	case PARADO: return "PARADO";
	case FRENTE: return "FRENTE";
	case TRAS: return "TRAS";
	case ESQUERDA: return "ESQUERDA";
	case DIREITA: return "DIREITA";
	default:
		assert(false);
	}
}

void mover(enum Direcao dir) {
	printf("direcao: %s\n", movimento_nome(dir));

	gpio_set_level(PERNA_1, movimento_mapa[dir][0]);
	gpio_set_level(PERNA_2, movimento_mapa[dir][1]);
	gpio_set_level(PERNA_3, movimento_mapa[dir][2]);
	gpio_set_level(PERNA_4, movimento_mapa[dir][3]);
}

void app_main(void) {
	srand(time(NULL));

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

	for (u64 i = 0; i < LENGTH(orelhas); i++) {
		struct Orelha it = orelhas[i];
		gpio_set_direction(it.echo, GPIO_MODE_INPUT);
		gpio_set_direction(it.trig, GPIO_MODE_OUTPUT);
		rtc_gpio_set_level(it.trig, 0);
	}

	gpio_set_level(PERNA_1, 0);
	gpio_set_level(PERNA_2, 0);
	gpio_set_level(PERNA_3, 0);
	gpio_set_level(PERNA_4, 0);

	xTaskCreatePinnedToCore(orelha_thread, "orelha", 4096, NULL, 1, NULL, 1);
	xTaskCreatePinnedToCore(olho_thread, "olho", 4096, NULL, 1, NULL, 1);

	// pausa de 5s do comeco
	if (true) vTaskDelay(pdMS_TO_TICKS(4800));

	while (true) {
		if (true) {
			static u64 loop_count = 0;
			static u8 b = false;
			if (loop_count++ % 4 == 0)
				gpio_set_level(PISCA_GPIO, (b = !b));
		}

		// olho
		if (false) {
			static u64 loop_count = 0;
			printf("\nLOOP: %lld\n", loop_count++);

			uint piscadas = 1;
			for (uint i = 0; i < LENGTH(olhos); i++) {
				piscadas += olhos[i];
				//printf("%s: %s\n", olhos_nome[i], olhos[i] ? "<0>" : "---");
			}

			gpio_set_level(PISCA_GPIO, loop_count % piscadas == 0);
		}

		// orelha
		if (true) {
			for (u64 i = 0; i < LENGTH(orelhas); i++) {
				struct Orelha it = orelhas[i];
				//printf("distancia: %c %s\n", it.nome, it.perto ? "perto" : "longe");
			}
		}

		// comando
		if (false) {
			char cmd;
			if (xQueueReceive(blue_msgs, &cmd, 10) == pdPASS) {
				const u8 acc = 10;
				static u8 vel = 0;

				enum Direcao dir = 0;

				switch (cmd) {
				case 'S':
					dir = PARADO;
					break;

				case 'F':
					dir = FRENTE;
					break;

				case 'B':
					dir = TRAS;
					break;

				case 'R':
					dir = DIREITA;
					break;

				case 'L':
					dir = ESQUERDA;
					break;

				case 'Y':
					if (vel < 0xff - acc - 1) vel += acc; // SADD
					break;

				case 'X':
				case 'x':
					if (vel > acc) vel -= acc; // SSUB
					break;

				default:
					printf("comando nao identificado: `%c`\n", cmd);
					break;
				}

				// printf("vel = %d\n", vel);

				gpio_set_level(VEL1_GPIO, vel);
				gpio_set_level(VEL2_GPIO, vel);

				mover(dir);
			}
		} else {
			printf("estado: %s\n", estado_nome(estado.tipo));

			switch (estado.tipo) {
			case NORMAL: {
				for (uint i = 0; i < LENGTH(olhos); i++) {
					if (olhos[i]) {
						printf("olho: %s\n", olhos_nome[i]);
						estado.tipo = FUGIR;
						estado.direcao_x = olhos_direcao[i];
						estado.tempo = 2;
						break;
					}
				}

				if (estado.tipo == NORMAL) {
					estado.tipo = PROCURAR;
					break;
				}
			} break;

			case PROCURAR: {
				for (u64 i = 0; i < LENGTH(orelhas); i++) {
					struct Orelha it = orelhas[i];
					if (it.perto) {
						estado.tipo = ATACAR;
						estado.direcao_x = it.direcao;
						break;
					}
				}

				if (estado.tipo != PROCURAR) break;

				if (estado.direcao_x == PARADO) {
					estado.direcao_x = rand() % 2 == 0 ? FRENTE : TRAS;
				}
				if (estado.direcao_y == PARADO) {
					estado.direcao_y = rand() % 2 == 0 ? DIREITA : ESQUERDA;
				}

				mover(estado.direcao_y);
				vTaskDelay(pdMS_TO_TICKS(VIRAR_TEMPO));
				mover(estado.direcao_x);
				vTaskDelay(pdMS_TO_TICKS(VIRAR_TEMPO));

				estado.tipo = NORMAL;
			} break;
			case ATACAR: {
				mover(estado.direcao_x);
				vTaskDelay(pdMS_TO_TICKS(VIRAR_TEMPO));
				estado.tipo = NORMAL;
			} break;

			case FUGIR: {
				mover(estado.direcao_x);
				vTaskDelay(pdMS_TO_TICKS(VIRAR_TEMPO*2));

				estado.tipo = NORMAL;
			} break;
			}
		}

		// vTaskDelay(pdMS_TO_TICKS(VIRAR_TEMPO));
	}
}

/*****************************************************************************************
* @project: API_baremetal_GPIO \
* @file: main.c
* @author: Elian Calahorra
* @subject: Programacion para sistemas embebidos
* @date: 23-Sept-2026 
* @brief: Proyecto de inicio de uso del API de ESP-IDF para el GPIO de ESP32
******************************************************************************************/

#include <sys/_intsup.h>
#define VERSION 3


#if VERSION == 1

#include <stdio.h>
#include <stdbool.h>
#include <unistd.h>
#include "driver/gpio.h"
#include "hal/gpio_types.h"
#include "freertos/idf_additions.h"
#include "portmacro.h"

#define BOTON_BLU 0
#define BOTON_RED 1
#define LED_I 3
#define LED_R 2
#define LED_B 1
#define LED_G 0


#define DELAYMS 10

//Declaración de prototipos
void gpio_init(void);
void process(void);

//Declaración de variables
typedef enum {B_BOTON = 18, R_BOTON} botones_e;
typedef enum {LEDG = 12, LEDB, LEDR, LEDI} leds_e;

leds_e leds_pines[]			= {LEDG, LEDB, LEDR, LEDI};
botones_e botones_pines[]		= {B_BOTON, R_BOTON};
volatile bool state_led_rgb[] 	= {true, true, true};
bool state_botones[]				= {true, true};
bool state_old_botones[]		= {true, true};
volatile bool flag_isr			= false;
volatile unsigned long Timeflag = 0;
typedef enum {APAGADO, STANDBY, RUNNING} stateMachine;

// ISR del boton rojo
void IRAM_ATTR boton_der_isr(void *arg){
	static unsigned long lastInterruptTime = 0;
	unsigned long interruptTime = xTaskGetTickCountFromISR();
	
	if(interruptTime - lastInterruptTime > 200 / portTICK_PERIOD_MS){
		flag_isr = true;
		state_led_rgb[LED_R] = true;
		state_led_rgb[LED_B] = false;
	}
	lastInterruptTime = interruptTime;
	Timeflag = lastInterruptTime;
}

void app_main(void){
	gpio_init();
	process();
}

void gpio_init(void){
	// Configuración de los LEDs (Salidas)
	for(int i = 0; i < 4; i++){
		gpio_reset_pin(leds_pines[i]);
		gpio_set_direction(leds_pines[i], GPIO_MODE_OUTPUT);
	}
	
	// Configuración de los Botones (Entradas)
	for(int i = 0; i < 2; i++){
		gpio_reset_pin(botones_pines[i]);
		gpio_set_direction(botones_pines[i], GPIO_MODE_INPUT);
		gpio_set_pull_mode(botones_pines[i], GPIO_PULLUP_ONLY);
	}
	
	// Configuración de la interrupción del botón rojo
	gpio_set_intr_type(botones_pines[BOTON_RED],GPIO_INTR_NEGEDGE);
	gpio_install_isr_service(0);
	gpio_isr_handler_add(botones_pines[BOTON_RED], boton_der_isr, NULL);
	gpio_intr_enable(botones_pines[BOTON_RED]);
}

void process(void){
	while(true){
		state_botones[BOTON_BLU] = gpio_get_level(botones_pines[BOTON_BLU]);
		
		if(!state_botones[BOTON_BLU] && state_old_botones[BOTON_BLU]){
			state_led_rgb[LED_R] = false;
			state_led_rgb[LED_B] = true;
			printf("LED B = ON\n");
		}
		
		state_old_botones[BOTON_BLU] = state_botones[BOTON_BLU];
		
		if(flag_isr){
			flag_isr = false;
			printf("LED R = ON \n");
			printf("lastInterruptTime = %lu\n", Timeflag);
		}
		
		gpio_set_level(led_rgb_pines[LED_R], state_led_rgb[LED_R]);
		gpio_set_level(led_rgb_pines[LED_B], state_led_rgb[LED_B]);
		
		usleep(DELAYMS * 1000);
	}
}
#endif

#if VERSION == 2

#include <stdio.h>
#include <stdbool.h>
#include <stdint.h>
#include <unistd.h>
#include "driver/gpio.h"
#include "hal/gpio_types.h"
#include "freertos/idf_additions.h"
#include "portmacro.h"
#include "esp_timer.h"

#define BOTON_BLUE 0
#define BOTON_RED 1
#define LED_I 3
#define LED_R 2
#define LED_B 1
#define LED_G 0

#define DELAY_DB 80
#define DELAY_WD 10
#define HOLD_MS 3000

//Declaración de prototipos
void gpio_init(void);
void process(void);

//Declaración de variables
typedef enum {B_BOTON = 18, R_BOTON} botones_e;
typedef enum {LEDG = 12, LEDB, LEDR, LEDI} leds_e;
typedef enum {APAGADO, STANDBY, RUNNING} stateMachine;

leds_e 					leds_pines[]		= {LEDG, LEDB, LEDR, LEDI};
botones_e 				botones_pines[]		= {B_BOTON, R_BOTON};
stateMachine 			ActState			= APAGADO;
bool 					state_led_rgb[] 	= {false, false, false};

static unsigned long 	lastEdgeTime[2]		= {0, 0};
static unsigned long 	pressStartTime[2]	= {0, 0};
volatile bool 			flag_click[2]		= {false, false};
volatile bool 			flag_hold[2]		= {false, false};	

// ISR de los botones
void IRAM_ATTR boton_isr(void *arg){
	static unsigned long lastInterruptTime[2] = {0,0};
	int idx = (int)(intptr_t)arg;	//recupera si el boton fue el azul (0) o el rojo (1)
	unsigned long interruptTime = (unsigned long)esp_timer_get_time();
	
	if(interruptTime - lastInterruptTime[idx] < DELAY_DB * 1000){
		return; // se detecta rebote, se ingnora
	}
	lastEdgeTime[idx] = interruptTime;
	
	lastInterruptTime[idx] = interruptTime;
	
	if (gpio_get_level(botones_pines[idx]) == 0){
		//flanco de bajada (1 -> 0): empieza a contar
		pressStartTime[idx] = interruptTime;
	} else {
		// flanco de subida (0 -> 1) actualiza a lo que corresponda
		unsigned long duracion = interruptTime -  pressStartTime[idx];
		if (duracion >= HOLD_MS * 1000){
			flag_hold[idx] = true;
		} else {
			flag_click[idx] = true;
		}
	}
}

void app_main(void){
	gpio_init();
	process();
}

void gpio_init(void){
	// Configuración de los LEDs (Salidas)
	for(int i = 0; i < 4; i++){
		gpio_reset_pin(leds_pines[i]);
		gpio_set_direction(leds_pines[i], GPIO_MODE_OUTPUT);
	}
	
	// Configuración de los Botones (Entradas)
	gpio_install_isr_service(0);
	
	for(int i = 0; i < 2; i++){
		gpio_reset_pin(botones_pines[i]);
		gpio_set_direction(botones_pines[i], GPIO_MODE_INPUT);
		gpio_set_pull_mode(botones_pines[i], GPIO_PULLUP_ONLY);
		//configuraciones para las interrupciones	
		gpio_set_intr_type(botones_pines[i],GPIO_INTR_ANYEDGE);
		gpio_isr_handler_add(botones_pines[i], boton_isr, (void*)(intptr_t)i);
		gpio_intr_enable(botones_pines[i]);
	}
}

void process(void){
	int contador[2] = {0, 0};
	printf("\nEstado: APAGADO\n");
	printf("portTICK_PERIOD_MS = %lu\n", (unsigned long)portTICK_PERIOD_MS);
	while(true){
		//revisar el estado de ambos botones
		for(int i = 0; i < 2; i++){
			//revisar si se dejó pulsado el boton 
			if(ActState == APAGADO){
				if(flag_hold[i]){
					ActState = STANDBY;
					printf("Estado: STANDBY\n");
					flag_hold[i] = false;
				}
			} else {
				if(flag_hold[i]){
					ActState = APAGADO;
					printf("Estado: APAGADO\n");
					contador[0] = 0;
					contador[1] = 0;
				    flag_hold[i] = false;
				}
				
				//revisar si se preciono el botón
				if(flag_click[i]){
					flag_click[i] = false;
					contador[i]++;
					printf("Estado: RUNNING[%d B][%d R]\n", contador[0], contador[1]);
								
					if(contador[i]<3){	
						ActState = RUNNING;		
					} else {
						//Reiniciar ambas cuentas a 0
						contador[BOTON_BLUE] 	= 0;
						contador[BOTON_RED] 	= 0;
						ActState = STANDBY;
						printf("Estado: STANDBY\n");
					}	
				}
			}
			
		}
		
		switch(ActState){
			case APAGADO:
				state_led_rgb[LED_B] = false;
				state_led_rgb[LED_R] = false;
				break;
				
			case STANDBY:
				state_led_rgb[LED_B] = true;
				state_led_rgb[LED_R] = false;
				break;
				
			case RUNNING:
				state_led_rgb[LED_B] = false;
				state_led_rgb[LED_R] = true;
				break;
		}
		gpio_set_level(leds_pines[LED_R], state_led_rgb[LED_R]);
		gpio_set_level(leds_pines[LED_B], state_led_rgb[LED_B]);
		gpio_set_level(leds_pines[LED_G], state_led_rgb[LED_G]);
		
		usleep(DELAY_WD * 1000);
	}
}
#endif

#if VERSION == 3

#include <stdio.h>
#include <stdbool.h>
#include <stdint.h>
#include <unistd.h>
#include "driver/gpio.h"
#include "hal/gpio_types.h"
#include "freertos/idf_additions.h"
#include "portmacro.h"
#include "esp_timer.h"

#define BOTON_BLUE 0
#define BOTON_RED 1
#define LED_I 3
#define LED_R 2
#define LED_B 1
#define LED_G 0

#define DELAY_DB 80
#define DELAY_WD 10
#define HOLD_MS 3000

//Declaración de prototipos
void gpio_init(void);
void process(void);
void introduccion(void);
void revisar_botones(void);
void procesar_eventos(int *contador);
void actualizar_salidas(void);
void confi_led_rgb (bool R, bool G, bool B);
void parpadear_led(unsigned long periodo_ms);

//Declaración de variables
typedef enum {B_BOTON = 18, R_BOTON} botones_e;
typedef enum {LEDG = 12, LEDB, LEDR, LEDI} leds_e;
typedef enum {APAGADO, STANDBY, RUNNING} stateMachine;

leds_e 					leds_pines[]		= {LEDG, LEDB, LEDR, LEDI};
botones_e 				botones_pines[]		= {B_BOTON, R_BOTON};
stateMachine 			ActState			= APAGADO;
bool 					state_leds[] 		= {false, false, false, false};
bool 					nivelConfirmado[2] 	= {true, true};

volatile unsigned long 	lastEdgeTime[2]		= {0, 0};
unsigned long 			pressStartTime[2]	= {0, 0};
bool 					flag_click[2]		= {false, false};
bool 					flag_hold[2]		= {false, false};	

// ISR de los botones
void IRAM_ATTR boton_isr(void *arg){
	int idx = (int)(intptr_t)arg;	//recupera si el boton fue el azul (0) o el rojo (1)
	lastEdgeTime[idx] = (unsigned long)esp_timer_get_time();
}

void app_main(void){
	gpio_init();
	process();
}

void gpio_init(void){
	// Configuración de los LEDs (Salidas)
	for(int i = 0; i < 4; i++){
		gpio_reset_pin(leds_pines[i]);
		gpio_set_direction(leds_pines[i], GPIO_MODE_OUTPUT);
	}
	
	// Configuración de los Botones (Entradas)
	gpio_install_isr_service(0);
	
	for(int i = 0; i < 2; i++){
		gpio_reset_pin(botones_pines[i]);
		gpio_set_direction(botones_pines[i], GPIO_MODE_INPUT);
		gpio_set_pull_mode(botones_pines[i], GPIO_PULLUP_ONLY);
		//configuraciones para las interrupciones	
		gpio_set_intr_type(botones_pines[i],GPIO_INTR_ANYEDGE);
		gpio_isr_handler_add(botones_pines[i], boton_isr, (void*)i);
		gpio_intr_enable(botones_pines[i]);
	}
}

void process(void){
	int contador[2] = {0, 0};
	
	introduccion();
	
	printf("\nEstado: APAGADO\n");
	//printf("portTICK_PERIOD_MS = %lu\n", (unsigned long)portTICK_PERIOD_MS);
	while(true){
		
		revisar_botones();
		procesar_eventos(contador);
		actualizar_salidas();
		
		usleep(DELAY_WD * 1000);
	}
}

void introduccion(void){
	printf("#################################################\n");
	printf("# INSTITUTO TECNOLOGICO DEL ESTADO DE CHIHUAHUA #\n");
	printf("#                                               #\n");
	printf("#      PROGRAMACION PARA SISTEMAS EMEBIDOS      #\n");
	printf("#      PRACTICA 1                               #\n");
	printf("#                                               #\n");
	printf("#################################################\n");
	printf("#                                               #\n");
	printf("#  Alumno: Elian Emmanuel Lopez Calahorra       #\n");
	printf("#  Numero de control: 23060153                  #\n");
	printf("#                                               #\n");
	printf("#################################################\n\n");
	sleep(3);
	printf("#################################################\n");
	printf("#                                               #\n");
	printf("#  INSTRUCCIONES:                               #\n");
	printf("#                                               #\n");
	printf("#  Para enceder el sistema deje precionado      #\n");
	printf("#  cualquiera de los 2 botones por 3 segundos,  #\n");
	printf("#  el sistema pasara a modo STANDBY.            #\n");
	printf("#                                               #\n");
	printf("#  Ya que el sistema se encuente en modo        #\n");
	printf("#  STANDBY, use la siguiente convinacion de     #\n");
	printf("#  botones para obtener los diferentes colores: #\n");
	printf("#                                               #\n");
	printf("#  Cyan: presione el boton azul dos veces       #\n");
	printf("#  Magenta: presione el boton rojo una vez      #\n");
	printf("#  Amarillo: presione el rojo dos veces.        #\n");
	printf("#                                               #\n");
	printf("#  Presionar los botones hara que el sistema    #\n");
	printf("#  pase de modo STANDBY a modo RUNNING.         #\n");
	printf("#                                               #\n");
	printf("#  El color obtenido sera siempre el de la      #\n");
	printf("#  ultima condicion cumplida.                   #\n");
	printf("#                                               #\n");
	printf("#  El sistema regresara a modo STANDBY siempre  #\n");
	printf("#  que se precione mas de 2 veces cualquiera    #\n");
	printf("#  de los dos botones.                          #\n");
	printf("#                                               #\n");
	printf("#  Para apagar el sistema, deje pulsado         #\n");
	printf("#  cualquiera de los 2 botones por mas de 3     #\n");
	printf("#  segundos.                                    #\n");
	printf("#                                               #\n");
	printf("#################################################\n");
}

void revisar_botones(void){
	unsigned long now = (unsigned long)esp_timer_get_time();
	
	for(int i = 0; i < 2; i++){
		if(now - lastEdgeTime[i] < DELAY_DB * 1000){
			continue;
		}
		
		int stateButton = gpio_get_level(botones_pines[i]);
		if(stateButton == nivelConfirmado[i]){
			continue;
		}
		
		nivelConfirmado[i] = stateButton;
		
		if(stateButton == 0){
			pressStartTime[i] = now;
		} else {
			unsigned long duration = now - pressStartTime[i];
			if(duration >= HOLD_MS *1000){
				flag_hold[i] = true;
			} else {
				flag_click[i] = true;
			}
		}
	}
}

void procesar_eventos(int *contador){
	//revisar el estado de ambos botones
	for(int i = 0; i < 2; i++){
		//revisar si se dejó pulsado el boton 
		if(ActState == APAGADO){
			if(flag_hold[i]){
				ActState = STANDBY;
				printf("Estado: STANDBY\n");
				flag_hold[i] = false;
				flag_click[0] = false;
				flag_click[1] = false;
			}
		} else { 								//si el sistema esta encendido
			if(flag_hold[i]){ 					//si se recibe la bandera hold mientras se esta encendido
				ActState = APAGADO;
				printf("Estado: APAGADO\n");
				contador[BOTON_BLUE] = 0;
				contador[BOTON_RED] = 0;
				//apagar leds
				confi_led_rgb(false, false, false);
			    flag_hold[i] = false;
				introduccion();
			}
					
			//revisar si se preciono el botón
			if(flag_click[i]){
				
				contador[i]++;
				
				if(i == BOTON_BLUE){
					if(contador[BOTON_BLUE] == 2){
						//color Cyan
						confi_led_rgb(false, true, true);
					}
				}
				
				if(i == BOTON_RED){
					if(contador[BOTON_RED] == 1){
						//color Magenta
						confi_led_rgb(true, false, true);
					}
					if(contador[BOTON_RED] == 2){
						//color Amarillo
						confi_led_rgb(true, true, false);
					}
				}
				
				flag_click[i] = false;
				
				if(contador[i] < 3){
					printf("Estado: RUNNING[%d B][%d R]\n", contador[0], contador[1]);
				}	
									
				if(contador[i]<3){	
					ActState = RUNNING;		
				} else {
					//Reiniciar ambas cuentas a 0
					contador[BOTON_BLUE] 	= 0;
					contador[BOTON_RED] 	= 0;
					ActState = STANDBY;
					//apagar leds
					confi_led_rgb(false, false, false);
					printf("Estado: STANDBY\n");
				}	
			}
		}
	}
}

void actualizar_salidas(void){
	switch(ActState){
		case APAGADO:
			state_leds[LED_I] =	false;
			gpio_set_level(leds_pines[LED_I], state_leds[LED_I]);
			break;
					
		case STANDBY:
			parpadear_led(2000);
			break;
					
		case RUNNING:
			parpadear_led(500);
			break;
	}
}

void confi_led_rgb(bool R, bool G, bool B){
	//apagar los leds
	gpio_set_level(leds_pines[LED_R], false);
	gpio_set_level(leds_pines[LED_G], false);
	gpio_set_level(leds_pines[LED_B], false);
	
	//ingresar el codigo de color solicitado
	gpio_set_level(leds_pines[LED_R], R);
	gpio_set_level(leds_pines[LED_G], G);
	gpio_set_level(leds_pines[LED_B], B);
}

void parpadear_led(unsigned long periodo_ms){
	static unsigned long lastChange = 0;
	static bool level = false;
	uint32_t  now = esp_timer_get_time();
	
	if(now - lastChange >= (periodo_ms * 1000) / 2){
		level = !level;
		lastChange = now;
		gpio_set_level(leds_pines[LED_I], level);
	}
}

#endif
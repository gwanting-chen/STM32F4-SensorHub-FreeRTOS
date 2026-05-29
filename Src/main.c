/**
 ******************************************************************************
 * @file           : main.c
 * @author         : [Kuan Ting]
 * @brief          : Sensor Hub with Command Line Interface using FreeRTOS
 * @details        : This project implements a multi-tasking sensor hub on the
 * STM32F407 MCU. It features a thread-safe CLI via USART DMA,
 * I2C RTC communication, and SPI sensor payload reading.
 * Hardware configurations are implemented using raw registers.
 ******************************************************************************
 */

/* ------------------------------------------------------------------------- */
/* Includes                                                                  */
/* ------------------------------------------------------------------------- */
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include "reg.h"
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"
#include "SEGGER_SYSVIEW.h"

/* ------------------------------------------------------------------------- */
/* Macros & Definitions                                                      */
/* ------------------------------------------------------------------------- */
#if !defined(__SOFT_FP__) && defined(__ARM_FP)
  #warning "FPU is not initialized, but the project is compiling for an FPU. Please initialize the FPU before use."
#endif

#define RING_BUFFER_SIZE  	64
#define CMD_BUFFER_SIZE  	64
#define MAX_ARGS			8

/* ------------------------------------------------------------------------- */
/* Typedefs                                                                  */
/* ------------------------------------------------------------------------- */
typedef struct {
	const char *cmd_name;
	void (*cmd_func)(int argc , char**argv);
	const char *help_string;
}CLI_Cmd_t;

typedef struct {
    uint8_t header;
    uint8_t temp;
    uint8_t humi;
    uint8_t status;
} SensorPayload;


/* ------------------------------------------------------------------------- */
/* Function Prototypes                                                       */
/* ------------------------------------------------------------------------- */

/* Hardware Initialization */
static void System_Hardware_Init(void);
static void USART2_Init(void);
static void I2C1_Init(void);
static void SPI1_Init(void);
static void NVIC_Init(void);
static void DMA1_Stream6_Init(void);

/* Peripheral Drivers */
void USART2_SendChar(uint8_t ch);
void USART2_SendString(char *str);
uint8_t I2C1_WriteByte(uint8_t slave_addr, uint8_t reg_addr, uint8_t data);
uint8_t I2C1_ReadByte(uint8_t slave_addr, uint8_t reg_addr, uint8_t *p_data);
uint8_t SPI1_Transfer(uint8_t data);
void SPI1_ReadSensorPayload(SensorPayload *payload);

/* FreeRTOS Tasks */
void vTask_CLI_Core(void *pvParameters);
void vTask_Sensor_Hub(void *pvParameters);
void vTask_Print_Daemon(void *pvParameters);

/* CLI Core & Commands */
void CLI_Parse(char* cmd);
void do_help(int argc, char** argv);
void do_get_time(int argc, char** argv);
void do_set_time(int argc, char** argv);
void do_get_sensor(int argc, char **argv);


/* ------------------------------------------------------------------------- */
/* Global Variables                                                          */
/* ------------------------------------------------------------------------- */

/* CLI Command Table */
CLI_Cmd_t cmd_table[] = {

		{"help",		do_help,		"Show all available commands"},
		{"get_time",	do_get_time,	"Read current time from RTC"},
		{"set_time",	do_set_time,	"Set RTC time (Usage: set_time hh mm ss)"},
		{"get_sensor",	do_get_sensor,	"Read sensor value from Arduino"}

};

#define CMD_COUNT  (sizeof(cmd_table) / sizeof(CLI_Cmd_t))

/* CLI Buffers */
char cmd_buffer[CMD_BUFFER_SIZE];
uint16_t cmd_idx = 0; //current_idx
uint8_t cmd_ready = 0;//flag

static char help_buf[256];
static char cli_tx_buf[128];
static char i2c_err_buf[64];

/* FreeRTOS IPC Objects */
QueueHandle_t print_queue = NULL;
QueueHandle_t uart_rx_queue = NULL;
SemaphoreHandle_t dma_sem = NULL;
SemaphoreHandle_t sensor_mutex = NULL;

/* Shared Resources */
SensorPayload shared_sensor_data = {0};

/* ========================================================================= */
/* Main Application Entry                                                    */
/* ========================================================================= */
int main(void)
{
	/* 1. Initialize Raw Hardware Peripherals */
	System_Hardware_Init();


	/* 2. Create RTOS IPC Objects */
	print_queue = xQueueCreate(10, sizeof(char *));
	uart_rx_queue = xQueueCreate(32, sizeof(uint8_t));
	dma_sem = xSemaphoreCreateBinary();
	sensor_mutex = xSemaphoreCreateMutex();

	/* 3. Initialize SEGGER SystemView */
	SEGGER_SYSVIEW_Conf();

	/* 4. Create Tasks and Start Scheduler */
	if(print_queue != NULL){
		xTaskCreate(vTask_Print_Daemon, "Print_Task", configMINIMAL_STACK_SIZE * 2, NULL, 0, NULL);
		xTaskCreate(vTask_CLI_Core, "CLI_Core_Task", configMINIMAL_STACK_SIZE * 3, NULL, 2, NULL);
		xTaskCreate(vTask_Sensor_Hub, "Sensor_Task", configMINIMAL_STACK_SIZE * 2, NULL, 1, NULL);

		vTaskStartScheduler();
	}

    /* Loop forever if FreeRTOS kernel fails to start*/
	for(;;){

		USART2_SendString("ERROR: FreeRTOS Kernel Crashed!\r\n");
		for(volatile int i=0; i<2000000; i++);

	}
}

/* ========================================================================= */
/* FreeRTOS Tasks                                                            */
/* ========================================================================= */

/**
 * @brief  Command Line Interface Core Task
 * @param  pvParameters: Task parameters
 */
void vTask_CLI_Core(void *pvParameters){

	uint8_t ch;

	const char *prompt = "Enter command> ";

	xQueueSend(print_queue, &prompt, 0);

	for(;;){

		if(xQueueReceive(uart_rx_queue, &ch, portMAX_DELAY) == pdPASS){

			if(ch == '\r' || ch == '\n'){//Enter
				if(cmd_idx > 0){
					cmd_buffer[cmd_idx] = '\0';
					USART2_SendChar('\r'); USART2_SendChar('\n');

					CLI_Parse(cmd_buffer);

					cmd_idx = 0;

					xQueueSend(print_queue, &prompt, 0);
				}
			}
			else if(ch == '\b' || ch == 127){//Backspace
				if(cmd_idx > 0){
					cmd_idx--;
					USART2_SendChar('\b'); USART2_SendChar(' '); USART2_SendChar('\b');
				}
			}
			else{
				if(cmd_idx < (CMD_BUFFER_SIZE-1)){
					cmd_buffer[cmd_idx] = ch;
					cmd_idx++;
					USART2_SendChar(ch);
				}
			}

		}
	}

}

/**
 * @brief  Sensor Data Acquisition Task
 * @param  pvParameters: Task parameters
 */
void vTask_Sensor_Hub(void *pvParameters){

	SensorPayload local_payload;

	for(;;){
		SPI1_ReadSensorPayload(&local_payload);

		if(local_payload.header == 0xAA){

			if (xSemaphoreTake(sensor_mutex, portMAX_DELAY) == pdTRUE){

				shared_sensor_data = local_payload;
				xSemaphoreGive(sensor_mutex);
			}
		}
		vTaskDelay(1000 / portTICK_PERIOD_MS);
	}
}

/**
 * @brief  Print Daemon Task (DMA based) for thread-safe UART transmission
 * @param  pvParameters: Task parameters
 */
void vTask_Print_Daemon(void *pvParameters) {

	char *msg_ptr = NULL;
	uint32_t len;

	for(;;){

		/* 1. Wait for string pointers in the queue */
		if(xQueueReceive(print_queue,&msg_ptr,portMAX_DELAY) == pdPASS){

			len = strlen(msg_ptr);

			/* 2. Configure DMA Start Address and Transfer Count */
			DMA1_S6M0AR = (uint32_t)msg_ptr;
			DMA1_S6NDTR = len;

			/* 3. Clear Transfer Complete Interrupt Flag */
			DMA1_HIFCR |= DMA_HIFCR_CTCIF6;

			/* 4. Enable DMA Stream */
			DMA1_S6CR |= DMA_S6CR_EN;

			/* 5. Wait for DMA Transfer Complete Semaphore */
			xSemaphoreTake(dma_sem, portMAX_DELAY);

		}
	}
}

/* ========================================================================= */
/* Interrupt Service Routines (ISRs)                                         */
/* ========================================================================= */

void USART2_IRQHandler(void){

	SEGGER_SYSVIEW_RecordEnterISR();

	if(USART2_SR & USART_SR_RXNE){

		uint8_t ch = (uint8_t)USART2_DR;

		BaseType_t xHigherPriorityTaskWoken = pdFALSE;

		xQueueSendFromISR(uart_rx_queue, &ch, &xHigherPriorityTaskWoken);

		portYIELD_FROM_ISR(xHigherPriorityTaskWoken);

	}

	SEGGER_SYSVIEW_RecordExitISR();
}

void DMA1_Stream6_IRQHandler(void){

	SEGGER_SYSVIEW_RecordEnterISR();

	BaseType_t xHigherPriorityTaskWoken = pdFALSE;

	if(DMA1_HISR & DMA_HISR_TCIF6){

		DMA1_HIFCR |= DMA_HIFCR_CTCIF6;/* Clear Flag */

		xSemaphoreGiveFromISR(dma_sem, &xHigherPriorityTaskWoken);

		portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
	}

	SEGGER_SYSVIEW_RecordExitISR();

}

/* ========================================================================= */
/* Hardware Initialization (Raw Registers)                                   */
/* ========================================================================= */

/**
 * @brief  Initialize MCU Clocks, GPIO, USART, I2C, SPI, and NVIC
 */
static void System_Hardware_Init(void) {

	/* 1 .GPIO Clock Enable */
	RCC_AHB1ENR |= (RCC_AHB1ENR_GPIOAEN | RCC_AHB1ENR_GPIOBEN);

	/* 2.Peripherals Initialization */
	USART2_Init();
	I2C1_Init();
	SPI1_Init();
	DMA1_Stream6_Init();

	/* 3.Interrupt Configuration and enable */
	NVIC_Init();
}

/**
 * @brief  Initialize USART2 (PA2 TX, PA3 RX)
 */
static void USART2_Init(void) {

	/* 1. GPIO Configuration (AF7) */
	GPIOA_MODER &= ~((0x3 << 4) | (0x3 << 6));
	GPIOA_MODER |=  ((0x2 << 4) | (0x2 << 6));
	GPIOA_AFRL &= ~((0xF << 8) | (0xF << 12));
	GPIOA_AFRL |=  ((0x7 << 8) | (0x7 << 12));

	/* 2. Enable Peripheral Clock */
	RCC_APB1ENR |= RCC_APB1ENR_USART2EN;

	/* 3. Peripheral Configuration */
	USART2_BRR   = ((0x08 << 4) | 0x0B);
	USART2_CR1  |= (USART_CR1_UE | USART_CR1_TE | USART_CR1_RE | USART_CR1_RXNEIE);
}

/**
 * @brief  Initialize I2C1 (PB6 SCL, PB7 SDA) with Anti-Lockup Sequence
 */
static void I2C1_Init(void) {

	/* 1. GPIO Configuration (AF4, Open-Drain) */
	GPIOB_MODER &= ~((0x3 << 12) | (0x3 << 14));
	GPIOB_MODER |=  ((0x2 << 12) | (0x2 << 14));
	GPIOB_AFRL &= ~((0xF << 24) | (0xF << 28));
	GPIOB_AFRL |=  ((0x4 << 24) | (0x4 << 28));
	GPIOB_OTYPER &= ~((1 << 6) | (1 << 7));
	GPIOB_OTYPER |=  ((1 << 6) | (1 << 7));

	/* 2. Enable Peripheral Clock */
	RCC_APB1ENR |= RCC_APB1ENR_I2C1EN;

	/* 3.Force a hardware reset on I2C1 to clear any BUSY flag glitches*/
	RCC_APB1RSTR |= RCC_APB1RSTR_I2C1RST;	// Assert Reset
	for(volatile int i=0; i<100; i++);		// Short delay
	RCC_APB1RSTR &= ~RCC_APB1RSTR_I2C1RST;	// Release Reset

	/* 4. Peripheral Configuration */
	I2C1_CR1 &= ~(1 << 0); /*Disable to configure*/
	I2C1_CR2 |= (16 << 0);
	I2C1_CCR = 80;
	I2C1_TRISE = 17;
	I2C1_CR1 |= (1 << 0);/* Enable */

	/* Clear CE bit on DS1307 */
	I2C1_WriteByte(0x68 << 1, 0x00, 0x00);

}

/**
 * @brief  Initialize SPI1 (PA5 SCK, PA6 MISO, PA7 MOSI, PA4 CS)
 */
static void SPI1_Init(void) {

	/* 1. GPIO Configuration (AF5, PA4 as General Output) */
	GPIOA_MODER &= ~((0x3 << 8) | (0x3 << 10) | (0x3 << 12) | (0x3 << 14));
	GPIOA_MODER |=  ((0x1 << 8) | (0x2 << 10) | (0x2 << 12) | (0x2 << 14));
	GPIOA_AFRL &= ~((0xF << 20) | (0xF << 24) | (0xF << 28));
	GPIOA_AFRL |=  ((0x5 << 20) | (0x5 << 24) | (0x5 << 28));
	GPIOA_ODR  |= (1 << 4); /* Set CS High explicitly */

	/* 2. Enable Peripheral Clock */
	RCC_APB2ENR |= RCC_APB2ENR_SPI1EN;

	/* 3. Peripheral Configuration */
	SPI1_CR1 |=  ((1 << 2) | (1 << 9) | (1 << 8)  | (0x6 << 3));
	SPI1_CR1 &= ~((1 << 0) | (1 << 1) | (1 << 11) | (1 << 7));
	SPI1_CR1 |=  (1 << 6);/* Enable */

}

/**
 * @brief  Initialize DMA1 Stream 6 for USART2 TX
 */
void DMA1_Stream6_Init(void) {

	//1. enable clock
	RCC_AHB1ENR |= RCC_AHB1ENR_DMA1EN;

	//2. disable stream6
	DMA1_S6CR &= ~(1 << 0);
	while (DMA1_S6CR & (1 << 0));

	//3.clear register
	DMA1_S6CR = 0;

	//4.setting
	DMA1_S6CR |= (4 << 25); //Channel 4
	DMA1_S6CR |= (1 << 6);  //Memory-to-peripheral
	DMA1_S6CR |= (1 << 10); //MINC = 1 add
	DMA1_S6CR &= ~(1 << 9); //PINC = 0 fixed
	DMA1_S6CR |= DMA_S6CR_TCIE;/* Transfer complete interrupt enable */

	//5.setting address
	DMA1_S6PAR = (uint32_t)&USART2_DR;

	//6.active USART DMA TX
	USART2_CR3 |= (1 << 7);
}

/**
 * @brief  Configure NVIC Interrupt Priorities and Enable IRQs
 */
static void NVIC_Init(void) {

	/* Configure NVIC Priorities (Must be >= configMAX_SYSCALL_INTERRUPT_PRIORITY) */
	NVIC_IPR17 = (6 << 4);	/* DMA1_Stream6  IRQ:17 */
	NVIC_IPR38 = (6 << 4);	/* USART2        IRQ:38 */

	/* Enable Interrupts in NVIC */
	NVIC_ISER1 |= NVIC_ISER1_USART2;
	NVIC_ISER0 |= NVIC_ISER0_DMA1_S6;

}

/* ========================================================================= */
/* Peripheral Drivers                                                        */
/* ========================================================================= */

void USART2_SendChar(uint8_t ch){

	while(!(USART2_SR & USART_SR_TXE));

	USART2_DR = ch;
}

void USART2_SendString(char *str){

	while(*str){
		USART2_SendChar((uint8_t)*str);
		str++;
	}

}

uint8_t I2C1_WriteByte(uint8_t slave_addr, uint8_t reg_addr, uint8_t data){

	uint32_t timeout;
	volatile uint32_t temp;

	//Generate start signal
	I2C1_CR1 |= (1 << 8);
	timeout = 100000;
	while(!(I2C1_SR1 & I2C_SR1_SB)){
		if(--timeout == 0){

			// reset
			I2C1_CR1 |= (1 << 15);  // SWRST = 1
			I2C1_CR1 &= ~(1 << 15); // SWRST = 0
			//I2c setting
			I2C1_CR2 |= (16 << 0);
			I2C1_CCR = 80;
			I2C1_TRISE = 17;
			//[I2C] Enable
			I2C1_CR1 |= (1 << 0);

			return 1;
		}
	}

	//Write slave address
	I2C1_DR = slave_addr;
	timeout = 100000;
	while(!(I2C1_SR1 & I2C_SR1_ADDR)){
		if (--timeout == 0){
			I2C1_CR1 |= (1 << 9); //Generate Stop
			return 2;
		}
	}//Waiting ACK

	//Read SR1 SR2 to clean ADDR flag
	temp = I2C1_SR2;

	// DS1307 internal register
	I2C1_DR = reg_addr;
	timeout = 100000;
	while(!(I2C1_SR1 & I2C_SR1_TXE)){
		if (--timeout == 0){
			I2C1_CR1 |= (1 << 9);
			return 3;
		}
	}

	// Transmit data
	I2C1_DR = data;
	timeout = 100000;
	while(!(I2C1_SR1 & I2C_SR1_TXE)){if(--timeout == 0) return 4;}

	//Generate stop signal
	I2C1_CR1 |= (1 << 9);

	return 0;
}

uint8_t I2C1_ReadByte(uint8_t slave_addr, uint8_t reg_addr, uint8_t *p_data){

	volatile uint32_t timeout;
	volatile uint32_t temp;

	// ------------- 1.Write register address -----------------
	I2C1_CR1 |= (1 << 8); //Generate start signal
	timeout = 100000;
	while(!(I2C1_SR1 & I2C_SR1_SB)){
		if(--timeout == 0){
			// reset
			I2C1_CR1 |= (1 << 15);  // SWRST = 1
			I2C1_CR1 &= ~(1 << 15); // SWRST = 0
			//I2c setting
			I2C1_CR2 |= (16 << 0);
			I2C1_CCR = 80;
			I2C1_TRISE = 17;
			//[I2C] Enable
			I2C1_CR1 |= (1 << 0);
			return 1;
		}
	}

	I2C1_DR = slave_addr;//Transmit 0xD0(Write)
	timeout = 100000;
	while (!(I2C1_SR1 & I2C_SR1_ADDR)) {
		if (--timeout == 0){
			I2C1_CR1 |= (1 << 9); //Generate Stop
			return 2;
		}
	}
	temp = I2C1_SR2; //clear ADDR

	I2C1_DR = reg_addr; // Transmit register address (Write)
	timeout = 100000;
	while (!(I2C1_SR1 & I2C_SR1_TXE)) {
		if (--timeout == 0){
			I2C1_CR1 |= (1 << 9);
			return 3;
		}
	}

	// --------------- 2.Read Data------------------------
	I2C1_CR1 |= (1 << 8); //Repeated START
	timeout = 100000;
	while (!(I2C1_SR1 & I2C_SR1_SB)) { if (--timeout == 0) return 4; }

	I2C1_DR = (slave_addr | 1); //Transmit 0xD1(Read)
	timeout = 100000;
	while (!(I2C1_SR1 & I2C_SR1_ADDR)) { if (--timeout == 0) return 5; }

	//Only one byte
	I2C1_CR1 &= ~(1 << 10); //NACK
	temp = I2C1_SR2; // clear ADDR
	I2C1_CR1 |= (1 << 9); // Generate stop signal

	timeout = 100000;
	while (!(I2C1_SR1 & I2C_SR1_RXNE)) { if (--timeout == 0) return 6; }

	*p_data = (uint8_t)I2C1_DR;

	I2C1_CR1 |= (1 << 10);

	return 0;

}

uint8_t SPI1_Transfer(uint8_t data){

	uint8_t received_data = 0;

	//wait TXE == 1
	while(!(SPI1_SR & SPI_SR_TXE));
	SPI1_DR = data;

	//wait RXNE= 1;
	while(!(SPI1_SR & SPI_SR_RXNE));
	received_data = SPI1_DR;

	//wait BSY(bit7) == 0
	while(SPI1_SR & (1 << 7));

	return received_data;
}

void SPI1_ReadSensorPayload(SensorPayload *payload) {

	uint8_t *ptr = (uint8_t *)payload;

	//pull low CS(PA4) ==> 0
	GPIOA_ODR &= ~(1 << 4);
	for(volatile int i=0; i<15; i++);

	for(int i = 0; i < sizeof(SensorPayload); i++) {
		ptr[i] = SPI1_Transfer(0xFF);

		for(volatile int j=0; j<10; j++);
	}
	//release CS(PA4) ==> 1
	GPIOA_ODR |= (1 << 4);
}


/* ========================================================================= */
/* CLI Commands Implementation                                               */
/* ========================================================================= */

void CLI_Parse(char* cmd){

	char* argv[MAX_ARGS];
	int argc = 0;
	char* ptr;

	char* token = strtok(cmd, " \r\n");

	while(token != NULL && argc < MAX_ARGS){
		argv[argc] = token;
		argc++;
		token = strtok(NULL, " \r\n");
	}
	if (argc == 0) return;


	uint8_t cmd_found = 0;

	for(int i = 0; i < CMD_COUNT; i++){

		if(strcmp(argv[0], cmd_table[i].cmd_name) == 0){

			cmd_table[i].cmd_func(argc,argv);
			cmd_found = 1;
			break;
		}
	}
	if(!cmd_found){

		sprintf(cli_tx_buf,"Unknown Command! Type 'help' for a list of functions.\r\n");
		ptr = cli_tx_buf;
		xQueueSend(print_queue, &ptr, 0);
	}

}
void do_help(int argc, char **argv){

	help_buf[0] = '\0';
	strcat(help_buf, "Available Commands:\r\n");

	for (int i = 0; i < CMD_COUNT; i++) {

		char line_buf[64];
		sprintf(line_buf, "  %s \t- %s\r\n", cmd_table[i].cmd_name, cmd_table[i].help_string);

		strcat(help_buf, line_buf);
	}

	char *ptr = help_buf;
	xQueueSend(print_queue, &ptr, 0);
}

void do_get_time(int argc, char **argv){

	uint8_t raw_sec = 0, raw_min = 0, raw_hour = 0;
	uint8_t err;
	char *ptr;

	//read time register
	err = I2C1_ReadByte(0x68 << 1, 0x00, &raw_sec);
	if(err != 0){
		sprintf(i2c_err_buf, "I2C Error reading seconds! Code: %d\r\n", err);
		ptr = i2c_err_buf;
		xQueueSend(print_queue, &ptr, 0);
		return;
	}
	if(I2C1_ReadByte(0x68 << 1, 0x01, &raw_min) != 0){
		sprintf(i2c_err_buf, "I2C Error reading minutes!\r\n");
		ptr = i2c_err_buf;
		xQueueSend(print_queue, &ptr, 0);
		return;
	}
	if(I2C1_ReadByte(0x68 << 1, 0x02, &raw_hour) != 0){
		sprintf(i2c_err_buf, "I2C Error reading hours!\r\n");
		ptr = i2c_err_buf;
		xQueueSend(print_queue, &ptr, 0);
		return;
	}

	sprintf(cli_tx_buf, "Current RTC Time: %02x:%02x:%02x\r\n", raw_hour, raw_min, raw_sec);
	ptr = cli_tx_buf;
	xQueueSend(print_queue, &ptr, 0);

}

void do_set_time(int argc, char **argv){

	char *ptr;
	uint8_t err;

	if(argc < 4){ //4 tokens : command + hour + minute + second

		sprintf(cli_tx_buf,"Error: Missing arguments!\r\nUsage: set_time <hh> <mm> <ss> (e.g., set_time 23 59 00)\r\n");
		ptr = cli_tx_buf;
		xQueueSend(print_queue, &ptr, 0);
		return;
	}

	//ASCII to Dec
	uint8_t dec_hour = ((argv[1][0] - '0') * 10) + (argv[1][1] - '0');
	uint8_t dec_min  = ((argv[2][0] - '0') * 10) + (argv[2][1] - '0');
	uint8_t dec_sec  = ((argv[3][0] - '0') * 10) + (argv[3][1] - '0');

	//Dec to BCD
	uint8_t bcd_hour = ((dec_hour / 10) << 4) |  (dec_hour % 10);
	uint8_t bcd_min  = ((dec_min  / 10) << 4) |  (dec_min  % 10);
	uint8_t bcd_sec  = ((dec_sec  / 10) << 4) |  (dec_sec  % 10);

	err = I2C1_WriteByte(0x68 << 1,0x02,bcd_hour);
	if(err != 0){
		sprintf(i2c_err_buf, "I2C Error writing hour! Code: %d\r\n", err);
		ptr = i2c_err_buf;
		xQueueSend(print_queue, &ptr, 0);
		return;
	}
	if(I2C1_WriteByte(0x68 << 1,0x01,bcd_min)  != 0){
		sprintf(i2c_err_buf, "I2C Write Minute Failed!\r\n");
		ptr = i2c_err_buf;
		xQueueSend(print_queue, &ptr, 0);
		return;
	}
	if(I2C1_WriteByte(0x68 << 1,0x00,bcd_sec)  != 0){
		sprintf(i2c_err_buf, "I2C Write Second Failed!\r\n");
		ptr = i2c_err_buf;
		xQueueSend(print_queue, &ptr, 0);
		return;
	}

	sprintf(cli_tx_buf,"RTC Time updated successfully!\r\n");
	ptr = cli_tx_buf;
	xQueueSend(print_queue, &ptr, 0);
}
void do_get_sensor(int argc, char **argv){

	SensorPayload temp_data;
	char *ptr;

	if (xSemaphoreTake(sensor_mutex, portMAX_DELAY) == pdTRUE) {

		temp_data = shared_sensor_data;
		xSemaphoreGive(sensor_mutex);
	}

	if (temp_data.header == 0xAA) {

		sprintf(cli_tx_buf, "=== SPI Sensor Report ===\r\n"
		                    "Temperature : %d C\r\n"
		                    "Humidity    : %d %%\r\n"
		                    "Status Code : 0x%02X\r\n",
		                    temp_data.temp, temp_data.humi, temp_data.status);
	}
	else{

		sprintf(cli_tx_buf, "Sensor Data Not Ready Yet!\r\n");
	}

	ptr = cli_tx_buf;
	xQueueSend(print_queue, &ptr, 0);
}


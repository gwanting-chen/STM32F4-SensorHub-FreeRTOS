/*
 * reg.h
 *
 *  Created on: May 18, 2026
 *      Author: lovea
 */

#ifndef REG_H_
#define REG_H_

#define RCC_BASE        0x40023800UL
#define GPIOA_BASE      0x40020000UL
#define GPIOB_BASE      0x40020400UL
#define USART2_BASE		0x40004400UL
#define I2C1_BASE		0x40005400UL
#define SPI1_BASE		0x40013000UL
#define DMA1_BASE		0x40026000UL

#define NVIC_ISER_BASE  0xE000E100UL
#define NVIC_IPR_BASE   0xE000E400UL

#define RCC_AHB1ENR     (*(volatile uint32_t *)(RCC_BASE + 0x30))
#define RCC_APB1ENR     (*(volatile uint32_t *)(RCC_BASE + 0x40))
#define RCC_APB2ENR     (*(volatile uint32_t *)(RCC_BASE + 0x44))
#define RCC_APB1RSTR    (*(volatile uint32_t *)(RCC_BASE + 0x20))

#define GPIOA_MODER     (*(volatile uint32_t *)(GPIOA_BASE + 0x00))
#define GPIOA_AFRL      (*(volatile uint32_t *)(GPIOA_BASE + 0x20))
#define GPIOA_ODR      	(*(volatile uint32_t *)(GPIOA_BASE + 0x14))

#define GPIOB_MODER     (*(volatile uint32_t *)(GPIOB_BASE + 0x00))
#define GPIOB_OTYPER	(*(volatile uint32_t *)(GPIOB_BASE + 0x04))
#define GPIOB_AFRL      (*(volatile uint32_t *)(GPIOB_BASE + 0x20))
#define GPIOB_PUPDR		(*(volatile uint32_t *)(GPIOB_BASE + 0x0C))

#define USART2_BRR      (*(volatile uint32_t *)(USART2_BASE + 0x08))
#define USART2_CR1      (*(volatile uint32_t *)(USART2_BASE + 0x0C))
#define USART2_SR		(*(volatile uint32_t *)(USART2_BASE + 0x00))
#define USART2_DR		(*(volatile uint32_t *)(USART2_BASE + 0x04))
#define USART2_CR3      (*(volatile uint32_t *)(USART2_BASE + 0x14))


#define I2C1_CR1		(*(volatile uint32_t *)(I2C1_BASE + 0x00))
#define I2C1_CR2		(*(volatile uint32_t *)(I2C1_BASE + 0x04))
#define I2C1_CCR		(*(volatile uint32_t *)(I2C1_BASE + 0x1C))
#define I2C1_TRISE		(*(volatile uint32_t *)(I2C1_BASE + 0x20))

#define I2C1_DR			(*(volatile uint32_t *)(I2C1_BASE + 0x10))
#define I2C1_SR1		(*(volatile uint32_t *)(I2C1_BASE + 0x14))
#define I2C1_SR2		(*(volatile uint32_t *)(I2C1_BASE + 0x18))

#define SPI1_CR1		(*(volatile uint32_t *)(SPI1_BASE + 0x00))
#define SPI1_SR			(*(volatile uint32_t *)(SPI1_BASE + 0x08))
#define SPI1_DR			(*(volatile uint32_t *)(SPI1_BASE + 0x0C))

#define DMA1_S6CR		(*(volatile uint32_t *)(DMA1_BASE + 0x10 + 0x18 * 6))
#define DMA1_S6NDTR		(*(volatile uint32_t *)(DMA1_BASE + 0x14 + 0x18 * 6))
#define DMA1_S6PAR		(*(volatile uint32_t *)(DMA1_BASE + 0x18 + 0x18 * 6))
#define DMA1_S6M0AR		(*(volatile uint32_t *)(DMA1_BASE + 0x1C + 0x18 * 6))
#define DMA1_HIFCR		(*(volatile uint32_t *)(DMA1_BASE + 0x0C))
#define DMA1_HISR		(*(volatile uint32_t *)(DMA1_BASE + 0x04))

#define NVIC_ISER0		(*(volatile uint32_t *)(NVIC_ISER_BASE + 0x000))
#define NVIC_ISER1      (*(volatile uint32_t *)(NVIC_ISER_BASE + 0x004))

#define NVIC_IPR17		(*(volatile uint8_t *)(NVIC_IPR_BASE + 17))
#define NVIC_IPR38		(*(volatile uint8_t *)(NVIC_IPR_BASE + 38))


#define RCC_AHB1ENR_GPIOAEN   	(1 << 0)
#define RCC_AHB1ENR_GPIOBEN		(1 << 1)
#define RCC_AHB1ENR_DMA1EN		(1 << 21)


#define RCC_APB1ENR_USART2EN  	(1 << 17)
#define RCC_APB1ENR_I2C1EN  	(1 << 21)

#define RCC_APB2ENR_SPI1EN  	(1 << 12)

#define RCC_APB1RSTR_I2C1RST  	(1 << 21)


#define USART_CR1_UE    		(1 << 13)
#define USART_CR1_TE    		(1 << 3)
#define USART_CR1_RE    		(1 << 2)
#define USART_CR1_RXNEIE    	(1 << 5)

#define USART_SR_TXE			(1 << 7)
#define USART_SR_RXNE			(1 << 5)

#define I2C_SR1_SB				(1 << 0)
#define I2C_SR1_ADDR			(1 << 1)
#define I2C_SR1_TXE				(1 << 7)
#define I2C_SR1_RXNE			(1 << 6)

#define SPI_SR_TXE				(1 << 1)
#define SPI_SR_RXNE				(1 << 0)

#define	DMA_S6CR_EN				(1 << 0)
#define	DMA_S6CR_TCIE			(1 << 4)
#define DMA_HIFCR_CTCIF6		(1 << 21)
#define DMA_HISR_TCIF6 			(1 << 21)


#define NVIC_ISER1_USART2   	(1 << 6)
#define NVIC_ISER0_DMA1_S6  	(1 << 17)


#endif /* REG_H_ */

/* 中文：FW_F7 V1.15兼容的循环DMA接收接口；由一个业务任务读取，中断只发布新字节。 */
#ifndef SCOPE_UART_LEGACY_H
#define SCOPE_UART_LEGACY_H
#include <stdint.h>
#include <stddef.h>
extern volatile uint32_t scope_uart_errors;
int ScopeUart_Start(void);
size_t ScopeUart_Read(uint8_t *out,size_t capacity);
int ScopeUart_Recover(void);
int ScopeUart_Send(uint8_t command);
/* 中文：在生成的USART6_IRQHandler调用HAL之前调用，不另定义第二个中断向量。 */
void ScopeUart_IdleIRQ(void);
#endif

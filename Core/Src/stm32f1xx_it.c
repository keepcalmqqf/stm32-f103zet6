#include "stm32f1xx_it.h"
#include "main.h"

extern TIM_HandleTypeDef htim2;

void NMI_Handler(void)
{
}

void HardFault_Handler(void)
{
  __disable_irq();
  for (;;)
  {
  }
}

void MemManage_Handler(void)
{
  for (;;)
  {
  }
}

void BusFault_Handler(void)
{
  for (;;)
  {
  }
}

void UsageFault_Handler(void)
{
  for (;;)
  {
  }
}

void SVC_Handler(void)
{
}

void DebugMon_Handler(void)
{
}

void PendSV_Handler(void)
{
}

void SysTick_Handler(void)
{
  HAL_IncTick();
}
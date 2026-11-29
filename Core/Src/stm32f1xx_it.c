#include "stm32f1xx_it.h"
#include "main.h"

extern TIM_HandleTypeDef htim2;
extern PCD_HandleTypeDef hpcd_USB_FS;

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

/* USB 设备（FS）唯一的中断入口：低速/唤醒之外所有 USB 事件都进这里 */
void USB_LP_CAN1_RX0_IRQHandler(void)
{
  HAL_PCD_IRQHandler(&hpcd_USB_FS);
}
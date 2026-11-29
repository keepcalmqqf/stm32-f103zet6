#include "board_touch.h"
#include "board_pins.h"

#define GT911_ADDR_1 0x5DU
#define GT911_ADDR_2 0x14U

#define GT911_REG_STATUS 0x814EU
#define GT911_REG_POINT1 0x814FU

static I2C_HandleTypeDef s_touch_i2c;
static uint8_t s_touch_addr;
static uint8_t s_touch_ready;

static void Touch_GPIO_Init(void)
{
  GPIO_InitTypeDef gpio = {0};

  __HAL_RCC_I2C1_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();
  __HAL_RCC_GPIOC_CLK_ENABLE();

  gpio.Pin = BOARD_TOUCH_GT911_SCL_PIN | BOARD_TOUCH_GT911_SDA_PIN;
  gpio.Mode = GPIO_MODE_AF_OD;
  gpio.Pull = GPIO_PULLUP;
  gpio.Speed = GPIO_SPEED_FREQ_HIGH;
  HAL_GPIO_Init(BOARD_TOUCH_GT911_I2C_PORT, &gpio);

  gpio.Mode = GPIO_MODE_OUTPUT_PP;
  gpio.Pull = GPIO_NOPULL;
  gpio.Speed = GPIO_SPEED_FREQ_LOW;
  gpio.Pin = BOARD_TOUCH_GT911_RST_PIN;
  HAL_GPIO_Init(BOARD_TOUCH_GT911_RST_PORT, &gpio);
  gpio.Pin = BOARD_TOUCH_GT911_INT_PIN;
  HAL_GPIO_Init(BOARD_TOUCH_GT911_INT_PORT, &gpio);
}

static void Touch_I2C_Init(void)
{
  s_touch_i2c.Instance = I2C1;
  s_touch_i2c.Init.ClockSpeed = 400000U;
  s_touch_i2c.Init.DutyCycle = I2C_DUTYCYCLE_2;
  s_touch_i2c.Init.OwnAddress1 = 0U;
  s_touch_i2c.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
  s_touch_i2c.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
  s_touch_i2c.Init.OwnAddress2 = 0U;
  s_touch_i2c.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
  s_touch_i2c.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;
  (void)HAL_I2C_Init(&s_touch_i2c);
}

/* GT911 通过复位时 INT 的电平选择 I2C 地址：INT 低电平时为 0x5D，高电平时为 0x14 */
static void Touch_Reset(uint8_t int_level_high)
{
  HAL_GPIO_WritePin(BOARD_TOUCH_GT911_INT_PORT, BOARD_TOUCH_GT911_INT_PIN, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(BOARD_TOUCH_GT911_RST_PORT, BOARD_TOUCH_GT911_RST_PIN, GPIO_PIN_RESET);
  HAL_Delay(10U);
  HAL_GPIO_WritePin(BOARD_TOUCH_GT911_INT_PORT, BOARD_TOUCH_GT911_INT_PIN,
                    int_level_high ? GPIO_PIN_SET : GPIO_PIN_RESET);
  HAL_Delay(2U);
  HAL_GPIO_WritePin(BOARD_TOUCH_GT911_RST_PORT, BOARD_TOUCH_GT911_RST_PIN, GPIO_PIN_SET);
  HAL_Delay(10U);

  /* 复位结束后 INT 交给 GT911 输出中断，切回浮空输入 */
  GPIO_InitTypeDef gpio = {0};
  gpio.Pin = BOARD_TOUCH_GT911_INT_PIN;
  gpio.Mode = GPIO_MODE_INPUT;
  gpio.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(BOARD_TOUCH_GT911_INT_PORT, &gpio);
  HAL_Delay(50U);
}

static uint8_t Touch_ReadRegs(uint16_t reg, uint8_t *buf, uint16_t len)
{
  return (HAL_I2C_Mem_Read(&s_touch_i2c, (uint16_t)(s_touch_addr << 1U), reg,
                           I2C_MEMADD_SIZE_16BIT, buf, len, 20U) == HAL_OK)
             ? 0U
             : 1U;
}

static uint8_t Touch_WriteReg(uint16_t reg, uint8_t value)
{
  return (HAL_I2C_Mem_Write(&s_touch_i2c, (uint16_t)(s_touch_addr << 1U), reg,
                            I2C_MEMADD_SIZE_16BIT, &value, 1U, 20U) == HAL_OK)
             ? 0U
             : 1U;
}

uint8_t Board_Touch_Init(void)
{
  s_touch_ready = 0U;
  Touch_GPIO_Init();
  Touch_I2C_Init();

  /* 先直接探测：GT911 上电后就会在默认地址应答，
   * 屏模块的 GT-RST 一般和 LCD-RST 并在起，板上的 PC2 到不了模块。 */
  if (HAL_I2C_IsDeviceReady(&s_touch_i2c, (uint16_t)(GT911_ADDR_1 << 1U), 3U, 10U) == HAL_OK)
  {
    s_touch_addr = GT911_ADDR_1;
    s_touch_ready = 1U;
    return 0U;
  }
  if (HAL_I2C_IsDeviceReady(&s_touch_i2c, (uint16_t)(GT911_ADDR_2 << 1U), 3U, 10U) == HAL_OK)
  {
    s_touch_addr = GT911_ADDR_2;
    s_touch_ready = 1U;
    return 0U;
  }

  /* 再走一次复位流程：用 INT 电平选地址 */
  Touch_Reset(1U);
  if (HAL_I2C_IsDeviceReady(&s_touch_i2c, (uint16_t)(GT911_ADDR_2 << 1U), 3U, 10U) == HAL_OK)
  {
    s_touch_addr = GT911_ADDR_2;
    s_touch_ready = 1U;
    return 0U;
  }

  Touch_Reset(0U);
  if (HAL_I2C_IsDeviceReady(&s_touch_i2c, (uint16_t)(GT911_ADDR_1 << 1U), 3U, 10U) == HAL_OK)
  {
    s_touch_addr = GT911_ADDR_1;
    s_touch_ready = 1U;
    return 0U;
  }

  return 1U;
}

uint8_t Board_Touch_ScanBus(uint8_t *found, uint8_t max)
{
  uint8_t count = 0U;
  uint8_t addr;

  for (addr = 0x08U; addr < 0x78U; addr++)
  {
    if (HAL_I2C_IsDeviceReady(&s_touch_i2c, (uint16_t)(addr << 1U), 2U, 5U) == HAL_OK)
    {
      if (count < max)
      {
        found[count] = addr;
      }
      count++;
    }
  }

  return count;
}

void Board_Touch_CheckWiring(uint8_t *scl_high, uint8_t *sda_high)
{
  GPIO_InitTypeDef gpio = {0};

  /* 内部下拉约 40k，外部上拉一般是 4.7k~10k。
   * 线接着模块时外部上拉占优，读到 1；线悬空则被内部下拉拉到 0。 */
  gpio.Pin = BOARD_TOUCH_GT911_SCL_PIN | BOARD_TOUCH_GT911_SDA_PIN;
  gpio.Mode = GPIO_MODE_INPUT;
  gpio.Pull = GPIO_PULLDOWN;
  gpio.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(BOARD_TOUCH_GT911_I2C_PORT, &gpio);
  HAL_Delay(5U);

  *scl_high = (HAL_GPIO_ReadPin(BOARD_TOUCH_GT911_I2C_PORT, BOARD_TOUCH_GT911_SCL_PIN) == GPIO_PIN_SET) ? 1U : 0U;
  *sda_high = (HAL_GPIO_ReadPin(BOARD_TOUCH_GT911_I2C_PORT, BOARD_TOUCH_GT911_SDA_PIN) == GPIO_PIN_SET) ? 1U : 0U;

  /* 恢复成 I2C 复用开漏 */
  gpio.Mode = GPIO_MODE_AF_OD;
  gpio.Pull = GPIO_PULLUP;
  gpio.Speed = GPIO_SPEED_FREQ_HIGH;
  HAL_GPIO_Init(BOARD_TOUCH_GT911_I2C_PORT, &gpio);
}

uint8_t Board_Touch_IsReady(void)
{
  return s_touch_ready;
}

uint8_t Board_Touch_Read(uint16_t *x, uint16_t *y){
  uint8_t status = 0U;
  uint8_t points;

  if (s_touch_ready == 0U)
  {
    return 0U;
  }

  if (Touch_ReadRegs(GT911_REG_STATUS, &status, 1U) != 0U)
  {
    return 0U;
  }

  if ((status & 0x80U) == 0U)
  {
    return 0U;
  }

  points = (uint8_t)(status & 0x0FU);
  if (points > 0U)
  {
    uint8_t point[8] = {0U};
    if (Touch_ReadRegs(GT911_REG_POINT1, point, sizeof(point)) == 0U)
    {
      *x = (uint16_t)((uint16_t)point[2] | ((uint16_t)point[3] << 8U));
      *y = (uint16_t)((uint16_t)point[4] | ((uint16_t)point[5] << 8U));
      (void)Touch_WriteReg(GT911_REG_STATUS, 0x00U);
      return 1U;
    }
    return 0U;
  }

  /* 没有触摸点也要清状态，否则不会再产生中断 */
  (void)Touch_WriteReg(GT911_REG_STATUS, 0x00U);
  return 0U;
}

#include "board_w5500.h"
#include "board_spi.h"

/*
 * W5500 的 SPI 帧：地址高字节 + 地址低字节 + 控制字节 + 数据...
 *   控制字节 = BSB[7:3] | RWB[2] | OM[1:0]
 *     BSB = 0x00 常用寄存器块；RWB 0=读 1=写；OM 00=可变长度数据模式
 * 读操作必须再发一个哑字节把数据"顶"出来，数据落在第 4 个字节上。
 *
 * 旧代码读只发 3 字节、写把数据放到了控制字节的位置（控制字节还是 0x00 = 读），
 * 所以 VERSIONR 永远读回 0x00，写寄存器等于没写。
 */

#define BOARD_W5500_CTRL_READ   0x00U
#define BOARD_W5500_CTRL_WRITE  0x04U

void Board_W5500_Init(void)
{
  Board_SPI2_Init();

  HAL_GPIO_WritePin(BOARD_W5500_RST_GPIO_PORT, BOARD_W5500_RST_PIN, GPIO_PIN_RESET);
  HAL_Delay(10U);
  HAL_GPIO_WritePin(BOARD_W5500_RST_GPIO_PORT, BOARD_W5500_RST_PIN, GPIO_PIN_SET);
  /* PLL 锁定 + 内部寄存器复位完成需要 1 ms 以上，留 20 ms 富余 */
  HAL_Delay(20U);
}

uint8_t Board_W5500_ReadRegBsb(uint8_t bsb, uint16_t address)
{
  uint8_t tx[4];
  uint8_t rx[4] = {0U, 0U, 0U, 0U};

  tx[0] = (uint8_t)(address >> 8);
  tx[1] = (uint8_t)(address & 0x00FFU);
  tx[2] = (uint8_t)((uint8_t)(bsb << 3) | BOARD_W5500_CTRL_READ);
  tx[3] = 0x00U;

  HAL_GPIO_WritePin(BOARD_W5500_CS_GPIO_PORT, BOARD_W5500_CS_PIN, GPIO_PIN_RESET);
  (void)HAL_SPI_TransmitReceive(&hspi2, tx, rx, sizeof(tx), 100U);
  HAL_GPIO_WritePin(BOARD_W5500_CS_GPIO_PORT, BOARD_W5500_CS_PIN, GPIO_PIN_SET);

  return rx[3];
}

void Board_W5500_WriteRegBsb(uint8_t bsb, uint16_t address, uint8_t value)
{
  uint8_t tx[4];

  tx[0] = (uint8_t)(address >> 8);
  tx[1] = (uint8_t)(address & 0x00FFU);
  tx[2] = (uint8_t)((uint8_t)(bsb << 3) | BOARD_W5500_CTRL_WRITE);
  tx[3] = value;

  HAL_GPIO_WritePin(BOARD_W5500_CS_GPIO_PORT, BOARD_W5500_CS_PIN, GPIO_PIN_RESET);
  (void)HAL_SPI_Transmit(&hspi2, tx, sizeof(tx), 100U);
  HAL_GPIO_WritePin(BOARD_W5500_CS_GPIO_PORT, BOARD_W5500_CS_PIN, GPIO_PIN_SET);
}

uint8_t Board_W5500_ReadReg(uint16_t address)
{
  return Board_W5500_ReadRegBsb(0x00U, address);
}

void Board_W5500_WriteReg(uint16_t address, uint8_t value)
{
  Board_W5500_WriteRegBsb(0x00U, address, value);
}

/* 换 SPI2 速率（0=18 MHz, 1=9 MHz, 2=4.5 MHz） */
static void W5500_SetSpeed(uint8_t level)
{
  static const uint32_t presc[3] = {SPI_BAUDRATEPRESCALER_4,
                                    SPI_BAUDRATEPRESCALER_8,
                                    SPI_BAUDRATEPRESCALER_16};

  hspi2.Init.BaudRatePrescaler = (level < 3U) ? presc[level] : SPI_BAUDRATEPRESCALER_4;
  (void)HAL_SPI_Init(&hspi2);
}

/* PB14(MISO) 临时改成带上/下拉的输入，看这条线到底被什么电平钉住 */
static uint8_t W5500_ProbeMiso(uint32_t pull)
{
  GPIO_InitTypeDef gpio = {0};

  gpio.Pin = GPIO_PIN_14;
  gpio.Mode = GPIO_MODE_INPUT;
  gpio.Pull = pull;
  HAL_GPIO_Init(GPIOB, &gpio);
  HAL_Delay(2U);

  return (HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_14) == GPIO_PIN_SET) ? 1U : 0U;
}

void Board_W5500_Diagnose(Board_W5500_Diag *out)
{
  if (out == 0)
  {
    return;
  }

  /* CS / RST 空闲电平：都应该是高 */
  out->cs_level = (HAL_GPIO_ReadPin(BOARD_W5500_CS_GPIO_PORT, BOARD_W5500_CS_PIN) == GPIO_PIN_SET) ? 1U : 0U;
  out->rst_level = (HAL_GPIO_ReadPin(BOARD_W5500_RST_GPIO_PORT, BOARD_W5500_RST_PIN) == GPIO_PIN_SET) ? 1U : 0U;

  /* MISO 空载电平：上拉应为 1；若仍为 0 说明线被拉死（芯片缺焊/短路/无供电） */
  out->miso_pullup = W5500_ProbeMiso(GPIO_PULLUP);
  out->miso_pulldown = W5500_ProbeMiso(GPIO_PULLDOWN);

  /* 恢复 MISO 为浮动输入 */
  {
    GPIO_InitTypeDef gpio = {0};
    gpio.Pin = GPIO_PIN_14;
    gpio.Mode = GPIO_MODE_INPUT;
    gpio.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(GPIOB, &gpio);
  }

  /* 三种速率各读一次版本号 */
  W5500_SetSpeed(0U);
  out->version_18m = Board_W5500_ReadReg(BOARD_W5500_REG_VERSION);
  W5500_SetSpeed(1U);
  out->version_9m = Board_W5500_ReadReg(BOARD_W5500_REG_VERSION);
  W5500_SetSpeed(2U);
  out->version_4500k = Board_W5500_ReadReg(BOARD_W5500_REG_VERSION);

  /* MOSI 通路：写一个无害寄存器（RTR 高字节 0x001E）再读回 */
  Board_W5500_WriteReg(0x001EU, 0xA5U);
  out->write_readback = Board_W5500_ReadReg(0x001EU);

  W5500_SetSpeed(1U);
}

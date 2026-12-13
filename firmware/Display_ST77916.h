#pragma once
#include "Touch_CST816.h"

#define LCD_Backlight_PIN   5
#define PWM_Channel     1       // PWM Channel   
#define Frequency       20000   // PWM frequencyconst        
#define Resolution      10       // PWM resolution ratio     MAX:13
#define Dutyfactor      500     // PWM Dutyfactor      
#define Backlight_MAX   100

#define EXAMPLE_LCD_WIDTH                   (360)
#define EXAMPLE_LCD_HEIGHT                  (360)
#define EXAMPLE_LCD_COLOR_BITS              (16)

#define ESP_PANEL_HOST_SPI_ID_DEFAULT       (SPI2_HOST)
#define ESP_PANEL_LCD_SPI_MODE              (0)                   // 0/1/2/3, typically set to 0
#define ESP_PANEL_LCD_SPI_CLK_HZ            (80 * 1000 * 1000)    // Should be an integer divisor of 80M, typically set to 40M
#define ESP_PANEL_LCD_SPI_TRANS_QUEUE_SZ    (1)                   // 1 = 每次 tx_color 先回收上一次
#define ESP_PANEL_LCD_SPI_CMD_BITS          (32)                  // Typically set to 32
#define ESP_PANEL_LCD_SPI_PARAM_BITS        (8)                   // Typically set to 8

#define ESP_PANEL_LCD_SPI_IO_TE             (18)
#define ESP_PANEL_LCD_SPI_IO_SCK            (40)
#define ESP_PANEL_LCD_SPI_IO_DATA0          (46)
#define ESP_PANEL_LCD_SPI_IO_DATA1          (45)
#define ESP_PANEL_LCD_SPI_IO_DATA2          (42)
#define ESP_PANEL_LCD_SPI_IO_DATA3          (41)
#define ESP_PANEL_LCD_SPI_IO_CS             (21)
#define EXAMPLE_LCD_PIN_NUM_RST             (3)  

#define EXAMPLE_LCD_BK_LIGHT_ON_LEVEL       (1)
#define EXAMPLE_LCD_BK_LIGHT_OFF_LEVEL !EXAMPLE_LCD_BK_LIGHT_ON_LEVEL

// v3.11：这个值同时决定 spi_bus 描述符池大小 = ceil(值 / 4092)，是关键参数。
// 故障链（"多条横线" 的真因）：
//   ① 原来 2048 → 描述符池只有 1 个；一块 45 行(32400B) 要分 16 段，每段要 1 个描述符，
//      第 2 段就取不到 → spi_device_queue_trans 返回 ESP_ERR_NO_MEM；
//   ② tx_color 里 num_trans_inflight 要涨到 trans_queue_depth(10) 才回收，可描述符只有
//      1~8 个，**等不到 10 就已经没描述符了** → 每块只有第 1 段出去，屏幕每 45 行只剩
//      最上面几行是新的（画面静止看不出来，一重绘就是横带）；
//   ③ 中途失败的那块不触发 en_trans_done_cb → 等待超时，下一块继续踩。
// 现在整屏一次发：259200B = 64 个描述符，队列深度 1（每次 tx_color 先回收上一次），
// 一帧只有 1 次 CASET/RASET + 1 个事务，把原来 36 块 × ~1ms 的固定开销压掉。
#define ESP_PANEL_HOST_SPI_MAX_TRANSFER_SIZE   (EXAMPLE_LCD_WIDTH * EXAMPLE_LCD_HEIGHT * 2)

extern uint8_t LCD_Backlight;

void ST77916_Init();

void LCD_Init();
void LCD_addWindow(uint16_t Xstart, uint16_t Ystart, uint16_t Xend, uint16_t Yend,uint16_t* color);

// backlight
void Backlight_Init();
void Set_Backlight(uint8_t Light);  
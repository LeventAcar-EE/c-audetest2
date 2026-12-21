/**
 * @file    can_test.c
 * @brief   EN BASIT CAN TESTI (Kit4). Kesme kullanmaz, filtre her seyi kabul eder.
 *
 *  - Her 100 ms'de ID 0x124 ile 8 byte gonderir (byte 0 = sayac).
 *  - Hattan gelen HER frame'i sayar (Kit2 testi 0x123 gonderir).
 *  - Sayaclari LCD'ye de yazar (LD2 = PA5 burada TFT SCK oldugu icin LED kullanilmaz).
 *
 *  Live Expressions'a ekle:
 *    t_tx_ok, t_tx_fail, t_rx_count, t_rx_id, t_rx_data, t_esr
 *
 *  Kullanim: main.c -> CAN_TEST_MODE 1 yap. Test bitince 0 yap.
 */
#include "can_test.h"
#include "main.h"
#include "st7735.h"
#include <stdio.h>

#define TEST_TX_ID      0x124U
#define TEST_PERIOD_MS  100U

volatile uint32_t t_tx_ok    = 0U;   /* ACK alip giden frame       */
volatile uint32_t t_tx_fail  = 0U;   /* ACK alamayan / hatali      */
volatile uint32_t t_rx_count = 0U;   /* alinan frame sayisi        */
volatile uint32_t t_rx_id    = 0U;   /* son alinan ID              */
volatile uint8_t  t_rx_data[8];      /* son alinan veri            */
volatile uint32_t t_esr      = 0U;   /* hata register'i (0 = iyi)  */

void CanTest_Run(CAN_HandleTypeDef *hcan)
{
  /* Filtre: maske 0 -> her ID kabul */
  CAN_FilterTypeDef f = {0};
  f.FilterBank           = 0;
  f.FilterMode           = CAN_FILTERMODE_IDMASK;
  f.FilterScale          = CAN_FILTERSCALE_32BIT;
  f.FilterFIFOAssignment = CAN_RX_FIFO0;
  f.FilterActivation     = ENABLE;
  f.SlaveStartFilterBank = 14;
  if (HAL_CAN_ConfigFilter(hcan, &f) != HAL_OK) { Error_Handler(); }
  if (HAL_CAN_Start(hcan) != HAL_OK)            { Error_Handler(); }

  uint32_t last = HAL_GetTick();
  uint32_t last_lcd = 0U;
  uint8_t  cnt  = 0U;

  ST7735_Init();
  ST7735_Draw_Rect(ST7735_BLACK, 0, ST7735_WIDTH - 1, 0, ST7735_HEIGHT - 1);
  ST7735_DrawString(4, 4, "CAN TEST", ST7735_WHITE, ST7735_BLACK, 2);

  while (1)
  {
    /* 1) Gelen frame'leri oku (polling) */
    while (HAL_CAN_GetRxFifoFillLevel(hcan, CAN_RX_FIFO0) > 0U) {
      CAN_RxHeaderTypeDef rh;
      uint8_t d[8] = {0};
      if (HAL_CAN_GetRxMessage(hcan, CAN_RX_FIFO0, &rh, d) == HAL_OK) {
        t_rx_id = (rh.IDE == CAN_ID_STD) ? rh.StdId : rh.ExtId;
        for (uint8_t i = 0U; i < 8U; i++) { t_rx_data[i] = d[i]; }
        t_rx_count++;
      }
    }

    /* 2) Onceki gonderimin sonucunu kontrol et (mailbox 0..2) */
    uint32_t tsr = hcan->Instance->TSR;
    if (tsr & CAN_TSR_RQCP0) { if (tsr & CAN_TSR_TXOK0) { t_tx_ok++; } else { t_tx_fail++; } hcan->Instance->TSR = CAN_TSR_RQCP0; }
    if (tsr & CAN_TSR_RQCP1) { if (tsr & CAN_TSR_TXOK1) { t_tx_ok++; } else { t_tx_fail++; } hcan->Instance->TSR = CAN_TSR_RQCP1; }
    if (tsr & CAN_TSR_RQCP2) { if (tsr & CAN_TSR_TXOK2) { t_tx_ok++; } else { t_tx_fail++; } hcan->Instance->TSR = CAN_TSR_RQCP2; }

    t_esr = hcan->Instance->ESR;

    /* 3) Her 100 ms'de bir frame gonder */
    if ((HAL_GetTick() - last) >= TEST_PERIOD_MS) {
      last = HAL_GetTick();
      CAN_TxHeaderTypeDef th = {0};
      th.StdId = TEST_TX_ID;
      th.IDE   = CAN_ID_STD;
      th.RTR   = CAN_RTR_DATA;
      th.DLC   = 8U;
      uint8_t d[8] = {cnt++, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77};
      uint32_t mb;
      if (HAL_CAN_GetTxMailboxesFreeLevel(hcan) > 0U) {
        (void)HAL_CAN_AddTxMessage(hcan, &th, d, &mb);
      }
    }

    /* 4) LCD (200 ms) */
    if ((HAL_GetTick() - last_lcd) >= 200U) {
      last_lcd = HAL_GetTick();
      char buf[24];
      snprintf(buf, sizeof(buf), "RX:%-6lu", (unsigned long)t_rx_count);
      ST7735_DrawString(4, 30, buf, ST7735_GREEN, ST7735_BLACK, 2);
      snprintf(buf, sizeof(buf), "ID:%03lX D0:%3u ", (unsigned long)t_rx_id, (unsigned)t_rx_data[0]);
      ST7735_DrawString(4, 55, buf, ST7735_WHITE, ST7735_BLACK, 1);
      snprintf(buf, sizeof(buf), "TXok:%-5lu bad:%-5lu", (unsigned long)(t_tx_ok % 100000U), (unsigned long)(t_tx_fail % 100000U));
      ST7735_DrawString(4, 70, buf, ST7735_WHITE, ST7735_BLACK, 1);
      snprintf(buf, sizeof(buf), "ESR:%08lX", (unsigned long)t_esr);
      ST7735_DrawString(4, 85, buf, (t_esr == 0U) ? ST7735_GREEN : ST7735_YELLOW, ST7735_BLACK, 1);
    }
  }
}

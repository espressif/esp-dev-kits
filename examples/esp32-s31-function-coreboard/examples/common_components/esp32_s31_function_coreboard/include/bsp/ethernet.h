/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief ESP32-S31-Function-CoreBoard BSP Ethernet interface
 *
 * The board integrates a Motorcomm YT8531 Gigabit PHY connected to the
 * ESP32-S31 internal EMAC over RGMII. This header exposes the board specific
 * pin mapping and a one-call driver bring-up helper.
 */

#pragma once

#include "driver/gpio.h"
#include "esp_eth_driver.h"

#ifdef __cplusplus
extern "C" {
#endif

/** @defgroup ethernet Ethernet
 *  @brief YT8531 (RGMII) Ethernet BSP API
 *  @{
 */

/**************************************************************************************************
 * Ethernet (YT8531, RGMII)
 **************************************************************************************************/

#define BSP_ETH_MDC_GPIO              (GPIO_NUM_5)   /*!< SMI management clock */
#define BSP_ETH_MDIO_GPIO             (GPIO_NUM_6)   /*!< SMI management data */
#define BSP_ETH_PHY_RST_GPIO          (GPIO_NUM_7)   /*!< PHY hardware reset */
#define BSP_ETH_PHY_ADDR              (-1)           /*!< Auto-detect PHY address */
#define BSP_ETH_AUTONEGO_TIMEOUT_MS   (1000)
#define BSP_ETH_CHECK_LINK_PERIOD_MS  (100)

/**
 * @brief Create and install the on-board Ethernet driver (YT8531 over internal EMAC).
 *
 * This installs the MAC/PHY, performs YT8531 specific RGMII delay tuning, but does
 * NOT start the driver. The caller is responsible for registering event handlers,
 * attaching a netif (if Layer 3 is needed) and calling esp_eth_start().
 *
 * @param[out] ret_handle Returned Ethernet driver handle.
 *
 * @return
 *      - ESP_OK on success
 *      - ESP_ERR_INVALID_ARG if ret_handle is NULL
 *      - other ESP-IDF error codes on failure
 */
esp_err_t bsp_ethernet_init(esp_eth_handle_t *ret_handle);

/**
 * @brief Uninstall a stopped driver created by bsp_ethernet_init() and release its PHY and MAC.
 */
esp_err_t bsp_ethernet_deinit(esp_eth_handle_t eth_handle);

/** @} */

#ifdef __cplusplus
}
#endif

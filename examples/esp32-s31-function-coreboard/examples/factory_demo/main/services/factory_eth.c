/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 */

#include "factory_eth.h"

#include "bsp/ethernet.h"
#include "esp_check.h"
#include "esp_eth.h"
#include "esp_event.h"
#include "esp_log.h"

static const char *TAG = "factory_eth";

static esp_eth_handle_t s_eth_handle;
static factory_eth_link_cb_t s_link_cb;

static int eth_speed_to_mbps(eth_speed_t speed)
{
    switch (speed) {
    case ETH_SPEED_10M:
        return 10;
    case ETH_SPEED_100M:
        return 100;
    case ETH_SPEED_1000M:
        return 1000;
    default:
        return 0;
    }
}

static void notify_link_state(bool connected)
{
    if (s_link_cb) {
        s_link_cb(connected);
    }
}

static void factory_eth_event_handler(void *arg, esp_event_base_t event_base,
                                      int32_t event_id, void *event_data)
{
    (void)arg;
    (void)event_base;

    esp_eth_handle_t eth_handle = *(esp_eth_handle_t *)event_data;
    if (eth_handle != s_eth_handle) {
        return;
    }

    switch (event_id) {
    case ETHERNET_EVENT_CONNECTED: {
        notify_link_state(true);
        uint8_t mac_addr[6];
        eth_speed_t speed;
        eth_duplex_t duplex;
        if (esp_eth_ioctl(eth_handle, ETH_CMD_G_MAC_ADDR, mac_addr) != ESP_OK ||
                esp_eth_ioctl(eth_handle, ETH_CMD_G_SPEED, &speed) != ESP_OK ||
                esp_eth_ioctl(eth_handle, ETH_CMD_G_DUPLEX_MODE, &duplex) != ESP_OK) {
            ESP_LOGW(TAG, "Ethernet Link Up (link details unavailable)");
            break;
        }
        ESP_LOGI(TAG, "Ethernet Link Up (MAC %02x:%02x:%02x:%02x:%02x:%02x, %d Mbps %s-duplex)",
                 mac_addr[0], mac_addr[1], mac_addr[2], mac_addr[3], mac_addr[4], mac_addr[5],
                 eth_speed_to_mbps(speed),
                 duplex == ETH_DUPLEX_HALF ? "half" : "full");
        break;
    }
    case ETHERNET_EVENT_DISCONNECTED:
        notify_link_state(false);
        ESP_LOGI(TAG, "Ethernet Link Down");
        break;
    case ETHERNET_EVENT_START:
        ESP_LOGI(TAG, "Ethernet Started");
        break;
    case ETHERNET_EVENT_STOP:
        notify_link_state(false);
        ESP_LOGI(TAG, "Ethernet Stopped");
        break;
    default:
        break;
    }
}

esp_err_t factory_eth_start(factory_eth_link_cb_t on_link_change)
{
    s_link_cb = on_link_change;

    esp_err_t ret = esp_event_loop_create_default();
    if (ret != ESP_OK && ret != ESP_ERR_INVALID_STATE) {
        ESP_LOGE(TAG, "create default event loop failed (%s)", esp_err_to_name(ret));
        return ret;
    }

    ESP_RETURN_ON_ERROR(bsp_ethernet_init(&s_eth_handle), TAG, "BSP Ethernet init failed");

    ESP_GOTO_ON_ERROR(esp_event_handler_register(ETH_EVENT, ESP_EVENT_ANY_ID, factory_eth_event_handler, NULL),
                      err_driver, TAG, "register Ethernet event handler failed");
    ESP_GOTO_ON_ERROR(esp_eth_start(s_eth_handle), err_start, TAG, "start Ethernet driver failed");

    ESP_LOGI(TAG, "Ethernet cable monitor ready");
    return ESP_OK;

err_start:
    esp_event_handler_unregister(ETH_EVENT, ESP_EVENT_ANY_ID, factory_eth_event_handler);
    esp_eth_stop(s_eth_handle);
    notify_link_state(false);
err_driver:
    bsp_ethernet_deinit(s_eth_handle);
    s_eth_handle = NULL;
    return ret;
}

/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "bsp/ethernet.h"
#include "esp_check.h"
#include "esp_eth.h"
#include "esp_log.h"

#define YT8531_REG_EXT_ADDR          (0x1E)
#define YT8531_REG_EXT_DATA          (0x1F)
#define YT8531_EXT_CHIP_CONFIG       (0xA001)
#define YT8531_CHIP_CFG_RGMII_CLK_EN BIT(8)
#define YT8531_EXT_RGMII_CONFIG1     (0xA003)
#define YT8531_RGMII_DELAY_MASK      (0x00FFU)
#define YT8531_RGMII_RX_TX_DELAY     ((13U << 4) | 13U)

static const char *TAG = "bsp_eth";

static esp_err_t yt8531_read_ext_reg(esp_eth_handle_t eth_handle, uint16_t ext_addr, uint32_t *val)
{
    uint32_t addr = ext_addr;
    esp_eth_phy_reg_rw_data_t phy_reg = {
        .reg_addr = YT8531_REG_EXT_ADDR,
        .reg_value_p = &addr,
    };
    ESP_RETURN_ON_ERROR(esp_eth_ioctl(eth_handle, ETH_CMD_WRITE_PHY_REG, &phy_reg),
                        TAG, "select YT8531 ext reg 0x%04x failed", ext_addr);

    phy_reg.reg_addr = YT8531_REG_EXT_DATA;
    phy_reg.reg_value_p = val;
    return esp_eth_ioctl(eth_handle, ETH_CMD_READ_PHY_REG, &phy_reg);
}

static esp_err_t yt8531_write_ext_reg(esp_eth_handle_t eth_handle, uint16_t ext_addr, uint32_t val)
{
    uint32_t addr = ext_addr;
    esp_eth_phy_reg_rw_data_t phy_reg = {
        .reg_addr = YT8531_REG_EXT_ADDR,
        .reg_value_p = &addr,
    };
    ESP_RETURN_ON_ERROR(esp_eth_ioctl(eth_handle, ETH_CMD_WRITE_PHY_REG, &phy_reg),
                        TAG, "select YT8531 ext reg 0x%04x failed", ext_addr);

    phy_reg.reg_addr = YT8531_REG_EXT_DATA;
    phy_reg.reg_value_p = &val;
    return esp_eth_ioctl(eth_handle, ETH_CMD_WRITE_PHY_REG, &phy_reg);
}

/*
 * YT8531 requires vendor-specific extended register writes to enable RGMII
 * clocking and RX/TX timing delays validated for Function-CoreBoard.
 */
static esp_err_t bsp_eth_phy_yt8531_tune(esp_eth_handle_t eth_handle)
{
    bool auto_nego_en = true;
    ESP_RETURN_ON_ERROR(esp_eth_ioctl(eth_handle, ETH_CMD_S_AUTONEGO, &auto_nego_en),
                        TAG, "enable auto-negotiation failed");

    uint32_t reg_val = 0;
    ESP_RETURN_ON_ERROR(yt8531_read_ext_reg(eth_handle, YT8531_EXT_CHIP_CONFIG, &reg_val),
                        TAG, "read YT8531 chip config failed");
    reg_val |= YT8531_CHIP_CFG_RGMII_CLK_EN;
    ESP_RETURN_ON_ERROR(yt8531_write_ext_reg(eth_handle, YT8531_EXT_CHIP_CONFIG, reg_val),
                        TAG, "write YT8531 chip config failed");

    ESP_RETURN_ON_ERROR(yt8531_read_ext_reg(eth_handle, YT8531_EXT_RGMII_CONFIG1, &reg_val),
                        TAG, "read YT8531 RGMII config failed");
    reg_val = (reg_val & ~YT8531_RGMII_DELAY_MASK) | YT8531_RGMII_RX_TX_DELAY;
    ESP_RETURN_ON_ERROR(yt8531_write_ext_reg(eth_handle, YT8531_EXT_RGMII_CONFIG1, reg_val),
                        TAG, "write YT8531 RGMII config failed");

    ESP_LOGI(TAG, "YT8531 PHY RGMII delays configured");
    return ESP_OK;
}

esp_err_t bsp_ethernet_init(esp_eth_handle_t *ret_handle)
{
    ESP_RETURN_ON_FALSE(ret_handle, ESP_ERR_INVALID_ARG, TAG, "invalid Ethernet output handle");

    eth_mac_config_t mac_cfg = ETH_MAC_DEFAULT_CONFIG();
    eth_phy_config_t phy_cfg = ETH_PHY_DEFAULT_CONFIG();
    phy_cfg.phy_addr = BSP_ETH_PHY_ADDR;
    phy_cfg.reset_gpio_num = BSP_ETH_PHY_RST_GPIO;
    phy_cfg.autonego_timeout_ms = BSP_ETH_AUTONEGO_TIMEOUT_MS;

    eth_esp32_emac_config_t emac_cfg = ETH_ESP32_EMAC_DEFAULT_CONFIG();
    emac_cfg.smi_gpio.mdc_num = BSP_ETH_MDC_GPIO;
    emac_cfg.smi_gpio.mdio_num = BSP_ETH_MDIO_GPIO;

    esp_eth_mac_t *mac = esp_eth_mac_new_esp32(&emac_cfg, &mac_cfg);
    ESP_RETURN_ON_FALSE(mac, ESP_FAIL, TAG, "create Ethernet MAC failed");

    esp_eth_phy_t *phy = esp_eth_phy_new_generic(&phy_cfg);
    if (!phy) {
        mac->del(mac);
        ESP_LOGE(TAG, "create Ethernet PHY failed");
        return ESP_FAIL;
    }

    esp_eth_config_t eth_cfg = ETH_DEFAULT_CONFIG(mac, phy);
    eth_cfg.check_link_period_ms = BSP_ETH_CHECK_LINK_PERIOD_MS;

    esp_eth_handle_t eth_handle = NULL;
    esp_err_t ret = esp_eth_driver_install(&eth_cfg, &eth_handle);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Ethernet driver install failed (%s)", esp_err_to_name(ret));
        phy->del(phy);
        mac->del(mac);
        return ret;
    }

    ret = bsp_eth_phy_yt8531_tune(eth_handle);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Ethernet PHY tuning failed (%s)", esp_err_to_name(ret));
        bsp_ethernet_deinit(eth_handle);
        return ret;
    }

    *ret_handle = eth_handle;
    ESP_LOGI(TAG, "Ethernet initialized (YT8531, MDC=%d MDIO=%d RST=%d)",
             BSP_ETH_MDC_GPIO, BSP_ETH_MDIO_GPIO, BSP_ETH_PHY_RST_GPIO);
    return ESP_OK;
}

esp_err_t bsp_ethernet_deinit(esp_eth_handle_t eth_handle)
{
    esp_eth_phy_t *phy;
    esp_eth_mac_t *mac;
    ESP_RETURN_ON_ERROR(esp_eth_get_phy_instance(eth_handle, &phy), TAG, "get PHY failed");
    ESP_RETURN_ON_ERROR(esp_eth_get_mac_instance(eth_handle, &mac), TAG, "get MAC failed");
    ESP_RETURN_ON_ERROR(esp_eth_driver_uninstall(eth_handle), TAG, "uninstall Ethernet failed");
    esp_err_t phy_ret = phy->del(phy);
    esp_err_t mac_ret = mac->del(mac);
    return phy_ret != ESP_OK ? phy_ret : mac_ret;
}

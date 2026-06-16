/**
 * \file main.c
 * \brief Main file for the controller project
 * \author Toon Van Eyck
 */

#include "controller_ota.h"
#include "driver/gpio.h"
#include "driver/usb_serial_jtag.h"
#include "driver/usb_serial_jtag_vfs.h"
#include "esp_app_desc.h"
#include "esp_check.h"
#include "esp_log.h"
#include "esp_vfs_dev.h"
#include "freertos/FreeRTOS.h"
#include "module_api.h"
#include "networking.h"
#include "openflap_display.h"
#include "openflap_module.h"
#include "openflap_property_handlers.h"
#include "utils.h"
#include "webserver.h"

#include <regex.h>
#include <stdio.h>
#include <string.h>

#define TAG "MAIN"

#define STARTUP_ERROR_CHECK

void app_main(void)

{
    esp_err_t ret = ESP_OK; /* Set by ESP_GOTO_ON_ERROR macro. */

    usb_serial_jtag_driver_config_t cfg = USB_SERIAL_JTAG_DRIVER_CONFIG_DEFAULT();
    ESP_GOTO_ON_ERROR(usb_serial_jtag_driver_install(&cfg), verify_firmware, TAG, "Failed to setup console over usb");

    const esp_app_desc_t app_desc = *esp_app_get_description();
    ESP_LOGI(TAG, "Starting OpenFlap controller: %s", app_desc.version);

    /* Connect to a network. */
    networking_config_t network_config = NETWORKING_DEFAULT_CONFIG;
    ESP_GOTO_ON_ERROR(networking_setup(&network_config), verify_firmware, TAG, "Failed to setup networking");
    networking_wait_for_connection(10000);
    ESP_LOGI(TAG, "Connected to network!");

    of_property_handlers_init();

    /* Initialize the OpenFlap display. */
    of_display_t display;
    ESP_GOTO_ON_ERROR(of_display_init(&display), verify_firmware, TAG, "Failed to initialize OpenFlap display");
    ESP_LOGI(TAG, "Display initialized!");

    /* Start the web server. */
    webserver_ctx_t webserver_ctx;
    ESP_GOTO_ON_ERROR(webserver_init(&webserver_ctx), verify_firmware, TAG, "Failed to start web server");
    ESP_LOGI(TAG, "Webserver started!");

    /* Initialize http module api. */
    ESP_GOTO_ON_ERROR(module_api_init(&webserver_ctx, &display), verify_firmware, TAG,
                      "Failed to initialize module api");
    ESP_LOGI(TAG, "Module api endpoint started!");

    /* Initialize controller OTA. */
    controller_ota_ctx_t controller_ota_ctx;
    ESP_GOTO_ON_ERROR(controller_ota_init(&controller_ota_ctx, &webserver_ctx), verify_firmware, TAG,
                      "Failed to initialize controller OTA");
    ESP_LOGI(TAG, "Controller OTA endpoint started!");

    // esp_log_level_set("*", ESP_LOG_WARN);

verify_firmware:
    /* Verify the firmware. */
    bool startup_success = (ret == ESP_OK);
    ESP_ERROR_CHECK(controller_ota_verify_firmware(startup_success));

    while (1) {
        vTaskDelay(portMAX_DELAY);
    }
}
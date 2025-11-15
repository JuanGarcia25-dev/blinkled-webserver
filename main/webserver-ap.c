#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "esp_netif.h"
#include "esp_http_server.h"
#include "driver/gpio.h"

#define WIFI_SSID "ESP32_JAGP"
#define WIFI_PASS "12345678"
#define MAX_CLIENTS 4
#define BLINK_GPIO 2

static const char *TAG = "WebServer_AP";

static bool led_state = false;

// Maneja la página principal
esp_err_t root_get_handler(httpd_req_t *req)
{
    char resp[512];
    snprintf(resp, sizeof(resp),
        "<html>"
        "<head><title>ESP32 WebServer</title></head>"
        "<body>"
        "<h1>Control del LED</h1>"
        "<p>LED actualmente: %s</p>"
        "<form action=\"/toggle\" method=\"POST\">"
        "<input type=\"submit\" value=\"Prender/Apagar LED\">"
        "</form>"
        "</body></html>",
        led_state ? "ON" : "OFF"
    );

    httpd_resp_send(req, resp, HTTPD_RESP_USE_STRLEN);
    return ESP_OK;
}

// Maneja la acción de prender/apagar LED
esp_err_t toggle_post_handler(httpd_req_t *req)
{
    led_state = !led_state;
    gpio_set_level(BLINK_GPIO, led_state ? 1 : 0);

    httpd_resp_set_status(req, "303 See Other");
    httpd_resp_set_hdr(req, "Location", "/");
    httpd_resp_send(req, NULL, 0);
    return ESP_OK;
}

httpd_handle_t start_webserver(void)
{
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    httpd_handle_t server = NULL;

    ESP_LOGI(TAG, "Iniciando servidor HTTP...");

    if (httpd_start(&server, &config) == ESP_OK) {
        httpd_uri_t root = {
            .uri = "/",
            .method = HTTP_GET,
            .handler = root_get_handler,
            .user_ctx = NULL
        };
        httpd_register_uri_handler(server, &root);

        httpd_uri_t toggle = {
            .uri = "/toggle",
            .method = HTTP_POST,
            .handler = toggle_post_handler,
            .user_ctx = NULL
        };
        httpd_register_uri_handler(server, &toggle);

        ESP_LOGI(TAG, "Servidor web iniciado correctamente.");
    } else {
        ESP_LOGE(TAG, "Error al iniciar el servidor web.");
    }

    return server;
}

void wifi_init_softap(void)
{
    esp_netif_create_default_wifi_ap();
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    wifi_config_t wifi_config = {
        .ap = {
            .ssid = WIFI_SSID,
            .ssid_len = strlen(WIFI_SSID),
            .channel = 1,
            .password = WIFI_PASS,
            .max_connection = MAX_CLIENTS,
            .authmode = WIFI_AUTH_WPA_WPA2_PSK
        },
    };

    if (strlen(WIFI_PASS) == 0) {
        wifi_config.ap.authmode = WIFI_AUTH_OPEN;
    }

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &wifi_config));
    ESP_ERROR_CHECK(esp_wifi_start());

    ESP_LOGI(TAG, "Punto de acceso iniciado: SSID=%s, IP=192.168.4.1", WIFI_SSID);
}

void app_main(void)
{
    ESP_ERROR_CHECK(nvs_flash_init());
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());

    // Configura el pin del LED
    gpio_reset_pin(BLINK_GPIO);
    gpio_set_direction(BLINK_GPIO, GPIO_MODE_OUTPUT);
    gpio_set_level(BLINK_GPIO, 0);

    wifi_init_softap();
    start_webserver();

    while (true) {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

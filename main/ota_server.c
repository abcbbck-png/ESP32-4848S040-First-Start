/**
 * @file ota_server.c
 * @brief Web-based OTA update server
 */

#include "ota_server.h"

#include "esp_http_server.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <string.h>

static const char *TAG = "ota";

#define OTA_REBOOT_DELAY_MS 2000
#define OTA_UPLOAD_TOKEN "changeme"

static httpd_handle_t s_server = NULL;

static const char *s_ota_page =
    "<!DOCTYPE html><html><head><meta charset='utf-8'>"
    "<title>ESP32 OTA Update</title>"
    "<style>body{font-family:sans-serif;margin:40px;}button{padding:8px 16px;}</style>"
    "</head><body>"
    "<h2>Firmware Update</h2>"
    "<p>Select a .bin firmware file to upload.</p>"
    "<label>Token: <input type='password' id='token' placeholder='OTA token'></label><br/><br/>"
    "<input type='file' id='file' accept='.bin' />"
    "<button onclick='upload()'>Upload</button>"
    "<pre id='status'></pre>"
    "<script>\n"
    "async function upload(){\n"
    "  const file=document.getElementById('file').files[0];\n"
    "  const status=document.getElementById('status');\n"
    "  if(!file){status.textContent='Select a file first.';return;}\n"
    "  status.textContent='Uploading...';\n"
    "  const token=document.getElementById('token').value;\n"
    "  const resp=await fetch('/update',{method:'POST',body:file,headers:{'X-OTA-Token': token}});\n"
    "  status.textContent=await resp.text();\n"
    "}\n"
    "</script></body></html>";

static void ota_restart_task(void *arg)
{
    (void)arg;
    vTaskDelay(pdMS_TO_TICKS(OTA_REBOOT_DELAY_MS));
    esp_restart();
}

static bool ota_is_authorized(httpd_req_t *req)
{
    if (OTA_UPLOAD_TOKEN[0] == '\\0') {
        return true;
    }

    char token[64] = { 0 };
    if (httpd_req_get_hdr_value_str(req, "X-OTA-Token", token, sizeof(token)) == ESP_OK) {
        return strcmp(token, OTA_UPLOAD_TOKEN) == 0;
    }
    return false;
}

static esp_err_t ota_root_get_handler(httpd_req_t *req)
{
    httpd_resp_set_type(req, "text/html");
    return httpd_resp_send(req, s_ota_page, HTTPD_RESP_USE_STRLEN);
}

static esp_err_t ota_post_handler(httpd_req_t *req)
{
    if (!ota_is_authorized(req)) {
        httpd_resp_send_err(req, HTTPD_401_UNAUTHORIZED, "Unauthorized");
        return ESP_FAIL;
    }

    const esp_partition_t *update_partition = esp_ota_get_next_update_partition(NULL);
    if (!update_partition) {
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "No OTA partition");
        return ESP_FAIL;
    }
    if (req->content_len <= 0) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "No firmware data");
        return ESP_FAIL;
    }

    esp_ota_handle_t ota_handle = 0;
    esp_err_t err = esp_ota_begin(update_partition, OTA_SIZE_UNKNOWN, &ota_handle);
    if (err != ESP_OK) {
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "OTA begin failed");
        return err;
    }

    size_t remaining = (size_t)req->content_len;
    uint8_t buffer[1024];

    while (remaining > 0) {
        size_t to_read = remaining > sizeof(buffer) ? sizeof(buffer) : remaining;
        int recv_len = httpd_req_recv(req, (char *)buffer, (int)to_read);
        if (recv_len == HTTPD_SOCK_ERR_TIMEOUT) {
            continue;
        }
        if (recv_len <= 0) {
            err = ESP_FAIL;
            break;
        }

        err = esp_ota_write(ota_handle, buffer, recv_len);
        if (err != ESP_OK) {
            break;
        }
        remaining -= (size_t)recv_len;
    }

    if (err == ESP_OK) {
        err = esp_ota_end(ota_handle);
    }
    if (err == ESP_OK) {
        err = esp_ota_set_boot_partition(update_partition);
    }

    if (err != ESP_OK) {
        ESP_LOGE(TAG, "OTA failed: %s", esp_err_to_name(err));
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "OTA failed");
        return err;
    }

    httpd_resp_sendstr(req, "Update successful. Rebooting...");
    if (xTaskCreate(ota_restart_task, "ota_restart", 2048, NULL, 5, NULL) != pdPASS) {
        ESP_LOGW(TAG, "Failed to schedule reboot task");
    }
    return ESP_OK;
}

esp_err_t ota_server_start(void)
{
    if (s_server) {
        return ESP_OK;
    }

    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.max_uri_handlers = 4;

    esp_err_t err = httpd_start(&s_server, &config);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to start OTA server: %s", esp_err_to_name(err));
        return err;
    }

    httpd_uri_t root_uri = {
        .uri = "/",
        .method = HTTP_GET,
        .handler = ota_root_get_handler,
    };
    httpd_register_uri_handler(s_server, &root_uri);

    httpd_uri_t ota_uri = {
        .uri = "/update",
        .method = HTTP_POST,
        .handler = ota_post_handler,
    };
    httpd_register_uri_handler(s_server, &ota_uri);

    ESP_LOGI(TAG, "OTA server started");
    return ESP_OK;
}

void ota_server_stop(void)
{
    if (s_server) {
        httpd_stop(s_server);
        s_server = NULL;
        ESP_LOGI(TAG, "OTA server stopped");
    }
}

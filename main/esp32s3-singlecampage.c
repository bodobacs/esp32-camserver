#include <stdio.h>

#include "esp_http_server.h"

//for wifi
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "esp_camera.h"

//for sdmmc 1bit
#include "driver/sdmmc_host.h"
#include "driver/sdmmc_defs.h"
#include "sdmmc_cmd.h"
#include "esp_vfs_fat.h"

#if CONFIG_IDF_TARGET_ESP32

#define SDMMC_1BIT_CMD	15;
#define SDMMC_1BIT_CLK	14;
#define SDMMC_1BIT_D0	2;

#elif CONFIG_IDF_TARGET_ESP32S3

#define SDMMC_1BIT_CMD	38;
#define SDMMC_1BIT_CLK	39;
#define SDMMC_1BIT_D0	40;

#endif

sdmmc_card_t* card = NULL;

// ===========================
// Enter your WiFi credentials
// ===========================
const char *ssid = "CsincsiVar";
const char *password = "Csivi0r0kkel";

camera_fb_t *fb = NULL;

#if CONFIG_IDF_TARGET_ESP32
//checked for ESP32-CAM - OV2640
#define PWDN_GPIO_NUM	32 //ok
#define RESET_GPIO_NUM	-1 //ok
#define XCLK_GPIO_NUM	0 //ok
#define SIOD_GPIO_NUM	26 //ok
#define SIOC_GPIO_NUM	27 //ok
#define Y9_GPIO_NUM		35 //ok
#define Y8_GPIO_NUM		34 //ok
#define Y7_GPIO_NUM		39 //ok
#define Y6_GPIO_NUM		36 //ok
#define Y5_GPIO_NUM		21 //ok
#define Y4_GPIO_NUM		19 //ok
#define Y3_GPIO_NUM		18 //ok
#define Y2_GPIO_NUM		5 //ok
#define VSYNC_GPIO_NUM	25 //ok
#define HREF_GPIO_NUM	23 //ok
#define PCLK_GPIO_NUM	22 //ok

#elif CONFIG_IDF_TARGET_ESP32S3
// ESP32-S3 module with OV2640
#define PWDN_GPIO_NUM	-1
#define RESET_GPIO_NUM	-1
#define XCLK_GPIO_NUM	15
#define SIOD_GPIO_NUM	4
#define SIOC_GPIO_NUM	5
#define Y9_GPIO_NUM		16
#define Y8_GPIO_NUM		17
#define Y7_GPIO_NUM		18
#define Y6_GPIO_NUM		12
#define Y5_GPIO_NUM		10
#define Y4_GPIO_NUM		8
#define Y3_GPIO_NUM		9
#define Y2_GPIO_NUM		11
#define VSYNC_GPIO_NUM	6
#define HREF_GPIO_NUM	7
#define PCLK_GPIO_NUM	13

#endif

//for checking psram
#include "esp_heap_caps.h"
#include "esp_psram.h"
static const char *TAG_CAMERA = "camera";

void psram_available(void)
{

#if CONFIG_IDF_TARGET_ESP32

	ESP_LOGI(TAG_CAMERA, "Total HEAP size: %d, PSRAM size: %d",
		heap_caps_get_total_size(MALLOC_CAP_SPIRAM),
		heap_caps_get_free_size(MALLOC_CAP_SPIRAM));

#elif CONFIG_IDF_TARGET_ESP32S3

	ESP_LOGI(TAG_CAMERA, "Total HEAP size: %d, PSRAM size: %d",
		heap_caps_get_total_size(MALLOC_CAP_SPIRAM),
		heap_caps_get_free_size(MALLOC_CAP_SPIRAM));

#endif

}

bool init_camera(void)
{

  camera_config_t config;
  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer = LEDC_TIMER_0;
  config.pin_d0 = Y2_GPIO_NUM;
  config.pin_d1 = Y3_GPIO_NUM;
  config.pin_d2 = Y4_GPIO_NUM;
  config.pin_d3 = Y5_GPIO_NUM;
  config.pin_d4 = Y6_GPIO_NUM;
  config.pin_d5 = Y7_GPIO_NUM;
  config.pin_d6 = Y8_GPIO_NUM;
  config.pin_d7 = Y9_GPIO_NUM;
  config.pin_xclk = XCLK_GPIO_NUM;
  config.pin_pclk = PCLK_GPIO_NUM;
  config.pin_vsync = VSYNC_GPIO_NUM;
  config.pin_href = HREF_GPIO_NUM;
  config.pin_sccb_sda = SIOD_GPIO_NUM;
  config.pin_sccb_scl = SIOC_GPIO_NUM;
  config.pin_pwdn = PWDN_GPIO_NUM;
  config.pin_reset = RESET_GPIO_NUM;
  config.xclk_freq_hz = 10000000;
  config.frame_size = FRAMESIZE_UXGA;  // Reduced from UXGA for better performance
  config.pixel_format = PIXFORMAT_JPEG;
  config.grab_mode = CAMERA_GRAB_LATEST;
  config.fb_location = CAMERA_FB_IN_PSRAM;
  config.jpeg_quality = 12;  // Better quality (lower number = higher quality)
  config.fb_count = 2;       // Double buffering for smoother operation

  // Initialize camera
  esp_err_t err = esp_camera_init(&config);
  if (err != ESP_OK) {
    ESP_LOGE(TAG_CAMERA, "Camera init failed with error 0x%x\n", err);
    return false;
  }

	vTaskDelay(pdMS_TO_TICKS(100)); // 100 ms delay

	// Get sensor and configure
	sensor_t *s = esp_camera_sensor_get();
	if (!s) {
		ESP_LOGE(TAG_CAMERA, "Failed to get camera sensor");
		return false;
	}

	//allow maximum gain
	s->set_gainceiling(s, 6);
	ESP_LOGI("CAMERA", "Gain Ceiling set to: %d", s->status.gainceiling);

  // Optional: flip image vertically  
  // s->set_vflip(s, 1);
  
  ESP_LOGI(TAG_CAMERA, "Camera initialized successfully");
  return true;
}

void forget_picture(void)
{
  if (fb) {
    esp_camera_fb_return(fb);
    fb = NULL;
  }
}

bool take_picture(void)
{
  forget_picture();

  // Capture new frame
  fb = esp_camera_fb_get();
  if (!fb) {
    ESP_LOGE(TAG_CAMERA, "Picture fail");
    return false;
  }
  
  ESP_LOGI(TAG_CAMERA, "Picture taken: %d bytes\n", fb->len);
  return true;
}

static const char *TAG = "wifi";

static void wifi_event_handler(void* arg, esp_event_base_t event_base,
                               int32_t event_id, void* event_data) {
    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
        ESP_LOGI(TAG, "Disconnected. Reconnecting...");
        esp_wifi_connect();
    } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t* event = (ip_event_got_ip_t*) event_data;
        ESP_LOGI(TAG, "Got IP:" IPSTR, IP2STR(&event->ip_info.ip));
    }
}

bool connect_wifi(void)
{
	esp_err_t ret = nvs_flash_init();
	if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND)
	{
		ESP_ERROR_CHECK(nvs_flash_erase());
		ret = nvs_flash_init();
	}
	ESP_ERROR_CHECK(ret);

	ESP_ERROR_CHECK(esp_netif_init());
	ESP_ERROR_CHECK(esp_event_loop_create_default());

	esp_netif_create_default_wifi_sta();

	wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
	ESP_ERROR_CHECK(esp_wifi_init(&cfg));

	wifi_config_t wifi_config = {};
	strncpy((char*)wifi_config.sta.ssid, ssid, sizeof(wifi_config.sta.ssid));
	strncpy((char*)wifi_config.sta.password, password, sizeof(wifi_config.sta.password));

	ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
	ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config));

	// Register handlers
	ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT,
														ESP_EVENT_ANY_ID,
														&wifi_event_handler,
														NULL, NULL));

	ESP_ERROR_CHECK(esp_event_handler_instance_register(IP_EVENT,
														IP_EVENT_STA_GOT_IP,
														&wifi_event_handler,
														NULL, NULL));

	ESP_ERROR_CHECK(esp_wifi_start());

  return true;
}

bool mountfs(void)
{
	sdmmc_host_t host = SDMMC_HOST_DEFAULT();
	host.flags = SDMMC_HOST_FLAG_1BIT; // force 1 or 4-bit mode
	//Important: SDMMC_HOST_FLAG_1BIT ensures the host uses only one data line (D0) instead of 4.

	sdmmc_slot_config_t slot_config = SDMMC_SLOT_CONFIG_DEFAULT();
	slot_config.width = 1; // 1:1-bit mode, 4:4-bit mode

//ESP32-CAM 1bit mode needs
//pull-up CD/DATA3 pin of sdcard slot (GPIO13 on ESP32-CAM) to 3.3V to prevent sdcard go into spi mode!!!
	slot_config.cmd = SDMMC_1BIT_CMD;
	slot_config.clk = SDMMC_1BIT_CLK;
	slot_config.d0 = SDMMC_1BIT_D0;

	esp_vfs_fat_sdmmc_mount_config_t mount_config = {
		.format_if_mount_failed = false,
		.max_files = 2,
		.allocation_unit_size = 16 * 1024
	};

	esp_err_t ret = esp_vfs_fat_sdmmc_mount("/sdcard", &host, &slot_config, &mount_config, &card);

	if (ret != ESP_OK)
	{
		if (ret == ESP_FAIL)
		{
			printf("Failed to mount filesystem.\n");
		}else{
			printf("Failed to initialize the card (%s).\n", esp_err_to_name(ret));
		}
		return false;
	}

	printf("SD card mounted successfully.\n");

	return true;
}

void unmountfs(void)
{
    if (card) {
        esp_vfs_fat_sdcard_unmount("/sdcard", card);
        card = NULL;
        printf("SD card unmounted.\n");
    }
}

static esp_err_t capture_handler(httpd_req_t *req)
{
  esp_err_t res = ESP_OK;

  if (take_picture())
  {
    httpd_resp_set_type(req, "image/jpeg");

    const size_t chunk_size = 1024; // send a chunk of ... at a time
    int sent = 0; //size_t caused the transfer stuck somehow

    ESP_LOGI("HTTP", "Sending image: %d bytes in %d byte chunks", fb->len, chunk_size);
    while (sent < fb->len)
    {
        size_t to_send = fb->len - sent;
        if (to_send > chunk_size) to_send = chunk_size;

        res = httpd_resp_send_chunk(req, (const char *)(fb->buf + sent), to_send);

        ESP_LOGI("HTTP", "%d/%d ", sent, to_send);

        if (res != ESP_OK) break;

        sent += to_send;
    }

    // Signal the end of the response
    httpd_resp_send_chunk(req, NULL, 0);

    //Slow, blocking for a whole picture
    //res = httpd_resp_send(req, (const char *)fb->buf, fb->len);

    forget_picture();
  }else res = ESP_FAIL;

  if(res != ESP_OK)
  {
    const char* html = 
        "<!DOCTYPE html>"
        "<html>"
        "<head><title>ESP32 Page</title></head>"
        "<body>"
        "<h1>Picture fail.</h1>"
        "<p></p>"
        "</body>"
        "</html>";

    httpd_resp_set_type(req, "text/html");
    httpd_resp_send(req, html, strlen(html));
    //httpd_resp_send_500(req);
  }

  return res;
}

#define HTML_BUF_SIZE 2048
static esp_err_t status_handler(httpd_req_t *req)
{
	esp_err_t res = ESP_OK;

    char html[HTML_BUF_SIZE];
    memset(html, 0, sizeof(html));

    // start HTML
    snprintf(html, sizeof(html),
             "<html><body><h2>Camera Settings</h2><ol>");

    sensor_t *s = esp_camera_sensor_get();
    if (!s)
    {
        snprintf(html, sizeof(html),
									"<!DOCTYPE html>"
									"<html>"
									"<head><title>ESP32 Page</title></head>"
									"<body>"
									"<h1>Failed to read settings.</h1>"
									"<p></p>"
									"</body>"
									"</html>");
        return res;
    }

    char line[128];

/*
| Member        | Values / Range       | Default | Desc            |
|---------------|----------------------|---------|-----------------|
| aec           | true / false         | en      | Auto Exposure   |
| aec2          | true / false         | sd      | 2nd-stage AE    |
| ae_level      | int, e.g., -2…+2     | 0       | AE aggressiveness |
| aec_value     | int 0–1200           | ro      | Current AE level |
| agc           | true / false         | en      | Auto Gain Ctrl  |
| agc_gain      | int 0–30             | auto    | Manual gain     |
| gainceiling   | 2x, 4x, 8x…          | 4x–8x   | Max gain        |
| bpc           | true / false         | en      | Bad pixel corr. |
| wpc           | true / false         | en      | White pixel corr. |
| raw_gma       | true / false         | en      | Raw gamma       |
| lenc          | true / false         | en      | Lens correction |
| dcw           | true / false         | en      | Downscale/crop  |
| colorbar      | true / false         | dis     | Test pattern    |
| binning       | true / false         | dis     | Pixel binning   | combines adjacent pixels into one to increase sensitivity and reduce noise, usually at the cost of resolution. It’s useful for low-light conditions or to increase frame rate.

en = enabled
sd = sensor-dependent
ro = read-only
dis = disabled
*/

    // Add all available fields
    snprintf(line, sizeof(line), "<li>Frame Size: %d</li>", s->status.framesize);
    strncat(html, line, sizeof(html) - strlen(html) - 1);

    snprintf(line, sizeof(line), "<li>Scale: %d</li>", s->status.scale);
    strncat(html, line, sizeof(html) - strlen(html) - 1);

    snprintf(line, sizeof(line), "<li>Binning: %d</li>", s->status.binning);
    strncat(html, line, sizeof(html) - strlen(html) - 1);

    snprintf(line, sizeof(line), "<li>Quality: %d</li>", s->status.quality);
    strncat(html, line, sizeof(html) - strlen(html) - 1);

    snprintf(line, sizeof(line), "<li>Brightness: %d</li>", s->status.brightness);
    strncat(html, line, sizeof(html) - strlen(html) - 1);

    snprintf(line, sizeof(line), "<li>Contrast: %d</li>", s->status.contrast);
    strncat(html, line, sizeof(html) - strlen(html) - 1);

    snprintf(line, sizeof(line), "<li>Saturation: %d</li>", s->status.saturation);
    strncat(html, line, sizeof(html) - strlen(html) - 1);

    snprintf(line, sizeof(line), "<li>Sharpness: %d</li>", s->status.sharpness);
    strncat(html, line, sizeof(html) - strlen(html) - 1);

    snprintf(line, sizeof(line), "<li>Denoise Effect: %d</li>", s->status.denoise);
    strncat(html, line, sizeof(html) - strlen(html) - 1);

    snprintf(line, sizeof(line), "<li>Special Effect: %d</li>", s->status.special_effect);
    strncat(html, line, sizeof(html) - strlen(html) - 1);

    snprintf(line, sizeof(line), "<li>White Balance Mode: %d</li>", s->status.wb_mode);
    strncat(html, line, sizeof(html) - strlen(html) - 1);

    snprintf(line, sizeof(line), "<li>AWB: %d</li>", s->status.awb);
    strncat(html, line, sizeof(html) - strlen(html) - 1);

    snprintf(line, sizeof(line), "<li>AWB Gain: %d</li>", s->status.awb_gain);
    strncat(html, line, sizeof(html) - strlen(html) - 1);

    snprintf(line, sizeof(line), "<li>Automatic Exposure Control: %d</li>", s->status.aec);
    strncat(html, line, sizeof(html) - strlen(html) - 1);

    snprintf(line, sizeof(line), "<li>AEC2: %d</li>", s->status.aec2);
    strncat(html, line, sizeof(html) - strlen(html) - 1);

    snprintf(line, sizeof(line), "<li>Aggressiveness or intensity of AE: %d</li>", s->status.ae_level);
    strncat(html, line, sizeof(html) - strlen(html) - 1);

    snprintf(line, sizeof(line), "<li>Current Value of the AEC: %d</li>", s->status.aec_value);
    strncat(html, line, sizeof(html) - strlen(html) - 1);

    snprintf(line, sizeof(line), "<li>Auto Gain Control: %d</li>", s->status.agc);
    strncat(html, line, sizeof(html) - strlen(html) - 1);

    snprintf(line, sizeof(line), "<li>\"Manual\" Gain : %d</li>", s->status.agc_gain);
    strncat(html, line, sizeof(html) - strlen(html) - 1);

    snprintf(line, sizeof(line), "<li>Gain Ceiling: %d</li>", s->status.gainceiling);
    strncat(html, line, sizeof(html) - strlen(html) - 1);

    snprintf(line, sizeof(line), "<li>Bad Pixel Correction (BPC): %d</li>", s->status.bpc);
    strncat(html, line, sizeof(html) - strlen(html) - 1);

    snprintf(line, sizeof(line), "<li>White Pixel Correction (WPC): %d</li>", s->status.wpc);
    strncat(html, line, sizeof(html) - strlen(html) - 1);

    snprintf(line, sizeof(line), "<li>Raw Gamma Correction: %d</li>", s->status.raw_gma);
    strncat(html, line, sizeof(html) - strlen(html) - 1);

    snprintf(line, sizeof(line), "<li>Lens Correction: %d</li>", s->status.lenc);
    strncat(html, line, sizeof(html) - strlen(html) - 1);

    snprintf(line, sizeof(line), "<li>H-Mirror: %d</li>", s->status.hmirror);
    strncat(html, line, sizeof(html) - strlen(html) - 1);

    snprintf(line, sizeof(line), "<li>V-Flip: %d</li>", s->status.vflip);
    strncat(html, line, sizeof(html) - strlen(html) - 1);

    snprintf(line, sizeof(line), "<li>Downsizing and Cropping Window: %d</li>", s->status.dcw);
    strncat(html, line, sizeof(html) - strlen(html) - 1);

    snprintf(line, sizeof(line), "<li>Test Color Bars: %d</li>", s->status.colorbar);
    strncat(html, line, sizeof(html) - strlen(html) - 1);

    // end HTML
    strncat(html, "</ol></body></html>", sizeof(html) - strlen(html) - 1);

	httpd_resp_set_type(req, "text/html");
	httpd_resp_send(req, html, strlen(html));

  return res;
}

//save a picture when /save page called
static esp_err_t save_handler(httpd_req_t *req)
{
	esp_err_t res = ESP_OK;
	int r = 0;

	if(mountfs() && take_picture())
	{
		FILE *f = fopen("/sdcard/test.jpg", "wb");
		if(f == NULL)
		{
			printf("Fail file open\n");
			return res;
		}

		r = fwrite(fb->buf, 1, fb->len, f);
		printf("File write: %d/%d bytes\n", r, fb->len);

		fflush(f);
		fclose(f);
		forget_picture();

	}else res = ESP_FAIL;

	char html[256];
    memset(html, 0, sizeof(html));

	//start HTML
	snprintf(html, sizeof(html), "<html><body><h2>Saved %d bytes</h2></body></html>", r);

	httpd_resp_set_type(req, "text/html");
	httpd_resp_send(req, html, strlen(html));

	unmountfs();
	return res;
}

bool init_webserver()
{
  httpd_config_t config = HTTPD_DEFAULT_CONFIG();
  config.max_uri_handlers = 3;
  config.recv_wait_timeout = 30;  // 60 seconds receive timeout
  config.send_wait_timeout = 30;  // 60 seconds send timeout
  config.keep_alive_enable = true;  // Keep connection alive longer

  httpd_handle_t camera_httpd = NULL;

  if (httpd_start(&camera_httpd, &config) == ESP_OK)
  {
    httpd_uri_t index_uri = {
      .uri = "/",
      .method = HTTP_GET,
      .handler = capture_handler,
      .user_ctx = NULL
    };

    httpd_register_uri_handler(camera_httpd, &index_uri);
    
    httpd_uri_t st_uri = {
      .uri = "/st",
      .method = HTTP_GET,
      .handler = status_handler,
      .user_ctx = NULL
    };
    
    httpd_register_uri_handler(camera_httpd, &st_uri);

    httpd_uri_t save_uri = {
      .uri = "/save",
      .method = HTTP_GET,
      .handler = save_handler,
      .user_ctx = NULL
    };
    
    httpd_register_uri_handler(camera_httpd, &save_uri);

  }
  return true;
}

void setup()
{
  ESP_LOGI(TAG_CAMERA, "Setup starts");

	psram_available();

	if(connect_wifi()
	&& init_camera()
	&& init_webserver())
	{
		ESP_LOGI(TAG_CAMERA, "All good!");
	}
}

void app_main(void)
{
	setup();

    while (1) {
        // Do something repeatedly
//      printf("Hello ESP-IDF\n");
        vTaskDelay(pdMS_TO_TICKS(1000));  // delay 1 second
    }
}

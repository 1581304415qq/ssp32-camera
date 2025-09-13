#include "camera.h"
#include "bitmap.h"
#include "esp_camera.h"
#include "esp_log.h"
#include "udp.h"
#include <string.h>

#define BOARD_ESP32CAM_AITHINKER 1

// WROVER-KIT PIN Map
#ifdef BOARD_WROVER_KIT

#define CAM_PIN_PWDN -1  //power down is not used
#define CAM_PIN_RESET -1 //software reset will be performed
#define CAM_PIN_XCLK 21
#define CAM_PIN_SIOD 26
#define CAM_PIN_SIOC 27

#define CAM_PIN_D7 35
#define CAM_PIN_D6 34
#define CAM_PIN_D5 39
#define CAM_PIN_D4 36
#define CAM_PIN_D3 19
#define CAM_PIN_D2 18
#define CAM_PIN_D1 5
#define CAM_PIN_D0 4
#define CAM_PIN_VSYNC 25
#define CAM_PIN_HREF 23
#define CAM_PIN_PCLK 22

#endif
// ESP32Cam (AiThinker) PIN Map
#ifdef BOARD_ESP32CAM_AITHINKER

#define CAM_PIN_PWDN 32
#define CAM_PIN_RESET -1 //software reset will be performed
#define CAM_PIN_XCLK 0
#define CAM_PIN_SIOD 26
#define CAM_PIN_SIOC 27

#define CAM_PIN_D7 35
#define CAM_PIN_D6 34
#define CAM_PIN_D5 39
#define CAM_PIN_D4 36
#define CAM_PIN_D3 21
#define CAM_PIN_D2 19
#define CAM_PIN_D1 18
#define CAM_PIN_D0 5
#define CAM_PIN_VSYNC 25
#define CAM_PIN_HREF 23
#define CAM_PIN_PCLK 22

#endif

#define TARGET_IP  "192.168.31.255"
#define TARGET_PORT 9000

static const char* TAG = "Camera";
static bool isStart = false;
bool camera_test()
{
    return isStart;
}

static camera_config_t camera_config = {
    .pin_pwdn = CAM_PIN_PWDN,
    .pin_reset = CAM_PIN_RESET,
    .pin_xclk = CAM_PIN_XCLK,
    .pin_sccb_sda = CAM_PIN_SIOD,
    .pin_sccb_scl = CAM_PIN_SIOC,

    .pin_d7 = CAM_PIN_D7,
    .pin_d6 = CAM_PIN_D6,
    .pin_d5 = CAM_PIN_D5,
    .pin_d4 = CAM_PIN_D4,
    .pin_d3 = CAM_PIN_D3,
    .pin_d2 = CAM_PIN_D2,
    .pin_d1 = CAM_PIN_D1,
    .pin_d0 = CAM_PIN_D0,
    .pin_vsync = CAM_PIN_VSYNC,
    .pin_href = CAM_PIN_HREF,
    .pin_pclk = CAM_PIN_PCLK,

    //XCLK 20MHz or 10MHz for OV2640 double FPS (Experimental)
    .xclk_freq_hz = 20000000,
    .ledc_timer = LEDC_TIMER_0,
    .ledc_channel = LEDC_CHANNEL_0,

    .pixel_format = PIXFORMAT_JPEG,//PIXFORMAT_GRAYSCALE, //PIXFORMAT_RGB565, //YUV422,GRAYSCALE,RGB565,JPEG
    .frame_size = FRAMESIZE_UXGA,//FRAMESIZE_QVGA, //FRAMESIZE_SVGA,    //QQVGA-UXGA, For ESP32, do not use sizes above QVGA when not JPEG. The performance of the ESP32-S series has improved a lot, but JPEG mode always gives better frame rates.

    .jpeg_quality = 10, //0-63, for OV series camera sensors, lower number means higher quality
    .fb_count = 2,       //When jpeg mode is used, if fb_count more than one, the driver will work in continuous mode.
    .grab_mode = CAMERA_GRAB_WHEN_EMPTY,
};

//initialize the camera
int camera_init()
{
    esp_err_t err = esp_camera_init(&camera_config);
    if (err != ESP_OK)
    {
        ESP_LOGE(TAG, "Camera Init Failed");
        return err;
    }

    return ESP_OK;
}
// start udp transport camera pic
int camera_start()
{
    int ret = start_udp(TARGET_IP, TARGET_PORT);
    ESP_LOGI(TAG, "Start camera ret=%d.", ret);
    if (ret > 0)isStart = true;
    else isStart = false;
    return ret;
}

int camera_stop()
{
    ESP_LOGI(TAG, "Stop camera.");
    stop_udp();
    isStart = false;
    return 0;
}
int set_camera_status(int state)
{
    if (state > 0)
        return camera_start();
    else
        return camera_stop();
}

int set_frame_camera(char* variable, int val)
{
    ESP_LOGI(TAG, "var=%s val=%d", variable, val);
    int res = -1;

    sensor_t* sensor = esp_camera_sensor_get();
    if (!strcmp(variable, "framesize")) {
        if (sensor->pixformat == PIXFORMAT_JPEG) res = sensor->set_framesize(sensor, (framesize_t)val);
    }
    else if (!strcmp(variable, "quality")) res = sensor->set_quality(sensor, val);
    else if (!strcmp(variable, "contrast")) res = sensor->set_contrast(sensor, val);
    else if (!strcmp(variable, "brightness")) res = sensor->set_brightness(sensor, val);
    else if (!strcmp(variable, "saturation")) res = sensor->set_saturation(sensor, val);
    else if (!strcmp(variable, "gainceiling")) res = sensor->set_gainceiling(sensor, (gainceiling_t)val);
    else if (!strcmp(variable, "colorbar")) res = sensor->set_colorbar(sensor, val);
    else if (!strcmp(variable, "awb")) res = sensor->set_whitebal(sensor, val);
    else if (!strcmp(variable, "agc")) res = sensor->set_gain_ctrl(sensor, val);
    else if (!strcmp(variable, "aec")) res = sensor->set_exposure_ctrl(sensor, val);
    else if (!strcmp(variable, "hmirror")) res = sensor->set_hmirror(sensor, val);
    else if (!strcmp(variable, "vflip")) res = sensor->set_vflip(sensor, val);
    else if (!strcmp(variable, "awb_gain")) res = sensor->set_awb_gain(sensor, val);
    else if (!strcmp(variable, "agc_gain")) res = sensor->set_agc_gain(sensor, val);
    else if (!strcmp(variable, "aec_value")) res = sensor->set_aec_value(sensor, val);
    else if (!strcmp(variable, "aec2")) res = sensor->set_aec2(sensor, val);
    else if (!strcmp(variable, "dcw")) res = sensor->set_dcw(sensor, val);
    else if (!strcmp(variable, "bpc")) res = sensor->set_bpc(sensor, val);
    else if (!strcmp(variable, "wpc")) res = sensor->set_wpc(sensor, val);
    else if (!strcmp(variable, "raw_gma")) res = sensor->set_raw_gma(sensor, val);
    else if (!strcmp(variable, "lenc")) res = sensor->set_lenc(sensor, val);
    else if (!strcmp(variable, "special_effect")) res = sensor->set_special_effect(sensor, val);
    else if (!strcmp(variable, "wb_mode")) res = sensor->set_wb_mode(sensor, val);
    else if (!strcmp(variable, "ae_level")) res = sensor->set_ae_level(sensor, val);
    else if (!strcmp(variable, "status")) res = set_camera_status(val);
    else {
        res = -1;
    }

    return res;
}
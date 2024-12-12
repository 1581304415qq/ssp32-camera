#include "sys_sleep.h"
#include "esp_sleep.h"
#include "esp_err.h"
#include "esp_log.h"
#include "ulp.h"
#include "hal/rtc_io_types.h"
#include "driver/rtc_io.h"
#include "ulp_sys_sleep.h"

#define TAG "sys_sleep"

#define BUTTON_PIN CONFIG_ESP_WAKEUP_PIN
extern const uint8_t ulp_main_bin_start[] asm("_binary_ulp_button_bin_start");
extern const uint8_t ulp_main_bin_end[] asm("_binary_ulp_button_bin_end");
static void init_ulp_program(void)
{
    esp_err_t err = ulp_load_binary(0, ulp_main_bin_start,
        (ulp_main_bin_end - ulp_main_bin_start) / sizeof(uint32_t));
    ESP_ERROR_CHECK(err);

    /* GPIO used for pulse counting. */
    gpio_num_t gpio_num = BUTTON_PIN;
    int rtcio_num = rtc_io_number_get(gpio_num);
    assert(rtc_gpio_is_valid_gpio(gpio_num) && "GPIO used for pulse counting must be an RTC IO");

    /* Initialize some variables used by ULP program.
     * Each 'ulp_xyz' variable corresponds to 'xyz' variable in the ULP program.
     * These variables are declared in an auto generated header file,
     * 'ulp_main.h', name of this file is defined in component.mk as ULP_APP_NAME.
     * These variables are located in RTC_SLOW_MEM and can be accessed both by the
     * ULP and the main CPUs.
     *
     * Note that the ULP reads only the lower 16 bits of these variables.
     */
    ulp_debounce_counter = 3;
    ulp_debounce_max_count = 3;
    ulp_next_edge = 0;
    ulp_io_number = rtcio_num; /* map from GPIO# to RTC_IO# */
    ulp_edge_count_to_wake_up = 6;

    /* Initialize selected GPIO as RTC IO, enable input, disable pullup and pulldown */
    rtc_gpio_init(gpio_num);
    rtc_gpio_set_direction(gpio_num, RTC_GPIO_MODE_INPUT_ONLY);
    rtc_gpio_pulldown_dis(gpio_num);
    rtc_gpio_pullup_dis(gpio_num);
    rtc_gpio_hold_en(gpio_num);

#if CONFIG_IDF_TARGET_ESP32
    /* Disconnect GPIO12 and GPIO15 to remove current drain through
     * pullup/pulldown resistors on modules which have these (e.g. ESP32-WROVER)
     * GPIO12 may be pulled high to select flash voltage.
     */
    rtc_gpio_isolate(GPIO_NUM_12);
    rtc_gpio_isolate(GPIO_NUM_15);
#endif // CONFIG_IDF_TARGET_ESP32

    esp_deep_sleep_disable_rom_logging(); // suppress boot messages

    /* Set ULP wake up period to T = 20ms.
     * Minimum pulse width has to be T * (ulp_debounce_counter + 1) = 80ms.
     */
    ulp_set_wakeup_period(0, 20000);

    /* Start the program */
    err = ulp_run(&ulp_entry - RTC_SLOW_MEM);
    ESP_ERROR_CHECK(err);
}

// 定时唤醒
static void deep_sleep_register_rtc_timer_wakeup(int wakeup_time_sec)
{
    printf("Enabling timer wakeup, %ds\n", wakeup_time_sec);
    ESP_ERROR_CHECK(esp_sleep_enable_timer_wakeup(wakeup_time_sec * 1000000));
}

void start_deep_sleep(int wakeup_time_sec)
{
    // init_ulp_program();
    deep_sleep_register_rtc_timer_wakeup(wakeup_time_sec);
    esp_deep_sleep_start();
}

void start_light_sleep(int wakeup_time_sec)
{
    deep_sleep_register_rtc_timer_wakeup(wakeup_time_sec);
    esp_light_sleep_start();
}

void print_wakeup_reason()
{
    esp_sleep_wakeup_cause_t wakeup_reason = esp_sleep_get_wakeup_cause();
    switch (wakeup_reason)
    {
    case ESP_SLEEP_WAKEUP_EXT0:ESP_LOGI(TAG, "Wakeup cased by external signal using RTC_IO");break;
    case ESP_SLEEP_WAKEUP_EXT1:ESP_LOGI(TAG, "Wakeup cased by external signal using RTC_CNTL");break;
    case ESP_SLEEP_WAKEUP_TIMER:ESP_LOGI(TAG, "Wakeup cased by timer");break;
    case ESP_SLEEP_WAKEUP_TOUCHPAD:ESP_LOGI(TAG, "Wakeup cased by touchpad");break;
    case ESP_SLEEP_WAKEUP_ULP:ESP_LOGI(TAG, "Wakeup cased by ULP program");break;
    default:ESP_LOGI(TAG, "Wakeup was not cased %d", wakeup_reason);
        break;
    }
}
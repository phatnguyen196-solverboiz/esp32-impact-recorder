#include <inttypes.h>
#include <stdio.h>
#include "capture.h"
#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "esp_check.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

enum { SDA = 21, SCL = 22, INT_PIN = 27, ADDRESS = 0x68 };
static i2c_master_dev_handle_t imu;
static capture_t capture;
static TaskHandle_t sampler;

static void data_ready(void *arg)
{
    BaseType_t wake = pdFALSE;
    vTaskNotifyGiveFromISR(sampler, &wake);
    if (wake) portYIELD_FROM_ISR();
}

static esp_err_t read_registers(uint8_t reg, uint8_t *data, size_t size)
{
    return i2c_master_transmit_receive(imu, &reg, 1, data, size, 50);
}

static void configure_imu(void)
{
    i2c_master_bus_config_t bus_config = {
        .i2c_port = I2C_NUM_0, .sda_io_num = SDA, .scl_io_num = SCL,
        .clk_source = I2C_CLK_SRC_DEFAULT, .glitch_ignore_cnt = 7,
    };
    i2c_master_bus_handle_t bus;
    ESP_ERROR_CHECK(i2c_new_master_bus(&bus_config, &bus));
    i2c_device_config_t device = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7, .device_address = ADDRESS, .scl_speed_hz = 400000,
    };
    ESP_ERROR_CHECK(i2c_master_bus_add_device(bus, &device, &imu));
    uint8_t id;
    ESP_ERROR_CHECK(read_registers(0x75, &id, 1));
    ESP_ERROR_CHECK(id == 0x68 ? ESP_OK : ESP_ERR_NOT_FOUND);
    const uint8_t wake[] = {0x6b, 1};
    ESP_ERROR_CHECK(i2c_master_transmit(imu, wake, sizeof(wake), 50));
    vTaskDelay(pdMS_TO_TICKS(100));
    // SMPLRT_DIV, CONFIG, GYRO_CONFIG, ACCEL_CONFIG: 100 Hz with DLPF, +/-8 g.
    const uint8_t rates[] = {0x19, 9, 3, 0, 0x10};
    ESP_ERROR_CHECK(i2c_master_transmit(imu, rates, sizeof(rates), 50));
    gpio_config_t pin = {
        .pin_bit_mask = 1ULL << INT_PIN, .mode = GPIO_MODE_INPUT, .intr_type = GPIO_INTR_POSEDGE,
    };
    ESP_ERROR_CHECK(gpio_config(&pin));
    ESP_ERROR_CHECK(gpio_install_isr_service(0));
    ESP_ERROR_CHECK(gpio_isr_handler_add(INT_PIN, data_ready, NULL));
    const uint8_t enable[] = {0x38, 1};
    ESP_ERROR_CHECK(i2c_master_transmit(imu, enable, sizeof(enable), 50));
}

static int16_t axis(const uint8_t *p)
{
    return (int16_t)((uint16_t)p[0] << 8 | p[1]);
}

static void dump_capture(void)
{
    int64_t origin = capture_at(&capture, PRE).us;
    puts("BEGIN_CAPTURE\nt_us,x_mg,y_mg,z_mg");
    for (unsigned i = 0; i < WINDOW; i++) {
        sample_t s = capture_at(&capture, i);
        printf("%" PRId64 ",%d,%d,%d\n", s.us - origin,
               s.x * 1000 / 4096, s.y * 1000 / 4096, s.z * 1000 / 4096);
    }
    puts("END_CAPTURE");
    fflush(stdout);
}

void app_main(void)
{
    sampler = xTaskGetCurrentTaskHandle();
    configure_imu();
    puts("Sampling at 100 Hz; allow two seconds to arm.");
    int64_t previous = 0;
    for (;;) {
        uint32_t pending = ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(100));
        uint8_t raw[6];
        int64_t now = esp_timer_get_time();
        if (pending != 1 || (previous && now - previous > 15000)) capture_reset(&capture);
        if (!pending || read_registers(0x3b, raw, sizeof(raw)) != ESP_OK) {
            capture_reset(&capture);
            previous = 0;
            continue;
        }
        previous = now;
        sample_t s = {now, axis(raw), axis(raw + 2), axis(raw + 4)};
        if (capture_push(&capture, s)) {
            dump_capture();
            capture_reset(&capture);
            previous = 0;
            ulTaskNotifyTake(pdTRUE, 0);
        }
    }
}

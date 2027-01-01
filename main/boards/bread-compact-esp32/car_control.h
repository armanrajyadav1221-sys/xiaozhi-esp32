// Chhotu AI car control
#pragma once
#include <string>
#include <initializer_list>
#include <driver/gpio.h>
#include <esp_timer.h>
#include <esp_rom_sys.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include "mcp_server.h"
#include "display/display.h"

static volatile bool driving = false;

static void motor(int a, int b, int c, int d) {
    gpio_set_level(GPIO_NUM_16, a); gpio_set_level(GPIO_NUM_17, b);
    gpio_set_level(GPIO_NUM_21, c); gpio_set_level(GPIO_NUM_22, d);
}

static float distanceCm() {
    gpio_set_level(GPIO_NUM_23, 1);
    esp_rom_delay_us(10);
    gpio_set_level(GPIO_NUM_23, 0);
    int64_t t = esp_timer_get_time();
    while (!gpio_get_level(GPIO_NUM_13))
        if (esp_timer_get_time() - t > 30000) return 999;
    int64_t s = esp_timer_get_time();
    while (gpio_get_level(GPIO_NUM_13))
        if (esp_timer_get_time() - s > 30000) return 999;
    return (esp_timer_get_time() - s) / 58.0f;
}

static void carTask(void*) {
    while (true) {
        if (driving) {
            if (distanceCm() <= 25) {
                motor(0,0,0,0); vTaskDelay(pdMS_TO_TICKS(300));
                if (driving) { motor(0,1,0,1); vTaskDelay(pdMS_TO_TICKS(400)); }
                if (driving) { motor(1,0,0,1); vTaskDelay(pdMS_TO_TICKS(800)); }
                motor(0,0,0,0);
                driving = false;
            } else if (driving) {
                motor(1,0,1,0);
                if (!driving) motor(0,0,0,0);
            }
        }
        vTaskDelay(pdMS_TO_TICKS(60));
    }
}

static void timedMove(int a, int b, int c, int d, int ms) {
    driving = false;
    motor(a, b, c, d);
    vTaskDelay(pdMS_TO_TICKS(ms));
    motor(0,0,0,0);
}

static void CarInit(Display* display) {
    for (auto p : {GPIO_NUM_16, GPIO_NUM_17, GPIO_NUM_21,
                   GPIO_NUM_22, GPIO_NUM_23, GPIO_NUM_13}) {
        gpio_reset_pin(p);
        gpio_set_direction(p, p == GPIO_NUM_13 ? GPIO_MODE_INPUT : GPIO_MODE_OUTPUT);
    }
    motor(0,0,0,0);
    xTaskCreate(carTask, "car", 3072, nullptr, 3, nullptr);

    auto& mcp = McpServer::GetInstance();
    mcp.AddTool("self.car.forward", "Drive car forward (aage chalo)", PropertyList(),
        [](const PropertyList&) -> ReturnValue { driving = true; return true; });
    mcp.AddTool("self.car.stop", "Stop the car (ruko)", PropertyList(),
        [](const PropertyList&) -> ReturnValue { driving = false; motor(0,0,0,0); return true; });
    mcp.AddTool("self.car.backward", "Move car backward (peeche)", PropertyList(),
        [](const PropertyList&) -> ReturnValue { timedMove(0,1,0,1, 800); return true; });
    mcp.AddTool("self.car.left", "Turn car left (baayein)", PropertyList(),
        [](const PropertyList&) -> ReturnValue { timedMove(0,1,1,0, 400); return true; });
    mcp.AddTool("self.car.right", "Turn car right (daayein)", PropertyList(),
        [](const PropertyList&) -> ReturnValue { timedMove(1,0,0,1, 400); return true; });

    mcp.AddTool("self.robot.set_mode",
        "Set robot mode: MANUAL, ROAST, GUARD, DEMO or SLEEP",
        PropertyList({Property("mode", kPropertyTypeString)}),
        [display](const PropertyList& p) -> ReturnValue {
            std::string m = "MODE: " + p["mode"].value<std::string>();
            display->ShowNotification(m.c_str(), 30000);
            return true;
        });
}

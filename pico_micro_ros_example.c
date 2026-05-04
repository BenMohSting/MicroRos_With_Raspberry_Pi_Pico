#include <stdio.h>

#include <rcl/rcl.h>
#include <rcl/error_handling.h>
#include <rclc/rclc.h>
#include <rclc/executor.h>
#include <std_msgs/msg/int32.h>
#include <std_msgs/msg/string.h>
#include <rmw_microros/rmw_microros.h>

#include "hardware/vreg.h"
#include "pico/stdlib.h"
#include "pico_uart_transports.h"
#include "hardware/i2c.h"

const uint LED_PIN = 25;
// const int LCD_ADDR = 0x27;
int LCD_ADDR = 0x00;

// ====================== LCD FUNCTIONS ======================
void lcd_send_byte(uint8_t val, int mode) {
    uint8_t buf[2];
    uint8_t high = mode | (val & 0xF0) | 0x08;
    uint8_t low = mode | ((val << 4) & 0xF0) | 0x08;

    buf[0] = high | 0x04; i2c_write_blocking(i2c_default, LCD_ADDR, buf, 1, false);
    sleep_us(500);
    buf[0] = high;        i2c_write_blocking(i2c_default, LCD_ADDR, buf, 1, false);
    sleep_us(500);
    buf[0] = low | 0x04;  i2c_write_blocking(i2c_default, LCD_ADDR, buf, 1, false);
    sleep_us(500);
    buf[0] = low;         i2c_write_blocking(i2c_default, LCD_ADDR, buf, 1, false);
    sleep_us(500);
}

void lcd_clear() {
    lcd_send_byte(0x01, 0);
    sleep_ms(2);
}

void lcd_set_cursor(int line, int position) {
    int val = (line == 0) ? 0x80 + position : 0xC0 + position;
    lcd_send_byte(val, 0);
}

void lcd_print(const char *s) {
    while (*s) lcd_send_byte(*(s++), 1);
}

void lcd_init() {
    sleep_ms(50);
    lcd_send_byte(0x03, 0); sleep_ms(5);
    lcd_send_byte(0x03, 0); sleep_ms(5);
    lcd_send_byte(0x03, 0); sleep_ms(5);
    lcd_send_byte(0x02, 0); 
    lcd_send_byte(0x28, 0); 
    lcd_send_byte(0x0C, 0); 
    lcd_send_byte(0x06, 0); 
    lcd_clear();
}

// ====================== ROS 2 GLOBALS ======================
rcl_publisher_t publisher;
std_msgs__msg__Int32 msg_int32;
std_msgs__msg__String msg_string;

void timer_callback(rcl_timer_t *timer, int64_t last_call_time) {
    // (void) last_call_time;
    // (void) timer;
    // rcl_publish(&publisher, &msg_int32, NULL);
    // msg_int32.data++;
    msg_int32.data = LCD_ADDR;
    rcl_publish(&publisher, &msg_int32, NULL);
}

void subscription_callback(const void * msg_in) {
    const std_msgs__msg__String * ros_msg = (const std_msgs__msg__String *)msg_in;

    if(ros_msg->data.data != NULL) {
        LCD_ADDR++;
        lcd_clear();
        lcd_set_cursor(0, 0);
        // We limit the print to 16 chars to prevent LCD overflow
        char buf[17];
        snprintf(buf, sizeof(buf), "%s", ros_msg->data.data);
        lcd_print(buf);

        for (int tmpoyi = 0, tgl = 0; tmpoyi < 10; tmpoyi++)
        {
            gpio_put(LED_PIN, (tgl ^= 1));
            sleep_ms(100);
        }
    }
    else
    {
        LCD_ADDR = 0x27;

        for (int tmpoyi = 0, tgl = 0; tmpoyi < 6; tmpoyi++)
        {
            gpio_put(LED_PIN, (tgl ^= 1));
            sleep_ms(500);
        }
    }
}

int main() {
    vreg_set_voltage(VREG_VOLTAGE_1_30);
    sleep_ms(10);

    // Initialize I2C BEFORE micro-ROS
    i2c_init(i2c_default, 100 * 1000);
    gpio_set_function(0, GPIO_FUNC_I2C);
    gpio_set_function(1, GPIO_FUNC_I2C);
    gpio_pull_up(0);
    gpio_pull_up(1);
    lcd_init();

    lcd_print("Waiting for ROS");

    // Initialize micro-ROS transport
    rmw_uros_set_custom_transport(
        true,
        NULL,
        pico_serial_transport_open,
        pico_serial_transport_close,
        pico_serial_transport_write,
        pico_serial_transport_read
    );

    gpio_init(LED_PIN);
    gpio_set_dir(LED_PIN, GPIO_OUT);

    // Ping agent
    if (rmw_uros_ping_agent(1000, 120) != RCL_RET_OK) {
        lcd_clear();
        lcd_print("Agent Error!");
        return -1;
    }

    // ROS 2 Setup
    rcl_allocator_t allocator = rcl_get_default_allocator();
    rclc_support_t support;
    rclc_support_init(&support, 0, NULL, &allocator);

    rcl_node_t node;
    rclc_node_init_default(&node, "pico_node", "", &support);

    // PRE-ALLOCATE String memory (Critical for Micro-ROS)
    msg_string.data.capacity = 20;
    msg_string.data.data = (char*) malloc(msg_string.data.capacity);
    msg_string.data.size = 0;

    rcl_subscription_t subscriber;
    rclc_subscription_init_default(
        &subscriber, &node,
        ROSIDL_GET_MSG_TYPE_SUPPORT(std_msgs, msg, String),
        "pico_subscription");

    rclc_publisher_init_default(
        &publisher, &node,
        ROSIDL_GET_MSG_TYPE_SUPPORT(std_msgs, msg, Int32),
        "pico_publisher");

    rcl_timer_t timer;
    rclc_timer_init_default(
        &timer,
        &support,
        RCL_MS_TO_NS(20),
        timer_callback);

    rclc_executor_t executor;
    rclc_executor_init(&executor, &support.context, 2, &allocator);
    rclc_executor_add_timer(&executor, &timer);
    rclc_executor_add_subscription(
        &executor,
        &subscriber,
        &msg_string,
        &subscription_callback,
        ON_NEW_DATA);

    lcd_clear();
    lcd_print("ROS Connected!");
    gpio_put(LED_PIN, 1);

    msg_int32.data = LCD_ADDR;
    while (true) {
        rclc_executor_spin_some(&executor, RCL_MS_TO_NS(1));
    }

    free(msg_string.data.data);
    return 0;
}
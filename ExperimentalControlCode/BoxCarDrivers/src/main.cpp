#include <cstdint>

namespace Registers {
    // Classic ESP32 GPIO peripheral registers
    constexpr uintptr_t GPIO_BASE        = 0x3FF44000;
    constexpr uintptr_t GPIO_OUT_W1TS    = GPIO_BASE + 0x0008; // Set HIGH
    constexpr uintptr_t GPIO_OUT_W1TC    = GPIO_BASE + 0x000C; // Set LOW
    constexpr uintptr_t GPIO_ENABLE_W1TS = GPIO_BASE + 0x0024; // Enable output

    // IO_MUX register for GPIO 2 (bits [14:12] = MCU_SEL; 2 = GPIO function)
    constexpr uintptr_t IO_MUX_GPIO2_REG = 0x3FF49040;
    constexpr uint32_t  MCU_SEL_GPIO     = (2U << 12);

    // Watchdog timer registers
    constexpr uintptr_t TIMG0_WDTCONFIG0     = 0x3FF5F048;
    constexpr uintptr_t TIMG0_WDTWPROTECT    = 0x3FF5F064;
    constexpr uintptr_t RTC_CNTL_WDTCONFIG0  = 0x3FF4808C;
    constexpr uintptr_t RTC_CNTL_WDTWPROTECT = 0x3FF480A4;
    constexpr uint32_t  WDT_WRITE_KEY        = 0x50D83AA1;
}

inline void reg_write(uintptr_t addr, uint32_t val) {
    *reinterpret_cast<volatile uint32_t*>(addr) = val;
}

class GpioPin {
private:
    uint32_t mask;
public:
    explicit constexpr GpioPin(uint8_t pin) : mask(1U << pin) {}

    void setOutput() const {
        reg_write(Registers::GPIO_ENABLE_W1TS, mask);
    }

    void high() const {
        reg_write(Registers::GPIO_OUT_W1TS, mask);
    }

    void low() const {
        reg_write(Registers::GPIO_OUT_W1TC, mask);
    }
};

void disable_watchdogs() {
    reg_write(Registers::TIMG0_WDTWPROTECT, Registers::WDT_WRITE_KEY);
    reg_write(Registers::TIMG0_WDTCONFIG0, 0);

    reg_write(Registers::RTC_CNTL_WDTWPROTECT, Registers::WDT_WRITE_KEY);
    reg_write(Registers::RTC_CNTL_WDTCONFIG0, 0);
}

void busy_delay(volatile uint32_t cycles) {
    while (cycles--) {
        asm volatile("nop");
    }
}

extern "C" void main_loop() {
    disable_watchdogs();

    // Route GPIO 2 pad to the GPIO peripheral via IO_MUX
    reg_write(Registers::IO_MUX_GPIO2_REG, Registers::MCU_SEL_GPIO);

    constexpr GpioPin led(2);
    led.setOutput();

    while (true) {
        led.high();
        busy_delay(3000000);
        led.low();
        busy_delay(3000000);
    }
}

// Naked entry point sets up a clean stack pointer at the top of DRAM
extern "C" [[noreturn]] __attribute__((naked)) void app_main() {
    asm volatile(
        "movi a1, 0x3FFD0000\n"
        "call0 main_loop\n"
    );
}

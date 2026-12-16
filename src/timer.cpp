
#include <drivers/timer.h>
void printf(const char* s, ...);

    // The PIT's input clock is 1.193182 MHz, regardless of the CPU speed.
    static const uint32_t PITBaseFrequency = 1193182;


    TimerDriver::TimerDriver(InterruptManager* manager, uint32_t frequency)
    : InterruptHandler(manager, manager->HardwareInterruptOffset() + 0x00),
    commandPort(0x43),
    dataPort(0x40),
    frequency(frequency),
    ticks(0)
    {
        if(this->frequency == 0)
            this->frequency = 100;
    }

    TimerDriver::~TimerDriver()
    {
    }

    void TimerDriver::Activate()
    {
        // divide the base clock down to the requested frequency
        uint32_t divisor = PITBaseFrequency / frequency;
        if(divisor == 0)
            divisor = 1;
        if(divisor > 0xFFFF)
            divisor = 0xFFFF;

        commandPort.Write(0x36); // channel 0, lobyte/hibyte, mode 3 (square wave), binary
        dataPort.Write((uint8_t)(divisor & 0xFF));
        dataPort.Write((uint8_t)((divisor >> 8) & 0xFF));

        ticks = 0;
        printf("Timer Driver Active ... %u Hz\n", frequency);
    }

    uint32_t TimerDriver::Ticks()
    {
        return ticks;
    }


    uint32_t TimerDriver::Frequency()
    {
        return frequency;
    }

    uint32_t TimerDriver::HandleInterrupt(uint32_t esp)
    {
        ticks++;

        // Print once per second instead of once per tick, so the
        // serial console (and the screen) stay readable.
        if((ticks % frequency) == 0)
            printf("Timer: %u second(s) since boot\n", ticks / frequency);

        return esp;
    }

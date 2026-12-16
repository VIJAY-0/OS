#ifndef __TIMER_H
#define __TIMER_H

#include <common/types.h>
#include <hardware communication/interrupts.h>
#include <hardware communication/port.h>
#include <drivers/driver.h>

    class TimerDriver : public InterruptHandler, public Driver
    {
        Port8BitSlow commandPort;
        Port8BitSlow dataPort;

        uint32_t frequency; // ticks per second
        volatile uint32_t ticks;

    public:
        TimerDriver(InterruptManager* manager, uint32_t frequency = 100);
        ~TimerDriver();
        virtual uint32_t HandleInterrupt(uint32_t esp);
        virtual void Activate();

        uint32_t Ticks();
        uint32_t Frequency();
    };

#endif

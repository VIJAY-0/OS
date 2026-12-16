#ifndef __SERIAL_H
#define __SERIAL_H

#include <common/types.h>
#include <hardware communication/port.h>

    class SerialPort
    {
        uint16_t portBase;

    public:
        SerialPort(uint16_t portBase);

        void WriteByte(uint8_t data);
        void WriteString(const char* str);
    };

    extern SerialPort serialPort;

#endif

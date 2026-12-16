
#include <drivers/serial.h>


SerialPort::SerialPort(uint16_t portBase)
: portBase(portBase)
{
    Port8BitSlow interruptEnablePort(portBase + 1);
    Port8BitSlow fifoControlPort(portBase + 2);
    Port8BitSlow lineControlPort(portBase + 3);
    Port8BitSlow modemControlPort(portBase + 4);
    Port8BitSlow dataPort(portBase);

    interruptEnablePort.Write(0x00); // disable serial interrupts
    lineControlPort.Write(0x80);     // enable DLAB (baud rate divisor)
    dataPort.Write(0x01);            // divisor low: 115200 baud
    interruptEnablePort.Write(0x00); // divisor high
    lineControlPort.Write(0x03);     // 8 bits, no parity, one stop bit
    fifoControlPort.Write(0xC7);     // enable/clear FIFO, 14-byte threshold
    modemControlPort.Write(0x0B);    // IRQs disabled, RTS/DSR set
}

void SerialPort::WriteByte(uint8_t data)
{
    Port8BitSlow dataPort(portBase);
    Port8Bit lineStatusPort(portBase + 5);

    while((lineStatusPort.Read() & 0x20) == 0)
    {
        // wait until the transmit holding register is empty
    }
    dataPort.Write(data);
}

void SerialPort::WriteString(const char* str)
{
    for(int i = 0; str[i] != '\0'; ++i)
        WriteByte((uint8_t)str[i]);
}

// COM1
SerialPort serialPort(0x3F8);

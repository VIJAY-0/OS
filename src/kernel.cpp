#include <common/types.h>
#include <hardware communication/gdt.h>
#include <hardware communication/interrupts.h>
#include <drivers/keyboard.h>
#include <drivers/mouse.h>
#include <drivers/timer.h>
#include <drivers/driver.h>
#include <drivers/serial.h>
#include <MemoryManagement/PhysicalMemoryManager.h>
#include <stdarg.h>


// kermel main


static uint16_t* const VideoMemory = (uint16_t*)0xb8000;
static uint8_t x = 0, y = 0;
static PhysicalMemoryManager memoryManager;

static void PutChar(char c)
{
    if(c == '\n')
        serialPort.WriteByte('\r'); // serial terminals need CR before LF
    serialPort.WriteByte((uint8_t)c);

    switch(c)
    {
        case '\n':
            x = 0;
            y++;
            break;
        case '\r':
            x = 0;
            break;
        default:
            VideoMemory[80*y+x] = (VideoMemory[80*y+x] & 0xFF00) | (uint8_t)c;
            x++;
            break;
    }

    if(x >= 80)
    {
        x = 0;
        y++;
    }

    if(y >= 25)
    {
        for(y = 0; y < 25; y++)
            for(x = 0; x < 80; x++)
                VideoMemory[80*y+x] = (VideoMemory[80*y+x] & 0xFF00) | ' ';
        x = 0;
        y = 0;
    }
}

static void PrintString(const char* str)
{
    for(int i = 0; str[i] != '\0'; ++i)
        PutChar(str[i]);
}

static void PrintUnsigned(uint32_t value, uint32_t base, bool uppercase)
{
    char buffer[32];
    int i = 0;
    const char* digits = uppercase ? "0123456789ABCDEF" : "0123456789abcdef";

    if(value == 0)
        buffer[i++] = '0';

    while(value > 0)
    {
        buffer[i++] = digits[value % base];
        value /= base;
    }

    while(i > 0)
        PutChar(buffer[--i]);
}

static void PrintSigned(int32_t value)
{
    if(value < 0)
    {
        PutChar('-');
        PrintUnsigned(0u - (uint32_t)value, 10, false);
    }
    else
        PrintUnsigned((uint32_t)value, 10, false);
}

// Supports %d %i %u %x %X %c %s %p %%
void printf(const char* format, ...)
{
    va_list args;
    va_start(args, format);

    for(int i = 0; format[i] != '\0'; ++i)
    {
        if(format[i] != '%')
        {
            PutChar(format[i]);
            continue;
        }

        char specifier = format[++i];

        switch(specifier)
        {
            case 'd':
            case 'i':
                PrintSigned(va_arg(args, int));
                break;
            case 'u':
                PrintUnsigned(va_arg(args, uint32_t), 10, false);
                break;
            case 'x':
                PrintUnsigned(va_arg(args, uint32_t), 16, false);
                break;
            case 'X':
                PrintUnsigned(va_arg(args, uint32_t), 16, true);
                break;
            case 'c':
                PutChar((char)va_arg(args, int));
                break;
            case 's':
                PrintString(va_arg(args, const char*));
                break;
            case 'p':
                PutChar('0');
                PutChar('x');
                PrintUnsigned((uint32_t)va_arg(args, void*), 16, false);
                break;
            case '%':
                PutChar('%');
                break;
            case '\0':
                va_end(args);
                return;
            default:
                PutChar('%');
                PutChar(specifier);
                break;
        }
    }

    va_end(args);
}



void ClearScreen()
{
    static uint16_t* VideoMemory = (uint16_t*)0xb8000;

    for(int i = 0; i < 80 * 25; ++i)
        VideoMemory[i] = 0x0F20; // light grey space on black
}


typedef void (*constructor)();
extern "C" constructor start_ctors;
extern "C" constructor end_ctors;
extern "C" void callConstructors()
{
    for(constructor* i = &start_ctors; i != &end_ctors; i++)
        (*i)();
}



extern "C" void kernelMain(const void* multiboot_structure, uint32_t multiboot_magic)
{
    ClearScreen();
    printf("hello .....\n");
    printf("Multiboot magic: %x\n", multiboot_magic);
    printf("Multiboot info:  %x\n", (uint32_t)multiboot_structure);

    if(!memoryManager.Initialize(multiboot_structure, multiboot_magic))
    {
        printf("PMM initialization failed - halting\n");
        while(1)
            asm volatile("cli; hlt");
    }

    {
        uint32_t freeBefore = memoryManager.FreeFrames();
        uint32_t frames[8];
        bool ok = true;

        for(int i = 0; i < 8; ++i)
        {
            frames[i] = memoryManager.AllocateFrame();
            if(frames[i] == 0 || (frames[i] & 0xFFF) != 0)
                ok = false;
            for(int j = 0; j < i; ++j)
                if(frames[i] == frames[j])
                    ok = false;
        }

        for(int i = 0; i < 8; ++i)
            if(frames[i] != 0)
                memoryManager.FreeFrame(frames[i]);

        if(memoryManager.FreeFrames() != freeBefore)
            ok = false;

        printf("PMM self-test: %s (first=0x%x, free=%u)\n",
            ok ? "PASS" : "FAIL", frames[0], memoryManager.FreeFrames());
    }

    GlobalDescriptorTable gdt;
    printf("GDT Loaded...\n");

    InterruptManager interrupts(0x20, &gdt);
    printf("IDTM instanstiated...\n");


    DriverManager drvManager;
    
        KeyboardDriver keyboard(&interrupts);
        printf("KeyBoard Driver instanstiated\n");
        drvManager.AddDriver(&keyboard);
        
        MouseDriver mouse(&interrupts);
        drvManager.AddDriver(&mouse);
        printf("Mouse Driver instanstiated\n");

        TimerDriver timer(&interrupts, 100);
        drvManager.AddDriver(&timer);
        printf("Timer Driver instanstiated\n");

        drvManager.ActivateAll();


    interrupts.Activate();
    
    printf("Interrupts Started\n");
    while(1);
}


#include <hardware communication/interrupts.h>

void printf(const char* str, ...);


// Assembly exception stubs (src/interruptstubs.s). They push a uniform frame:
// vector, error code, eip, cs, eflags (plus ss/useresp on privilege change).
extern "C" {
#define DECLARE_EXCEPTION_STUB(n) void exception_stub_##n();
DECLARE_EXCEPTION_STUB(0)  DECLARE_EXCEPTION_STUB(1)  DECLARE_EXCEPTION_STUB(2)  DECLARE_EXCEPTION_STUB(3)
DECLARE_EXCEPTION_STUB(4)  DECLARE_EXCEPTION_STUB(5)  DECLARE_EXCEPTION_STUB(6)  DECLARE_EXCEPTION_STUB(7)
DECLARE_EXCEPTION_STUB(8)  DECLARE_EXCEPTION_STUB(9)  DECLARE_EXCEPTION_STUB(10) DECLARE_EXCEPTION_STUB(11)
DECLARE_EXCEPTION_STUB(12) DECLARE_EXCEPTION_STUB(13) DECLARE_EXCEPTION_STUB(14) DECLARE_EXCEPTION_STUB(15)
DECLARE_EXCEPTION_STUB(16) DECLARE_EXCEPTION_STUB(17) DECLARE_EXCEPTION_STUB(18) DECLARE_EXCEPTION_STUB(19)
DECLARE_EXCEPTION_STUB(20) DECLARE_EXCEPTION_STUB(21) DECLARE_EXCEPTION_STUB(22) DECLARE_EXCEPTION_STUB(23)
DECLARE_EXCEPTION_STUB(24) DECLARE_EXCEPTION_STUB(25) DECLARE_EXCEPTION_STUB(26) DECLARE_EXCEPTION_STUB(27)
DECLARE_EXCEPTION_STUB(28) DECLARE_EXCEPTION_STUB(29) DECLARE_EXCEPTION_STUB(30) DECLARE_EXCEPTION_STUB(31)
#undef DECLARE_EXCEPTION_STUB
}

typedef void (*ExceptionStub)();
static ExceptionStub exceptionStubs[32] = {
    exception_stub_0,  exception_stub_1,  exception_stub_2,  exception_stub_3,
    exception_stub_4,  exception_stub_5,  exception_stub_6,  exception_stub_7,
    exception_stub_8,  exception_stub_9,  exception_stub_10, exception_stub_11,
    exception_stub_12, exception_stub_13, exception_stub_14, exception_stub_15,
    exception_stub_16, exception_stub_17, exception_stub_18, exception_stub_19,
    exception_stub_20, exception_stub_21, exception_stub_22, exception_stub_23,
    exception_stub_24, exception_stub_25, exception_stub_26, exception_stub_27,
    exception_stub_28, exception_stub_29, exception_stub_30, exception_stub_31
};

// Layout of the saved stack frame at the pointer passed to HandleInterrupt.
struct TrapFrame
{
    uint32_t gs, fs, es, ds;
    uint32_t edi, esi, ebp, savedEsp, ebx, edx, ecx, eax;
    uint32_t interrupt, errorCode;
    uint32_t eip, cs, eflags;
};

static const char* ExceptionName(uint32_t interrupt)
{
    switch(interrupt)
    {
        case 0:  return "Divide Error (#DE)";
        case 1:  return "Debug (#DB)";
        case 2:  return "Non-Maskable Interrupt";
        case 3:  return "Breakpoint (#BP)";
        case 4:  return "Overflow (#OF)";
        case 5:  return "Bound Range Exceeded (#BR)";
        case 6:  return "Invalid Opcode (#UD)";
        case 7:  return "Device Not Available (#NM)";
        case 8:  return "Double Fault (#DF)";
        case 9:  return "Coprocessor Segment Overrun";
        case 10: return "Invalid TSS (#TS)";
        case 11: return "Segment Not Present (#NP)";
        case 12: return "Stack-Segment Fault (#SS)";
        case 13: return "General Protection Fault (#GP)";
        case 14: return "Page Fault (#PF)";
        case 16: return "x87 Floating-Point Exception (#MF)";
        case 17: return "Alignment Check (#AC)";
        case 18: return "Machine Check (#MC)";
        case 19: return "SIMD Floating-Point Exception (#XM)";
        case 20: return "Virtualization Exception (#VE)";
        case 21: return "Control Protection Exception (#CP)";
        default: return "Reserved / Unknown";
    }
}

static void KernelPanic(TrapFrame* frame)
{
    asm volatile("cli");

    printf("\n");
    printf("==================== KERNEL PANIC ====================\n");
    printf("Exception 0x%x: %s\n", frame->interrupt, ExceptionName(frame->interrupt));
    printf("Error code: 0x%x\n", frame->errorCode);
    printf("EIP=0x%x CS=0x%x EFLAGS=0x%x\n", frame->eip, frame->cs, frame->eflags);

    if(frame->interrupt == 14)
    {
        uint32_t cr2;
        asm volatile("mov %%cr2, %0" : "=r" (cr2));
        printf("CR2=0x%x  (%s%s%s)\n", cr2,
            (frame->errorCode & 0x1) ? "protection-violation " : "not-present ",
            (frame->errorCode & 0x2) ? "write " : "read ",
            (frame->errorCode & 0x4) ? "user" : "kernel");
    }

    printf("EAX=0x%x EBX=0x%x ECX=0x%x EDX=0x%x\n",
        frame->eax, frame->ebx, frame->ecx, frame->edx);
    printf("ESI=0x%x EDI=0x%x EBP=0x%x ESP=0x%x\n",
        frame->esi, frame->edi, frame->ebp, frame->savedEsp);
    printf("System halted.\n");

    for(;;)
        asm volatile("cli; hlt");
}





InterruptHandler::InterruptHandler(InterruptManager* interruptManager, uint8_t InterruptNumber)
{
    this->InterruptNumber = InterruptNumber;
    this->interruptManager = interruptManager;
    interruptManager->handlers[InterruptNumber] = this;
}

InterruptHandler::~InterruptHandler()
{
    if(interruptManager->handlers[InterruptNumber] == this)
        interruptManager->handlers[InterruptNumber] = 0;
}

uint32_t InterruptHandler::HandleInterrupt(uint32_t esp)
{
    return esp;
}










InterruptManager::GateDescriptor InterruptManager::interruptDescriptorTable[256];
InterruptManager* InterruptManager::ActiveInterruptManager = 0;




void InterruptManager::SetInterruptDescriptorTableEntry(uint8_t interrupt,
    uint16_t CodeSegment, void (*handler)(), uint8_t DescriptorPrivilegeLevel, uint8_t DescriptorType)
{
    // address of pointer to code segment (relative to global descriptor table)
    // and address of the handler (relative to segment)
    interruptDescriptorTable[interrupt].handlerAddressLowBits = ((uint32_t) handler) & 0xFFFF;
    interruptDescriptorTable[interrupt].handlerAddressHighBits = (((uint32_t) handler) >> 16) & 0xFFFF;
    interruptDescriptorTable[interrupt].gdt_codeSegmentSelector = CodeSegment;

    const uint8_t IDT_DESC_PRESENT = 0x80;
    interruptDescriptorTable[interrupt].access = IDT_DESC_PRESENT | ((DescriptorPrivilegeLevel & 3) << 5) | DescriptorType;
    interruptDescriptorTable[interrupt].reserved = 0;
}


InterruptManager::InterruptManager(uint16_t hardwareInterruptOffset, GlobalDescriptorTable* globalDescriptorTable)
    : programmableInterruptControllerMasterCommandPort(0x20),
      programmableInterruptControllerMasterDataPort(0x21),
      programmableInterruptControllerSlaveCommandPort(0xA0),
      programmableInterruptControllerSlaveDataPort(0xA1)
{
    this->hardwareInterruptOffset = hardwareInterruptOffset;
    uint32_t CodeSegment = globalDescriptorTable->CodeSegmentSelector();

    const uint8_t IDT_INTERRUPT_GATE = 0xE;
    for(uint8_t i = 255; i > 0; --i)
    {
        SetInterruptDescriptorTableEntry(i, CodeSegment, &InterruptIgnore, 0, IDT_INTERRUPT_GATE);
        handlers[i] = 0;
    }
    SetInterruptDescriptorTableEntry(0, CodeSegment, &InterruptIgnore, 0, IDT_INTERRUPT_GATE);
    handlers[0] = 0;

    // CPU exceptions 0-31
    for(uint8_t i = 0; i < 32; ++i)
        SetInterruptDescriptorTableEntry(i, CodeSegment, exceptionStubs[i], 0, IDT_INTERRUPT_GATE);


    SetInterruptDescriptorTableEntry(hardwareInterruptOffset + 0x00, CodeSegment, &HandleInterruptRequest0x00, 0, IDT_INTERRUPT_GATE);
    SetInterruptDescriptorTableEntry(hardwareInterruptOffset + 0x01, CodeSegment, &HandleInterruptRequest0x01, 0, IDT_INTERRUPT_GATE);
    SetInterruptDescriptorTableEntry(hardwareInterruptOffset + 0x0C, CodeSegment, &HandleInterruptRequest0x0C, 0, IDT_INTERRUPT_GATE);
   
    programmableInterruptControllerMasterCommandPort.Write(0x11);
    programmableInterruptControllerSlaveCommandPort.Write(0x11);

    // remap
    programmableInterruptControllerMasterDataPort.Write(hardwareInterruptOffset);
    programmableInterruptControllerSlaveDataPort.Write(hardwareInterruptOffset+8);

    programmableInterruptControllerMasterDataPort.Write(0x04);
    programmableInterruptControllerSlaveDataPort.Write(0x02);

    programmableInterruptControllerMasterDataPort.Write(0x01);
    programmableInterruptControllerSlaveDataPort.Write(0x01);

    programmableInterruptControllerMasterDataPort.Write(0x00);
    programmableInterruptControllerSlaveDataPort.Write(0x00);

    InterruptDescriptorTablePointer idt_pointer;
    idt_pointer.size  = 256*sizeof(GateDescriptor) - 1;
    idt_pointer.base  = (uint32_t)interruptDescriptorTable;
    asm volatile("lidt %0" : : "m" (idt_pointer));
}

InterruptManager::~InterruptManager()
{
    Deactivate();
}

uint16_t InterruptManager::HardwareInterruptOffset()
{
    return hardwareInterruptOffset;
}

void InterruptManager::Activate()
{
    if(ActiveInterruptManager != 0)
        ActiveInterruptManager->Deactivate();

    ActiveInterruptManager = this;
    asm("sti");
}

void InterruptManager::Deactivate()
{
    if(ActiveInterruptManager == this)
    {
        ActiveInterruptManager = 0;
        asm("cli");
    }
}

uint32_t InterruptManager::HandleInterrupt(uint8_t interrupt, uint32_t esp)
{
    if(ActiveInterruptManager != 0)
        return ActiveInterruptManager->DoHandleInterrupt(interrupt, esp);
    return esp;
}


uint32_t InterruptManager::DoHandleInterrupt(uint8_t interrupt, uint32_t esp)
{
    // Vectors 0-31 are CPU exceptions: report and halt.
    if(interrupt < 32)
    {
        KernelPanic((TrapFrame*)esp);
        return esp;
    }

    if(handlers[interrupt] != 0)
    {
        esp = handlers[interrupt]->HandleInterrupt(esp);
    }
    else if(interrupt != hardwareInterruptOffset)
    {
        char* foo = "UNHANDLED INTERRUPT 0x00";
        char* hex = "0123456789ABCDEF";
        foo[22] = hex[(interrupt >> 4) & 0xF];
        foo[23] = hex[interrupt & 0xF];
        printf(foo);
    }

    // hardware interrupts must be acknowledged
    if(hardwareInterruptOffset <= interrupt && interrupt < hardwareInterruptOffset+16)
    {
        programmableInterruptControllerMasterCommandPort.Write(0x20);
        if(hardwareInterruptOffset + 8 <= interrupt)
            programmableInterruptControllerSlaveCommandPort.Write(0x20);
    }

    return esp;
}















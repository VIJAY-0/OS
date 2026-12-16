#include <MemoryManagement/PhysicalMemoryManager.h>
#include <MemoryManagement/Multiboot.h>

void printf(const char* format, ...);

extern "C" uint8_t kernel_end[];

static uint32_t CStringLength(const char* str)
{
    uint32_t len = 0;
    while(str[len] != '\0')
        len++;
    return len;
}

PhysicalMemoryManager::PhysicalMemoryManager()
: totalFrames(0), freeFrames(0), nextHint(0)
{
    for(uint32_t i = 0; i < MaxFrames / 32; ++i)
        bitmap[i] = 0xFFFFFFFF;
}

bool PhysicalMemoryManager::TestBit(uint32_t frame) const
{
    return (bitmap[frame >> 5] & (1u << (frame & 31))) != 0;
}

void PhysicalMemoryManager::SetBit(uint32_t frame)
{
    bitmap[frame >> 5] |= (1u << (frame & 31));
}

void PhysicalMemoryManager::ClearBit(uint32_t frame)
{
    bitmap[frame >> 5] &= ~(1u << (frame & 31));
}

// Only frames that are completely inside the range are freed.
void PhysicalMemoryManager::MarkRangeFree(uint64_t base, uint64_t length)
{
    const uint64_t maxBytes = (uint64_t)MaxFrames * PageSize;
    if(base >= maxBytes || length == 0)
        return;

    uint64_t end = base + length;
    if(end < base || end > maxBytes)
        end = maxBytes;

    uint64_t firstFrame = (base + PageSize - 1) / PageSize;
    uint64_t lastFrame = end / PageSize; // exclusive
    for(uint64_t frame = firstFrame; frame < lastFrame; ++frame)
        ClearBit((uint32_t)frame);
}

// Every frame touched by the range is marked used.
void PhysicalMemoryManager::MarkRangeUsed(uint64_t base, uint64_t length)
{
    const uint64_t maxBytes = (uint64_t)MaxFrames * PageSize;
    if(base >= maxBytes || length == 0)
        return;

    uint64_t end = base + length;
    if(end < base || end > maxBytes)
        end = maxBytes;

    uint64_t firstFrame = base / PageSize;
    uint64_t lastFrame = (end + PageSize - 1) / PageSize; // exclusive
    if(lastFrame > MaxFrames)
        lastFrame = MaxFrames;
    for(uint64_t frame = firstFrame; frame < lastFrame; ++frame)
        SetBit((uint32_t)frame);
}

uint32_t PhysicalMemoryManager::CountFree() const
{
    uint32_t count = 0;
    for(uint32_t i = 0; i < MaxFrames / 32; ++i)
    {
        uint32_t available = ~bitmap[i];
        while(available != 0)
        {
            available &= available - 1;
            count++;
        }
    }
    return count;
}

bool PhysicalMemoryManager::Initialize(const void* multibootInfo, uint32_t multibootMagic)
{
    totalFrames = 0;
    freeFrames = 0;
    nextHint = 0;
    for(uint32_t i = 0; i < MaxFrames / 32; ++i)
        bitmap[i] = 0xFFFFFFFF;

    if(multibootMagic != MULTIBOOT_BOOTLOADER_MAGIC)
    {
        printf("PMM: bad multiboot magic 0x%x\n", multibootMagic);
        return false;
    }
    if(multibootInfo == 0)
    {
        printf("PMM: no multiboot info\n");
        return false;
    }

    const MultibootInfo* info = (const MultibootInfo*)multibootInfo;
    const uint64_t maxBytes = (uint64_t)MaxFrames * PageSize;
    uint64_t highestByte = 0;

    if((info->flags & MULTIBOOT_INFO_MEM_MAP) && info->mmap_length > 0 && info->mmap_addr != 0)
    {
        uint32_t offset = 0;
        while(offset + sizeof(uint32_t) <= info->mmap_length)
        {
            const MultibootMmapEntry* entry =
                (const MultibootMmapEntry*)(info->mmap_addr + offset);

            uint32_t entrySize = entry->size + 4;
            if(entrySize < sizeof(MultibootMmapEntry) || offset + entrySize > info->mmap_length)
                break;

            if(entry->type == MULTIBOOT_MEMORY_AVAILABLE && entry->len > 0)
            {
                MarkRangeFree(entry->addr, entry->len);

                uint64_t end = entry->addr + entry->len;
                if(end < entry->addr || end > maxBytes)
                    end = maxBytes;
                if(entry->addr < maxBytes && end > highestByte)
                    highestByte = end;
            }

            offset += entrySize;
        }
    }
    else if(info->flags & MULTIBOOT_INFO_MEMORY)
    {
        // Fallback: mem_upper is KiB of RAM above 1 MiB.
        uint64_t upperBytes = (uint64_t)info->mem_upper * 1024;
        MarkRangeFree(0x100000, upperBytes);

        highestByte = 0x100000 + upperBytes;
        if(highestByte < 0x100000 || highestByte > maxBytes)
            highestByte = maxBytes;
    }
    else
    {
        printf("PMM: bootloader provided no memory information\n");
        return false;
    }

    if(highestByte == 0)
    {
        printf("PMM: no available memory reported\n");
        return false;
    }

    uint64_t total = (highestByte + PageSize - 1) / PageSize;
    if(total > MaxFrames)
        total = MaxFrames;
    totalFrames = (uint32_t)total;

    // Reserve low 1 MiB (BIOS, VGA, multiboot info, etc.)
    MarkRangeUsed(0, 0x100000);

    // Reserve the kernel image (includes the boot stack in .bss).
    uint32_t kernelEndAligned = ((uint32_t)kernel_end + PageSize - 1) & ~(PageSize - 1);
    MarkRangeUsed(0x100000, kernelEndAligned - 0x100000);

    // Reserve bootloader-provided structures in case they live above 1 MiB.
    MarkRangeUsed((uint32_t)multibootInfo, sizeof(MultibootInfo));

    if((info->flags & MULTIBOOT_INFO_MEM_MAP) && info->mmap_length > 0 && info->mmap_addr != 0)
        MarkRangeUsed(info->mmap_addr, info->mmap_length);

    if((info->flags & MULTIBOOT_INFO_CMDLINE) && info->cmdline != 0)
    {
        const char* cmdline = (const char*)info->cmdline;
        MarkRangeUsed(info->cmdline, CStringLength(cmdline) + 1);
    }

    if((info->flags & MULTIBOOT_INFO_MODS) && info->mods_count > 0 && info->mods_addr != 0)
    {
        MarkRangeUsed(info->mods_addr, info->mods_count * sizeof(MultibootModule));
        const MultibootModule* mods = (const MultibootModule*)info->mods_addr;
        for(uint32_t i = 0; i < info->mods_count; ++i)
        {
            if(mods[i].mod_end > mods[i].mod_start)
                MarkRangeUsed(mods[i].mod_start, mods[i].mod_end - mods[i].mod_start);
            if(mods[i].string != 0)
            {
                const char* str = (const char*)mods[i].string;
                MarkRangeUsed(mods[i].string, CStringLength(str) + 1);
            }
        }
    }

    freeFrames = CountFree();

    uint32_t totalMiB = totalFrames / 256; // frames * 4 KiB / 1 MiB
    uint32_t freeMiB = freeFrames / 256;
    printf("PMM: %u MiB addressable, %u frames free (%u MiB)\n",
        totalMiB, freeFrames, freeMiB);

    return freeFrames > 0;
}

uint32_t PhysicalMemoryManager::AllocateFrame()
{
    if(freeFrames == 0)
        return 0;

    const uint32_t words = MaxFrames / 32;
    uint32_t startWord = nextHint >> 5;

    for(uint32_t pass = 0; pass < 2; ++pass)
    {
        uint32_t begin = (pass == 0) ? startWord : 0;
        uint32_t end = (pass == 0) ? words : startWord;

        for(uint32_t w = begin; w < end; ++w)
        {
            uint32_t available = ~bitmap[w];
            if(available == 0)
                continue;

            uint32_t bit = (uint32_t)__builtin_ctz(available);
            uint32_t frame = (w << 5) + bit;
            if(frame >= MaxFrames)
                continue;

            SetBit(frame);
            freeFrames--;
            nextHint = (frame + 1 < MaxFrames) ? frame + 1 : 0;
            return frame * PageSize;
        }
    }

    return 0;
}

void PhysicalMemoryManager::FreeFrame(uint32_t physicalAddress)
{
    if((physicalAddress & (PageSize - 1)) != 0)
        return;

    uint32_t frame = physicalAddress / PageSize;
    if(frame >= MaxFrames)
        return;

    // Never free low memory or the kernel image.
    uint32_t kernelEndAligned = ((uint32_t)kernel_end + PageSize - 1) & ~(PageSize - 1);
    if(physicalAddress < kernelEndAligned)
        return;

    if(!TestBit(frame))
        return; // already free

    ClearBit(frame);
    freeFrames++;
    if(frame < nextHint)
        nextHint = frame;
}

uint32_t PhysicalMemoryManager::TotalFrames() const
{
    return totalFrames;
}

uint32_t PhysicalMemoryManager::FreeFrames() const
{
    return freeFrames;
}

bool PhysicalMemoryManager::IsAllocated(uint32_t physicalAddress) const
{
    if((physicalAddress & (PageSize - 1)) != 0)
        return false;

    uint32_t frame = physicalAddress / PageSize;
    if(frame >= MaxFrames)
        return false;

    return TestBit(frame);
}

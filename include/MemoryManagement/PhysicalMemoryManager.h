#ifndef __PHYSICALMEMORYMANAGER_H
#define __PHYSICALMEMORYMANAGER_H

#include <common/types.h>

class PhysicalMemoryManager
{
public:
    static const uint32_t PageSize = 4096;
    static const uint32_t MaxFrames = 1024 * 1024; // 4 GiB

private:
    // One bit per frame: 1 = used/reserved, 0 = free.
    uint32_t bitmap[MaxFrames / 32];

    uint32_t totalFrames;
    uint32_t freeFrames;
    uint32_t nextHint;

    bool TestBit(uint32_t frame) const;
    void SetBit(uint32_t frame);
    void ClearBit(uint32_t frame);
    void MarkRangeFree(uint64_t base, uint64_t length);
    void MarkRangeUsed(uint64_t base, uint64_t length);
    uint32_t CountFree() const;

public:
    PhysicalMemoryManager();
    bool Initialize(const void* multibootInfo, uint32_t multibootMagic);

    uint32_t AllocateFrame(); // returns physical address, 0 if out of memory
    void FreeFrame(uint32_t physicalAddress);

    uint32_t TotalFrames() const;
    uint32_t FreeFrames() const;
    bool IsAllocated(uint32_t physicalAddress) const;
};

#endif

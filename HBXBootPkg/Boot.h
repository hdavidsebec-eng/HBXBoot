#ifndef HBX_BOOT_H
#define HBX_BOOT_H

#include <Uefi.h>

#define HBX_MAX_ENTRIES 64
#define HBX_NAME_LENGTH 80
#define HBX_PATH_LENGTH 512
typedef struct {
    UINT16 Number;
    CHAR16 Name[HBX_NAME_LENGTH];
    CHAR16 Path[HBX_PATH_LENGTH];
    EFI_HANDLE DeviceHandle;
    BOOLEAN FromNvram;
} HBX_BOOT_ENTRY;

EFI_STATUS BootDetect(
    EFI_SYSTEM_TABLE *ST,
    EFI_HANDLE ImageHandle,
    HBX_BOOT_ENTRY *Entries,
    UINTN Capacity,
    UINTN *Count
);
EFI_STATUS BootLaunch(EFI_SYSTEM_TABLE *ST, EFI_HANDLE ParentHandle, UINT16 Number);

#endif
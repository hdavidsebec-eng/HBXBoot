#include <Uefi.h>
EFI_STATUS EFIAPI UefiMain(
    IN EFI_HANDLE ImageHandle,
    IN EFI_SYSTEM_TABLE *SystemTable
)
{
    UINTN EventIndex;
    (VOID)ImageHandle;
    SystemTable->ConOut->ClearScreen(SystemTable->ConOut);
    SystemTable->ConOut->OutputString(SystemTable->ConOut, L"HBXBoot v0.1.0-alpha\r\n" L"UEFI x86-64\r\n\r\n" L"Boot manager initialized successfully.\r\n" L"Press any key to exit.\r\n");
    SystemTable->BootServices->WaitForEvent(1, &SystemTable->ConIn->WaitForKey, &EventIndex);
    return EFI_SUCCESS;
}
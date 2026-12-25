#include <Uefi.h>

EFI_STATUS EFIAPI UefiMain(
    EFI_HANDLE ImageHandle,
    EFI_SYSTEM_TABLE *ST
)
{
    UINTN Index;

    (VOID)ImageHandle;

    ST->ConOut->ClearScreen(ST->ConOut);

    ST->ConOut->OutputString(
        ST->ConOut,
        L"HBXBoot launch test\r\n\r\n"
        L"Second EFI application started!\r\n"
        L"Press any key to return.\r\n"
    );

    ST->BootServices->WaitForEvent(
        1,
        &ST->ConIn->WaitForKey,
        &Index
    );

    return EFI_SUCCESS;
}
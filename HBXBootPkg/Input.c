#include "Input.h"

EFI_STATUS InputRead(
    EFI_SYSTEM_TABLE *ST,
    EFI_INPUT_KEY *Key
)
{
    EFI_STATUS Status;
    UINTN Index;

    do {
        Status = ST->BootServices->WaitForEvent(
            1, &ST->ConIn->WaitForKey, &Index
        );

        if (EFI_ERROR(Status))
            return Status;

        Status = ST->ConIn->ReadKeyStroke(
            ST->ConIn, Key
        );

    } while (Status == EFI_NOT_READY);

    return Status;
}

UINTN InputMove(
    UINTN Selected,
    UINTN Count,
    UINT16 ScanCode
)
{
    if (Count == 0)
        return 0;

    switch (ScanCode) {

        case SCAN_LEFT:
        case SCAN_UP:
            return Selected == 0
                ? Count - 1
                : Selected - 1;

        case SCAN_RIGHT:
        case SCAN_DOWN:
            return (Selected + 1) % Count;

        default:
            return Selected;
    }
}
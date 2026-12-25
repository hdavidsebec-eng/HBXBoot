#include <Uefi.h>
#include "Boot.h"
#include "Input.h"

static HBX_BOOT_ENTRY Entries[HBX_MAX_ENTRIES];

static EFI_STATUS RunMenu(
    EFI_HANDLE ImageHandle,
    EFI_SYSTEM_TABLE *ST
)
{
    UINTN Count = 0;
    UINTN Selected = 0;
    UINTN I, Start;
    EFI_INPUT_KEY Key;
    EFI_STATUS Status;

    (VOID)ImageHandle;

    Status = BootDetect(
    ST, ImageHandle, Entries, HBX_MAX_ENTRIES, &Count
);

    if (EFI_ERROR(Status))
        Count = 0;

    while (TRUE) {
        ST->ConOut->ClearScreen(ST->ConOut);

        ST->ConOut->OutputString(
            ST->ConOut,
            L"HBXBoot v0.2.0-alpha\r\n"
            L"Available boot options\r\n\r\n"
        );

        if (Count == 0)
            ST->ConOut->OutputString(
                ST->ConOut,
                L"No boot options found.\r\n"
            );

        Start = Selected >= 10
            ? Selected - 9 : 0;

        for (I = Start;
             I < Count && I < Start + 10;
             I++)
        {
            if (I == Selected) {
                ST->ConOut->SetAttribute(
                    ST->ConOut,
                    EFI_TEXT_ATTR(EFI_WHITE, EFI_BLUE)
                );

                ST->ConOut->OutputString(
                    ST->ConOut, L"> "
                );
            } else {
                ST->ConOut->OutputString(
                    ST->ConOut, L"  "
                );
            }

            ST->ConOut->OutputString(
                ST->ConOut, Entries[I].Name
            );

            ST->ConOut->SetAttribute(
                ST->ConOut,
                EFI_TEXT_ATTR(EFI_LIGHTGRAY, EFI_BLACK)
            );

            ST->ConOut->OutputString(
                ST->ConOut, L"\r\n"
            );
        }

        ST->ConOut->OutputString(
            ST->ConOut,
            L"\r\nArrows: Navigate | ESC: Exit\r\n"
        );

        Status = InputRead(ST, &Key);

        if (EFI_ERROR(Status))
            return Status;

                if (Key.ScanCode == SCAN_ESC)
            break;

        if (Key.UnicodeChar == '\r' && Count > 0) {

            ST->ConOut->ClearScreen(ST->ConOut);

            Status = BootLaunch(
                ST,
                ImageHandle,
                Entries[Selected].Number
            );

            if (EFI_ERROR(Status)) {
                ST->ConOut->OutputString(
                    ST->ConOut,
                    L"Unable to launch this entry.\r\n"
                    L"Press any key to return.\r\n"
                );

                InputRead(ST, &Key);
            }

            continue;
        }

        Selected = InputMove(
            Selected,
            Count,
            Key.ScanCode
        );
    }

    return EFI_SUCCESS;
}
static EFI_GUID HbxGuardGuid = {
    0x7a216e93,
    0x4c68,
    0x4f92,
    {0x8a, 0x51, 0x3b, 0x9e,
     0x24, 0x70, 0xd1, 0x65}
};

static UINT8 GuardMarker = 1;

EFI_STATUS EFIAPI UefiMain(
    EFI_HANDLE ImageHandle,
    EFI_SYSTEM_TABLE *ST
)
{
    EFI_STATUS Status, Cleanup;
    EFI_HANDLE GuardHandle = NULL;
    VOID *Existing = NULL;

    Status = ST->BootServices->LocateProtocol(
        &HbxGuardGuid,
        NULL,
        &Existing
    );

    // Prevent a second HBXBoot instance.
    if (!EFI_ERROR(Status))
        return EFI_ALREADY_STARTED;

    if (Status != EFI_NOT_FOUND)
        return Status;

    Status = ST->BootServices->InstallProtocolInterface(
        &GuardHandle,
        &HbxGuardGuid,
        EFI_NATIVE_INTERFACE,
        &GuardMarker
    );

    if (EFI_ERROR(Status))
        return Status;

    Status = RunMenu(ImageHandle, ST);

    Cleanup = ST->BootServices->UninstallProtocolInterface(
        GuardHandle,
        &HbxGuardGuid,
        &GuardMarker
    );

    return EFI_ERROR(Status) ? Status : Cleanup;
}
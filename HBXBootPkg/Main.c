#include <Uefi.h>
#include "Boot.h"
#include "Input.h"

static HBX_BOOT_ENTRY Entries[HBX_MAX_ENTRIES];

EFI_STATUS EFIAPI UefiMain(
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
        ST, Entries, HBX_MAX_ENTRIES, &Count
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
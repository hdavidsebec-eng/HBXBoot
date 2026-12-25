#ifndef HBX_INPUT_H
#define HBX_INPUT_H
#include <Uefi.h>
EFI_STATUS InputRead(EFI_SYSTEM_TABLE *ST, EFI_INPUT_KEY *Key);
UINTN InputMove(UINTN Selected, UINTN Count, UINT16 ScanCode);
#endif
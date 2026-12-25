#ifndef HBX_GRAPHICS_H
#define HBX_GRAPHICS_H
#include <Uefi.h>
#include <Protocol/GraphicsOutput.h>
EFI_STATUS GraphicsInit(EFI_SYSTEM_TABLE *ST);
UINTN GraphicsWidth(VOID);
UINTN GraphicsHeight(VOID);
VOID FillRect(UINTN X, UINTN Y, UINTN W, UINTN H, UINT8 R, UINT8 G, UINT8 B);
#endif
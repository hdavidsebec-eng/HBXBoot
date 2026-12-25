#include "Graphics.h"

static EFI_GRAPHICS_OUTPUT_PROTOCOL *Gop;

EFI_STATUS GraphicsInit(EFI_SYSTEM_TABLE *ST)
{
    return ST->BootServices->LocateProtocol(
        &gEfiGraphicsOutputProtocolGuid,
        NULL,
        (VOID **)&Gop
    );
}

UINTN GraphicsWidth(VOID)
{
    return Gop->Mode->Info->HorizontalResolution;
}

UINTN GraphicsHeight(VOID)
{
    return Gop->Mode->Info->VerticalResolution;
}

VOID FillRect(
    UINTN X, UINTN Y,
    UINTN W, UINTN H,
    UINT8 R, UINT8 G, UINT8 B
)
{
    EFI_GRAPHICS_OUTPUT_BLT_PIXEL Color;

    Color.Red = R;
    Color.Green = G;
    Color.Blue = B;
    Color.Reserved = 0;

    if (X >= GraphicsWidth() ||
        Y >= GraphicsHeight())
        return;

    if (W > GraphicsWidth() - X)
        W = GraphicsWidth() - X;

    if (H > GraphicsHeight() - Y)
        H = GraphicsHeight() - Y;

    if (W == 0 || H == 0)
        return;

    Gop->Blt(
        Gop,
        &Color,
        EfiBltVideoFill,
        0, 0,
        X, Y,
        W, H,
        0
    );
}
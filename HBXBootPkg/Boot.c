#include "Boot.h"
#include <Protocol/LoadedImage.h>
#include <Guid/GlobalVariable.h>

static EFI_STATUS ReadVariable(
    EFI_SYSTEM_TABLE *ST,
    CHAR16 *Name,
    VOID **Data,
    UINTN *Size
)
{
    EFI_STATUS Status;

    *Size = 0;
    *Data = NULL;

    Status = ST->RuntimeServices->GetVariable(
        Name, &gEfiGlobalVariableGuid,
        NULL, Size, NULL
    );

    if (Status != EFI_BUFFER_TOO_SMALL)
        return Status;

    Status = ST->BootServices->AllocatePool(
        EfiLoaderData, *Size, Data
    );

    if (EFI_ERROR(Status))
        return Status;

    Status = ST->RuntimeServices->GetVariable(
        Name, &gEfiGlobalVariableGuid,
        NULL, Size, *Data
    );

    if (EFI_ERROR(Status)) {
        ST->BootServices->FreePool(*Data);
        *Data = NULL;
    }

    return Status;
}

EFI_STATUS BootDetect(
    EFI_SYSTEM_TABLE *ST,
    HBX_BOOT_ENTRY *Entries,
    UINTN Capacity,
    UINTN *Count
)
{
    EFI_STATUS Status;
    UINT16 *Order;
    UINTN OrderSize, I, J, Size, End;
    UINT8 *Data;
    CHAR16 Name[9];
    CONST CHAR16 Hex[] = L"0123456789ABCDEF";

    *Count = 0;

    Status = ReadVariable(
        ST, L"BootOrder",
        (VOID **)&Order, &OrderSize
    );

    if (EFI_ERROR(Status))
        return Status;

    for (I = 0;
         I < OrderSize / sizeof(UINT16)
         && *Count < Capacity;
         I++)
    {
        Name[0] = L'B';
        Name[1] = L'o';
        Name[2] = L'o';
        Name[3] = L't';

        for (J = 0; J < 4; J++)
            Name[7 - J] =
                Hex[(Order[I] >> (J * 4)) & 15];

        Name[8] = 0;

        Status = ReadVariable(
            ST, Name, (VOID **)&Data, &Size
        );

        if (EFI_ERROR(Status) || Data == NULL)
            continue;

        // Only active, visible boot options.
        if (Size >= 8 &&
            (Data[0] & 1) &&
            !(Data[0] & 8) &&
            !(Data[1] & 0x1F))
        {
            End = 6;

            while (End + 1 < Size &&
                   (Data[End] || Data[End + 1]))
                End += 2;

            if (End + 1 < Size && End > 6) {
                Entries[*Count].Number = Order[I];

                J = 0;

                while (J < HBX_NAME_LENGTH - 1 &&
                       6 + J * 2 < End)
                {
                    Entries[*Count].Name[J] =
                        (CHAR16)(Data[6 + J * 2] |
                        (Data[7 + J * 2] << 8));

                    J++;
                }

                Entries[*Count].Name[J] = 0;
                (*Count)++;
            }
        }

        ST->BootServices->FreePool(Data);
    }

    if (Order != NULL)
        ST->BootServices->FreePool(Order);

    return EFI_SUCCESS;
}
EFI_STATUS BootLaunch(
    EFI_SYSTEM_TABLE *ST,
    EFI_HANDLE ParentHandle,
    UINT16 Number
)
{
    EFI_STATUS Status;
    EFI_HANDLE Child = NULL;

    UINT8 *Data;
    UINTN Size, End, Offset, J, Length;
    UINTN PathSize, Position;

    UINT16 Current;
    UINTN CurrentSize = sizeof(Current);

    BOOLEAN FileFound = FALSE;
    BOOLEAN PathEnd = FALSE;

    CHAR16 Name[9] = {
        'B', 'o', 'o', 't',
        '0', '0', '0', '0', 0
    };

    CONST CHAR16 Hex[] = {
        '0','1','2','3','4','5','6','7',
        '8','9','A','B','C','D','E','F'
    };

    EFI_DEVICE_PATH_PROTOCOL *Path = NULL;
    EFI_LOADED_IMAGE_PROTOCOL *Loaded;

    // Prevent launching the current boot entry.
    Status = ST->RuntimeServices->GetVariable(
        L"BootCurrent",
        &gEfiGlobalVariableGuid,
        NULL,
        &CurrentSize,
        &Current
    );

    if (!EFI_ERROR(Status) &&
        CurrentSize == sizeof(Current) &&
        Current == Number)
        return EFI_ACCESS_DENIED;

    for (J = 0; J < 4; J++)
        Name[7 - J] =
            Hex[(Number >> (J * 4)) & 15];

    Status = ReadVariable(
        ST, Name, (VOID **)&Data, &Size
    );

    if (EFI_ERROR(Status))
        return Status;

    Status = EFI_LOAD_ERROR;

    if (Data == NULL)
        return Status;

    if (Size < 8)
        goto Cleanup;

    PathSize = Data[4] | (Data[5] << 8);

    End = 6;

    while (End + 1 < Size &&
           (Data[End] || Data[End + 1]))
        End += 2;

    if (End + 1 >= Size)
        goto Cleanup;

    Offset = End + 2;

    if (PathSize < 4 ||
        PathSize > Size - Offset)
        goto Cleanup;

    // Validate the device path.
    Position = 0;

    while (Position + 4 <= PathSize) {
        UINT8 *Node = Data + Offset + Position;

        Length = Node[2] | (Node[3] << 8);

        if (Length < 4 ||
            Length > PathSize - Position)
            goto Cleanup;

        if (Node[0] == 4 && Node[1] == 4)
            FileFound = TRUE;

        if (Node[0] == 0x7F) {
            PathEnd = Node[1] == 0xFF &&
                      Length == 4 &&
                      Position + Length == PathSize;
            break;
        }

        Position += Length;
    }

    // Only explicit EFI file paths for now.
    if (!FileFound || !PathEnd) {
        Status = EFI_UNSUPPORTED;
        goto Cleanup;
    }

    Status = ST->BootServices->AllocatePool(
        EfiLoaderData, PathSize, (VOID **)&Path
    );

    if (EFI_ERROR(Status))
        goto Cleanup;

    ST->BootServices->CopyMem(
        Path, Data + Offset, PathSize
    );

    Status = ST->BootServices->LoadImage(
        TRUE,
        ParentHandle,
        Path,
        NULL,
        0,
        &Child
    );

    if (EFI_ERROR(Status))
        goto Cleanup;

    Status = ST->BootServices->HandleProtocol(
        Child,
        &gEfiLoadedImageProtocolGuid,
        (VOID **)&Loaded
    );

    if (EFI_ERROR(Status))
        goto Cleanup;

    Offset += PathSize;

    if (Size - Offset > 0xFFFFFFFFU) {
        Status = EFI_UNSUPPORTED;
        goto Cleanup;
    }

    Loaded->LoadOptionsSize =
        (UINT32)(Size - Offset);

    Loaded->LoadOptions =
        Size > Offset ? Data + Offset : NULL;

    Status = ST->BootServices->StartImage(
        Child, NULL, NULL
    );

    Child = NULL;

Cleanup:

    if (Child != NULL)
        ST->BootServices->UnloadImage(Child);

    if (Path != NULL)
        ST->BootServices->FreePool(Path);

    ST->BootServices->FreePool(Data);

    return Status;
}
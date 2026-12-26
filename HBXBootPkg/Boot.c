#include "Boot.h"
#include <Protocol/LoadedImage.h>
#include <Guid/GlobalVariable.h>
#include <Protocol/SimpleFileSystem.h>
#include <Guid/FileInfo.h>
#include <Library/BaseLib.h>
#include <Protocol/DevicePath.h>
#include <Library/DevicePathLib.h>
#include <Library/BaseMemoryLib.h>
typedef struct {
    CONST CHAR16 *Name;
    CHAR16 *Path;
} HBX_KNOWN_LOADER;

static CONST HBX_KNOWN_LOADER KnownLoaders[] = {
    {
        L"Windows Boot Manager",
        L"\\EFI\\Microsoft\\Boot\\bootmgfw.efi"
    },
    {
        L"Ubuntu",
        L"\\EFI\\ubuntu\\shimx64.efi"
    },
    {
        L"Debian",
        L"\\EFI\\debian\\grubx64.efi"
    },
    {
        L"Fedora",
        L"\\EFI\\fedora\\shimx64.efi"
    },
    {
        L"Arch Linux",
        L"\\EFI\\Arch\\grubx64.efi"
    },
    {
        L"systemd-boot",
        L"\\EFI\\systemd\\systemd-bootx64.efi"
    }
};

static BOOLEAN FileExists(
    EFI_FILE_PROTOCOL *Root,
    CHAR16 *Path
)
{
    EFI_STATUS Status;
    EFI_FILE_PROTOCOL *File = NULL;

    UINT64 Buffer[128];
    UINTN Size = sizeof(Buffer);
    EFI_FILE_INFO *Info;
    BOOLEAN Valid = FALSE;

    if (Root == NULL || Path == NULL)
        return FALSE;

    Status = Root->Open(
        Root,
        &File,
        Path,
        EFI_FILE_MODE_READ,
        0
    );

    if (EFI_ERROR(Status))
        return FALSE;

    Status = File->GetInfo(
        File,
        &gEfiFileInfoGuid,
        &Size,
        Buffer
    );

    if (!EFI_ERROR(Status)) {

        Info = (EFI_FILE_INFO *)Buffer;

        if (!(Info->Attribute & EFI_FILE_DIRECTORY) &&
            Info->FileSize > 0)
        {
            Valid = TRUE;
        }
    }

    File->Close(File);

    return Valid;
}
static BOOLEAN EntryExists(
    HBX_BOOT_ENTRY *Entries,
    UINTN Count,
    EFI_HANDLE DeviceHandle,
    CONST CHAR16 *Path
)
{
    UINTN I;

    for (I = 0; I < Count; I++) {

        if (Entries[I].DeviceHandle != DeviceHandle)
            continue;

        if (StrCmp(Entries[I].Path, Path) == 0)
            return TRUE;
    }

    return FALSE;
}
static BOOLEAN ResolveBootPath(
    EFI_SYSTEM_TABLE *ST,
    UINT8 *Data,
    UINTN PathSize,
    EFI_HANDLE *DeviceHandle,
    CHAR16 *FilePath
)
{
    EFI_STATUS Status;
    EFI_DEVICE_PATH_PROTOCOL *Path;
    EFI_DEVICE_PATH_PROTOCOL *Remaining;
    EFI_SIMPLE_FILE_SYSTEM_PROTOCOL *FileSystem;
    EFI_FILE_PROTOCOL *Root;
    FILEPATH_DEVICE_PATH *FileNode;

    UINTN Length;
    UINTN Characters;
    BOOLEAN Exists;

    if (Data == NULL || PathSize < 4)
        return FALSE;

    *DeviceHandle = NULL;
    FilePath[0] = L'\0';

    Path = (EFI_DEVICE_PATH_PROTOCOL *)Data;

    if (!IsDevicePathValid(Path, PathSize))
        return FALSE;

    Remaining = Path;

    Status = ST->BootServices->LocateDevicePath(
        &gEfiSimpleFileSystemProtocolGuid,
        &Remaining,
        DeviceHandle
    );

    if (EFI_ERROR(Status))
        return FALSE;

    if (DevicePathType(Remaining) != MEDIA_DEVICE_PATH ||
        DevicePathSubType(Remaining) != MEDIA_FILEPATH_DP)
        return FALSE;

    FileNode = (FILEPATH_DEVICE_PATH *)Remaining;

    Length = DevicePathNodeLength(Remaining);

    if (Length < SIZE_OF_FILEPATH_DEVICE_PATH +
                 sizeof(CHAR16))
        return FALSE;

    if ((Length - SIZE_OF_FILEPATH_DEVICE_PATH) %
        sizeof(CHAR16) != 0)
        return FALSE;

    Characters =
        (Length - SIZE_OF_FILEPATH_DEVICE_PATH) /
        sizeof(CHAR16);

    if (Characters < 2 ||
        Characters > HBX_PATH_LENGTH)
        return FALSE;

    if (!IsDevicePathEnd(NextDevicePathNode(Remaining)))
        return FALSE;

    CopyMem(
        FilePath,
        FileNode->PathName,
        Characters * sizeof(CHAR16)
    );

    if (FilePath[Characters - 1] != L'\0')
        return FALSE;

    if (StrLen(FilePath) != Characters - 1)
        return FALSE;

    Status = ST->BootServices->HandleProtocol(
        *DeviceHandle,
        &gEfiSimpleFileSystemProtocolGuid,
        (VOID **)&FileSystem
    );

    if (EFI_ERROR(Status))
        return FALSE;

    Status = FileSystem->OpenVolume(
        FileSystem,
        &Root
    );

    if (EFI_ERROR(Status))
        return FALSE;

    Exists = FileExists(Root, FilePath);

    Root->Close(Root);

    return Exists;
}
static EFI_STATUS ScanVolumes(
    EFI_SYSTEM_TABLE *ST,
    HBX_BOOT_ENTRY *Entries,
    UINTN Capacity,
    UINTN *Count
)
{
    EFI_STATUS Status;
    EFI_HANDLE *Handles = NULL;
    EFI_SIMPLE_FILE_SYSTEM_PROTOCOL *FileSystem;
    EFI_FILE_PROTOCOL *Root;

    UINTN HandleCount = 0;
    UINTN I, J;

    Status = ST->BootServices->LocateHandleBuffer(
        ByProtocol,
        &gEfiSimpleFileSystemProtocolGuid,
        NULL,
        &HandleCount,
        &Handles
    );

    if (EFI_ERROR(Status))
        return Status;

    for (I = 0; I < HandleCount && *Count < Capacity; I++) {

        Status = ST->BootServices->HandleProtocol(
            Handles[I],
            &gEfiSimpleFileSystemProtocolGuid,
            (VOID **)&FileSystem
        );

        if (EFI_ERROR(Status))
            continue;

        Status = FileSystem->OpenVolume(
            FileSystem,
            &Root
        );

        if (EFI_ERROR(Status))
            continue;

        for (J = 0;
             J < ARRAY_SIZE(KnownLoaders) &&
             *Count < Capacity;
             J++)
        {
            if (!FileExists(Root, KnownLoaders[J].Path))
                continue;

            if (EntryExists(
        Entries,
        *Count,
        Handles[I],
        KnownLoaders[J].Path
    ))
    continue;

            Entries[*Count].Number = 0;
            Entries[*Count].DeviceHandle = Handles[I];
            Entries[*Count].FromNvram = FALSE;

            StrCpyS(
                Entries[*Count].Name,
                HBX_NAME_LENGTH,
                KnownLoaders[J].Name
            );

            StrCpyS(
                Entries[*Count].Path,
                HBX_PATH_LENGTH,
                KnownLoaders[J].Path
            );

            (*Count)++;
        }

        Root->Close(Root);
    }

    ST->BootServices->FreePool(Handles);

    return EFI_SUCCESS;
}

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

static BOOLEAN IsOwnBootPath(
    CONST EFI_DEVICE_PATH_PROTOCOL *SelfPath,
    CONST UINT8 *Candidate,
    UINTN CandidateSize
)
{
    CONST UINT8 *Self = (CONST UINT8 *)SelfPath;
    UINTN Total = 0;
    UINTN Offset, Length, I;
    BOOLEAN EndFound = FALSE;

    if (Self == NULL || Candidate == NULL ||
        CandidateSize < 4)
        return FALSE;

    while (Total + 4 <= 65536) {
        Length = Self[Total + 2] |
                 (Self[Total + 3] << 8);

        if (Length < 4 || Length > 65536 - Total)
            return FALSE;

        if (Self[Total] == 0x7F) {
            if (Self[Total + 1] != 0xFF ||
                Length != 4)
                return FALSE;

            Total += Length;
            EndFound = TRUE;
            break;
        }

        Total += Length;
    }

    if (!EndFound)
        return FALSE;

    Offset = 0;

    while (Offset < Total) {
        if ((Offset == 0 ||
             (Self[Offset] == 4 &&
              Self[Offset + 1] == 1 &&
              Candidate[0] == 4 &&
              Candidate[1] == 1)) &&
            Total - Offset == CandidateSize)
        {
            for (I = 0; I < CandidateSize; I++) {
                if (Self[Offset + I] != Candidate[I])
                    break;
            }

            if (I == CandidateSize)
                return TRUE;
        }

        Offset += Self[Offset + 2] |
                  (Self[Offset + 3] << 8);
    }

    return FALSE;
}

EFI_STATUS BootDetect(
    EFI_SYSTEM_TABLE *ST,
    EFI_HANDLE ImageHandle,
    HBX_BOOT_ENTRY *Entries,
    UINTN Capacity,
    UINTN *Count
)
{
    EFI_STATUS Status;
    UINT16 *Order;
    UINTN OrderSize, I, J, Size, End;
    UINTN PathSize, Offset;
    UINT8 *Data;
    EFI_HANDLE DeviceHandle;
CHAR16 ResolvedPath[HBX_PATH_LENGTH];

    UINT16 Current = 0;
    UINTN CurrentSize = sizeof(Current);
    BOOLEAN HasCurrent;

    EFI_DEVICE_PATH_PROTOCOL *SelfPath = NULL;

    CHAR16 Name[9];
    CONST CHAR16 Hex[] = L"0123456789ABCDEF";

    *Count = 0;

    Status = ST->RuntimeServices->GetVariable(
        L"BootCurrent",
        &gEfiGlobalVariableGuid,
        NULL,
        &CurrentSize,
        &Current
    );

    HasCurrent = !EFI_ERROR(Status) &&
                 CurrentSize == sizeof(Current);

    Status = ST->BootServices->HandleProtocol(
        ImageHandle,
        &gEfiLoadedImageDevicePathProtocolGuid,
        (VOID **)&SelfPath
    );

    if (EFI_ERROR(Status))
        SelfPath = NULL;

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
        // Hide the current boot entry.
        if (HasCurrent && Order[I] == Current)
            continue;

        Name[0] = L'B';
        Name[1] = L'o';
        Name[2] = L'o';
        Name[3] = L't';

        for (J = 0; J < 4; J++)
            Name[7 - J] =
                Hex[(Order[I] >> (J * 4)) & 15];

        Name[8] = 0;

        Status = ReadVariable(
    ST, L"BootOrder",
    (VOID **)&Order, &OrderSize
);

if (EFI_ERROR(Status)) {
    Order = NULL;
    OrderSize = 0;
}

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

                PathSize = Data[4] |
                          (Data[5] << 8);

                Offset = End + 2;

                // Hide aliases pointing to HBXBoot.
                if (PathSize >= 4 &&
                    PathSize <= Size - Offset &&
                    IsOwnBootPath(
                        SelfPath,
                        Data + Offset,
                        PathSize
                    ))
                {
                    ST->BootServices->FreePool(Data);
                    continue;
                }

               if (PathSize < 4 ||
    PathSize > Size - Offset)
{
    ST->BootServices->FreePool(Data);
    continue;
}

if (!ResolveBootPath(
        ST,
        Data + Offset,
        PathSize,
        &DeviceHandle,
        ResolvedPath
    ))
{
    ST->BootServices->FreePool(Data);
    continue;
}

if (EntryExists(
        Entries,
        *Count,
        DeviceHandle,
        ResolvedPath
    ))
{
    ST->BootServices->FreePool(Data);
    continue;
}

Entries[*Count].Number = Order[I];
Entries[*Count].FromNvram = TRUE;
Entries[*Count].DeviceHandle = DeviceHandle;

StrCpyS(
    Entries[*Count].Path,
    HBX_PATH_LENGTH,
    ResolvedPath
);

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

Status = ScanVolumes(
    ST,
    Entries,
    Capacity,
    Count
);

if (EFI_ERROR(Status) && *Count == 0)
    return Status;

return EFI_SUCCESS;
}

static BOOLEAN SameFilePath(
    CONST EFI_DEVICE_PATH_PROTOCOL *A,
    CONST EFI_DEVICE_PATH_PROTOCOL *B
)
{
    CONST UINT8 *PA = (CONST UINT8 *)A;
    CONST UINT8 *PB = (CONST UINT8 *)B;
    UINTN Length, I;
    UINTN Remaining = 65536;

    if (PA == NULL || PB == NULL)
        return FALSE;

    while (Remaining >= 4) {

        Length = PA[2] | (PA[3] << 8);

        if (Length < 4 ||
            Length > Remaining ||
            Length != (UINTN)(PB[2] | (PB[3] << 8)))
            return FALSE;

        for (I = 0; I < Length; I++) {
            if (PA[I] != PB[I])
                return FALSE;
        }

        if (PA[0] == 0x7F && PA[1] == 0xFF)
            return Length == 4;

        PA += Length;
        PB += Length;
        Remaining -= Length;
    }

    return FALSE;
}

EFI_STATUS BootLaunch(
    EFI_SYSTEM_TABLE *ST,
    EFI_HANDLE ParentHandle,
    HBX_BOOT_ENTRY *Entry
);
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
    EFI_LOADED_IMAGE_PROTOCOL *ParentLoaded;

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
Status = ST->BootServices->HandleProtocol(
    ParentHandle,
    &gEfiLoadedImageProtocolGuid,
    (VOID **)&ParentLoaded
);

if (EFI_ERROR(Status))
    goto Cleanup;

if (ParentLoaded->DeviceHandle == Loaded->DeviceHandle &&
    SameFilePath(ParentLoaded->FilePath, Loaded->FilePath))
{
    Status = EFI_ALREADY_STARTED;
    goto Cleanup;
}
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
static EFI_STATUS BootLaunchFile(
    EFI_SYSTEM_TABLE *ST,
    EFI_HANDLE ParentHandle,
    HBX_BOOT_ENTRY *Entry
)
{
    EFI_STATUS Status;
    EFI_HANDLE Child = NULL;
    EFI_DEVICE_PATH_PROTOCOL *Path;
    EFI_LOADED_IMAGE_PROTOCOL *Loaded;
    EFI_LOADED_IMAGE_PROTOCOL *ParentLoaded;

    if (Entry == NULL ||
        Entry->DeviceHandle == NULL ||
        Entry->Path[0] == L'\0')
        return EFI_INVALID_PARAMETER;

    // Build the complete device path.
    Path = FileDevicePath(
        Entry->DeviceHandle,
        Entry->Path
    );

    if (Path == NULL)
        return EFI_OUT_OF_RESOURCES;

    // Load the EFI application.
    Status = ST->BootServices->LoadImage(
        FALSE,
        ParentHandle,
        Path,
        NULL,
        0,
        &Child
    );

    if (EFI_ERROR(Status))
        goto Cleanup;

    // Obtain the loaded image.
    Status = ST->BootServices->HandleProtocol(
        Child,
        &gEfiLoadedImageProtocolGuid,
        (VOID **)&Loaded
    );

    if (EFI_ERROR(Status))
        goto Cleanup;

    // Obtain HBXBoot's own image.
    Status = ST->BootServices->HandleProtocol(
        ParentHandle,
        &gEfiLoadedImageProtocolGuid,
        (VOID **)&ParentLoaded
    );

    if (EFI_ERROR(Status))
        goto Cleanup;

    // Prevent recursive execution.
    if (ParentLoaded->DeviceHandle ==
        Loaded->DeviceHandle &&
        SameFilePath(
            ParentLoaded->FilePath,
            Loaded->FilePath
        ))
    {
        Status = EFI_ALREADY_STARTED;
        goto Cleanup;
    }

    // Start the EFI application.
    Status = ST->BootServices->StartImage(
        Child,
        NULL,
        NULL
    );

    Child = NULL;

Cleanup:

    if (Child != NULL)
        ST->BootServices->UnloadImage(Child);

    ST->BootServices->FreePool(Path);

    return Status;
}
EFI_STATUS BootLaunch(
    EFI_SYSTEM_TABLE *ST,
    EFI_HANDLE ParentHandle,
    HBX_BOOT_ENTRY *Entry
)
{
    if (ST == NULL ||
        ParentHandle == NULL ||
        Entry == NULL)
        return EFI_INVALID_PARAMETER;

    if (Entry->FromNvram) {
        return BootLaunchNvram(
            ST,
            ParentHandle,
            Entry->Number
        );
    }

    return BootLaunchFile(
        ST,
        ParentHandle,
        Entry
    );
}
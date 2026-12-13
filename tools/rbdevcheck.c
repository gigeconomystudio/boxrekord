/* rbdevcheck: reproduce how rekordbox finds USB export drives, step by step.
 * Build: x86_64-w64-mingw32-gcc -O2 -o rbdevcheck.exe rbdevcheck.c -lsetupapi
 * Run:   rekordbox --run Z:/path/to/rbdevcheck.exe */
#include <windows.h>
#include <setupapi.h>
#include <winioctl.h>
#include <initguid.h>
#include <devguid.h>
#include <stdio.h>
#include <stddef.h>

static const char *bus(int b){static const char *n[]={"Unknown","Scsi","Atapi","Ata","1394","Ssa","Fibre","Usb","RAID","iScsi","Sas","Sata","Sd","Mmc"};return (b>=0&&b<14)?n[b]:"?";}

int main(void)
{
    WCHAR drives[512], *d;
    printf("== per drive letter ==\n");
    GetLogicalDriveStringsW(512, drives);
    for (d = drives; *d; d += wcslen(d) + 1)
    {
        WCHAR dev[8] = L"\\\\.\\X:", dosname[4] = L"X:", target[512] = L"", label[64] = L"", fs[32] = L"";
        DWORD serial = 0, type = GetDriveTypeW(d);
        dev[4] = dosname[0] = d[0];
        QueryDosDeviceW(dosname, target, 512);
        GetVolumeInformationW(d, label, 64, &serial, NULL, NULL, fs, 32);
        printf("%lc: type=%lu fs=%ls label=%ls serial=%08lx dosdev=%ls", d[0], type, fs, label, serial, target);
        HANDLE h = CreateFileW(dev, 0, FILE_SHARE_READ|FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
        if (h != INVALID_HANDLE_VALUE)
        {
            STORAGE_PROPERTY_QUERY q = { StorageDeviceProperty, PropertyStandardQuery };
            BYTE buf[1024]; DWORD ret;
            if (DeviceIoControl(h, IOCTL_STORAGE_QUERY_PROPERTY, &q, sizeof(q), buf, sizeof(buf), &ret, NULL))
            {
                STORAGE_DEVICE_DESCRIPTOR *s = (void *)buf;
                printf(" removable=%d bus=%s(%d) size=%lu ret=%lu off=%d", s->RemovableMedia, bus(s->BusType), (int)s->BusType, s->Size, ret, (int)offsetof(STORAGE_DEVICE_DESCRIPTOR, BusType));
            }
            else printf(" storage-query-err=%lu", GetLastError());
            STORAGE_DEVICE_NUMBER n;
            if (DeviceIoControl(h, IOCTL_STORAGE_GET_DEVICE_NUMBER, NULL, 0, &n, sizeof(n), &ret, NULL))
                printf(" devnum=%lu/%lu/%lu", n.DeviceType, n.DeviceNumber, n.PartitionNumber);
            CloseHandle(h);
        }
        else printf(" open-err=%lu", GetLastError());
        printf("\n");
    }

    printf("== SetupDiGetClassDevs(GUID_DEVCLASS_VOLUME, DIGCF_PRESENT) ==\n");
    HDEVINFO set = SetupDiGetClassDevsW(&GUID_DEVCLASS_VOLUME, NULL, NULL, DIGCF_PRESENT);
    if (set == INVALID_HANDLE_VALUE) { printf("failed %lu\n", GetLastError()); }
    else
    {
        SP_DEVINFO_DATA dd = { sizeof(dd) };
        DWORD i;
        for (i = 0; SetupDiEnumDeviceInfo(set, i, &dd); i++)
        {
            WCHAR id[256] = L"", pdo[256] = L"", desc[256] = L"", fr[256] = L""; DWORD caps = 0;
            SetupDiGetDeviceInstanceIdW(set, &dd, id, 256, NULL);
            BOOL okp = SetupDiGetDeviceRegistryPropertyW(set, &dd, SPDRP_PHYSICAL_DEVICE_OBJECT_NAME, NULL, (BYTE *)pdo, sizeof(pdo), NULL);
            DWORD ep = okp ? 0 : GetLastError();
            SetupDiGetDeviceRegistryPropertyW(set, &dd, SPDRP_DEVICEDESC, NULL, (BYTE *)desc, sizeof(desc), NULL);
            SetupDiGetDeviceRegistryPropertyW(set, &dd, SPDRP_FRIENDLYNAME, NULL, (BYTE *)fr, sizeof(fr), NULL);
            SetupDiGetDeviceRegistryPropertyW(set, &dd, SPDRP_CAPABILITIES, NULL, (BYTE *)&caps, sizeof(caps), NULL);
            printf("[%lu] %ls pdo=%ls%s desc=%ls friendly=%ls caps=%#lx\n", i, id, pdo, okp ? "" : " (PDO READ FAILED)", desc, fr, caps);
            if (!okp) printf("     pdo err=%lu\n", ep);
        }
        printf("%lu volume device(s)\n", i);
        SetupDiDestroyDeviceInfoList(set);
    }

    printf("== SetupDiGetClassDevs(GUID_DEVCLASS_DISKDRIVE, DIGCF_PRESENT) ==\n");
    set = SetupDiGetClassDevsW(&GUID_DEVCLASS_DISKDRIVE, NULL, NULL, DIGCF_PRESENT);
    if (set != INVALID_HANDLE_VALUE)
    {
        SP_DEVINFO_DATA dd = { sizeof(dd) }; DWORD i;
        for (i = 0; SetupDiEnumDeviceInfo(set, i, &dd); i++)
        {
            WCHAR id[256] = L""; SetupDiGetDeviceInstanceIdW(set, &dd, id, 256, NULL);
            printf("[%lu] %ls\n", i, id);
        }
        printf("%lu disk drive(s)\n", i);
        SetupDiDestroyDeviceInfoList(set);
    }
    return 0;
}

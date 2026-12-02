#ifndef SHELLCORE_PATCHES_1_14
#define SHELLCORE_PATCHES_1_14

static struct shellcore_patch shellcore_patches_114_retail[] = {
    {0x450D39, "\xeb\x1c", 2}, // preserve supplied launch-context title ID; skip override to 0x450D57
    {0x7e0ecf, "\x31\xc0\x50\xeb\x00", 5},
    {0x7e0ed4, "\xe8\x77\x1a\x00\x00\x58\xc3", 7},
    {0x7e0ec3, "\x31\xc0\x50\xeb\xd1", 5},
    {0x7e0e99, "\xe8\x22\x19\x00\x00\x58\xc3", 7},
    {0x41ad23, "\xeb\x04", 2},
    {0x1e1270, "\xeb\x04", 2},
    {0x1e5207, "\xeb\x04", 2},
    {0x4358c3, "\x90\x90", 2},
    {0x42076d, "\x90\xe9", 2},
    {0x43532a, "\xeb", 1},
    {0x438152, "\x1a\x02\x00\x00", 4},
    {0x147c91, "\xe8\x3a\x3c\x3a\x00\x31\xc9\xff\xc1\xe9\x12\x01\x00\x00", 14},
    {0x147db1, "\x83\xf8\x02\x0f\x43\xc1\xe9\x8d\xfc\xff\xff", 11},
    {0x147a27, "\xe9\x65\x02\x00\x00", 5},
    {0x35094c, "\x66\x0f\x1f\x44\x00\x00", 6},
    {0x734a94, "\xeb", 1},
    {0x7180e6, "\x90\x90\x90\x90\x90", 5},
    {0x1ddafb, "\x90\xe9", 2},
    {0x1ddb78, "\x90\xe9", 2},
    {0x1ddc7b, "\xeb", 1},
    {0x1ddd4f, "\xeb", 1},
    {0x1de1ba, "\x90\xe9", 2},
    {0x1de38e, "\xeb", 1},
    {0x1de73e, "\x90\xe9", 2},
    {0x1de804, "\x90\xe9", 2},
    {0x41cbc7, "\xeb", 1},
    {0x41ccdc, "\xeb", 1},
};

static struct shellcore_patch shellcore_patches_114_testkit[] = {
    {0x357c4c, "\x66\x0f\x1f\x44\x00\x00", 6}, // force getSceSysDirPath to take isDebuggerOrAppHomeLaunchedApp=1 path, by ArkSama
    {0x73ca74, "\xeb", 1}, // fix trophies not unlocking in certain games
    {0x7200c6, "\x90\x90\x90\x90\x90", 5}, // disable game error message
    {0x1e739b, "\x90\xe9", 2}, // PS4 Disc Installer Patch 1
    {0x1e7418, "\x90\xe9", 2}, // PS5 Disc Installer Patch 1
    {0x1e751b, "\xeb", 1}, // PS4 PKG Installer Patch 1
    {0x1e75ef, "\xeb", 1}, // PS5 PKG Installer Patch 1
    {0x1e7a5a, "\x90\xe9", 2}, // PS4 PKG Installer Patch 2
    {0x1e7c2e, "\xeb", 1}, // PS5 PKG Installer Patch 2
    {0x1e7fde, "\x90\xe9", 2}, // PS4 PKG Installer Patch 3
    {0x1e80a4, "\x90\xe9", 2}, // PS5 PKG Installer Patch 3
    {0x423d17, "\xeb", 1}, // PS4 PKG Installer Patch 4
    {0x423e2c, "\xeb", 1}, // PS5 PKG Installer Patch 4
};

static struct shellcore_patch shellcore_patches_114_devkit[] = {
    {0x357ffc, "\x66\x0f\x1f\x44\x00\x00", 6}, // force getSceSysDirPath to take isDebuggerOrAppHomeLaunchedApp=1 path, by ArkSama
    {0x73ce84, "\xeb", 1}, // fix trophies not unlocking in certain games
    {0x7204d6, "\x90\x90\x90\x90\x90", 5}, // disable game error message
    {0x1e790b, "\x90\xe9", 2}, // PS4 Disc Installer Patch 1
    {0x1e7988, "\x90\xe9", 2}, // PS5 Disc Installer Patch 1
    {0x1e7a8b, "\xeb", 1}, // PS4 PKG Installer Patch 1
    {0x1e7b5f, "\xeb", 1}, // PS5 PKG Installer Patch 1
    {0x1e7fca, "\x90\xe9", 2}, // PS4 PKG Installer Patch 2
    {0x1e819e, "\xeb", 1}, // PS5 PKG Installer Patch 2
    {0x1e854e, "\x90\xe9", 2}, // PS4 PKG Installer Patch 3
    {0x1e8614, "\x90\xe9", 2}, // PS5 PKG Installer Patch 3
    {0x424037, "\xeb", 1}, // PS4 PKG Installer Patch 4
    {0x42414c, "\xeb", 1}, // PS5 PKG Installer Patch 4
};

#endif // SHELLCORE_PATCHES_1_14

#ifndef SHELLCORE_PATCHES_1_00
#define SHELLCORE_PATCHES_1_00

static struct shellcore_patch shellcore_patches_100_retail[] = {
    {0x4506B9, "\xeb\x1c", 2}, // preserve supplied launch-context title ID; skip override to 0x4506D7
    {0x7e06bf, "\x31\xc0\x50\xeb\x00", 5},
    {0x7e06c4, "\xe8\x77\x1a\x00\x00\x58\xc3", 7},
    {0x7e06b3, "\x31\xc0\x50\xeb\xd1", 5},
    {0x7e0689, "\xe8\x22\x19\x00\x00\x58\xc3", 7},
    {0x41a833, "\xeb\x04", 2},
    {0x1e1320, "\xeb\x04", 2},
    {0x1e52b7, "\xeb\x04", 2},
    {0x435323, "\x90\x90", 2},
    {0x42027d, "\x90\xe9", 2},
    {0x434d8a, "\xeb", 1},
    {0x437ba5, "\x1a\x02\x00\x00", 4},
    {0x147d31, "\xe8\x0a\x35\x3a\x00\x31\xc9\xff\xc1\xe9\x12\x01\x00\x00", 14},
    {0x147e51, "\x83\xf8\x02\x0f\x43\xc1\xe9\x8d\xfc\xff\xff", 11},
    {0x147ac7, "\xe9\x65\x02\x00\x00", 5},
    {0x35053c, "\x66\x0f\x1f\x44\x00\x00", 6},
    {0x734424, "\xeb", 1},
    {0x717a76, "\x90\x90\x90\x90\x90", 5},
    {0x1ddb1b, "\x90\xe9", 2},
    {0x1ddb98, "\x90\xe9", 2},
    {0x1ddc9b, "\xeb", 1},
    {0x1ddd6f, "\xeb", 1},
    {0x1de1da, "\x90\xe9", 2},
    {0x1de3ae, "\xeb", 1},
    {0x1de75e, "\x90\xe9", 2},
    {0x1de824, "\x90\xe9", 2},
    {0x41c6d7, "\xeb", 1},
    {0x41c7ec, "\xeb", 1},
};

static struct shellcore_patch shellcore_patches_100_testkit[] = {
    {0x35783c, "\x66\x0f\x1f\x44\x00\x00", 6}, // force getSceSysDirPath to take isDebuggerOrAppHomeLaunchedApp=1 path, by ArkSama
    {0x73c424, "\xeb", 1}, // fix trophies not unlocking in certain games
    {0x71fa76, "\x90\x90\x90\x90\x90", 5}, // disable game error message
    {0x1e73bb, "\x90\xe9", 2}, // PS4 Disc Installer Patch 1
    {0x1e7438, "\x90\xe9", 2}, // PS5 Disc Installer Patch 1
    {0x1e753b, "\xeb", 1}, // PS4 PKG Installer Patch 1
    {0x1e760f, "\xeb", 1}, // PS5 PKG Installer Patch 1
    {0x1e7a7a, "\x90\xe9", 2}, // PS4 PKG Installer Patch 2
    {0x1e7c4e, "\xeb", 1}, // PS5 PKG Installer Patch 2
    {0x1e7ffe, "\x90\xe9", 2}, // PS4 PKG Installer Patch 3
    {0x1e80c4, "\x90\xe9", 2}, // PS5 PKG Installer Patch 3
    {0x423827, "\xeb", 1}, // PS4 PKG Installer Patch 4
    {0x42393c, "\xeb", 1}, // PS5 PKG Installer Patch 4
};

static struct shellcore_patch shellcore_patches_100_devkit[] = {
    {0x357bec, "\x66\x0f\x1f\x44\x00\x00", 6}, // force getSceSysDirPath to take isDebuggerOrAppHomeLaunchedApp=1 path, by ArkSama
    {0x73c834, "\xeb", 1}, // fix trophies not unlocking in certain games
    {0x71fe86, "\x90\x90\x90\x90\x90", 5}, // disable game error message
    {0x1e792b, "\x90\xe9", 2}, // PS4 Disc Installer Patch 1
    {0x1e79a8, "\x90\xe9", 2}, // PS5 Disc Installer Patch 1
    {0x1e7aab, "\xeb", 1}, // PS4 PKG Installer Patch 1
    {0x1e7b7f, "\xeb", 1}, // PS5 PKG Installer Patch 1
    {0x1e7fea, "\x90\xe9", 2}, // PS4 PKG Installer Patch 2
    {0x1e81be, "\xeb", 1}, // PS5 PKG Installer Patch 2
    {0x1e856e, "\x90\xe9", 2}, // PS4 PKG Installer Patch 3
    {0x1e8634, "\x90\xe9", 2}, // PS5 PKG Installer Patch 3
    {0x423b47, "\xeb", 1}, // PS4 PKG Installer Patch 4
    {0x423c5c, "\xeb", 1}, // PS5 PKG Installer Patch 4
};

#endif // SHELLCORE_PATCHES_1_00

#ifndef SHELLCORE_PATCHES_1_10
#define SHELLCORE_PATCHES_1_10

static struct shellcore_patch shellcore_patches_110_retail[] = {
};
static struct shellcore_patch shellcore_patches_110_testkit[] = {
    {0x35778c, "\x66\x0f\x1f\x44\x00\x00", 6}, // force getSceSysDirPath to take isDebuggerOrAppHomeLaunchedApp=1 path, by ArkSama
    {0x73c354, "\xeb", 1}, // fix trophies not unlocking in certain games
    {0x71f9a6, "\x90\x90\x90\x90\x90", 5}, // disable game error message
    {0x1e739b, "\x90\xe9", 2}, // PS4 Disc Installer Patch 1
    {0x1e7418, "\x90\xe9", 2}, // PS5 Disc Installer Patch 1
    {0x1e751b, "\xeb", 1}, // PS4 PKG Installer Patch 1
    {0x1e75ef, "\xeb", 1}, // PS5 PKG Installer Patch 1
    {0x1e7a5a, "\x90\xe9", 2}, // PS4 PKG Installer Patch 2
    {0x1e7c2e, "\xeb", 1}, // PS5 PKG Installer Patch 2
    {0x1e7fde, "\x90\xe9", 2}, // PS4 PKG Installer Patch 3
    {0x1e80a4, "\x90\xe9", 2}, // PS5 PKG Installer Patch 3
    {0x423777, "\xeb", 1}, // PS4 PKG Installer Patch 4
    {0x42388c, "\xeb", 1}, // PS5 PKG Installer Patch 4
};
static struct shellcore_patch shellcore_patches_110_devkit[] = {
    {0x357b3c, "\x66\x0f\x1f\x44\x00\x00", 6}, // force getSceSysDirPath to take isDebuggerOrAppHomeLaunchedApp=1 path, by ArkSama
    {0x73c764, "\xeb", 1}, // fix trophies not unlocking in certain games
    {0x71fdb6, "\x90\x90\x90\x90\x90", 5}, // disable game error message
    {0x1e790b, "\x90\xe9", 2}, // PS4 Disc Installer Patch 1
    {0x1e7988, "\x90\xe9", 2}, // PS5 Disc Installer Patch 1
    {0x1e7a8b, "\xeb", 1}, // PS4 PKG Installer Patch 1
    {0x1e7b5f, "\xeb", 1}, // PS5 PKG Installer Patch 1
    {0x1e7fca, "\x90\xe9", 2}, // PS4 PKG Installer Patch 2
    {0x1e819e, "\xeb", 1}, // PS5 PKG Installer Patch 2
    {0x1e854e, "\x90\xe9", 2}, // PS4 PKG Installer Patch 3
    {0x1e8614, "\x90\xe9", 2}, // PS5 PKG Installer Patch 3
    {0x423a97, "\xeb", 1}, // PS4 PKG Installer Patch 4
    {0x423bac, "\xeb", 1}, // PS5 PKG Installer Patch 4
};

#endif

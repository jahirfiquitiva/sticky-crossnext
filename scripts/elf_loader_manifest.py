"""
PlatformIO pre-build script: give Espressif's elf_loader a library.json, and fix its address lookup.

The loader comes from the ESP Component Registry (lib_deps in sticky_common),
which ships it for ESP-IDF's CMake build with no PlatformIO manifest. Without
one, PlatformIO compiles every file under src/, including the RISC-V and
ESP32-S2 code that does not build for the S3. The manifest below compiles only
the Xtensa loader. Its CONFIG_ELF_* switches live in sticky_common's
build_flags, so the firmware sees the same esp_elf_t layout the library builds.
"""

Import("env")  # noqa: F821 (SCons-injected global)
import json
import os

MANIFEST = {
    "name": "elf_loader",
    "version": "2.1.0",
    "frameworks": "arduino",
    "platforms": "espressif32",
    "build": {
        "includeDir": "include",
        "srcDir": "src",
        "srcFilter": [
            "+<esp_elf.c>",
            "+<esp_elf_adapter.c>",
            "+<esp_elf_symbol.c>",
            "+<esp_elf_validate.c>",
            "+<arch/esp_elf_xtensa.c>",
            "+<dlso/*.c>",
        ],
        # ESP-IDF's component manager defines these from the package version.
        "flags": ["-DELF_LOADER_VER_MAJOR=2", "-DELF_LOADER_VER_MINOR=1", "-DELF_LOADER_VER_PATCH=0"],
    },
}


# esp_elf_map_sym() finds the section of an address by its range, and .text's range is rounded up
# to 4 bytes. When .rodata starts right after an unaligned .text, its first bytes fall in that
# padding and get the instruction-bus address of .text, and reading a string there crashes with a
# LoadStoreError. Checking .text last leaves only its real bytes to it.
MAP_SYM_LOOP = (
    "    for (int i = 0; i < ELF_SECS; i++) {\n"
    "        if (elf->sec[i].addr && sym >= elf->sec[i].v_addr &&"
)
MAP_SYM_LOOP_FIXED = (
    "    for (int i = ELF_SECS - 1; i >= 0; i--) {\n"
    "        if (elf->sec[i].addr && sym >= elf->sec[i].v_addr &&"
)


def patch_map_sym(lib_dir):
    path = os.path.join(lib_dir, "src", "esp_elf.c")
    if not os.path.exists(path):
        return
    text = open(path).read()
    if MAP_SYM_LOOP_FIXED in text:
        return
    if text.count(MAP_SYM_LOOP) != 1:
        raise RuntimeError("elf_loader changed: esp_elf_map_sym() no longer matches the patch")
    with open(path, "w") as f:
        f.write(text.replace(MAP_SYM_LOOP, MAP_SYM_LOOP_FIXED))


def write_manifest(env):
    lib_dir = os.path.join(env.subst("$PROJECT_LIBDEPS_DIR"), env.subst("$PIOENV"), "elf_loader")
    if not os.path.isdir(lib_dir):
        return
    patch_map_sym(lib_dir)
    path = os.path.join(lib_dir, "library.json")
    text = json.dumps(MANIFEST, indent=2) + "\n"
    if os.path.exists(path) and open(path).read() == text:
        return
    with open(path, "w") as f:
        f.write(text)


write_manifest(env)  # noqa: F821

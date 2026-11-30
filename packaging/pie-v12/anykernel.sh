#!/sbin/sh

# HadesROM P v12 on Samsung Galaxy Note8 (greatlte).
properties() { '
kernel.string=Hades Pie v12 OC + BakaSU for greatlte
do.devicecheck=1
do.modules=0
do.systemless=0
do.cleanup=1
do.cleanuponabort=0
device.name1=greatlte
device.name2=greatltexx
supported.versions=9
supported.patchlevels=
supported.vendorpatchlevels=
'; }

BLOCK=/dev/block/platform/11120000.ufs/by-name/BOOT;
IS_SLOT_DEVICE=0;
RAMDISK_COMPRESSION=auto;
PATCH_VBMETA_FLAG=auto;

. tools/ak3-core.sh;

ui_print " " "Hades Pie v12 OC + BakaSU" "Device: Galaxy Note8 (greatlte)" "Kernel and DTB from a0f6190b9ade" " ";

# Retain the installed ROM's ramdisk.
split_boot;
flash_boot;

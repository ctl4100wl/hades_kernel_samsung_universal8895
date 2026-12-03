#!/sbin/sh

properties() { '
kernel.string=Hades Pie v12 EAS Benchmark + BakaSU + SuSFS for greatlte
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

is_samsung_dtb() {
  [ -s "$1" ] &&
    [ "$(od -An -tx1 -N4 "$1" | tr -d '[:space:]')" = 44544248 ];
}

is_samsung_dtb "$AKHOME/dtb.img" ||
  abort "Missing or invalid Samsung DTB in the ZIP. Aborting...";
split_boot;

# magiskboot unpacks the legacy Samsung boot-image DTB as "extra".
is_samsung_dtb "$SPLITIMG/extra" ||
  abort "Installed boot image has no Samsung DTBH section. Aborting...";
cp -f "$AKHOME/dtb.img" "$SPLITIMG/extra" ||
  abort "Could not stage the Samsung boot DTB. Aborting...";
ui_print "Replacing the Samsung boot DTB...";
flash_boot;

### AnyKernel3 Ramdisk Mod Script
## osm0sis @ xda-developers

### AnyKernel setup
# global properties
properties() { '
kernel.string=IKARIOS-A12s for Samsung Galaxy A12s (SM-A127F / Exynos 850)
do.devicecheck=1
do.modules=0
do.systemless=1
do.cleanup=1
do.cleanuponabort=0
device.name1=a12s
device.name2=a12snsxx
device.name3=SM-A127F
device.name4=SM-A127M
device.name5=A127F
supported.versions=
supported.patchlevels=
supported.vendorpatchlevels=
'; } # end properties


### AnyKernel install
## boot files attributes
boot_attributes() {
set_perm_recursive 0 0 755 644 $RAMDISK/*;
set_perm_recursive 0 0 750 750 $RAMDISK/init* $RAMDISK/sbin;
} # end attributes

# boot shell variables
BLOCK=auto;
IS_SLOT_DEVICE=auto;
RAMDISK_COMPRESSION=auto;
PATCH_VBMETA_FLAG=auto;

# import functions/variables and setup patching - see for reference (DO NOT REMOVE)
. tools/ak3-core.sh;

# boot install
split_boot;

if [ -f "$AKHOME/Image.gz" ]; then
  ui_print "Installing Image.gz...";
  mv -f "$AKHOME/Image.gz" "$SPLITIMG/kernel";
elif [ -f "$AKHOME/Image" ]; then
  ui_print "Installing Image...";
  mv -f "$AKHOME/Image" "$SPLITIMG/kernel";
else
  abort "No kernel image found in package!";
fi

flash_boot;
## end boot install

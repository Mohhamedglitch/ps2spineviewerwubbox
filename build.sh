#!/bin/sh
# usage: ./build.sh skeleton.json atlas.atlas atlas.png   -> spineviewer.iso
set -e
PY=$(command -v python3 || command -v python || command -v py) || { echo "Python not found - see README"; exit 1; }
"$PY" tools/pack.py "$1" "$2" "$3" data
make clean all
rm -rf iso && mkdir -p iso/DATA
cp spineviewer.elf iso/SLUS_000.01
cp data/SKEL.SPB data/ATLAS.TEX iso/DATA/
printf 'BOOT2 = cdrom0:\\SLUS_000.01;1\r\nVER = 1.00\r\nVMODE = NTSC\r\n' > iso/SYSTEM.CNF
mkisofs -l -iso-level 1 -V SPINEVIEW -o spineviewer.iso iso   # or: genisoimage / xorriso -as mkisofs
echo "Done: spineviewer.iso"

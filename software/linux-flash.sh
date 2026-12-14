cd src/rtt/project/build_sf32lb52-custom_hcpu && \
sftool -p /dev/ttyACM0 -b 1000000 --compat true -c SF32LB52 -m nor write_flash \
  "bootloader/bootloader.bin@0x12010000" \
  "main.bin@0x12020000" \
  "ftab/ftab.bin@0x12000000"

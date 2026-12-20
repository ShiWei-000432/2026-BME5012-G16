#!/bin/bash
set -eu
cd "$(dirname "$0")"
arm-none-eabi-gcc -mcpu=cortex-m7 -mthumb -O2 -ffreestanding -Wall -Werror -nostdlib -Wl,-T,layout.ld hooks.S stream.c -o stream.elf
arm-none-eabi-objdump -d stream.elf > changes.asm
python3 - <<'PY'
import hashlib,pathlib,subprocess
P=pathlib.Path
b=bytearray(P('../../stm32/base.bin').read_bytes())
assert hashlib.sha256(b).hexdigest()=='e9154c41515327b21d6760920df36b8ce7f8512102a494a53a99ba4a8348dbc4'
for section,pos,limit in [('skip',0x218c,4),('hook',0x25dc,68),('stream',0xc000,8192)]:
 subprocess.run(['arm-none-eabi-objcopy','-O','binary','-j','.'+section,'stream.elf',section+'.part'],check=True)
 data=P(section+'.part').read_bytes()
 assert 0<len(data)<=limit
 if section=='stream': assert set(b[pos:])=={255}
 b[pos:pos+len(data)]=data
 print(section,hex(0x8000000+pos),len(data))
P('preview.bin').write_bytes(b)
PY
arm-none-eabi-objcopy -I binary -O ihex --change-addresses 0x08000000 preview.bin preview.hex
arm-none-eabi-objcopy -I ihex -O binary preview.hex roundtrip.bin
cmp preview.bin roundtrip.bin
shasum -a 256 preview.bin preview.hex > SHA256.txt

#!/bin/sh
# Builds the test ROMs into tools/testroms/out.
# Needs binutils-m68k-linux-gnu and z80asm (apt install binutils-m68k-linux-gnu z80asm).
set -e
cd "$(dirname "$0")"
mkdir -p out
m68k-linux-gnu-as -m68000 --register-prefix-optional -o out/md_test.o md_test.s
m68k-linux-gnu-ld -e 0 -Ttext=0 --oformat binary -o out/md_test.md out/md_test.o
rm out/md_test.o
z80asm -o out/sms_test.sms sms_test.asm
z80asm -o out/gg_test.gg gg_test.asm
# pad to the sizes in the headers: 128K for the Mega Drive, 64K for the others
python3 - <<'PY'
for name, size in (("out/md_test.md", 0x20000), ("out/sms_test.sms", 0x10000), ("out/gg_test.gg", 0x10000)):
    data = open(name, "rb").read()
    assert len(data) <= size, name
    open(name, "wb").write(data + b"\xff" * (size - len(data)))
PY
ls -l out

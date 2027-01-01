#!/bin/sh
# build.sh [out dir]: assemble the test apps into MacBinary files (default /tmp/cputest).
set -e
K=$(cd "$(dirname "$0")" && pwd); OUT=${1:-/tmp/cputest}
mkdir -p "$OUT"
for p in "cputest CPUTest" "cputest2 CPUTest2" "cputest3 CPUTest3" "cputest4 CPUTest4" "cputest5 CPUTest5" "cputest6 CPUTest6" "fputest2 FPUTest2" "fputest3 FPUTest3" "fputest4 FPUTest4 2048" "fputest5 FPUTest5 2048" "fputest6 FPUTest6 2048" "cliptest ClipTest" "serialtest SerialTest" "fputest7 FPUTest7" "cdtest CDTest" "scsitest SCSITest" "beeptest BeepTest" "fwtest FWTest" "sitest SITest 2048" "disktest DiskTest 4096" "fdcdtest FDCDTest 4096" "iobuftest IOBufTest 4096" "fputest8 FPUTest8" "linktest LinkTest" "locktest LockTest" "mmutest MMUTest" "packtest PackTest" "rtetest RTETest" "movesatest MOVESATest" "fcmptest FCMPTest"; do
	set -- $p
	m68k-linux-gnu-as -m68040 -o "$OUT/$1.o" "$K/$1.s"
	m68k-linux-gnu-objcopy -O binary "$OUT/$1.o" "$OUT/$1.code"
	python3 "$K/mkapp.py" "$OUT/$1.code" "$2" "$OUT/$1.bin" $3
	echo "$OUT/$1.bin"
done

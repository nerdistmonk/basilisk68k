#### BasiliskII
```
Linux x86 x86_64 JIT / arm64 non-JIT
```
### How To Build
This build needs SDL 3.0 or newer. The GUI preferences editor also needs GTK+ 3.

https://www.libsdl.org
#### BasiliskII
##### Linux
preparation (arm64 only): Install GMP and MPFR.
```
$ cd macemu/BasiliskII/src/Unix
$ ./autogen.sh
$ make
```
For Raspberry Pi:
https://github.com/vaccinemedia/macemu

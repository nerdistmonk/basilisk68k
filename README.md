#### BasiliskII
```
Linux x86 x86_64 JIT / arm64 non-JIT
```
#### SheepShaver
```
Linux x86 x86_64 JIT / arm64 non-JIT
```
### How To Build
These builds need to be installed SDL2.0.14+ library.

https://www.libsdl.org
#### BasiliskII
##### Linux
preparation (arm64 only): Install GMP and MPFR.
```
$ cd macemu/BasiliskII/src/Unix
$ ./autogen.sh
$ make
```
#### SheepShaver
##### Linux
```
$ cd macemu/SheepShaver/src/Unix
$ ./autogen.sh
$ make
```
For Raspberry Pi:
https://github.com/vaccinemedia/macemu

### Recommended key bindings for gnome
https://github.com/kanjitalk755/macemu/blob/master/SheepShaver/doc/Linux/gnome_keybindings.txt

(from https://github.com/kanjitalk755/macemu/issues/59)

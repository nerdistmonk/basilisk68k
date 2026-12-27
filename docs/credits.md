Basilisk II originally developed by Christian Bauer.

Contributions by (in alphabetical order):
 - Orlando Bassotto: FreeBSD support
 - Gwenolé Beauchesne: SPARC assembly optimizations,
   lots of work on the Unix video code, fixes and improvements to the
   JIT compiler
 - Marc Chabanas: Solaris sound support
 - Marc Hellwig: audio output, BeOS video code
   and networking
 - Bill Huey: 15/16 bit DGA and 15/16/32 bit X11
   window support
 - Brian J. Johnson: IRIX support
 - Jürgen Lachmann: AmigaOS CyberGraphX support
 - Samuel Lander: tile-based window refresh code
 - David Lawrence: incremental window refresh code
 - Bernie Meyer: original UAE-JIT code
 - Nigel Pearson: Mac OS X port
 - Lauri Pesonen: Windows NT port
 - Bernd Schmidt: UAE 68k emulation
 - Michael Z. Sliczniak: Mach memory fault recovery
 - and others...

Special thanks to:
 - Bernd Schmidt for letting me use his UAE 68k emulation
 - Daniel Bobbert who printed dozens of pages from the THINK Reference for
   me years ago
 - All ShapeShifter and SheepShaver users and beta testers
 - Apple Computer Inc., who made writing a Macintosh emulator a child's play

 ---

Basilisk II macemu fork developed by cebix and kanjitalk755

Contributions by:
* adamhope
* amade
* anabate123
* asvitkine
* asvitkine-chromium
* atmaxinger
* atsampson
* aviallon
* b-
* Bekenn
* bvarner
* cebix
* CharlesJS
* clehner
* coderforlife
* dbrant
* dmac100
* dougg3
* dsumorok
* ekoeppen
* FabioLolix
* fragglet
* ifernandez
* jhonnaker1
* kanjitalk755
* kallisti5
* karelbilek
* landonf
* lukateras
* Masaq-
* phcoder
* Photosounder
* pulkomandy
* rakslice
* rickyzhang82
* rillig
* rizhansas
* simon-frankau
* tordona
* vasi
* wr
* zydeco

---

Basilisk68k was designed by R.Shaklfrd (nerdistmonk) and developed by Claude Haiku.

Code and fixes ported from other projects:
 - fs-uae by Frode Solheim, and WinUAE by Toni Wilen, on which it is based:
   CPU core fixes, and the reference for the FPU fixes
 - Andreas Grabher, Previous (NeXT emulator): the 68k SoftFloat additions and
   packed decimal conversion, ported through fs-uae (`src/uae_cpu/fpu/decimal.cpp`)
 - John R. Hauser, SoftFloat IEC/IEEE Floating-point Arithmetic Package,
   Release 2a: the extended-precision helpers in `decimal.cpp`, which keeps
   its notice
 - korkman of the emaculation forums for the appimage port of Basilisk68k.

SDL controller database (`src/SDL/gamecontrollerdb.txt`), from https://github.com/mdqinc/SDL_GameControllerDB:
Copyright (C) 1997-2025 Sam Lantinga. Distributed under the zlib license.

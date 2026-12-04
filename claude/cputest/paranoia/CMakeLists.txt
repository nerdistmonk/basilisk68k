# Kahan's Paranoia as a Mac OS 7 app, built with Retro68 (see build.sh).
cmake_minimum_required(VERSION 3.13)
project(Paranoia C CXX)

# Paranoia runs with the FPU's default extended precision; ParanoiaDouble sets
# FPCR to round every result to double (see main.c).
add_application(Paranoia CONSOLE main.c paranoia.c)
add_application(ParanoiaDouble CONSOLE main.c paranoia.c)
target_compile_definitions(ParanoiaDouble PRIVATE PARA_DOUBLE)

# 68020 code with 68881 instructions runs on the 68030/68882 and the 68040.
# -O0 keeps every variable a stored double between statements, as Paranoia expects.
foreach(app Paranoia ParanoiaDouble)
	target_compile_options(${app} PRIVATE -m68020 -m68881 -O0)
	target_link_options(${app} PRIVATE -m68020 -m68881)
endforeach()
set_source_files_properties(paranoia.c PROPERTIES COMPILE_OPTIONS
	"-std=gnu89;-w;-DNOPAUSE;-DNOSIGNAL;-Dmain=paranoia_main;-Dprintf=para_printf")

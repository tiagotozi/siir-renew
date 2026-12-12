# Script do PlatformIO (env:native).
# No Windows, o executável dos testes ligado às DLLs do MinGW falha com 0xC0000139 quando
# outra cópia de libstdc++-6.dll aparece antes no PATH (Git, Strawberry Perl, outro gcc).
# Ligando estático, o .exe não depende de DLL nenhuma do compilador.
import sys

Import("env")  # noqa: F821  (fornecido pelo PlatformIO)

if sys.platform.startswith("win"):
    env.Append(LINKFLAGS=["-static", "-static-libgcc", "-static-libstdc++"])  # noqa: F821

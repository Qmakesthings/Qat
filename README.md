# Qat

Mascote de secretária para Windows. Versão 1.2.1.
Descarrega o `Qat.exe` na secção Releases.

A app deteta o teclado e o rato para animar o gato; não guarda nem envia o que escreves.
O modo música lê apenas o nível de volume do som; não grava áudio.

## Ficheiros
- `qat.cpp` janela, menu e animações · `extras.h` choro, zangado e música
- `skins.h` skins e janela de skins · `update.h` atualizador (contém o número da versão)
- `preparar.py` e `gerar.py` preparam a skin Original e os recursos
- `adicionar_skin.py` cria skins novas · `sheets/` imagens originais das skins
- `packs/` skins publicadas, que a app descarrega (não apagar)

## Compilar (Linux ou WSL)
    sudo apt install g++-mingw-w64-x86-64-posix binutils-mingw-w64-x86-64 python3-pil python3-numpy python3-scipy python3-opencv
    sh compilar.sh

## Publicar uma versão
Subir `VERSAO` em `update.h`, compilar e criar uma release com a tag igual, anexando `Qat.exe`.

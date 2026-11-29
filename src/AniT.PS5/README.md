# Protótipo do cliente AniT para PS5

Este executável testa abertura em tela cheia e entrada do DualSense no firmware 13.60.

## Build

Use um ambiente POSIX com o [SDK Prospero](https://github.com/ps5-payload-dev/sdk),
LLVM/LLD e o [SDL2 compilado para PS5](https://github.com/ps5-payload-dev/pacbrew-repo)
instalado no SDK. A partir da raiz do AniT, execute:

```bash
export PS5_PAYLOAD_SDK=/opt/ps5-payload-sdk
bash src/AniT.PS5/build.sh
```

O executável fica em `src/AniT.PS5/build/anit-ps5.elf`. Registre a versão do SDK,
do SDL2 e do LLVM ao relatar o resultado do teste.

## Teste no PS5 13.60

Abra o ELF pelo ambiente homebrew que você já usa e verifique:

1. A tela mostra uma barra e dois cartões. A barra fica azul com um controle reconhecido e âmbar enquanto aguarda.
2. Esquerda e direita no direcional trocam o cartão azul.
3. **X** deixa o cartão selecionado verde. Mover o foco restaura o azul.
4. **Círculo** fecha o protótipo.

Registre se o app abre e quais comandos responderam.

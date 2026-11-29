# Protótipo do cliente AniT para PS5

Este executável testa abertura em tela cheia, entrada do DualSense, acesso às
pastas e a imagem de episódios locais no firmware 13.60.

## Build

Use um ambiente POSIX com o [SDK Prospero](https://github.com/ps5-payload-dev/sdk),
LLVM/LLD, SDL2 2.0.18 ou superior e FFmpeg com libavformat, libavcodec,
libavutil e libswscale. Instale as bibliotecas compiladas para PS5 no SDK.
[PacBrew](https://github.com/ps5-payload-dev/pacbrew-repo)

A partir da raiz do AniT, execute:

```bash
export PS5_PAYLOAD_SDK=/opt/ps5-payload-sdk
bash src/AniT.PS5/build.sh
```

O executável fica em `src/AniT.PS5/build/anit-ps5.elf`. Registre a versão do SDK,
do SDL2, do FFmpeg e do LLVM ao relatar o resultado do teste.

## Teste no PS5 13.60

1. Coloque um episódio diretamente na pasta `AniT` na raiz do pendrive. O app
   testa `/mnt/usb0/AniT` até `/mnt/usb3/AniT`. No armazenamento interno,
   coloque outro episódio diretamente em `/data/AniT/episodes`.
2. Abra o ELF pelo ambiente homebrew que você já usa. A barra superior fica
   azul com um controle reconhecido e âmbar enquanto aguarda.
3. Selecione o cartão esquerdo para USB ou direito para armazenamento interno
   com o direcional. Pressione **X** para testar a origem selecionada e abrir o
   primeiro episódio legível.
4. Confira o indicador central de cada cartão. Verde indica que o app leu um
   byte de um episódio. Âmbar indica pasta acessível sem episódio legível.
   Vermelho indica que o app não conseguiu acessar ou listar a pasta. O
   indicador escuro indica uma origem ainda não testada.
5. Durante o vídeo, use **X** para pausar ou retomar e **Círculo** para voltar
   aos cartões. Teste um MP4 e depois um MKV, deixando um arquivo de cada vez
   na pasta para garantir que o app abra o episódio desejado.
6. Se quiser testar outra porta USB, encerre com **Círculo**, mova o pendrive e
   abra o app de novo. Registre a cor dos dois cartões e, se o ambiente
   exibir a saída do ELF, as linhas com os caminhos e resultados.

O diagnóstico verifica os arquivos diretamente na pasta de teste. O player
deste incremento reproduz apenas a imagem. Áudio, avanço, troca de faixas e
legendas ficam para os próximos incrementos do passo 3.

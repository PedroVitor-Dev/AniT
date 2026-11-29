# Protótipo do cliente AniT para PS5

Este executável testa abertura em tela cheia, entrada do DualSense, acesso às
pastas e a imagem de episódios locais e pela LAN no firmware 13.60.

## Build

Use um ambiente POSIX com o [SDK Prospero](https://github.com/ps5-payload-dev/sdk),
LLVM/LLD, SDL2 2.0.18 ou superior e FFmpeg com libavformat, libavcodec,
libavutil, libswscale, suporte a HTTP/TCP e Jansson. Instale as bibliotecas
compiladas para PS5 no SDK.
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
deste incremento reproduz a imagem. Áudio, troca de faixas e legendas ainda
precisam ser implementados.

## Rede local

1. Inicie o [servidor LAN do AniT](../../tools/ps5/README.md) no PC conectado à
   mesma rede do console.
2. Salve a URL completa do catálogo em `/data/AniT/lan.txt` no PS5, em uma única
   linha de texto sem BOM. Atualize o arquivo se reiniciar o servidor.
3. Selecione o terceiro cartão, à direita, e pressione **X**. O app registra
   os títulos recebidos no log e tenta abrir o primeiro episódio válido.
   O indicador do cartão informa se o catálogo retornou um episódio válido.
4. Durante o vídeo, use **Esquerda/Direita** para voltar ou avançar 10 segundos.
   Confirme com um arquivo que tenha mais de 20 segundos e repita o teste em
   um MP4 e num MKV. Use **Círculo** para voltar aos cartões.

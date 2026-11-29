# Protótipo do cliente AniT para PS5

Este executável testa abertura em tela cheia, entrada do DualSense e leitura de
episódios no firmware 13.60.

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

1. Coloque um episódio diretamente na pasta `AniT` na raiz do pendrive. O app
   testa `/mnt/usb0/AniT` até `/mnt/usb3/AniT`. No armazenamento interno,
   coloque outro episódio diretamente em `/data/AniT/episodes`.
2. Abra o ELF pelo ambiente homebrew que você já usa. A barra superior fica
   azul com um controle reconhecido e âmbar enquanto aguarda.
3. Selecione o cartão esquerdo para USB ou direito para armazenamento interno
   com o direcional. Pressione **X** para testar a origem selecionada.
4. Confira o indicador central de cada cartão. Verde indica que o app leu um
   byte de um episódio. Âmbar indica pasta acessível sem episódio legível.
   Vermelho indica que o app não conseguiu acessar ou listar a pasta. O
   indicador escuro indica uma origem ainda não testada.
5. Se quiser testar outra porta USB, encerre com **Círculo**, mova o pendrive e
   abra o app de novo. Registre a cor dos dois cartões e, se o ambiente
   exibir a saída do ELF, as linhas com os caminhos e resultados.

O diagnóstico verifica os arquivos diretamente na pasta de teste. Ele não
percorre subpastas nem decodifica vídeo. O app só abre os arquivos para leitura.

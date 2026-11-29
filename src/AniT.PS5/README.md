# Protótipo do cliente AniT para PS5

Este executável testa abertura em tela cheia, entrada do DualSense, acesso às
pastas e a imagem de episódios locais e pela LAN no firmware 13.60.

## Build

Use um ambiente POSIX com o [SDK Prospero](https://github.com/ps5-payload-dev/sdk),
LLVM/LLD, SDL2 2.0.18 ou superior, SDL2_ttf e FFmpeg com libavformat, libavcodec,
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

1. Coloque uma fonte TrueType de sua escolha em `/data/AniT/font.ttf`. O
   navegador local usa essa fonte para mostrar caminhos e nomes de arquivos.
2. Crie uma subpasta com um MP4 e um MKV no pendrive e outra no armazenamento
   interno, dentro de `/data/AniT`. Abra o ELF.
3. Selecione **USB** (cartão esquerdo) ou **armazenamento interno** (cartão do
   meio) e pressione **X**. O USB lista os volumes disponíveis de `usb0` até
   `usb3`. Use **Cima/Baixo** para selecionar, **X** para entrar numa pasta
   ou abrir um episódio e **Círculo** para voltar.
4. Dentro da pasta desejada, pressione **Triângulo** para salvá-la como
   pasta inicial daquela origem. Saia e reabra a biblioteca para verificar
   a restauração. O app salva a preferência em `/data/AniT`.
5. Desligue o PC e repita a reprodução a partir das duas origens. No vídeo,
   use **X** para pausar ou retomar e **Círculo** para voltar à lista.
6. Após sair do vídeo, remova o pendrive e confira se o navegador volta à
   lista de volumes. Use **Options** para atualizar após reconectar o USB.

O player reproduz a imagem. Áudio, troca de faixas e legendas ainda precisam
ser implementados.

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

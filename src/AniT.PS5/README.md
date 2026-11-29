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

O executável fica em `src/AniT.PS5/build/anit-ps5.elf`. A interface inclui a
fonte [Atkinson Hyperlegible Next](fonts/AtkinsonHyperlegibleNext-OFL.txt)
no ELF. Registre a versão do SDK, do SDL2, do FFmpeg e do LLVM ao relatar
o resultado do teste.

## Teste no PS5 13.60

1. Crie uma subpasta com um MP4 e um MKV no pendrive e outra no armazenamento
   interno, dentro de `/data/AniT`. Abra o ELF.
2. Selecione **Pendrive USB** (cartão esquerdo) ou **Armazenamento interno** (cartão do
   meio) e pressione **X**. O USB lista os volumes disponíveis de `usb0` até
   `usb3`. Use **Cima/Baixo** para selecionar, **X** para entrar numa pasta
   ou abrir um episódio e **Círculo** para voltar.
3. Dentro da pasta desejada, pressione **Triângulo** para salvá-la como
   pasta inicial daquela origem. Saia e reabra a biblioteca para verificar
   a restauração. O app salva a preferência em `/data/AniT`.
4. Desligue o PC e repita a reprodução a partir das duas origens. No vídeo,
   use **X** para abrir os controles de pausa e retomar e **Círculo** para voltar à lista.
5. Após sair do vídeo, remova o pendrive e confira se o navegador volta à
   lista de volumes. Use **Options** para atualizar após reconectar o USB.

O player reproduz a imagem. Áudio, troca de faixas e legendas ainda precisam
ser implementados.

## Progresso e próximo episódio

- As listas marcam episódios interrompidos com **Continuar**. Pressione **X**
  para reproduzir a partir da posição salva. **R1** abre o próximo vídeo da
  mesma lista. No último episódio, **R1** volta à lista.
- O player atualiza `/data/AniT/progress.json` a cada 15 segundos durante a
  reprodução e ao sair. Chegar ao fim remove a posição salva.
- A identificação usa o caminho do arquivo local ou o nome relativo do
  episódio no catálogo LAN. Mudar um arquivo local de pasta ou trocar a porta
  USB pode mudar seu caminho. Reiniciar o servidor LAN preserva o progresso
  desde que o nome relativo do episódio seja o mesmo.
- Para validar, abra um episódio de cada origem, assista por mais de 15
  segundos e saia com **Círculo**. Feche o AniT, reabra, confirme **Continuar**
  e teste **R1**. Termine um episódio e confira se a marca desaparece.

## Rede local

1. Inicie o [servidor LAN do AniT](../../tools/ps5/README.md) no PC conectado à
   mesma rede do console.
2. Salve a URL completa do catálogo em `/data/AniT/lan.txt` no PS5, em uma única
   linha de texto sem BOM. Atualize o arquivo se reiniciar o servidor.
3. Abra o cartão **Rede local**, à direita. Na lista de episódios, use
   **Cima/Baixo** para escolher e **X** para reproduzir.
4. Durante o vídeo, use **Esquerda/Direita** para voltar ou avançar 10 segundos.
   Confirme com um arquivo que tenha mais de 20 segundos e repita o teste em
   um MP4 e num MKV. Use **Círculo** para voltar à lista e novamente para
   voltar à tela inicial.

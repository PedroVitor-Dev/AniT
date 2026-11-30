# AniT Player de episódios · PPSA93617

Extraia o ZIP e copie a pasta PPSA93617 completa para /data/homebrew/ como no teste de tela. Abra o AniT, escolha Demonstração e pressione X. O clipe de oito segundos tem movimento e retorna ao menu no fim. X pausa ou retoma. Círculo volta ao menu e, no menu, encerra o aplicativo.

O player lê um MP4 H.264 Baseline de até 1280 × 720, somente vídeo. Para testar um episódio, coloque-o em AniT/episodio.mp4 na raiz do pendrive ou em /data/AniT/episodio.mp4. O título procura o pendrive de usb0 a usb3. A leitura dessas pastas depende do acesso concedido ao título pelo ambiente do console.

Para preparar uma cópia compatível no Windows com FFmpeg no PATH:

```powershell
.\Preparar-Episodio.ps1 -Entrada ".\Episódio 01.mkv" -Saida ".\episodio.mp4"
```

O ZIP inclui a pasta AniT com um vídeo de teste de seis segundos. Copie essa pasta inteira para a raiz do pendrive e selecione Pendrive no player. Inclua essa pasta na raiz do ZIP ao empacotar a versão.

O script também aceita -FFmpeg com o caminho do executável. A demonstração sintética foi gerada com o filtro testsrc2 do FFmpeg a 640 × 360 e 24 quadros/s.

## Compilação

O build-media.ps1 usa os parâmetros declarados no início do script. Use PacBrew v0.41.1, Clang/LLD 20, pkgconf, o checkout do ps5-homebrew-ui em 7cf1fcd e suas ferramentas nativas native_app_builder e libc_builder. Use h264bsd (https://github.com/oneam/h264bsd) em 42bcb5d753ad86d84903354bf3c68423c28adb7b e minimp4 (https://github.com/lieff/minimp4) em 741a704744895416258daef4a789965c528130c2. Os fontes das dependências são compilados para o alvo. A interface usa a marca branca existente do AniT em um menu bitmap incorporado ao executável.

O script verifica o executável graphics-eboot.bin. Para o pacote, use esse arquivo como eboot.bin e libc.prx em sce_module. Copie sce_sys, demo.mp4 e as licenças de h264bsd, minimp4 e ps5-homebrew-ui junto ao título. Preparar-Episodio.ps1 fica fora da pasta do título para uso no PC.

O teste no Windows decodificou todos os 192 quadros da demonstração e os oito quadros de um segundo arquivo convertido pelo script. A saída de vídeo da versão anterior foi confirmada no PS5 13.60. No PPSA93616, a demonstração reproduziu e pausou no console. A revisão PPSA93617 redesenha o menu em 1920 × 1080. A nitidez e a leitura do USB aguardam teste no aparelho.

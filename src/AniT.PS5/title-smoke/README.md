# AniT como título de teste no PS5

Este protótipo usa notificações do sistema para confirmar que o menu abriu
o aplicativo e que o botão **X** foi recebido. **Círculo** encerra o teste.
O teste também encerra após cerca de dez segundos. O código do teste não
abre arquivos, não usa a rede e não grava dados.

O ZIP usa o empacotador e o runtime aberto de
[PS5 Homebrew UI](https://github.com/abhi245y/ps5-homebrew-ui/tree/7cf1fcd).
Compile `main.c` com o SDK Prospero para `x86_64-sie-ps5` e passe
`-fplt` depois das opções padrão da toolchain, usando
`tooling/native/app_crt.cpp` e `tooling/native/ps5-pie.ld` daquele
projeto. O empacotador converte o PIE em ELF de título e gera o `eboot.bin`.
O ELF do player tem um ponto de entrada de payload.

O título usa a estrutura abaixo. O identificador é provisório e deve estar
livre no console de teste.

```text
PPSA93611/
  eboot.bin
  sce_module/
    libc.prx
  sce_sys/
    icon0.png
    param.json
```

O pacote usa o `libc.prx` gerado do código-fonte aberto e verificado pelo
SHA-256 publicado pelos autores. A abertura do protótipo no firmware
13.60 ainda precisa ser validada.

Extraia o ZIP e copie a pasta `PPSA93611` para `/data/homebrew/` no
ambiente homebrew já configurado. Abra **AniT - Teste de controle v4** pelo
ícone. Confirme se aparecem a notificação de abertura e a confirmação
depois de pressionar **X**.

O primeiro título, `PPSA93608`, foi registrado no PS5 13.60, mas o
executável falhou na abertura com `SIGSEGV` em endereço zero. A revisão
remove a chamada para ocultar a tela inicial e o uso de `memset` antes
da primeira notificação. As chamadas de serviço do teste passam pela PLT.

### Resultado da revisão no firmware 13.60

O `PPSA93609` também chegou ao menu e falhou ao abrir, com `SIGSEGV`
no processo `eboot.bin` (`RIP=0`, endereço da falha igual a zero).
O quadro `0x40016b` corresponde ao retorno da chamada de `main` no
startup. O painel não identifica o destino indireto que ficou nulo.
A troca de GOT para PLT no código do teste não resolveu a falha.

Os registros do [Nuvio no 13.60](https://github.com/bilawalriaz/nuvio-ps5-homebrew/blob/main/docs/VALIDATION.md)
documentam uma falha de abertura quando o linker selecionou
`libkernel_web.prx` e a recuperação ao carregar `libkernel.prx`. O Nuvio
registra no console o mesmo SHA-256 do runtime aberto usado no AniT.
A documentação do [PS5 Homebrew UI](https://github.com/abhi245y/ps5-homebrew-ui/tree/7cf1fcd)
registra seus próprios testes em 6.02 e 12.70.

A inspeção do executável v2 encontrou `libkernel_web.prx`. Ao montar a
lista de stubs no link do título, use `libkernel.so` e exclua os candidatos
`libkernel_web.so`, `libkernel_sys.so` e `libkernel_stub_weak.so`. Na v3,
o ELF de título final contém `libkernel.prx` e o contêiner passou na
verificação de integridade. A correspondência com a falha encontrada pelo
Nuvio orientou a revisão.

No PS5 13.60, a v3 abriu e confirmou o botão X. O `SIGSYS` posterior
aponta para `0x40017c`, o retorno da chamada a `exit` no CRT.
A v4 intercepta o retorno de `main` e pede ao sistema para fechar o
título via `sceSystemServiceLoadExec("exit", ...)`. Se o pedido retornar,
o app orienta a saída pelo botão PS e aguarda.

### Validação da v4 no PS5 13.60

O teste em console confirmou que o `PPSA93611` abre pelo ícone, exibe a
notificação de inicialização, reconhece **X** no DualSense e retorna ao menu
sem a tela de erro. A captura final mostra a notificação de confirmação já
no menu. Esse resultado cobre a abertura, o controle e a saída do título.
A interface gráfica, os arquivos locais e a reprodução ainda não foram
validados no pacote nativo.

SHA-256 do ZIP testado: `c30786b923f3996b55344a66fcc2ebca309a2664768e0ecea90660f78ec977a4`.


### Teste de tela PPSA93612

O título apresenta três cartões. Use **Esquerda/Direita** para mudar o foco,
**X** para deixar o cartão selecionado verde e **Círculo** para voltar ao menu.
O título encerra após cerca de um minuto se nenhum botão de saída for usado.
Os cartões ainda não abrem bibliotecas ou vídeos. A abertura e a saída vistas
no PPSA93611 são a referência. O teste de tela ainda aguarda execução no console.

Para esta revisão, compile também `display.c` com SDL2 do PacBrew. Use as
flags de `prospero-pkg-config --cflags --libs sdl2` e acrescente
`--wrap=nl_langinfo --wrap=___mb_cur_max` na etapa de link do título.
Mantenha o stub nativo `libkernel.so` e confira `libSceVideoOut.prx` no ELF.


### Revisão de tela PPSA93613

No PS5 13.60, o PPSA93612 exibiu a notificação de inicialização e caiu
antes da tela. O retorno `0x4f4724` aponta para a chamada de
`PS5_Keyboard_Init` dentro de `PS5_CreateDevice` da SDL2.

O teste usa o DualSense nativo. Acrescente ao link do PPSA93613
`--wrap=PS5_Keyboard_Init --wrap=PS5_Keyboard_Open --wrap=PS5_Keyboard_PumpEvents`.
O executável revisado chama as substituições locais ao criar o dispositivo
de vídeo. A exibição dos cartões ainda precisa ser confirmada no console.


### Revisão de tela PPSA93614

O PPSA93613 chegou ao primeiro desenho no PS5 13.60 e retornou ao menu
após a falha de imagem. O PPSA93614 pede o framebuffer do backend nativo
da SDL2, usa a resolução atual do console e exibe a etapa e o erro da
SDL2 quando não consegue abrir ou desenhar a tela.

O [VLC para PS5](https://github.com/ZiZc3/VLC) é uma referência para o
player completo. Seu título usa PS5_Vulkan, compila FFmpeg e libVLC para
o alvo e oferece reprodução local, rede e controle ou envio pelo navegador.
Esse pipeline serve para comparar o empacotamento e os problemas de link
do player completo. O teste de tela atual usa a saída de vídeo da SDL2.


### Referência do MPC-HC para PS5

O [MediaPlayerClassicPS5](https://github.com/MisterTemaki/MediaPlayerClassicPS5)
usa FFmpeg 7.1.5 compilado para PS5 e oferece dois caminhos de vídeo: renderização
por software e Vulkan/RADV. O projeto registra no firmware 13.60 a abertura da
saída Vulkan e a decodificação por hardware de H.264 e HEVC Main10 em 4K.
Também registra o estado das importações e a inicialização do vídeo em `boot.log`.

Para o AniT, a referência imediata é o caminho de software e seu diagnóstico
de vídeo. Depois de confirmar a apresentação de quadros, use o build de FFmpeg
para título nativo como referência para testar MP4/H.264 e MKV. O caminho
Vulkan e a decodificação por hardware entram após essa validação.

### Revisão de tela PPSA93615

No firmware 13.60, a v3 abriu a janela e informou `obter superficie: Out of memory`.
O backend PacBrew cria uma superfície para o display e outra para a janela.
A v4 usa um buffer estático de 1920 × 1080 para os pixels da janela única.
Acrescente `--wrap=SDL_CreateRGBSurfaceWithFormat_REAL` às opções de link
da v3. O teste no console deve mostrar os três cartões, mudar a seleção
com o direcional, marcar em verde com X e sair com Círculo.

**Resultado no PS5 13.60.** O PPSA93615 iniciou e exibiu os três cartões,
com a seleção azul no cartão central. Esta versão serve de referência para
o primeiro quadro da interface. A confirmação em verde com X e a saída com
Círculo ainda aguardam validação nesta revisão.

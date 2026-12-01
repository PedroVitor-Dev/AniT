# AniT Player de episódios · PPSA93621

Extraia o ZIP. Copie PPSA93621 para /data/homebrew/ no PS5. O menu em 1080p inicia com Rede local selecionada. A demonstração de oito segundos continua disponível no último cartão.

No PC, com Node.js instalado, abra PC/Iniciar-LAN.cmd para compartilhar a pasta AniT incluída no ZIP. Para outra pasta, arraste-a sobre o iniciador. Na compilação atual do AniT para Windows, a mesma função está em Configurações → Reprodução → Compartilhar pasta com o PS5. Encerre o servidor fechando a janela dele.

Com o PC e o PS5 na mesma rede local, selecione Rede local e pressione X. A descoberta usa UDP 48765 e o vídeo usa HTTP 8765. Se houver mais de uma interface no PC, execute `node lan-server.mjs "pasta" IPv4-do-PC 8765 --discover` na pasta PC. Permita o servidor no firewall da rede privada se o Windows solicitar. A descoberta seleciona o primeiro MP4 ou o último episódio escolhido no controle web do PC. Para mudar de episódio durante uma sessão, volte ao menu do player e abra Rede local novamente.

Para o teste offline, copie AniT para a raiz do pendrive e abra Pendrive no PS5. O arquivo AniT/episodio.mp4 incluído tem 105 segundos e relógio na imagem. O cartão Armazenamento lê /data/AniT/episodio.mp4.

Durante o vídeo, X pausa ou retoma, Círculo volta, esquerda/direita desloca cinco segundos, L1/R1 desloca dez segundos e Triângulo avança 85 segundos. O player salva a posição em milissegundos a cada dez segundos, na pausa e ao voltar. Os arquivos JSON ficam em /data/AniT por usuário do console e assinatura do arquivo. O mesmo episódio, idêntico em bytes, pode retomar de outra fonte no PS5. A conclusão do vídeo remove a marca. A demonstração embutida começa sempre do início.

O servidor entrega o arquivo original por HTTP Range. O player desta revisão decodifica vídeo H.264 Baseline por software, em MP4 até 1280 × 720. Para preparar uma cópia compatível no Windows com FFmpeg no PATH:

```powershell
.\Preparar-Episodio.ps1 -Entrada ".\Episódio 01.mkv" -Saida ".\episodio.mp4"
```

## Compilação

O build-media.ps1 usa os parâmetros declarados no início do script. Use PacBrew v0.41.1, Clang/LLD 20, pkgconf, o checkout do ps5-homebrew-ui em 7cf1fcd e suas ferramentas nativas native_app_builder e libc_builder. Use h264bsd (https://github.com/oneam/h264bsd) em 42bcb5d753ad86d84903354bf3c68423c28adb7b e minimp4 (https://github.com/lieff/minimp4) em 741a704744895416258daef4a789965c528130c2. Os fontes das dependências são compilados para o alvo. A interface usa a marca branca existente do AniT em um menu bitmap incorporado ao executável.

O script verifica o executável graphics-eboot.bin. Para o pacote, use esse arquivo como eboot.bin e libc.prx em sce_module. Copie sce_sys, demo.mp4 e as licenças de h264bsd, minimp4 e ps5-homebrew-ui junto ao título. Preparar-Episodio.ps1 fica fora da pasta do título para uso no PC.

O teste no Windows comparou os pixels de 1.000 quadros nas leituras HTTP e local, verificou a identidade do episódio e os destinos de seek e retomada. O transporte foi testado em loopback. Descoberta por broadcast, streaming, atalhos e persistência aguardam validação no PS5 13.60.

A revisão LAN v2 pode ser instalada usando o servidor do PPSA93618. O PS5 usa poll para aguardar o socket e informa a etapa TCP ou HTTP, o destino e o código em caso de falha. No PC, a prova de um byte retornou 206 com Content-Range válido.

Na revisão LAN v3, o cartão Armazenamento tenta abrir /data/AniT/episodio.mp4. Se a abertura falhar, lê /app0/episodio.mp4 ao lado de eboot.bin. Para montar o pacote, copie AniT/episodio.mp4 para a raiz da pasta PPSA93621 junto com demo.mp4. Para trocar o episódio, prepare essa pasta no PC antes de instalar. Os erros de formato de um arquivo aberto são exibidos normalmente.

Na revisão anterior, o PS5 descobriu o PC e retornou erro 13 em fcntl(F_SETFL) antes de connect. A LAN v4 solicita SOCK_NONBLOCK ao criar o socket com a API do SDK. A espera pela conexão pendente continua limitada a quatro segundos. O cartão Armazenamento abriu no console com o pendrive conectado; o teste sem pendrive ainda está pendente.

**Teste no console — PPSA93621, PS5 13.60.** O usuário confirmou a reprodução pela rede local após restaurar AniT/episodio.mp4 na pasta compartilhada pelo servidor no PC. Com o arquivo ausente, o pedido de um byte retornava HTTP 404; após a restauração, retornou HTTP 206 e o teste no console funcionou com a mesma versão instalada. A reprodução pelo pendrive e pelo armazenamento interno também foi confirmada nos testes anteriores.

## Interface do PPSA93622

O menu em 1080p usa Segoe UI, a paleta do dashboard do AniT para Windows,
a logo branca, Baki-pi e o ornamento do player. O direcional navega pelos
quatro cartões em uma grade 2 × 2 e o contorno ciano ganha brilho ao mudar
de seleção. Rede local é o foco inicial.

Para regenerar a arte antes de compilar, execute Render-Menu.ps1 em
PowerShell no Windows com -Assets apontando para a pasta assets na raiz do
repositório. O script grava menu.bmp ao lado do código. A arte e o pacote
foram conferidos no PC. A animação e a navegação aguardam teste no PS5.

## Envio de episódios do PC no PPSA93623

Na tela inicial, aperte Quadrado e mantenha a tela de recebimento aberta.
No navegador do PC, abra o endereço mostrado no PS5, normalmente no formato
http://IP-do-PS5:7070. Digite o PIN e envie um MP4 H.264 Baseline de até 720p
e 2 GiB. Ao terminar, pressione Círculo e escolha o cartão indicado na TV.

O AniT tenta gravar em /data/AniT/episodio.mp4. Quando a pasta não aceita
gravação, ele busca uma pasta AniT gravável nos pendrives de usb0 a usb3.
Um envio concluído substitui o arquivo de destino. O arquivo temporário
é removido quando o navegador desconecta ou o modo de recebimento fecha.
A página é servida pelo PS5. O PC usa apenas um navegador nessa operação.

O teste do receptor no Windows verificou o carregamento da página, o PIN,
a cópia íntegra do MP4 e a preservação do episódio anterior após erro de
formato ou interrupção. A aceitação de TCP e a escrita no PS5 aguardam
validação no console.

## Conexão com o episódio no AniT para Windows

No PS5, abra a tela de recebimento com Quadrado. No cartão do episódio no
Windows, clique em PS5, informe o endereço e o PIN da TV e escolha
Enviar episódio e posição. O AniT usa um MP4 disponível na biblioteca. Para
usar uma cópia preparada com Preparar-Episodio.ps1, marque a opção de escolher
outro arquivo e selecione o MP4 do mesmo episódio.

O PS5 associa o arquivo recebido ao episódio e ao perfil do Windows. Ao abrir
o cartão do destino, a reprodução começa na posição enviada. Posição e
conclusão ficam na pasta gravável do vídeo enviado. O console registra o
progresso na pausa, ao voltar e a cada dez segundos durante a reprodução.

Para trazer o progresso, volte à tela de recebimento e abra o mesmo episódio
e perfil no Windows. Informe o PIN atual e use Trazer progresso do PS5. O
AniT mostra as duas posições e pede confirmação antes de atualizar o perfil.
Faça a importação antes de enviar outro episódio ao mesmo destino. O modo
de envio recebe um episódio por destino, e um novo envio substitui o anterior.
Esse fluxo usa o upload direto do AniT para Windows. Envio via navegador e
reprodução pela opção Rede local têm seus fluxos próprios.

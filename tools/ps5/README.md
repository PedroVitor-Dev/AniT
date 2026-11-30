# AniT para PS5

O alvo inicial é o PS5 com firmware 13.60. O cliente de TV terá duas entradas:

- **Rede local**. O computador publica o catálogo e transmite os arquivos originais por HTTP com suporte a intervalos de bytes para buscar outro ponto do episódio.
- **Pastas do console**. O usuário seleciona um diretório legível no pendrive ou no armazenamento interno. O cliente lista os episódios sem precisar do PC.

O [PS Play](https://github.com/MounirHero/PS-PLAY-3.0) relata testes até o firmware 13.60. A validação do AniT precisa cobrir o acesso normal a cada pasta no ambiente do app, além de vídeo, áudio, legendas e navegação pelo DualSense.

## Servidor de desenvolvimento no PC

Com Node.js instalado, execute a partir da raiz do repositório. Substitua o endereço IPv4 pelo da interface do PC conectada à mesma rede do console.

```powershell
node tools/ps5/lan-server.mjs 'D:\Anime' 192.168.1.50 8765
```

O comando imprime a URL do catálogo. Use uma rede local confiável e compartilhe essa URL somente com quem deve ter acesso aos episódios. O acesso usa um identificador aleatório na URL e o tráfego HTTP não é criptografado. A listagem é montada na inicialização. Reinicie o servidor depois de adicionar títulos e use a nova URL.

O catálogo contém um array `episodes`, com o caminho relativo em `name` e a rota de mídia em `url`. A rota de mídia aceita `GET`, `HEAD` e um intervalo `Range: bytes=…` por requisição. O servidor entrega o arquivo original sem transcodificação. Codecs, múltiplas faixas e legendas embutidas dependem do cliente.

## Assistir e controlar pelo navegador

O servidor imprime dois endereços além do catálogo.

1. No navegador que você já usa no PS5, abra **Assistir na TV**. Para o
   primeiro teste, escolha um MP4 com vídeo H.264 e áudio AAC.
2. Para escolher episódios pelo PC, selecione **Ativar controle pelo PC** na
   tela do PS5. No PC, abra **Controle no PC** e escolha um episódio. O PS5
   precisa manter a tela de reprodução aberta.
3. Se o navegador bloquear a reprodução automática, pressione **Reproduzir
   no navegador** na tela do PS5.

As URLs mudam a cada início do servidor. A mídia fica no PC e a tela depende
dos formatos aceitos pelo navegador.

## Medir a transmissão

Execute o benchmark com Node.js em um segundo dispositivo conectado à mesma
rede do PC. O número opcional seleciona o episódio pela ordem do catálogo,
começando em 1.

```powershell
node tools/ps5/lan-benchmark.mjs '<URL do catálogo>' 1
```

O teste mede o tempo de obtenção do catálogo, a latência até o primeiro byte
no início e no meio do arquivo e a taxa de uma transferência de até 32 MiB.
Use um episódio acima de 32 MiB para medir a taxa e repita três vezes por
conexão. Um teste no próprio PC mede o caminho local pelo sistema operacional.

No PS5, use o mesmo MP4 e MKV em cada conexão disponível. Repita três vezes
em cada cenário e anote:

- Tempo até a primeira imagem. Procure `Playback [LAN] first frame` na
  saída do app. O intervalo começa ao abrir a mídia, depois do catálogo.
- Tempo do avanço até a primeira imagem. Com o vídeo rodando, pressione
  **Direita** uma vez e procure `Playback [LAN] first frame after seek`.
- Travamentos visíveis durante um trecho com bitrate alto. Repita a
  reprodução pelo USB e compare os sintomas para orientar o diagnóstico.

Compare os resultados de Ethernet e Wi-Fi com o mesmo arquivo antes de
ajustar o buffer. Os tempos do console incluem leitura e decodificação.

## Validação no console

1. Abrir o mesmo episódio pela LAN, por USB e pelo armazenamento interno.
2. Avançar para o meio do episódio e conferir quanto tempo a reprodução leva para retomar.
3. Testar um MP4 e um MKV real do acervo com múltiplas faixas e legenda. Confirmar a troca de áudio e a renderização da legenda.
4. Desconectar a rede e verificar a reprodução local. Remover o pendrive após o teste e conferir o comportamento do seletor.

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

## Validação no console

1. Abrir o mesmo episódio pela LAN, por USB e pelo armazenamento interno.
2. Avançar para o meio do episódio e conferir quanto tempo a reprodução leva para retomar.
3. Testar um MP4 e um MKV real do acervo com múltiplas faixas e legenda. Confirmar a troca de áudio e a renderização da legenda.
4. Desconectar a rede e verificar a reprodução local. Remover o pendrive após o teste e conferir o comportamento do seletor.

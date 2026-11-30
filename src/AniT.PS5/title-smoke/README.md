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
PPSA93609/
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

Extraia o ZIP e copie a pasta `PPSA93609` para `/data/homebrew/` no
ambiente homebrew já configurado. Abra **AniT - Teste de controle v2** pelo
ícone. Confirme se aparecem a notificação de abertura e a confirmação
depois de pressionar **X**.

O primeiro título, `PPSA93608`, foi registrado no PS5 13.60, mas o
executável falhou na abertura com `SIGSEGV` em endereço zero. A revisão
remove a chamada para ocultar a tela inicial e o uso de `memset` antes
da primeira notificação. As chamadas de serviço do teste passam pela PLT.

# AniT como título de teste no PS5

Este protótipo usa notificações do sistema para confirmar que o menu abriu
o aplicativo e que o botão **X** foi recebido. **Círculo** encerra o teste.
O teste também encerra após cerca de dez segundos. O código do teste não
abre arquivos, não usa a rede e não grava dados.

Compile `main.c` com o SDK Prospero e gere o executável nativo com o
[ps5link](https://github.com/Rufidj/ps5link-sdk), seguindo a seção
*Writing an application*. Esse fluxo usa o objeto de inicialização de título
do ps5link e produz um `eboot.bin` a partir do ELF de título. O ELF do player
tem um ponto de entrada de payload e não serve como executável do título.

O título usa a estrutura abaixo. O identificador é provisório e deve estar
livre no console de teste.

```text
PPSA93608/
  eboot.bin
  sce_module/
    libc.prx
  sce_sys/
    icon0.png
    param.json
```

O [ps5link](https://github.com/Rufidj/ps5link-sdk#packaging-and-installing)
exige um módulo Sony `libc.prx` assinado e compatível com o firmware. O
repositório não inclui esse módulo. A abertura do protótipo no firmware
13.60 ainda precisa ser validada.

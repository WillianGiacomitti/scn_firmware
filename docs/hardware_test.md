# Roteiro de testes do firmware (etapa 1, FW 1.0.0)

Duas partes:
- **A. No PC, sem placa:** compilar e rodar os testes automáticos do interpretador.
- **B. Com a placa:** gravar, digitar os comandos no monitor serial e conferir resposta + o que acontece fisicamente.

Todos os comandos abaixo são rodados no terminal do VS Code, na pasta `scn_firmware`. Se `pio` não for reconhecido, use o caminho completo: `& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe"` no lugar de `pio`.

---

## A. No PC (sem placa)

### A.1 Pré-requisito: gcc para o ambiente `native`
Os testes `native` compilam e rodam no próprio Windows, então precisam de um `gcc`/`g++` no PATH. Uma opção:
1. Instalar o MSYS2 (`winget install MSYS2.MSYS2`).
2. No terminal "MSYS2 UCRT64": `pacman -S mingw-w64-ucrt-x86_64-gcc`.
3. Pôr `C:\msys64\ucrt64\bin` no PATH do Windows e reabrir o VS Code.
4. Conferir: `g++ --version` deve mostrar a versão.

### A.2 Compilar
```
pio run -e main
pio run -e calibrador
```
Na primeira vez o PlatformIO baixa a plataforma pioarduino (algumas centenas de MB).

**Como ler:** cada um deve terminar com
```
========================= [SUCCESS] Took X seconds =========================
```
Se aparecer `[FAILED]`, o erro de verdade é a primeira linha com `error:` mais acima (arquivo:linha). Copie essa linha e me mande.

> Observação: no meu ambiente o download da plataforma falhou porque a rede bloqueou `release-assets.githubusercontent.com`. Se acontecer aí também (erro `ConnectionResetError 10054`), tente outra rede (ex.: roteador do celular) só para o primeiro download.

### A.3 Testes do interpretador
```
pio test -e native
```
**Como ler:** a saída lista cada teste com `PASS` e termina com um resumo:
```
test/test_protocol/test_main.cpp:...:test_ping_status    [PASSED]
...
17 test cases: 17 succeeded
```
- Esperado: **17 testes, 0 falhas**.
- Uma falha aparece como `[FAILED]` com arquivo:linha e uma mensagem tipo `Expected 4 Was 0. ZOOM:IN:49`. O texto no fim é o comando testado; os números são o código do erro (`0` = ok, `1` = vazio, `2` = FORMATO, `3` = ALVO, `4` = ACAO, `5` = VALOR).
- Erro `gcc not found` / `'g++' não é reconhecido`: volte ao A.1.

O que os testes cobrem: todos os comandos da tabela da seção 5 (inclusive em minúsculas, com espaços e `\r\n`), os limites 50/5000 ms, os quatro tipos de erro, linha vazia, linha de 64 caracteres aceita e de 65+ rejeitada com uma só resposta, e a conta do `ZOOM_MS` (piso em 0, zerada no `ZOOM:HOME`).

---

## B. Com a placa

### B.1 Montagem antes de ligar
- Na XIAO ESP32C6: servo ZOOM no pino **D10** (GPIO18), servo SHOT no **D8** (GPIO19), relé no **D2** (GPIO2), ligado no furo GPIO0 do soquete ESP-01 do módulo.
- Servos com 5 V próprio e **GND comum** com o ESP32.
- Cabo USB da câmera passando pelo relé (só GND cortado, VBUS desligado). Câmera ligada na fonte de 5 V.
- Para o primeiro teste, pode deixar os servos fora da câmera (só observar o movimento).

### B.2 Gravar e abrir o monitor
A XIAO ESP32C6 tem só a USB nativa do C6 (no seu PC, a COM9). O ambiente `board = seeed_xiao_esp32c6` já manda o `Serial` por ela.

```
pio run -e main -t upload --upload-port COM9
pio device monitor -e main -p COM9 --echo --eol LF
```
`--echo` mostra o que você digita; `--eol LF` manda `\n` no Enter. Para sair do monitor: `Ctrl+C`. O `-e main` faz o monitor ler o `platformio.ini`, que desliga RTS/DTR. Sem isso, o monitor segura o C6 em reset e aparece `Disconnected (Write timeout)` a cada tecla. Em outro terminal serial (Arduino IDE, PuTTY etc.), também deixe RTS e DTR desligados.

Se o upload não conectar: segure **BOOT**, aperte e solte **RESET**, solte **BOOT** e grave de novo; depois aperte **RESET** uma vez.

**Sobre o `# PRONTO`:** na USB nativa, um RESET derruba a porta COM9 junto com o chip. O firmware espera até 1,5 s pelo monitor antes de mandar o `# PRONTO`; se o monitor demorar mais para reconectar, a linha se perde. Isso é normal e não é falha: o PC sincroniza com `PING`. Se não aparecer, siga direto para o passo 2.

**Alternativa ao monitor: painel web.** Feche o monitor serial (só um programa pode usar a COM9 por vez) e rode:
```
python tools/esp32_panel.py --port COM9
```
O navegador abre em `http://127.0.0.1:8000`, com botões para todos os comandos da tabela abaixo, um campo de comando manual e o log da serial. A resposta de cada comando aparece em "Última resposta", com o tempo em ms. Para encerrar, use `Ctrl+C` no terminal: o painel envia `USB:OFF` antes de fechar.

### B.3 Sequência de testes
Com o monitor aberto, siga a tabela na ordem. Marque ✔ ou ✘ e anote o que for diferente.

| # | Digite | Resposta esperada (exata) | Observar | ✔/✘ |
|---|---|---|---|---|
| 1 | *(RESET ou recém-gravado)* | `# PRONTO FW=1.0.0` (pode não aparecer, ver B.2) | Relé **não** estala no boot; servos vão para o repouso; câmera **não** aparece no Windows | |
| 2 | `PING` | `OK PONG` | nada se move | |
| 3 | `STATUS` | `OK FW=1.0.0 USB=OFF ZOOM_MS=0` | | |
| 4 | `ping` | `OK PONG` | minúsculas valem | |
| 5 | `SHOT:CLICK` | `OK SHOT` (só ~1,5 s depois do Enter) | servo SHOT vai a 140°, depois 145°, volta a 90° **antes** da resposta | |
| 6 | `ZOOM:IN` | `OK ZOOM IN 500` | servo ZOOM vai a 115° por ~0,5 s e volta a 95° | |
| 7 | `ZOOM:OUT:1000` | `OK ZOOM OUT 1000` | vai a 75° por ~1 s e volta a 95° | |
| 8 | `ZOOM:IN:2000` | `OK ZOOM IN 2000` | 115° por ~2 s | |
| 9 | `STATUS` | `OK FW=1.0.0 USB=OFF ZOOM_MS=2000` | conta com piso em 0: 500, depois 500 − 1000 → 0, depois 0 + 2000 = 2000 | |
| 10 | `ZOOM:HOME` | `OK ZOOM HOME` (~6 s depois) | 75° por ~6 s e volta a 95°. **Cronometre** e anote se a alavanca chega ao batente antes disso | |
| 11 | `STATUS` | `OK FW=1.0.0 USB=OFF ZOOM_MS=0` | | |
| 12 | `USB:ON` | `OK USB ON` | relé **estala** (LED do módulo acende, se tiver); câmera **aparece no Windows**. Anote quanto tempo leva e se aparece como unidade de disco (com letra) ou dispositivo sem letra (MTP) | |
| 13 | `STATUS` | `OK FW=1.0.0 USB=ON ZOOM_MS=0` | | |
| 14 | `SHOT:CLICK` | `OK SHOT` | o servo se move, mas a câmera **não** fotografa (em modo USB isso é esperado) | |
| 15 | `USB:OFF` | `OK USB OFF` | relé estala; câmera **some** do Windows e volta ao modo foto | |
| 16 | `SHOT:CLICK` | `OK SHOT` | agora a câmera **fotografa** | |
| 17 | `USB:ON`, depois **RESET** na placa, reabrir o monitor e `STATUS` | `OK USB ON`, depois `OK FW=1.0.0 USB=OFF ZOOM_MS=0` | no reset o relé **abre** (câmera some do Windows). O firmware nunca religa o USB sozinho | |

**Erros** (nenhum deve mover servo nem relé):

| # | Digite | Resposta esperada | ✔/✘ |
|---|---|---|---|
| 18 | `FOO` | `ERRO ALVO` | |
| 19 | `LED:ON` | `ERRO ALVO` | |
| 20 | `ZOOM:SIDE` | `ERRO ACAO` | |
| 21 | `ZOOM:RESET` | `ERRO ACAO` (comando antigo, não existe mais) | |
| 22 | `ZOOM:IN:10` | `ERRO VALOR` | |
| 23 | `ZOOM:IN:6000` | `ERRO VALOR` | |
| 24 | `ZOOM:IN:abc` | `ERRO VALOR` | |
| 25 | `USB:ON:5` | `ERRO VALOR` (e o relé **não** liga) | |
| 26 | `ZOOM:` | `ERRO FORMATO` | |
| 27 | `PING:X` | `ERRO FORMATO` | |
| 28 | uma linha com 70 letras `A` | `ERRO FORMATO` (uma linha só) | |
| 29 | só Enter (linha vazia) | nenhuma resposta | |
| 30 | `PING` | `OK PONG` (firmware continua respondendo depois dos erros) | |

### B.4 Como analisar
- **Aprovado** quando todas as linhas estão ✔. Cada comando deve gerar **exatamente uma** linha começando com `OK` ou `ERRO` (linhas com `#` são só informativas).
- Resposta chega **antes** do servo terminar de voltar → ✘ (o contrato exige responder depois).
- Resposta com texto diferente (ex.: `OK: Zoom IN acionado`) → o firmware antigo ainda está gravado; regrave.
- Relé com lógica invertida (câmera aparece com `USB:OFF` ou no boot) → ✘ grave: pare e me avise antes de continuar; não deixe a câmera conectada.
- Servo tremendo ou indo para o lado errado → anote o passo e o ângulo; os ângulos ficam em `include/config.h` e podem ser ajustados com o ambiente `calibrador` (`ZOOM:<angulo>` / `SHOT:<angulo>`).
- Monitor mudo (nem `OK PONG` ao `PING`) → confira se gravou o `main` atual (placa `seeed_xiao_esp32c6`) e se a porta é a COM9.

### B.5 Anotar para o architecture.md (seção 11)
| Ponto | Valor medido |
|---|---|
| Porta usada (UART ou USB nativa) / ambiente | |
| Pinos 18/19 livres na placa? | |
| Tempo até a câmera aparecer no Windows após `USB:ON` | |
| L120 aparece como unidade de disco ou MTP? | |
| Tempo real do `ZOOM:HOME` até o batente | |

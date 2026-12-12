# Powerware 9120 no Home Assistant, via ESP32-H2

Nobreak Eaton/Powerware 9120 de 3000 VA (3 kVA) ligado pela porta serial RS-232 a um ESP32-H2, e publicado no Home Assistant pelo ESPHome.

O ESP32-H2 não tem Wi-Fi. O transporte é Zigbee, no papel de end device. O Home Assistant precisa de um coordenador Zigbee (a integração Zigbee do Home Assistant, ou outro coordenador já ligado a ele) com a permissão de entrada aberta. O rádio do H2 é um só: esta configuração não usa OpenThread.

O módulo da placa, na foto do invólucro, está marcado **ESP32-H2-MINI-1**. É o módulo da placa de desenvolvimento ESP32-H2-DevKitM-1. A USB que enumerou neste computador é a USB nativa do chip (`303a:1001`, revisão de descritor `1.02`, porta `/dev/ttyACM0`). Esse descritor também é usado pelos ESP32-C5, C6, C61 e P4; a marcação do invólucro é o que fixa o alvo em `esp32h2`. O `esptool chip-id` ainda não foi lido: a porta serial não estava acessível e nada foi gravado.

## Peças

- Placa com o módulo Espressif ESP32-H2-MINI-1 (DevKitM-1).
- Módulo MAX3232 já comprado. A placa do módulo já traz os capacitores da bomba de carga. Não é preciso soldar um MAX3232 solto nem acrescentar capacitores.
- Cabo ou fios só com os pinos 2, 3 e 5 do DB-9. Um cabo de 9 pinos inteiro também liga o pino 9, e esse pino não pode entrar no módulo.
- Fonte USB para o H2, na mesma porta USB nativa que já está ligada.
- Coordenador Zigbee no Home Assistant, no alcance do rádio do H2.
- Botão momentâneo, normalmente aberto.
- LED comum e um resistor de 330 Ω a 1 kΩ em série.

O chip MAX3232 aceita alimentação de 3,0 V a 5,5 V. O ESP32-H2 é 3,3 V e não tolera 5 V nos GPIO. Alimente o módulo pelo pino **3V3** da DevKit. Se o módulo tiver jumper 3,3 V / 5 V, deixe em 3,3 V.

## Porta serial do 9120

Fonte: *Powerware 9120 User's Guide, 700–3000 VA*, tabela *Communication Port Pin Assignment* (o guia de 700 a 3000 VA; o de 6000 VA muda o pino 4). O conector documentado é um DB-9 fêmea no painel traseiro. Esse guia não descreve um conector RJ para a serial, e este repositório não inventa pinagem RJ. O X-Slot é para placa opcional (SNMP ou relés), não é a porta RS-232 usada aqui.

A USB do nobreak e o DB-9 não funcionam ao mesmo tempo, segundo o mesmo guia.

| Pino | Nome no guia | Função | Sentido, a partir do UPS |
| --- | --- | --- | --- |
| 1 | Low Batt | contato de bateria baixa | saída |
| 2 | RxD | transmite para o equipamento externo | saída |
| 3 | TxD | recebe do equipamento externo | entrada |
| 4 | — | sem ligação | — |
| 5 | GND | terra de sinal | — |
| 6 | — | sem ligação | — |
| 7 | — | sem ligação | — |
| 8 | AC Fail | contato de falha da rede | saída |
| 9 | Power Source | +8 V a +24 V | saída |

Só os pinos 2, 3 e 5 entram no MAX3232. Os pinos 1 e 8 são contatos de relé, não são RS-232. O pino 9 é uma fonte de +8 V a +24 V.

O pino 3 tem uma segunda função, escrita no guia: nível RS-232 baixo por mais de 0,4 s, na ausência da rede CA, desliga a saída até a rede voltar (*Conditional Power Off*). A UART fica em repouso em marca. O desligamento pelo protocolo é um comando explícito, descrito em Ações, e não acontece pelo pino parado. Antes de confiar na ligação, teste com a rede presente e sem carga crítica.

Tudo isso se faz pelo conector externo. Não abra o nobreak.

## Ligação do módulo MAX3232

O lado TTL do módulo, na serigrafia mais comum:

| Pino do módulo | Liga em |
| --- | --- |
| VCC | 3V3 da DevKitM-1 (header J1). Não use o pino 5V. |
| GND | GND da DevKit, e também ao pino 5 do DB-9 do UPS |
| RXD | GPIO10 da DevKit (TX da UART). É entrada TTL do módulo: recebe o que o ESP envia. |
| TXD | GPIO11 da DevKit (RX da UART). É saída TTL do módulo: entrega o que veio do UPS. |

GPIO10 e GPIO11 estão no header J3 da ESP32-H2-DevKitM-1, marcados `10` e `11`. Foram escolhidos porque não são pinos de boot (GPIO8, GPIO9, GPIO2, GPIO3, GPIO25), não são a USB nativa (GPIO26 D− e GPIO27 D+) e não são a UART0 de console (GPIO24 TX e GPIO23 RX, ligados à ponte USB-UART da outra porta USB).

Se o módulo só tiver um header do lado RS-232, em vez de DB-9:

| Lado RS-232 do módulo | Pino do DB-9 do UPS |
| --- | --- |
| RX, entrada do MAX3232 (RIN) | 2 (saída do UPS) |
| TX, saída do MAX3232 (TOUT) | 3 (entrada do UPS) |
| GND | 5 |

Se o módulo tiver DB-9 fêmea, o nobreak também tem DB-9 fêmea. O cabo precisa de pinos machos nas duas pontas, e só conduz 2, 3 e 5, um para um:

- pino 2 do UPS → pino 2 do módulo
- pino 3 do UPS → pino 3 do módulo
- pino 5 do UPS → pino 5 do módulo

Isso vale para o módulo cuja entrada RS-232 está no pino 2 e a saída no pino 3, que é a ligação usual desses módulos. Se a serigrafia do seu módulo disser o contrário, siga a direção do sinal (saída do UPS no pino 2 entra no RIN; a saída TOUT entra no pino 3 do UPS), não só o número impresso.

## Botão de pareamento e LED

Os dois ficam no mesmo header J3, abaixo da UART. GPIO12 e GPIO22 também ficam fora dos pinos de boot, da USB nativa e da UART0. O botão BOOT da placa continua só para a gravação.

| Peça | Liga em |
| --- | --- |
| Um terminal do botão | GPIO12, serigrafia `12` |
| Outro terminal do botão | qualquer pino `G` |
| Resistor (330 Ω a 1 kΩ) e anodo do LED | GPIO22, serigrafia `22` |
| Catodo do LED | qualquer pino `G` |

O pull-up é interno. O botão só conta quando fecha para o terra. Segurar por 10 segundos seguidos apaga o pareamento Zigbee e reinicia o H2, que volta a procurar um coordenador com a entrada aberta. Soltar antes dos 10 segundos não faz nada.

O LED acende com nível alto. Troca de estado a cada 0,5 s enquanto o end device não está na rede. Quando o pareamento completa, fica aceso sem piscar.

## Esquemas

A placa da bancada, olhada de frente com o módulo para cima e os USB para baixo, tem o **3V3** no primeiro pino da esquerda. Na coluna da direita, logo abaixo de RX, estão **10** e **11** (UART), depois **12** (botão ao terra) e **22** (LED com resistor ao terra). O terra mais curto até o MAX3232 é o **G** do topo dessa coluna. O botão e o LED podem usar qualquer outro `G`. O **5V** é o penúltimo pino da esquerda, acima do G de baixo, ao lado do conector UART: fica sem fio. O conector da direita, marcado USB, é a USB nativa. O da esquerda, marcado UART, é a ponte USB-UART.

No verso, com a etiqueta do módulo para cima, a imagem espelha: 3V3 à direita, e 10, 11, 12 e 22 à esquerda. O desenho da ligação traz, embaixo, o circuito do botão e do LED.

![Ligação da DevKitM-1 ao MAX3232, ao botão, ao LED e ao DB-9](docs/ligacao.svg)

![Montagem do cabo DB-9, pinos 2, 3 e 5](docs/cabo-db9.svg)

Na montagem do cabo, a vista dos copos de solda do macho coincide com a vista dos furos do 9120. Fileira larga para cima: da esquerda para a direita, 5, 4, 3, 2, 1. Os fios saem retos, 2 com 2, 3 com 3, 5 com 5. Os pinos 1, 4, 6, 7, 8 e 9 ficam vazios.

Com o cabo ainda solto, o multímetro em continuidade deve achar 2–2, 3–3 e 5–5, e deve achar o pino 9 isolado de 2, 3 e 5 nas duas pontas. O mesmo para os pinos 1 e 8. Depois o cabo entra no nobreak com a rede CA presente e sem carga crítica.

## Protocolo

Família Eaton/Powerware XCP, a mesma do driver NUT `bcmxcp`. O 9120 é um equipamento conhecido desse driver.

| | |
| --- | --- |
| Enquadramento | 8 bits de dados, sem paridade, 1 stop bit (8N1). Sem handshake de software. |
| Baud | Não há uma baud única. A varredura segue o driver NUT: 19200, 9600, 4800, 2400, 1200. O exemplo do spec é 19200 8N1. |
| Tempo de resposta | Até 2,5 s. O cabeçalho do NUT diz que 1 s é pouco para o PW9120, e o spec permite ao UPS até 2 s antes de começar a responder. |

Fontes públicas, sem bytes inventados:

- Eaton, *XCP Protocol Specification*, rev. C1, 13 de fevereiro de 2009: <https://networkupstools.org/protocols/eaton/XCP_Rev_C1_Public_021309.pdf>
- NUT `drivers/bcmxcp.h`, `drivers/bcmxcp.c` e `drivers/bcmxcp_ser.c` em <https://github.com/networkupstools/nut>
- *Powerware 9120 User's Guide, 700–3000 VA*, tabela da porta de comunicação

Quadro de comando (spec §3.2.2): `AB | tamanho | comando | checksum`. O checksum é o complemento de dois de 8 bits: a soma de todos os bytes, inclusive o checksum, é zero. O bloco de autorização do spec §4.3.1 é `AB 04 CF 69 E8 D5 5C` e não tem resposta.

Quadro de resposta (spec §3.2.3): `AB | número do bloco | tamanho | sequência | dados | checksum`. Para os pedidos `0x31` a `0x43`, o número do bloco é o comando menos `0x30`. O comando `0xA0` (modo só de pedidos) devolve o bloco de identificação, com número de bloco `0x01`, como o NUT confere. Várias sequências se juntam até o bit `0x80` da sequência.

Na descoberta o firmware envia `0x1D` (o byte que `bcmxcp_ser.c` manda, com o comentário "ESC"), espera, manda a autorização, espera 0,5 s e pede `0xA0`. Se `0xA0` não responder, pede o bloco de identificação `0x31`. O spec §4.6 chama o caractere de saída de menu de `0x1B`. As duas fontes divergem; o código fica com o byte do driver que fala com o 9120.

Depois da identificação o firmware pede a lista de comandos `0x40` (spec §5.1.1). Cada ação de controle é precedida do bloco de autorização e de uma espera de 0,5 s, o mínimo do spec §4.3 é 0,25 s. A resposta esperada é o ACK, bloco `0x09`.

## O que o Home Assistant recebe

Os binários e os números abaixo entram no coordenador Zigbee. Modelo, firmware, estado, alarmes e enlace serial são texto: ficam no log da USB, porque o componente Zigbee deste ESPHome não exporta `text_sensor`.

Identificação, lida do bloco `0x31` (ou da resposta do `0xA0`):

- **Modelo**: texto descritivo do bloco. O spec diz que esse texto não traz o fabricante, então não há sensor de fabricante.
- **Firmware**: versões de CPU do bloco, no formato do NUT (`maior.menor` em hexadecimal). Os cinco primeiros nomes seguem a ordem do spec: painel, inversor, retificador, rede, display.
- **Potência nominal**: o byte de kVA vezes 1000, ou, se esse byte é zero, a palavra seguinte (VA/50, byte baixo primeiro) vezes 50.
- **Enlace serial**: a baud que respondeu, sempre em 8N1.

Estado, bloco `0x33`:

- **Estado**: texto do byte 1 do spec §5.5.1. Código desconhecido usa o nibble alto, como o spec pede, e o valor hexadecimal vai junto.
- **Online**: ligado quando o estado não é bateria (`0xF0`), não é desligado (`0x1x`) e não é saída aberta (`0x2x`). Bypass, buck e boost contam como online; o texto de estado distingue.
- **Na bateria**: estado `0xF0`, ou bit 3 do byte de topologia (byte 2), ou alarme 168.
- **Bateria baixa**: bit 5 do byte de topologia, ou alarme 56.

Medidores, bloco `0x34`. O mapa vem no bloco de identificação: byte zero significa medidor ausente; cada medidor presente ocupa 4 bytes, na ordem do mapa. Índice 0 é o medidor 1 do spec.

- **Tensão de entrada**: medidor 57, fase-neutro. Se o bloco disser uma fase, ou não disser o número de fases, e esse byte do mapa for zero, usa o medidor 4 (fase-fase).
- **Tensão de saída**: medidor 79, fase-neutro. Na mesma condição, se ausente, usa o medidor 1. A tensão do inversor fica de fora: o spec avisa que ela pode diferir da tensão na carga.
- **Carga da bateria**: medidor 35, porcentagem de energia útil.
- **Autonomia**: medidor 36, segundos até o corte por tensão baixa da bateria.
- **Carga**: medidor 48 se o mapa do UPS não for zero. No PDF público de 2009 esse medidor está como não usado; o `bcmxcp.h` atual do NUT mapeia o índice 47 para porcentagem de carga. Se o byte vier zero, a carga é `100 × VA de saída / VA nominal` (medidores 24 e 72), a mesma conta de `calculate_ups_load()` no NUT. Se nenhum dos dois existir, o sensor fica indisponível.

Alarmes, bloco `0x35`. Cada bit 1 do mapa no bloco de identificação corresponde a um byte no bloco de alarmes. Byte zero é inativo. O número entre colchetes é o índice do spec / NUT. Os nomes cobrem os alarmes úteis num 9120; os outros aparecem como `alarme N`, sem nome inventado. Em equipamentos antigos o spec diz que o byte só separa zero de diferente de zero.

A leitura repete a cada 30 s. Se três leituras falharem, a baud é procurada de novo. Nesse intervalo os números ficam indisponíveis e os textos de estado e alarmes passam a `sem comunicação`. Os binários guardam o último valor até a leitura seguinte. Uma ação em curso espera a leitura terminar; uma segunda ação, enquanto a primeira não acaba, é recusada.

## Ações

O Home Assistant mostra quatro interruptores. Ligar um dispara o comando e o interruptor volta a desligado. Não são o estado da saída.

| Interruptor | Comando | Efeito |
| --- | --- | --- |
| Ligar saída | `0x89` | Liga a saída na hora. |
| Desligar saída | `0x8B` | Corta a saída na hora e ela permanece desligada até um comando de ligar ou o botão do nobreak. |
| Desligar e religar | `0x8A` | Corta a saída depois do atraso e só a religa com a rede de volta, estável. |
| Teste de bateria | `0xB1` | O nobreak passa a usar a bateria. O atraso inicial é 10 s e a duração é 30 s, o par do exemplo do spec §6.2.1 e do NUT. |

**Atraso para desligar** é o número, em segundos, do comando `0x8A`. O valor inicial é 120, o mesmo padrão do NUT. A faixa é 0 a 65534, o limite do spec. Zero corta na hora e ainda assim religa quando a rede volta.

Se o nobreak responder à lista `0x40`, o interruptor só envia o comando que estiver nessa lista. Os outros aparecem no Home Assistant, mas o toque só gera um aviso no log da USB. Se o 9120 não tiver essa lista, as quatro ações ficam disponíveis. O NUT, nesse caso, oferece desligar, desligar e religar e o teste de bateria; ligar a saída entra junto porque é o par do desligamento imediato.

Um comando anunciado fora dessas quatro, por exemplo bypass (`0x88`) ou teste de sistema (`0xB2`), fica só no log. Não há botão para ele.

Desligar corta a carga. O teste de bateria tira o nobreak da rede por cerca de 40 s. Faça os dois sem equipamento crítico na saída.

## O que fica de fora

- Bypass, tomadas individuais, desligamento em data e hora, bipe e ajuste de tensão. Se o nobreak anunciar esses comandos, o log da USB registra o código e o firmware não os envia.
- Fabricante como dado lido do UPS.
- Tensão do inversor no lugar da tensão de saída.
- Fases L2 e L3 em sensores separados. O 9120 de 3000 VA é monofásico. Se o bloco disser mais de uma fase, a tensão publicada é só a da fase A, e não há troca para a medida fase-fase.
- Pinagem RJ. O guia de 700–3000 VA documenta DB-9.
- Confirmação com um 9120 ligado. O protocolo está implementado a partir das fontes acima; esta máquina não falou com o nobreak.

## Gravação

Nada neste repositório foi gravado no módulo.

1. Instale o ESPHome 2026.11 ou mais novo. O componente Zigbee deste projeto usa o ESP-IDF que essa versão traz; não fixe uma versão mais antiga em `esp32.framework.version`.
2. Não há segredo para preencher. `secrets.yaml.example` só registra isso. O pareamento não usa dataset Thread, chave de rede no YAML nem chave da API do ESPHome.
3. A primeira gravação usa a USB que já aparece como Espressif `303a:1001` (`/dev/ttyACM0`), não a outra porta USB da DevKit (a ponte UART em GPIO23/GPIO24). O seu usuário precisa conseguir abrir essa porta (grupo `dialout`). Este ambiente não abriu a porta e não usou `sudo`.
4. Na pasta do projeto:

   ```bash
   esphome run powerware-9120.yaml
   ```

   Se a gravação não começar, segure BOOT, toque RESET e solte BOOT.
5. As gravações seguintes também são por essa USB. Sem rede IP no H2, não há OTA do ESPHome.

## Home Assistant

Abra a permissão de entrada no coordenador Zigbee antes de ligar o H2 pela primeira vez. O firmware, ainda sem rede gravada, inicia o *network steering* sozinho e procura um coordenador que esteja aceitando dispositivos. Se não encontrar, tenta de novo dez vezes, com um segundo entre elas, e depois a cada dez minutos.

O papel é end device, não roteador, e a placa não dorme: a USB fica alimentando o H2 enquanto ele lê o nobreak. A fonte de energia anunciada no cluster básico é DC.

No Home Assistant aparecem os sensores numéricos, os binários, os quatro interruptores de ação e o atraso para desligar. Cada um vira um endpoint Zigbee. Os textos (modelo, firmware, estado, alarmes e enlace serial) continuam no firmware e no log da USB. Esta versão do componente Zigbee do ESPHome não publica `text_sensor`. O nome no atributo Zigbee é ASCII, então o acento de "Tensão" não entra nessa descrição.

Para parear de novo, segure o botão do GPIO12 por 10 segundos com o coordenador aceitando dispositivos. O LED volta a piscar até a nova rede aceitar o H2. Um end device que já entrou não procura outra rede em cada boot.

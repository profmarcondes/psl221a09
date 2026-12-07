# Mini-monitor — guia de análise (Aula 16)

O `minimonitor.c` é o programa que a Aula 16 percorre nos slides: uma
janela com três telas — **Processos**, **Carga** e **Servidor** — que junta as
peças de GTK4 mais comuns nos temas do projeto final.

Este guia **não é um laboratório**: não há entrega nem nota. Ele propõe uma
ordem de leitura do código, na mesma sequência dos slides, alguns
**experimentos** curtos (mexer numa linha e ver o que muda) e **perguntas**
para pensar. As perguntas são do tipo que o professor faz nos *checkpoints*:
quem consegue respondê-las está pronto para explicar o próprio projeto.

---

## 0. Antes de começar

### Compilar e rodar

No toolbox do laboratório:

```bash
$ toolbox enter
⬢ $ sudo dnf install -y gcc gtk4-devel netcat
⬢ $ gcc -Wall -Wextra -o minimonitor minimonitor.c $(pkg-config --cflags --libs gtk4)
⬢ $ ./minimonitor
```

No Ubuntu, os pacotes são `libgtk-4-dev` e `netcat-openbsd`.

A tela **Servidor** conversa com qualquer programa que escute no *socket*
`/tmp/minimonitor.sock`. Para os testes, o "servidor" é o `nc`, num **segundo
terminal**:

```bash
⬢ $ nc -lkU /tmp/minimonitor.sock
```

O que você digitar no `nc` aparece na janela, e o que você enviar pela janela
aparece no `nc`. Se o `nc` reclamar que o endereço já está em uso, apague o
arquivo que sobrou de uma execução anterior: `rm /tmp/minimonitor.sock`.

### Como fazer os experimentos

- Trabalhe numa **cópia**: `cp minimonitor.c exp.c`, e compile a cópia
  com o mesmo comando (troque os nomes).
- Para "tirar" uma linha, comente com **`//`** no começo da linha. Não use
  `/* ... */`: a maioria das linhas já termina com um comentário `/* */`, e C
  não aceita um comentário dentro do outro.
- Os `printf` que os experimentos pedem aparecem no terminal onde você rodou o
  programa.
- **Feche o mini-monitor antes de rodar outra versão.** O `GtkApplication` é
  de instância única: se um mini-monitor já estiver aberto, a versão nova só
  entrega um *activate* ao processo antigo e termina (é o primeiro
  experimento).

### Mapa do arquivo

O arquivo está dividido em blocos marcados por `/* ===== ... ===== */`:

| Bloco | Funções | Seção dos slides |
|---|---|---|
| `ProcItem` | `G_DECLARE_FINAL_TYPE`, `proc_item_new` | Listas e tabelas |
| Estado da aplicação | `typedef struct { ... } App` | Organização das telas |
| Tela Processos | `le_status`, `atualiza_processos`, `reseleciona`, `ao_criar_celula`, `ao_ligar_celula`, `cmp_*`, `nova_coluna`, `ao_selecionar`, `ao_detalhes`, `monta_processos` | Listas e tabelas |
| Tela Carga | `le_carga`, `ao_tick_carga`, `desenha_grafico`, `monta_carga` | Desenho com Cairo |
| Tela Servidor | `ao_conectar`, `ao_conectado`, `le_proxima_linha`, `ao_ler_linha`, `ao_enviar`, `ao_enviado`, `desconecta`, `monta_servidor` | E/S assíncrona da GIO |
| Janela | `ao_destruir`, `ao_ativar`, `main` | Organização das telas |

Leia de baixo para cima: comece pelo `main()` e pelo `ao_ativar()`, que montam
tudo, e desça para as telas.

---

## 1. Organização das telas

**Leia:** `main`, a `struct App`, `ao_ativar`, `ao_detalhes`.

**O que observar**

- O `main()` declara um único `App a` e passa `&a` para todos os *callbacks*.
  É a regra da Aula 14: o estado precisa viver tanto quanto a janela.
- O `ao_ativar()` monta as três telas com uma função `monta_*()` cada uma, e
  as coloca num `GtkStack`. O `GtkStackSwitcher` (os três botões do topo) fica
  dentro do `GtkHeaderBar`, que substitui a barra de título.
- O `ao_ativar()` começa testando se a janela já existe.
- O `ao_detalhes()` abre um `GtkAlertDialog` e **retorna na hora**: o diálogo
  não bloqueia o programa.

**Experimentos**

1. **Instância única.** Com o mini-monitor aberto, rode `./minimonitor; echo
   "exit=$?"` num segundo terminal. O segundo processo termina na hora, com
   código 0, e nenhuma janela nova aparece. Confira com
   `pgrep -a minimonitor` quantos processos existem.
2. **Transição.** No `ao_ativar()`, troque
   `GTK_STACK_TRANSITION_TYPE_SLIDE_LEFT_RIGHT` por
   `GTK_STACK_TRANSITION_TYPE_CROSSFADE` e troque de tela algumas vezes.
3. **Um botão na barra.** Acrescente ao `GtkHeaderBar` um botão que atualize a
   tabela de processos na hora. Peças:
   `gtk_button_new_from_icon_name("view-refresh-symbolic")`,
   `gtk_header_bar_pack_start()` e um *callback* `ao_atualizar(GtkButton *bt,
   gpointer dados)` que chame `atualiza_processos(dados)`.

**Perguntas**

- Por que o `App` é declarado no `main()`, e não dentro do `ao_ativar()`?
- No experimento 1, como o segundo processo achou o primeiro? O que daria
  errado se o `ao_ativar()` não testasse `a->janela`?
- O `gtk_alert_dialog_show()` retorna antes de o usuário fechar o diálogo. O
  que aconteceria com as outras telas se ele esperasse o usuário?

---

## 2. Listas e tabelas

**Leia:** o bloco `ProcItem`, `atualiza_processos`, `nova_coluna`,
`ao_criar_celula`, `ao_ligar_celula`, `monta_processos`, `reseleciona`. Depois,
na tela Servidor, a lista simples de `monta_servidor` (`GtkStringList` +
`GtkListView`).

**O que observar**

- **As três peças.** O modelo (`GListStore` de `ProcItem`) não sabe nada de
  widgets. A visão (`GtkColumnView`) não sabe nada de processos. Quem liga um
  ao outro é a fábrica de cada coluna: o `setup` cria um `GtkLabel`, e o
  `bind` põe nele o dado do item.
- **A corrente de modelos** em `monta_processos`: `GListStore` →
  `GtkSortListModel` (ordena) → `GtkSingleSelection` (seleção) → visão.
- O `atualiza_processos()` lê o `/proc` inteiro a cada 2 s e troca **todas**
  as linhas de uma vez com `g_list_store_splice()`.
- Depois do *splice*, o `reseleciona()` procura de novo o processo que estava
  selecionado.

**Experimentos**

1. **Reciclagem de widgets.** Ponha um `printf` no começo de
   `ao_criar_celula()` e de `ao_ligar_celula()`:

   ```c
   printf("setup coluna %d\n", GPOINTER_TO_INT(col));
   ```

   ```c
   printf("bind coluna %d: PID %d\n", GPOINTER_TO_INT(col), p->pid);
   ```

   Para ter uma tabela comprida, crie algumas centenas de processos num
   terminal, rode o programa com a saída num arquivo e conte as mensagens
   noutro terminal:

   ```bash
   ⬢ $ for i in $(seq 300); do sleep 600 & done
   ⬢ $ stdbuf -oL ./exp > saida.txt
   ```

   ```bash
   ⬢ $ grep -c setup saida.txt; grep -c bind saida.txt
   ```

   O `stdbuf -oL` é necessário: com a saída num arquivo, o `printf` guarda as
   linhas num *buffer* e só as grava de tempos em tempos (o mesmo efeito do
   `fork` com `printf` da Aula 9). No fim, feche o programa e limpe os
   processos com `kill $(jobs -p)`.

   Observe três momentos:
   - **ao abrir:** quantos `setup`? Compare com o número de processos
     (`ls /proc | grep -c '^[0-9]'`). Com centenas de processos, a visão cria
     widgets para um pouco menos de 200 linhas, não para todas;
   - **ao rolar até o fim:** o número de `bind` cresce muito, e o de `setup`,
     quase nada. Os mesmos widgets recebem outros processos;
   - **a cada 2 s, sem mexer:** os `setup` voltam a aparecer, às centenas.

2. **Seleção perdida.** Comente a linha `reseleciona(a, pid_sel);` em
   `atualiza_processos()`. O `gcc` passa a avisar que `pid_sel` e
   `reseleciona` não são usados, e isso é esperado. Selecione um processo e
   espere: em até 2 s, o rodapé volta para "Nenhum processo selecionado".
3. **Uma coluna nova.** Acrescente uma coluna **Estado** com o campo `State:`
   do `/proc/<PID>/status` (por exemplo, `S (sleeping)`). Peças: um campo
   `char estado[16]` no `ProcItem`, mais um `sscanf` em `le_status()`, um
   `COL_ESTADO` no `enum`, um `case` no `ao_ligar_celula()` e uma chamada a
   `nova_coluna()` com uma função de comparação nova.

**Perguntas**

- Por que o modelo guarda `ProcItem`, que é um `GObject`, e não uma `struct`
  comum? O que o `G_DECLARE_FINAL_TYPE` e o `G_DEFINE_TYPE` geram?
- No experimento 1, por que o número de `setup` não acompanha o número de
  processos, mas o de `bind` acompanha a rolagem?
- Ainda no experimento 1: por que os `setup` reaparecem a cada 2 s? Como você
  atualizaria a tabela trocando só os processos que mudaram?
- O `gtk_sort_list_model_new()` fica com a referência do `GListStore`. Por que
  o `a->processos` continua podendo ser usado depois disso?

---

## 3. Desenho com Cairo

**Leia:** `monta_carga`, `ao_tick_carga`, `desenha_grafico`.

**O que observar**

- O `ao_tick_carga()` roda a cada segundo, guarda a leitura num vetor de 60
  posições (descartando a mais antiga quando enche) e **só pede** o
  redesenho com `gtk_widget_queue_draw()`.
- Quem chama o `desenha_grafico()` é o GTK, com o `cairo_t` e o tamanho atual
  da área.
- No Cairo, o `y` cresce para baixo: por isso a curva usa
  `y = alt - valor * escala`.
- A escala vai de 0 até o maior valor guardado, e nunca fica abaixo de 1.

**Experimentos**

1. **Quando o GTK desenha.** Ponha no começo de `desenha_grafico()`:

   ```c
   printf("desenha_grafico: %d x %d\n", larg, alt);
   ```

   Observe as mensagens com a tela **Processos** aberta, depois com a tela
   **Carga**, e redimensionando a janela. Com a tela Carga escondida, a função
   não é chamada nenhuma vez; com ela visível, uma vez por segundo; ao
   redimensionar, de novo, com o tamanho novo.
2. **Sem pedido de redesenho.** Agora comente a linha
   `gtk_widget_queue_draw(a->grafico);` em `ao_tick_carga()`. O rótulo
   "Carga (1 min)" continua mudando, mas o gráfico para. Redimensione a janela
   ou troque de tela e volte: o gráfico salta para os dados atuais.
3. **Carga de verdade.** Num terminal, rode `yes > /dev/null` (dois ou três ao
   mesmo tempo, com `&`) e acompanhe a curva por um minuto. Depois,
   `kill %1 %2 %3`. A carga do `/proc/loadavg` é uma média de 1 minuto: ela
   sobe e desce aos poucos, em degraus.

**Perguntas**

- Por que o `ao_tick_carga()` não desenha nada, se ele já tem o valor novo?
- No experimento 1, por que é bom que a função de desenho não seja chamada
  com a tela escondida?
- O que você mudaria para o gráfico ter escala fixa de 0 a 4? E para o valor
  mais novo ficar à esquerda?

---

## 4. E/S assíncrona da GIO

**Leia, nesta ordem:** `ao_conectar`, `ao_conectado`, `le_proxima_linha`,
`ao_ler_linha`, `ao_enviar`, `ao_enviado`, `desconecta`, `ao_destruir`.

**O que observar**

- Toda operação vem em par: `x_async()` pede e retorna na hora; quando o
  resultado fica pronto, o laço de eventos chama o *callback*, que chama
  `x_finish()` para obter o valor ou o erro.
- Há **sempre um** pedido de leitura pendente: cada `ao_ler_linha()` termina
  chamando `le_proxima_linha()`. Não existe thread parada esperando o
  servidor.
- O `GDataInputStream` entrega o fluxo do *socket* **linha a linha**.
- A mensagem a enviar fica numa `struct Envio` alocada, liberada só no
  `ao_enviado()`.
- O `ao_destruir()` cancela o `GCancellable`. Todo *callback* de E/S testa
  `G_IO_ERROR_CANCELLED` primeiro e, nesse caso, sai sem tocar em widget
  nenhum.

**Experimentos**

1. **Sem servidor e servidor que cai.** Clique em **Conectar** sem o `nc`
   rodando: o rodapé mostra o erro do `connect` (o arquivo do *socket* não
   existe, ou existe mas ninguém escuta nele). Depois, conecte com o `nc`
   rodando e encerre o `nc` com Ctrl+C: o rodapé mostra "o servidor encerrou a conexão" e o botão **Conectar** volta
   a funcionar. A janela não trava em nenhum dos casos.
2. **Várias linhas de uma vez.** Em vez do `nc` interativo, use um servidor
   que manda três linhas e fecha:

   ```bash
   ⬢ $ printf 'um\ndois\ntres\n' | nc -N -lU /tmp/minimonitor.sock
   ```

   Conecte: aparecem três linhas na lista e, em seguida, "o servidor encerrou
   a conexão". Ponha um `printf("callback: %s\n", linha);` antes do
   `gtk_string_list_append()` em `ao_ler_linha()` e repita: um *callback* por
   linha.
3. **Um callback lento.** Ainda em `ao_ler_linha()`, acrescente `sleep(3);`
   antes do `gtk_string_list_append()` (e `#include <unistd.h>` no topo).
   Conecte ao `nc -lkU`, abra a tela **Carga** e mande uma linha pelo `nc`:
   por 3 segundos, a janela não responde, e o gráfico e o rótulo da carga
   param. É a regra da Aula 14: a GIO tirou a **espera** do laço, mas o que o
   *callback* faz continua rodando nele.

**Perguntas**

- Por que o `ao_ler_linha()` só pede a próxima linha **depois** de tratar a
  atual, em vez de pedir várias de uma vez?
- No experimento 2, as três linhas chegaram juntas, provavelmente num único
  `read()`. Quem as separou? O que isso tem a ver com o "fluxo sem fronteiras"
  da Aula 13?
- Por que existe a `struct Envio`? O que poderia dar errado com um
  `char msg[512]` local em `ao_enviar()`?
- O que aconteceria se o `ao_ler_linha()` tratasse o `CANCELLED` como um erro
  qualquer e chamasse `mostra_status()` enquanto a janela está sendo
  destruída?
- No seu projeto, a interface vai conversar com o *daemon* usando uma thread
  com `g_idle_add()` ou a GIO assíncrona? Por quê?

---

## Depois da análise

As três telas do mini-monitor são as peças da maioria dos temas do projeto:
uma tabela que se atualiza, um gráfico e uma conversa com o *daemon* que não
trava a janela. Para o *Checkpoint* 1, o protótipo pode partir delas, com
dados fictícios no lugar do `/proc` e do `nc`.

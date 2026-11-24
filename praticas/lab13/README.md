# Laboratório 13 <br> Ambiente Gráfico e GTK4

<!--
**PSL221A09 — Programação em Sistemas Linux**

| | |
|---|---|
| **Duração estimada** | 2h — Parte A (presencial, ~90 min) + Parte B (extraclasse) |
| **Formato** | Individual, em dupla ou trio |
| **Pré-requisito** | Sessão gráfica com GTK 4.12 ou mais recente, GCC e os cabeçalhos do GTK4 — no laboratório, instalados num **toolbox** do Fedora Silverblue (ver a preparação; não é preciso ser root no sistema); no Ubuntu, pacote `libgtk-4-dev`; dois terminais abertos; para o Exercício 6, o `eco_servidor.c` do Laboratório 12 (Exercício 1) |
| **Entregável** | Pasta `working_dir/lab13-nome/` com os exercícios da Parte A; Parte B entregue até o encontro seguinte |

---
-->

Este guia percorre o conteúdo de interfaces gráficas: a **pilha gráfica** do
Linux (X11, Wayland e o compositor), a estrutura de uma aplicação **GTK4** em C
(`GtkApplication`, árvore de widgets, contêineres, CSS), o modelo de **sinais
e callbacks** e, principalmente, o **laço de eventos** — o que pode e o que
não pode ser feito dentro de um callback, e como usar temporizadores e threads
sem travar a janela.

**Como usar este guia.** A **Parte A** (Exercícios 1 a 3) é feita durante o
encontro de laboratório, com o professor disponível. A **Parte B** (Exercícios 4
a 6) é atividade extraclasse: mesmo formato e mesmo nível de detalhe, para
consolidar sozinho o que não coube no tempo de aula. Sempre que houver uma seção
de **saída esperada**, compare com o que apareceu no seu terminal antes de
seguir em frente.

> **Atenção: alguns passos falham de propósito.** Um contador que termina em
> *segmentation fault*, um CSS que é ignorado, um botão "Pausar" que não pausa
> — nos Exercícios 2, 3 e 5 esses erros **são** o experimento. Leia a etapa
> inteira antes de concluir que algo deu errado. PIDs, horários e os números
> lidos do `/proc` variam de máquina para máquina; o que importa é o
> comportamento.

> **Mensagens do GTK no terminal.** Dependendo da sua sessão, o GTK pode
> imprimir avisos próprios no terminal (por exemplo, sobre acessibilidade ou
> aceleração gráfica). Eles não fazem parte do exercício — o que importa são as
> linhas que os programas imprimem.

## Preparação do ambiente

<!--
No **Fedora Silverblue** do laboratório, trabalhe dentro de um **toolbox** —
um contêiner com o seu usuário, a sua pasta pessoal e `sudo` sem senha, em que
dá para instalar pacotes sem mexer no sistema. Ele compartilha com o sistema a
sessão gráfica (as variáveis `DISPLAY` e `WAYLAND_DISPLAY` e os *sockets* do
compositor), então as janelas dos programas abrem normalmente na sua área de
trabalho. **Todos** os terminais precisam estar dentro dele (`toolbox enter`
em cada um; o *prompt* ganha um `⬢`): 


```bash
$ toolbox create          # só na primeira vez
$ toolbox enter
⬢ $ sudo dnf install -y gcc gtk4-devel procps-ng nano
⬢ $ mkdir -p working_dir/lab13-nome/{ex1,ex2,ex3,ex4,ex5,ex6}
⬢ $ cd working_dir/lab13-nome
```

No Ubuntu, o equivalente é `sudo apt install libgtk-4-dev`.
-->

Para este laboratório, será necessário instalar a biblioteca do GTK, para isto,
execute os comandos abaixo


```bash
No toolbox do laboratório:
⬢ $ sudo dnf install -y  gtk4-devel

Em uma distro Ubuntu:
$ sudo apt install libgtk-4-dev
```

> **Sobre as saídas de exemplo.** Elas foram obtidas com o GTK 4.14 do Ubuntu
> 24.04. No toolbox do Fedora o GTK é mais novo (4.20), então números de
> versão, caminhos de bibliotecas, contagens, PIDs e horários serão outros na
> sua tela. Compare o **comportamento**, não os números.

Substitua `nome` pelo seu nome (ou pelos nomes da dupla/trio). Cada exercício tem
sua própria pasta (`ex1/` a `ex6/`) e seu próprio `respostas.txt`.

Todos os programas deste laboratório são compilados do mesmo jeito — o
`pkg-config` fornece as opções do GTK (o Exercício 1 explica o que ele faz):

```bash
$ gcc -Wall -Wextra -o programa programa.c $(pkg-config --cflags --libs gtk4)
```

Os programas precisam de uma sessão gráfica: rode-os num terminal **dentro** da
área de trabalho (não por SSH sem tela). Para fechar um programa, feche a sua
janela.


```
$ mkdir -p working_dir/lab13-nome/{ex1,ex2,ex3,ex4,ex5,ex6}
$ cd working_dir/lab13-nome
```
---

# Parte A — presencial (~90 min)

## Exercício 1 — A pilha gráfica e a primeira janela (30 min)

> **Objetivo:** Descobrir que servidor gráfico a sua sessão usa, compilar a
> primeira aplicação GTK4 e entender o papel do `GtkApplication` e do
> `g_application_run()`.

### Etapa 1 — Quem desenha a sua tela?

No terminal, dentro da sessão gráfica:

```bash
$ echo "$XDG_SESSION_TYPE"
$ echo "DISPLAY=$DISPLAY  WAYLAND_DISPLAY=$WAYLAND_DISPLAY"
$ ls -l $XDG_RUNTIME_DIR/wayland-0 /tmp/.X11-unix/
$ ps -e -o pid,comm | grep -E 'Xwayland|Xorg|gnome-shell|kwin'
```

A saída depende da sua distribuição e da sessão escolhida no login — **anote o
que apareceu** na sua máquina.

**Em `ex1/respostas.txt`:**

- [ ] **Q1.** A sua sessão é X11 ou Wayland? Qual processo faz o papel de
  servidor gráfico (ou de compositor)? Que tipo de arquivo são `wayland-0` e
  os itens de `/tmp/.X11-unix/` (olhe o primeiro caractere do `ls -l`)? Se a
  sessão for Wayland, por que a variável `DISPLAY` também está definida?

### Etapa 2 — A primeira janela

Crie `ex1/ola_gtk.c`:

```c
#include <gtk/gtk.h>
#include <unistd.h>

static void ao_ativar(GtkApplication *app, gpointer user_data) {
    (void)user_data;
    g_print("[PID %d] activate: criando uma janela\n", getpid());

    GtkWidget *janela = gtk_application_window_new(app);
    gtk_window_set_title(GTK_WINDOW(janela), "Ola, GTK4");
    gtk_window_set_default_size(GTK_WINDOW(janela), 360, 120);

    GtkWidget *rotulo = gtk_label_new("Minha primeira janela GTK4");
    gtk_window_set_child(GTK_WINDOW(janela), rotulo);    /* a janela tem UM filho */

    gtk_window_present(GTK_WINDOW(janela));
    g_print("[PID %d] activate: terminou (a janela continua aberta)\n", getpid());
}

int main(int argc, char *argv[]) {
    GtkApplication *app = gtk_application_new("br.edu.ifsc.psl.ola",
                                              G_APPLICATION_DEFAULT_FLAGS);
    g_signal_connect(app, "activate", G_CALLBACK(ao_ativar), NULL);

    g_print("[PID %d] main: entrando em g_application_run()\n", getpid());
    int status = g_application_run(G_APPLICATION(app), argc, argv);   /* laco de eventos */
    g_print("[PID %d] main: g_application_run() retornou %d\n", getpid(), status);

    g_object_unref(app);
    return status;
}
```

Antes de compilar, veja o que o `pkg-config` sabe sobre o GTK, e tente também
compilar **sem** ele:

```bash
$ cd ex1
$ gcc -Wall -Wextra -o ola_gtk ola_gtk.c
$ pkg-config --modversion gtk4
$ pkg-config --cflags gtk4 | tr ' ' '\n' | head -6
$ pkg-config --libs gtk4
$ gcc -Wall -Wextra -o ola_gtk ola_gtk.c $(pkg-config --cflags --libs gtk4)
$ ldd ./ola_gtk | wc -l
$ ldd ./ola_gtk | grep -E 'libgtk|libglib|libgobject|libgio|libcairo|libpango-'
```

**Saída de exemplo** (a primeira compilação):

```
ola_gtk.c:1:10: fatal error: gtk/gtk.h: No such file or directory
    1 | #include <gtk/gtk.h>
      |          ^~~~~~~~~~~
compilation terminated.
```

**Saída de exemplo** (os demais comandos):

```
4.14.5
-I/usr/include/gtk-4.0
-I/usr/include/pango-1.0
-I/usr/include/glib-2.0
-I/usr/lib/x86_64-linux-gnu/glib-2.0/include
-I/usr/include/harfbuzz
-I/usr/include/freetype2
-lgtk-4 -lpangocairo-1.0 -lpango-1.0 -lharfbuzz -lgdk_pixbuf-2.0 -lcairo-gobject -lcairo -lvulkan -lgraphene-1.0 -lgio-2.0 -lgobject-2.0 -lglib-2.0 
69
	libgtk-4.so.1 => /lib/x86_64-linux-gnu/libgtk-4.so.1 (0x00007f3a7b200000)
	libgio-2.0.so.0 => /lib/x86_64-linux-gnu/libgio-2.0.so.0 (0x00007f3a7bd73000)
	libgobject-2.0.so.0 => /lib/x86_64-linux-gnu/libgobject-2.0.so.0 (0x00007f3a7b19d000)
	libglib-2.0.so.0 => /lib/x86_64-linux-gnu/libglib-2.0.so.0 (0x00007f3a7b054000)
	libpango-1.0.so.0 => /lib/x86_64-linux-gnu/libpango-1.0.so.0 (0x00007f3a7ad95000)
	libcairo.so.2 => /lib/x86_64-linux-gnu/libcairo.so.2 (0x00007f3a7ab44000)
	libcairo-gobject.so.2 => /lib/x86_64-linux-gnu/libcairo-gobject.so.2 (0x00007f3a7bd4b000)
	libcairo-script-interpreter.so.2 => /lib/x86_64-linux-gnu/libcairo-script-interpreter.so.2 (0x00007f3a7a4c3000)
```

- [ ] **Q2.** Por que a primeira compilação falhou, e o que exatamente o
  `$(pkg-config --cflags --libs gtk4)` acrescenta à linha do `gcc`
  (separe as opções `-I` das opções `-l`)? O executável depende de dezenas
  de bibliotecas dinâmicas (quantas na sua máquina?): em que momento elas
  são carregadas, e o que
  aconteceria ao rodar o `ola_gtk` numa máquina sem o GTK instalado?

### Etapa 3 — Uma aplicação, duas janelas

No **terminal 1**, rode o programa e **deixe a janela aberta**:

```bash
$ ./ola_gtk
```

No **terminal 2**, rode o **mesmo** programa de novo e, em seguida, veja os
processos `ola_gtk` que existem:

```bash
$ ./ola_gtk; echo "exit=$?"
$ ps -o pid,nlwp,comm -C ola_gtk
```

Por fim, feche as duas janelas.

**Saída de exemplo** (terminal 2):

```
[PID 2428] main: entrando em g_application_run()
[PID 2428] main: g_application_run() retornou 0
exit=0
  PID NLWP COMMAND
 2415    6 ola_gtk
```

**Saída de exemplo** (terminal 1, depois de fechar as duas janelas):

```
[PID 2415] main: entrando em g_application_run()
[PID 2415] activate: criando uma janela
[PID 2415] activate: terminou (a janela continua aberta)
[PID 2415] activate: criando uma janela
[PID 2415] activate: terminou (a janela continua aberta)
[PID 2415] main: g_application_run() retornou 0
```

- [ ] **Q3.** Repare na ordem das mensagens do terminal 1: `activate:
  terminou` aparece logo depois de `criando uma janela`, mas a janela continua
  aberta. Se a função `ao_ativar()` já terminou, quem está "segurando" o
  programa? Em que momento o `g_application_run()` retorna?
- [ ] **Q4.** O segundo `ola_gtk` terminou na hora, com código 0, e mesmo
  assim apareceu uma segunda janela. De qual processo é essa janela (compare
  os PIDs)? Como o segundo processo encontrou o primeiro, e qual é o papel da
  *string* `"br.edu.ifsc.psl.ola"` nisso? O `ps` mostra várias threads no
  `ola_gtk`: você criou alguma?

---

## Exercício 2 — Sinais, callbacks e `user_data`: um contador (25 min)

> **Objetivo:** Montar uma janela com contêineres, ligar vários botões ao
> mesmo callback e entender como o callback chega ao estado da aplicação — e o
> que acontece quando esse estado deixa de existir.

### Etapa 1 — O contador

Crie `ex2/contador.c`:

```c
#include <gtk/gtk.h>

typedef struct {
    GtkWidget *rotulo;                  /* o widget que mostra o valor */
    int valor;                          /* o estado da aplicacao       */
} Contador;

static void atualiza(Contador *c) {
    char texto[32];
    snprintf(texto, sizeof(texto), "%d", c->valor);
    gtk_label_set_text(GTK_LABEL(c->rotulo), texto);
}

static void ao_somar(GtkButton *botao, gpointer user_data) {
    Contador *c = user_data;            /* o ponteiro passado no g_signal_connect */
    int passo = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(botao), "passo"));
    c->valor += passo;
    g_print("[clicked] botao \"%s\": passo %+d, valor = %d\n",
            gtk_button_get_label(botao), passo, c->valor);
    atualiza(c);
}

static void ao_zerar(GtkButton *botao, gpointer user_data) {
    (void)botao;
    Contador *c = user_data;
    c->valor = 0;
    g_print("[clicked] zerar\n");
    atualiza(c);
}

static GtkWidget *botao_passo(const char *texto, int passo, Contador *c) {
    GtkWidget *b = gtk_button_new_with_label(texto);
    g_object_set_data(G_OBJECT(b), "passo", GINT_TO_POINTER(passo));  /* dado preso ao botao */
    g_signal_connect(b, "clicked", G_CALLBACK(ao_somar), c);          /* mesmo callback */
    return b;
}

static void ao_ativar(GtkApplication *app, gpointer user_data) {
    Contador *c = user_data;
    GtkWidget *janela = gtk_application_window_new(app);
    gtk_window_set_title(GTK_WINDOW(janela), "Contador");
    gtk_window_set_default_size(GTK_WINDOW(janela), 260, -1);

    GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);      /* empilha na vertical */
    gtk_widget_set_margin_top(vbox, 12);
    gtk_widget_set_margin_bottom(vbox, 12);
    gtk_widget_set_margin_start(vbox, 12);
    gtk_widget_set_margin_end(vbox, 12);

    c->rotulo = gtk_label_new("0");
    gtk_box_append(GTK_BOX(vbox), c->rotulo);

    GtkWidget *hbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);    /* lado a lado */
    gtk_box_set_homogeneous(GTK_BOX(hbox), TRUE);
    gtk_box_append(GTK_BOX(hbox), botao_passo("-1", -1, c));
    gtk_box_append(GTK_BOX(hbox), botao_passo("+1", +1, c));
    gtk_box_append(GTK_BOX(hbox), botao_passo("+10", +10, c));
    gtk_box_append(GTK_BOX(vbox), hbox);

    GtkWidget *zerar = gtk_button_new_with_label("Zerar");
    g_signal_connect(zerar, "clicked", G_CALLBACK(ao_zerar), c);
    gtk_box_append(GTK_BOX(vbox), zerar);

    gtk_window_set_child(GTK_WINDOW(janela), vbox);
    gtk_window_present(GTK_WINDOW(janela));
}

int main(int argc, char *argv[]) {
    Contador c = { NULL, 0 };           /* vive enquanto o main() viver */

    GtkApplication *app = gtk_application_new("br.edu.ifsc.psl.contador",
                                              G_APPLICATION_DEFAULT_FLAGS);
    g_signal_connect(app, "activate", G_CALLBACK(ao_ativar), &c);
    int status = g_application_run(G_APPLICATION(app), argc, argv);
    g_print("[main] valor final: %d\n", c.valor);
    g_object_unref(app);
    return status;
}
```

```bash
$ cd ex2
$ gcc -Wall -Wextra -o contador contador.c $(pkg-config --cflags --libs gtk4)
$ ./contador
```

Na janela, clique nesta ordem: **+1, +1, +1, +10, -1, Zerar, +1** — e então
feche a janela.

**Saída de exemplo:**

```
[clicked] botao "+1": passo +1, valor = 1
[clicked] botao "+1": passo +1, valor = 2
[clicked] botao "+1": passo +1, valor = 3
[clicked] botao "+10": passo +10, valor = 13
[clicked] botao "-1": passo -1, valor = 12
[clicked] zerar
[clicked] botao "+1": passo +1, valor = 1
[main] valor final: 1
```

**Em `ex2/respostas.txt`:**

- [ ] **Q5.** Três botões (`-1`, `+1` e `+10`) usam o **mesmo** callback,
  `ao_somar()`. Como ele descobre quanto somar a cada clique? E como ele chega
  à `struct Contador` — de onde vem o `user_data` que ele recebe?
- [ ] **Q6.** Desenhe a árvore de widgets da janela (quem é filho de quem),
  com o tipo de cada contêiner. Por que o `GtkWindow` não recebe os botões
  diretamente?

### Etapa 2 — O estado que some

Copie o programa para `ex2/contador_bug.c` e, em `ao_ativar()`, troque
**apenas** a primeira linha (`Contador *c = user_data;`) por estas três:

```c
    (void)user_data;
    Contador local = { NULL, 0 };       /* ERRO: deixa de existir quando ao_ativar() retorna */
    Contador *c = &local;
```

```bash
$ cp contador.c contador_bug.c
$ nano contador_bug.c
$ gcc -Wall -Wextra -o contador_bug contador_bug.c $(pkg-config --cflags --libs gtk4)
$ ./contador_bug; echo "exit=$?"
```

A janela abre normalmente. Clique **uma vez** em **+1**.

**Saída de exemplo:**

```
$ ./contador_bug; echo "exit=$?"
[clicked] botao "+1": passo +1, valor = 2
Segmentation fault
exit=139
```

> Dependendo da configuração da sua máquina, a mensagem pode aparecer como
> `Segmentation fault (core dumped)`. O código de saída é o mesmo.

- [ ] **Q7.** O compilador não reclamou, a janela abriu, e o primeiro clique
  imprimiu um valor antes de o programa morrer (`2` no exemplo; anote o da
  sua máquina — mesmo que pareça certo, ele não é confiável). De onde vem
  esse número, e por que o programa morreu? Use a ordem dos acontecimentos:
  quando `ao_ativar()` termina, e quando o clique é tratado?
- [ ] **Q8.** Dê duas formas corretas de guardar o estado do contador. Se a
  aplicação pudesse abrir **várias** janelas, cada uma com o seu próprio
  contador independente, qual das formas você usaria?

---

## Exercício 3 — Formulário com validação e CSS (35 min)

> **Objetivo:** Organizar campos com `GtkGrid`, validar a entrada enquanto o
> usuário digita e mudar a aparência dos campos com CSS, sem misturar a
> aparência com a lógica.

### Etapa 1 — O formulário

Crie `ex3/formulario.c`:

```c
#include <gtk/gtk.h>
#include <ctype.h>
#include <string.h>

typedef struct {
    GtkWidget *nome, *matricula, *email;    /* as tres GtkEntry      */
    GtkWidget *enviar;                      /* botao                 */
    GtkWidget *status;                      /* rotulo de mensagens   */
} Form;

static const char *CSS =
    "entry.erro    { border-color: #c01c28; background-color: #fde8e8; }\n"
    "label.ok      { color: #26a269; font-weight: bold; }\n"
    "label.aviso   { color: #c01c28; }\n";

static gboolean nome_ok(const char *s) { return strlen(s) >= 3; }

static gboolean matricula_ok(const char *s) {          /* exatamente 10 digitos */
    if (strlen(s) != 10) return FALSE;
    for (const char *p = s; *p; p++)
        if (!isdigit((unsigned char)*p)) return FALSE;
    return TRUE;
}

static gboolean email_ok(const char *s) {               /* algo@algo.algo */
    const char *arroba = strchr(s, '@');
    return arroba && arroba != s && strchr(arroba, '.') && s[strlen(s) - 1] != '.';
}

/* Marca o campo com a classe CSS "erro" se ele estiver preenchido e invalido */
static gboolean confere(GtkWidget *entry, gboolean (*valido)(const char *)) {
    const char *txt = gtk_editable_get_text(GTK_EDITABLE(entry));
    gboolean ok = valido(txt);
    if (!ok && txt[0] != '\0') gtk_widget_add_css_class(entry, "erro");
    else                       gtk_widget_remove_css_class(entry, "erro");
    return ok;
}

static void ao_mudar(GtkEditable *campo, gpointer user_data) {   /* sinal "changed" */
    (void)campo;
    Form *f = user_data;
    gboolean tudo_ok = confere(f->nome, nome_ok)
                     & confere(f->matricula, matricula_ok)       /* & e nao &&: */
                     & confere(f->email, email_ok);              /* confere os tres */
    gtk_widget_set_sensitive(f->enviar, tudo_ok);
    gtk_widget_remove_css_class(f->status, "ok");
    gtk_widget_add_css_class(f->status, "aviso");
    gtk_label_set_text(GTK_LABEL(f->status), tudo_ok ? "" : "preencha os campos corretamente");
}

static void ao_enviar(GtkButton *botao, gpointer user_data) {
    (void)botao;
    Form *f = user_data;
    g_print("[enviar] nome=\"%s\" matricula=%s email=%s\n",
            gtk_editable_get_text(GTK_EDITABLE(f->nome)),
            gtk_editable_get_text(GTK_EDITABLE(f->matricula)),
            gtk_editable_get_text(GTK_EDITABLE(f->email)));
    gtk_widget_remove_css_class(f->status, "aviso");
    gtk_widget_add_css_class(f->status, "ok");
    gtk_label_set_text(GTK_LABEL(f->status), "cadastro enviado");
}

static GtkWidget *linha(GtkWidget *grade, int lin, const char *rotulo, Form *f) {
    GtkWidget *r = gtk_label_new(rotulo);
    gtk_widget_set_halign(r, GTK_ALIGN_END);
    GtkWidget *e = gtk_entry_new();
    gtk_widget_set_hexpand(e, TRUE);
    gtk_grid_attach(GTK_GRID(grade), r, 0, lin, 1, 1);     /* coluna 0, linha lin */
    gtk_grid_attach(GTK_GRID(grade), e, 1, lin, 1, 1);     /* coluna 1, linha lin */
    g_signal_connect(e, "changed", G_CALLBACK(ao_mudar), f);
    return e;
}

static void ao_ativar(GtkApplication *app, gpointer user_data) {
    Form *f = user_data;

    GtkCssProvider *css = gtk_css_provider_new();
    gtk_css_provider_load_from_string(css, CSS);
    gtk_style_context_add_provider_for_display(gdk_display_get_default(),
            GTK_STYLE_PROVIDER(css), GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref(css);

    GtkWidget *janela = gtk_application_window_new(app);
    gtk_window_set_title(GTK_WINDOW(janela), "Cadastro");
    gtk_window_set_default_size(GTK_WINDOW(janela), 380, -1);

    GtkWidget *grade = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grade), 6);
    gtk_grid_set_column_spacing(GTK_GRID(grade), 8);
    gtk_widget_set_margin_top(grade, 12);
    gtk_widget_set_margin_bottom(grade, 12);
    gtk_widget_set_margin_start(grade, 12);
    gtk_widget_set_margin_end(grade, 12);

    f->nome      = linha(grade, 0, "Nome", f);
    f->matricula = linha(grade, 1, "Matrícula", f);
    f->email     = linha(grade, 2, "E-mail", f);

    f->status = gtk_label_new("");
    gtk_grid_attach(GTK_GRID(grade), f->status, 0, 3, 2, 1);   /* ocupa 2 colunas */

    f->enviar = gtk_button_new_with_label("Enviar");
    gtk_widget_set_sensitive(f->enviar, FALSE);                 /* comeca desabilitado */
    g_signal_connect(f->enviar, "clicked", G_CALLBACK(ao_enviar), f);
    gtk_grid_attach(GTK_GRID(grade), f->enviar, 1, 4, 1, 1);

    gtk_window_set_child(GTK_WINDOW(janela), grade);
    gtk_window_present(GTK_WINDOW(janela));
}

int main(int argc, char *argv[]) {
    Form f = { 0 };
    GtkApplication *app = gtk_application_new("br.edu.ifsc.psl.cadastro",
                                              G_APPLICATION_DEFAULT_FLAGS);
    g_signal_connect(app, "activate", G_CALLBACK(ao_ativar), &f);
    int status = g_application_run(G_APPLICATION(app), argc, argv);
    g_object_unref(app);
    return status;
}
```

```bash
$ cd ex3
$ gcc -Wall -Wextra -o formulario formulario.c $(pkg-config --cflags --libs gtk4)
$ ./formulario
```

Na janela, faça nesta ordem:

1. Em **Nome**, digite `Ana Souza`.
2. Em **Matrícula**, digite `2023abc` — o campo fica com fundo **rosado**, a
   mensagem "preencha os campos corretamente" aparece em vermelho, e o botão
   **Enviar** continua desabilitado.
3. Apague a matrícula e digite `2023100123` — o fundo rosado some.
4. Em **E-mail**, digite `ana@ifsc.edu.br` — o botão **Enviar** fica
   habilitado.
5. Clique em **Enviar** — aparece "cadastro enviado" em verde. Feche a janela.

**Saída de exemplo:**

```
[enviar] nome="Ana Souza" matricula=2023100123 email=ana@ifsc.edu.br
```

**Em `ex3/respostas.txt`:**

- [ ] **Q9.** A validação roda a cada tecla (sinal `"changed"`), e não só
  quando o usuário clica em **Enviar**. Que vantagem isso traz para quem usa o
  formulário? No `ao_mudar()`, as três conferências estão ligadas com `&`, e
  não com `&&`: o que deixaria de funcionar com `&&`? *(Dica: com `&&`, se o
  nome estiver inválido, a matrícula é conferida?)*
- [ ] **Q10.** Desenhe a grade do formulário, com a linha e a coluna de cada
  widget (veja as chamadas a `gtk_grid_attach()`). Por que o rótulo de
  status ocupa duas colunas e o botão **Enviar** só uma?
- [ ] **Q11.** O código nunca diz "pinte de vermelho": ele só acrescenta ou
  remove a classe `erro`. Que vantagem há em deixar as cores no CSS? O que
  muda se outra pessoa quiser trocar o vermelho por laranja?

### Etapa 2 — Um erro no CSS

Copie o programa para `ex3/formulario_css.c` e, na **primeira** linha do CSS,
apague o `;` depois de `#c01c28`:

```c
    "entry.erro    { border-color: #c01c28  background-color: #fde8e8; }\n"
```

```bash
$ cp formulario.c formulario_css.c
$ nano formulario_css.c
$ gcc -Wall -Wextra -o formulario_css formulario_css.c $(pkg-config --cflags --libs gtk4)
$ ./formulario_css
```

Repita os passos 1 a 5 da etapa anterior.

**Saída de exemplo:**

```
(formulario_css:2530): Gtk-WARNING **: 13:57:54.696: Theme parser error: <data>:1:40-56: "background-color" is not a valid color name.
[enviar] nome="Ana Souza" matricula=2023100123 email=ana@ifsc.edu.br
```

Desta vez, no passo 2, a matrícula `2023abc` **não** ficou rosada — mas a
mensagem em vermelho apareceu e o botão continuou desabilitado.

- [ ] **Q12.** O `gcc` compilou sem nenhum aviso. Quando o erro foi
  detectado, e por quem? O que significam o `1` e o `40-56` da mensagem? Por
  que a borda vermelha também sumiu, se o erro estava só no
  `background-color`? Compare com um erro de sintaxe no código C: qual dos
  dois é mais fácil de deixar passar sem perceber?

---

# Parte B — atividade extraclasse

Os três exercícios abaixo não cabem no encontro de laboratório, mas cobrem
conteúdo cobrado na Avaliação 2 — e o Exercício 6 é o esqueleto da interface
do projeto final. Faça-os antes do encontro seguinte e entregue junto com a
Parte A.

## Exercício 4 — Não trave o laço de eventos (25 min)

> **Objetivo:** Ver o que acontece com a janela quando um callback demora, e
> resolver o problema com uma thread que devolve o resultado ao laço de
> eventos.

### Etapa 1 — Um callback lento

Crie `ex4/relogio.c`:

```c
#include <gtk/gtk.h>
#include <unistd.h>

typedef struct {
    GtkWidget *rotulo;
    gint64 inicio;                      /* instante em que o programa comecou */
    int ticks;
} Relogio;

static double agora(Relogio *r) {       /* segundos desde o inicio */
    return (g_get_monotonic_time() - r->inicio) / 1e6;
}

static gboolean ao_tick(gpointer user_data) {          /* chamado pelo laco a cada 1 s */
    Relogio *r = user_data;
    char texto[64];
    snprintf(texto, sizeof(texto), "tick %d", ++r->ticks);
    gtk_label_set_text(GTK_LABEL(r->rotulo), texto);
    g_print("[%4.1fs] tick %d\n", agora(r), r->ticks);
    return G_SOURCE_CONTINUE;                          /* continue me chamando */
}

static void ao_trabalhar(GtkButton *botao, gpointer user_data) {
    (void)botao;
    Relogio *r = user_data;
    g_print("[%4.1fs] botao: comecando um trabalho de 3 s\n", agora(r));
    sleep(3);                                          /* trabalho lento DENTRO do callback */
    g_print("[%4.1fs] botao: trabalho terminado\n", agora(r));
}

static void ao_ativar(GtkApplication *app, gpointer user_data) {
    Relogio *r = user_data;
    GtkWidget *janela = gtk_application_window_new(app);
    gtk_window_set_title(GTK_WINDOW(janela), "Relogio");
    gtk_window_set_default_size(GTK_WINDOW(janela), 260, -1);

    GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_widget_set_margin_top(vbox, 12);
    gtk_widget_set_margin_bottom(vbox, 12);
    gtk_widget_set_margin_start(vbox, 12);
    gtk_widget_set_margin_end(vbox, 12);
    r->rotulo = gtk_label_new("tick 0");
    gtk_box_append(GTK_BOX(vbox), r->rotulo);
    GtkWidget *botao = gtk_button_new_with_label("Trabalho lento (3 s)");
    g_signal_connect(botao, "clicked", G_CALLBACK(ao_trabalhar), r);
    gtk_box_append(GTK_BOX(vbox), botao);
    gtk_window_set_child(GTK_WINDOW(janela), vbox);
    gtk_window_present(GTK_WINDOW(janela));

    r->inicio = g_get_monotonic_time();
    g_timeout_add(1000, ao_tick, r);                   /* fonte de eventos: a cada 1000 ms */
}

int main(int argc, char *argv[]) {
    Relogio r = { 0 };
    GtkApplication *app = gtk_application_new("br.edu.ifsc.psl.relogio",
                                              G_APPLICATION_DEFAULT_FLAGS);
    g_signal_connect(app, "activate", G_CALLBACK(ao_ativar), &r);
    int status = g_application_run(G_APPLICATION(app), argc, argv);
    g_object_unref(app);
    return status;
}
```

```bash
$ cd ex4
$ gcc -Wall -Wextra -o relogio relogio.c $(pkg-config --cflags --libs gtk4)
$ ./relogio
```

Espere o `tick 2` aparecer no terminal e clique em **Trabalho lento (3 s)**.
Durante os 3 segundos, tente arrastar a janela e clicar de novo no botão.
Depois de mais alguns *ticks*, feche a janela.

**Saída de exemplo:**

```
[ 1.0s] tick 1
[ 2.0s] tick 2
[ 2.6s] botao: comecando um trabalho de 3 s
[ 5.6s] botao: trabalho terminado
[ 5.6s] tick 3
[ 6.6s] tick 4
[ 7.6s] tick 5
```

**Em `ex4/respostas.txt`:**

- [ ] **Q13.** O temporizador deveria disparar a cada 1 s. Onde estão os
  *ticks* de 3 s, 4 s e 5 s? O que aconteceu com a janela durante o
  `sleep(3)` — ela redesenhou? E os cliques que você deu nesse intervalo: se
  perderam ou foram tratados depois? Explique em termos de **quem** executa os
  callbacks.

### Etapa 2 — O trabalho vai para uma thread

Crie `ex4/relogio_thread.c` (o mesmo relógio; mudam o `struct`, o botão e o
trabalho, que agora roda numa thread criada com `g_thread_new()` — a versão da
GLib da `pthread_create()`):

```c
#include <gtk/gtk.h>
#include <unistd.h>

typedef struct {
    GtkWidget *rotulo, *botao;
    gint64 inicio;                      /* instante em que o programa comecou */
    int ticks;
} Relogio;

static double agora(Relogio *r) {       /* segundos desde o inicio */
    return (g_get_monotonic_time() - r->inicio) / 1e6;
}

static gboolean ao_tick(gpointer user_data) {          /* chamado pelo laco a cada 1 s */
    Relogio *r = user_data;
    char texto[64];
    snprintf(texto, sizeof(texto), "tick %d", ++r->ticks);
    gtk_label_set_text(GTK_LABEL(r->rotulo), texto);
    g_print("[%4.1fs] tick %d\n", agora(r), r->ticks);
    return G_SOURCE_CONTINUE;                          /* continue me chamando */
}

static gboolean ao_terminar(gpointer user_data) {      /* roda na thread PRINCIPAL */
    Relogio *r = user_data;
    g_print("[%4.1fs] laco: resultado recebido, reabilitando o botao\n", agora(r));
    gtk_widget_set_sensitive(r->botao, TRUE);
    return G_SOURCE_REMOVE;                            /* chamar uma vez so */
}

static gpointer trabalho(gpointer user_data) {          /* roda numa thread NOVA */
    Relogio *r = user_data;
    g_print("[%4.1fs] thread: comecando um trabalho de 3 s\n", agora(r));
    sleep(3);
    g_print("[%4.1fs] thread: terminado, avisando o laco\n", agora(r));
    g_idle_add(ao_terminar, r);                        /* nada de GTK aqui: so o recado */
    return NULL;
}

static void ao_trabalhar(GtkButton *botao, gpointer user_data) {
    Relogio *r = user_data;
    gtk_widget_set_sensitive(GTK_WIDGET(botao), FALSE);
    GThread *t = g_thread_new("trabalho", trabalho, r);
    g_thread_unref(t);                                 /* ninguem fara join */
    g_print("[%4.1fs] botao: thread criada, callback retornando\n", agora(r));
}

static void ao_ativar(GtkApplication *app, gpointer user_data) {
    Relogio *r = user_data;
    GtkWidget *janela = gtk_application_window_new(app);
    gtk_window_set_title(GTK_WINDOW(janela), "Relogio com thread");
    gtk_window_set_default_size(GTK_WINDOW(janela), 260, -1);

    GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_widget_set_margin_top(vbox, 12);
    gtk_widget_set_margin_bottom(vbox, 12);
    gtk_widget_set_margin_start(vbox, 12);
    gtk_widget_set_margin_end(vbox, 12);
    r->rotulo = gtk_label_new("tick 0");
    gtk_box_append(GTK_BOX(vbox), r->rotulo);
    r->botao = gtk_button_new_with_label("Trabalho lento (3 s)");
    g_signal_connect(r->botao, "clicked", G_CALLBACK(ao_trabalhar), r);
    gtk_box_append(GTK_BOX(vbox), r->botao);
    gtk_window_set_child(GTK_WINDOW(janela), vbox);
    gtk_window_present(GTK_WINDOW(janela));

    r->inicio = g_get_monotonic_time();
    g_timeout_add(1000, ao_tick, r);                   /* fonte de eventos: a cada 1000 ms */
}

int main(int argc, char *argv[]) {
    Relogio r = { 0 };
    GtkApplication *app = gtk_application_new("br.edu.ifsc.psl.relogio_thread",
                                              G_APPLICATION_DEFAULT_FLAGS);
    g_signal_connect(app, "activate", G_CALLBACK(ao_ativar), &r);
    int status = g_application_run(G_APPLICATION(app), argc, argv);
    g_object_unref(app);
    return status;
}
```

```bash
$ gcc -Wall -Wextra -o relogio_thread relogio_thread.c $(pkg-config --cflags --libs gtk4)
$ ./relogio_thread
```

Repita: espere o `tick 2`, clique no botão, espere mais alguns *ticks* e feche a
janela.

**Saída de exemplo:**

```
[ 1.0s] tick 1
[ 2.0s] tick 2
[ 2.6s] botao: thread criada, callback retornando
[ 2.6s] thread: comecando um trabalho de 3 s
[ 3.0s] tick 3
[ 4.0s] tick 4
[ 5.0s] tick 5
[ 5.6s] thread: terminado, avisando o laco
[ 5.6s] laco: resultado recebido, reabilitando o botao
[ 6.0s] tick 6
[ 7.0s] tick 7
[ 8.0s] tick 8
```

- [ ] **Q14.** Para cada linha do log que não é *tick*, diga em qual thread
  ela foi impressa (principal ou de trabalho). Por que o callback do botão
  retornou na hora (2,6 s) e o `tick 3` saiu no horário certo?
- [ ] **Q15.** A thread de trabalho não reabilita o botão: ela chama
  `g_idle_add(ao_terminar, r)`, e é o `ao_terminar()` que mexe no botão. Por
  que a thread não pode simplesmente chamar `gtk_widget_set_sensitive()`?
  Em qual thread o `ao_terminar()` executa? E por que ele retorna
  `G_SOURCE_REMOVE` — o que aconteceria se retornasse `G_SOURCE_CONTINUE`?
- [ ] **Q16.** Por que o botão é desabilitado enquanto o trabalho está em
  andamento? Se ele continuasse habilitado e o usuário clicasse três vezes
  seguidas, quantas threads existiriam, e que problema isso poderia causar se
  o trabalho mexesse num dado compartilhado (Laboratório 09)?

---

## Exercício 5 — Um monitor do sistema lendo `/proc` (25 min)

> **Objetivo:** Atualizar a janela periodicamente com dados do `/proc`,
> usando um temporizador do laço de eventos que pode ser pausado e retomado.

### Etapa 1 — O monitor

Crie `ex5/monitor.c`:

```c
#include <gtk/gtk.h>
#include <ctype.h>
#include <dirent.h>
#include <stdio.h>

typedef struct {
    GtkWidget *carga, *memoria, *processos;  /* rotulos com os valores  */
    guint fonte;                             /* id do temporizador (0 = parado) */
    int leituras;
} Monitor;

static double carga_1min(void) {                       /* /proc/loadavg: "0.52 0.40 ..." */
    double c = -1;
    FILE *f = fopen("/proc/loadavg", "r");
    if (f) { if (fscanf(f, "%lf", &c) != 1) c = -1; fclose(f); }
    return c;
}

static long mem_disponivel_mb(void) {                  /* linha MemAvailable do meminfo */
    char linha[128];
    long kb = -1;
    FILE *f = fopen("/proc/meminfo", "r");
    if (!f) return -1;
    while (fgets(linha, sizeof(linha), f))
        if (sscanf(linha, "MemAvailable: %ld kB", &kb) == 1) break;
    fclose(f);
    return kb < 0 ? -1 : kb / 1024;
}

static int conta_processos(void) {                     /* diretorios numericos em /proc */
    int n = 0;
    DIR *d = opendir("/proc");
    if (!d) return -1;
    struct dirent *e;
    while ((e = readdir(d)) != NULL)
        if (isdigit((unsigned char)e->d_name[0])) n++;
    closedir(d);
    return n;
}

static gboolean ao_atualizar(gpointer user_data) {
    Monitor *m = user_data;
    char txt[64];
    double c = carga_1min();
    long mb = mem_disponivel_mb();
    int np = conta_processos();

    snprintf(txt, sizeof(txt), "%.2f", c);
    gtk_label_set_text(GTK_LABEL(m->carga), txt);
    snprintf(txt, sizeof(txt), "%ld MB", mb);
    gtk_label_set_text(GTK_LABEL(m->memoria), txt);
    snprintf(txt, sizeof(txt), "%d", np);
    gtk_label_set_text(GTK_LABEL(m->processos), txt);

    g_print("[leitura %d] carga %.2f | memoria disponivel %ld MB | %d processos\n",
            ++m->leituras, c, mb, np);
    return G_SOURCE_CONTINUE;
}

static void ao_pausar(GtkToggleButton *botao, gpointer user_data) {   /* sinal "toggled" */
    Monitor *m = user_data;
    if (gtk_toggle_button_get_active(botao)) {          /* afundado: pausar */
        g_source_remove(m->fonte);
        m->fonte = 0;
        gtk_button_set_label(GTK_BUTTON(botao), "Continuar");
        g_print("[pausa] temporizador removido\n");
    } else {                                            /* solto: retomar */
        m->fonte = g_timeout_add(1000, ao_atualizar, m);
        gtk_button_set_label(GTK_BUTTON(botao), "Pausar");
        g_print("[pausa] temporizador recriado (id %u)\n", m->fonte);
    }
}

static GtkWidget *campo(GtkWidget *grade, int lin, const char *nome) {
    GtkWidget *r = gtk_label_new(nome);
    gtk_widget_set_halign(r, GTK_ALIGN_START);
    GtkWidget *v = gtk_label_new("--");
    gtk_widget_set_halign(v, GTK_ALIGN_END);
    gtk_widget_set_hexpand(v, TRUE);
    gtk_grid_attach(GTK_GRID(grade), r, 0, lin, 1, 1);
    gtk_grid_attach(GTK_GRID(grade), v, 1, lin, 1, 1);
    return v;
}

static void ao_ativar(GtkApplication *app, gpointer user_data) {
    Monitor *m = user_data;
    GtkWidget *janela = gtk_application_window_new(app);
    gtk_window_set_title(GTK_WINDOW(janela), "Monitor");
    gtk_window_set_default_size(GTK_WINDOW(janela), 280, -1);

    GtkWidget *grade = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grade), 6);
    gtk_grid_set_column_spacing(GTK_GRID(grade), 12);
    gtk_widget_set_margin_top(grade, 12);
    gtk_widget_set_margin_bottom(grade, 12);
    gtk_widget_set_margin_start(grade, 12);
    gtk_widget_set_margin_end(grade, 12);

    m->carga     = campo(grade, 0, "Carga (1 min)");
    m->memoria   = campo(grade, 1, "Memória disponível");
    m->processos = campo(grade, 2, "Processos");

    GtkWidget *pausar = gtk_toggle_button_new_with_label("Pausar");
    g_signal_connect(pausar, "toggled", G_CALLBACK(ao_pausar), m);
    gtk_grid_attach(GTK_GRID(grade), pausar, 0, 3, 2, 1);

    gtk_window_set_child(GTK_WINDOW(janela), grade);
    gtk_window_present(GTK_WINDOW(janela));

    ao_atualizar(m);                                    /* primeira leitura ja */
    m->fonte = g_timeout_add(1000, ao_atualizar, m);    /* e depois a cada 1 s */
    g_print("[ativar] temporizador criado (id %u)\n", m->fonte);
}

int main(int argc, char *argv[]) {
    Monitor m = { 0 };
    GtkApplication *app = gtk_application_new("br.edu.ifsc.psl.monitor",
                                              G_APPLICATION_DEFAULT_FLAGS);
    g_signal_connect(app, "activate", G_CALLBACK(ao_ativar), &m);
    int status = g_application_run(G_APPLICATION(app), argc, argv);
    g_object_unref(app);
    return status;
}
```

```bash
$ cd ex5
$ gcc -Wall -Wextra -o monitor monitor.c $(pkg-config --cflags --libs gtk4)
$ ./monitor                                   # terminal 1
```

Depois de duas ou três leituras, no **terminal 2** crie três processos:

```bash
$ sleep 60 & sleep 60 & sleep 60 &
```

Espere mais duas leituras, clique em **Pausar**, espere uns 3 s, clique em
**Continuar** e, depois de mais duas leituras, feche a janela.

**Saída de exemplo** (terminal 1):

```
[leitura 1] carga 0.01 | memoria disponivel 7487 MB | 71 processos
[ativar] temporizador criado (id 12)
[leitura 2] carga 0.17 | memoria disponivel 7484 MB | 71 processos
[leitura 3] carga 0.17 | memoria disponivel 7483 MB | 71 processos
[leitura 4] carga 0.17 | memoria disponivel 7483 MB | 74 processos
[leitura 5] carga 0.17 | memoria disponivel 7483 MB | 74 processos
[leitura 6] carga 0.17 | memoria disponivel 7483 MB | 74 processos
[pausa] temporizador removido
[pausa] temporizador recriado (id 46)
[leitura 7] carga 0.16 | memoria disponivel 7483 MB | 74 processos
[leitura 8] carga 0.14 | memoria disponivel 7483 MB | 74 processos
```

**Em `ex5/respostas.txt`:**

- [ ] **Q17.** Por que o monitor usa `g_timeout_add()` em vez de um laço
  `while (1) { ...; sleep(1); }` dentro de `ao_ativar()`? Relacione com o
  Exercício 4.
- [ ] **Q18.** O número de processos subiu de 71 para 74 (os seus números
  serão outros) quando você criou os três `sleep`. De onde o programa tira
  essa contagem? E por que ele usa a linha `MemAvailable` do
  `/proc/meminfo`, e não a `MemFree`? *(Dica: `man 5 proc` — procure por
  `MemAvailable`.)*

### Etapa 2 — O temporizador esquecido

Copie o programa para `ex5/monitor_bug.c` e, em `ao_pausar()`, comente **só** a
linha do `g_source_remove()`:

```c
        /* g_source_remove(m->fonte);   <-- esquecido de proposito */
```

```bash
$ cp monitor.c monitor_bug.c
$ nano monitor_bug.c
$ gcc -Wall -Wextra -o monitor_bug monitor_bug.c $(pkg-config --cflags --libs gtk4)
$ ./monitor_bug
```

Depois de duas leituras, clique em **Pausar**, espere uns 3 s, clique em
**Continuar**, espere uns 2 s e feche a janela.

**Saída de exemplo:**

```
[leitura 1] carga 0.02 | memoria disponivel 7483 MB | 69 processos
[ativar] temporizador criado (id 12)
[leitura 2] carga 0.02 | memoria disponivel 7480 MB | 69 processos
[leitura 3] carga 0.02 | memoria disponivel 7480 MB | 69 processos
[pausa] temporizador removido
[leitura 4] carga 0.02 | memoria disponivel 7480 MB | 69 processos
[leitura 5] carga 0.02 | memoria disponivel 7480 MB | 69 processos
[leitura 6] carga 0.02 | memoria disponivel 7480 MB | 69 processos
[pausa] temporizador recriado (id 42)
[leitura 7] carga 0.02 | memoria disponivel 7480 MB | 69 processos
[leitura 8] carga 0.02 | memoria disponivel 7480 MB | 69 processos
[leitura 9] carga 0.02 | memoria disponivel 7480 MB | 69 processos
[leitura 10] carga 0.02 | memoria disponivel 7480 MB | 69 processos
```

- [ ] **Q19.** O programa disse `temporizador removido`, mas as leituras
  continuaram durante a "pausa". E, depois do **Continuar**, as leituras
  ficaram **mais rápidas** (quatro em pouco mais de 2 s). Explique as duas
  coisas. Por que é preciso guardar o número (`id`) devolvido pelo
  `g_timeout_add()`?
- [ ] **Q20.** Há duas formas de parar um temporizador: o próprio callback
  retornar `G_SOURCE_REMOVE`, ou outra parte do código chamar
  `g_source_remove(id)`. Quando faz sentido usar cada uma? Qual das duas o
  `ao_pausar()` precisa, e por quê?

---

## Exercício 6 — Um cliente gráfico para um servidor (30 min)

> **Objetivo:** Juntar rede e interface gráfica: uma janela que conversa com o
> servidor de eco do Laboratório 12 sem travar enquanto espera a resposta — a
> arquitetura do projeto final.

### Etapa 1 — Um servidor lento

Copie o `eco_servidor.c` do Laboratório 12 (Exercício 1) para
`ex6/eco_lento.c` e troque o laço do eco por este, que espera 2 s antes de
responder:

```c
        while ((n = read(con, buf, sizeof(buf))) > 0) {
            sleep(2);                                            /* servidor lento */
            write(con, buf, (size_t)n);                          /* eco */
        }
```

```bash
$ cd ex6
$ cp ../../lab12-nome/ex1/eco_servidor.c eco_lento.c
$ nano eco_lento.c
$ gcc -Wall -Wextra -o eco_lento eco_lento.c
```

*(Ajuste o caminho do `cp` para onde está o seu Laboratório 12.)*

### Etapa 2 — O cliente gráfico

Crie `ex6/cliente_gui.c`:

```c
#include <gtk/gtk.h>
#include <errno.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>

#define PORTA 5012

typedef struct {
    GtkWidget *entrada, *enviar, *resposta, *spinner;
    gint64 inicio;
} Cliente;

typedef struct {                  /* um pedido: vai para a thread e volta para o laco */
    Cliente *cli;
    char *msg;                    /* copia do texto digitado */
    char *resultado;              /* resposta do servidor ou mensagem de erro */
} Pedido;

static double agora(Cliente *c) { return (g_get_monotonic_time() - c->inicio) / 1e6; }

/* Conversa bloqueante com o servidor: conecta, envia, espera a resposta */
static char *conversa(const char *msg) {
    int s = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in srv;
    memset(&srv, 0, sizeof(srv));
    srv.sin_family = AF_INET;
    srv.sin_port = htons(PORTA);
    inet_pton(AF_INET, "127.0.0.1", &srv.sin_addr);
    if (connect(s, (struct sockaddr *)&srv, sizeof(srv)) < 0) {
        char *erro = g_strdup_printf("erro: %s", strerror(errno));
        close(s);
        return erro;
    }
    write(s, msg, strlen(msg));
    char buf[256];
    ssize_t n = read(s, buf, sizeof(buf) - 1);            /* bloqueia ate a resposta */
    close(s);
    if (n <= 0) return g_strdup("erro: o servidor fechou a conexao");
    buf[n] = '\0';
    return g_strdup(buf);
}

static gboolean ao_responder(gpointer data) {             /* thread PRINCIPAL */
    Pedido *p = data;
    Cliente *c = p->cli;
    g_print("[%4.1fs] laco: mostrando \"%s\"\n", agora(c), p->resultado);
    gtk_label_set_text(GTK_LABEL(c->resposta), p->resultado);
    gtk_spinner_stop(GTK_SPINNER(c->spinner));
    gtk_widget_set_sensitive(c->enviar, TRUE);
    g_free(p->msg);
    g_free(p->resultado);
    g_free(p);
    return G_SOURCE_REMOVE;
}

static gpointer trabalho(gpointer data) {                  /* thread NOVA */
    Pedido *p = data;
    g_print("[%4.1fs] thread: conectando e enviando \"%s\"\n", agora(p->cli), p->msg);
    p->resultado = conversa(p->msg);
    g_print("[%4.1fs] thread: conversa terminada\n", agora(p->cli));
    g_idle_add(ao_responder, p);                           /* entrega o pedido ao laco */
    return NULL;
}

static void ao_enviar(GtkButton *botao, gpointer user_data) {
    Cliente *c = user_data;
    Pedido *p = g_new0(Pedido, 1);
    p->cli = c;
    p->msg = g_strdup(gtk_editable_get_text(GTK_EDITABLE(c->entrada)));
    gtk_widget_set_sensitive(GTK_WIDGET(botao), FALSE);
    gtk_label_set_text(GTK_LABEL(c->resposta), "esperando o servidor...");
    gtk_spinner_start(GTK_SPINNER(c->spinner));
    g_thread_unref(g_thread_new("conversa", trabalho, p));
    g_print("[%4.1fs] botao: pedido entregue a uma thread\n", agora(c));
}

static void ao_ativar(GtkApplication *app, gpointer user_data) {
    Cliente *c = user_data;
    GtkWidget *janela = gtk_application_window_new(app);
    gtk_window_set_title(GTK_WINDOW(janela), "Cliente de eco");
    gtk_window_set_default_size(GTK_WINDOW(janela), 340, -1);

    GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_widget_set_margin_top(vbox, 12);
    gtk_widget_set_margin_bottom(vbox, 12);
    gtk_widget_set_margin_start(vbox, 12);
    gtk_widget_set_margin_end(vbox, 12);

    GtkWidget *hbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    c->entrada = gtk_entry_new();
    gtk_widget_set_hexpand(c->entrada, TRUE);
    c->enviar = gtk_button_new_with_label("Enviar");
    g_signal_connect(c->enviar, "clicked", G_CALLBACK(ao_enviar), c);
    gtk_box_append(GTK_BOX(hbox), c->entrada);
    gtk_box_append(GTK_BOX(hbox), c->enviar);
    gtk_box_append(GTK_BOX(vbox), hbox);

    GtkWidget *linha = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    c->spinner = gtk_spinner_new();
    c->resposta = gtk_label_new("(nenhuma resposta ainda)");
    gtk_box_append(GTK_BOX(linha), c->spinner);
    gtk_box_append(GTK_BOX(linha), c->resposta);
    gtk_box_append(GTK_BOX(vbox), linha);

    gtk_window_set_child(GTK_WINDOW(janela), vbox);
    gtk_window_present(GTK_WINDOW(janela));
    c->inicio = g_get_monotonic_time();
}

int main(int argc, char *argv[]) {
    Cliente c = { 0 };
    GtkApplication *app = gtk_application_new("br.edu.ifsc.psl.cliente",
                                              G_APPLICATION_DEFAULT_FLAGS);
    g_signal_connect(app, "activate", G_CALLBACK(ao_ativar), &c);
    int status = g_application_run(G_APPLICATION(app), argc, argv);
    g_object_unref(app);
    return status;
}
```

```bash
$ gcc -Wall -Wextra -o cliente_gui cliente_gui.c $(pkg-config --cflags --libs gtk4)
$ ./eco_lento                                 # terminal 1
$ ./cliente_gui                               # terminal 2
```

Na janela, digite `ola servidor` e clique em **Enviar**. Durante os 2 s de
espera, um *spinner* gira ao lado de "esperando o servidor..." e o campo de
texto continua aceitando digitação. Quando a resposta chegar, encerre o
servidor (Ctrl+C no terminal 1) e clique em **Enviar** de novo — a janela
mostra `erro: Connection refused`. Feche a janela.

**Saída de exemplo** (terminal 2):

```
[ 1.6s] botao: pedido entregue a uma thread
[ 1.6s] thread: conectando e enviando "ola servidor"
[ 3.6s] thread: conversa terminada
[ 3.6s] laco: mostrando "ola servidor"
[ 5.4s] botao: pedido entregue a uma thread
[ 5.4s] thread: conectando e enviando "ola servidor"
[ 5.4s] thread: conversa terminada
[ 5.4s] laco: mostrando "erro: Connection refused"
```

**Saída de exemplo** (terminal 1):

```
[servidor] escutando na porta 5012 (PID 2350)
[servidor] conexao de 127.0.0.1:56780
[servidor] 127.0.0.1:56780 desconectou
^C
```

**Em `ex6/respostas.txt`:**

- [ ] **Q21.** Siga o log do terminal 2: em qual thread roda cada linha? Por
  que a janela continuou respondendo (o *spinner* girando, o campo aceitando
  texto) durante os 2 s em que a thread esperava o `read()`? O que
  aconteceria se o `ao_enviar()` chamasse `conversa()` diretamente?
- [ ] **Q22.** O `Pedido` leva uma **cópia** do texto (`g_strdup`), e não o
  ponteiro devolvido por `gtk_editable_get_text()`. Por que a cópia é
  necessária? Quem libera a memória do `Pedido`, em qual thread, e por que
  ali?
- [ ] **Q23.** Com o servidor desligado, a resposta de erro veio na hora (as
  quatro linhas têm o mesmo horário). Por quê? Agora imagine o servidor numa
  máquina que **não responde** na rede (cabo desconectado): o `connect()`
  ficaria esperando por muito tempo. O que a thread garante nesse caso?
- [ ] **Q24.** No projeto final, a interface vai conversar com um *daemon*
  local que você mesmo vai escrever. Que mudanças o `conversa()` precisaria
  para usar um socket do domínio Unix em vez de TCP? E que vantagem o
  *daemon* ganha com isso (Laboratório 12, `SO_PEERCRED`)?

---

## Entrega <!-- e critérios de avaliação -->

### O que entregar

Uma pasta `lab13-nome/` contendo:

**Parte A (entrega ao final do encontro):**

- [ ] `ex1/ola_gtk.c`, `ex1/respostas.txt`
- [ ] `ex2/contador.c`, `ex2/contador_bug.c`, `ex2/respostas.txt`
- [ ] `ex3/formulario.c`, `ex3/formulario_css.c`, `ex3/respostas.txt`

**Parte B (entrega até o encontro seguinte):**

- [ ] `ex4/relogio.c`, `ex4/relogio_thread.c`, `ex4/respostas.txt`
- [ ] `ex5/monitor.c`, `ex5/monitor_bug.c`, `ex5/respostas.txt`
- [ ] `ex6/eco_lento.c`, `ex6/cliente_gui.c`, `ex6/respostas.txt`

<!--
### Rubrica (10 pontos)

| Critério | Pontos | O que é avaliado |
|---|---|---|
| Ex. 1 — Pilha gráfica e primeira janela | 1,5 | Identifica a própria sessão (X11/Wayland); explica o `pkg-config`; explica o papel do laço e a instância única do `GtkApplication` |
| Ex. 2 — Sinais e `user_data` | 2,0 | Contador funcionando; um callback para vários botões; reproduziu e explicou o *segfault* do estado na pilha |
| Ex. 3 — Formulário e CSS | 2,5 | Validação a cada tecla; grade correta; classes CSS no lugar de cores no código; reproduziu e explicou o erro de CSS |
| Ex. 4 — Laço de eventos | 1,5 | Explica os *ticks* perdidos; separa o que roda em cada thread; justifica o `g_idle_add()` |
| Ex. 5 — Monitor do `/proc` | 1,0 | Temporizador no lugar de `sleep`; reproduziu e explicou o temporizador duplicado |
| Ex. 6 — Cliente gráfico | 1,5 | Cliente funcionando com o servidor lento e sem servidor; cópia do texto e liberação na thread certa; relação com o projeto final |

> **Dica:** Nos Exercícios 2, 3 e 5, o erro **de propósito** é a parte mais
> importante — o professor vai olhar se você reproduziu o problema antes de
> corrigi-lo, não só se o código final funciona.

---

## Anexo A — Referência rápida: GTK4

```c
#include <gtk/gtk.h>

/* Aplicacao e janela */
GtkApplication *app = gtk_application_new("br.edu.ifsc.exemplo", G_APPLICATION_DEFAULT_FLAGS);
g_signal_connect(app, "activate", G_CALLBACK(ao_ativar), dados);
int status = g_application_run(G_APPLICATION(app), argc, argv);
GtkWidget *janela = gtk_application_window_new(app);
gtk_window_set_title(GTK_WINDOW(janela), "Titulo");
gtk_window_set_child(GTK_WINDOW(janela), filho);       /* a janela tem UM filho */
gtk_window_present(GTK_WINDOW(janela));

/* Conteineres */
GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);   /* ou HORIZONTAL */
gtk_box_append(GTK_BOX(box), widget);
GtkWidget *grade = gtk_grid_new();
gtk_grid_attach(GTK_GRID(grade), widget, coluna, linha, largura, altura);

/* Widgets e sinais */
gtk_label_new("texto");          gtk_label_set_text(GTK_LABEL(r), "novo");
gtk_button_new_with_label("Ok"); /* sinal "clicked" */
gtk_toggle_button_new_with_label("Pausar");   /* sinal "toggled" */
gtk_entry_new();                 /* sinais "changed" e "activate" (Enter) */
gtk_editable_get_text(GTK_EDITABLE(entrada));
gtk_widget_set_sensitive(w, FALSE);           /* desabilita */

/* Laco de eventos */
guint id = g_timeout_add(1000, callback, dados);  /* retorna G_SOURCE_CONTINUE ou _REMOVE */
g_source_remove(id);
g_idle_add(callback, dados);     /* agenda no laco: e a forma de uma thread falar com a UI */
GThread *t = g_thread_new("nome", funcao, dados);  g_thread_unref(t);
```

```bash
$ pkg-config --cflags --libs gtk4      # opcoes de compilacao
$ GTK_DEBUG=interactive ./programa     # abre o inspetor do GTK junto com a janela
```

## Anexo B — As regras do laço de eventos

| Regra | Por quê | Exercício |
|---|---|---|
| O estado da aplicação vive tanto quanto a janela | O callback roda depois que a função que montou a janela já retornou | 2 |
| Um callback faz pouco e retorna | Enquanto ele roda, nada mais acontece: nem redesenho, nem cliques, nem temporizadores | 4 |
| Nada de `sleep()` em laço para tarefas periódicas | Use `g_timeout_add()`: o temporizador vira mais uma fonte de eventos | 5 |
| Guarde o `id` de cada temporizador que você pode precisar parar | Sem ele, não há como remover a fonte, e um "recriar" vira dois temporizadores | 5 |
| Trabalho lento vai para outra thread | A thread pode bloquear à vontade; o laço segue livre | 4, 6 |
| Só a thread principal chama `gtk_*` | O GTK não é *thread-safe*; a outra thread entrega o resultado com `g_idle_add()` | 4, 6 |
-->
/* minimonitor.c -- Aula 16: GTK4 aplicado
 *
 * Um monitor com tres telas:
 *   Processos -- tabela do /proc (GtkColumnView), ordenavel e com selecao
 *   Carga     -- grafico da carga do sistema desenhado com Cairo
 *   Servidor  -- conversa com um servidor por socket Unix (GIO assincrona)
 *
 * Compilar:
 *   gcc -Wall -Wextra -o minimonitor minimonitor.c $(pkg-config --cflags --libs gtk4)
 * Servidor de teste, em outro terminal:
 *   nc -lkU /tmp/minimonitor.sock
 */
#include <gtk/gtk.h>
#include <gio/gunixsocketaddress.h>
#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define NPONTOS 60
#define CAMINHO_PADRAO "/tmp/minimonitor.sock"

/* ================= ProcItem: um processo = uma linha da tabela ================= */

#define PROC_TYPE_ITEM (proc_item_get_type())
G_DECLARE_FINAL_TYPE(ProcItem, proc_item, PROC, ITEM, GObject)

struct _ProcItem {
    GObject parent;              /* primeiro campo: "e um" GObject */
    int pid;
    char nome[64];
    long mem_kb;
};

G_DEFINE_TYPE(ProcItem, proc_item, G_TYPE_OBJECT)

static void proc_item_class_init(ProcItemClass *klass) { (void)klass; }
static void proc_item_init(ProcItem *self) { (void)self; }

static ProcItem *proc_item_new(int pid, const char *nome, long mem_kb) {
    ProcItem *p = g_object_new(PROC_TYPE_ITEM, NULL);
    p->pid = pid;
    g_strlcpy(p->nome, nome, sizeof p->nome);
    p->mem_kb = mem_kb;
    return p;
}

/* ================= Estado da aplicacao ================= */

typedef struct {
    GtkWidget *janela;
    /* tela Processos */
    GListStore *processos;           /* o modelo: ProcItem */
    GtkSingleSelection *selecao;
    GtkWidget *rot_sel;
    guint id_proc;
    /* tela Carga */
    GtkWidget *grafico, *rot_carga;
    double carga[NPONTOS];
    int n;
    guint id_carga;
    /* tela Servidor */
    GtkWidget *ent_caminho, *ent_msg, *bt_conectar, *bt_enviar, *rot_srv;
    GtkStringList *linhas;
    GSocketConnection *con;
    GDataInputStream *entrada;
    GCancellable *cancel;
} App;

/* ================= Tela Processos ================= */

static gboolean le_status(int pid, char nome[64], long *mem_kb) {
    char caminho[64], linha[256];
    snprintf(caminho, sizeof caminho, "/proc/%d/status", pid);
    FILE *f = fopen(caminho, "r");
    if (f == NULL)
        return FALSE;                /* o processo pode ter acabado */
    nome[0] = '\0';
    *mem_kb = 0;                     /* threads do kernel nao tem VmRSS */
    while (fgets(linha, sizeof linha, f)) {
        if (strncmp(linha, "Name:", 5) == 0)
            sscanf(linha + 5, " %63[^\n]", nome);
        else if (strncmp(linha, "VmRSS:", 6) == 0)
            sscanf(linha + 6, " %ld", mem_kb);
    }
    fclose(f);
    return TRUE;
}

static int pid_selecionado(App *a) {
    ProcItem *p = gtk_single_selection_get_selected_item(a->selecao);
    return p ? p->pid : -1;
}

static void reseleciona(App *a, int pid) {
    GListModel *m = G_LIST_MODEL(a->selecao);
    guint n = g_list_model_get_n_items(m);
    for (guint i = 0; i < n; i++) {
        ProcItem *p = g_list_model_get_item(m, i);      /* devolve uma referencia */
        gboolean achou = (p->pid == pid);
        g_object_unref(p);
        if (achou) {
            gtk_single_selection_set_selected(a->selecao, i);
            return;
        }
    }
}

static gboolean atualiza_processos(gpointer dados) {
    App *a = dados;
    GPtrArray *novos = g_ptr_array_new_with_free_func(g_object_unref);
    DIR *d = opendir("/proc");
    struct dirent *e;
    while (d != NULL && (e = readdir(d)) != NULL) {
        if (!isdigit((unsigned char)e->d_name[0]))
            continue;                /* so os diretorios /proc/<PID> */
        char nome[64];
        long mem;
        int pid = atoi(e->d_name);
        if (le_status(pid, nome, &mem))
            g_ptr_array_add(novos, proc_item_new(pid, nome, mem));
    }
    if (d != NULL)
        closedir(d);

    int pid_sel = pid_selecionado(a);
    guint antigos = g_list_model_get_n_items(G_LIST_MODEL(a->processos));
    g_list_store_splice(a->processos, 0, antigos, novos->pdata, novos->len);
    g_ptr_array_unref(novos);
    reseleciona(a, pid_sel);         /* a troca do modelo desfaz a selecao */
    return G_SOURCE_CONTINUE;
}

enum { COL_PID, COL_NOME, COL_MEM };

static void ao_criar_celula(GtkSignalListItemFactory *f, GtkListItem *item, gpointer col) {
    (void)f;
    GtkWidget *rot = gtk_label_new(NULL);
    gtk_label_set_xalign(GTK_LABEL(rot), GPOINTER_TO_INT(col) == COL_NOME ? 0.0f : 1.0f);
    gtk_list_item_set_child(item, rot);
}

static void ao_ligar_celula(GtkSignalListItemFactory *f, GtkListItem *item, gpointer col) {
    (void)f;
    ProcItem *p = gtk_list_item_get_item(item);
    GtkLabel *rot = GTK_LABEL(gtk_list_item_get_child(item));
    char txt[32];
    switch (GPOINTER_TO_INT(col)) {
    case COL_PID:
        snprintf(txt, sizeof txt, "%d", p->pid);
        gtk_label_set_text(rot, txt);
        break;
    case COL_NOME:
        gtk_label_set_text(rot, p->nome);
        break;
    default:
        snprintf(txt, sizeof txt, "%.1f MB", p->mem_kb / 1024.0);
        gtk_label_set_text(rot, txt);
    }
}

static int cmp_pid(gconstpointer x, gconstpointer y, gpointer u) {
    (void)u;
    const ProcItem *a = x, *b = y;
    return (a->pid > b->pid) - (a->pid < b->pid);
}

static int cmp_nome(gconstpointer x, gconstpointer y, gpointer u) {
    (void)u;
    const ProcItem *a = x, *b = y;
    return g_ascii_strcasecmp(a->nome, b->nome);
}

static int cmp_mem(gconstpointer x, gconstpointer y, gpointer u) {
    (void)u;
    const ProcItem *a = x, *b = y;
    return (a->mem_kb > b->mem_kb) - (a->mem_kb < b->mem_kb);
}

static GtkColumnViewColumn *nova_coluna(GtkColumnView *cv, const char *titulo,
                                        int col, GCompareDataFunc cmp) {
    GtkListItemFactory *f = gtk_signal_list_item_factory_new();
    g_signal_connect(f, "setup", G_CALLBACK(ao_criar_celula), GINT_TO_POINTER(col));
    g_signal_connect(f, "bind", G_CALLBACK(ao_ligar_celula), GINT_TO_POINTER(col));
    GtkColumnViewColumn *c = gtk_column_view_column_new(titulo, f);  /* fica com f */
    GtkSorter *ord = GTK_SORTER(gtk_custom_sorter_new(cmp, NULL, NULL));
    gtk_column_view_column_set_sorter(c, ord);
    g_object_unref(ord);
    gtk_column_view_column_set_expand(c, col == COL_NOME);
    gtk_column_view_append_column(cv, c);
    g_object_unref(c);               /* a coluna agora pertence a cv */
    return c;
}

static void ao_selecionar(GtkSingleSelection *s, GParamSpec *ps, gpointer dados) {
    (void)ps;
    App *a = dados;
    ProcItem *p = gtk_single_selection_get_selected_item(s);
    char txt[128];
    if (p == NULL)
        snprintf(txt, sizeof txt, "Nenhum processo selecionado");
    else
        snprintf(txt, sizeof txt, "Selecionado: PID %d (%.60s)", p->pid, p->nome);
    gtk_label_set_text(GTK_LABEL(a->rot_sel), txt);
}

static void ao_detalhes(GtkButton *bt, gpointer dados) {
    (void)bt;
    App *a = dados;
    ProcItem *p = gtk_single_selection_get_selected_item(a->selecao);
    if (p == NULL)
        return;
    GtkAlertDialog *dlg = gtk_alert_dialog_new("Processo %d", p->pid);
    char det[128];
    snprintf(det, sizeof det, "Nome: %.60s\nMemória residente: %ld kB", p->nome, p->mem_kb);
    gtk_alert_dialog_set_detail(dlg, det);
    gtk_alert_dialog_show(dlg, GTK_WINDOW(a->janela));    /* nao bloqueia */
    g_object_unref(dlg);
}

static GtkWidget *monta_processos(App *a) {
    a->processos = g_list_store_new(PROC_TYPE_ITEM);
    GtkWidget *cv = gtk_column_view_new(NULL);
    GtkColumnViewColumn *c_pid = nova_coluna(GTK_COLUMN_VIEW(cv), "PID", COL_PID, cmp_pid);
    nova_coluna(GTK_COLUMN_VIEW(cv), "Nome", COL_NOME, cmp_nome);
    nova_coluna(GTK_COLUMN_VIEW(cv), "Memória", COL_MEM, cmp_mem);

    /* modelo -> ordenacao (pelo cabecalho clicado) -> selecao -> visao */
    GtkSorter *ord = g_object_ref(gtk_column_view_get_sorter(GTK_COLUMN_VIEW(cv)));
    GtkSortListModel *ordenado = gtk_sort_list_model_new(G_LIST_MODEL(a->processos), ord);
    a->selecao = gtk_single_selection_new(G_LIST_MODEL(ordenado));
    gtk_single_selection_set_autoselect(a->selecao, FALSE);
    gtk_single_selection_set_can_unselect(a->selecao, TRUE);
    g_signal_connect(a->selecao, "notify::selected", G_CALLBACK(ao_selecionar), a);
    gtk_column_view_set_model(GTK_COLUMN_VIEW(cv), GTK_SELECTION_MODEL(a->selecao));
    gtk_column_view_sort_by_column(GTK_COLUMN_VIEW(cv), c_pid, GTK_SORT_ASCENDING);

    GtkWidget *rolagem = gtk_scrolled_window_new();
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(rolagem), cv);
    gtk_widget_set_vexpand(rolagem, TRUE);

    a->rot_sel = gtk_label_new("Nenhum processo selecionado");
    gtk_widget_set_hexpand(a->rot_sel, TRUE);
    gtk_label_set_xalign(GTK_LABEL(a->rot_sel), 0.0f);
    GtkWidget *bt = gtk_button_new_with_label("Detalhes");
    g_signal_connect(bt, "clicked", G_CALLBACK(ao_detalhes), a);

    GtkWidget *rodape = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_box_append(GTK_BOX(rodape), a->rot_sel);
    gtk_box_append(GTK_BOX(rodape), bt);
    GtkWidget *caixa = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_box_append(GTK_BOX(caixa), rolagem);
    gtk_box_append(GTK_BOX(caixa), rodape);
    gtk_widget_set_margin_start(caixa, 8);
    gtk_widget_set_margin_end(caixa, 8);
    gtk_widget_set_margin_bottom(caixa, 8);
    return caixa;
}

/* ================= Tela Carga ================= */

static double le_carga(void) {
    double c = 0.0;
    FILE *f = fopen("/proc/loadavg", "r");
    if (f != NULL) {
        if (fscanf(f, "%lf", &c) != 1)
            c = 0.0;
        fclose(f);
    }
    return c;
}

static gboolean ao_tick_carga(gpointer dados) {
    App *a = dados;
    double c = le_carga();
    if (a->n < NPONTOS) {
        a->carga[a->n++] = c;
    } else {                         /* cheio: descarta o mais antigo */
        memmove(a->carga, a->carga + 1, (NPONTOS - 1) * sizeof(double));
        a->carga[NPONTOS - 1] = c;
    }
    char txt[64];
    snprintf(txt, sizeof txt, "Carga (1 min): %.2f", c);
    gtk_label_set_text(GTK_LABEL(a->rot_carga), txt);
    gtk_widget_queue_draw(a->grafico);   /* so PEDE o redesenho */
    return G_SOURCE_CONTINUE;
}

static void desenha_grafico(GtkDrawingArea *area, cairo_t *cr, int larg, int alt, gpointer dados) {
    (void)area;
    App *a = dados;
    double max = 1.0;
    for (int i = 0; i < a->n; i++)
        if (a->carga[i] > max)
            max = a->carga[i];

    cairo_set_source_rgb(cr, 1, 1, 1);               /* fundo */
    cairo_paint(cr);

    cairo_set_source_rgb(cr, 0.85, 0.85, 0.85);      /* grade */
    cairo_set_line_width(cr, 1);
    for (int k = 1; k < 4; k++) {
        cairo_move_to(cr, 0, alt * k / 4.0);
        cairo_line_to(cr, larg, alt * k / 4.0);
    }
    cairo_stroke(cr);

    if (a->n >= 2) {                                 /* a curva */
        double dx = (double)larg / (NPONTOS - 1);
        cairo_set_source_rgb(cr, 0.18, 0.60, 0.25);
        cairo_set_line_width(cr, 2);
        for (int i = 0; i < a->n; i++) {
            double x = (NPONTOS - a->n + i) * dx;    /* o mais novo a direita */
            double y = alt - a->carga[i] / max * (alt - 20);   /* y cresce para baixo */
            if (i == 0)
                cairo_move_to(cr, x, y);
            else
                cairo_line_to(cr, x, y);
        }
        cairo_stroke(cr);
    }

    char txt[32];
    snprintf(txt, sizeof txt, "escala: 0 a %.2f", max);
    cairo_set_source_rgb(cr, 0.3, 0.3, 0.3);
    cairo_move_to(cr, 6, 14);
    cairo_show_text(cr, txt);
}

static GtkWidget *monta_carga(App *a) {
    a->rot_carga = gtk_label_new("Carga (1 min): --");
    a->grafico = gtk_drawing_area_new();
    gtk_drawing_area_set_content_width(GTK_DRAWING_AREA(a->grafico), 400);
    gtk_drawing_area_set_content_height(GTK_DRAWING_AREA(a->grafico), 200);
    gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(a->grafico), desenha_grafico, a, NULL);
    gtk_widget_set_vexpand(a->grafico, TRUE);

    GtkWidget *caixa = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_box_append(GTK_BOX(caixa), a->rot_carga);
    gtk_box_append(GTK_BOX(caixa), a->grafico);
    gtk_widget_set_margin_start(caixa, 8);
    gtk_widget_set_margin_end(caixa, 8);
    gtk_widget_set_margin_bottom(caixa, 8);
    return caixa;
}

/* ================= Tela Servidor: GIO assincrona ================= */

static void mostra_status(App *a, const char *msg) {
    gtk_label_set_text(GTK_LABEL(a->rot_srv), msg);
}

static void desconecta(App *a) {
    if (a->con != NULL)
        g_io_stream_close(G_IO_STREAM(a->con), NULL, NULL);
    g_clear_object(&a->entrada);
    g_clear_object(&a->con);
    gtk_widget_set_sensitive(a->bt_conectar, TRUE);
    gtk_widget_set_sensitive(a->bt_enviar, FALSE);
}

static void le_proxima_linha(App *a);

static void ao_ler_linha(GObject *fonte, GAsyncResult *res, gpointer dados) {
    App *a = dados;
    GError *erro = NULL;
    char *linha = g_data_input_stream_read_line_finish_utf8(G_DATA_INPUT_STREAM(fonte),
                                                            res, NULL, &erro);
    if (g_error_matches(erro, G_IO_ERROR, G_IO_ERROR_CANCELLED)) {
        g_error_free(erro);          /* a janela esta fechando: nao mexa nela */
        return;
    }
    if (linha == NULL) {             /* erro, ou o servidor fechou (fim do fluxo) */
        mostra_status(a, erro ? erro->message : "o servidor encerrou a conexão");
        g_clear_error(&erro);
        desconecta(a);
        return;
    }
    gtk_string_list_append(a->linhas, linha);
    g_free(linha);
    le_proxima_linha(a);             /* pede a proxima linha */
}

static void le_proxima_linha(App *a) {
    g_data_input_stream_read_line_async(a->entrada, G_PRIORITY_DEFAULT, a->cancel,
                                        ao_ler_linha, a);
}

static void ao_conectado(GObject *fonte, GAsyncResult *res, gpointer dados) {
    App *a = dados;
    GError *erro = NULL;
    GSocketConnection *con = g_socket_client_connect_finish(G_SOCKET_CLIENT(fonte), res, &erro);
    if (con == NULL) {
        if (!g_error_matches(erro, G_IO_ERROR, G_IO_ERROR_CANCELLED)) {
            mostra_status(a, erro->message);
            gtk_widget_set_sensitive(a->bt_conectar, TRUE);
        }
        g_error_free(erro);
        return;
    }
    a->con = con;
    a->entrada = g_data_input_stream_new(g_io_stream_get_input_stream(G_IO_STREAM(con)));
    gtk_widget_set_sensitive(a->bt_enviar, TRUE);
    mostra_status(a, "conectado");
    le_proxima_linha(a);
}

static void ao_conectar(GtkButton *bt, gpointer dados) {
    App *a = dados;
    const char *caminho = gtk_editable_get_text(GTK_EDITABLE(a->ent_caminho));
    GSocketAddress *end = g_unix_socket_address_new(caminho);
    GSocketClient *cli = g_socket_client_new();
    gtk_widget_set_sensitive(GTK_WIDGET(bt), FALSE);
    mostra_status(a, "conectando...");
    g_socket_client_connect_async(cli, G_SOCKET_CONNECTABLE(end), a->cancel, ao_conectado, a);
    g_object_unref(cli);             /* a operacao guarda a sua propria referencia */
    g_object_unref(end);
}

typedef struct {
    App *a;
    char *msg;
} Envio;

static void ao_enviado(GObject *fonte, GAsyncResult *res, gpointer dados) {
    Envio *e = dados;
    GError *erro = NULL;
    if (!g_output_stream_write_all_finish(G_OUTPUT_STREAM(fonte), res, NULL, &erro)) {
        if (!g_error_matches(erro, G_IO_ERROR, G_IO_ERROR_CANCELLED))
            mostra_status(e->a, erro->message);
        g_error_free(erro);
    }
    g_free(e->msg);                  /* o buffer so pode ser liberado aqui */
    g_free(e);
}

static void ao_enviar(GtkWidget *w, gpointer dados) {
    (void)w;
    App *a = dados;
    if (a->con == NULL)
        return;
    GOutputStream *saida = g_io_stream_get_output_stream(G_IO_STREAM(a->con));
    if (g_output_stream_has_pending(saida))
        return;                      /* uma escrita por vez */
    Envio *e = g_new(Envio, 1);
    e->a = a;
    e->msg = g_strdup_printf("%s\n", gtk_editable_get_text(GTK_EDITABLE(a->ent_msg)));
    g_output_stream_write_all_async(saida, e->msg, strlen(e->msg), G_PRIORITY_DEFAULT,
                                    a->cancel, ao_enviado, e);
    gtk_editable_set_text(GTK_EDITABLE(a->ent_msg), "");
}

static void ao_criar_linha(GtkSignalListItemFactory *f, GtkListItem *item, gpointer u) {
    (void)f; (void)u;
    GtkWidget *rot = gtk_label_new(NULL);
    gtk_label_set_xalign(GTK_LABEL(rot), 0.0f);
    gtk_list_item_set_child(item, rot);
}

static void ao_ligar_linha(GtkSignalListItemFactory *f, GtkListItem *item, gpointer u) {
    (void)f; (void)u;
    GtkStringObject *s = gtk_list_item_get_item(item);
    gtk_label_set_text(GTK_LABEL(gtk_list_item_get_child(item)), gtk_string_object_get_string(s));
}

static GtkWidget *monta_servidor(App *a) {
    a->ent_caminho = gtk_entry_new();
    gtk_editable_set_text(GTK_EDITABLE(a->ent_caminho), CAMINHO_PADRAO);
    gtk_widget_set_hexpand(a->ent_caminho, TRUE);
    a->bt_conectar = gtk_button_new_with_label("Conectar");
    g_signal_connect(a->bt_conectar, "clicked", G_CALLBACK(ao_conectar), a);

    a->ent_msg = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(a->ent_msg), "mensagem para o servidor");
    a->bt_enviar = gtk_button_new_with_label("Enviar");
    gtk_widget_set_sensitive(a->bt_enviar, FALSE);
    g_signal_connect(a->bt_enviar, "clicked", G_CALLBACK(ao_enviar), a);
    g_signal_connect(a->ent_msg, "activate", G_CALLBACK(ao_enviar), a);   /* Enter */

    /* lista simples: GtkStringList + GtkListView */
    a->linhas = gtk_string_list_new(NULL);
    GtkListItemFactory *f = gtk_signal_list_item_factory_new();
    g_signal_connect(f, "setup", G_CALLBACK(ao_criar_linha), NULL);
    g_signal_connect(f, "bind", G_CALLBACK(ao_ligar_linha), NULL);
    GtkNoSelection *sem_sel = gtk_no_selection_new(G_LIST_MODEL(a->linhas));
    GtkWidget *lista = gtk_list_view_new(GTK_SELECTION_MODEL(sem_sel), f);
    GtkWidget *rolagem = gtk_scrolled_window_new();
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(rolagem), lista);
    gtk_widget_set_vexpand(rolagem, TRUE);

    a->rot_srv = gtk_label_new("desconectado");
    gtk_label_set_xalign(GTK_LABEL(a->rot_srv), 0.0f);

    GtkWidget *grade = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grade), 6);
    gtk_grid_set_column_spacing(GTK_GRID(grade), 6);
    gtk_grid_attach(GTK_GRID(grade), a->ent_caminho, 0, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(grade), a->bt_conectar, 1, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(grade), a->ent_msg, 0, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(grade), a->bt_enviar, 1, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(grade), rolagem, 0, 2, 2, 1);
    gtk_grid_attach(GTK_GRID(grade), a->rot_srv, 0, 3, 2, 1);
    gtk_widget_set_margin_start(grade, 8);
    gtk_widget_set_margin_end(grade, 8);
    gtk_widget_set_margin_bottom(grade, 8);
    return grade;
}

/* ================= Janela ================= */

static void ao_destruir(GtkWidget *w, gpointer dados) {
    (void)w;
    App *a = dados;
    g_source_remove(a->id_proc);         /* nada de temporizador mexendo em */
    g_source_remove(a->id_carga);        /* widgets que nao existem mais    */
    g_cancellable_cancel(a->cancel);     /* E/S pendente termina com CANCELLED */
}

static void ao_ativar(GtkApplication *app, gpointer dados) {
    App *a = dados;
    if (a->janela != NULL) {             /* instancia unica: so mostra a janela */
        gtk_window_present(GTK_WINDOW(a->janela));
        return;
    }
    a->janela = gtk_application_window_new(app);
    gtk_window_set_title(GTK_WINDOW(a->janela), "Mini-monitor");
    gtk_window_set_default_size(GTK_WINDOW(a->janela), 560, 420);

    GtkWidget *pilha = gtk_stack_new();
    gtk_stack_set_transition_type(GTK_STACK(pilha), GTK_STACK_TRANSITION_TYPE_SLIDE_LEFT_RIGHT);
    gtk_stack_add_titled(GTK_STACK(pilha), monta_processos(a), "proc", "Processos");
    gtk_stack_add_titled(GTK_STACK(pilha), monta_carga(a), "carga", "Carga");
    gtk_stack_add_titled(GTK_STACK(pilha), monta_servidor(a), "srv", "Servidor");

    GtkWidget *troca = gtk_stack_switcher_new();
    gtk_stack_switcher_set_stack(GTK_STACK_SWITCHER(troca), GTK_STACK(pilha));
    GtkWidget *barra = gtk_header_bar_new();
    gtk_header_bar_set_title_widget(GTK_HEADER_BAR(barra), troca);
    gtk_window_set_titlebar(GTK_WINDOW(a->janela), barra);
    gtk_window_set_child(GTK_WINDOW(a->janela), pilha);

    atualiza_processos(a);
    ao_tick_carga(a);
    a->id_proc = g_timeout_add_seconds(2, atualiza_processos, a);
    a->id_carga = g_timeout_add_seconds(1, ao_tick_carga, a);
    g_signal_connect(a->janela, "destroy", G_CALLBACK(ao_destruir), a);
    gtk_window_present(GTK_WINDOW(a->janela));
}

int main(int argc, char *argv[]) {
    App a = { 0 };                       /* vive o programa inteiro (Aula 14) */
    a.cancel = g_cancellable_new();
    GtkApplication *app = gtk_application_new("br.edu.ifsc.psl.minimonitor",
                                              G_APPLICATION_DEFAULT_FLAGS);
    g_signal_connect(app, "activate", G_CALLBACK(ao_ativar), &a);
    int status = g_application_run(G_APPLICATION(app), argc, argv);

    g_clear_object(&a.entrada);
    g_clear_object(&a.con);
    g_clear_object(&a.selecao);
    g_object_unref(a.cancel);
    g_object_unref(app);
    return status;
}

/* gui/main.c -- esqueleto da interface do projeto
 *
 * O que ja funciona: janela com duas telas (GtkStack) e um rotulo de estado.
 * Para o Checkpoint 1, troquem as telas de exemplo pelas telas do projeto,
 * ainda com dados ficticios. A conversa com o daemon (GIO assincrona ou
 * thread + g_idle_add) entra depois -- ver o mini-monitor da Aula 16.
 */
#include <gtk/gtk.h>

#include "../comum/protocolo.h"

typedef struct {
    GtkWidget *janela;
    GtkWidget *rot_estado;
    /* TODO: widgets e dados de cada tela */
} App;

static GtkWidget *monta_tela_principal(App *a) {
    (void)a;
    /* TODO: a tela principal do projeto (dados ficticios por enquanto) */
    GtkWidget *rot = gtk_label_new("Tela principal\n(dados fictícios)");
    gtk_label_set_justify(GTK_LABEL(rot), GTK_JUSTIFY_CENTER);
    gtk_widget_set_vexpand(rot, TRUE);
    return rot;
}

static GtkWidget *monta_tela_config(App *a) {
    (void)a;
    /* TODO: outra tela do projeto */
    GtkWidget *rot = gtk_label_new("Configuração");
    gtk_widget_set_vexpand(rot, TRUE);
    return rot;
}

static void ao_ativar(GtkApplication *app, gpointer dados) {
    App *a = dados;
    if (a->janela != NULL) {
        gtk_window_present(GTK_WINDOW(a->janela));
        return;
    }
    a->janela = gtk_application_window_new(app);
    gtk_window_set_title(GTK_WINDOW(a->janela), "Projeto");   /* TODO: nome */
    gtk_window_set_default_size(GTK_WINDOW(a->janela), 640, 480);

    GtkWidget *pilha = gtk_stack_new();
    gtk_stack_add_titled(GTK_STACK(pilha), monta_tela_principal(a), "principal", "Principal");
    gtk_stack_add_titled(GTK_STACK(pilha), monta_tela_config(a), "config", "Configuração");
    GtkWidget *troca = gtk_stack_switcher_new();
    gtk_stack_switcher_set_stack(GTK_STACK_SWITCHER(troca), GTK_STACK(pilha));
    GtkWidget *barra = gtk_header_bar_new();
    gtk_header_bar_set_title_widget(GTK_HEADER_BAR(barra), troca);
    gtk_window_set_titlebar(GTK_WINDOW(a->janela), barra);

    char caminho[108];
    caminho_socket(caminho, sizeof caminho);
    char txt[160];
    snprintf(txt, sizeof txt, "daemon: %.120s (ainda não conectado)", caminho);
    a->rot_estado = gtk_label_new(txt);
    gtk_label_set_xalign(GTK_LABEL(a->rot_estado), 0.0f);
    gtk_widget_set_margin_start(a->rot_estado, 8);
    gtk_widget_set_margin_bottom(a->rot_estado, 6);

    GtkWidget *caixa = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_box_append(GTK_BOX(caixa), pilha);
    gtk_box_append(GTK_BOX(caixa), a->rot_estado);
    gtk_window_set_child(GTK_WINDOW(a->janela), caixa);
    gtk_window_present(GTK_WINDOW(a->janela));
}

int main(int argc, char *argv[]) {
    App a = { 0 };
    /* TODO: troque o ID pelo do seu projeto (formato de nome de dominio invertido) */
    GtkApplication *app = gtk_application_new("br.edu.ifsc.psl.projeto",
                                              G_APPLICATION_DEFAULT_FLAGS);
    g_signal_connect(app, "activate", G_CALLBACK(ao_ativar), &a);
    int status = g_application_run(G_APPLICATION(app), argc, argv);
    g_object_unref(app);
    return status;
}

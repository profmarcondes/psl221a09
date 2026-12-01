/* daemon/main.c -- esqueleto do daemon do projeto
 *
 * O que ja funciona: cria o socket Unix, atende cada cliente numa thread,
 * responde PING e encerra de forma limpa com SIGTERM (systemctl stop) ou
 * Ctrl+C. Teste com:  nc -U $XDG_RUNTIME_DIR/projeto.sock
 *
 * O que falta (o projeto de voces): os comandos do PROTOCOLO.md, as threads
 * de trabalho com dados compartilhados (R2) e esperar as threads de cliente
 * no encerramento (R1).
 */
#include <errno.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#include "../comum/protocolo.h"

static volatile sig_atomic_t encerrar = 0;

static void ao_sinal(int sig) {
    (void)sig;
    encerrar = 1;                    /* so a flag: o laco principal faz o resto */
}

/* Monta a resposta (sem o '\n') para uma linha recebida. */
static void trata_comando(const char *linha, char *resp, size_t tam) {
    if (strcmp(linha, "PING") == 0)
        snprintf(resp, tam, "OK PONG");
    /* TODO: os demais comandos do PROTOCOLO.md */
    else
        snprintf(resp, tam, "ERRO %d comando desconhecido", ERRO_COMANDO_DESCONHECIDO);
}

static int envia_tudo(int fd, const char *buf, size_t n) {
    while (n > 0) {
        ssize_t w = write(fd, buf, n);
        if (w < 0) {
            if (errno == EINTR)
                continue;
            return -1;
        }
        buf += w;
        n -= (size_t)w;
    }
    return 0;
}

static void *atende_cliente(void *arg) {
    int fd = *(int *)arg;
    free(arg);
    char buf[MAX_LINHA];
    size_t usado = 0;

    for (;;) {
        ssize_t r = read(fd, buf + usado, sizeof buf - usado);
        if (r == 0)
            break;                   /* o cliente fechou */
        if (r < 0) {
            if (errno == EINTR)
                continue;
            perror("read");
            break;
        }
        usado += (size_t)r;

        /* o socket e um fluxo: processa cada linha completa do buffer */
        char *ini = buf, *fim;
        while ((fim = memchr(ini, '\n', usado - (size_t)(ini - buf))) != NULL) {
            *fim = '\0';
            if (fim > ini && fim[-1] == '\r')
                fim[-1] = '\0';      /* aceita tambem "\r\n" */
            char resp[MAX_LINHA];
            trata_comando(ini, resp, sizeof resp - 1);
            strcat(resp, "\n");
            if (envia_tudo(fd, resp, strlen(resp)) < 0)
                goto fim;
            ini = fim + 1;
        }
        usado -= (size_t)(ini - buf);
        memmove(buf, ini, usado);
        if (usado == sizeof buf) {   /* linha maior que MAX_LINHA */
            const char *e = "ERRO 2 linha longa demais\n";
            envia_tudo(fd, e, strlen(e));
            break;
        }
    }
fim:
    close(fd);
    return NULL;
}

/* Se ja existe um daemon atendendo no caminho, nao o derruba. */
static int ja_rodando(const struct sockaddr_un *end) {
    int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0)
        return 0;
    int ok = connect(fd, (const struct sockaddr *)end, sizeof *end) == 0;
    close(fd);
    return ok;
}

int main(void) {
    struct sockaddr_un end = { .sun_family = AF_UNIX };
    caminho_socket(end.sun_path, sizeof end.sun_path);

    if (ja_rodando(&end)) {
        fprintf(stderr, "projetod: ja existe um daemon em %s\n", end.sun_path);
        return 1;
    }
    unlink(end.sun_path);            /* sobra de uma execucao que caiu */

    struct sigaction sa = { .sa_handler = ao_sinal };
    sigemptyset(&sa.sa_mask);        /* sem SA_RESTART: o accept() e interrompido */
    sigaction(SIGTERM, &sa, NULL);
    sigaction(SIGINT, &sa, NULL);
    signal(SIGPIPE, SIG_IGN);        /* cliente que some vira erro no write() */

    int srv = socket(AF_UNIX, SOCK_STREAM, 0);
    if (srv < 0) {
        perror("socket");
        return 1;
    }
    if (bind(srv, (struct sockaddr *)&end, sizeof end) < 0) {
        perror("bind");
        return 1;
    }
    if (listen(srv, 8) < 0) {
        perror("listen");
        return 1;
    }
    fprintf(stderr, "projetod: escutando em %s\n", end.sun_path);

    while (!encerrar) {
        int con = accept(srv, NULL, NULL);
        if (con < 0) {
            if (errno == EINTR)
                continue;            /* sinal: o while testa a flag */
            perror("accept");
            continue;
        }
        int *arg = malloc(sizeof *arg);
        if (arg == NULL) {
            close(con);
            continue;
        }
        *arg = con;
        pthread_t t;
        if (pthread_create(&t, NULL, atende_cliente, arg) != 0) {
            fprintf(stderr, "projetod: pthread_create falhou\n");
            free(arg);
            close(con);
            continue;
        }
        pthread_detach(t);
        /* TODO (R1): guardar as threads de cliente para espera-las no fim */
    }

    fprintf(stderr, "projetod: encerrando\n");
    close(srv);
    unlink(end.sun_path);
    return 0;
}

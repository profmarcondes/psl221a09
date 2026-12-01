/* comum/protocolo.h -- definicoes compartilhadas pelo daemon e pela interface
 *
 * Tudo o que os dois lados precisam combinar fica aqui: o caminho do socket,
 * o tamanho maximo de uma linha e os codigos de erro. O formato das mensagens
 * esta descrito em PROTOCOLO.md.
 */
#ifndef PROTOCOLO_H
#define PROTOCOLO_H

#include <stdio.h>
#include <stdlib.h>

/* TODO: troque "projeto" pelo nome do seu sistema */
#define NOME_SOCKET   "projeto.sock"
#define MAX_LINHA     512          /* bytes por mensagem, contando o '\n' */

/* Codigos de erro (ERRO <codigo> <mensagem>) -- ver PROTOCOLO.md */
enum {
    ERRO_COMANDO_DESCONHECIDO = 1,
    ERRO_ARGUMENTOS = 2,
    ERRO_INTERNO = 9
};

/* Caminho do socket: $XDG_RUNTIME_DIR/NOME_SOCKET, ou /tmp/NOME_SOCKET.
 * O $XDG_RUNTIME_DIR (/run/user/<UID>) e o mesmo dentro e fora do toolbox. */
static inline void caminho_socket(char *buf, size_t tam) {
    const char *dir = getenv("XDG_RUNTIME_DIR");
    snprintf(buf, tam, "%s/%s", dir ? dir : "/tmp", NOME_SOCKET);
}

#endif

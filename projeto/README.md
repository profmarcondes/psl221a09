# Projeto (troque pelo nome do sistema)

<!-- TODO: uma frase sobre o que o sistema faz, e os integrantes do grupo. -->

**Integrantes:** Nome 1, Nome 2, Nome 3

## Estrutura

| Pasta | Conteúdo |
|---|---|
| `daemon/` | *backend* em C: threads, *socket* Unix, dados do sistema |
| `gui/` | interface GTK4 |
| `comum/` | `protocolo.h`, o que os dois lados precisam combinar |
| `systemd/` | modelo da *unit* de usuário do *daemon* |
| `PROTOCOLO.md` | as mensagens trocadas entre interface e *daemon* |

## Dependências

No Fedora Silverblue do laboratório, dentro de um toolbox:

```bash
$ toolbox enter
⬢ $ sudo dnf install -y gcc make gtk4-devel
```

No Ubuntu: `sudo apt install build-essential libgtk-4-dev`.

O *daemon* usa só a `libc` e as pthreads, porque roda **fora** do toolbox.

## Compilação

```bash
⬢ $ make
```

## Instalação e uso

```bash
⬢ $ make install                      # ~/.local/bin e ~/.config/systemd/user
```

Num terminal **fora** do toolbox (o toolbox não tem `systemd`):

```bash
$ systemctl --user daemon-reload
$ systemctl --user start projetod
$ systemctl --user status projetod
$ journalctl --user -u projetod
```

Teste rápido do protocolo:

```bash
$ nc -U $XDG_RUNTIME_DIR/projeto.sock
PING
OK PONG
```

A interface: `projeto-gui` (ou `gui/projeto-gui`).

## Código de terceiros

<!-- TODO: cite aqui exemplos, trechos e bibliotecas usados. -->

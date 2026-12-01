# Modelo de `PROTOCOLO.md` — exemplo: serviço de lembretes

> **Para os grupos.** Este é um exemplo completo de documento de protocolo
> para um sistema fictício, um *daemon* de lembretes, que não é nenhum dos
> temas do projeto. Use a mesma estrutura no `PROTOCOLO.md` do seu
> repositório, com os comandos do seu sistema. O que se avalia no
> *Checkpoint* 1 é que **qualquer pessoa consiga escrever um cliente** só
> lendo o documento.

---

## 1. Transporte

- *Socket* do domínio Unix, tipo `SOCK_STREAM`.
- Caminho: `$XDG_RUNTIME_DIR/lembretes.sock` (em geral
  `/run/user/<UID>/lembretes.sock`). Sem `XDG_RUNTIME_DIR`, usa
  `/tmp/lembretes.sock`.
- O *daemon* aceita vários clientes ao mesmo tempo; cada cliente tem a sua
  conexão e pode mandar comandos a qualquer momento.

## 2. Enquadramento

- **Uma mensagem por linha**, terminada em `\n` (um `\r\n` também é aceito).
- Texto em UTF-8; no máximo **512 bytes** por linha, contando o `\n`. Uma
  linha maior recebe `ERRO 2 linha longa demais` e a conexão é fechada.
- Os campos são separados por **um espaço**. Só o **último** campo de um
  comando pode conter espaços (o texto do lembrete).
- Comandos em maiúsculas; o *daemon* diferencia maiúsculas de minúsculas.

## 3. Respostas

Toda linha enviada pelo cliente recebe **exatamente uma resposta**, na ordem
em que os comandos chegaram:

| Forma | Significado |
|---|---|
| `OK` ou `OK <dados>` | sucesso |
| `OK <n>` seguido de `<n>` linhas `ITEM ...` | sucesso com uma lista (só no `LISTAR`) |
| `ERRO <código> <mensagem>` | falha; o código está na seção 5 |

Além das respostas, um cliente que pediu `ASSINAR` recebe **avisos** a
qualquer momento, sem ter perguntado nada:

```
AVISO <id> <texto>
```

O cliente distingue aviso de resposta pela primeira palavra da linha:
`AVISO` nunca é resposta de um comando.

## 4. Comandos

| Comando | Argumentos | Resposta de sucesso | Erros possíveis |
|---|---|---|---|
| `PING` | — | `OK PONG` | — |
| `CRIAR` | `<hh:mm> <texto>` | `OK <id>` (o número do lembrete criado) | 2, 3 |
| `LISTAR` | — | `OK <n>` e `n` linhas `ITEM <id> <hh:mm> <texto>`, em ordem de horário | — |
| `APAGAR` | `<id>` | `OK` | 2, 4 |
| `ASSINAR` | — | `OK`; a partir daí, esta conexão recebe `AVISO` na hora de cada lembrete | — |
| `SAIR` | — | `OK`, e o *daemon* fecha a conexão | — |

## 5. Códigos de erro

| Código | Significado | Exemplo |
|---|---|---|
| 1 | comando desconhecido | `ERRO 1 comando desconhecido` |
| 2 | argumentos inválidos (faltando, a mais, formato errado) | `ERRO 2 uso: CRIAR <hh:mm> <texto>` |
| 3 | limite atingido (no máximo 100 lembretes) | `ERRO 3 limite de 100 lembretes` |
| 4 | lembrete inexistente | `ERRO 4 lembrete 17 nao existe` |
| 9 | erro interno do *daemon* | `ERRO 9 falha ao gravar o arquivo` |

## 6. Exemplo de sessão

Com o *daemon* rodando, num terminal. Para ler melhor, `>` marca o que o
cliente digitou e o texto entre parênteses é um comentário; nenhum dos dois
aparece no `nc`.

```
$ nc -U $XDG_RUNTIME_DIR/lembretes.sock
> PING
OK PONG
> CRIAR 14:30 reunião do projeto
OK 1
> CRIAR 9h aula
ERRO 2 uso: CRIAR <hh:mm> <texto>
> CRIAR 16:00 entregar o checkpoint
OK 2
> LISTAR
OK 2
ITEM 1 14:30 reunião do projeto
ITEM 2 16:00 entregar o checkpoint
> APAGAR 7
ERRO 4 lembrete 7 nao existe
> ASSINAR
OK
AVISO 1 reunião do projeto          (chega às 14:30, sem pergunta)
> SAIR
OK
```

## 7. Vários clientes

- Os lembretes são **os mesmos para todos os clientes**: um lembrete criado
  por um cliente aparece no `LISTAR` de outro.
- Os números (`id`) nunca se repetem, mesmo depois de um `APAGAR`.
- Cada conexão que fez `ASSINAR` recebe o seu próprio `AVISO`. Se um cliente
  assinante desconecta, os outros não são afetados.

## 8. Decisões e limites

- Os horários são do dia corrente; um lembrete cujo horário já passou é
  avisado na hora em que é criado.
- O *daemon* não guarda nada entre execuções (*TODO* de uma versão futura:
  gravar em `~/.local/share/lembretes/`).

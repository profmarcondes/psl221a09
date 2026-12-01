# Protocolo (troque pelo nome do sistema)

<!-- Preencha cada seção. O modelo completo, com um exemplo, está no
     material da Aula 16 (projeto_modelo_protocolo.md). -->

## 1. Transporte

<!-- Tipo de socket e caminho. -->

## 2. Enquadramento

<!-- Como uma mensagem começa e termina; codificação; tamanho máximo;
     como os campos são separados. -->

## 3. Respostas

<!-- Formato de sucesso e de erro; respostas com várias linhas; avisos
     que o daemon envia sem ter sido perguntado, se houver. -->

## 4. Comandos

| Comando | Argumentos | Resposta de sucesso | Erros possíveis |
|---|---|---|---|
| `PING` | — | `OK PONG` | — |

## 5. Códigos de erro

| Código | Significado |
|---|---|
| 1 | comando desconhecido |
| 2 | argumentos inválidos |
| 9 | erro interno do daemon |

## 6. Exemplo de sessão

```
$ nc -U $XDG_RUNTIME_DIR/projeto.sock
PING
OK PONG
```

## 7. Vários clientes

<!-- O que cada cliente vê quando há mais de um conectado. -->

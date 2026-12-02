#include "cli.h"
#include "bench.h"
#include "hamiltoniano.h"

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PREFIXO_REPR "--repr="
#define PREFIXO_DATASET "--dataset="
#define PREFIXO_LIMIT "--limit="
#define PREFIXO_MOSTRAR_CICLOS "--mostrar-ciclos="

void cli_opcoes_padrao(Opcoes *op) {
    op->repr = REPR_LISTA;
    op->dataset = DATASET_PADRAO;
    op->limite = 0;
    op->mostrar_ciclos = 0;
    op->pedir_ajuda = 0;
    op->algoritmo = ALGO_TODOS;
    op->contas = NULL;
    op->max_estados = HAM_MAX_ESTADOS_PADRAO;
    op->log_fase2 = BENCH_LOG_FASE2;
}

/* Converte o texto de --limit em inteiro positivo. Só aceita dígitos
 * (rejeita vazio, sinal, espaços, "5x", zero e overflow). */
static int interpretar_limite(const char *texto, int *limite_out) {
    if (!isdigit((unsigned char)texto[0])) {
        return 0;
    }
    char *fim = NULL;
    errno = 0;
    long v = strtol(texto, &fim, 10);
    if (errno != 0 || *fim != '\0' || v <= 0 || v > INT_MAX) {
        return 0;
    }
    *limite_out = (int)v;
    return 1;
}

/* Converte o texto de --mostrar-ciclos: "todos" ou inteiro >= 0 (só
 * dígitos; rejeita vazio, sinal, "5x" e overflow). */
static int interpretar_mostrar_ciclos(const char *texto, int *n_out) {
    if (strcmp(texto, "todos") == 0) {
        *n_out = MOSTRAR_CICLOS_TODOS;
        return 1;
    }
    if (!isdigit((unsigned char)texto[0])) {
        return 0;
    }
    char *fim = NULL;
    errno = 0;
    long v = strtol(texto, &fim, 10);
    if (errno != 0 || *fim != '\0' || v < 0 || v > INT_MAX) {
        return 0;
    }
    *n_out = (int)v;
    return 1;
}

int cli_interpretar(int argc, char **argv, Opcoes *op) {
    for (int i = 1; i < argc; i++) {
        const char *arg = argv[i];

        if (strncmp(arg, PREFIXO_REPR, strlen(PREFIXO_REPR)) == 0) {
            const char *valor = arg + strlen(PREFIXO_REPR);
            if (!rep_tipo_de_texto(valor, &op->repr)) {
                fprintf(stderr, "Erro: valor inválido para --repr: '%s' "
                                "(use 'lista' ou 'matriz').\n", valor);
                return 0;
            }
        } else if (strncmp(arg, PREFIXO_DATASET, strlen(PREFIXO_DATASET)) == 0) {
            op->dataset = arg + strlen(PREFIXO_DATASET);
            if (op->dataset[0] == '\0') {
                fprintf(stderr, "Erro: --dataset exige um caminho.\n");
                return 0;
            }
        } else if (strncmp(arg, PREFIXO_LIMIT, strlen(PREFIXO_LIMIT)) == 0) {
            const char *valor = arg + strlen(PREFIXO_LIMIT);
            if (!interpretar_limite(valor, &op->limite)) {
                fprintf(stderr, "Erro: valor inválido para --limit: '%s' "
                                "(use um inteiro positivo).\n", valor);
                return 0;
            }
        } else if (strncmp(arg, PREFIXO_MOSTRAR_CICLOS, strlen(PREFIXO_MOSTRAR_CICLOS)) == 0) {
            const char *valor = arg + strlen(PREFIXO_MOSTRAR_CICLOS);
            if (!interpretar_mostrar_ciclos(valor, &op->mostrar_ciclos)) {
                fprintf(stderr, "Erro: valor inválido para --mostrar-ciclos: '%s' "
                                "(use um inteiro >= 0 ou 'todos').\n", valor);
                return 0;
            }
        } else if (strncmp(arg, "--algoritmo=", 12) == 0) {
            const char *valor = arg + 12;
            if (strcmp(valor, "todos") == 0) op->algoritmo = ALGO_TODOS;
            else if (strcmp(valor, "bellman-ford") == 0) op->algoritmo = ALGO_BELLMAN_FORD;
            else if (strcmp(valor, "hamiltoniano") == 0) op->algoritmo = ALGO_HAMILTONIANO;
            else {
                fprintf(stderr, "Erro: --algoritmo exige todos, bellman-ford ou hamiltoniano.\n");
                return 0;
            }
        } else if (strncmp(arg, "--contas=", 9) == 0) {
            op->contas = arg + 9;
            if (*op->contas == '\0') {
                fprintf(stderr, "Erro: --contas exige um arquivo.\n");
                return 0;
            }
        } else if (strncmp(arg, "--log-fase2=", 12) == 0) {
            op->log_fase2 = arg + 12;
            if (*op->log_fase2 == '\0') {
                fprintf(stderr, "Erro: --log-fase2 exige um caminho.\n");
                return 0;
            }
        } else if (strncmp(arg, "--max-estados=", 14) == 0) {
            const char *valor = arg + 14;
            uint64_t v = 0;
            if (*valor == '\0') {
                fprintf(stderr, "Erro: --max-estados exige um inteiro sem sinal.\n");
                return 0;
            }
            for (const char *p = valor; *p; p++) {
                if (*p < '0' || *p > '9' || v > (UINT64_MAX - (unsigned)(*p - '0')) / 10) {
                    fprintf(stderr, "Erro: --max-estados inválido.\n");
                    return 0;
                }
                v = v * 10 + (unsigned)(*p - '0');
            }
            op->max_estados = v;
        } else if (strcmp(arg, "--help") == 0 || strcmp(arg, "-h") == 0) {
            op->pedir_ajuda = 1;
        } else {
            fprintf(stderr, "Erro: opção desconhecida: '%s'.\n", arg);
            return 0;
        }
    }
    if (!op->pedir_ajuda && op->algoritmo == ALGO_HAMILTONIANO && op->contas == NULL) {
        fprintf(stderr, "Erro: --algoritmo=hamiltoniano exige --contas=ARQUIVO.\n");
        return 0;
    }
    return 1;
}

void cli_imprimir_uso(const char *nome_programa) {
    printf("Uso: %s [opções]\n\n", nome_programa);
    printf("Opções:\n");
    printf("  --repr=lista|matriz   representação do grafo (padrão: lista)\n");
    printf("  --dataset=CAMINHO     CSV de transações (padrão: %s)\n", DATASET_PADRAO);
    printf("  --limit=N             subgrafo induzido pelos N primeiros vértices\n"
           "                        (ordem de primeira aparição no CSV; padrão:\n"
           "                        grafo completo)\n");
    printf("  --mostrar-ciclos=N    imprime o caminho (sequência de contas) dos N\n"
           "                        primeiros ciclos encontrados; ciclos com\n"
           "                        transação Is Laundering=1 são marcados como\n"
           "                        [SUSPEITO] (padrão: 0, não imprime caminhos)\n");
    printf("  --mostrar-ciclos=todos\n"
           "                        imprime o caminho de todos os ciclos\n");
    printf("  -h, --help            mostra esta ajuda\n");
    printf("  --algoritmo=todos|bellman-ford|hamiltoniano (padrão: todos)\n");
    printf("  --contas=ARQUIVO      um banco:conta por linha; ativa o Hamiltoniano\n");
    printf("  --max-estados=N       orçamento Hamiltoniano (padrão: 1000000; 0: ilimitado)\n");
    printf("  --log-fase2=CAMINHO   CSV detalhado (padrão: %s)\n", BENCH_LOG_FASE2);
}

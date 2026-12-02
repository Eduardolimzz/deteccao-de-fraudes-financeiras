#ifndef CLI_H
#define CLI_H

#include "representacao.h"
#include <stdint.h>

#define DATASET_PADRAO "data/dataset.csv"
#define MOSTRAR_CICLOS_TODOS (-1)

typedef enum { ALGO_TODOS, ALGO_BELLMAN_FORD, ALGO_HAMILTONIANO } Algoritmo;

/* Opções de linha de comando do programa. */
typedef struct {
    TipoRepr repr;       /* --repr=lista | --repr=matriz (padrão: lista) */
    const char *dataset; /* --dataset=CAMINHO (padrão: data/dataset.csv) */
    int limite;          /* --limit=N: subgrafo com os N primeiros vértices
                            (0 = grafo completo, o padrão) */
    int mostrar_ciclos;  /* --mostrar-ciclos=N|todos: imprime o caminho dos N
                            primeiros ciclos (0 = nenhum, o padrão;
                            MOSTRAR_CICLOS_TODOS = todos) */
    int pedir_ajuda;     /* --help */
    Algoritmo algoritmo;
    const char *contas;  /* --contas=ARQUIVO: seleção explícita banco:conta */
    uint64_t max_estados; /* --max-estados=N (0 = sem limite) */
    const char *log_fase2;
} Opcoes;

/* Preenche *op com os valores padrão. */
void cli_opcoes_padrao(Opcoes *op);

/* Interpreta argv. Retorna 1 se tudo ok, 0 se alguma opção for inválida
 * (a mensagem de erro já é impressa em stderr). */
int cli_interpretar(int argc, char **argv, Opcoes *op);

void cli_imprimir_uso(const char *nome_programa);

#endif

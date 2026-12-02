#ifndef HAMILTONIANO_H
#define HAMILTONIANO_H

#include "representacao.h"
#include <stdint.h>

#define HAM_MAX_CONTAS 64
#define HAM_MAX_ESTADOS_PADRAO UINT64_C(1000000)

typedef enum {
    HAM_ENCONTRADO,
    HAM_INEXISTENTE,
    HAM_INTERROMPIDO
} StatusHamiltoniano;

typedef struct {
    StatusHamiltoniano status;
    int *caminho;             /* índices no grafo original; só válido se encontrado */
    int comprimento;
    uint64_t estados_visitados; /* prefixos não vazios admitidos na busca */
} ResultadoHamiltoniano;

/* Caminho dirigido no subgrafo INDUZIDO pelas contas selecionadas. Não usa
 * intermediários externos nem exige retorno à origem. Tenta todos os inícios
 * e candidatos na ordem da seleção, independentemente da representação.
 * Backtracking exato com pilha no heap; crescimento fatorial no pior caso.
 * max_estados=0 remove o limite de trabalho. NULL indica argumento inválido
 * (incluindo repetição/índice fora do grafo ou n fora de 1..64) ou falta de
 * memória, nunca inexistência de caminho. Não lê rótulos de avaliação. */
ResultadoHamiltoniano *hamiltoniano_executar(const RepGrafo *g, const int *contas,
                                             int n, uint64_t max_estados);
const char *hamiltoniano_status_texto(StatusHamiltoniano status);
void hamiltoniano_liberar(ResultadoHamiltoniano *res);

#endif

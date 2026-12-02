#ifndef SELECAO_CONTAS_H
#define SELECAO_CONTAS_H

#include "hamiltoniano.h"
#include "label_map.h"
#include <stddef.h>

typedef struct {
    int indices[HAM_MAX_CONTAS];
    int quantidade;
} SelecaoContas;

/* Um banco:conta por linha, linhas vazias e comentários iniciados por #
 * são ignorados. Valida existência no subgrafo carregado e unicidade.
 * Retorna 1 se ok; 0 com diagnóstico em erro. Não modifica o LabelMap. */
int selecao_contas_ler(const char *arquivo, const LabelMap *rotulos, int n_vertices,
                       SelecaoContas *saida, char *erro, size_t tamanho_erro);

#endif

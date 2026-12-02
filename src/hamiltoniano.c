#include "hamiltoniano.h"
#include "mem_track.h"

ResultadoHamiltoniano *hamiltoniano_executar(const RepGrafo *g, const int *contas,
                                             int n, uint64_t max_estados) {
    if (g == NULL || contas == NULL || n < 1 || n > HAM_MAX_CONTAS) return NULL;
    for (int i = 0; i < n; i++) {
        if (contas[i] < 0 || contas[i] >= rep_num_vertices(g)) return NULL;
        for (int j = 0; j < i; j++) {
            if (contas[i] == contas[j]) return NULL;
        }
    }

    ResultadoHamiltoniano *res = mem_calloc(1, sizeof(*res));
    if (res == NULL) return NULL;
    res->status = HAM_INEXISTENTE;
    res->caminho = mem_malloc((size_t)n * sizeof(int));
    int *pilha = mem_malloc((size_t)n * sizeof(int));
    int *proximo = mem_calloc((size_t)n, sizeof(int));
    unsigned char *usado = mem_calloc((size_t)n, sizeof(unsigned char));
    unsigned char *adj = mem_calloc((size_t)n * (size_t)n, sizeof(unsigned char));
    if (res->caminho == NULL || pilha == NULL || proximo == NULL ||
        usado == NULL || adj == NULL) {
        hamiltoniano_liberar(res);
        res = NULL;
        goto liberar;
    }

    /* Consulta cada par uma vez. Paralelas e laços não duplicam candidatos.
     * O custo da extração depende da representação; a busca usa adj em O(1). */
    for (int i = 0; i < n; i++) {
        for (int j = 0; j < n; j++) {
            adj[i * n + j] = (unsigned char)rep_existe_aresta(g, contas[i], contas[j]);
        }
    }

    int profundidade = 0;
    while (profundidade >= 0) {
        if (proximo[profundidade] == n) {
            profundidade--;
            if (profundidade >= 0) usado[pilha[profundidade]] = 0;
            continue;
        }
        int candidato = proximo[profundidade]++;
        if (usado[candidato] ||
            (profundidade > 0 && !adj[pilha[profundidade - 1] * n + candidato])) {
            continue;
        }
        /* Só interrompe se houver outro prefixo válido a explorar. Assim,
         * esgotar exatamente o orçamento ainda pode provar inexistência. */
        if ((max_estados > 0 && res->estados_visitados >= max_estados) ||
            res->estados_visitados == UINT64_MAX) {
            res->status = HAM_INTERROMPIDO;
            break;
        }
        res->estados_visitados++;
        pilha[profundidade] = candidato;
        usado[candidato] = 1;
        if (profundidade + 1 == n) {
            res->status = HAM_ENCONTRADO;
            res->comprimento = n;
            for (int i = 0; i < n; i++) res->caminho[i] = contas[pilha[i]];
            break;
        }
        proximo[++profundidade] = 0;
    }

liberar:
    mem_free(pilha);
    mem_free(proximo);
    mem_free(usado);
    mem_free(adj);
    return res;
}

const char *hamiltoniano_status_texto(StatusHamiltoniano status) {
    switch (status) {
        case HAM_ENCONTRADO: return "encontrado";
        case HAM_INEXISTENTE: return "inexistente";
        case HAM_INTERROMPIDO: return "interrompido";
    }
    return "erro";
}

void hamiltoniano_liberar(ResultadoHamiltoniano *res) {
    if (res == NULL) return;
    mem_free(res->caminho);
    mem_free(res);
}

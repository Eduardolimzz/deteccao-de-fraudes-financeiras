#include "hamiltoniano.h"
#include "mem_track.h"

#include <assert.h>
#include <stdio.h>

static void verificar(const RepGrafo *g, const int *contas, int n,
                      const ResultadoHamiltoniano *r) {
    assert(r != NULL);
    if (r->status != HAM_ENCONTRADO) {
        assert(r->comprimento == 0);
        return;
    }
    assert(r->comprimento == n);
    for (int i = 0; i < n; i++) {
        int vezes = 0;
        for (int j = 0; j < n; j++) vezes += r->caminho[j] == contas[i];
        assert(vezes == 1);
        if (i > 0) assert(rep_existe_aresta(g, r->caminho[i - 1], r->caminho[i]));
    }
}

static void casos(TipoRepr tipo) {
    RepGrafo *g = rep_criar(tipo, 4);
    assert(g);
    assert(rep_inserir_aresta(g, 2, 0, 1.0));
    assert(rep_inserir_aresta(g, 0, 1, 1.0));
    assert(rep_inserir_aresta(g, 0, 1, 2.0)); /* paralela */
    assert(rep_inserir_aresta(g, 0, 0, 0.0)); /* laço */
    int contas[] = {0, 1, 2};
    ResultadoHamiltoniano *r = hamiltoniano_executar(g, contas, 3, 0);
    verificar(g, contas, 3, r);
    assert(r->status == HAM_ENCONTRADO);
    assert(r->caminho[0] == 2 && r->caminho[1] == 0 && r->caminho[2] == 1);
    hamiltoniano_liberar(r);

    /* 2 -> 0 -> 1 existe, mas 0 não pode ser usado como intermediário externo. */
    int sem_intermediario[] = {2, 1};
    r = hamiltoniano_executar(g, sem_intermediario, 2, 2);
    verificar(g, sem_intermediario, 2, r);
    assert(r->status == HAM_INEXISTENTE && r->estados_visitados == 2);
    hamiltoniano_liberar(r);
    r = hamiltoniano_executar(g, sem_intermediario, 2, 1);
    assert(r && r->status == HAM_INTERROMPIDO && r->estados_visitados == 1);
    hamiltoniano_liberar(r);

    int isolada[] = {3};
    r = hamiltoniano_executar(g, isolada, 1, 1);
    verificar(g, isolada, 1, r);
    assert(r->status == HAM_ENCONTRADO && r->estados_visitados == 1);
    hamiltoniano_liberar(r);
    int direcao[] = {1, 0};
    r = hamiltoniano_executar(g, direcao, 2, 0);
    verificar(g, direcao, 2, r);
    assert(r->status == HAM_ENCONTRADO && r->caminho[0] == 0);
    hamiltoniano_liberar(r);

    int repetidas[] = {0, 0}, fora[] = {4}, negativo[] = {-1};
    assert(hamiltoniano_executar(g, repetidas, 2, 0) == NULL);
    assert(hamiltoniano_executar(g, fora, 1, 0) == NULL);
    assert(hamiltoniano_executar(g, negativo, 1, 0) == NULL);
    assert(hamiltoniano_executar(g, contas, 0, 0) == NULL);
    assert(hamiltoniano_executar(g, contas, HAM_MAX_CONTAS + 1, 0) == NULL);
    assert(hamiltoniano_executar(g, NULL, 1, 0) == NULL);
    assert(hamiltoniano_executar(NULL, contas, 1, 0) == NULL);
    rep_liberar(g);
}

/* Oráculo: enumera as 24 permutações completas, só então verifica arestas.
 * Compara todos os 4096 grafos dirigidos simples de quatro vértices. */
static int oraculo(const RepGrafo *g) {
    for (int a = 0; a < 4; a++)
        for (int b = 0; b < 4; b++)
            for (int c = 0; c < 4; c++)
                for (int d = 0; d < 4; d++) {
                    if (a == b || a == c || a == d || b == c || b == d || c == d) continue;
                    if (rep_existe_aresta(g, a, b) && rep_existe_aresta(g, b, c) &&
                        rep_existe_aresta(g, c, d)) return 1;
                }
    return 0;
}

static void exaustivo(void) {
    int contas[] = {3, 1, 0, 2};
    for (unsigned mascara = 0; mascara < (1u << 12); mascara++) {
        uint64_t estados_lista = 0;
        for (int tipo = REPR_LISTA; tipo <= REPR_MATRIZ; tipo++) {
            RepGrafo *g = rep_criar((TipoRepr)tipo, 4);
            assert(g);
            unsigned bit = 0;
            for (int u = 0; u < 4; u++) {
                for (int v = 0; v < 4; v++) {
                    if (u == v) continue;
                    if (mascara & (1u << bit)) assert(rep_inserir_aresta(g, u, v, 0.0));
                    bit++;
                }
            }
            ResultadoHamiltoniano *r = hamiltoniano_executar(g, contas, 4, 0);
            verificar(g, contas, 4, r);
            assert((r->status == HAM_ENCONTRADO) == oraculo(g));
            if (tipo == REPR_LISTA) estados_lista = r->estados_visitados;
            else assert(estados_lista == r->estados_visitados);
            hamiltoniano_liberar(r);
            rep_liberar(g);
        }
    }
}

int main(void) {
    size_t base = mem_bytes_atuais();
    casos(REPR_LISTA);
    casos(REPR_MATRIZ);
    exaustivo();
    for (int tipo = REPR_LISTA; tipo <= REPR_MATRIZ; tipo++) {
        RepGrafo *g = rep_criar((TipoRepr)tipo, HAM_MAX_CONTAS);
        assert(g);
        int contas[HAM_MAX_CONTAS];
        for (int i = 0; i < HAM_MAX_CONTAS; i++) {
            contas[i] = i;
            if (i > 0) assert(rep_inserir_aresta(g, i - 1, i, 0.0));
        }
        ResultadoHamiltoniano *r = hamiltoniano_executar(g, contas, HAM_MAX_CONTAS, HAM_MAX_CONTAS);
        verificar(g, contas, HAM_MAX_CONTAS, r);
        assert(r->status == HAM_ENCONTRADO && r->estados_visitados == HAM_MAX_CONTAS);
        hamiltoniano_liberar(r);
        rep_liberar(g);
    }
    hamiltoniano_liberar(NULL);
    assert(mem_bytes_atuais() == base);
    puts("Hamiltoniano validado nas duas representações, inclusive 4096 grafos exaustivos!");
    return 0;
}

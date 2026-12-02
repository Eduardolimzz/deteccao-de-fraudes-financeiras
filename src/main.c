#include <stdio.h>
#include <inttypes.h>

#include "bellman_ford.h"
#include "bench.h"
#include "carregador.h"
#include "cli.h"
#include "deteccao_ciclos.h"
#include "mem_track.h"
#include "hamiltoniano.h"
#include "selecao_contas.h"
#include "validacao_lavagem.h"

#define PROJECT_NAME "Detecção de Fraudes Financeiras em Grafos"
#define PROJECT_VERSION "0.7.0"

/* Imprime o caminho do ciclo fechando de volta no primeiro vértice:
 * "A -> B -> C -> A" (auto-laço: "A -> A"). Sem quebra de linha. */
static void imprimir_caminho_ciclo(const Ciclo *c) {
    for (int k = 0; k < c->comprimento; k++) {
        printf("%s -> ", c->rotulos[k]);
    }
    printf("%s", c->rotulos[0]);
}

/* Etapa 5: detecta ciclos no grafo carregado e cruza cada um com a coluna
 * "Is Laundering" do CSV de origem (validação semântica, não só
 * estrutural). Não aborta em caso de erro: a detecção de ciclos é um
 * extra sobre a carga, que já foi validada. */
static void executar_deteccao_ciclos(const GrafoCarregado *carga, TipoRepr repr,
                                     const char *caminho_csv, int mostrar_ciclos) {
    Cronometro cron;
    bench_cronometro_iniciar(&cron);

    ResultadoCiclos *ciclos = deteccao_ciclos_executar(carga->grafo, carga->rotulos);
    double tempo_ms = bench_cronometro_ms(&cron);

    if (ciclos == NULL) {
        fprintf(stderr, "Erro: falta de memória ao detectar ciclos.\n");
        return;
    }

    printf("\nDetecção de ciclos (DFS iterativo, 3 cores)\n");
    printf("  Ciclos encontrados: %d\n", ciclos->n_ciclos);

    /* Histograma do comprimento dos ciclos, em vez de uma linha por ciclo
     * (o dataset real pode ter milhares de ciclos triviais/auto-laços). */
    int maior_comprimento = 0;
    for (int i = 0; i < ciclos->n_ciclos; i++) {
        if (ciclos->itens[i].comprimento > maior_comprimento) {
            maior_comprimento = ciclos->itens[i].comprimento;
        }
    }
    int *histograma = (maior_comprimento > 0)
                           ? mem_calloc((size_t)maior_comprimento + 1, sizeof(int))
                           : NULL;

    ConjuntoLavagem *lavagem = validacao_lavagem_carregar(caminho_csv);
    int n_suspeitos = 0;

    for (int i = 0; i < ciclos->n_ciclos; i++) {
        const Ciclo *c = &ciclos->itens[i];
        if (histograma != NULL) {
            histograma[c->comprimento]++;
        }
        if (lavagem != NULL && validacao_lavagem_ciclo_suspeito(lavagem, c)) {
            n_suspeitos++;
            printf("  Ciclo suspeito (comprimento %d): ", c->comprimento);
            imprimir_caminho_ciclo(c);
            printf("\n");
        }
    }

    if (histograma != NULL) {
        printf("  Distribuição por comprimento:\n");
        for (int len = 1; len <= maior_comprimento; len++) {
            if (histograma[len] > 0) {
                printf("    comprimento %d: %d ciclo(s)\n", len, histograma[len]);
            }
        }
    }
    mem_free(histograma);

    /* --mostrar-ciclos=N|todos: caminho dos N primeiros ciclos, na ordem
     * em que a DFS os encontrou. Com 0 (padrão) nada é impresso aqui. */
    int n_mostrar = (mostrar_ciclos == MOSTRAR_CICLOS_TODOS || mostrar_ciclos > ciclos->n_ciclos)
                        ? ciclos->n_ciclos
                        : mostrar_ciclos;
    if (n_mostrar > 0) {
        printf("  Caminhos dos ciclos (%d de %d):\n", n_mostrar, ciclos->n_ciclos);
        for (int i = 0; i < n_mostrar; i++) {
            const Ciclo *c = &ciclos->itens[i];
            printf("    Ciclo %d (comprimento %d): ", i + 1, c->comprimento);
            imprimir_caminho_ciclo(c);
            if (lavagem != NULL && validacao_lavagem_ciclo_suspeito(lavagem, c)) {
                printf(" [SUSPEITO - contem transacao marcada como lavagem]");
            }
            printf("\n");
        }
    }

    if (lavagem == NULL) {
        printf("  Aviso: não foi possível cruzar com Is Laundering (%s).\n", caminho_csv);
    } else {
        printf("  Transações marcadas Is Laundering=1 no CSV: %d\n",
               validacao_lavagem_tamanho(lavagem));
        if (ciclos->n_ciclos > 0) {
            printf("  Ciclos com ao menos uma transação suspeita: %d de %d\n",
                   n_suspeitos, ciclos->n_ciclos);
        }
    }

    bench_registrar_log("deteccao_ciclos", rep_tipo_nome(repr), carga->n_vertices,
                        carga->n_arestas, tempo_ms);

    validacao_lavagem_liberar(lavagem);
    deteccao_ciclos_liberar(ciclos);
}

/* Acima deste tamanho a matriz de estados não é criada (cada célula usa
 * 9 bytes; o dataset completo exigiria ~9,6 GB). */
#define BF_LIMITE_BYTES_MATRIZ ((size_t)2 << 30)

/* Etapa 6 (Fase II): Bellman-Ford sobre o grafo de estados, na representação
 * escolhida em --repr. Retorna erro operacional com código 1. */
static int executar_bellman_ford(const GrafoCarregado *carga, const Opcoes *op) {
    TipoRepr repr = op->repr;
    int n = carga->n_vertices_estado;
    int m = carga->n_arestas_bf;

    if (n <= 0 || m <= 0) {
        printf("\nBellman-Ford: nenhuma transação com valores válidos para ponderar.\n");
        return 0;
    }

    size_t bytes_matriz = (size_t)n * (size_t)n * (sizeof(double) + sizeof(unsigned char));
    if (repr == REPR_MATRIZ && bytes_matriz > BF_LIMITE_BYTES_MATRIZ) {
        printf("\nBellman-Ford: pulado. A matriz de %d estados exigiria %.1f GB; "
               "use --repr=lista ou --limit=N para reduzir as contas.\n",
               n, (double)bytes_matriz / (1024.0 * 1024.0 * 1024.0));
        return 1;
    }

    size_t antes_grafo = mem_bytes_atuais();
    RepGrafo *grafo = bellman_ford_construir_grafo(repr, n, carga->arestas_bf, m);
    if (grafo == NULL) {
        fprintf(stderr, "Erro: não foi possível montar o grafo de estados (%s).\n",
                rep_tipo_nome(repr));
        return 1;
    }

    size_t bytes_grafo = mem_bytes_atuais() - antes_grafo;
    MedicaoAlgoritmo medicao;
    bench_medicao_iniciar(&medicao);
    ResultadoBellmanFord *res =
        bellman_ford_executar_rep(grafo, carga->rotulos_estado, BF_TOLERANCIA_PADRAO);
    bench_medicao_finalizar(&medicao);

    if (res == NULL) {
        fprintf(stderr, "Erro: falta de memória ao executar Bellman-Ford.\n");
        rep_liberar(grafo);
        return 1;
    }

    bellman_ford_anotar_transacoes(res, carga->arestas_bf, m);
    bellman_ford_imprimir_resultado(res, n, m);
    printf("  Tempo de execução: %.6f ms\n", medicao.tempo_ms);

    printf("  Pico medido (mem_*): %zu bytes; auxiliares: %zu bytes\n",
           medicao.bytes_pico, medicao.bytes_auxiliares);
    if (op->algoritmo == ALGO_TODOS) {
        bench_registrar_log("bellman_ford", rep_tipo_nome(repr), n, m, medicao.tempo_ms);
    }
    int ok = bench_registrar_fase2(op->log_fase2, "bellman_ford", rep_tipo_nome(repr),
                                   n, m, carga->n_vertices, bytes_grafo, &medicao, 0,
                                   res->iteracoes,
                                   res->possui_ciclo_negativo ? "ciclo_negativo" : "sem_ciclo_negativo");

    bellman_ford_liberar(res);
    rep_liberar(grafo);
    return ok ? 0 : 1;
}

/* Código de saída 2 indica busca interrompida, 1 indica erro operacional. */
static int executar_hamiltoniano(const GrafoCarregado *carga, const Opcoes *op,
                                 const SelecaoContas *selecao) {
    MedicaoAlgoritmo medicao;
    bench_medicao_iniciar(&medicao);
    ResultadoHamiltoniano *res = hamiltoniano_executar(carga->grafo, selecao->indices,
                                                      selecao->quantidade, op->max_estados);
    bench_medicao_finalizar(&medicao);
    if (res == NULL) {
        fprintf(stderr, "Erro ao executar a busca Hamiltoniana.\n");
        return 1;
    }
    printf("\nCaminho Hamiltoniano (backtracking exato, %d contas selecionadas)\n",
           selecao->quantidade);
    printf("  Crescimento fatorial no pior caso; use grupos pequenos.\n");
    printf("  Resultado: %s\n", hamiltoniano_status_texto(res->status));
    if (res->status == HAM_ENCONTRADO) {
        printf("  Caminho: ");
        for (int i = 0; i < res->comprimento; i++) {
            printf("%s%s", i ? " -> " : "",
                   label_map_obter_rotulo(carga->rotulos, res->caminho[i]));
        }
        printf("\n");
    } else if (res->status == HAM_INEXISTENTE) {
        printf("  Não existe caminho Hamiltoniano para o conjunto (busca exaurida).\n");
    } else {
        printf("  Busca interrompida pelo orçamento; existência permanece indeterminada.\n");
    }
    printf("  Estados visitados: %" PRIu64 " (orçamento: %" PRIu64 "; 0 = ilimitado)\n",
           res->estados_visitados, op->max_estados);
    printf("  Tempo de execução: %.6f ms\n", medicao.tempo_ms);
    printf("  Pico medido (mem_*): %zu bytes; auxiliares: %zu bytes\n",
           medicao.bytes_pico, medicao.bytes_auxiliares);
    if (op->algoritmo == ALGO_TODOS) {
        bench_registrar_log("hamiltoniano", rep_tipo_nome(op->repr), carga->n_vertices,
                            carga->n_arestas, medicao.tempo_ms);
    }
    int ok = bench_registrar_fase2(op->log_fase2, "hamiltoniano", rep_tipo_nome(op->repr),
                                   carga->n_vertices, carga->n_arestas, selecao->quantidade,
                                   carga->bytes_grafo, &medicao, res->estados_visitados,
                                   0, hamiltoniano_status_texto(res->status));
    int codigo = ok ? (res->status == HAM_INTERROMPIDO ? 2 : 0) : 1;
    hamiltoniano_liberar(res);
    return codigo;
}

int main(int argc, char **argv) {
    Opcoes op;
    cli_opcoes_padrao(&op);

    if (!cli_interpretar(argc, argv, &op)) {
        cli_imprimir_uso(argv[0]);
        return 1;
    }
    if (op.pedir_ajuda) {
        cli_imprimir_uso(argv[0]);
        return 0;
    }

    printf("%s\n", PROJECT_NAME);
    printf("Versão: %s\n", PROJECT_VERSION);
    printf("Dataset: %s\n", op.dataset);
    if (op.limite > 0) {
        printf("Limite: %d vértices\n", op.limite);
    }

    GrafoCarregado carga;
    StatusCarga status = carregador_carregar(op.dataset, op.repr, op.limite, &carga);
    if (status != CARGA_OK) {
        fprintf(stderr, "Erro ao carregar '%s': %s.\n", op.dataset,
                carregador_status_texto(status));
        carregador_liberar(&carga);
        return 1;
    }

    carregador_imprimir_sumario(&carga, op.repr);

    SelecaoContas selecao = {0};
    if (op.contas != NULL) {
        char erro[512];
        if (!selecao_contas_ler(op.contas, carga.rotulos, carga.n_vertices,
                                &selecao, erro, sizeof(erro))) {
            fprintf(stderr, "Erro na seleção de contas: %s.\n", erro);
            carregador_liberar(&carga);
            return 1;
        }
    }

    if (op.algoritmo == ALGO_TODOS) {
        bench_registrar_log("carga_csv", rep_tipo_nome(op.repr), carga.n_vertices,
                            carga.n_arestas, carga.tempo_ms);
        executar_deteccao_ciclos(&carga, op.repr, op.dataset, op.mostrar_ciclos);
    }
    int codigo = 0;
    if (op.algoritmo != ALGO_HAMILTONIANO) codigo = executar_bellman_ford(&carga, &op);
    if (op.algoritmo != ALGO_BELLMAN_FORD && op.contas != NULL) {
        int codigo_ham = executar_hamiltoniano(&carga, &op, &selecao);
        if (codigo == 0) codigo = codigo_ham;
    }

    carregador_liberar(&carga);
    return codigo;
}

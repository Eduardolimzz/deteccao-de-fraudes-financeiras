#include "selecao_contas.h"
#include "mem_track.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

#define ARQUIVO "build/contas_teste.txt"

static void testar(const LabelMap *mapa, const char *texto, size_t tamanho, int nv, int esperado) {
    FILE *f = fopen(ARQUIVO, "wb");
    assert(f);
    assert(fwrite(texto, 1, tamanho, f) == tamanho);
    assert(fclose(f) == 0);
    SelecaoContas s;
    char erro[512] = {0};
    assert(selecao_contas_ler(ARQUIVO, mapa, nv, &s, erro, sizeof(erro)) == esperado);
    if (!esperado) assert(s.quantidade == 0 && erro[0] != '\0');
    else assert(s.quantidade == 2 && s.indices[0] == 0 && s.indices[1] == 1);
}

int main(void) {
    size_t base = mem_bytes_atuais();
    LabelMap *mapa = label_map_criar(0);
    assert(mapa);
    assert(label_map_obter_ou_inserir(mapa, "1:A") == 0);
    assert(label_map_obter_ou_inserir(mapa, "1:B") == 1);
    const char *valida = "  # comentário\r\n\n 1:A \r\n1:B";
    testar(mapa, valida, strlen(valida), 2, 1);
    const char *invalidas[] = {"", "# vazio\n", "1:A\n1:A", "1:X", "1:A\n1:B"};
    for (int i = 0; i < 5; i++) testar(mapa, invalidas[i], strlen(invalidas[i]), 1, 0);
    const char nul[] = "1:A\0\n1:B";
    testar(mapa, nul, sizeof(nul) - 1, 2, 0);
    char longa[300];
    memset(longa, 'x', sizeof(longa));
    testar(mapa, longa, sizeof(longa), 2, 0);
    for (int i = 2; i <= HAM_MAX_CONTAS; i++) {
        char rotulo[32];
        snprintf(rotulo, sizeof(rotulo), "1:C%d", i);
        assert(label_map_obter_ou_inserir(mapa, rotulo) == i);
    }
    FILE *f = fopen(ARQUIVO, "w");
    assert(f);
    for (int i = 0; i < HAM_MAX_CONTAS; i++) fprintf(f, "%s\n", label_map_obter_rotulo(mapa, i));
    assert(fclose(f) == 0);
    SelecaoContas s;
    char erro[512];
    assert(selecao_contas_ler(ARQUIVO, mapa, HAM_MAX_CONTAS + 1, &s, erro, sizeof(erro)));
    assert(s.quantidade == HAM_MAX_CONTAS);
    f = fopen(ARQUIVO, "a");
    assert(f);
    fprintf(f, "%s\n", label_map_obter_rotulo(mapa, HAM_MAX_CONTAS));
    assert(fclose(f) == 0);
    assert(!selecao_contas_ler(ARQUIVO, mapa, HAM_MAX_CONTAS + 1, &s, erro, sizeof(erro)));
    assert(strstr(erro, "máximo") != NULL);
    remove(ARQUIVO);
    assert(!selecao_contas_ler(ARQUIVO, mapa, 2, &s, erro, sizeof(erro)));
    label_map_destruir(mapa);
    assert(mem_bytes_atuais() == base);
    puts("Seleção de contas validada com sucesso!");
    return 0;
}

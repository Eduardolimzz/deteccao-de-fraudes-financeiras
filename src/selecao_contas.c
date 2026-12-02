#include "selecao_contas.h"

#include <ctype.h>
#include <stdio.h>

int selecao_contas_ler(const char *arquivo, const LabelMap *rotulos, int n_vertices,
                       SelecaoContas *saida, char *erro, size_t tamanho_erro) {
    saida->quantidade = 0;
    FILE *f = fopen(arquivo, "r");
    if (f == NULL) {
        snprintf(erro, tamanho_erro, "não foi possível abrir '%s'", arquivo);
        return 0;
    }
    char linha[256];
    int numero = 0, ok = 1, c;
    do {
        size_t n = 0;
        int invalida = 0;
        while ((c = fgetc(f)) != EOF && c != '\n') {
            if (c == '\0' || n + 1 >= sizeof(linha)) invalida = 1;
            else linha[n++] = (char)c;
        }
        numero++;
        if (invalida) {
            snprintf(erro, tamanho_erro, "linha %d inválida ou maior que 255 bytes", numero);
            ok = 0;
            break;
        }
        while (n > 0 && isspace((unsigned char)linha[n - 1])) n--;
        linha[n] = '\0';
        char *inicio = linha;
        while (isspace((unsigned char)*inicio)) inicio++;
        if (*inicio == '\0' || *inicio == '#') continue;
        int indice = label_map_obter_indice(rotulos, inicio);
        if (indice < 0 || indice >= n_vertices) {
            snprintf(erro, tamanho_erro, "linha %d: conta '%s' ausente do subgrafo", numero, inicio);
            ok = 0;
            break;
        }
        for (int i = 0; i < saida->quantidade; i++) {
            if (saida->indices[i] == indice) {
                snprintf(erro, tamanho_erro, "linha %d: conta '%s' repetida", numero, inicio);
                ok = 0;
                break;
            }
        }
        if (!ok) break;
        if (saida->quantidade == HAM_MAX_CONTAS) {
            snprintf(erro, tamanho_erro, "selecione no máximo %d contas", HAM_MAX_CONTAS);
            ok = 0;
            break;
        }
        saida->indices[saida->quantidade++] = indice;
    } while (c != EOF);
    if (ferror(f)) {
        snprintf(erro, tamanho_erro, "erro de leitura em '%s'", arquivo);
        ok = 0;
    } else if (ok && saida->quantidade == 0) {
        snprintf(erro, tamanho_erro, "o arquivo não seleciona nenhuma conta");
        ok = 0;
    }
    fclose(f);
    if (!ok) saida->quantidade = 0;
    return ok;
}

# Resultados da Fase II — issues #38 e #39

## Ambiente e reprodução

Rodada realizada em **2 de dezembro de 2026**, com 210 processos medidos:
21 casos, duas representações e cinco repetições por combinação. As tabelas
usam a mediana das cinco repetições; mínimo e máximo estão no resumo CSV.
Cada processo executa um único algoritmo após a carga. A ordem lista/matriz
é alternada entre repetições. Não há aquecimento separado, fixação de
frequência/afinidade da CPU ou isolamento de outros serviços da máquina.

- CPU: Intel(R) Core(TM) i5-10400F CPU @ 2.90GHz, 12 processadores lógicos.
- Sistema: `Linux-7.0.0-44-generic-x86_64-desconhecido-with-glibc2.43`.
- RAM informada pelo sistema: `MemTotal:       15710240 kB`.
- Compilador: `gcc (Ubuntu 15.2.0-16ubuntu1) 15.2.0`.
- Opções: `-Wall -Wextra -O2 -std=c11`, ligação com `-lm`.
- Orquestração: Python 3, biblioteca padrão; algoritmos e estruturas em C.
- Fuso dos registros: `America/Sao_Paulo`; o JSON registra início/fim em UTC.

```bash
make test test-integration
bash scripts/experimentos_fase2.sh --saida=build/fase2-repro --repeticoes=5
```

O script sempre recompila o programa, registra as opções realmente usadas
e aceita `CC`/`CFLAGS` do ambiente. Use as opções acima para reproduzir a
configuração desta rodada. A saída deve ser um diretório novo ou vazio:
o script recusa sobrescrever resultados. Tempos e RSS variam entre rodadas;
entradas, dimensões, decisões e estados Hamiltonianos são determinísticos.

Os arquivos registrados estão em [results/fase2](../results/fase2/):

- `execucoes.csv`: 210 medições brutas, com série, repetição, caminhos e
  SHA-256 das entradas, além dos campos descritos abaixo.
- `resumo.csv`: 42 combinações de caso/representação, com mediana, mínimo e máximo.
- `ambiente.json`: máquina, compilador, flags, hash do executável e
  SHA-256 dos fontes C, headers, Makefile e script. `git_head` identifica o
  commit de base; a árvore estava modificada, sem commit das issues. Os
  hashes dos fontes identificam o código efetivamente medido.

Somente esses três arquivos são versionados para a Fase II. O script gera
os controles sintéticos, as seleções de contas e `compilacao.txt` em
`build/fase2-*/`, ignorado pelo Git. O JSON informa esse diretório em
`artefatos_locais`. `make clean` pode removê-lo; uma nova execução do script
regenera as mesmas entradas. Os hashes no CSV permitem conferir seu conteúdo.

## Seleção e protocolo

**Bellman-Ford real (`bf_real`):** usa `data/dataset.csv`, com `--limit=100`,
`500` e `1000`. A seleção retém as primeiras N contas distintas na ordem do
CSV, origem antes de destino, e todas as transações entre elas, inclusive
as que aparecem mais tarde no arquivo. Os estados ponderados são criados
somente para essas transações. Assim, N conta contas, e não estados com moeda.
Lista e matriz recebem exatamente o mesmo CSV e limite.

**Bellman-Ford sintético (`bf_sintetico_negativo`):** ciclo dirigido de N
contas em USD, com N transações de valor pago 100 e recebido 101. Cada peso
é `-ln(1,01)`; o ciclo negativo força N passadas. Esses dados são controles
artificiais para avaliar o algoritmo e não representam transações reais.

**Hamiltoniano real (`ham_real`):** seleciona as primeiras k contas distintas
no dataset local, com k=4, 6, 8, 10 e 12, mantendo o grafo de 100 contas
fixo (`--limit=100`). A seleção independe de `Is Laundering`. O algoritmo
consulta somente arestas entre as k contas selecionadas.

**Hamiltoniano sintético:** os mesmos tamanhos de grupo são testados em
caminhos dirigidos simples (`ham_sintetico_caminho`) e em uma clique dirigida
de k-1 contas mais uma conta isolada com auto-laço
(`ham_sintetico_sem_caminho`). O auto-laço faz a conta existir no CSV, sem
ligá-la à clique. A ordem dos candidatos é a ordem explícita do arquivo,
idêntica nas duas representações. O orçamento é 1.000.000 de estados.

Cada estado visitado é um prefixo não vazio admitido na busca, inclusive
cada possível raiz. Candidatos rejeitados por repetição ou falta de aresta
não contam como estados. A interrupção é registrada com código de saída 2
e não é interpretada como prova de inexistência. Hamiltoniano não é
executado sobre grupos de 100, 500 ou 1000 contas.

## Tempo e memória: definição das medições

O cronômetro usa `CLOCK_MONOTONIC` no Linux e grava milissegundos com seis
casas decimais. A precisão impressa não implica exatidão de um nanossegundo.
São excluídos leitura do dataset, construção do grafo, leitura da seleção,
impressão e gravação dos logs. Incluem-se alocações e liberação de auxiliares,
extração de arestas e reconstrução do ciclo no Bellman-Ford; no Hamiltoniano,
incluem-se a validação dos índices, construção da conectividade local e busca.
A anotação posterior dos IDs de transação do Bellman-Ford fica fora do tempo.

| Campo do CSV detalhado | Significado |
|---|---|
| `timestamp`, `algoritmo`, `representacao` | Momento local do registro e identificadores da execução. |
| `n_vertices`, `n_arestas` | Dimensões do grafo do algoritmo: estados e transações ponderadas para Bellman-Ford; contas e transações topológicas para Hamiltoniano. |
| `n_contas` | Contas retidas por `--limit` no Bellman-Ford; tamanho do grupo selecionado no Hamiltoniano. |
| `tempo_ms` | Tempo somente do algoritmo, incluindo a preparação descrita acima. |
| `memoria_grafo_bytes` | Bytes úteis alocados por `mem_*` exclusivamente pela representação usada no algoritmo. |
| `memoria_base_bytes` | Todos os bytes úteis `mem_*` vivos imediatamente antes do algoritmo, incluindo o grafo e os dados da carga. |
| `memoria_pico_bytes` | Maior total de bytes `mem_*` vivos durante o algoritmo; o pico é reiniciado antes de cada medição. |
| `memoria_auxiliar_bytes` | Pico menos base; inclui vetores temporários e o resultado, mesmo que liberados antes de terminar a medição. |
| `pico_rss_kb` | `VmHWM` de `/proc/self/status`: pico residente histórico do processo, em KiB, incluindo carga, bibliotecas e memória fora do contador. |
| `estados_visitados` | Prefixos visitados pelo Hamiltoniano; zero para Bellman-Ford. |
| `iteracoes` | Passadas do Bellman-Ford; zero para Hamiltoniano. |
| `resultado` | Decisão do algoritmo, incluindo `interrompido` separadamente. |

O contador exclui cabeçalhos do alocador, pilha, código e buffers internos
da libc. Todos os grafos e auxiliares de heap dos algoritmos usam `mem_*`.
O RSS fornece uma medida adicional do processo completo, com outro escopo.
No Bellman-Ford, o grafo topológico e os dados da carga permanecem vivos
enquanto o segundo grafo de estados é analisado; ambos entram no pico total.
A carga ainda mantém o mapa de contas do CSV inteiro, mesmo com `--limit`.
Por isso, o total possui uma base compartilhada maior que o grafo analisado.

Para comparar o armazenamento das representações, use `memoria_grafo_bytes`;
para o conjunto vivo durante o algoritmo, use `memoria_pico_bytes`. O RSS
inclui também picos anteriores, não pode ser reiniciado e pode subestimar
matrizes com páginas alocadas mas não tocadas. Todas as execuções usam os
mesmos critérios; esses valores não devem ser misturados como se fossem
a mesma medida de memória.

## Bellman-Ford no dataset real

| N contas | V estados | E transações | Lista (ms) | Matriz (ms) | Passadas |
|---|---|---|---|---|---|
| 100 | 100 | 82 | 0.004556 | 0.023836 | 2 |
| 500 | 501 | 410 | 0.010694 | 0.532566 | 2 |
| 1000 | 1004 | 820 | 0.020920 | 2.182698 | 2 |

Nas três entradas, o algoritmo termina em duas passadas e não encontra ciclo
negativo. Isso não caracteriza o pior caso `O(V × E)` do núcleo: há parada
antecipada. A interface extrai as arestas uma vez antes das relaxações,
a custo `O(V+E)` na lista e `O(V²)` na matriz. A chamada completa medida
custa, no pior caso, `O(V+E+V×E)` em lista e `O(V²+V×E)` em matriz. A varredura
da matriz é especialmente relevante quando o número de passadas é pequeno.

A memória do grafo de estados e os picos totais foram:

| N contas | Grafo lista (bytes) | Grafo matriz (bytes) | Auxiliar (ambas, bytes) | Pico lista (bytes) | Pico matriz (bytes) |
|---|---|---|---|---|---|
| 100 | 3224 | 90056 | 3200 | 2110037 | 2283701 |
| 500 | 15908 | 2259065 | 15884 | 2176614 | 6653931 |
| 1000 | 31784 | 9072200 | 31760 | 2260742 | 20269478 |

A matriz ponderada usa nove bytes por célula, mais suas estruturas; seu
armazenamento cresce quadraticamente. A lista cresce com vértices e
transações. `E` no CSV conta transações inseridas, inclusive paralelas;
na matriz as paralelas colapsam para o menor peso e não geram relaxações
repetidas na extração. Isso preserva a existência de ciclos negativos,
mas a quantidade de arestas efetivamente percorridas pode diferir.

## Bellman-Ford no controle com ciclo negativo

| V estados | E transações | Passadas | Lista (ms) | Matriz (ms) |
|---|---|---|---|---|
| 100 | 100 | 100 | 0.030606 | 0.050143 |
| 500 | 500 | 500 | 0.606450 | 1.137569 |
| 1000 | 1000 | 1000 | 2.411028 | 4.523493 |

Aqui todas as passadas são necessárias. Como a família tem `E=V`, o produto
`V×E` cresce quadraticamente; as medições são compatíveis com esse aumento.
Essa família e três tamanhos não demonstram empiricamente uma complexidade
geral nem justificam atribuir custo linear ao Bellman-Ford. Os ciclos
reconstruídos são candidatos segundo a modelagem, sem classificação de fraude.

## Hamiltoniano: grupos reais e controles

Os grupos reais são esparsos e a busca é exaurida rapidamente:

| k contas | Estados (ambas) | Lista (ms) | Matriz (ms) | Resultado |
|---|---|---|---|---|
| 4 | 5 | 0.001064 | 0.001130 | inexistente |
| 6 | 7 | 0.001380 | 0.001465 | inexistente |
| 8 | 10 | 0.001841 | 0.001736 | inexistente |
| 10 | 13 | 0.002087 | 0.001964 | inexistente |
| 12 | 15 | 0.002596 | 0.002407 | inexistente |

O grafo de contas tem 100 vértices e 82 transações em todos esses casos:
3.224 bytes em lista e 90.056 bytes em matriz. Assim, o número de contas
do grafo carregado permanece fixo enquanto o grupo selecionado cresce.
Esses resultados não avaliam a capacidade de classificar lavagem.

Nos caminhos sintéticos, a primeira rota testada tem sucesso em k estados,
para todos os tamanhos. Esse caso fácil não revela crescimento fatorial.
O controle desconectado exige explorar as permutações da clique:

| k contas | E transações | Estados (ambas) | Lista (ms) | Matriz (ms) | Auxiliar (bytes) | Resultado |
|---|---|---|---|---|---|---|
| 4 | 7 | 16 | 0.001481 | 0.001324 | 100 | inexistente |
| 6 | 21 | 326 | 0.008730 | 0.008412 | 146 | inexistente |
| 8 | 43 | 13700 | 0.236758 | 0.233861 | 200 | inexistente |
| 10 | 73 | 986410 | 20.377289 | 20.085645 | 262 | inexistente |
| 12 | 111 | 1000000 | 23.463686 | 23.624278 | 332 | interrompido |

Nos grupos de 4 a 10 contas, a inexistência é provada por esgotamento.
Com 12 contas, o orçamento interrompe a busca: mesmo conhecendo a construção
desconectada, a saída do algoritmo permanece indeterminada. Os tempos de
12 contas são truncados pelo orçamento e não medem uma busca completa.

O problema de decisão é NP-completo. A implementação enumera prefixos
sem repetir contas, tenta todos os inícios e varre até k candidatos em cada
prefixo: um limite superior para a busca é `O(k × k!)`, com crescimento
fatorial no pior caso. Antes da busca, k² consultas constroem uma tabela
local: `O(k²)` na matriz e até `O(k × soma dos graus de saída selecionados)`
na lista. A memória auxiliar é `O(k²)` nas duas representações. A tabela
local explica a proximidade dos tempos das buscas difíceis: elas percorrem
os mesmos prefixos com consultas locais constantes. O experimento compara
representações da solução exata; não inclui uma heurística Hamiltoniana.

## Validação e limites de interpretação

A validação inclui os 13 executáveis C, testes de integração da CLI e
regressão de `--limit`, AddressSanitizer/UndefinedBehaviorSanitizer e Valgrind.
O Hamiltoniano é comparado a um oráculo em todos os 4.096 grafos dirigidos
simples de quatro vértices, em lista e matriz, além dos casos de direção,
conta única, orçamento, intermediários proibidos e entradas inválidas.

Os tempos muito pequenos são sensíveis a ruído, alocação e estado da CPU;
use as repetições brutas e não interprete diferenças de microssegundos
como superioridade universal. O subconjunto determinístico do dataset é
esparso e pode perder componentes presentes na base original. Os controles
sintéticos separam casos fáceis e difíceis, mas não estimam prevalência de
arbitragem ou lavagem no mundo real. Caminhos e ciclos estruturais também
não impõem ordem temporal às transferências.

Este relatório fornece dados e discussão para o artigo; a redação do artigo
SBC de 4 a 6 páginas permanece como entrega acadêmica em `artigo/`.

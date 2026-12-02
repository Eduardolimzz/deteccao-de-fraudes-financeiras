# Detecção de Fraudes Financeiras em Grafos

Projeto Integrador do IESB que modela transações financeiras como um **grafo
dirigido**, onde cada **vértice** representa uma conta bancária e cada
**aresta** representa uma transação direcionada entre contas. O objetivo é
detectar padrões suspeitos de lavagem de dinheiro (fraudes financeiras)
utilizando algoritmos clássicos de teoria dos grafos.

- **Fase I**: detecção de ciclos via DFS (busca em profundidade), indicando
  possíveis esquemas de lavagem circular de valores.
- **Fase II**: detecção de caminhos de menor custo com Bellman-Ford e
  busca exata de Caminho Hamiltoniano para rotas que passam uma vez por
  cada conta de um grupo explicitamente selecionado.

## Integrantes

| Nome | Matrícula |
|------|--------|
| Eduardo Lima dos Santos | 2412130074 |
| Alessandro Ribeiro Moreira | 2412130120 |
| Alanna Tomaz | 2412130055 |
| Thaynara Ramos | 2312130186 |
| Heitor dos Santos Ribeiro | 2412130143 |

## Requisitos do ambiente

- Ubuntu (ou distribuição Linux equivalente)
- `gcc` (suporte a C11)
- `make`
- `valgrind` (verificação de vazamento de memória)
- `python3` (somente scripts de experimentos e testes de integração;
  os algoritmos da aplicação são implementados em C)

## Como compilar e executar

```bash
# Compilar (build otimizado, sem warnings)
make

# Compilar em modo debug (-g -O0 -DDEBUG)
make debug

# Compilar e executar
make run

# Limpar artefatos de build
make clean
```

O binário gerado fica em `build/grafos`.

## Escolha da representação (lista ou matriz)

O RF02 pede alternância entre lista e matriz de adjacência **sem trocar de
programa**. Isso é feito com uma flag de linha de comando:

```bash
./build/grafos --repr=lista     # lista de adjacência (padrão)
./build/grafos --repr=matriz --limit=1000  # matriz em um subgrafo
./build/grafos --help
```

Todos os algoritmos usam apenas a interface de `include/representacao.h`
(`rep_criar`, `rep_inserir_aresta`, `rep_existe_aresta`, `rep_iter_*`), então
trocar a flag não exige alterar nenhum algoritmo. Exemplo de uso do iterador
de vizinhos, idêntico nas duas representações:

```c
IteradorVizinhos it;
int destino;
rep_iter_inicio(&it, g, vertice);
while (rep_iter_proximo(&it, &destino, NULL)) {
    /* visita 'destino' */
}
```

Diferenças que valem lembrar nos experimentos:

- **Lista:** guarda cada transação, inclusive arestas paralelas e auto-laços.
- **Matriz:** guarda presença e menor peso entre transações paralelas na
  mesma célula e é limitada a `MAX_VERTICES_MATRIZ` (50.000) vértices.
  Percorrer os vizinhos de um vértice custa O(V) em vez de O(grau).
- `rep_num_arestas` conta as transações inseridas, igual nas duas.

## Subgrafos para os testes de estresse (--limit)

O protocolo experimental pede execuções em subconjuntos do grafo (N = 100, 500, 1000, ...). A flag `--limit=N` constrói o **subgrafo induzido** pelos N
primeiros vértices distintos, na ordem de primeira aparição no CSV:

```
./build/grafos --limit=500                  # N=500, lista
./build/grafos --repr=matriz --limit=1000   # N=1000, matriz
bash scripts/estresse.sh                    # N = 100, 500 e 1000, nas duas representações
```

- O mesmo CSV e o mesmo N geram sempre o mesmo subgrafo (reprodutível).
- Se N for maior que |V|, o grafo completo é usado, com um aviso.
- O sumário mostra |V| e |E| do subgrafo e os totais do grafo completo; o
  `results/log_execucao.csv` registra os valores do subgrafo.
- O Bellman-Ford usa somente transações entre essas mesmas contas. Seus
  vértices são estados `banco:conta:moeda`: o número efetivo de estados
  pode diferir de N e é registrado no CSV detalhado.
- Testes: `bash tests/test_limit.sh`. Detalhes em
  [docs/adr/0003-subgrafo-induzido-limit.md](docs/adr/0003-subgrafo-induzido-limit.md).

## Carga do dataset e log de execução

Um único comando carrega o CSV completo, constrói o grafo na representação
escolhida e imprime o sumário (|V|, |E|, tempo de carga e memória):

```bash
./build/grafos                                  # data/dataset.csv, lista
./build/grafos --repr=matriz --limit=1000       # comparação em matriz reduzida
./build/grafos --dataset=outro.csv              # outro arquivo
```

Resultado esperado com o dataset oficial: **32.386 vértices e 20.000
arestas**. Cada conta é o vértice `banco:conta` (ADR 0001); a coluna
`Is Laundering` não é usada na construção.

A cada execução uma linha é acrescentada em `results/log_execucao.csv`
(`timestamp, algoritmo, representacao, n_vertices, n_arestas, tempo_ms,
memoria_kb`). `memoria_kb` é o pico de RSS do processo. O contador autoral
de bytes alocados (`mem_*`) é impresso no sumário e é o número a comparar
entre lista e matriz: o RSS subestima a matriz, pois o sistema operacional
só materializa as páginas que foram tocadas.

## Fase II: Bellman-Ford

Depois da detecção de ciclos, o programa roda o Bellman-Ford sobre o grafo de
**estados** `banco:conta:moeda`, na representação de `--repr`. Cada transação
tem peso `w = -ln(recebido/pago)`; um ciclo de peso total negativo é um
**candidato a arbitragem**, não uma classificação de fraude.

```bash
./build/grafos                                                     # dataset oficial
./build/grafos --dataset=tests/fixtures/arbitragem_brinquedo.csv   # exemplo com ciclo negativo
```

No dataset oficial não há ciclo negativo (32.709 estados e 20.000 arestas).
Modelagem, tolerância numérica e limitações em
[docs/adr/0004-modelagem-ponderada-bellman-ford.md](docs/adr/0004-modelagem-ponderada-bellman-ford.md).

## Fase II: Caminho Hamiltoniano (issue #38)

Informe um arquivo com uma conta `banco:conta` por linha. O exemplo local
seleciona as três contas da fixture, sem consultar `Is Laundering`:

```bash
./build/grafos --dataset=tests/fixtures/transacoes_brinquedo.csv \
  --contas=tests/fixtures/contas_brinquedo.txt --algoritmo=hamiltoniano

./build/grafos --dataset=tests/fixtures/transacoes_brinquedo.csv \
  --contas=tests/fixtures/contas_brinquedo.txt --algoritmo=hamiltoniano --repr=matriz
```

O caminho retornado é `010:AAA -> 010:BBB -> 020:AAA`. A busca tenta todos
os inícios e respeita as arestas dirigidas entre as contas selecionadas.
Aceita de 1 a 64 contas distintas; o custo pode crescer fatorialmente,
portanto a avaliação usa grupos pequenos. Contas externas não servem como
intermediárias. Detalhes em [ADR 0005](docs/adr/0005-caminho-hamiltoniano.md).

`--max-estados=N` limita o número de prefixos visitados (padrão: 1.000.000;
0 remove o limite). A saída distingue `encontrado`, `inexistente` (busca
exaurida) e `interrompido` (existência indeterminada). Códigos de saída:
0 para uma decisão concluída, 2 para interrupção e 1 para erro operacional.
`--algoritmo=todos`, o padrão, executa a Fase I, o Bellman-Ford e, quando
`--contas` for informado, o Hamiltoniano.

## Experimentos e medições da Fase II (issue #39)

```bash
make test test-integration
bash scripts/experimentos_fase2.sh --saida=build/fase2-repro --repeticoes=5
```

O script recompila o C com as opções registradas e realiza 210 execuções
isoladas por padrão: Bellman-Ford em N=100, 500 e 1000 contas, Hamiltoniano
em grupos de 4, 6, 8, 10 e 12 contas, cinco repetições por representação.
Usa o dataset local e controles sintéticos identificados. A saída deve ser
um diretório novo ou vazio; os resultados existentes são preservados.

Os resultados versionados ficam em `results/fase2/execucoes.csv`, `resumo.csv`
e `ambiente.json`, com medições, hashes, máquina e compilador. As entradas
sintéticas e o log de compilação são gerados em `build/fase2-*/`, sem entrar
no Git. O comando acima produz uma nova rodada em `build/fase2-repro`. As tabelas e
a análise estão em [docs/resultados-fase2.md](docs/resultados-fase2.md).

Cada execução da Fase II também pode gravar um CSV detalhado com
`--log-fase2=CAMINHO` (padrão: `results/fase2_execucao.csv`, ignorado pelo Git).
Esse CSV inclui tempo em ms, bytes do grafo, pico de alocações `mem_*` da fase,
auxiliares, pico RSS do processo, estados visitados e passadas. O pico RSS
inclui o histórico de carga; a memória do grafo é a medida comparável de
lista e matriz. O relatório define precisamente cada coluna e seu escopo.

## Estrutura de diretórios

```
src/        # código-fonte .c
include/    # headers .h
data/       # dataset definitivo, versionado (ver seção "Dataset")
scripts/    # scripts auxiliares (shell/python)
docs/       # ADRs, relatórios e documentação do processo
results/    # logs de benchmark e gráficos gerados
artigo/     # artigo científico em LaTeX (formato SBC)
tests/      # grafos-brinquedo e fixtures para validação
build/      # objetos e binário compilados (não versionado)
```

## Dataset

Utilizamos um subconjunto do dataset **IBM Transactions for Anti-Money
Laundering (AML)**, cuja fonte original está no Kaggle:
<https://www.kaggle.com/datasets/ealtman2019/ibm-transactions-for-anti-money-laundering-aml>

O dataset **já vem versionado neste repositório** — não é necessário baixar
nada nem configurar credenciais do Kaggle. Os arquivos definitivos são:

- `data/dataset.csv`: subconjunto de 20.000 transações (32.386 contas/vértices
  distintos), atendendo ao RF01;
- `data/padroes_lavagem.txt`: padrões de lavagem rotulados, usados como
  gabarito de validação na Fase I.

Mais detalhes sobre schema, estatísticas e a decisão de fixar esse
subconjunto estão em [docs/dataset.md](docs/dataset.md) e
[docs/adr/0002-fixacao-do-dataset.md](docs/adr/0002-fixacao-do-dataset.md).

## Convenção de commits

Utilizamos [Conventional Commits](https://www.conventionalcommits.org/pt-br/).

Exemplos reais esperados neste projeto:

```
feat(dfs): implementa detecção de ciclos em grafo dirigido
fix(makefile): corrige regra de dependência de headers
docs(readme): adiciona instruções de compilação
test(dfs): adiciona grafo-brinquedo com ciclo conhecido
```

## Status

### Fase I
- [x] Estrutura de lista de adjacência autoral
- [x] Leitura e parsing do dataset
- [x] Implementação de DFS
- [x] Detecção de ciclos
- [x] Validação com grafos-brinquedo

### Fase II
- [x] Implementação de Bellman-Ford
- [x] Investigação de Caminho Hamiltoniano
- [x] Benchmarks e relatório de resultados
- [ ] Artigo final (formato SBC)

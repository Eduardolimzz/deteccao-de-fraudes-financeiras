# Como rodar o projeto

## Ambiente e compilação

A aplicação usa C11, GCC, Make e a biblioteca matemática (`-lm`). Os
algoritmos e as representações são autorais, sem bibliotecas de grafos.
Os testes de integração e os experimentos usam Python 3 com a biblioteca
padrão. Valgrind é necessário para repetir a verificação de memória.

```bash
git clone https://github.com/Eduardolimzz/deteccao-de-fraudes-financeiras.git
cd deteccao-de-fraudes-financeiras
make
```

O executável fica em `build/grafos`. `make debug` compila com `-g -O0`;
`make clean` remove o build.

## Módulos e modelagem

| Módulo | Responsabilidade |
|---|---|
| `csv_parser` e `carregador` | Leitura do CSV local, criação dos grafos e subgrafos. |
| `label_map` | Mapeamento autoral entre rótulos de contas/estados e índices. |
| `grafo`, `matriz_grafo`, `representacao` | Lista e matriz ponderadas, acessíveis pela mesma interface `rep_*`. |
| `dfs` e `deteccao_ciclos` | DFS iterativa, arestas de retorno e reconstrução de ciclos dirigidos. |
| `validacao_lavagem` | Avaliação retrospectiva dos ciclos com `Is Laundering`. |
| `bellman_ford` | Detecção de ciclos negativos em estados `banco:conta:moeda`. |
| `selecao_contas` e `hamiltoniano` | Seleção explícita e busca exata de uma rota entre todas as contas do grupo. |
| `bench`, `mem_track` e `cli` | Tempo, memória, exportação de medições e opções de execução. |

A topologia usa contas `banco:conta` e transações dirigidas. O Bellman-Ford
usa estados com moeda e peso `-ln(recebido/pago)`. O Hamiltoniano usa a
conectividade entre as contas selecionadas, sem intermediários externos.
Encontrar um ciclo, um caminho ou um candidato a arbitragem não prova fraude.

## Executar no dataset local

`data/dataset.csv` já está versionado: 20.000 transações e 32.386 contas.
Não é necessário baixar o dataset original nem configurar credenciais.

```bash
./build/grafos                            # dataset completo em lista
./build/grafos --repr=lista --limit=1000   # comparação na mesma entrada
./build/grafos --repr=matriz --limit=1000
./build/grafos --help
```

`--limit=N` retém as primeiras N contas distintas na ordem do CSV e todas
as transações entre elas. O Bellman-Ford usa somente essas transações,
com estados reindexados: N contas podem produzir outro número de estados.
A matriz armazena presença e menor peso por par; transações paralelas são
colapsadas. A lista mantém todas as transações. Os números de ciclos DFS
podem diferir por causa das paralelas, como discutido em
[achados-fase1.md](achados-fase1.md).

## Selecionar contas para o Hamiltoniano

O arquivo aceita um `banco:conta` por linha, linhas vazias e comentários
iniciados por `#`. Os rótulos devem existir no grafo carregado e ser únicos.
A seleção independe de `Is Laundering`.

```bash
./build/grafos --dataset=tests/fixtures/transacoes_brinquedo.csv \
  --algoritmo=hamiltoniano --contas=tests/fixtures/contas_brinquedo.txt
```

O caminho esperado é `010:AAA -> 010:BBB -> 020:AAA`. Acrescente
`--repr=matriz` para executar na outra representação. `--algoritmo=todos`
(padrão) executa DFS, Bellman-Ford e o Hamiltoniano, quando houver seleção.
`--algoritmo=bellman-ford` executa somente o Bellman-Ford após a carga.

São aceitas de 1 a 64 contas, mas a busca pode crescer fatorialmente.
`--max-estados=N` limita o trabalho a N prefixos admitidos (padrão:
1.000.000; 0 remove o limite). Código 0 significa decisão concluída
(`encontrado` ou `inexistente`), 2 significa `interrompido` e 1 indica erro.
A interrupção mantém a existência do caminho indeterminada.

## Testes

```bash
make test test-integration
valgrind --leak-check=full --show-leak-kinds=all --error-exitcode=1 ./build/test_hamiltoniano
valgrind --leak-check=full --show-leak-kinds=all --error-exitcode=1 ./build/test_selecao_contas
```

`make test` compila e executa todos os `tests/test_*.c`. Os testes Hamiltonianos
incluem um oráculo para todos os 4.096 grafos dirigidos de quatro vértices,
nas duas representações. `make test-integration` verifica a CLI, o CSV da
Fase II e o script de regressão de `--limit`.

```bash
make BUILD_DIR=build/sanitize \
  CFLAGS='-Wall -Wextra -Werror -O1 -g -std=c11 -fsanitize=address,undefined -fno-omit-frame-pointer' \
  all test
```

## Experimentos e resultados

```bash
bash scripts/experimentos_fase2.sh --saida=build/fase2-repro --repeticoes=5
```

O script recompila o programa e executa cada algoritmo em processos novos,
com a mesma entrada para lista e matriz. Usa Bellman-Ford com N=100, 500 e
1000 contas e Hamiltoniano com grupos de 4, 6, 8, 10 e 12 contas. Os dados
reais e sintéticos são identificados por série e hash. O diretório de saída
deve estar vazio ou não existir.

`results/fase2/` contém a rodada registrada; o comando acima preserva essa
rodada e produz uma nova em `build/`. O script `scripts/estresse.sh` também
permite executar a aplicação completa nos tamanhos padrão 100, 500 e 1000.

- `results/log_execucao.csv`: log legado, acrescentado no modo `todos`,
  com carga, DFS, Bellman-Ford e Hamiltoniano, quando executados.
- `results/fase2_execucao.csv`: log local detalhado de cada algoritmo da
  Fase II; pode ser redirecionado com `--log-fase2=CAMINHO`.
- `results/fase2/execucoes.csv`, `resumo.csv` e `ambiente.json`: somente
  medições brutas, resumo e ambiente da execução.
- `build/fase2-*/`: entradas sintéticas regeneráveis e log de compilação,
  ignorados pelo Git. O caminho é indicado no campo `artefatos_locais` do JSON.
- [resultados-fase2.md](resultados-fase2.md): tabelas, definição das métricas,
  complexidades e limitações da comparação.

O artigo SBC de 4 a 6 páginas continua pendente em `artigo/`.

# ADR 0005 — Caminho Hamiltoniano em contas selecionadas

Status: proposto para revisão das issues #38 e #39

## Contexto

A Fase II investiga se um grupo específico de contas pode ser visitado
exatamente uma vez seguindo transferências dirigidas. O dataset completo
tem 32.386 contas; uma busca exata nesse universo seria impraticável.

## Decisão

- Reutilizar o grafo topológico `banco:conta` da Fase I, sem usar moedas ou
  pesos para decidir conectividade. A seleção é explícita e independente:
  `--contas=ARQUIVO`, com um rótulo por linha, até 64 contas distintas.
- O módulo `selecao_contas` resolve os rótulos e valida existência no grafo
  carregado, inclusive a restrição de `--limit`, duplicatas e arquivo vazio.
  Aceita linhas vazias, comentários iniciados por `#` e finais CRLF.
- O algoritmo recebe apenas índices. Não lê CSV, `Is Laundering` nem padrões
  de lavagem. Os grupos reais dos experimentos usam a ordem de aparição,
  sem consultar rótulos de avaliação.
- Procurar no subgrafo induzido pelo grupo. Todos os passos exigem uma aresta
  dirigida real entre duas contas selecionadas. Contas externas não podem
  servir de intermediárias e não é exigido retorno à origem.
- Usar backtracking exato com pilha explícita no heap, tentando todos os
  inícios e todas as extensões viáveis na ordem do arquivo. Laços e paralelas
  não repetem contas nem caminhos. Uma conta sozinha sempre forma um caminho
  de comprimento um, mesmo sem auto-laço.
- Construir uma tabela local de conectividade `k × k` pela interface `rep_*`.
  Isso torna cada consulta da busca constante e mantém a mesma ordem de
  exploração nas duas representações. A preparação faz `k²` consultas:
  `O(k²)` em matriz e até `O(k × soma dos graus de saída das contas)` em lista.
  A busca tem limite superior `O(k × k!)` nesta implementação, por varrer os
  candidatos de cada prefixo. A memória auxiliar é `O(k²)`.
- Contar um estado por prefixo não vazio admitido na busca, inclusive cada
  raiz. O padrão é um milhão de estados; `--max-estados=0` remove esse limite.
  O limite de 64 contas é de entrada, não uma promessa de viabilidade.
- Resultados distintos: `encontrado`, `inexistente` (busca exaurida) e
  `interrompido` (orçamento atingido com trabalho pendente). Erros de entrada
  ou alocação não são resultados negativos. A CLI retorna 0 para decisões
  completas, 2 para busca interrompida e 1 para erro operacional.

## Consequências

O caminho é uma evidência de conectividade, sem provar fraude, causalidade
ou sequência temporal de transferências. A ordem dos candidatos afeta o
trabalho até encontrar um caminho, mas não a decisão de uma busca concluída.
Sem limite de trabalho, o custo pode crescer fatorialmente; a avaliação
usa grupos de 4 a 12 contas. A existência de um caminho não significa que
ele seja único ou que o algoritmo enumere todos os caminhos possíveis.

Os testes cobrem as direções, a tentativa de diferentes inícios, a conta
isolada, intermediários externos proibidos, entradas inválidas e o limite
exato do orçamento. Um oráculo independente verifica todos os 4.096 grafos
dirigidos simples de quatro vértices nas duas representações.

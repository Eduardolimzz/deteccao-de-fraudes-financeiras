#!/usr/bin/env python3
"""Experimentos locais da Fase II. Python apenas orquestra; algoritmos em C."""
import argparse
import csv
from datetime import datetime, timezone
import hashlib
import json
import os
from pathlib import Path
import platform
import shlex
import statistics
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
HEADER = ["Timestamp", "From Bank", "Account", "To Bank", "Account.1", "Amount Received",
          "Receiving Currency", "Amount Paid", "Payment Currency", "Payment Format", "Is Laundering"]


def sha256(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def nome(path):
    try:
        return str(path.relative_to(ROOT))
    except ValueError:
        return str(path)


def criar_csv(path, edges):
    with path.open("w", newline="") as f:
        writer = csv.writer(f)
        writer.writerow(HEADER)
        for u, v, received in edges:
            writer.writerow(["2022/09/01 00:00", "1", f"C{u:04d}", "1", f"C{v:04d}",
                             received, "USD", "100", "USD", "ACH", "0"])


def casos(entradas, max_estados):
    resultado = []
    reais = []
    with (ROOT / "data/dataset.csv").open(newline="") as f:
        for row in csv.reader(f):
            if row[0] == "Timestamp":
                continue
            for label in (f"{row[1]}:{row[2]}", f"{row[3]}:{row[4]}"):
                if label not in reais:
                    reais.append(label)
            if len(reais) >= 12:
                break
    for n in (100, 500, 1000):
        resultado.append(dict(serie="bf_real", n=n, dataset=ROOT / "data/dataset.csv",
                              limite=n, esperado="sem_ciclo_negativo"))
        dataset = entradas / f"bf_ciclo_negativo_{n}.csv"
        criar_csv(dataset, ((i, (i + 1) % n, "101") for i in range(n)))
        resultado.append(dict(serie="bf_sintetico_negativo", n=n, dataset=dataset,
                              limite=n, esperado="ciclo_negativo"))
    for n in (4, 6, 8, 10, 12):
        grupo_real = entradas / f"contas_reais_{n}.txt"
        grupo_real.write_text("\n".join(reais[:n]) + "\n")
        resultado.append(dict(serie="ham_real", n=n, dataset=ROOT / "data/dataset.csv",
                              limite=100, contas=grupo_real))
        grupo = entradas / f"contas_sinteticas_{n}.txt"
        grupo.write_text("".join(f"1:C{i:04d}\n" for i in range(n)))
        caminho = entradas / f"ham_caminho_{n}.csv"
        criar_csv(caminho, ((i, i + 1, "100") for i in range(n - 1)))
        resultado.append(dict(serie="ham_sintetico_caminho", n=n, dataset=caminho,
                              contas=grupo, esperado="encontrado" if max_estados >= n else "interrompido"))
        dificil = entradas / f"ham_sem_caminho_{n}.csv"
        # Clique dirigida de n-1 contas e uma conta isolada com auto-laço.
        # Nenhum caminho cobre ambas as componentes, mas a clique gera permutações.
        edges = [(u, v, "100") for u in range(n - 1) for v in range(n - 1) if u != v]
        edges.append((n - 1, n - 1, "100"))
        criar_csv(dificil, edges)
        resultado.append(dict(serie="ham_sintetico_sem_caminho", n=n, dataset=dificil,
                              contas=grupo))
    return resultado


def resumo(linhas, destino):
    grupos = {}
    for row in linhas:
        chave = (row["serie"], row["n_solicitado"], row["representacao"])
        grupos.setdefault(chave, []).append(row)
    with destino.open("w", newline="") as f:
        writer = csv.writer(f)
        writer.writerow(["serie", "n_solicitado", "representacao", "repeticoes", "n_vertices",
                         "n_arestas", "n_contas", "tempo_mediana_ms", "tempo_min_ms", "tempo_max_ms",
                         "memoria_grafo_bytes", "memoria_pico_mediana_bytes", "auxiliar_mediana_bytes",
                         "rss_mediana_kb", "estados_visitados", "iteracoes", "resultado"])
        for (serie, n, rep), rows in sorted(grupos.items()):
            times = [float(r["tempo_ms"]) for r in rows]
            med = lambda field: statistics.median(int(r[field]) for r in rows)
            r = rows[0]
            writer.writerow([serie, n, rep, len(rows), r["n_vertices"], r["n_arestas"], r["n_contas"],
                             f"{statistics.median(times):.6f}", f"{min(times):.6f}", f"{max(times):.6f}",
                             r["memoria_grafo_bytes"], med("memoria_pico_bytes"),
                             med("memoria_auxiliar_bytes"), med("pico_rss_kb"),
                             r["estados_visitados"], r["iteracoes"], r["resultado"]])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--saida", default="results/fase2", help="diretório novo ou vazio")
    parser.add_argument("--repeticoes", type=int, default=5)
    parser.add_argument("--max-estados", type=int, default=1000000)
    args = parser.parse_args()
    if args.repeticoes < 1 or not 1 <= args.max_estados <= 2**64 - 1:
        parser.error("repeticoes deve ser positivo e max-estados deve estar em 1..2^64-1")
    saida = Path(args.saida).resolve()
    if saida.exists() and (not saida.is_dir() or any(saida.iterdir())):
        parser.error("a saída deve ser nova ou vazia, para preservar resultados anteriores")
    saida.mkdir(parents=True, exist_ok=True)
    # Entradas regeneráveis e diagnósticos ficam fora dos resultados versionados.
    (ROOT / "build").mkdir(exist_ok=True)
    apoio = Path(tempfile.mkdtemp(prefix="fase2-", dir=ROOT / "build"))
    entradas = apoio / "entradas"
    entradas.mkdir()
    env = dict(os.environ, TZ="America/Sao_Paulo", LC_ALL="C")
    cc = os.environ.get("CC", "gcc")
    flags = os.environ.get("CFLAGS", "-Wall -Wextra -O2 -std=c11")
    build = ["make", "-B", "all", f"CC={cc}", f"CFLAGS={flags}"]
    with (apoio / "compilacao.txt").open("w") as log:
        subprocess.run(build, cwd=ROOT, env=env, stdout=log, stderr=subprocess.STDOUT, check=True)
    cpu = platform.processor()
    if Path("/proc/cpuinfo").exists():
        cpu = next((line.split(":", 1)[1].strip() for line in Path("/proc/cpuinfo").read_text().splitlines()
                    if line.startswith("model name")), cpu)
    memoria = None
    if Path("/proc/meminfo").exists():
        memoria = Path("/proc/meminfo").read_text().splitlines()[0]
    fontes = [ROOT / "Makefile", *sorted((ROOT / "src").glob("*.c")),
              *sorted((ROOT / "include").glob("*.h")), Path(__file__).resolve()]
    metadata = dict(inicio_utc=datetime.now(timezone.utc).isoformat(), timezone_execucao=env["TZ"],
                    sistema=platform.platform(), cpu=cpu, cpus_logicas=os.cpu_count(), memoria=memoria,
                    python=platform.python_version(), compilacao=build, cc=cc, cflags=flags,
                    compilador=subprocess.check_output([*shlex.split(cc), "--version"], text=True).splitlines()[0],
                    git_head=subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=ROOT, text=True).strip(),
                    arvore_trabalho_modificada=bool(subprocess.check_output(
                        ["git", "status", "--porcelain"], cwd=ROOT, text=True).strip()),
                    fontes_sha256={nome(p): sha256(p) for p in fontes},
                    binario_sha256=sha256(ROOT / "build/grafos"), repeticoes=args.repeticoes,
                    max_estados=args.max_estados, artefatos_locais=nome(apoio))
    linhas = []
    with (saida / "execucoes.csv").open("w", newline="") as output:
        writer = None
        for caso in casos(entradas, args.max_estados):
            algoritmo = "hamiltoniano" if "contas" in caso else "bellman-ford"
            comparacao = {}
            for repeticao in range(1, args.repeticoes + 1):
                # Alterna a ordem das representações para reduzir viés de aquecimento.
                for rep in (("lista", "matriz") if repeticao % 2 else ("matriz", "lista")):
                    with tempfile.TemporaryDirectory(prefix="fase2-") as tmp:
                        log = Path(tmp) / "medicao.csv"
                        cmd = [str(ROOT / "build/grafos"), f"--dataset={caso['dataset']}",
                               f"--repr={rep}", f"--algoritmo={algoritmo}", f"--log-fase2={log}"]
                        if "limite" in caso:
                            cmd.append(f"--limit={caso['limite']}")
                        if "contas" in caso:
                            cmd.extend([f"--contas={caso['contas']}", f"--max-estados={args.max_estados}"])
                        result = subprocess.run(cmd, cwd=ROOT, env=env, text=True,
                                                capture_output=True, timeout=60)
                        if result.returncode not in (0, 2):
                            raise RuntimeError(f"Falha: {shlex.join(cmd)}\n{result.stdout}\n{result.stderr}")
                        with log.open() as f:
                            rows = list(csv.DictReader(f))
                        if len(rows) != 1:
                            raise RuntimeError("Cada processo deve produzir exatamente uma medição")
                        row = rows[0]
                    if caso.get("esperado") and row["resultado"] != caso["esperado"]:
                        raise RuntimeError(f"Resultado incorreto: {caso['serie']}: {row}")
                    if caso["serie"] == "ham_sintetico_sem_caminho" and row["resultado"] not in ("inexistente", "interrompido"):
                        raise RuntimeError("O controle desconectado não pode ter caminho Hamiltoniano")
                    # A comparação deve usar os mesmos vértices/arestas e obter a mesma decisão.
                    assinatura = (row["n_vertices"], row["n_arestas"], row["n_contas"], row["resultado"])
                    if algoritmo == "hamiltoniano":
                        assinatura += (row["estados_visitados"],)
                    if comparacao and assinatura != next(iter(comparacao.values())):
                        raise RuntimeError(f"Resultados divergentes entre execuções: {caso['serie']}")
                    comparacao[(repeticao, rep)] = assinatura
                    registro = dict(serie=caso["serie"], n_solicitado=caso["n"], repeticao=repeticao,
                                    dataset=nome(caso["dataset"]), dataset_sha256=sha256(caso["dataset"]),
                                    contas=nome(caso["contas"]) if "contas" in caso else "",
                                    contas_sha256=sha256(caso["contas"]) if "contas" in caso else "",
                                    max_estados=args.max_estados if "contas" in caso else 0, **row)
                    if writer is None:
                        writer = csv.DictWriter(output, fieldnames=list(registro))
                        writer.writeheader()
                    writer.writerow(registro)
                    output.flush()
                    linhas.append(registro)
            print(f"{caso['serie']} N={caso['n']}: {2 * args.repeticoes} execuções validadas", flush=True)
    resumo(linhas, saida / "resumo.csv")
    metadata["fim_utc"] = datetime.now(timezone.utc).isoformat()
    (saida / "ambiente.json").write_text(json.dumps(metadata, indent=2, ensure_ascii=False) + "\n")
    print(f"{len(linhas)} medições em {saida}")
    print(f"Entradas e log de compilação locais em {apoio}")


if __name__ == "__main__":
    main()

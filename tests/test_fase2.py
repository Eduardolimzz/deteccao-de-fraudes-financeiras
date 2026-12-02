"""Testes de integração da CLI e dos CSVs, usando somente a biblioteca padrão."""
import csv
import os
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
BIN = Path(os.environ.get("GRAFOS_BIN", ROOT / "build/grafos")).resolve()
FIXTURE = ROOT / "tests/fixtures/transacoes_brinquedo.csv"


class Fase2(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.dir = Path(self.tmp.name)
        self.log = self.dir / "fase2.csv"
        self.contas = self.dir / "contas.txt"

    def rodar(self, *args, codigo=0):
        result = subprocess.run(
            [str(BIN), f"--dataset={FIXTURE}", f"--log-fase2={self.log}", *args],
            cwd=self.dir, capture_output=True, text=True, timeout=30,
        )
        self.assertEqual(result.returncode, codigo, result.stdout + result.stderr)
        return result

    def linhas(self):
        with self.log.open() as f:
            return list(csv.DictReader(f))

    def test_caminho_e_medicoes(self):
        self.contas.write_text("010:AAA\n010:BBB\n020:AAA\n")
        for rep in ("lista", "matriz"):
            result = self.rodar("--algoritmo=hamiltoniano", f"--repr={rep}",
                                f"--contas={self.contas}")
            self.assertIn("010:AAA -> 010:BBB -> 020:AAA", result.stdout)
            row = self.linhas()[-1]
            self.assertEqual(row["resultado"], "encontrado")
            self.assertEqual(row["estados_visitados"], "3")
            self.assertEqual(row["n_contas"], "3")
            self.assertGreater(float(row["tempo_ms"]), 0)
            self.assertGreater(int(row["memoria_grafo_bytes"]), 0)
            self.assertEqual(int(row["memoria_pico_bytes"]),
                             int(row["memoria_base_bytes"]) + int(row["memoria_auxiliar_bytes"]))
            self.assertIn("Memória", result.stdout)

    def test_interrompido_e_exaurido(self):
        self.contas.write_text("010:AAA\n010:BBB\n020:AAA")
        for rep in ("lista", "matriz"):
            self.rodar("--algoritmo=hamiltoniano", f"--repr={rep}", f"--contas={self.contas}",
                       "--max-estados=2", codigo=2)
            self.assertEqual(self.linhas()[-1]["resultado"], "interrompido")
            self.rodar("--algoritmo=hamiltoniano", f"--repr={rep}", f"--contas={self.contas}",
                       "--max-estados=3")
            self.assertEqual(self.linhas()[-1]["resultado"], "encontrado")
        self.contas.write_text("1:A\n1:E")
        for rep in ("lista", "matriz"):
            self.rodar("--algoritmo=hamiltoniano", f"--repr={rep}", f"--contas={self.contas}",
                       f"--dataset={ROOT / 'tests/fixtures/limit.csv'}", "--max-estados=0")
            self.assertEqual(self.linhas()[-1]["resultado"], "inexistente")

    def test_bellman_ford_limit_e_arbitragem(self):
        for rep in ("lista", "matriz"):
            self.rodar("--algoritmo=bellman-ford", f"--repr={rep}", "--limit=2")
            row = self.linhas()[-1]
            self.assertEqual((row["n_vertices"], row["n_arestas"], row["n_contas"]), ("2", "2", "2"))
            self.rodar("--algoritmo=bellman-ford", f"--repr={rep}",
                       f"--dataset={ROOT / 'tests/fixtures/arbitragem_brinquedo.csv'}")
            self.assertEqual(self.linhas()[-1]["resultado"], "ciclo_negativo")

    def test_fluxo_completo_e_logs(self):
        (self.dir / "results").mkdir()
        self.contas.write_text("010:AAA\n010:BBB\n020:AAA")
        self.rodar(f"--contas={self.contas}")
        self.assertEqual([r["algoritmo"] for r in self.linhas()], ["bellman_ford", "hamiltoniano"])
        with (self.dir / "results/log_execucao.csv").open() as f:
            legado = list(csv.DictReader(f))
        self.assertEqual([r["algoritmo"] for r in legado],
                         ["carga_csv", "deteccao_ciclos", "bellman_ford", "hamiltoniano"])

    def test_entradas_invalidas(self):
        for arg in ("--contas=", "--log-fase2=", "--algoritmo=x", "--algoritmo=hamiltoniano",
                    "--max-estados=", "--max-estados=-1", "--max-estados=+2",
                    "--max-estados=1x", "--max-estados= 2", "--max-estados=18446744073709551616"):
            with self.subTest(arg=arg):
                self.rodar(arg, codigo=1)
        for texto in ("", "010:AAA\n010:AAA", "inexistente", "020:AAA"):
            self.contas.write_text(texto)
            self.rodar("--algoritmo=hamiltoniano", f"--contas={self.contas}", "--limit=2", codigo=1)
        self.contas.write_text("010:AAA")
        self.rodar("--algoritmo=hamiltoniano", f"--contas={self.contas}",
                   f"--log-fase2={self.dir / 'ausente/log.csv'}", codigo=1)
        self.rodar("--algoritmo=hamiltoniano", f"--contas={self.contas}",
                   "--max-estados=18446744073709551615")


if __name__ == "__main__":
    unittest.main()

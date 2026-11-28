"""Desenha o Gantt medido no ESP32 a partir do log serial salvo em arquivo.

O firmware despeja, uma vez, ~10 s apos a partida, linhas:
    GANTT_INICIO,<n>
    GANTT,<tarefa 1..4>,<inicio_us>,<fim_us>
    GANTT_FIM
Uso: python3 gantt_esp32.py log_serial.txt  ->  gantt_esp32.png
"""
import sys
from rm_sim import plotar_gantt

trace, dentro = [], False
for linha in open(sys.argv[1], encoding="utf-8", errors="ignore"):
    linha = linha.strip()
    if linha.startswith("GANTT_INICIO"):
        trace, dentro = [], True
    elif linha.startswith("GANTT_FIM"):
        break
    elif dentro and linha.startswith("GANTT,"):
        _, i, a, b = linha.split(",")
        trace.append((int(i) - 1, int(a), int(b)))
if not trace:
    sys.exit("Nenhum trecho GANTT encontrado no log.")
plotar_gantt(trace, 0, 256000, "gantt_esp32.png", None, "Gantt medido no ESP32 (1 hiperperíodo = 256 ms)")
print(f"{len(trace)} trechos -> gantt_esp32.png")

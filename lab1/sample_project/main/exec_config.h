/* exec_config.h - parametros do EXECUTIVO CICLICO (sem FreeRTOS)
 *   ciclo menor (quadro) = 4 ms  = 64 amostras  -> aquisicao + FIR roda em TODO quadro
 *   ciclo maior          = 16 quadros = 64 ms = 1024 amostras = 1 bloco (sincronizado com a troca ping-pong)
 *   saida                = a cada SAIDA_CICLOS ciclos maiores (256 ms) */
#pragma once

#define QUADRO_US          4000L
#define NQ                 16          /* quadros por ciclo maior (BLOCK_US / QUADRO_US) */
#define QUADRO_FIM_PROC    5           /* quadro em que energia+FFT+nota terminam */
#define SAIDA_CICLOS       4           /* imprime a cada 4 blocos (256 ms) */
#define RELATORIO_SAIDAS   10          /* relatorio de tempos a cada 10 saidas (~2,5 s) */
#define ACQ_MAX_POR_JOB    128         /* maximo de amostras lidas por quadro (absorve jitter do DMA) */

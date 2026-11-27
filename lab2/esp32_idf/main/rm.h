#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

/* Escalonador por taxa monotonica (RM), cooperativo, proprio. 
 * (so vTaskDelay para dormir e esp_timer para tempo).
 * Cada tarefa e uma funcao "passo": executa UM trecho nao interruptivel e devolve
 * true quando o job terminou. Entre trechos o escalonador reavalia as prioridades
 * (ponto de preempcao). */
typedef bool (*rm_passo_fn)(void);

typedef struct {
    const char *nome;
    uint32_t T_us, D_us;
    rm_passo_fn passo;
    int prio;                       /* 1 = maior (derivada de T) */
    /* estado */
    uint32_t prox_lib, lib, c_job;
    bool pronta, perdeu, vazio;
    /* estatisticas */
    uint32_t jobs, perdas;
    uint32_t c_max, c_ult;          /* tempo de execucao (so CPU da tarefa) */
    uint32_t trecho_max;            /* maior trecho nao interruptivel */
    uint32_t r_max, r_ult;          /* resposta medida: liberacao -> termino */
    uint64_t r_soma;
} rm_tarefa_t;

int           rm_adicionar(const char *nome, uint32_t T_us, uint32_t D_us /*0 => D=T*/, rm_passo_fn passo);
rm_tarefa_t  *rm_obter(int id);
int           rm_num_tarefas(void);
void          rm_job_vazio(void);   /* chamada pela tarefa: este job nao fez nada, ignorar nas estatisticas */
void          rm_executar(void) __attribute__((noreturn));

/* Relatorio: Liu&Layland (com bloqueio), tempo de resposta, escalonabilidade. */
int           rm_relatorio_num_linhas(void);
void          rm_relatorio_linha(int i, char *buf, size_t n);

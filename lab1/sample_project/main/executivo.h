/* executivo.h - executivo ciclico por tabela, em UM laco  */
#pragma once
#include <stdint.h>
#include <stddef.h>

void     executivo_iniciar(void);
void     executivo_passo(void);      /* espera o inicio do quadro (tempo) e executa um quadro */
void     executivo_rodar(void);      /* for(;;) executivo_passo(); */
uint32_t executivo_ciclo(void);      /* numero de blocos (ciclos maiores) concluidos */

/* relatorio de tempos (uma linha por chamada, impresso aos poucos pela atividade de saida) */
int  executivo_relatorio_linhas(void);
void executivo_relatorio_linha(int i, char *buf, size_t sz);

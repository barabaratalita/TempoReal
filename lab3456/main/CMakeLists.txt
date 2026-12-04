idf_component_register(SRCS "main.c"
                            "comum.c"
                            "lab03_tarefas.c"
                            "lab04_semaforos.c"
                            "lab05_filas.c"
                            "lab06_grupos_eventos.c"
                            "lab07_notificacoes.c"
                       INCLUDE_DIRS "."
                       PRIV_REQUIRES driver esp_adc)

idf_component_register(
    SRCS "main.c" "rm.c" "pingpong.c" "tarefas.c" "saida.c"
         "audio_i2s.c" "fir.c" "fft.c" "evento.c" "nota.c"
     INCLUDE_DIRS "."
                       PRIV_REQUIRES driver esp_timer)
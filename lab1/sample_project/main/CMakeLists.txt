idf_component_register(
    SRCS "main.c" "aquisicao.c" "audio_i2s.c" "fir.c" "fft.c" "pingpong.c"
         "evento.c" "nota.c" "atividades.c" "executivo.c"
    INCLUDE_DIRS "."
    REQUIRES driver esp_timer esp_driver_i2s)
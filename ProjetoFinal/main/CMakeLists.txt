idf_component_register(
    SRCS "main.c" "app_tasks.c" "audio_i2s.c" "fir.c" "dsp_fft.c"
         "event_detect.c" "note.c"
    INCLUDE_DIRS "."
    REQUIRES driver esp_timer)

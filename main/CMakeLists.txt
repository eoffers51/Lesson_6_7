# "Before" build: change SRCS to "main-to-refactor.c" (both files define app_main, so only one at a time).
idf_component_register(SRCS "main.c"
                       PRIV_REQUIRES reading_buf)

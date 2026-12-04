# Pure-C logic component: it needs no other component, so it lists no REQUIRES.
# (IDF still puts its common components, e.g. FreeRTOS, on the include path; we simply don't use them.)
idf_component_register(SRCS "reading_buf.c"
                       INCLUDE_DIRS "include")

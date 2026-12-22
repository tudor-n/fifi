file(GLOB FONTS "fonts/*.c")
idf_component_register(SRCS "main.c" "face.c" "screens.c" "touch.c" "store.c" "link.c" "net.c" ${FONTS} INCLUDE_DIRS ".")
